#ifndef ZA_PROTO_MASTER_APP_H
#define ZA_PROTO_MASTER_APP_H

#include "za_proto_service.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    uint32_t interval_ms;
    uint32_t count;
    uint64_t due_ms;
} za_proto_heartbeat_t;

/* Supply a monotonic clock. UINT32_MAX from poll means no deadline when disabled. */
void za_proto_heartbeat_init(za_proto_heartbeat_t *heartbeat, uint64_t now_ms);
void za_proto_heartbeat_set_interval(za_proto_heartbeat_t *heartbeat, uint32_t interval_ms, uint64_t now_ms);
uint32_t za_proto_heartbeat_poll(za_proto_heartbeat_t *heartbeat, za_proto_service_t *service, uint64_t now_ms);

/* A returned item borrows payload until the caller sends it. */
za_proto_item_t za_proto_master_u16_item(uint8_t payload[5], uint16_t id, uint16_t value);
za_proto_item_t za_proto_master_u32_item(uint8_t payload[7], uint16_t id, uint32_t value);
za_proto_result_t za_proto_master_send_started(za_proto_service_t *service);
za_proto_result_t za_proto_master_send_event(za_proto_service_t *service, uint16_t id, uint8_t state);

#ifdef __cplusplus
}
#endif
#endif
