#include "za_proto_service.h"
#include <string.h>

typedef struct { size_t offset, size; uint8_t width; } field_t;
#define FIELD(member, width) {offsetof(za_proto_vehicle_t, member), sizeof(((za_proto_vehicle_t *)0)->member), width}
static const field_t fields[ZA_PROTO_VEHICLE_KEY_COUNT] =
{
    FIELD(speed,2), FIELD(gear,1), FIELD(lights,2), FIELD(doors,1),
    FIELD(acc,1), FIELD(brake,1), FIELD(seatbelt,1), FIELD(hold,1),
    FIELD(timestamp,4), FIELD(total_distance,4), FIELD(trip_distance,4),
    FIELD(total_energy,4), FIELD(trip_energy,4), FIELD(range,4),
    FIELD(level,2), FIELD(drive_mode,1), FIELD(tire_pressure,4),
    FIELD(tire_temperature,4), FIELD(cabin_temperature_raw,2),
    FIELD(lane_warning,1), FIELD(handbrake,1), FIELD(rpm_raw,1),
    FIELD(water_temperature_raw,2), FIELD(faults,5), FIELD(warnings,5),
    FIELD(system_state,5), FIELD(button_event,3), FIELD(battery_level,1),
    {0,0,3}, /* Cruise has two separately aligned members. */
    FIELD(outside_temperature_raw,2), FIELD(main_battery_voltage_mv,4),
    FIELD(main_battery_current_raw,4), {0,0,ZA_PROTO_FAULT_CODE_LENGTH},
    {0,0,9}, /* Charging members are decoded separately, without packed structs. */
    FIELD(day_night,1), FIELD(average_speed_raw,2), FIELD(dynamic_energy,4),
    FIELD(tire_maintenance_km,4), FIELD(oil_maintenance_km,4),
    FIELD(oil_filter_maintenance_km,4), FIELD(cabin_filter_maintenance_km,4)
};
#undef FIELD

static void state_lock(const za_proto_service_t *s)
{
    if (s->config.lock) { s->config.lock(s->config.sync_user); }
}
static void state_unlock(const za_proto_service_t *s)
{
    if (s->config.unlock) { s->config.unlock(s->config.sync_user); }
}
static uint32_t clock_now(const za_proto_service_t *s)
{
    return s->config.now_ms ? s->config.now_ms(s->config.clock_user) : s->now_ms;
}
static int rx_busy(const za_proto_service_t *s)
{
    return s->parser.busy || s->frame_rx_busy;
}
static void merge_vehicle(za_proto_service_t *s, const za_proto_frame_t *frame)
{
    za_proto_vehicle_t delta;
    unsigned i;
    if (za_proto_vehicle_decode(frame, &delta) != ZA_PROTO_OK) { return; }
    s->updated = delta.present;
    s->changed = 0;
    for (i = 0; i < ZA_PROTO_VEHICLE_KEY_COUNT; ++i)
    {
        uint64_t bit = ZA_PROTO_V_PRESENT(i + 1u);
        const field_t *field = &fields[i];
        unsigned key = i + 1u;
        int valid = delta.lengths[i] == field->width;
        if (!(delta.present & bit)) { continue; }
        if (!(s->vehicle.present & bit) || s->vehicle.lengths[i] != delta.lengths[i])
        {
            s->changed |= bit;
        }
        if (key == ZA_PROTO_V_TRIP_DISTANCE)
        {
            valid = valid || delta.lengths[i] == 8u;
            /* The generic field copy below handles A. A short report also clears B. */
            if (s->vehicle.trip_distance_b != delta.trip_distance_b) { s->changed |= bit; }
            s->vehicle.trip_distance_b = delta.trip_distance_b;
        }
        else if (key == ZA_PROTO_V_TRIP_ENERGY)
        {
            valid = valid || delta.lengths[i] == 8u;
            if (s->vehicle.trip_energy_b != delta.trip_energy_b) { s->changed |= bit; }
            s->vehicle.trip_energy_b = delta.trip_energy_b;
        }
        else if (key == ZA_PROTO_V_LEVEL)
        {
            valid = valid && delta.level <= ZA_PROTO_LEVEL_MAX;
        }
        if (key == ZA_PROTO_V_CRUISE_CONTROL)
        {
            if (s->vehicle.cruise_switch != delta.cruise_switch ||
                s->vehicle.cruise_speed != delta.cruise_speed) { s->changed |= bit; }
            s->vehicle.cruise_switch = delta.cruise_switch;
            s->vehicle.cruise_speed = delta.cruise_speed;
        }
        else if (key == ZA_PROTO_V_FAULT_CODE)
        {
            if (s->vehicle.fault_level != delta.fault_level ||
                s->vehicle.fault_type != delta.fault_type ||
                s->vehicle.fault_code != delta.fault_code) { s->changed |= bit; }
            s->vehicle.fault_level = delta.fault_level;
            s->vehicle.fault_type = delta.fault_type;
            s->vehicle.fault_code = delta.fault_code;
        }
        else if (key == ZA_PROTO_V_CHARGING)
        {
            if (s->vehicle.charging.state != delta.charging.state ||
                s->vehicle.charging.voltage_mv != delta.charging.voltage_mv ||
                s->vehicle.charging.current_ma != delta.charging.current_ma) { s->changed |= bit; }
            s->vehicle.charging = delta.charging;
        }
        else
        {
            uint8_t *dst = (uint8_t *)&s->vehicle + field->offset;
            const uint8_t *src = (const uint8_t *)&delta + field->offset;
            if (memcmp(dst, src, field->size)) { s->changed |= bit; }
            memcpy(dst, src, field->size);
        }
        s->vehicle.lengths[i] = delta.lengths[i];
        s->received_at_ms[i] = s->now_ms;
        if (valid) { s->valid |= bit; }
        else { s->valid &= ~bit; }
    }
    s->vehicle.present |= delta.present;
    if (delta.present)
    {
        ++s->revision;
        s->last_vehicle_ms = s->now_ms;
    }
}
static void merge_master(za_proto_service_t *s, const za_proto_frame_t *frame)
{
    za_proto_master_t delta;
    /* Keep each field's storage and expected KEY05 type together in snapshot bit order. */
#define MASTER_FIELD(member, type) {offsetof(za_proto_master_t, member), sizeof(((za_proto_master_t *)0)->member), type}
    static const struct { size_t offset, size; uint8_t type; } members[ZA_PROTO_MASTER_FIELD_COUNT] = {
        MASTER_FIELD(heartbeat_count, 0), MASTER_FIELD(heartbeat_interval_ms, 0),
        MASTER_FIELD(system_started, 0), MASTER_FIELD(function_switches, 0),
        MASTER_FIELD(tire_size_tenths_inch, ZA_PROTO_VALUE_U16), MASTER_FIELD(reduction_ratio_tenths, ZA_PROTO_VALUE_U16),
        MASTER_FIELD(utc_time, ZA_PROTO_VALUE_U32), MASTER_FIELD(total_distance, ZA_PROTO_VALUE_U32),
        MASTER_FIELD(tire_maintenance_km, ZA_PROTO_VALUE_U32), MASTER_FIELD(oil_maintenance_km, ZA_PROTO_VALUE_U32),
        MASTER_FIELD(oil_filter_maintenance_km, ZA_PROTO_VALUE_U32), MASTER_FIELD(cabin_filter_maintenance_km, ZA_PROTO_VALUE_U32)
    };
#undef MASTER_FIELD
    unsigned i;
    if (za_proto_master_decode(frame, &delta) != ZA_PROTO_OK) { return; }
    s->master_updated = delta.present;
    s->master_changed = 0;
    for (i = 0; i < ZA_PROTO_MASTER_FIELD_COUNT; ++i)
    {
        uint16_t bit = (uint16_t)(1u << i);
        uint8_t *previous = (uint8_t *)&s->master + members[i].offset;
        const uint8_t *value = (const uint8_t *)&delta + members[i].offset;
        size_t width = members[i].size + (i >= 4u ? 3u : 0u); /* KEY05 includes type and ID. */
        if (!(delta.present & bit)) { continue; }
        if (!(s->master.present & bit) || s->master.lengths[i] != delta.lengths[i] ||
            memcmp(previous, value, members[i].size) ||
            (i >= 4u && s->master.value_types[i-4u] != delta.value_types[i-4u])) { s->master_changed |= bit; }
        memcpy(previous, value, members[i].size);
        if (i >= 4u) { s->master.value_types[i-4u] = delta.value_types[i-4u]; }
        s->master.lengths[i] = delta.lengths[i];
        s->master_received_at_ms[i] = s->now_ms;
        if (delta.lengths[i] == width && (i < 4u || delta.value_types[i-4u] == members[i].type)) { s->master_valid |= bit; }
        else { s->master_valid &= (uint16_t)~bit; }
    }
    s->master.present |= delta.present;
    if (delta.present) { ++s->master_revision; }
}
static void merge_sensor(za_proto_service_t *s, const za_proto_frame_t *frame)
{
    za_proto_sensor_t delta;
    if (za_proto_sensor_decode(frame, &delta) != ZA_PROTO_OK) { return; }
    s->sensor_updated = delta.present;
    s->sensor_changed = 0;
    if (delta.present)
    {
        if (!s->sensor.present || s->sensor.lengths[0] != delta.lengths[0] ||
            s->sensor.light_lux != delta.light_lux) { s->sensor_changed = 1; }
        s->sensor = delta;
        s->sensor_valid = delta.lengths[0] == 4u ? 1u : 0u;
        s->sensor_received_at_ms = s->now_ms;
        ++s->sensor_revision;
    }
}
static void cache_sub_mcu(za_proto_service_t *s, const za_proto_item_t *item)
{
    za_proto_sub_mcu_version_t value;
    za_proto_sub_mcu_slot_t *slot = NULL, *empty = NULL;
    size_t i;
    if (!s->config.sub_mcu_capacity) { return; }
    if (za_proto_canbox_sub_mcu_decode(item, &value) != ZA_PROTO_OK || !value.content_valid) { return; }
    for (i = 0; i < s->config.sub_mcu_capacity; ++i)
    {
        za_proto_sub_mcu_slot_t *candidate = &s->config.sub_mcu_slots[i];
        if (candidate->mcu_id == value.mcu_id) { slot = candidate; break; }
        if (!candidate->mcu_id && !empty) { empty = candidate; }
    }
    if (!slot) { slot = empty; }
    if (!slot) { ++s->stats.sub_mcu_drops; return; }
    slot->mcu_id = value.mcu_id;
    slot->version_length = value.version_length;
    memset(slot->version, 0, sizeof(slot->version));
    if (value.version_length) { memcpy(slot->version, value.version, value.version_length); }
    slot->received_at_ms = s->now_ms;
    ++s->stats.sub_mcu_updates;
}
static void merge_canbox(za_proto_service_t *s, const za_proto_frame_t *frame)
{
    za_proto_canbox_t delta;
    za_proto_iterator_t it;
    za_proto_item_t item;
    unsigned i;
    if (za_proto_canbox_decode(frame, &delta) != ZA_PROTO_OK) { return; }
    for (i = 0; i < 4; ++i)
    {
        if (!(delta.present & (1u << i))) { continue; }
        s->canbox.lengths[i] = delta.lengths[i];
        if (i == 0) { s->canbox.vendor_id = delta.vendor_id; }
        else if (i == 1) { s->canbox.model_id = delta.model_id; }
        else if (i == 2) { memcpy(s->canbox.version, delta.version, sizeof(delta.version)); }
        else { memcpy(s->canbox.firmware_name, delta.firmware_name, sizeof(delta.firmware_name)); }
    }
    s->canbox.present |= delta.present;
    if (s->config.sub_mcu_capacity && za_proto_iterator_init(&it, frame) == ZA_PROTO_OK)
    {
        while (za_proto_iterator_next(&it, &item) == ZA_PROTO_OK)
        {
            if (item.key == ZA_PROTO_C_SUB_MCU_VERSION) { cache_sub_mcu(s, &item); }
        }
    }
}
static void button_event(za_proto_service_t *s, uint8_t id, const uint8_t *data)
{
    za_proto_event_t event;
    int deliver = 0;
    uint8_t *sequence_valid = s->frame_rx_busy ? &s->frame_sequence_valid : &s->sequence_valid;
    uint8_t *last_sequence = s->frame_rx_busy ? &s->frame_last_sequence : &s->last_sequence;
    state_lock(s);
    if (!*sequence_valid || *last_sequence != data[2])
    {
        *sequence_valid = 1;
        *last_sequence = data[2];
        ++s->stats.button_events;
        event.frame_id = id; event.button = data[0];
        event.action = data[1]; event.sequence = data[2]; event.revision = s->revision;
        if (s->config.on_event) { deliver = 1; }
        else if (s->event_count < s->config.event_capacity)
        {
            size_t index = (s->event_head + s->event_count) % s->config.event_capacity;
            s->config.events[index] = event;
            ++s->event_count;
        }
        else { ++s->stats.event_drops; }
    }
    state_unlock(s);
    if (deliver) { s->config.on_event(s->config.user, &event); }
}
static void receive_frame(void *user, const za_proto_frame_t *frame)
{
    za_proto_service_t *s = (za_proto_service_t *)user;
    za_proto_iterator_t it;
    za_proto_item_t item;
    state_lock(s);
    ++s->stats.frames;
    s->stats.last_frame_id = frame->id;
    if (frame->command == ZA_PROTO_CMD_VEHICLE) { merge_vehicle(s, frame); }
    else if (frame->command == ZA_PROTO_CMD_CANBOX) { merge_canbox(s, frame); }
    else if (frame->command == ZA_PROTO_CMD_SENSOR) { merge_sensor(s, frame); }
    else if (frame->command == ZA_PROTO_CMD_MASTER) { merge_master(s, frame); }
    state_unlock(s);
    /* Commit all fields before events, independently of their TLV order. */
    if (frame->command == ZA_PROTO_CMD_VEHICLE)
    {
        (void)za_proto_iterator_init(&it, frame);
        while (za_proto_iterator_next(&it, &item) == ZA_PROTO_OK)
        {
            if (item.key == ZA_PROTO_V_BUTTON_EVENT && item.length == 3)
            {
                button_event(s, frame->id, item.value);
            }
        }
    }
    if (frame->command == ZA_PROTO_CMD_MASTER && s->config.on_master_event)
    {
        (void)za_proto_iterator_init(&it, frame);
        while (za_proto_iterator_next(&it, &item) == ZA_PROTO_OK)
        {
            za_proto_master_event_t event;
            if (item.key == ZA_PROTO_M_EVENT && za_proto_master_event_decode(&item, &event) == ZA_PROTO_OK && event.content_valid)
                { s->config.on_master_event(s->config.user, &event); }
        }
    }
    if (s->config.on_frame) { s->config.on_frame(s->config.user, frame); }
}
static void receive_error(void *user, za_proto_result_t error)
{
    za_proto_service_t *s = (za_proto_service_t *)user;
    state_lock(s);
    if (error == ZA_PROTO_ERR_CRC) { ++s->stats.crc_errors; }
    else if (error == ZA_PROTO_ERR_ENCRYPTION || error == ZA_PROTO_ERR_DECRYPT) { ++s->stats.encrypted_frames; }
    else if (error == ZA_PROTO_ERR_TIMEOUT) { ++s->stats.timeouts; }
    else { ++s->stats.length_errors; }
    state_unlock(s);
    if (s->config.on_error) { s->config.on_error(s->config.user, error); }
}
za_proto_result_t za_proto_service_init(za_proto_service_t *s, const za_proto_service_config_t *config)
{
    za_proto_result_t result;
    if (!s || !config || (!!config->lock != !!config->unlock) ||
        (!!config->tx_lock != !!config->tx_unlock) ||
        (config->event_capacity && !config->events) ||
        (config->sub_mcu_capacity && !config->sub_mcu_slots) ||
        config->sub_mcu_capacity > SIZE_MAX / sizeof(za_proto_sub_mcu_slot_t)) { return ZA_PROTO_ERR_ARGUMENT; }
    /* Do not publish a partially initialized configuration on init failure. */
    if (!config->rx_buffer || config->rx_capacity < ZA_PROTO_FRAME_OVERHEAD) { return ZA_PROTO_ERR_ARGUMENT; }
    memset(s, 0, sizeof(*s));
    s->config = *config;
    if (config->sub_mcu_capacity)
    {
        memset(config->sub_mcu_slots, 0, config->sub_mcu_capacity * sizeof(za_proto_sub_mcu_slot_t));
    }
    result = za_proto_parser_init(&s->parser, config->rx_buffer, config->rx_capacity,
        config->crypto, receive_frame, receive_error, s);
    return result;
}
za_proto_result_t za_proto_service_bind_sync(za_proto_service_t *s, za_proto_sync_fn lock, za_proto_sync_fn unlock, void *user)
{
    if (!s || (!!lock != !!unlock) || rx_busy(s)) { return ZA_PROTO_ERR_ARGUMENT; }
    s->config.lock = lock; s->config.unlock = unlock; s->config.sync_user = user;
    return ZA_PROTO_OK;
}
za_proto_result_t za_proto_service_bind_transport(za_proto_service_t *s, za_proto_write_fn write,
    za_proto_sync_fn lock, za_proto_sync_fn unlock, void *user)
{
    if (!s || (!!lock != !!unlock) || rx_busy(s)) { return ZA_PROTO_ERR_ARGUMENT; }
    s->config.write = write; s->config.tx_lock = lock;
    s->config.tx_unlock = unlock; s->config.tx_user = user;
    return ZA_PROTO_OK;
}
za_proto_result_t za_proto_service_feed(za_proto_service_t *s, const uint8_t *bytes, size_t length, uint32_t now_ms)
{
    if (!s || (!bytes && length)) { return ZA_PROTO_ERR_ARGUMENT; }
    if (rx_busy(s)) { return ZA_PROTO_ERR_BUSY; }
    state_lock(s);
    s->now_ms = now_ms;
    if (length) { s->last_rx_ms = now_ms; }
    state_unlock(s);
    return za_proto_parser_feed(&s->parser, bytes, length, NULL);
}
za_proto_result_t za_proto_service_receive_frame(za_proto_service_t *s,
    const uint8_t *bytes, size_t length, uint32_t now_ms)
{
    za_proto_frame_t frame;
    za_proto_result_t result;
    if (!s || !bytes || !s->parser.buffer) { return ZA_PROTO_ERR_ARGUMENT; }
    if (rx_busy(s)) { return ZA_PROTO_ERR_BUSY; }

    s->frame_rx_busy = 1;
    state_lock(s); s->now_ms = now_ms; state_unlock(s);
    result = za_proto_frame_decode(bytes, length, &s->parser.crypto, &frame);
    if (result == ZA_PROTO_OK) { receive_frame(s, &frame); }
    else { receive_error(s, result); }
    s->frame_rx_busy = 0;
    return result;
}
za_proto_result_t za_proto_service_tick(za_proto_service_t *s, uint32_t now_ms)
{
    if (!s) { return ZA_PROTO_ERR_ARGUMENT; }
    if (rx_busy(s)) { return ZA_PROTO_ERR_BUSY; }
    state_lock(s); s->now_ms = now_ms; state_unlock(s);
    if (s->parser.used && s->config.idle_timeout_ms &&
        (uint32_t)(now_ms - s->last_rx_ms) >= s->config.idle_timeout_ms)
    {
        return za_proto_parser_expire(&s->parser);
    }
    return ZA_PROTO_OK;
}
za_proto_result_t za_proto_service_get_vehicle(const za_proto_service_t *s, za_proto_vehicle_snapshot_t *out)
{
    uint32_t now;
    unsigned i;
    if (!s || !out) { return ZA_PROTO_ERR_ARGUMENT; }
    state_lock(s);
    now = clock_now(s);
    out->value = s->vehicle; out->valid = s->valid;
    out->updated = s->updated; out->changed = s->changed; out->revision = s->revision;
    out->vehicle_age_ms = s->vehicle.present ? now - s->last_vehicle_ms : UINT32_MAX;
    for (i = 0; i < ZA_PROTO_VEHICLE_KEY_COUNT; ++i)
    {
        out->age_ms[i] = (s->vehicle.present & ZA_PROTO_V_PRESENT(i + 1u)) ?
            now - s->received_at_ms[i] : UINT32_MAX;
    }
    state_unlock(s);
    return ZA_PROTO_OK;
}
za_proto_result_t za_proto_service_get_master(const za_proto_service_t *s, za_proto_master_snapshot_t *out)
{
    unsigned i;
    uint32_t now;
    if (!s || !out) { return ZA_PROTO_ERR_ARGUMENT; }
    state_lock(s);
    now = clock_now(s);
    out->value = s->master; out->valid = s->master_valid;
    out->updated = s->master_updated; out->changed = s->master_changed;
    out->revision = s->master_revision;
    for (i = 0; i < ZA_PROTO_MASTER_FIELD_COUNT; ++i)
    {
        out->age_ms[i] = (s->master.present & (1u << i)) ?
            now - s->master_received_at_ms[i] : UINT32_MAX;
    }
    state_unlock(s);
    return ZA_PROTO_OK;
}
za_proto_result_t za_proto_service_get_sensor(const za_proto_service_t *s, za_proto_sensor_snapshot_t *out)
{
    if (!s || !out) { return ZA_PROTO_ERR_ARGUMENT; }
    state_lock(s);
    out->value = s->sensor;
    out->valid = s->sensor_valid;
    out->updated = s->sensor_updated;
    out->changed = s->sensor_changed;
    out->revision = s->sensor_revision;
    out->light_age_ms = s->sensor.present ? clock_now(s) - s->sensor_received_at_ms : UINT32_MAX;
    state_unlock(s);
    return ZA_PROTO_OK;
}
za_proto_result_t za_proto_service_get_sub_mcu(const za_proto_service_t *s, uint8_t mcu_id, za_proto_sub_mcu_snapshot_t *out)
{
    size_t i;
    za_proto_result_t result = ZA_PROTO_DONE;
    if (!s || !out || !mcu_id) { return ZA_PROTO_ERR_ARGUMENT; }
    state_lock(s);
    if (!s->config.sub_mcu_capacity) { result = ZA_PROTO_ERR_CAPACITY; }
    for (i = 0; i < s->config.sub_mcu_capacity; ++i)
    {
        const za_proto_sub_mcu_slot_t *slot = &s->config.sub_mcu_slots[i];
        if (slot->mcu_id != mcu_id) { continue; }
        out->mcu_id = slot->mcu_id;
        out->version_length = slot->version_length;
        memcpy(out->version, slot->version, sizeof(out->version));
        out->age_ms = clock_now(s) - slot->received_at_ms;
        result = ZA_PROTO_OK;
        break;
    }
    state_unlock(s);
    return result;
}
za_proto_result_t za_proto_service_get_canbox(const za_proto_service_t *s, za_proto_canbox_t *out)
{
    if (!s || !out) { return ZA_PROTO_ERR_ARGUMENT; }
    state_lock(s); *out = s->canbox; state_unlock(s);
    return ZA_PROTO_OK;
}
za_proto_result_t za_proto_service_get_stats(const za_proto_service_t *s, za_proto_service_stats_t *out)
{
    if (!s || !out) { return ZA_PROTO_ERR_ARGUMENT; }
    state_lock(s); *out = s->stats; state_unlock(s);
    return ZA_PROTO_OK;
}
int za_proto_vehicle_field_ok(const za_proto_vehicle_snapshot_t *s, uint8_t key)
{
    return s && key >= 1u && key <= ZA_PROTO_VEHICLE_KEY_COUNT && (s->valid & ZA_PROTO_V_PRESENT(key)) != 0;
}
int za_proto_vehicle_field_fresh(const za_proto_vehicle_snapshot_t *s, uint8_t key, uint32_t max_age_ms)
{
    return za_proto_vehicle_field_ok(s, key) && s->age_ms[key - 1u] <= max_age_ms;
}
za_proto_result_t za_proto_service_poll_event(za_proto_service_t *s, za_proto_event_t *out)
{
    za_proto_result_t result = ZA_PROTO_DONE;
    if (!s || !out) { return ZA_PROTO_ERR_ARGUMENT; }
    state_lock(s);
    if (s->event_count)
    {
        *out = s->config.events[s->event_head];
        s->event_head = (s->event_head + 1u) % s->config.event_capacity;
        --s->event_count; result = ZA_PROTO_OK;
    }
    state_unlock(s);
    return result;
}
za_proto_result_t za_proto_service_send_items(za_proto_service_t *s, uint8_t command, const za_proto_item_t *items, size_t count)
{
    za_proto_result_t result = ZA_PROTO_OK;
    size_t used = 0, length = 0, i, sent = 0;
    uint8_t *buffer;
    if (!s || (!items && count) || !s->config.write) { return ZA_PROTO_ERR_ARGUMENT; }
    buffer = s->config.tx_buffer;
    if (!buffer || s->config.tx_capacity < ZA_PROTO_FRAME_OVERHEAD) { return ZA_PROTO_ERR_CAPACITY; }
    if (s->config.tx_lock) { s->config.tx_lock(s->config.tx_user); }
    /* Assemble in the TX payload region, then finalize through the one codec. */
    for (i = 0; i < count && result == ZA_PROTO_OK; ++i)
    {
        result = za_proto_tlv_append(buffer + ZA_PROTO_HEADER_SIZE,
            s->config.tx_capacity - ZA_PROTO_FRAME_OVERHEAD, &used,
            items[i].key, items[i].value, items[i].length);
    }
    if (result == ZA_PROTO_OK && used > ZA_PROTO_MAX_PAYLOAD) { result = ZA_PROTO_ERR_LENGTH; }
    if (result == ZA_PROTO_OK)
    {
        result = za_proto_frame_encode(s->tx_id++, command, 0, buffer + ZA_PROTO_HEADER_SIZE,
            used, buffer, s->config.tx_capacity, &length);
        while (result == ZA_PROTO_OK && sent < length)
        {
            int written = s->config.write(s->config.tx_user, buffer + sent, length - sent);
            if (written <= 0 || (size_t)written > length - sent) { result = ZA_PROTO_ERR_IO; break; }
            sent += (size_t)written;
        }
    }
    if (s->config.tx_unlock) { s->config.tx_unlock(s->config.tx_user); }
    return result;
}
