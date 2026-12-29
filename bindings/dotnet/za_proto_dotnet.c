#include "za_proto_dotnet.h"
#include "za_proto_codec.h"
#include <string.h>

typedef struct
{
    za_proto_dotnet_decrypt_fn decrypt;
    void *user;
    int strip_zeros;
} crypto_bridge_t;
typedef struct
{
    za_proto_parser_t parser;
    crypto_bridge_t crypto;
    za_proto_dotnet_frame_fn frame;
    za_proto_dotnet_error_fn error;
    void *user;
} stream_bridge_t;

/* Explicit desktop Zeros policy; protocol core never guesses padding.
 * Walk with the common iterator and strip zeros only at a TLV boundary. */
static za_proto_result_t decrypt_payload(void *user, const uint8_t *cipher, size_t length,
    uint8_t *plain, size_t capacity, size_t *written)
{
    crypto_bridge_t *bridge = (crypto_bridge_t *)user;
    uint32_t count = 0;
    int result;
    if (!bridge->decrypt) { return ZA_PROTO_ERR_ENCRYPTION; }
    result = bridge->decrypt(bridge->user, cipher, (uint32_t)length,
        plain, (uint32_t)capacity, &count);
    if (result != ZA_PROTO_OK || count > capacity || count > length) { return ZA_PROTO_ERR_DECRYPT; }
    *written = count;
    if (bridge->strip_zeros)
    {
        za_proto_frame_t frame;
        za_proto_iterator_t it;
        za_proto_item_t item;
        memset(&frame, 0, sizeof(frame));
        frame.payload = plain; frame.payload_length = count;
        (void)za_proto_iterator_init(&it, &frame);
        while (it.offset < count)
        {
            size_t i = it.offset;
            while (i < count && plain[i] == 0) { ++i; }
            if (i == count) { *written = it.offset; break; }
            if (za_proto_iterator_next(&it, &item) != ZA_PROTO_OK) { return ZA_PROTO_ERR_TLV; }
        }
    }
    return ZA_PROTO_OK;
}
uint32_t ZA_PROTO_DOTNET_CALL za_proto_dotnet_abi(void) { return 2; }
uint16_t ZA_PROTO_DOTNET_CALL za_proto_dotnet_crc(const uint8_t *data, uint32_t length)
{
    return za_proto_crc16(data, length);
}
const char *ZA_PROTO_DOTNET_CALL za_proto_dotnet_result(int result) { return za_proto_result_string((za_proto_result_t)result); }
const char *ZA_PROTO_DOTNET_CALL za_proto_dotnet_gear_name(uint8_t gear) { return za_proto_gear_name(gear); }
int ZA_PROTO_DOTNET_CALL za_proto_dotnet_append(uint8_t *buffer, uint32_t capacity, uint32_t *used,
    uint8_t key, const uint8_t *value, uint32_t length)
{
    size_t count;
    za_proto_result_t result;
    if (!used) { return ZA_PROTO_ERR_ARGUMENT; }
    count = *used;
    result = za_proto_tlv_append(buffer, capacity, &count, key, value, length);
    if (result == ZA_PROTO_OK) { *used = (uint32_t)count; }
    return result;
}
int ZA_PROTO_DOTNET_CALL za_proto_dotnet_encode(uint8_t id, uint8_t command, uint8_t encrypted,
    const uint8_t *payload, uint32_t length, uint8_t *out, uint32_t capacity, uint32_t *written)
{
    size_t count = 0;
    za_proto_result_t result;
    if (!written) { return ZA_PROTO_ERR_ARGUMENT; }
    result = za_proto_frame_encode(id, command, encrypted, payload, length, out, capacity, &count);
    if (result == ZA_PROTO_OK) { *written = (uint32_t)count; }
    return result;
}
int ZA_PROTO_DOTNET_CALL za_proto_dotnet_decode(const uint8_t *raw, uint32_t length, uint8_t *payload,
    uint32_t capacity, uint32_t *written, za_proto_dotnet_decrypt_fn decrypt, void *user, int strip_zeros)
{
    za_proto_frame_t frame;
    za_proto_crypto_t crypto;
    crypto_bridge_t bridge;
    za_proto_result_t result;
    if (!payload || !written) { return ZA_PROTO_ERR_ARGUMENT; }
    bridge.decrypt = decrypt; bridge.user = user; bridge.strip_zeros = strip_zeros;
    crypto.decrypt = decrypt_payload; crypto.user = &bridge;
    crypto.plaintext = payload; crypto.plaintext_capacity = capacity;
    result = za_proto_frame_decode(raw, length, decrypt ? &crypto : NULL, &frame);
    if (result != ZA_PROTO_OK) { return result; }
    if (frame.payload_length > capacity) { return ZA_PROTO_ERR_CAPACITY; }
    if (frame.payload != payload && frame.payload_length)
    {
        memcpy(payload, frame.payload, frame.payload_length);
    }
    *written = (uint32_t)frame.payload_length;
    return ZA_PROTO_OK;
}
int ZA_PROTO_DOTNET_CALL za_proto_dotnet_next(const uint8_t *payload, uint32_t length, uint32_t *offset,
    uint8_t *key, uint32_t *value_offset, uint32_t *value_length)
{
    za_proto_frame_t frame;
    za_proto_iterator_t it;
    za_proto_item_t item;
    za_proto_result_t result;
    if (!offset || !key || !value_offset || !value_length || *offset > length)
    {
        return ZA_PROTO_ERR_ARGUMENT;
    }
    memset(&frame, 0, sizeof(frame));
    frame.payload = payload; frame.payload_length = length;
    result = za_proto_iterator_init(&it, &frame);
    if (result != ZA_PROTO_OK) { return result; }
    it.offset = *offset;
    result = za_proto_iterator_next(&it, &item);
    if (result == ZA_PROTO_OK)
    {
        *offset = (uint32_t)it.offset; *key = item.key;
        *value_offset = (uint32_t)(item.value - payload); *value_length = item.length;
    }
    return result;
}
static void received_frame(void *user, const za_proto_frame_t *frame)
{
    stream_bridge_t *stream = (stream_bridge_t *)user;
    stream->frame(stream->user, frame->raw, (uint32_t)frame->raw_length);
}
static void received_error(void *user, za_proto_result_t error)
{
    stream_bridge_t *stream = (stream_bridge_t *)user;
    if (stream->error) { stream->error(stream->user, error); }
}
uint32_t ZA_PROTO_DOTNET_CALL za_proto_dotnet_stream_size(void) { return (uint32_t)sizeof(stream_bridge_t); }
int ZA_PROTO_DOTNET_CALL za_proto_dotnet_stream_init(void *memory, uint32_t memory_size, uint8_t *rx,
    uint32_t rx_size, uint8_t *plain, uint32_t plain_size, za_proto_dotnet_frame_fn frame,
    za_proto_dotnet_error_fn error, za_proto_dotnet_decrypt_fn decrypt, void *user)
{
    stream_bridge_t *stream = (stream_bridge_t *)memory;
    za_proto_crypto_t crypto;
    if (!memory || memory_size < sizeof(*stream) || !frame || !plain) { return ZA_PROTO_ERR_ARGUMENT; }
    memset(stream, 0, sizeof(*stream));
    stream->frame = frame; stream->error = error; stream->user = user;
    stream->crypto.decrypt = decrypt; stream->crypto.user = user;
    crypto.decrypt = decrypt_payload; crypto.user = &stream->crypto;
    crypto.plaintext = plain; crypto.plaintext_capacity = plain_size;
    return za_proto_parser_init(&stream->parser, rx, rx_size, &crypto, received_frame, received_error, stream);
}
int ZA_PROTO_DOTNET_CALL za_proto_dotnet_stream_feed(void *memory, const uint8_t *data, uint32_t length, int strip_zeros)
{
    stream_bridge_t *stream = (stream_bridge_t *)memory;
    if (!stream) { return ZA_PROTO_ERR_ARGUMENT; }
    if (stream->parser.busy) { return ZA_PROTO_ERR_BUSY; }
    stream->crypto.strip_zeros = strip_zeros;
    return za_proto_parser_feed(&stream->parser, data, length, NULL);
}
int ZA_PROTO_DOTNET_CALL za_proto_dotnet_stream_reset(void *memory)
{
    return memory ? za_proto_parser_reset(&((stream_bridge_t *)memory)->parser) : ZA_PROTO_ERR_ARGUMENT;
}
int ZA_PROTO_DOTNET_CALL za_proto_dotnet_stream_expire(void *memory)
{
    return memory ? za_proto_parser_expire(&((stream_bridge_t *)memory)->parser) : ZA_PROTO_ERR_ARGUMENT;
}
uint32_t ZA_PROTO_DOTNET_CALL za_proto_dotnet_stream_pending(void *memory)
{
    return memory ? (uint32_t)((stream_bridge_t *)memory)->parser.used : 0;
}
