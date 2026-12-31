#include "za_proto_codec.h"
#include <string.h>

uint16_t za_proto_read_u16le(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

uint32_t za_proto_read_u32le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void za_proto_write_u16le(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

void za_proto_write_u32le(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

uint16_t za_proto_crc16(const uint8_t *data, size_t length)
{
    uint16_t crc = 0xffffu;
    size_t i;
    unsigned int bit;
    for (i = 0; i < length; ++i)
    {
        crc ^= data[i];
        for (bit = 0; bit < 8u; ++bit)
        {
            crc = (uint16_t)((crc >> 1) ^ ((crc & 1u) ? 0xa001u : 0u));
        }
    }
    return crc;
}

const char *za_proto_result_string(za_proto_result_t r)
{
    switch (r)
    {
        case ZA_PROTO_OK:
            return "ok";
        case ZA_PROTO_DONE:
            return "end of items";
        case ZA_PROTO_ERR_ARGUMENT:
            return "invalid argument";
        case ZA_PROTO_ERR_CAPACITY:
            return "buffer too small";
        case ZA_PROTO_ERR_HEADER:
            return "invalid header";
        case ZA_PROTO_ERR_LENGTH:
            return "invalid frame length";
        case ZA_PROTO_ERR_CRC:
            return "CRC mismatch";
        case ZA_PROTO_ERR_ENCRYPTION:
            return "unsupported encryption or missing decrypt adapter";
        case ZA_PROTO_ERR_DECRYPT:
            return "decrypt failed";
        case ZA_PROTO_ERR_TLV:
            return "malformed KEY packet";
        case ZA_PROTO_ERR_KEY_LENGTH:
            return "KEY length exceeds one-byte wire length";
        case ZA_PROTO_ERR_COMMAND:
            return "command or KEY mismatch";
        case ZA_PROTO_ERR_TIMEOUT:
            return "incomplete frame expired";
        case ZA_PROTO_ERR_BUSY:
            return "parser reentry";
        case ZA_PROTO_ERR_IO:
            return "transport write failed";
        default:
            return "unknown error";
    }
}

za_proto_result_t za_proto_iterator_init(za_proto_iterator_t *it, const za_proto_frame_t *f)
{
    if (!it || !f || (!f->payload && f->payload_length))
    {
        return ZA_PROTO_ERR_ARGUMENT;
    }
    it->payload = f->payload;
    it->length = f->payload_length;
    it->offset = 0;
    return ZA_PROTO_OK;
}

za_proto_result_t za_proto_iterator_next(za_proto_iterator_t *it, za_proto_item_t *item)
{
    size_t n;
    za_proto_item_t value;
    if (!it || !item || (!it->payload && it->length) || it->offset > it->length)
    {
        return ZA_PROTO_ERR_ARGUMENT;
    }
    if (it->offset == it->length)
    {
        return ZA_PROTO_DONE;
    }
    if (it->length - it->offset < 2u)
    {
        return ZA_PROTO_ERR_TLV;
    }
    value.key = it->payload[it->offset];
    value.length = it->payload[it->offset + 1u];
    n = value.length;
    if (n > it->length - it->offset - 2u)
    {
        return ZA_PROTO_ERR_TLV;
    }
    value.value = it->payload + it->offset + 2u;
    it->offset += n + 2u;
    *item = value;
    return ZA_PROTO_OK;
}

static za_proto_result_t validate(const za_proto_frame_t *f)
{
    za_proto_iterator_t it;
    za_proto_item_t item;
    za_proto_result_t r = za_proto_iterator_init(&it, f);
    if (r != ZA_PROTO_OK)
    {
        return r;
    }
    while ((r = za_proto_iterator_next(&it, &item)) == ZA_PROTO_OK)
    {
        /* 仅按线上长度推进，不对 KEY 设置固定业务长度。 */
    }
    return r == ZA_PROTO_DONE ? ZA_PROTO_OK : r;
}

za_proto_result_t za_proto_frame_decode(
    const uint8_t *raw, size_t length, const za_proto_crypto_t *crypto, za_proto_frame_t *frame)
{
    za_proto_frame_t f;
    za_proto_result_t r;
    size_t n;
    size_t plain_length = 0;
    if (!raw || !frame)
    {
        return ZA_PROTO_ERR_ARGUMENT;
    }
    if (length < ZA_PROTO_FRAME_OVERHEAD)
    {
        return ZA_PROTO_ERR_LENGTH;
    }
    if (raw[0] != 0x5au || raw[1] != 0x4fu)
    {
        return ZA_PROTO_ERR_HEADER;
    }
    n = za_proto_read_u16le(raw + 5);
    if (n != length - ZA_PROTO_FRAME_OVERHEAD)
    {
        return ZA_PROTO_ERR_LENGTH;
    }
    if (za_proto_crc16(raw, length - 2u) != za_proto_read_u16le(raw + length - 2u))
    {
        return ZA_PROTO_ERR_CRC;
    }
    if (raw[4] > 1u)
    {
        return ZA_PROTO_ERR_ENCRYPTION;
    }
    f.id = raw[2];
    f.command = raw[3];
    f.encrypted = raw[4];
    f.raw = raw;
    f.raw_length = length;
    f.payload = raw + ZA_PROTO_HEADER_SIZE;
    f.payload_length = n;
    if (f.encrypted)
    {
        if (!crypto || !crypto->decrypt || !crypto->plaintext)
        {
            return ZA_PROTO_ERR_ENCRYPTION;
        }
        if (n == 0u || n % 16u != 0u)
        {
            return ZA_PROTO_ERR_LENGTH;
        }
        r = crypto->decrypt(crypto->user, f.payload, n, crypto->plaintext,
            crypto->plaintext_capacity, &plain_length);
        if (r != ZA_PROTO_OK || plain_length > crypto->plaintext_capacity || plain_length > n)
        {
            return ZA_PROTO_ERR_DECRYPT;
        }
        f.payload = crypto->plaintext;
        f.payload_length = plain_length;
    }
    r = validate(&f);
    if (r != ZA_PROTO_OK)
    {
        return r;
    }
    *frame = f;
    return ZA_PROTO_OK;
}

/* 业务结构体仅为便捷视图：短数值补零，长数值保留目标类型的低位。
 * 实际长度记录在 lengths，完整字节始终由迭代器提供。
 */
static uint32_t read_item_number(const za_proto_item_t *item, size_t width)
{
    uint32_t value = 0;
    size_t count = item->length < width ? item->length : width;
    size_t i;

    for (i = 0; i < count; ++i)
    {
        value |= (uint32_t)item->value[i] << (8u * i);
    }

    return value;
}

static void copy_item_bytes(const za_proto_item_t *item, uint8_t *out, size_t capacity)
{
    size_t count = item->length < capacity ? item->length : capacity;

    memset(out, 0, capacity);
    if (count)
    {
        memcpy(out, item->value, count);
    }
}

za_proto_result_t za_proto_vehicle_decode(const za_proto_frame_t *f, za_proto_vehicle_t *vehicle)
{
    za_proto_vehicle_t v;
    za_proto_iterator_t it;
    za_proto_item_t item;
    za_proto_result_t r;
    if (!f || !vehicle)
    {
        return ZA_PROTO_ERR_ARGUMENT;
    }
    if (f->command != ZA_PROTO_CMD_VEHICLE)
    {
        return ZA_PROTO_ERR_COMMAND;
    }
    r = validate(f);
    if (r != ZA_PROTO_OK)
    {
        return r;
    }
    memset(&v, 0, sizeof(v));
    r = za_proto_iterator_init(&it, f);
    if (r != ZA_PROTO_OK) { return r; }
    while (za_proto_iterator_next(&it, &item) == ZA_PROTO_OK)
    {
        if (item.key >= 1u && item.key <= ZA_PROTO_VEHICLE_KEY_COUNT)
        {
            v.present |= ZA_PROTO_V_PRESENT(item.key);
            v.lengths[item.key - 1u] = item.length;
        }
        switch (item.key)
        {
            case ZA_PROTO_V_SPEED:
                v.speed = (uint16_t)read_item_number(&item, sizeof(v.speed));
                break;
            case ZA_PROTO_V_GEAR:
                v.gear = (uint8_t)read_item_number(&item, sizeof(v.gear));
                break;
            case ZA_PROTO_V_LIGHTS:
                v.lights = (uint16_t)read_item_number(&item, sizeof(v.lights));
                break;
            case ZA_PROTO_V_DOORS:
                v.doors = (uint8_t)read_item_number(&item, sizeof(v.doors));
                break;
            case ZA_PROTO_V_ACC:
                v.acc = (uint8_t)read_item_number(&item, sizeof(v.acc));
                break;
            case ZA_PROTO_V_BRAKE:
                v.brake = (uint8_t)read_item_number(&item, sizeof(v.brake));
                break;
            case ZA_PROTO_V_SEATBELT:
                v.seatbelt = (uint8_t)read_item_number(&item, sizeof(v.seatbelt));
                break;
            case ZA_PROTO_V_HOLD:
                v.hold = (uint8_t)read_item_number(&item, sizeof(v.hold));
                break;
            case ZA_PROTO_V_TIMESTAMP:
                v.timestamp = read_item_number(&item, sizeof(v.timestamp));
                break;
            case ZA_PROTO_V_TOTAL_DISTANCE:
                v.total_distance = read_item_number(&item, sizeof(v.total_distance));
                break;
            case ZA_PROTO_V_TRIP_DISTANCE:
                v.trip_distance = read_item_number(&item, sizeof(v.trip_distance));
                v.trip_distance_b = item.length == 8u ? za_proto_read_u32le(item.value + 4) : 0;
                break;
            case ZA_PROTO_V_TOTAL_ENERGY:
                v.total_energy = read_item_number(&item, sizeof(v.total_energy));
                break;
            case ZA_PROTO_V_TRIP_ENERGY:
                v.trip_energy = read_item_number(&item, sizeof(v.trip_energy));
                v.trip_energy_b = item.length == 8u ? za_proto_read_u32le(item.value + 4) : 0;
                break;
            case ZA_PROTO_V_RANGE:
                v.range = read_item_number(&item, sizeof(v.range));
                break;
            case ZA_PROTO_V_LEVEL:
                v.level = item.length == 2u ? za_proto_read_u16le(item.value) : 0;
                break;
            case ZA_PROTO_V_DRIVE_MODE:
                v.drive_mode = (uint8_t)read_item_number(&item, sizeof(v.drive_mode));
                break;
            case ZA_PROTO_V_TIRE_PRESSURE:
                copy_item_bytes(&item, v.tire_pressure, sizeof(v.tire_pressure));
                break;
            case ZA_PROTO_V_TIRE_TEMPERATURE:
                copy_item_bytes(&item, v.tire_temperature, sizeof(v.tire_temperature));
                break;
            case ZA_PROTO_V_CABIN_TEMPERATURE:
                v.cabin_temperature_raw =
                    (uint16_t)read_item_number(&item, sizeof(v.cabin_temperature_raw));
                break;
            case ZA_PROTO_V_LANE_WARNING:
                v.lane_warning = (uint8_t)read_item_number(&item, sizeof(v.lane_warning));
                break;
            case ZA_PROTO_V_HANDBRAKE:
                v.handbrake = (uint8_t)read_item_number(&item, sizeof(v.handbrake));
                break;
            case ZA_PROTO_V_RPM:
                v.rpm_raw = (uint8_t)read_item_number(&item, sizeof(v.rpm_raw));
                break;
            case ZA_PROTO_V_WATER_TEMPERATURE:
            {
                uint32_t raw = read_item_number(&item, 2);
                v.water_temperature_raw = (int16_t)((int32_t)raw - ((raw & 0x8000u) ? 65536 : 0));
                break;
            }
            case ZA_PROTO_V_FAULTS:
                copy_item_bytes(&item, v.faults, sizeof(v.faults));
                break;
            case ZA_PROTO_V_WARNINGS:
                copy_item_bytes(&item, v.warnings, sizeof(v.warnings));
                break;
            case ZA_PROTO_V_SYSTEM_STATE:
                copy_item_bytes(&item, v.system_state, sizeof(v.system_state));
                break;
            case ZA_PROTO_V_BUTTON_EVENT:
                copy_item_bytes(&item, v.button_event, sizeof(v.button_event));
                break;
            case ZA_PROTO_V_BATTERY_LEVEL:
                v.battery_level = (uint8_t)read_item_number(&item, sizeof(v.battery_level));
                break;
            case ZA_PROTO_V_CRUISE_CONTROL:
                v.cruise_switch = (uint8_t)read_item_number(&item, 1);
                v.cruise_speed = (uint16_t)(read_item_number(&item, 3) >> 8);
                break;
            case ZA_PROTO_V_OUTSIDE_TEMPERATURE:
            {
                uint32_t raw = read_item_number(&item, 2);
                v.outside_temperature_raw = (int16_t)((int32_t)raw - ((raw & 0x8000u) ? 65536 : 0));
                break;
            }
            case ZA_PROTO_V_MAIN_BATTERY_VOLTAGE:
                v.main_battery_voltage_mv = read_item_number(&item, sizeof(v.main_battery_voltage_mv));
                break;
            case ZA_PROTO_V_MAIN_BATTERY_CURRENT:
                v.main_battery_current_raw = read_item_number(&item, sizeof(v.main_battery_current_raw));
                break;
            case ZA_PROTO_V_FAULT_CODE:
                v.fault_level = 0;
                v.fault_type = 0;
                v.fault_code = 0;
                if (item.length == ZA_PROTO_FAULT_CODE_LENGTH)
                {
                    uint32_t raw_code = za_proto_read_u32le(item.value + 3);
                    v.fault_level = item.value[0];
                    v.fault_type = za_proto_read_u16le(item.value + 1);
                    v.fault_code = raw_code <= INT32_MAX ? (int32_t)raw_code : -1 - (int32_t)(UINT32_MAX - raw_code);
                }
                break;
            case ZA_PROTO_V_DAY_NIGHT:
                v.day_night = (uint8_t)read_item_number(&item, sizeof(v.day_night));
                break;
            case ZA_PROTO_V_AVERAGE_SPEED:
                v.average_speed_raw = (uint16_t)read_item_number(&item, sizeof(v.average_speed_raw));
                break;
            case ZA_PROTO_V_DYNAMIC_ENERGY:
                v.dynamic_energy = read_item_number(&item, sizeof(v.dynamic_energy));
                break;
            case ZA_PROTO_V_TIRE_MAINTENANCE:
                v.tire_maintenance_km = read_item_number(&item, sizeof(v.tire_maintenance_km));
                break;
            case ZA_PROTO_V_OIL_MAINTENANCE:
                v.oil_maintenance_km = read_item_number(&item, sizeof(v.oil_maintenance_km));
                break;
            case ZA_PROTO_V_OIL_FILTER_MAINTENANCE:
                v.oil_filter_maintenance_km = read_item_number(&item, sizeof(v.oil_filter_maintenance_km));
                break;
            case ZA_PROTO_V_CABIN_FILTER_MAINTENANCE:
                v.cabin_filter_maintenance_km = read_item_number(&item, sizeof(v.cabin_filter_maintenance_km));
                break;
            case ZA_PROTO_V_CHARGING:
            {
                uint8_t bytes[9];
                copy_item_bytes(&item, bytes, sizeof(bytes));
                v.charging.state = bytes[0];
                v.charging.voltage_mv = za_proto_read_u32le(bytes + 1);
                v.charging.current_ma = za_proto_read_u32le(bytes + 5);
                break;
            }
            default:
                break;
        }
    }
    *vehicle = v;
    return ZA_PROTO_OK;
}

za_proto_result_t za_proto_master_decode(const za_proto_frame_t *f, za_proto_master_t *master)
{
    za_proto_master_t value;
    za_proto_iterator_t it;
    za_proto_item_t item;
    za_proto_result_t result;
    if (!f || !master)
    {
        return ZA_PROTO_ERR_ARGUMENT;
    }
    if (f->command != ZA_PROTO_CMD_MASTER)
    {
        return ZA_PROTO_ERR_COMMAND;
    }
    result = validate(f);
    if (result != ZA_PROTO_OK)
    {
        return result;
    }
    memset(&value, 0, sizeof(value));
    result = za_proto_iterator_init(&it, f);
    if (result != ZA_PROTO_OK)
    {
        return result;
    }
    while (za_proto_iterator_next(&it, &item) == ZA_PROTO_OK)
    {
        if (item.key == ZA_PROTO_M_VALUE)
        {
            za_proto_master_value_t v;
            if (za_proto_master_value_decode(&item, &v) == ZA_PROTO_OK &&
                v.id >= ZA_PROTO_VALUE_TIRE_SIZE && v.id <= ZA_PROTO_VALUE_CABIN_FILTER_MAINTENANCE)
            {
                unsigned index = 4u + (v.id - 1u);
                za_proto_item_t data = {0, v.data_length, v.data};
                value.present |= (uint16_t)(1u << index);
                value.lengths[index] = item.length;
                value.value_types[v.id - 1u] = v.type;
                switch (v.id)
                {
                    case ZA_PROTO_VALUE_TIRE_SIZE:
                        value.tire_size_tenths_inch = (uint16_t)read_item_number(&data, 2);
                        break;
                    case ZA_PROTO_VALUE_REDUCTION_RATIO:
                        value.reduction_ratio_tenths = (uint16_t)read_item_number(&data, 2);
                        break;
                    case ZA_PROTO_VALUE_UTC_TIME:
                        value.utc_time = read_item_number(&data, 4);
                        break;
                    case ZA_PROTO_VALUE_TOTAL_DISTANCE:
                        value.total_distance = read_item_number(&data, 4);
                        break;
                    case ZA_PROTO_VALUE_TIRE_MAINTENANCE:
                        value.tire_maintenance_km = read_item_number(&data, 4);
                        break;
                    case ZA_PROTO_VALUE_OIL_MAINTENANCE:
                        value.oil_maintenance_km = read_item_number(&data, 4);
                        break;
                    case ZA_PROTO_VALUE_OIL_FILTER_MAINTENANCE:
                        value.oil_filter_maintenance_km = read_item_number(&data, 4);
                        break;
                    case ZA_PROTO_VALUE_CABIN_FILTER_MAINTENANCE:
                        value.cabin_filter_maintenance_km = read_item_number(&data, 4);
                        break;
                }
            }
        }
        else if (item.key >= 1u && item.key <= 4u)
        {
            value.present |= (uint16_t)(1u << (item.key - 1u));
            value.lengths[item.key - 1u] = item.length;
            if (item.key == ZA_PROTO_M_HEARTBEAT)
            {
                value.heartbeat_count = read_item_number(&item, 4);
            }
            else if (item.key == ZA_PROTO_M_HEARTBEAT_INTERVAL)
            {
                value.heartbeat_interval_ms = read_item_number(&item, 4);
            }
            else if (item.key == ZA_PROTO_M_SYSTEM_STARTED)
            {
                value.system_started = (uint8_t)read_item_number(&item, 1);
            }
            else { copy_item_bytes(&item, value.function_switches, sizeof(value.function_switches)); }
        }
    }
    *master = value;
    return ZA_PROTO_OK;
}

za_proto_result_t za_proto_master_value_decode(const za_proto_item_t *item, za_proto_master_value_t *out)
{
    static const uint8_t widths[] = {0,1,1,2,2,4,4,8,8};
    za_proto_master_value_t v;
    if (!item || !out || item->key != ZA_PROTO_M_VALUE || (item->length && !item->value))
        { return ZA_PROTO_ERR_ARGUMENT; }
    memset(&v, 0, sizeof(v)); v.raw = *item;
    if (item->length >= 3u)
    {
        v.type = item->value[0]; v.id = za_proto_read_u16le(item->value + 1);
        v.data_length = (uint8_t)(item->length - 3u); v.data = item->value + 3;
        v.content_valid = v.type < sizeof(widths) &&
            (v.type == ZA_PROTO_VALUE_BYTES || v.data_length == widths[v.type]);
        if (v.id == ZA_PROTO_VALUE_TIRE_SIZE || v.id == ZA_PROTO_VALUE_REDUCTION_RATIO)
        {
            v.content_valid = v.content_valid && v.type == ZA_PROTO_VALUE_U16;
        }
        else if (v.id >= ZA_PROTO_VALUE_UTC_TIME && v.id <= ZA_PROTO_VALUE_CABIN_FILTER_MAINTENANCE)
        {
            v.content_valid = v.content_valid && v.type == ZA_PROTO_VALUE_U32;
        }
    }
    *out = v; return ZA_PROTO_OK;
}
za_proto_result_t za_proto_master_event_decode(const za_proto_item_t *item, za_proto_master_event_t *out)
{
    za_proto_master_event_t v;
    if (!item || !out || item->key != ZA_PROTO_M_EVENT || (item->length && !item->value))
        { return ZA_PROTO_ERR_ARGUMENT; }
    memset(&v, 0, sizeof(v)); v.raw = *item;
    if (item->length == 3u)
    {
        v.id = za_proto_read_u16le(item->value); v.state = item->value[2]; v.content_valid = 1;
    }
    *out = v; return ZA_PROTO_OK;
}

za_proto_result_t za_proto_sensor_decode(const za_proto_frame_t *f, za_proto_sensor_t *sensor)
{
    za_proto_sensor_t value;
    za_proto_iterator_t it;
    za_proto_item_t item;
    za_proto_result_t result;
    if (!f || !sensor)
    {
        return ZA_PROTO_ERR_ARGUMENT;
    }
    if (f->command != ZA_PROTO_CMD_SENSOR)
    {
        return ZA_PROTO_ERR_COMMAND;
    }
    result = validate(f);
    if (result != ZA_PROTO_OK)
    {
        return result;
    }
    memset(&value, 0, sizeof(value));
    result = za_proto_iterator_init(&it, f);
    if (result != ZA_PROTO_OK)
    {
        return result;
    }
    while (za_proto_iterator_next(&it, &item) == ZA_PROTO_OK)
    {
        if (item.key == ZA_PROTO_S_LIGHT_LUX)
        {
            value.present |= 1u;
            value.lengths[0] = item.length;
            value.light_lux = read_item_number(&item, sizeof(value.light_lux));
        }
    }
    *sensor = value;
    return ZA_PROTO_OK;
}

za_proto_result_t za_proto_canbox_sub_mcu_decode(const za_proto_item_t *item, za_proto_sub_mcu_version_t *version)
{
    za_proto_sub_mcu_version_t value;
    if (!item || !version || item->key != ZA_PROTO_C_SUB_MCU_VERSION ||
        (!item->value && item->length))
    {
        return ZA_PROTO_ERR_ARGUMENT;
    }
    memset(&value, 0, sizeof(value));
    value.raw = *item;
    if (item->length)
    {
        value.mcu_id = item->value[0];
        value.version_length = (uint8_t)(item->length - 1u);
        value.version = item->value + 1;
        value.content_valid = value.mcu_id != 0;
    }
    *version = value;
    return ZA_PROTO_OK;
}

za_proto_result_t za_proto_canbox_decode(const za_proto_frame_t *f, za_proto_canbox_t *canbox)
{
    za_proto_canbox_t c;
    za_proto_iterator_t it;
    za_proto_item_t item;
    za_proto_result_t r;
    if (!f || !canbox)
    {
        return ZA_PROTO_ERR_ARGUMENT;
    }
    if (f->command != ZA_PROTO_CMD_CANBOX)
    {
        return ZA_PROTO_ERR_COMMAND;
    }
    r = validate(f);
    if (r != ZA_PROTO_OK)
    {
        return r;
    }
    memset(&c, 0, sizeof(c));
    r = za_proto_iterator_init(&it, f);
    if (r != ZA_PROTO_OK) { return r; }
    while (za_proto_iterator_next(&it, &item) == ZA_PROTO_OK)
    {
        if (item.key == ZA_PROTO_C_VENDOR)
        {
            c.present |= 1u;
            c.lengths[0] = item.length;
            c.vendor_id = (uint8_t)read_item_number(&item, sizeof(c.vendor_id));
        }
        if (item.key == ZA_PROTO_C_MODEL)
        {
            c.present |= 2u;
            c.lengths[1] = item.length;
            c.model_id = read_item_number(&item, sizeof(c.model_id));
        }
        if (item.key == ZA_PROTO_C_VERSION)
        {
            c.present |= 4u;
            c.lengths[2] = item.length;
            copy_item_bytes(&item, c.version, sizeof(c.version));
        }
        if (item.key == ZA_PROTO_C_FIRMWARE_NAME)
        {
            c.present |= 8u;
            c.lengths[3] = item.length;
            copy_item_bytes(&item, c.firmware_name, sizeof(c.firmware_name));
        }
    }
    *canbox = c;
    return ZA_PROTO_OK;
}

za_proto_result_t za_proto_upgrade_decode(const za_proto_item_t *item, za_proto_upgrade_t *upgrade)
{
    za_proto_upgrade_t u;

    if (!item || !upgrade || (!item->value && item->length))
    {
        return ZA_PROTO_ERR_ARGUMENT;
    }

    memset(&u, 0, sizeof(u));
    u.key = item->key;
    u.raw = *item;
    u.data = item->value;
    u.data_length = item->length;

    if (item->key == ZA_PROTO_U_PACKET_REQUEST)
    {
        u.packet_index_length = item->length < 4u ? item->length : 4u;
        u.packet_index = read_item_number(item, sizeof(u.packet_index));
        u.data_length = (size_t)item->length - u.packet_index_length;
        u.data = u.data_length ? item->value + u.packet_index_length : NULL;
    }

    if (item->key == ZA_PROTO_U_FILE_SIZE && item->length == 5)
    { u.mcu_id = item->value[0]; u.file_size = za_proto_read_u32le(item->value + 1); u.content_valid = 1; }
    else if (item->key == ZA_PROTO_U_CHUNK_SIZE && item->length == 1 && item->value[0] <= 248)
    { u.chunk_size = item->value[0] ? item->value[0] : 248; u.content_valid = 1; }
    else if (item->key == ZA_PROTO_U_PACKET_COUNT && item->length == 4)
    { u.packet_count = za_proto_read_u32le(item->value); u.content_valid = 1; }
    else if (item->key == ZA_PROTO_U_PACKET_REQUEST && item->length >= 4 && item->length <= 252)
    { u.content_valid = 1; }
    else if (item->key == ZA_PROTO_U_COMPLETE && item->length == 1 && item->value[0] <= 1)
    { u.completion = item->value[0]; u.content_valid = 1; }

    *upgrade = u;
    return ZA_PROTO_OK;
}

const char *za_proto_gear_name(uint8_t gear)
{
    static const char names[][4] = {
        "P", "R", "N",
        "D", "D1", "D2", "D3", "D4", "D5", "D6", "D7", "D8", "D9", "D10",
        "S", "S1", "S2", "S3", "S4", "S5", "S6", "S7", "S8", "S9", "S10",
        "M", "M1", "M2", "M3", "M4", "M5", "M6", "M7", "M8", "M9", "M10",
        "L", "L1", "L2", "L3", "L4", "L5", "L6", "L7", "L8", "L9", "L10"
    };
    return gear < sizeof(names) / sizeof(names[0]) ? names[gear] : NULL;
}

uint16_t za_proto_tire_pressure_mbar(uint8_t raw)
{
    return (uint16_t)(((uint32_t)raw * 1000u + 24u) / 49u);
}

int16_t za_proto_tire_temperature_c(uint8_t raw)
{
    return (int16_t)((int16_t)raw - 60);
}

za_proto_result_t za_proto_tlv_append(uint8_t *buffer, size_t capacity, size_t *used, uint8_t key,
    const uint8_t *value, size_t length)
{
    if (!buffer || !used || (!value && length))
    {
        return ZA_PROTO_ERR_ARGUMENT;
    }
    if (length > ZA_PROTO_MAX_KEY_LENGTH)
    {
        return ZA_PROTO_ERR_KEY_LENGTH;
    }
    if (*used > capacity || capacity - *used < length + 2u)
    {
        return ZA_PROTO_ERR_CAPACITY;
    }
    buffer[*used] = key;
    buffer[*used + 1u] = (uint8_t)length;
    if (length)
    {
        memcpy(buffer + *used + 2u, value, length);
    }
    *used += length + 2u;
    return ZA_PROTO_OK;
}

za_proto_result_t za_proto_frame_encode(uint8_t id, uint8_t command, uint8_t encrypted, const uint8_t *payload,
    size_t length, uint8_t *out, size_t capacity, size_t *out_length)
{
    if (!out || !out_length || (!payload && length))
    {
        return ZA_PROTO_ERR_ARGUMENT;
    }
    if (length > ZA_PROTO_MAX_PAYLOAD)
    {
        return ZA_PROTO_ERR_LENGTH;
    }
    if (encrypted > 1u)
    {
        return ZA_PROTO_ERR_ENCRYPTION;
    }
    if (encrypted && (length == 0u || length % 16u != 0u))
    {
        return ZA_PROTO_ERR_LENGTH;
    }
    if (capacity < ZA_PROTO_FRAME_OVERHEAD || length > capacity - ZA_PROTO_FRAME_OVERHEAD)
    {
        return ZA_PROTO_ERR_CAPACITY;
    }
    if (length)
    {
        memmove(out + ZA_PROTO_HEADER_SIZE, payload, length);
    }
    out[0] = 0x5a;
    out[1] = 0x4f;
    out[2] = id;
    out[3] = command;
    out[4] = encrypted;
    za_proto_write_u16le(out + 5, (uint16_t)length);
    za_proto_write_u16le(out + 7 + length, za_proto_crc16(out, 7u + length));
    *out_length = length + ZA_PROTO_FRAME_OVERHEAD;
    return ZA_PROTO_OK;
}

za_proto_result_t za_proto_parser_init(za_proto_parser_t *p, uint8_t *buffer, size_t capacity,
    const za_proto_crypto_t *crypto, za_proto_frame_fn on_frame, za_proto_error_fn on_error, void *user)
{
    if (!p || !buffer || capacity < ZA_PROTO_FRAME_OVERHEAD || !on_frame)
    {
        return ZA_PROTO_ERR_ARGUMENT;
    }
    memset(p, 0, sizeof(*p));
    p->buffer = buffer;
    p->capacity = capacity;
    if (crypto)
    {
        p->crypto = *crypto;
    }
    p->on_frame = on_frame;
    p->on_error = on_error;
    p->user = user;
    return ZA_PROTO_OK;
}

static void report(za_proto_parser_t *p, za_proto_result_t r)
{
    if (p->on_error)
    {
        p->on_error(p->user, r);
    }
}

static void drop(za_proto_parser_t *p, size_t n)
{
    p->used -= n;
    if (p->used)
    {
        memmove(p->buffer, p->buffer + n, p->used);
    }
}

static void process(za_proto_parser_t *p, size_t *frames)
{
    size_t n;
    size_t total;
    za_proto_frame_t frame;
    za_proto_result_t r;
    while (p->used)
    {
        if (p->buffer[0] != 0x5a)
        {
            drop(p, 1u);
            continue;
        }
        if (p->used < 2u)
        {
            return;
        }
        if (p->buffer[1] != 0x4f)
        {
            drop(p, 1u);
            continue;
        }
        if (p->used < ZA_PROTO_HEADER_SIZE)
        {
            return;
        }
        n = za_proto_read_u16le(p->buffer + 5);
        if (n > p->capacity - ZA_PROTO_FRAME_OVERHEAD)
        {
            report(p, ZA_PROTO_ERR_CAPACITY);
            drop(p, 1u);
            continue;
        }
        total = n + ZA_PROTO_FRAME_OVERHEAD;
        if (p->used < total)
        {
            return;
        }
        r = za_proto_frame_decode(p->buffer, total, &p->crypto, &frame);
        if (r == ZA_PROTO_OK)
        {
            p->on_frame(p->user, &frame);
            ++*frames;
            drop(p, total);
        }
        else
        {
            report(p, r);
            drop(p, r == ZA_PROTO_ERR_CRC ? 1u : total);
        }
    }
}

za_proto_result_t za_proto_parser_feed(za_proto_parser_t *p, const uint8_t *data, size_t length, size_t *frames)
{
    size_t i;
    size_t count = 0;
    if (!p || !p->buffer || !p->on_frame || p->capacity < ZA_PROTO_FRAME_OVERHEAD || (!data && length))
    {
        return ZA_PROTO_ERR_ARGUMENT;
    }
    if (p->busy)
    {
        return ZA_PROTO_ERR_BUSY;
    }
    p->busy = 1;
    for (i = 0; i < length; ++i)
    {
        /* process 每次返回时 used 必然小于 capacity。 */
        p->buffer[p->used++] = data[i];
        process(p, &count);
    }
    p->busy = 0;
    if (frames)
    {
        *frames = count;
    }
    return ZA_PROTO_OK;
}

za_proto_result_t za_proto_parser_reset(za_proto_parser_t *p)
{
    if (!p || !p->buffer)
    {
        return ZA_PROTO_ERR_ARGUMENT;
    }
    if (p->busy)
    {
        return ZA_PROTO_ERR_BUSY;
    }
    p->used = 0;
    return ZA_PROTO_OK;
}

za_proto_result_t za_proto_parser_expire(za_proto_parser_t *p)
{
    if (!p || !p->buffer)
    {
        return ZA_PROTO_ERR_ARGUMENT;
    }
    if (p->busy)
    {
        return ZA_PROTO_ERR_BUSY;
    }
    if (p->used)
    {
        p->busy = 1;
        p->used = 0;
        report(p, ZA_PROTO_ERR_TIMEOUT);
        p->busy = 0;
    }
    return ZA_PROTO_OK;
}
