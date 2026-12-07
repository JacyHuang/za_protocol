#include "za_proto_mcu_host.h"
#include <string.h>

#define NEGOTIATION_TIMEOUT_MS 30000u
#define ANNOUNCE_INTERVAL_MS 1000u
#define TRANSFER_TIMEOUT_MS 15000u

int za_proto_mcu_request_decode(const za_proto_item_t *item, za_proto_mcu_request_t *request)
{
    za_proto_upgrade_t upgrade;
    uint32_t value;

    if (!request || za_proto_upgrade_decode(item, &upgrade) != ZA_PROTO_OK ||
        !upgrade.content_valid)
        return 0;

    switch (upgrade.key)
    {
    case ZA_PROTO_U_CHUNK_SIZE:
        value = upgrade.chunk_size;
        break;
    case ZA_PROTO_U_PACKET_REQUEST:
        if (upgrade.data_length) return 0;
        value = upgrade.packet_index;
        break;
    case ZA_PROTO_U_COMPLETE:
        value = upgrade.completion;
        break;
    default:
        return 0;
    }
    *request = (za_proto_mcu_request_t){ .key = upgrade.key, .value = value };
    return 1;
}

void za_proto_mcu_host_dispose(za_proto_mcu_host_t *host)
{
    if (host->seen)
    {
        host->io.free_bitmap(host->io.user, host->seen);
        host->seen = NULL;
    }
}

static int fail(za_proto_mcu_host_t *host, const char *reason)
{
    host->state = ZA_PROTO_MCU_ERROR;
    host->error = reason;
    host->reboot = 0;
    za_proto_mcu_host_dispose(host);
    return -1;
}

static int send_item(za_proto_mcu_host_t *host, uint8_t key, const uint8_t *data, uint8_t length)
{
    if (host->io.send(host->io.user, key, data, length))
        return fail(host, "MCU transport write failed");
    return 0;
}

static int announce(za_proto_mcu_host_t *host)
{
    uint8_t data[5] = { host->mcu_id };

    za_proto_write_u32le(data + 1, host->size);
    return send_item(host, ZA_PROTO_U_FILE_SIZE, data, sizeof(data));
}

int za_proto_mcu_host_start(za_proto_mcu_host_t *host, uint8_t mcu_id, uint32_t size,
                            uint32_t now_ms, const za_proto_mcu_io_t *io)
{
    za_proto_mcu_host_dispose(host);
    memset(host, 0, sizeof(*host));
    if (!io || !io->read || !io->send || !io->alloc_bitmap || !io->free_bitmap || !io->max_bitmap_size)
        return fail(host, "Invalid MCU upgrade I/O configuration");
    if (!size || size > io->max_file_size)
        return fail(host, "MCU image size exceeds configured limits");
    host->io = *io;
    host->mcu_id = mcu_id;
    host->size = size;
    host->state = ZA_PROTO_MCU_WAIT;
    host->last_ms = host->announce_ms = now_ms;
    return announce(host);
}

static void set_chunk(za_proto_mcu_host_t *host, uint32_t chunk, uint32_t now_ms)
{
    uint8_t count[4];

    if (!chunk || chunk > ZA_PROTO_MAX_FIRMWARE_DATA) return;
    if (host->state == ZA_PROTO_MCU_SENDING)
    {
        if (chunk != host->chunk)
        {
            fail(host, "Chunk changed mid-transfer");
            return;
        }
    }
    else
    {
        uint32_t bitmap_size;

        host->chunk = (uint16_t)chunk;
        host->count = (host->size - 1u) / chunk + 1u;
        bitmap_size = (host->count - 1u) / 8u + 1u;
        if (bitmap_size > host->io.max_bitmap_size)
        {
            fail(host, "MCU packet map exceeds configured capacity");
            return;
        }
        host->seen = host->io.alloc_bitmap(host->io.user, (size_t)bitmap_size);
        if (!host->seen)
        {
            fail(host, "No memory for MCU packet map");
            return;
        }
        memset(host->seen, 0, (size_t)bitmap_size);
        host->state = ZA_PROTO_MCU_SENDING;
    }
    host->last_ms = now_ms;
    za_proto_write_u32le(count, host->count);
    send_item(host, ZA_PROTO_U_PACKET_COUNT, count, sizeof(count));
}

static void send_packet(za_proto_mcu_host_t *host, uint32_t index, uint32_t now_ms)
{
    uint8_t value[4 + ZA_PROTO_MAX_FIRMWARE_DATA];
    uint32_t offset, length;
    uint8_t mask;

    if (index >= host->count) return;
    offset = index * host->chunk;
    length = host->size - offset;
    if (length > host->chunk) length = host->chunk;

    za_proto_write_u32le(value, index);
    if (host->io.read(host->io.user, offset, value + 4, (size_t)length))
    {
        fail(host, "MCU firmware read failed");
        return;
    }
    if (send_item(host, ZA_PROTO_U_PACKET_DATA, value, (uint8_t)(length + 4u))) return;

    mask = (uint8_t)(1u << (index % 8u));
    if (!(host->seen[index / 8u] & mask))
    {
        host->seen[index / 8u] |= mask;
        ++host->sent;
        host->bytes += length;
    }
    host->last_ms = now_ms;
}

void za_proto_mcu_host_request(za_proto_mcu_host_t *host, const za_proto_mcu_request_t *request, uint32_t now_ms)
{
    if (host->state != ZA_PROTO_MCU_WAIT && host->state != ZA_PROTO_MCU_SENDING) return;
    if (request->key == ZA_PROTO_U_CHUNK_SIZE)
        set_chunk(host, request->value, now_ms);
    else if (host->state == ZA_PROTO_MCU_SENDING)
    {
        if (request->key == ZA_PROTO_U_PACKET_REQUEST)
            send_packet(host, request->value, now_ms);
        else if (request->key == ZA_PROTO_U_COMPLETE && request->value <= 1u &&
                 host->sent == host->count && host->bytes == host->size)
        {
            host->reboot = (uint8_t)request->value;
            host->state = ZA_PROTO_MCU_DONE;
            za_proto_mcu_host_dispose(host);
        }
    }
}

void za_proto_mcu_host_tick(za_proto_mcu_host_t *host, uint32_t now_ms)
{
    if (host->state == ZA_PROTO_MCU_WAIT)
    {
        if ((uint32_t)(now_ms - host->last_ms) >= NEGOTIATION_TIMEOUT_MS)
            fail(host, "MCU negotiation timeout");
        else if ((uint32_t)(now_ms - host->announce_ms) >= ANNOUNCE_INTERVAL_MS)
        {
            host->announce_ms = now_ms;
            announce(host);
        }
    }
    else if (host->state == ZA_PROTO_MCU_SENDING && (uint32_t)(now_ms - host->last_ms) >= TRANSFER_TIMEOUT_MS)
        fail(host, "MCU request/finish timeout");
}
