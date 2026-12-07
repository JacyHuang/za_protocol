#ifndef ZA_PROTO_MCU_HOST_H
#define ZA_PROTO_MCU_HOST_H

#include "za_proto_codec.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    ZA_PROTO_MCU_IDLE,
    ZA_PROTO_MCU_WAIT,
    ZA_PROTO_MCU_SENDING,
    ZA_PROTO_MCU_DONE,
    ZA_PROTO_MCU_ERROR
} za_proto_mcu_state_t;

/* Decoded host-bound message. Owns all data, so it may be queued by value. */
typedef struct
{
    uint8_t key;
    uint32_t value;
} za_proto_mcu_request_t;

typedef struct
{
    int (*read)(void *user, uint32_t offset, uint8_t *out, size_t count);
    int (*send)(void *user, uint8_t key, const uint8_t *data, uint8_t count);
    void *(*alloc_bitmap)(void *user, size_t bytes);
    void (*free_bitmap)(void *user, void *memory);
    void *user;
    uint32_t max_file_size;
    size_t max_bitmap_size;
} za_proto_mcu_io_t;

typedef struct
{
    za_proto_mcu_state_t state;
    uint32_t size, count, sent, bytes, last_ms, announce_ms;
    uint16_t chunk;
    uint8_t reboot, mcu_id;
    const char *error;
    uint8_t *seen;
    za_proto_mcu_io_t io;
} za_proto_mcu_host_t;

int za_proto_mcu_request_decode(const za_proto_item_t *item, za_proto_mcu_request_t *request);
/* Start with a zero-initialized host. One execution flow owns the host.
 * All callbacks are synchronous. Supply monotonic milliseconds, modulo 2^32. */
int za_proto_mcu_host_start(za_proto_mcu_host_t *host, uint8_t mcu_id, uint32_t size,
                            uint32_t now_ms, const za_proto_mcu_io_t *io);
void za_proto_mcu_host_request(za_proto_mcu_host_t *host, const za_proto_mcu_request_t *request, uint32_t now_ms);
void za_proto_mcu_host_tick(za_proto_mcu_host_t *host, uint32_t now_ms);
void za_proto_mcu_host_dispose(za_proto_mcu_host_t *host);

#ifdef __cplusplus
}
#endif
#endif
