#include "za_proto_codec.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define CHECK(x)                                                                                   \
    do                                                                                             \
    {                                                                                              \
        if (!(x))                                                                                  \
        {                                                                                          \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x);                                   \
            exit(1);                                                                               \
        }                                                                                          \
    }                                                                                              \
    while (0)
static const uint8_t golden[] = {0x5a, 0x4f, 0x12, 1, 0, 4, 0, 1, 2, 0x34, 0x12, 0x36, 0xc0};
static unsigned passed;
#define RUN(fn)                                                                                    \
    do                                                                                             \
    {                                                                                              \
        fn();                                                                                      \
        ++passed;                                                                                  \
        printf("PASS %s\n", #fn);                                                                  \
    }                                                                                              \
    while (0)

static void test_crc_and_golden(void)
{
    za_proto_frame_t f;
    za_proto_vehicle_t v;
    uint8_t out[32];
    size_t n = 0;
    CHECK(za_proto_crc16((const uint8_t *)"123456789", 9) == 0x4b37);
    CHECK(za_proto_frame_decode(golden, sizeof(golden), NULL, &f) == ZA_PROTO_OK);
    CHECK(f.id == 0x12 && f.command == 1 && f.encrypted == 0 && f.payload_length == 4);
    CHECK(za_proto_vehicle_decode(&f, &v) == ZA_PROTO_OK && v.speed == 0x1234 && v.present == 1);
    CHECK(za_proto_frame_encode(0x12, 1, 0, golden + 7, 4, out, sizeof(out), &n) == ZA_PROTO_OK);
    CHECK(n == sizeof(golden) && memcmp(out, golden, n) == 0);
    CHECK(za_proto_tire_pressure_mbar(113) == 2306 && za_proto_tire_temperature_c(96) == 36);
    CHECK(za_proto_tire_temperature_c(0) == -60 && za_proto_tire_temperature_c(255) == 195);
}

static void test_gear_names(void)
{
#define GEAR(g) {ZA_PROTO_GEAR_##g, #g}
    static const struct { uint8_t code; const char *name; } gears[] = {
        GEAR(P), GEAR(R), GEAR(N),
        GEAR(D), GEAR(D1), GEAR(D2), GEAR(D3), GEAR(D4), GEAR(D5), GEAR(D6), GEAR(D7), GEAR(D8), GEAR(D9), GEAR(D10),
        GEAR(S), GEAR(S1), GEAR(S2), GEAR(S3), GEAR(S4), GEAR(S5), GEAR(S6), GEAR(S7), GEAR(S8), GEAR(S9), GEAR(S10),
        GEAR(M), GEAR(M1), GEAR(M2), GEAR(M3), GEAR(M4), GEAR(M5), GEAR(M6), GEAR(M7), GEAR(M8), GEAR(M9), GEAR(M10),
        GEAR(L), GEAR(L1), GEAR(L2), GEAR(L3), GEAR(L4), GEAR(L5), GEAR(L6), GEAR(L7), GEAR(L8), GEAR(L9), GEAR(L10)
    };
#undef GEAR
    unsigned i;
    for (i = 0; i < sizeof(gears) / sizeof(gears[0]); ++i)
    {
        const char *name = za_proto_gear_name(gears[i].code);
        CHECK(gears[i].code == i && name != NULL && strcmp(name, gears[i].name) == 0);
    }
    CHECK(i == 0x2f && za_proto_gear_name(0x2f) == NULL && za_proto_gear_name(0xff) == NULL);
}

static void test_all_vehicle_fields(void)
{
    const uint8_t lengths[] = {2, 1, 2, 1, 1, 1, 1, 1, 4, 4, 4, 4, 4, 4, 2, 1, 4, 4, 2, 1, 1, 1, 2, 5, 5, 5, 3, 1, 3, 2, 4, 4, 7, 9, 1, 2, 4, 4, 4, 4, 4};
    uint8_t payload[256];
    uint8_t out[300];
    uint8_t value[9];
    size_t used = 0;
    size_t n = 0;
    unsigned key;
    za_proto_frame_t f;
    za_proto_vehicle_t v;
    for (key = 1; key <= sizeof(lengths); ++key)
    {
        memset(value, (int)key, sizeof(value));
        if (key == ZA_PROTO_V_LEVEL)
        {
            value[0] = 0x52;
            value[1] = 0x03;
        }
        CHECK(za_proto_tlv_append(
                  payload, sizeof(payload), &used, (uint8_t)key, value, lengths[key - 1]) == ZA_PROTO_OK);
    }
    CHECK(za_proto_frame_encode(255, 1, 0, payload, used, out, sizeof(out), &n) == ZA_PROTO_OK);
    CHECK(za_proto_frame_decode(out, n, NULL, &f) == ZA_PROTO_OK && za_proto_vehicle_decode(&f, &v) == ZA_PROTO_OK);
    CHECK(n == 214 && v.present == UINT64_C(0x1ffffffffff) && v.speed == 0x0101 && v.gear == 2 && v.lights == 0x0303);
    CHECK(v.doors == 4 && v.acc == 5 && v.brake == 6 && v.seatbelt == 7 && v.hold == 8);
    CHECK(v.timestamp == 0x09090909u && v.total_distance == 0x0a0a0a0au &&
          v.trip_distance == 0x0b0b0b0bu);
    CHECK(v.total_energy == 0x0c0c0c0cu && v.trip_energy == 0x0d0d0d0du && v.range == 0x0e0e0e0eu);
    CHECK(v.level == 850 && v.lengths[ZA_PROTO_V_LEVEL - 1] == 2);
    CHECK(v.drive_mode == 16 && v.cabin_temperature_raw == 0x1313);
    for (key = 0; key < 4; ++key)
    {
        CHECK(v.tire_pressure[key] == 17 && v.tire_temperature[key] == 18);
    }
    CHECK(v.faults[4] == 24 && v.warnings[4] == 25 && v.system_state[4] == 26);
    CHECK(v.button_event[2] == 27 && v.battery_level == 28);
    CHECK(v.cruise_switch == 29 && v.cruise_speed == 0x1d1d && v.lengths[28] == 3);
    CHECK(v.outside_temperature_raw == 0x1e1e && v.lengths[29] == 2);
    CHECK(v.main_battery_voltage_mv == 0x1f1f1f1fu && v.lengths[30] == 4);
    CHECK(v.main_battery_current_raw == 0x20202020u && v.lengths[31] == 4);
    CHECK(v.fault_level == 0x21 && v.fault_type == 0x2121 && v.fault_code == INT32_C(0x21212121) && v.lengths[32] == 7);
    CHECK(v.average_speed_raw == 0x2424 && v.lengths[ZA_PROTO_V_AVERAGE_SPEED - 1] == 2);
    CHECK(v.dynamic_energy == UINT32_C(0x25252525) && v.lengths[ZA_PROTO_V_DYNAMIC_ENERGY - 1] == 4);
    CHECK(v.tire_maintenance_km == UINT32_C(0x26262626) && v.lengths[ZA_PROTO_V_TIRE_MAINTENANCE - 1] == 4);
    CHECK(v.oil_maintenance_km == UINT32_C(0x27272727) && v.lengths[ZA_PROTO_V_OIL_MAINTENANCE - 1] == 4);
    CHECK(v.oil_filter_maintenance_km == UINT32_C(0x28282828) && v.lengths[ZA_PROTO_V_OIL_FILTER_MAINTENANCE - 1] == 4);
    CHECK(v.cabin_filter_maintenance_km == UINT32_C(0x29292929) && v.lengths[ZA_PROTO_V_CABIN_FILTER_MAINTENANCE - 1] == 4);
    CHECK(v.charging.state == 34 && v.charging.voltage_mv == UINT32_C(0x22222222) &&
          v.charging.current_ma == UINT32_C(0x22222222) && v.lengths[33] == 9);
    CHECK(v.day_night == 35 && v.lengths[34] == 1);
    CHECK(v.lane_warning == 20 && v.handbrake == 21 && v.rpm_raw == 22 &&
          v.water_temperature_raw == 0x1717);
    {
        unsigned masks[3] = {ZA_PROTO_LIGHT_POSITION, ZA_PROTO_LIGHT_REAR_FOG, ZA_PROTO_LIGHT_AUTO};
        CHECK(masks[0] == 64 && masks[1] == 32 && masks[2] == 256);
    }
}

static void test_main_battery_and_fault_code(void)
{
    static const uint8_t pc_frame[] = {0x5a,0x4f,0x52,1,0,0x15,0,0x1f,4,0x40,0x7e,5,0,
        0x20,4,0x20,0x4e,0,0,0x21,7,3,2,0,0xef,0xcd,0xab,0x89,0xac,0xd2};
    static const uint32_t values[] = {0, 1, 360000u, UINT32_C(0x80000000), UINT32_MAX};
    static const int32_t codes[] = {INT32_MIN, -123, -1, 0, INT32_MAX};
    uint8_t payload[32];
    uint8_t out[64];
    uint8_t value[7];
    unsigned key;
    unsigned i;
    size_t used;
    size_t n;
    za_proto_frame_t f;
    za_proto_vehicle_t v;
    CHECK(za_proto_frame_decode(pc_frame, sizeof(pc_frame), NULL, &f) == ZA_PROTO_OK);
    CHECK(za_proto_vehicle_decode(&f, &v) == ZA_PROTO_OK);
    CHECK(v.main_battery_voltage_mv == 360000u && v.main_battery_current_raw == 20000u);
    CHECK(v.fault_level == 3 && v.fault_type == ZA_PROTO_FAULT_TYPE_MOTOR_CONTROLLER);
    CHECK(v.fault_code == -INT32_C(1985229329) && v.faults[0] == 0 && v.battery_level == 0);
    CHECK(v.present == UINT64_C(0x1c0000000));
    CHECK(za_proto_frame_encode(0x52, 1, 0, pc_frame + 7, 21, out, sizeof(out), &n) == ZA_PROTO_OK);
    CHECK(n == sizeof(pc_frame) && memcmp(out, pc_frame, n) == 0);
    for (key = ZA_PROTO_V_MAIN_BATTERY_VOLTAGE; key <= ZA_PROTO_V_MAIN_BATTERY_CURRENT; ++key)
    {
        for (i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
        {
            used = 0;
            za_proto_write_u32le(value, values[i]);
            CHECK(za_proto_tlv_append(payload, sizeof(payload), &used, (uint8_t)key, value, 4) == ZA_PROTO_OK);
            CHECK(za_proto_frame_encode(0, 1, 0, payload, used, out, sizeof(out), &n) == ZA_PROTO_OK);
            CHECK(za_proto_frame_decode(out, n, NULL, &f) == ZA_PROTO_OK && za_proto_vehicle_decode(&f, &v) == ZA_PROTO_OK);
            CHECK(v.present == ZA_PROTO_V_PRESENT(key) && v.lengths[key - 1] == 4);
            CHECK((key == ZA_PROTO_V_MAIN_BATTERY_VOLTAGE ? v.main_battery_voltage_mv : v.main_battery_current_raw) == values[i]);
        }
    }
    used = 0;
    value[0] = 1;
    za_proto_write_u16le(value + 1, ZA_PROTO_FAULT_TYPE_BMS);
    za_proto_write_u32le(value + 3, 7);
    CHECK(za_proto_tlv_append(payload, sizeof(payload), &used, ZA_PROTO_V_FAULT_CODE, value, sizeof(value)) == ZA_PROTO_OK);
    value[0] = 255;
    za_proto_write_u16le(value + 1, UINT16_MAX);
    za_proto_write_u32le(value + 3, UINT32_MAX);
    CHECK(za_proto_tlv_append(payload, sizeof(payload), &used, ZA_PROTO_V_FAULT_CODE, value, sizeof(value)) == ZA_PROTO_OK);
    za_proto_write_u16le(value, 7);
    CHECK(za_proto_tlv_append(payload, sizeof(payload), &used, ZA_PROTO_V_SPEED, value, 2) == ZA_PROTO_OK);
    CHECK(za_proto_frame_encode(0, 1, 0, payload, used, out, sizeof(out), &n) == ZA_PROTO_OK);
    CHECK(za_proto_frame_decode(out, n, NULL, &f) == ZA_PROTO_OK && za_proto_vehicle_decode(&f, &v) == ZA_PROTO_OK);
    CHECK(v.fault_level == 255 && v.fault_type == UINT16_MAX && v.fault_code == -1 &&
        v.speed == 7 && v.main_battery_current_raw == 0);
    CHECK(v.present == (UINT64_C(1) | UINT64_C(0x100000000)));
    value[0] = 1;
    za_proto_write_u16le(value + 1, ZA_PROTO_FAULT_TYPE_BMS);
    for (i = 0; i < sizeof(codes) / sizeof(codes[0]); ++i)
    {
        used = 0;
        za_proto_write_u32le(value + 3, (uint32_t)codes[i]);
        CHECK(za_proto_tlv_append(payload, sizeof(payload), &used, ZA_PROTO_V_FAULT_CODE, value, sizeof(value)) == ZA_PROTO_OK);
        CHECK(za_proto_frame_encode(0, 1, 0, payload, used, out, sizeof(out), &n) == ZA_PROTO_OK);
        CHECK(za_proto_frame_decode(out, n, NULL, &f) == ZA_PROTO_OK && za_proto_vehicle_decode(&f, &v) == ZA_PROTO_OK);
        CHECK(v.fault_code == codes[i]);
    }
}

static void test_charging_and_sensor(void)
{
    static const uint8_t charging[] = {0x5a,0x4f,0x60,1,0,11,0,0x22,9,1,
        0xff,0xff,0xff,0xff,0xb8,0x0b,0,0,0xdc,0x1e};
    static const uint8_t light[] = {0x5a,0x4f,0x61,4,0,6,0,1,4,0xe8,3,0,0,0xc0,0x29};
    static const uint8_t duplicate[] = {1,4,1,2,3,4,250,1,7,1,4,0,0,0,0};
    static const uint8_t broken[] = {1,4,1,2,3,4,2,9,0};
    const uint32_t values[] = {0, 1, UINT32_C(0x80000000), UINT32_MAX - 1u, UINT32_MAX};
    uint8_t payload[11], out[64];
    size_t length;
    unsigned i;
    za_proto_frame_t f;
    za_proto_vehicle_t vehicle;
    za_proto_sensor_t sensor, before;
    CHECK(za_proto_frame_decode(charging, sizeof(charging), NULL, &f) == ZA_PROTO_OK);
    CHECK(za_proto_vehicle_decode(&f, &vehicle) == ZA_PROTO_OK);
    CHECK(vehicle.present == ZA_PROTO_V_PRESENT(ZA_PROTO_V_CHARGING) && vehicle.lengths[33] == 9);
    CHECK(vehicle.charging.state == ZA_PROTO_CHARGE_ACTIVE &&
        vehicle.charging.voltage_mv == ZA_PROTO_CHARGE_NO_DATA && vehicle.charging.current_ma == 3000);
    CHECK(za_proto_frame_decode(light, sizeof(light), NULL, &f) == ZA_PROTO_OK);
    CHECK(za_proto_sensor_decode(&f, &sensor) == ZA_PROTO_OK &&
        sensor.present == 1 && sensor.lengths[0] == 4 && sensor.light_lux == 1000);
    for (i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
    {
        payload[0] = ZA_PROTO_V_CHARGING; payload[1] = 9;
        payload[2] = (uint8_t)(i < 3 ? i : 255);
        za_proto_write_u32le(payload + 3, values[i]);
        za_proto_write_u32le(payload + 7, values[4u - i]);
        CHECK(za_proto_frame_encode(0, 1, 0, payload, 11, out, sizeof(out), &length) == ZA_PROTO_OK);
        CHECK(za_proto_frame_decode(out, length, NULL, &f) == ZA_PROTO_OK);
        CHECK(za_proto_vehicle_decode(&f, &vehicle) == ZA_PROTO_OK);
        CHECK(vehicle.charging.state == payload[2] && vehicle.charging.voltage_mv == values[i] &&
            vehicle.charging.current_ma == values[4u - i]);
        payload[0] = ZA_PROTO_S_LIGHT_LUX; payload[1] = 4;
        za_proto_write_u32le(payload + 2, values[i]);
        CHECK(za_proto_frame_encode(0, 4, 0, payload, 6, out, sizeof(out), &length) == ZA_PROTO_OK);
        CHECK(za_proto_frame_decode(out, length, NULL, &f) == ZA_PROTO_OK);
        CHECK(za_proto_sensor_decode(&f, &sensor) == ZA_PROTO_OK && sensor.light_lux == values[i]);
    }
    f.command = 1;
    before = sensor;
    CHECK(za_proto_sensor_decode(&f, &sensor) == ZA_PROTO_ERR_COMMAND &&
        memcmp(&sensor, &before, sizeof(sensor)) == 0);
    f.command = 4; f.payload = duplicate; f.payload_length = sizeof(duplicate);
    CHECK(za_proto_sensor_decode(&f, &sensor) == ZA_PROTO_OK && sensor.light_lux == 0 && sensor.present == 1);
    before = sensor;
    f.payload = broken; f.payload_length = sizeof(broken);
    CHECK(za_proto_sensor_decode(&f, &sensor) == ZA_PROTO_ERR_TLV &&
        memcmp(&sensor, &before, sizeof(sensor)) == 0);
    CHECK(za_proto_sensor_decode(NULL, &sensor) == ZA_PROTO_ERR_ARGUMENT);
}

static void test_master_and_day_night(void)
{
    static const uint8_t master_wire[] = {90,79,98,5,0,15,0,1,4,255,255,255,255,2,4,232,3,0,0,3,1,1,29,54};
    static const uint8_t day_wire[] = {90,79,99,1,0,3,0,35,1,1,0,50};
    static const uint8_t duplicate[] = {1,4,255,255,255,255,250,1,9,1,4,0,0,0,0};
    static const uint8_t broken[] = {1,4,1,0,0,0,3,2,1};
    uint8_t out[64];
    uint8_t day[] = {35,1,0};
    size_t length;
    unsigned i;
    za_proto_frame_t frame;
    za_proto_master_t master, before;
    za_proto_vehicle_t vehicle;
    CHECK(za_proto_frame_decode(master_wire,sizeof(master_wire),NULL,&frame) == ZA_PROTO_OK);
    CHECK(za_proto_master_decode(&frame,&master) == ZA_PROTO_OK && master.present == 7);
    CHECK(master.heartbeat_count == UINT32_MAX && master.heartbeat_interval_ms == 1000 && master.system_started == 1);
    CHECK(master.lengths[0] == 4 && master.lengths[1] == 4 && master.lengths[2] == 1);
    CHECK(za_proto_frame_encode(0x62,5,0,master_wire+7,15,out,sizeof(out),&length) == ZA_PROTO_OK &&
        length == sizeof(master_wire) && memcmp(out,master_wire,length) == 0);
    frame.payload = duplicate; frame.payload_length = sizeof(duplicate);
    CHECK(za_proto_master_decode(&frame,&master) == ZA_PROTO_OK && master.heartbeat_count == 0 && master.present == 1);
    before = master;
    frame.payload = broken; frame.payload_length = sizeof(broken);
    CHECK(za_proto_master_decode(&frame,&master) == ZA_PROTO_ERR_TLV && memcmp(&before,&master,sizeof(master)) == 0);
    frame.command = 4;
    CHECK(za_proto_master_decode(&frame,&master) == ZA_PROTO_ERR_COMMAND);
    CHECK(za_proto_master_decode(NULL,&master) == ZA_PROTO_ERR_ARGUMENT);
    CHECK(za_proto_frame_decode(day_wire,sizeof(day_wire),NULL,&frame) == ZA_PROTO_OK);
    CHECK(za_proto_vehicle_decode(&frame,&vehicle) == ZA_PROTO_OK && vehicle.day_night == 1 &&
        vehicle.present == ZA_PROTO_V_PRESENT(35) && vehicle.lengths[34] == 1);
    for (i = 0; i < 3; ++i)
    {
        day[2] = (uint8_t)(i == 2 ? 255 : i);
        CHECK(za_proto_frame_encode(0,1,0,day,sizeof(day),out,sizeof(out),&length) == ZA_PROTO_OK);
        CHECK(za_proto_frame_decode(out,length,NULL,&frame) == ZA_PROTO_OK &&
            za_proto_vehicle_decode(&frame,&vehicle) == ZA_PROTO_OK && vehicle.day_night == day[2]);
    }
}

static void test_sub_mcu_version(void)
{
    static const uint8_t child_golden[] = {90,79,100,3,0,7,0,5,5,1,86,49,46,48,118,201};
    uint8_t payload[260], out[280], value[255];
    size_t used, length;
    unsigned id;
    za_proto_frame_t frame;
    za_proto_iterator_t it;
    za_proto_item_t item;
    za_proto_sub_mcu_version_t sub;
    CHECK(za_proto_frame_decode(child_golden,sizeof(child_golden),NULL,&frame) == ZA_PROTO_OK);
    CHECK(za_proto_iterator_init(&it,&frame) == ZA_PROTO_OK && za_proto_iterator_next(&it,&item) == ZA_PROTO_OK);
    CHECK(za_proto_canbox_sub_mcu_decode(&item,&sub) == ZA_PROTO_OK && sub.content_valid &&
        sub.mcu_id == 1 && sub.version_length == 4 && memcmp(sub.version,"V1.0",4) == 0);
    CHECK(za_proto_frame_encode(0x64,3,0,child_golden+7,7,out,sizeof(out),&length) == ZA_PROTO_OK &&
        length == sizeof(child_golden) && memcmp(out,child_golden,length) == 0);
    for (id = 1; id <= 255; ++id)
    {
        value[0] = (uint8_t)id;
        memset(value+1,0xa5,sizeof(value)-1);
        value[1] = 0; value[254] = 255;
        used = 0;
        CHECK(za_proto_tlv_append(payload,sizeof(payload),&used,5,value,sizeof(value)) == ZA_PROTO_OK);
        CHECK(za_proto_frame_encode(0,3,0,payload,used,out,sizeof(out),&length) == ZA_PROTO_OK);
        CHECK(za_proto_frame_decode(out,length,NULL,&frame) == ZA_PROTO_OK);
        CHECK(za_proto_iterator_init(&it,&frame) == ZA_PROTO_OK && za_proto_iterator_next(&it,&item) == ZA_PROTO_OK);
        CHECK(za_proto_canbox_sub_mcu_decode(&item,&sub) == ZA_PROTO_OK && sub.content_valid &&
            sub.mcu_id == id && sub.version_length == 254 && sub.version[0] == 0 && sub.version[253] == 255);
    }
    value[0] = 0;
    item.key = 5; item.value = value; item.length = 1;
    CHECK(za_proto_canbox_sub_mcu_decode(&item,&sub) == ZA_PROTO_OK && !sub.content_valid && sub.mcu_id == 0);
    value[0] = 255;
    CHECK(za_proto_canbox_sub_mcu_decode(&item,&sub) == ZA_PROTO_OK && sub.content_valid && sub.version_length == 0);
    item.length = 0; item.value = NULL;
    CHECK(za_proto_canbox_sub_mcu_decode(&item,&sub) == ZA_PROTO_OK && !sub.content_valid && sub.raw.length == 0);
    item.length = 1;
    CHECK(za_proto_canbox_sub_mcu_decode(&item,&sub) == ZA_PROTO_ERR_ARGUMENT);
    item.length = 0; item.key = 4;
    CHECK(za_proto_canbox_sub_mcu_decode(&item,&sub) == ZA_PROTO_ERR_ARGUMENT &&
        za_proto_canbox_sub_mcu_decode(NULL,&sub) == ZA_PROTO_ERR_ARGUMENT);
}

static void test_cruise_control(void)
{
    static const uint8_t pc_cruise[] = {0x5a,0x4f,0x4d,1,0,5,0,0x1d,3,1,0x34,0x12,0x39,0xfa};
    static const uint8_t payload[] = {0x1d, 3, 1, 0x34, 0x12, 1, 2, 60, 0};
    uint8_t out[64];
    uint8_t duplicate[] = {0x1d, 3, 1, 120, 0, 0x1d, 3, 0, 200, 0};
    size_t n;
    za_proto_frame_t f;
    za_proto_vehicle_t v;
    CHECK(za_proto_frame_decode(pc_cruise, sizeof(pc_cruise), NULL, &f) == ZA_PROTO_OK && za_proto_vehicle_decode(&f, &v) == ZA_PROTO_OK);
    CHECK(v.cruise_switch == 1 && v.cruise_speed == 0x1234 && f.id == 77);
    CHECK(za_proto_frame_encode(77, 1, 0, payload, sizeof(payload), out, sizeof(out), &n) == ZA_PROTO_OK);
    CHECK(za_proto_frame_decode(out, n, NULL, &f) == ZA_PROTO_OK && za_proto_vehicle_decode(&f, &v) == ZA_PROTO_OK);
    CHECK(v.cruise_switch == 1 && v.cruise_speed == 0x1234 && v.speed == 60);
    CHECK(v.present == (ZA_PROTO_V_PRESENT(ZA_PROTO_V_CRUISE_CONTROL) | ZA_PROTO_V_PRESENT(ZA_PROTO_V_SPEED)));
    CHECK(v.lengths[ZA_PROTO_V_CRUISE_CONTROL - 1] == 3);
    CHECK(za_proto_frame_encode(0, 1, 0, duplicate, sizeof(duplicate), out, sizeof(out), &n) == ZA_PROTO_OK);
    CHECK(za_proto_frame_decode(out, n, NULL, &f) == ZA_PROTO_OK && za_proto_vehicle_decode(&f, &v) == ZA_PROTO_OK);
    CHECK(v.cruise_switch == 0 && v.cruise_speed == 200 && v.speed == 0);
    duplicate[2] = 255;
    duplicate[3] = duplicate[4] = 255;
    CHECK(za_proto_frame_encode(0, 1, 0, duplicate, 5, out, sizeof(out), &n) == ZA_PROTO_OK);
    CHECK(za_proto_frame_decode(out, n, NULL, &f) == ZA_PROTO_OK && za_proto_vehicle_decode(&f, &v) == ZA_PROTO_OK);
    CHECK(v.cruise_switch == 255 && v.cruise_speed == UINT16_MAX);
}

static void test_outside_temperature(void)
{
    static const int16_t values[] = {INT16_MIN, -50, -1, 0, 39, 40, 41, 250, INT16_MAX};
    uint8_t payload[] = {30,2,0,0,19,2,250,0,25,5,0,16,0,0,0};
    uint8_t out[64];
    size_t n, i;
    za_proto_frame_t f;
    za_proto_vehicle_t v;
    for (i=0; i<sizeof(values)/sizeof(values[0]); ++i)
    {
        uint16_t raw = (uint16_t)values[i];
        payload[2]=(uint8_t)raw; payload[3]=(uint8_t)(raw>>8);
        CHECK(za_proto_frame_encode(7,1,0,payload,sizeof(payload),out,sizeof(out),&n)==ZA_PROTO_OK);
        CHECK(za_proto_frame_decode(out,n,NULL,&f)==ZA_PROTO_OK && za_proto_vehicle_decode(&f,&v)==ZA_PROTO_OK);
        CHECK(v.outside_temperature_raw==values[i] && v.cabin_temperature_raw==250);
        CHECK(v.warnings[1]==16 && v.lengths[29]==2 && (v.present&ZA_PROTO_V_PRESENT(ZA_PROTO_V_OUTSIDE_TEMPERATURE)));
    }
    payload[2]=0xce; payload[3]=0xff;
    CHECK(za_proto_frame_encode(7,1,0,payload,4,out,sizeof(out),&n)==ZA_PROTO_OK);
    CHECK(za_proto_frame_decode(out,n,NULL,&f)==ZA_PROTO_OK && za_proto_vehicle_decode(&f,&v)==ZA_PROTO_OK);
    CHECK(v.outside_temperature_raw==-50 && v.present==ZA_PROTO_V_PRESENT(ZA_PROTO_V_OUTSIDE_TEMPERATURE));
}

static void test_tenths_and_water_int16(void)
{
    static const uint8_t golden_scale[] = {
        0x5a,0x4f,0x51,1,0,0x16,0,11,4,123,0,0,0,12,4,0xc8,1,0,0,
        13,4,0x15,3,0,0,23,2,0xec,0xff,0xac,0x9c
    };
    static const int16_t temperatures[] = {INT16_MIN,-129,-128,-20,-1,0,90,128,255,INT16_MAX};
    uint8_t payload[] = {23,2,0,0,11,4,0xff,0xff,0xff,0xff};
    uint8_t out[64];
    size_t n, i;
    za_proto_frame_t f;
    za_proto_vehicle_t v;
    CHECK(za_proto_frame_decode(golden_scale,sizeof(golden_scale),NULL,&f)==ZA_PROTO_OK);
    CHECK(za_proto_vehicle_decode(&f,&v)==ZA_PROTO_OK);
    CHECK(v.trip_distance==123 && v.total_energy==456 && v.trip_energy==789);
    CHECK(v.water_temperature_raw==-20 && v.lengths[ZA_PROTO_V_WATER_TEMPERATURE-1]==2);
    for (i=0;i<sizeof(temperatures)/sizeof(temperatures[0]);++i)
    {
        uint16_t raw=(uint16_t)temperatures[i];
        payload[2]=(uint8_t)raw;payload[3]=(uint8_t)(raw>>8);
        CHECK(za_proto_frame_encode(7,1,0,payload,sizeof(payload),out,sizeof(out),&n)==ZA_PROTO_OK);
        CHECK(za_proto_frame_decode(out,n,NULL,&f)==ZA_PROTO_OK && za_proto_vehicle_decode(&f,&v)==ZA_PROTO_OK);
        CHECK(v.water_temperature_raw==temperatures[i] && v.trip_distance==UINT32_MAX);
    }
}

static void test_unknown_duplicate_and_transaction(void)
{
    uint8_t payload[] = {1, 2, 1, 0, 250, 1, 88, 1, 2, 2, 0};
    uint8_t out[64];
    size_t n;
    za_proto_frame_t f;
    za_proto_vehicle_t v;
    za_proto_iterator_t it;
    za_proto_item_t item;
    unsigned count = 0;
    CHECK(za_proto_frame_encode(0, 1, 0, payload, sizeof(payload), out, sizeof(out), &n) == ZA_PROTO_OK);
    CHECK(za_proto_frame_decode(out, n, NULL, &f) == ZA_PROTO_OK && za_proto_vehicle_decode(&f, &v) == ZA_PROTO_OK &&
          v.speed == 2);
    CHECK(za_proto_iterator_init(&it, &f) == ZA_PROTO_OK);
    while (za_proto_iterator_next(&it, &item) == ZA_PROTO_OK)
    {
        ++count;
    }
    CHECK(count == 3);
    payload[1] = 1;
    CHECK(za_proto_frame_encode(0, 1, 0, payload, 3, out, sizeof(out), &n) == ZA_PROTO_OK);
    f.id = 99;
    CHECK(za_proto_frame_decode(out, n, NULL, &f) == ZA_PROTO_OK);
    CHECK(za_proto_vehicle_decode(&f, &v) == ZA_PROTO_OK && v.speed == 1 && v.lengths[0] == 1);
    payload[1] = 4;
    CHECK(za_proto_frame_encode(0, 1, 0, payload, 3, out, sizeof(out), &n) == ZA_PROTO_OK);
    f.id = 99;
    CHECK(za_proto_frame_decode(out, n, NULL, &f) == ZA_PROTO_ERR_TLV && f.id == 99);
    f.command = 1;
    f.payload = payload;
    f.payload_length = 3;
    v.speed = 777;
    CHECK(za_proto_vehicle_decode(&f, &v) == ZA_PROTO_ERR_TLV && v.speed == 777);
    CHECK(za_proto_frame_encode(0, 99, 0, NULL, 0, out, sizeof(out), &n) == ZA_PROTO_OK);
    CHECK(
        za_proto_frame_decode(out, n, NULL, &f) == ZA_PROTO_OK && za_proto_vehicle_decode(&f, &v) == ZA_PROTO_ERR_COMMAND);
}

static void test_canbox_and_upgrade(void)
{
    uint8_t payload[] = {1, 1, 9, 2, 4, 0x78, 0x56, 0x34, 0x12};
    uint8_t out[300];
    uint8_t data[255];
    size_t n;
    za_proto_frame_t f;
    za_proto_canbox_t c;
    za_proto_upgrade_t u;
    za_proto_item_t item;
    unsigned i;
    CHECK(za_proto_frame_encode(0, 3, 0, payload, sizeof(payload), out, sizeof(out), &n) == ZA_PROTO_OK);
    CHECK(za_proto_frame_decode(out, n, NULL, &f) == ZA_PROTO_OK && za_proto_canbox_decode(&f, &c) == ZA_PROTO_OK);
    CHECK(c.present == 3 && c.vendor_id == 9 && c.model_id == 0x12345678u);
    for (i = 1; i <= 3; ++i)
    {
        item.key = (uint8_t)i; item.length = 0; item.value = NULL;
        CHECK(za_proto_upgrade_decode(&item, &u) == ZA_PROTO_OK && !u.content_valid);
    }
    data[0] = 255; za_proto_write_u32le(data + 1, 1007);
    item.key = 1; item.length = 5; item.value = data;
    CHECK(za_proto_upgrade_decode(&item, &u) == ZA_PROTO_OK && u.content_valid && u.mcu_id == 255 && u.file_size == 1007);
    item.length = 4;
    CHECK(za_proto_upgrade_decode(&item, &u) == ZA_PROTO_OK && !u.content_valid);
    za_proto_write_u32le(data, 1007); item.key = 3;
    CHECK(za_proto_upgrade_decode(&item, &u) == ZA_PROTO_OK && u.content_valid && u.packet_count == 1007);
    item.key = 2; item.length = 1; data[0] = 0;
    CHECK(za_proto_upgrade_decode(&item, &u) == ZA_PROTO_OK && u.content_valid && u.chunk_size == 248);
    data[0] = 249;
    CHECK(za_proto_upgrade_decode(&item, &u) == ZA_PROTO_OK && !u.content_valid);
    za_proto_write_u32le(data, 0xffffffffu);
    item.key = 4; item.length = 4;
    CHECK(za_proto_upgrade_decode(&item, &u) == ZA_PROTO_OK && u.content_valid && u.packet_index == 0xffffffffu);
    memset(data + 4, 0xa5, ZA_PROTO_MAX_FIRMWARE_DATA);
    item.length = (uint8_t)(4u + ZA_PROTO_MAX_FIRMWARE_DATA);
    CHECK(za_proto_upgrade_decode(&item, &u) == ZA_PROTO_OK && u.content_valid && u.data_length == 248 && u.data[247] == 0xa5);
    item.length = 253;
    CHECK(za_proto_upgrade_decode(&item, &u) == ZA_PROTO_OK && !u.content_valid);
    item.key = 5; item.length = 1; data[0] = 1;
    CHECK(za_proto_upgrade_decode(&item, &u) == ZA_PROTO_OK && u.content_valid && u.completion == 1 && !u.packet_index_length);
    data[0] = 2;
    CHECK(za_proto_upgrade_decode(&item, &u) == ZA_PROTO_OK && !u.content_valid);
    item.length = 5;
    item.key = 99;
    CHECK(za_proto_upgrade_decode(&item, &u) == ZA_PROTO_OK && u.raw.length == 5 && u.data_length == 5);
}

static void test_canbox_text(void)
{
    const uint8_t payload[] = {1, 1, 10, 2, 4, 0x78, 0x56, 0x34, 0x12,
        3, 4, 'V', '1', '.', '0', 4, 5, 0x2a, 0x2e, 0x7a, 0x62, 0x6f};
    uint8_t out[64];
    uint8_t duplicate[] = {3, 3, 'o', 'l', 'd', 3, 1, 'V', 4, 1, 'x', 4, 0};
    size_t n;
    za_proto_frame_t f;
    za_proto_canbox_t c, before;
    CHECK(za_proto_frame_encode(0, 3, 0, payload, sizeof(payload), out, sizeof(out), &n) == ZA_PROTO_OK);
    CHECK(za_proto_frame_decode(out, n, NULL, &f) == ZA_PROTO_OK && za_proto_canbox_decode(&f, &c) == ZA_PROTO_OK);
    CHECK(c.present == 15 && c.vendor_id == 10 && c.model_id == 0x12345678u);
    CHECK(c.lengths[2] == 4 && memcmp(c.version, "V1.0", 4) == 0);
    CHECK(c.lengths[3] == 5 && memcmp(c.firmware_name, "*.zbo", 5) == 0);
    memset(out, 0, sizeof(out)); /* 快照拥有字符串，不引用帧缓冲区。 */
    CHECK(memcmp(c.version, "V1.0", 4) == 0 && memcmp(c.firmware_name, "*.zbo", 5) == 0);
    f.payload = duplicate; f.payload_length = sizeof(duplicate);
    CHECK(za_proto_canbox_decode(&f, &c) == ZA_PROTO_OK && c.present == 12 && c.lengths[2] == 1);
    CHECK(c.version[0] == 'V' && c.version[1] == 0 && c.lengths[3] == 0 && c.firmware_name[0] == 0);
    before = c; f.payload_length--; /* 最后一项不完整，不可部分更新输出。 */
    CHECK(za_proto_canbox_decode(&f, &c) == ZA_PROTO_ERR_TLV && memcmp(&before, &c, sizeof(c)) == 0);
}

static void test_received_key_lengths(void)
{
    uint8_t payload[270];
    uint8_t out[280];
    uint8_t value[255];
    uint8_t marker = 37;
    size_t used;
    size_t n;
    unsigned command;
    unsigned key;
    unsigned length;
    za_proto_frame_t f;
    za_proto_iterator_t it;
    za_proto_item_t item;
    za_proto_vehicle_t v;
    za_proto_canbox_t c;
    za_proto_sub_mcu_version_t sub;
    za_proto_sensor_t sensor;
    za_proto_master_t master;
    za_proto_upgrade_t u;

    memset(value, 0xa5, sizeof(value));
    for (command = 1; command <= 5; ++command)
    {
        for (key = 1; key <= (command == 1 ? ZA_PROTO_VEHICLE_KEY_COUNT : command == 2 ? 5u : command == 3 ? 5u : command == 4 ? 1u : 3u); ++key)
        {
            for (length = 0; length <= 255; ++length)
            {
                used = 0;
                CHECK(za_proto_tlv_append(payload, sizeof(payload), &used, (uint8_t)key, value, length) ==
                      ZA_PROTO_OK);
                CHECK(za_proto_tlv_append(payload, sizeof(payload), &used, 250, &marker, 1) == ZA_PROTO_OK);
                CHECK(za_proto_frame_encode(
                          0, (uint8_t)command, 0, payload, used, out, sizeof(out), &n) == ZA_PROTO_OK);
                CHECK(za_proto_frame_decode(out, n, NULL, &f) == ZA_PROTO_OK);
                CHECK(za_proto_iterator_init(&it, &f) == ZA_PROTO_OK);
                CHECK(za_proto_iterator_next(&it, &item) == ZA_PROTO_OK && item.length == length);
                CHECK(memcmp(item.value, value, length) == 0);
                if (command == 1)
                {
                    CHECK(za_proto_vehicle_decode(&f, &v) == ZA_PROTO_OK && v.lengths[key - 1] == length);
                    if (key == ZA_PROTO_V_SPEED)
                    {
                        CHECK(v.speed == (length == 0 ? 0 : length == 1 ? 0xa5 : 0xa5a5));
                    }
                    if (key == ZA_PROTO_V_TRIP_DISTANCE)
                    {
                        CHECK(v.trip_distance_b == (length == 8 ? UINT32_C(0xa5a5a5a5) : 0));
                    }
                    if (key == ZA_PROTO_V_TRIP_ENERGY)
                    {
                        CHECK(v.trip_energy_b == (length == 8 ? UINT32_C(0xa5a5a5a5) : 0));
                    }
                    if (key == ZA_PROTO_V_LEVEL)
                    {
                        CHECK(v.level == (length == 2 ? 0xa5a5 : 0));
                    }
                    if (key == ZA_PROTO_V_CRUISE_CONTROL)
                    {
                        CHECK(v.cruise_switch == (length == 0 ? 0 : 0xa5));
                        CHECK(v.cruise_speed == (length < 2 ? 0 : length == 2 ? 0xa5 : 0xa5a5));
                        CHECK((v.present & ZA_PROTO_V_PRESENT(ZA_PROTO_V_CRUISE_CONTROL)) != 0);
                    }
                    if (key == ZA_PROTO_V_OUTSIDE_TEMPERATURE)
                    {
                        CHECK(v.outside_temperature_raw == (length == 0 ? 0 : length == 1 ? 165 : -23131));
                    }
                    if (key == ZA_PROTO_V_WATER_TEMPERATURE)
                    {
                        CHECK(v.water_temperature_raw == (length == 0 ? 0 : length == 1 ? 165 : -23131));
                    }
                    if (key == ZA_PROTO_V_CHARGING)
                    {
                        CHECK(v.charging.state == (length == 0 ? 0 : 0xa5));
                        CHECK(v.charging.voltage_mv == (length <= 1 ? 0 : length == 2 ? 0xa5u :
                            length == 3 ? 0xa5a5u : length == 4 ? 0xa5a5a5u : UINT32_C(0xa5a5a5a5)));
                        CHECK(v.charging.current_ma == (length <= 5 ? 0 : length == 6 ? 0xa5u :
                            length == 7 ? 0xa5a5u : length == 8 ? 0xa5a5a5u : UINT32_C(0xa5a5a5a5)));
                    }
                    if (key == ZA_PROTO_V_FAULT_CODE)
                    {
                        CHECK(v.fault_level == (length == 7 ? 0xa5 : 0));
                        CHECK(v.fault_type == (length == 7 ? 0xa5a5u : 0));
                        CHECK(v.fault_code == (length == 7 ? -INT32_C(1515870811) : 0));
                    }
                    if (key >= ZA_PROTO_V_MAIN_BATTERY_VOLTAGE && key <= ZA_PROTO_V_MAIN_BATTERY_CURRENT)
                    {
                        uint32_t expected = length == 0 ? 0 : length == 1 ? 0xa5u :
                            length == 2 ? 0xa5a5u : length == 3 ? 0xa5a5a5u : 0xa5a5a5a5u;
                        CHECK(v.present == ZA_PROTO_V_PRESENT(key));
                        CHECK((key == ZA_PROTO_V_MAIN_BATTERY_VOLTAGE ? v.main_battery_voltage_mv : v.main_battery_current_raw) == expected);
                    }
                }
                else if (command == 5)
                {
                    uint32_t expected = length == 0 ? 0 : length == 1 ? 0xa5u :
                        length == 2 ? 0xa5a5u : length == 3 ? 0xa5a5a5u : UINT32_C(0xa5a5a5a5);
                    CHECK(za_proto_master_decode(&f, &master) == ZA_PROTO_OK);
                    CHECK(master.present == (1u << (key - 1)) && master.lengths[key - 1] == length);
                    CHECK((key == 1 ? master.heartbeat_count : key == 2 ? master.heartbeat_interval_ms :
                        master.system_started) == (key == 3 ? (expected & 255u) : expected));
                }
                else if (command == 4)
                {
                    CHECK(za_proto_sensor_decode(&f, &sensor) == ZA_PROTO_OK);
                    CHECK(sensor.present == 1 && sensor.lengths[0] == length);
                    CHECK(sensor.light_lux == (length == 0 ? 0 : length == 1 ? 0xa5u :
                        length == 2 ? 0xa5a5u : length == 3 ? 0xa5a5a5u : UINT32_C(0xa5a5a5a5)));
                }
                else if (command == 3)
                {
                    if (key == ZA_PROTO_C_SUB_MCU_VERSION)
                    {
                        CHECK(za_proto_canbox_decode(&f, &c) == ZA_PROTO_OK && c.present == 0);
                        CHECK(za_proto_canbox_sub_mcu_decode(&item, &sub) == ZA_PROTO_OK);
                        CHECK(sub.raw.length == length && sub.content_valid == (length != 0));
                        CHECK(sub.version_length == (length ? length - 1u : 0u));
                        CHECK(!length || (sub.mcu_id == 0xa5 && sub.version == item.value + 1));
                    }
                    else
                    {
                    CHECK(za_proto_canbox_decode(&f, &c) == ZA_PROTO_OK && c.lengths[key - 1] == length);
                    CHECK(c.present == (1u << (key - 1)));
                    if (key == ZA_PROTO_C_VERSION) CHECK(memcmp(c.version, value, length) == 0);
                    if (key == ZA_PROTO_C_FIRMWARE_NAME) CHECK(memcmp(c.firmware_name, value, length) == 0);
                    }
                }
                else
                {
                    CHECK(za_proto_upgrade_decode(&item, &u) == ZA_PROTO_OK && u.raw.length == length);
                    CHECK(u.data_length == (key == 4 ? (length > 4 ? length - 4 : 0) : length));
                }
                CHECK(za_proto_iterator_next(&it, &item) == ZA_PROTO_OK && item.key == 250 &&
                      item.value[0] == marker);
                CHECK(za_proto_iterator_next(&it, &item) == ZA_PROTO_DONE);
            }
        }
    }
}

typedef struct
{
    unsigned frames, errors;
    za_proto_result_t last;
    za_proto_parser_t *parser;
    unsigned reentry;
} observer_t;
static void received(void *user, const za_proto_frame_t *f)
{
    observer_t *o = (observer_t *)user;
    za_proto_vehicle_t v;
    CHECK(za_proto_vehicle_decode(f, &v) == ZA_PROTO_OK && v.speed == 0x1234);
    ++o->frames;
    if (o->parser)
    {
        CHECK(za_proto_parser_feed(o->parser, NULL, 0, NULL) == ZA_PROTO_ERR_BUSY);
        CHECK(za_proto_parser_reset(o->parser) == ZA_PROTO_ERR_BUSY);
        ++o->reentry;
    }
}

static void error(void *user, za_proto_result_t r)
{
    observer_t *o = (observer_t *)user;
    ++o->errors;
    o->last = r;
}

static void test_stream_and_recovery(void)
{
    za_proto_parser_t p;
    uint8_t storage[64];
    uint8_t bad[sizeof(golden)];
    uint8_t noise[] = {0, 1, 90, 90, 0};
    observer_t o = {0};
    size_t n;
    size_t i;
    CHECK(za_proto_parser_init(&p, storage, sizeof(storage), NULL, received, error, &o) == ZA_PROTO_OK);
    o.parser = &p;
    CHECK(za_proto_parser_feed(&p, noise, sizeof(noise), NULL) == ZA_PROTO_OK);
    for (i = 0; i < sizeof(golden); ++i)
    {
        CHECK(za_proto_parser_feed(&p, golden + i, 1, NULL) == ZA_PROTO_OK);
    }
    CHECK(o.frames == 1 && o.reentry == 1);
    memcpy(bad, golden, sizeof(bad));
    bad[9] ^= 1;
    CHECK(za_proto_parser_feed(&p, bad, sizeof(bad), NULL) == ZA_PROTO_OK && o.last == ZA_PROTO_ERR_CRC);
    CHECK(za_proto_parser_feed(&p, golden, sizeof(golden), &n) == ZA_PROTO_OK && n == 1 && o.frames == 2);
    CHECK(za_proto_parser_feed(&p, golden, 8, NULL) == ZA_PROTO_OK && p.used == 8);
    CHECK(za_proto_parser_expire(&p) == ZA_PROTO_OK && p.used == 0 && o.last == ZA_PROTO_ERR_TIMEOUT);
    memcpy(bad, golden, sizeof(bad));
    bad[5] = 255;
    CHECK(za_proto_parser_feed(&p, bad, 7, NULL) == ZA_PROTO_OK && o.last == ZA_PROTO_ERR_CAPACITY);
    CHECK(za_proto_parser_feed(&p, golden, sizeof(golden), NULL) == ZA_PROTO_OK && o.frames == 3);
    CHECK(za_proto_parser_reset(&p) == ZA_PROTO_OK);
}

static void test_random_chunks_and_two_parsers(void)
{
    uint8_t stream[13000];
    uint8_t a[64];
    uint8_t b[64];
    za_proto_parser_t p;
    za_proto_parser_t q;
    observer_t x = {0};
    observer_t y = {0};
    size_t i;
    size_t pos = 0;
    size_t n;
    uint32_t state = 7;
    for (i = 0; i < 1000; ++i)
    {
        memcpy(stream + i * sizeof(golden), golden, sizeof(golden));
    }
    CHECK(za_proto_parser_init(&p, a, sizeof(a), NULL, received, error, &x) == ZA_PROTO_OK);
    CHECK(za_proto_parser_init(&q, b, sizeof(b), NULL, received, error, &y) == ZA_PROTO_OK);
    CHECK(za_proto_parser_feed(&q, golden, 3, NULL) == ZA_PROTO_OK);
    while (pos < sizeof(stream))
    {
        state = state * 1664525u + 1013904223u;
        n = (size_t)(state % 89u) + 1u;
        if (n > sizeof(stream) - pos)
        {
            n = sizeof(stream) - pos;
        }
        CHECK(za_proto_parser_feed(&p, stream + pos, n, NULL) == ZA_PROTO_OK);
        pos += n;
    }
    CHECK(za_proto_parser_feed(&q, golden + 3, sizeof(golden) - 3, NULL) == ZA_PROTO_OK);
    CHECK(x.frames == 1000 && x.errors == 0 && y.frames == 1 && y.errors == 0);
}

static unsigned decrypt_calls;
/* 仅测试回调契约，不是 AES 实现；真实 AES 应由平台提供。 */
static za_proto_result_t mock_decrypt(
    void *user, const uint8_t *in, size_t n, uint8_t *out, size_t cap, size_t *used)
{
    int mode = *(int *)user;
    (void)in;
    ++decrypt_calls;
    CHECK(n == 16);
    if (mode == 1)
    {
        return ZA_PROTO_ERR_DECRYPT;
    }
    if (mode == 2)
    {
        *used = cap + 1u;
        return ZA_PROTO_OK;
    }
    if (cap < 4)
    {
        return ZA_PROTO_ERR_CAPACITY;
    }
    memcpy(out, golden + 7, 4);
    *used = 4;
    return ZA_PROTO_OK;
}

static void test_crypto_adapter(void)
{
    uint8_t cipher[16] = {0};
    uint8_t out[32];
    uint8_t plain[32];
    size_t n;
    int mode = 0;
    za_proto_frame_t f;
    za_proto_crypto_t c;
    c.decrypt = mock_decrypt;
    c.user = &mode;
    c.plaintext = plain;
    c.plaintext_capacity = sizeof(plain);
    CHECK(za_proto_frame_encode(1, 1, 1, cipher, 16, out, sizeof(out), &n) == ZA_PROTO_OK);
    CHECK(za_proto_frame_decode(out, n, NULL, &f) == ZA_PROTO_ERR_ENCRYPTION);
    CHECK(za_proto_frame_decode(out, n, &c, &f) == ZA_PROTO_OK && f.payload == plain && f.payload_length == 4);
    mode = 1;
    CHECK(za_proto_frame_decode(out, n, &c, &f) == ZA_PROTO_ERR_DECRYPT);
    mode = 2;
    CHECK(za_proto_frame_decode(out, n, &c, &f) == ZA_PROTO_ERR_DECRYPT);
    out[n - 1] ^= 1;
    CHECK(za_proto_frame_decode(out, n, &c, &f) == ZA_PROTO_ERR_CRC && decrypt_calls == 3);
}

static void test_bounds_and_bad_input(void)
{
    uint8_t out[32];
    uint8_t value[256] = {0};
    size_t n = 123;
    size_t used = 0;
    za_proto_frame_t f;
    za_proto_iterator_t it;
    za_proto_item_t item;
    CHECK(za_proto_frame_decode(NULL, 0, NULL, &f) == ZA_PROTO_ERR_ARGUMENT);
    CHECK(za_proto_frame_decode(golden, 2, NULL, &f) == ZA_PROTO_ERR_LENGTH);
    CHECK(za_proto_frame_decode(golden, sizeof(golden) - 1, NULL, &f) == ZA_PROTO_ERR_LENGTH);
    CHECK(za_proto_frame_encode(0, 1, 0, NULL, 0, out, 8, &n) == ZA_PROTO_ERR_CAPACITY && n == 123);
    CHECK(za_proto_frame_encode(0, 1, 2, NULL, 0, out, sizeof(out), &n) == ZA_PROTO_ERR_ENCRYPTION);
    CHECK(za_proto_frame_encode(0, 1, 1, value, 15, out, sizeof(out), &n) == ZA_PROTO_ERR_LENGTH);
    CHECK(za_proto_tlv_append(out, sizeof(out), &used, 1, value, 256) == ZA_PROTO_ERR_KEY_LENGTH && used == 0);
    CHECK(za_proto_tlv_append(out, 2, &used, 1, value, 1) == ZA_PROTO_ERR_CAPACITY && used == 0);
    f.payload = value;
    f.payload_length = 1;
    CHECK(za_proto_iterator_init(&it, &f) == ZA_PROTO_OK && za_proto_iterator_next(&it, &item) == ZA_PROTO_ERR_TLV);
    value[1] = 10;
    f.payload_length = 3;
    CHECK(za_proto_iterator_init(&it, &f) == ZA_PROTO_OK && za_proto_iterator_next(&it, &item) == ZA_PROTO_ERR_TLV);
    CHECK(za_proto_frame_encode(0, 1, 0, value, 3, out, sizeof(out), &n) == ZA_PROTO_OK);
    CHECK(za_proto_frame_decode(out, n, NULL, &f) == ZA_PROTO_ERR_TLV);
}

static void test_maximum_payload(void)
{
    /* 静态存储避免嵌入式栈过大；16位 size_t 平台跳过不能表示的整帧。 */
#if SIZE_MAX > 65535u
    static uint8_t payload[65535];
    static uint8_t out[65544];
    size_t used = 0;
    size_t n;
    za_proto_frame_t f;
    while (used + 257u <= sizeof(payload))
    {
        payload[used] = 250;
        payload[used + 1] = 255;
        used += 257;
    }
    CHECK(used == sizeof(payload));
    CHECK(za_proto_frame_encode(1, 99, 0, payload, used, out, sizeof(out), &n) == ZA_PROTO_OK && n == 65544u);
    CHECK(za_proto_frame_decode(out, n, NULL, &f) == ZA_PROTO_OK && f.payload_length == 65535u);
#endif
}

static void test_master_extensions(void)
{
    static const uint8_t payload[] = {4,8,63,0,0,0,0,0,0,128,
        5,5,4,1,0,185,0,5,5,4,2,0,125,0,6,3,1,0,1,
        5,7,6,3,0,0x78,0x56,0x34,0x12,5,7,6,4,0,0xff,0xff,0xff,0xff};
    static const uint8_t widths[] = {0,1,1,2,2,4,4,8,8};
    za_proto_frame_t frame; za_proto_master_t master;
    za_proto_master_value_t value; za_proto_master_event_t event;
    za_proto_item_t item; uint8_t bytes[255], wire[80]; size_t used;
    unsigned type, length;
    CHECK(za_proto_frame_encode(7,5,0,payload,sizeof(payload),wire,sizeof(wire),&used)==ZA_PROTO_OK);
    CHECK(za_proto_frame_decode(wire,used,NULL,&frame)==ZA_PROTO_OK);
    CHECK(za_proto_master_decode(&frame,&master)==ZA_PROTO_OK && master.present==0xf8);
    CHECK(master.function_switches[0]==63 && master.function_switches[7]==128 &&
        master.tire_size_tenths_inch==185 && master.reduction_ratio_tenths==125);
    CHECK(master.utc_time==UINT32_C(0x12345678) && master.total_distance==UINT32_MAX);
    CHECK(master.lengths[6]==7 && master.lengths[7]==7 &&
        master.value_types[2]==ZA_PROTO_VALUE_U32 && master.value_types[3]==ZA_PROTO_VALUE_U32);
    memset(bytes,255,sizeof(bytes)); item.key=5; item.value=bytes;
    for(type=0;type<=9;++type) for(length=0;length<=255;++length)
    {
        bytes[0]=(uint8_t)type; bytes[1]=0x34; bytes[2]=0x12; item.length=(uint8_t)length;
        CHECK(za_proto_master_value_decode(&item,&value)==ZA_PROTO_OK);
        CHECK(value.content_valid == (length>=3 && type<9 && (type==0 || length==3u+widths[type])));
        CHECK(value.raw.length==length);
    }
    for (unsigned id = 1; id <= 8; ++id)
    {
        bytes[1] = (uint8_t)id;
        bytes[2] = 0;
        for (type = 0; type <= 9; ++type)
        {
            bytes[0] = (uint8_t)type;
            for (length = 0; length <= 255; ++length)
            {
                item.length = (uint8_t)length;
                CHECK(za_proto_master_value_decode(&item,&value)==ZA_PROTO_OK);
                CHECK(value.content_valid == (id <= 2 ? type == 4 && length == 5 : type == 6 && length == 7));
            }
        }
    }
    item.key=6;
    for(length=0;length<=255;++length)
    {
        item.length=(uint8_t)length;
        CHECK(za_proto_master_event_decode(&item,&event)==ZA_PROTO_OK && event.content_valid==(length==3));
    }
    item.length=3; bytes[0]=1; bytes[1]=0; bytes[2]=0;
    CHECK(za_proto_master_event_decode(&item,&event)==ZA_PROTO_OK && event.id==1 && event.state==0);
    bytes[2]=127;
    CHECK(za_proto_master_event_decode(&item,&event)==ZA_PROTO_OK && event.state==127);
    item.value=NULL;
    CHECK(za_proto_master_event_decode(&item,&event)==ZA_PROTO_ERR_ARGUMENT);
    CHECK(za_proto_master_value_decode(&item,&value)==ZA_PROTO_ERR_ARGUMENT);
}

int main(void)
{
    RUN(test_crc_and_golden);
    RUN(test_all_vehicle_fields);
    RUN(test_gear_names);
    RUN(test_main_battery_and_fault_code);
    RUN(test_charging_and_sensor);
    RUN(test_master_and_day_night);
    RUN(test_master_extensions);
    RUN(test_sub_mcu_version);
    RUN(test_cruise_control);
    RUN(test_outside_temperature);
    RUN(test_tenths_and_water_int16);
    RUN(test_unknown_duplicate_and_transaction);
    RUN(test_canbox_and_upgrade);
    RUN(test_canbox_text);
    RUN(test_received_key_lengths);
    RUN(test_stream_and_recovery);
    RUN(test_random_chunks_and_two_parsers);
    RUN(test_crypto_adapter);
    RUN(test_bounds_and_bad_input);
    RUN(test_maximum_payload);
    printf("All %u test groups passed.\n", passed);
    return 0;
}
