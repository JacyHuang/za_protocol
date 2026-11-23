#ifndef ZA_PROTO_PORT_H
#define ZA_PROTO_PORT_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* UART-only contract. Implemented by exactly one selected platform port.
 * No parser, RTOS object, worker, clock or protocol lock is owned here. */
typedef struct za_proto_port za_proto_port_t;
typedef void (*za_proto_port_rx_fn)(void *user, size_t available);
typedef struct
{
    const char *device_name;
    uint32_t baud_rate;
    uint16_t rx_fifo_size;
    za_proto_port_rx_fn on_rx; /* Notification only; may run in an ISR. */
    void *user;
} za_proto_port_config_t;
enum
{
    ZA_PROTO_PORT_OK = 0,
    ZA_PROTO_PORT_ERR_ARGUMENT = -1,
    ZA_PROTO_PORT_ERR_NOT_FOUND = -2,
    ZA_PROTO_PORT_ERR_BUSY = -3,
    ZA_PROTO_PORT_ERR_IO = -4,
    ZA_PROTO_PORT_ERR_CAPACITY = -5
};
void za_proto_port_config_default(za_proto_port_config_t *config);
/* Initialize *out to NULL. Config is copied; callback/user must remain valid
 * until deinit. Startup/shutdown and access to a given handle are serialized by the project. */
int za_proto_port_init(za_proto_port_t **out, const za_proto_port_config_t *config);
int za_proto_port_deinit(za_proto_port_t *port);
/* Return bytes read/written, zero for no progress, or a negative error.
 * write must finish using the input before returning: send synchronously or
 * copy into port-owned storage. A DMA submission alone does not satisfy this. */
int za_proto_port_read(za_proto_port_t *port, uint8_t *bytes, size_t capacity);
int za_proto_port_write(za_proto_port_t *port, const uint8_t *bytes, size_t length);
int za_proto_port_rx_uses_dma(const za_proto_port_t *port);
#ifdef __cplusplus
}
#endif
#endif
