#include "za_proto_master_app.h"

static za_proto_result_t send_item(za_proto_service_t *service, uint8_t key, const uint8_t *data, uint8_t length)
{
    za_proto_item_t item = { .key = key, .length = length, .value = data };
    return za_proto_service_send_items(service, ZA_PROTO_CMD_MASTER, &item, 1);
}

void za_proto_heartbeat_init(za_proto_heartbeat_t *heartbeat, uint64_t now_ms)
{
    *heartbeat = (za_proto_heartbeat_t){ .interval_ms = 1000u, .due_ms = now_ms + 1000u };
}

void za_proto_heartbeat_set_interval(za_proto_heartbeat_t *heartbeat, uint32_t interval_ms, uint64_t now_ms)
{
    if (heartbeat->interval_ms != interval_ms)
    {
        heartbeat->interval_ms = interval_ms;
        heartbeat->due_ms = now_ms + interval_ms;
    }
}

uint32_t za_proto_heartbeat_poll(za_proto_heartbeat_t *heartbeat, za_proto_service_t *service, uint64_t now_ms)
{
    if (!heartbeat->interval_ms) return UINT32_MAX;
    if (now_ms >= heartbeat->due_ms)
    {
        uint8_t count[4];

        za_proto_write_u32le(count, heartbeat->count);
        if (send_item(service, ZA_PROTO_M_HEARTBEAT, count, sizeof(count)) == ZA_PROTO_OK)
            ++heartbeat->count;
        heartbeat->due_ms = now_ms + heartbeat->interval_ms;
    }
    return (uint32_t)(heartbeat->due_ms - now_ms);
}

za_proto_item_t za_proto_master_u16_item(uint8_t payload[5], uint16_t id, uint16_t value)
{
    payload[0] = ZA_PROTO_VALUE_U16;
    za_proto_write_u16le(payload + 1, id);
    za_proto_write_u16le(payload + 3, value);
    return (za_proto_item_t){ .key = ZA_PROTO_M_VALUE, .length = 5, .value = payload };
}

za_proto_item_t za_proto_master_u32_item(uint8_t payload[7], uint16_t id, uint32_t value)
{
    payload[0] = ZA_PROTO_VALUE_U32;
    za_proto_write_u16le(payload + 1, id);
    za_proto_write_u32le(payload + 3, value);
    return (za_proto_item_t){ .key = ZA_PROTO_M_VALUE, .length = 7, .value = payload };
}

za_proto_result_t za_proto_master_send_started(za_proto_service_t *service)
{
    const uint8_t state = 1;

    return send_item(service, ZA_PROTO_M_SYSTEM_STARTED, &state, sizeof(state));
}

za_proto_result_t za_proto_master_send_event(za_proto_service_t *service, uint16_t id, uint8_t state)
{
    uint8_t data[3];
    uint8_t max_state = 1;

    switch (id)
    {
        case ZA_PROTO_EVENT_CLEAR_TRIP: max_state = ZA_PROTO_CLEAR_TRIP_B; break;
        case ZA_PROTO_EVENT_PROJECTION_CONNECTION: max_state = ZA_PROTO_PROJECTION_HICAR; break;
        case ZA_PROTO_EVENT_TRIP_DISPLAY: max_state = ZA_PROTO_TRIP_DISPLAY_B; break;
        case ZA_PROTO_EVENT_RESET_REASON:
            if (state != ZA_PROTO_RESET_SOFTWARE && state != ZA_PROTO_RESET_UPGRADE &&
                state != ZA_PROTO_RESET_FORCED && state != ZA_PROTO_RESET_UNKNOWN)
                { return ZA_PROTO_ERR_ARGUMENT; }
            max_state = ZA_PROTO_RESET_UNKNOWN;
            break;
        default: break;
    }
    if (state > max_state) { return ZA_PROTO_ERR_ARGUMENT; }
    za_proto_write_u16le(data, id);
    data[2] = state;
    return send_item(service, ZA_PROTO_M_EVENT, data, sizeof(data));
}
