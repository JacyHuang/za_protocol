#ifndef ZA_PROTO_SERVICE_H
#define ZA_PROTO_SERVICE_H
#include "za_proto_codec.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ZA_PROTO_SERVICE_VERSION "0.11.0"
#define ZA_PROTO_VEHICLE_KEY_COUNT 35u

typedef void (*za_proto_sync_fn)(void *user);
typedef uint32_t (*za_proto_now_fn)(void *user);
/* Return bytes written, 0 for no progress, or a negative error. */
typedef int (*za_proto_write_fn)(void *user, const uint8_t *bytes, size_t length);

typedef struct
{
    za_proto_vehicle_t value; /* Accumulated raw values; present means ever received. */
    uint64_t valid; /* Exact documented lengths; reserved values stay raw. */
    uint64_t updated; /* Fields present in the last known vehicle frame. */
    uint64_t changed; /* Value/length changes in that frame, not a consumer cursor. */
    uint32_t revision;
    uint32_t age_ms[ZA_PROTO_VEHICLE_KEY_COUNT]; /* UINT32_MAX until received. */
    uint32_t vehicle_age_ms;
} za_proto_vehicle_snapshot_t;

typedef struct
{
    za_proto_sensor_t value;
    uint8_t valid, updated, changed; /* bit0: KEY01；长度为4时valid置位 */
    uint32_t revision;
    uint32_t light_age_ms; /* 未收到时为UINT32_MAX；无默认过期策略 */
} za_proto_sensor_snapshot_t;

typedef struct
{
    za_proto_master_t value;
    uint8_t valid, updated, changed;
    uint32_t revision;
    uint32_t age_ms[ZA_PROTO_MASTER_FIELD_COUNT]; /* bits/index follow za_proto_master_t */
} za_proto_master_snapshot_t;

/* 可选的调用者存储。初始化后由服务独占写入，外部通过getter读取。 */
typedef struct
{
    uint8_t mcu_id; /* 0表示空槽 */
    uint8_t version_length;
    uint8_t version[ZA_PROTO_MAX_SUB_MCU_VERSION];
    uint32_t received_at_ms;
} za_proto_sub_mcu_slot_t;
typedef struct
{
    uint8_t mcu_id;
    uint8_t version_length;
    uint8_t version[ZA_PROTO_MAX_SUB_MCU_VERSION]; /* 自有副本，不补NUL */
    uint32_t age_ms;
} za_proto_sub_mcu_snapshot_t;

typedef struct
{
    /* KEY1B wire values. Route by button and action in the consuming project. */
    uint8_t frame_id, button, action, sequence;
    uint32_t revision;
} za_proto_event_t;
typedef struct
{
    uint32_t frames, crc_errors, length_errors, encrypted_frames, timeouts;
    uint32_t button_events, event_drops;
    uint8_t last_frame_id;
    uint32_t sub_mcu_updates, sub_mcu_drops; /* 缓存更新/容量不足次数；禁用缓存不计drop */
} za_proto_service_stats_t;

typedef void (*za_proto_event_fn)(void *user, const za_proto_event_t *event);
/* KEY06 has no sequence/dedup field. Deliver every valid notification, including idle.
 * Callback is after snapshot commit/unlock; event/raw are borrowed until return. */
typedef void (*za_proto_master_event_fn)(void *user, const za_proto_master_event_t *event);
/* After whole-frame commit and unlock. frame/value pointers are borrowed only
 * until return. May read snapshots; must not feed, receive frames, tick or reinitialize recursively. */
typedef void (*za_proto_observe_fn)(void *user, const za_proto_frame_t *frame);
typedef struct
{
    uint8_t *rx_buffer;
    size_t rx_capacity;
    uint8_t *tx_buffer;
    size_t tx_capacity;
    za_proto_event_t *events;
    size_t event_capacity;
    uint32_t idle_timeout_ms; /* 0 disables residual-frame timeout. */
    const za_proto_crypto_t *crypto;
    za_proto_now_fn now_ms;
    void *clock_user;
    za_proto_sync_fn lock, unlock;
    void *sync_user;
    za_proto_sync_fn tx_lock, tx_unlock;
    za_proto_write_fn write;
    void *tx_user;
    za_proto_event_fn on_event; /* Non-NULL selects callback instead of queue delivery. */
    za_proto_observe_fn on_frame;
    za_proto_error_fn on_error;
    void *user;
    za_proto_sub_mcu_slot_t *sub_mcu_slots; /* 可选，容量0禁用缓存，仍提供on_frame */
    size_t sub_mcu_capacity;
    za_proto_master_event_fn on_master_event;
} za_proto_service_config_t;

/* Caller-owned, no heap and no OS. One serialized RX owner per instance.
 * Do not copy an initialized service. Configure/bind before starting RX;
 * concurrent getters/poll/TX require the matching sync hooks. */
typedef struct
{
    za_proto_parser_t parser;
    za_proto_service_config_t config;
    za_proto_vehicle_t vehicle;
    za_proto_canbox_t canbox;
    za_proto_sensor_t sensor;
    za_proto_master_t master;
    uint8_t master_valid, master_updated, master_changed;
    uint32_t master_revision, master_received_at_ms[ZA_PROTO_MASTER_FIELD_COUNT];
    uint8_t sensor_valid, sensor_updated, sensor_changed;
    uint32_t sensor_revision, sensor_received_at_ms;
    za_proto_service_stats_t stats;
    uint64_t valid, updated, changed;
    uint32_t revision, now_ms, last_rx_ms, last_vehicle_ms;
    uint32_t received_at_ms[ZA_PROTO_VEHICLE_KEY_COUNT];
    size_t event_head, event_count;
    uint8_t sequence_valid, last_sequence, tx_id;
    uint8_t frame_rx_busy, frame_sequence_valid, frame_last_sequence;
} za_proto_service_t;

za_proto_result_t za_proto_service_init(za_proto_service_t *service, const za_proto_service_config_t *config);
za_proto_result_t za_proto_service_feed(za_proto_service_t *service, const uint8_t *bytes, size_t length, uint32_t now_ms);
/* Synchronously receive one complete encoded ZA frame from a local adapter.
 * Shares the serialized RX owner with feed/tick; leaves UART assembly and idle timer intact.
 * Button sequences here are tracked independently from the UART stream.
 * Reports frame errors through the return value and on_error. Bytes are borrowed until return. */
za_proto_result_t za_proto_service_receive_frame(za_proto_service_t *service,
    const uint8_t *bytes, size_t length, uint32_t now_ms);
za_proto_result_t za_proto_service_tick(za_proto_service_t *service, uint32_t now_ms);
za_proto_result_t za_proto_service_get_vehicle(const za_proto_service_t *service, za_proto_vehicle_snapshot_t *out);
za_proto_result_t za_proto_service_get_master(const za_proto_service_t *service, za_proto_master_snapshot_t *out);
za_proto_result_t za_proto_service_get_sensor(const za_proto_service_t *service, za_proto_sensor_snapshot_t *out);
/* 已缓存返回OK；未收到返回DONE（out不变）；缓存未配置返回CAPACITY；ID0非法。 */
za_proto_result_t za_proto_service_get_sub_mcu(const za_proto_service_t *service, uint8_t mcu_id, za_proto_sub_mcu_snapshot_t *out);
za_proto_result_t za_proto_service_get_canbox(const za_proto_service_t *service, za_proto_canbox_t *out);
za_proto_result_t za_proto_service_get_stats(const za_proto_service_t *service, za_proto_service_stats_t *out);
int za_proto_vehicle_field_ok(const za_proto_vehicle_snapshot_t *snapshot, uint8_t key);
/* Optional product policy; no default expiration of latched values. */
int za_proto_vehicle_field_fresh(const za_proto_vehicle_snapshot_t *snapshot, uint8_t key, uint32_t max_age_ms);
za_proto_result_t za_proto_service_poll_event(za_proto_service_t *service, za_proto_event_t *out);
/* All callers use this TX lane/ID. Synchronous success means all bytes written,
 * not a device ACK. Buffers borrowed during this call. No implicit retry. */
za_proto_result_t za_proto_service_send_items(za_proto_service_t *service, uint8_t command, const za_proto_item_t *items, size_t count);
/* Port binding is startup-only. hooks must be paired, or both NULL. */
za_proto_result_t za_proto_service_bind_sync(za_proto_service_t *service, za_proto_sync_fn lock, za_proto_sync_fn unlock, void *user);
za_proto_result_t za_proto_service_bind_transport(za_proto_service_t *service, za_proto_write_fn write,
    za_proto_sync_fn lock, za_proto_sync_fn unlock, void *user);

#ifdef __cplusplus
}
#endif
#endif
