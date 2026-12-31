#include "za_proto_service.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct
{
    za_proto_service_t service;
    uint8_t rx[1024], tx[1024], wire[4096];
    za_proto_event_t queue[2];
    za_proto_sub_mcu_slot_t versions[2];
    size_t wire_length, write_limit;
    unsigned depth, tx_depth, frames, events, errors, fail_write, starts, master_events;
    uint16_t last_event_id;
    uint8_t last_event_state;
} fixture_t;
static void lock_state(void *user)
{
    fixture_t *f = (fixture_t *)user;
    assert(f->depth == 0); f->depth = 1;
}
static void unlock_state(void *user)
{
    fixture_t *f = (fixture_t *)user;
    assert(f->depth == 1); f->depth = 0;
}
static void lock_tx(void *user)
{
    fixture_t *f = (fixture_t *)user;
    assert(f->tx_depth == 0); f->tx_depth = 1;
}
static void unlock_tx(void *user)
{
    fixture_t *f = (fixture_t *)user;
    assert(f->tx_depth == 1); f->tx_depth = 0;
}
static int write_bytes(void *user, const uint8_t *bytes, size_t count)
{
    fixture_t *f = (fixture_t *)user;
    assert(f->tx_depth == 1);
    if (f->fail_write) { return 0; }
    if (count > f->write_limit) { count = f->write_limit; }
    assert(f->wire_length + count <= sizeof(f->wire));
    memcpy(f->wire + f->wire_length, bytes, count); f->wire_length += count;
    return (int)count;
}
static void observe(void *user, const za_proto_frame_t *frame)
{
    fixture_t *f = (fixture_t *)user;
    za_proto_vehicle_snapshot_t a, b;
    za_proto_service_stats_t stats;
    assert(f->depth == 0);
    assert(za_proto_service_get_vehicle(&f->service, &a) == ZA_PROTO_OK);
    assert(za_proto_service_get_vehicle(&f->service, &b) == ZA_PROTO_OK);
    assert(a.revision == b.revision && a.updated == b.updated);
    assert(za_proto_service_get_stats(&f->service, &stats) == ZA_PROTO_OK && stats.last_frame_id == frame->id);
    assert(za_proto_service_feed(&f->service, NULL, 0, 0) == ZA_PROTO_ERR_BUSY);
    assert(za_proto_service_tick(&f->service, 0) == ZA_PROTO_ERR_BUSY);
    if (frame->command == ZA_PROTO_CMD_MASTER)
    {
        za_proto_master_snapshot_t master;
        assert(za_proto_service_get_master(&f->service,&master) == ZA_PROTO_OK);
        if ((master.updated & master.valid & 4u) && master.value.system_started == 1) { ++f->starts; }
    }
    if (frame->command == ZA_PROTO_CMD_CANBOX)
    {
        za_proto_sub_mcu_snapshot_t child;
        za_proto_result_t result = za_proto_service_get_sub_mcu(&f->service,1,&child);
        assert(result == ZA_PROTO_OK || result == ZA_PROTO_DONE || result == ZA_PROTO_ERR_CAPACITY);
    }
    ++f->frames;
}
static void event_callback(void *user, const za_proto_event_t *event)
{
    fixture_t *f = (fixture_t *)user;
    za_proto_vehicle_snapshot_t snapshot;
    assert(f->depth == 0);
    assert(za_proto_service_get_vehicle(&f->service, &snapshot) == ZA_PROTO_OK);
    assert(snapshot.revision == event->revision);
    /* The event precedes trip TLV on wire, but sees the full frame. */
    assert(snapshot.value.trip_distance == 100);
    ++f->events;
}
static void master_event_callback(void *user, const za_proto_master_event_t *event)
{
    fixture_t *f=(fixture_t *)user; za_proto_master_snapshot_t snapshot;
    assert(!f->depth && event->content_valid);
    assert(za_proto_service_get_master(&f->service,&snapshot)==ZA_PROTO_OK);
    if (event->id == ZA_PROTO_EVENT_CLEAR_TRIP)
    {
        assert((snapshot.valid & 0x38)==0x38 && snapshot.value.tire_size_tenths_inch==185);
    }
    f->last_event_id = event->id;
    f->last_event_state = event->state;
    ++f->master_events;
}
static void error_callback(void *user, za_proto_result_t error)
{
    fixture_t *f = (fixture_t *)user;
    za_proto_service_stats_t stats;
    (void)error;
    assert(f->depth == 0 && za_proto_service_get_stats(&f->service, &stats) == ZA_PROTO_OK);
    ++f->errors;
}
static void init(fixture_t *f, int callback)
{
    za_proto_service_config_t config;
    memset(f, 0, sizeof(*f)); memset(&config, 0, sizeof(config));
    config.rx_buffer = f->rx; config.rx_capacity = sizeof(f->rx);
    config.tx_buffer = f->tx; config.tx_capacity = sizeof(f->tx);
    config.sub_mcu_slots = f->versions; config.sub_mcu_capacity = 2;
    config.events = f->queue; config.event_capacity = 2; config.idle_timeout_ms = 100;
    config.lock = lock_state; config.unlock = unlock_state; config.sync_user = f;
    config.tx_lock = lock_tx; config.tx_unlock = unlock_tx; config.tx_user = f;
    config.write = write_bytes; config.on_frame = observe; config.on_error = error_callback;
    config.on_event = callback ? event_callback : NULL; config.user = f;
    config.on_master_event = master_event_callback;
    assert(za_proto_service_init(&f->service, &config) == ZA_PROTO_OK);
    f->write_limit = 2;
}
static void feed(fixture_t *f, uint8_t command, const uint8_t *payload, size_t count, uint32_t now)
{
    uint8_t frame[1024];
    size_t length;
    assert(za_proto_frame_encode(9, command, 0, payload, count, frame, sizeof(frame), &length) == ZA_PROTO_OK);
    assert(za_proto_service_feed(&f->service, frame, length, now) == ZA_PROTO_OK);
}
static void states(void)
{
    fixture_t f, other;
    za_proto_vehicle_snapshot_t s;
    const uint8_t zero[] = {1,2,0,0};
    const uint8_t gear[] = {2,1,3};
    const uint8_t invalid[] = {1,1,7};
    const uint8_t electric[] = {31,4,0x40,0x7e,5,0,32,4,0xff,0xff,0xff,0xff,33,7,3,2,0,0xef,0xcd,0xab,0x89};
    const uint8_t fault_level_changed[] = {33,7,4,2,0,0xef,0xcd,0xab,0x89};
    const uint8_t old_fault[] = {33,4,0xef,0xcd,0xab,0x89};
    const uint8_t broken[] = {1,2,9,0,2,3,0};
    init(&f, 0); init(&other, 0);
    assert(za_proto_service_get_vehicle(&f.service, &s) == ZA_PROTO_OK && !za_proto_vehicle_field_ok(&s, 1));
    assert(s.age_ms[0] == UINT32_MAX && !s.value.present);
    feed(&f, 1, zero, sizeof(zero), UINT32_MAX - 5u);
    assert(za_proto_service_get_vehicle(&f.service, &s) == ZA_PROTO_OK && za_proto_vehicle_field_ok(&s, 1) && s.value.speed == 0);
    feed(&f, 1, zero, sizeof(zero), UINT32_MAX - 4u);
    assert(za_proto_service_get_vehicle(&f.service, &s) == ZA_PROTO_OK && s.revision == 2 && s.changed == 0 && s.updated == 1);
    feed(&f, 1, gear, sizeof(gear), 5);
    assert(za_proto_service_get_vehicle(&f.service, &s) == ZA_PROTO_OK && s.value.present == 3 && s.age_ms[0] == 10);
    assert(s.updated == 2 && s.changed == 2 && za_proto_vehicle_field_fresh(&s,1,10) && !za_proto_vehicle_field_fresh(&s,1,9));
    feed(&f, 1, invalid, sizeof(invalid), 10);
    assert(za_proto_service_get_vehicle(&f.service, &s) == ZA_PROTO_OK && !za_proto_vehicle_field_ok(&s,1));
    assert(s.value.speed == 7 && s.value.lengths[0] == 1 && s.value.gear == 3);
    feed(&f, 1, electric, sizeof(electric), 20);
    assert(za_proto_service_get_vehicle(&f.service, &s) == ZA_PROTO_OK && za_proto_vehicle_field_ok(&s,33));
    assert(s.value.main_battery_voltage_mv == 360000u && s.value.main_battery_current_raw == UINT32_MAX);
    assert(s.value.fault_code == -INT32_C(1985229329) && (s.updated & UINT64_C(0x100000000)));
    assert(s.value.fault_level == 3 && s.value.fault_type == ZA_PROTO_FAULT_TYPE_MOTOR_CONTROLLER);
    feed(&f, 1, fault_level_changed, sizeof(fault_level_changed), 21);
    assert(za_proto_service_get_vehicle(&f.service, &s) == ZA_PROTO_OK &&
        s.changed == ZA_PROTO_V_PRESENT(33) && s.value.fault_level == 4 &&
        s.value.fault_code == -INT32_C(1985229329));
    feed(&f, 1, old_fault, sizeof(old_fault), 22);
    assert(za_proto_service_get_vehicle(&f.service, &s) == ZA_PROTO_OK && !za_proto_vehicle_field_ok(&s,33) &&
        s.value.lengths[32] == 4 && !s.value.fault_code && !s.value.fault_type && !s.value.fault_level);
    feed(&f, 1, electric, sizeof(electric), 23);
    assert(za_proto_service_get_vehicle(&f.service, &s) == ZA_PROTO_OK && za_proto_vehicle_field_ok(&s,33));
    {
        uint32_t revision = s.revision;
        feed(&f, 1, broken, sizeof(broken), 30);
        assert(za_proto_service_get_vehicle(&f.service, &s) == ZA_PROTO_OK && s.revision == revision && s.value.speed == 7);
    }
    assert(za_proto_service_tick(&f.service, 100000) == ZA_PROTO_OK);
    assert(za_proto_service_get_vehicle(&f.service, &s) == ZA_PROTO_OK && za_proto_vehicle_field_ok(&s,33)); /* No implicit expiry. */
    assert(za_proto_service_get_vehicle(&other.service, &s) == ZA_PROTO_OK && s.value.present == 0);
    puts("PASS state merge, zero/invalid/age/wrap, change metadata, 33 keys and independent instances");
}
static void charging_and_sensor(void)
{
    fixture_t f, other;
    za_proto_vehicle_snapshot_t vehicle;
    za_proto_sensor_snapshot_t sensor;
    const uint8_t charge[] = {34,9,1,255,255,255,255,0xb8,11,0,0};
    const uint8_t missing[] = {34,9,2,255,255,255,255,255,255,255,255};
    const uint8_t invalid[] = {34,8,1,0,0,0,0,0,0,0};
    const uint8_t zero[] = {1,4,0,0,0,0};
    const uint8_t bad_width[] = {1,3,9,0,0};
    const uint8_t unknown[] = {250,1,7};
    const uint8_t broken[] = {1,4,1,0,0,0,2,8,0};
    init(&f, 0); init(&other, 0);
    assert(za_proto_service_get_sensor(&f.service,&sensor) == ZA_PROTO_OK &&
        !sensor.value.present && !sensor.valid && sensor.light_age_ms == UINT32_MAX);
    feed(&f,1,charge,sizeof(charge),10);
    assert(za_proto_service_get_vehicle(&f.service,&vehicle) == ZA_PROTO_OK &&
        za_proto_vehicle_field_ok(&vehicle,34) && vehicle.value.charging.state == 1);
    assert(vehicle.value.charging.voltage_mv == UINT32_MAX && vehicle.value.charging.current_ma == 3000);
    feed(&f,1,charge,sizeof(charge),11);
    assert(za_proto_service_get_vehicle(&f.service,&vehicle) == ZA_PROTO_OK &&
        vehicle.changed == 0 && vehicle.updated == ZA_PROTO_V_PRESENT(34));
    feed(&f,1,missing,sizeof(missing),12);
    assert(za_proto_service_get_vehicle(&f.service,&vehicle) == ZA_PROTO_OK &&
        za_proto_vehicle_field_ok(&vehicle,34) && vehicle.value.charging.current_ma == UINT32_MAX);
    feed(&f,1,invalid,sizeof(invalid),13);
    assert(za_proto_service_get_vehicle(&f.service,&vehicle) == ZA_PROTO_OK &&
        !za_proto_vehicle_field_ok(&vehicle,34) && vehicle.value.lengths[33] == 8);
    feed(&f,4,zero,sizeof(zero),UINT32_MAX-3u);
    assert(za_proto_service_get_sensor(&f.service,&sensor) == ZA_PROTO_OK &&
        sensor.valid == 1 && sensor.changed == 1 && sensor.revision == 1 && sensor.value.light_lux == 0);
    feed(&f,4,zero,sizeof(zero),UINT32_MAX-2u);
    assert(za_proto_service_get_sensor(&f.service,&sensor) == ZA_PROTO_OK && sensor.changed == 0 && sensor.updated == 1);
    feed(&f,4,unknown,sizeof(unknown),2);
    assert(za_proto_service_get_sensor(&f.service,&sensor) == ZA_PROTO_OK &&
        sensor.valid == 1 && sensor.updated == 0 && sensor.revision == 2 && sensor.light_age_ms == 5);
    feed(&f,1,zero,sizeof(zero),3); /* Same KEY in another command cannot overwrite lux. */
    assert(za_proto_service_get_sensor(&f.service,&sensor) == ZA_PROTO_OK && sensor.revision == 2 && sensor.value.light_lux == 0);
    feed(&f,4,broken,sizeof(broken),4);
    assert(za_proto_service_get_sensor(&f.service,&sensor) == ZA_PROTO_OK && sensor.revision == 2);
    feed(&f,4,bad_width,sizeof(bad_width),5);
    assert(za_proto_service_get_sensor(&f.service,&sensor) == ZA_PROTO_OK &&
        !sensor.valid && sensor.value.lengths[0] == 3 && sensor.value.light_lux == 9);
    assert(za_proto_service_get_sensor(&other.service,&sensor) == ZA_PROTO_OK && !sensor.value.present);
    assert(za_proto_service_get_sensor(NULL,&sensor) == ZA_PROTO_ERR_ARGUMENT &&
        za_proto_service_get_sensor(&f.service,NULL) == ZA_PROTO_ERR_ARGUMENT);
    puts("PASS charging sentinel/width/change and independent lux snapshot, zero, command isolation, age/wrap and rejection");
}

static void trip_and_energy(void)
{
    fixture_t f;
    za_proto_vehicle_snapshot_t s;
    const uint8_t extended[] = {
        0x0b,8,123,0,0,0,0xc8,1,0,0, 0x0e,4,0xb8,0x0b,0,0,
        0x0f,2,0x52,3, 0x25,4,0x78,0x56,0x34,0x12
    };
    const uint8_t zero_b[] = {0x0b,8,123,0,0,0,0,0,0,0};
    const uint8_t short_form[] = {0x0b,4,123,0,0,0, 0x0f,1,85};
    const uint8_t invalid[] = {0x0b,5,0,0,0,0,0, 0x0f,3,0,0,0, 0x25,2,1,0};
    const uint8_t full[] = {0x0f,2,0xe8,3};
    const uint8_t above_max[] = {0x0f,2,0xe9,3};
    const uint8_t empty[] = {0x0f,2,0,0};
    const uint64_t trip = ZA_PROTO_V_PRESENT(ZA_PROTO_V_TRIP_DISTANCE);
    const uint64_t level = ZA_PROTO_V_PRESENT(ZA_PROTO_V_LEVEL);
    const uint64_t energy = ZA_PROTO_V_PRESENT(ZA_PROTO_V_DYNAMIC_ENERGY);
    init(&f,0);
    feed(&f,1,extended,sizeof(extended),10);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK);
    assert(s.valid == (trip | level | energy | ZA_PROTO_V_PRESENT(ZA_PROTO_V_RANGE)));
    assert(s.value.trip_distance == 123 && s.value.trip_distance_b == 456 && s.value.range == 3000);
    assert(s.value.level == 850 && s.value.dynamic_energy == UINT32_C(0x12345678));
    feed(&f,1,zero_b,sizeof(zero_b),20);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK && s.changed == trip);
    assert(s.value.lengths[ZA_PROTO_V_TRIP_DISTANCE-1] == 8 && s.value.trip_distance_b == 0);
    assert(s.value.level == 850 && s.age_ms[ZA_PROTO_V_DYNAMIC_ENERGY-1] == 10);
    feed(&f,1,extended,sizeof(extended),30);
    feed(&f,1,short_form,sizeof(short_form),40);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK && s.changed == (trip | level));
    assert((s.valid & (trip | level)) == trip && s.value.trip_distance_b == 0);
    assert(s.value.lengths[ZA_PROTO_V_TRIP_DISTANCE-1] == 4 && s.value.trip_distance == 123);
    assert(s.value.lengths[ZA_PROTO_V_LEVEL-1] == 1 && s.value.level == 0);
    feed(&f,1,invalid,sizeof(invalid),50);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK);
    assert(s.valid == ZA_PROTO_V_PRESENT(ZA_PROTO_V_RANGE) && s.value.range == 3000);
    feed(&f,1,full,sizeof(full),60);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK);
    assert(za_proto_vehicle_field_ok(&s,ZA_PROTO_V_LEVEL) && s.value.level == 1000);
    feed(&f,1,above_max,sizeof(above_max),70);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK);
    assert(!za_proto_vehicle_field_ok(&s,ZA_PROTO_V_LEVEL) && s.value.level == 1001);
    feed(&f,1,empty,sizeof(empty),80);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK);
    assert(za_proto_vehicle_field_ok(&s,ZA_PROTO_V_LEVEL) && s.value.level == 0);
    puts("PASS A/B trip updates, fixed two-byte level 0..1000, range and dynamic energy");
}

static void gears_and_yellow_warning(void)
{
    fixture_t f;
    za_proto_vehicle_snapshot_t s;
    const uint8_t active[] = {2,1,0x24, 0x18,5,0,0,0,0x80,0, 0x19,5,0,0x30,0,0,0};
    const uint8_t clear[] = {0x19,5,0,0x10,0,0,0};
    const uint8_t unknown[] = {2,1,0xff};
    const uint64_t warning_bit = ZA_PROTO_V_PRESENT(ZA_PROTO_V_WARNINGS);
    init(&f,0);
    feed(&f,1,active,sizeof(active),10);
    assert(za_proto_service_get_vehicle(&f.service,&s)==ZA_PROTO_OK);
    assert(s.valid==(ZA_PROTO_V_PRESENT(ZA_PROTO_V_GEAR) | ZA_PROTO_V_PRESENT(ZA_PROTO_V_FAULTS) | warning_bit));
    assert(s.value.gear==ZA_PROTO_GEAR_L && s.value.faults[3]==0x80 && !s.value.faults[4]);
    assert(s.value.warnings[ZA_PROTO_WARNING_YELLOW_BYTE] & ZA_PROTO_WARNING_YELLOW_MASK);
    feed(&f,1,clear,sizeof(clear),20);
    assert(za_proto_service_get_vehicle(&f.service,&s)==ZA_PROTO_OK);
    assert(s.changed==warning_bit && s.value.gear==ZA_PROTO_GEAR_L && s.value.faults[3]==0x80);
    assert(!(s.value.warnings[ZA_PROTO_WARNING_YELLOW_BYTE] & ZA_PROTO_WARNING_YELLOW_MASK));
    assert(s.value.warnings[1]==0x10);
    feed(&f,1,unknown,sizeof(unknown),30);
    assert(za_proto_service_get_vehicle(&f.service,&s)==ZA_PROTO_OK);
    assert(s.value.gear==0xff && za_proto_gear_name(s.value.gear)==NULL);
    puts("PASS gear codes and independent KEY19 B1.bit5 yellow warning");
}

static void trip_energy_ab(void)
{
    fixture_t f;
    za_proto_vehicle_snapshot_t s;
    const uint64_t bit = ZA_PROTO_V_PRESENT(ZA_PROTO_V_TRIP_ENERGY);
    const uint8_t both[] = {0x0d,8,88,0,0,0,0x34,0x12,0,0};
    const uint8_t zero_b[] = {0x0d,8,88,0,0,0,0,0,0,0};
    const uint8_t only_a[] = {0x0d,4,88,0,0,0};
    const uint8_t other[] = {0x0c,4,67,0,0,0, 0x0b,4,123,0,0,0, 0x25,4,99,0,0,0};
    const uint8_t invalid[] = {0x0d,5,88,0,0,0,1};
    init(&f,0);
    feed(&f,1,both,sizeof(both),10);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK);
    assert(s.valid == bit && s.changed == bit && s.value.lengths[ZA_PROTO_V_TRIP_ENERGY-1] == 8);
    assert(s.value.trip_energy == 88 && s.value.trip_energy_b == 0x1234);
    feed(&f,1,other,sizeof(other),20);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK);
    assert(!(s.updated & bit) && s.value.trip_energy_b == 0x1234);
    feed(&f,1,zero_b,sizeof(zero_b),30);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK);
    assert(s.changed == bit && s.value.trip_energy_b == 0 && (s.valid & bit));
    feed(&f,1,zero_b,sizeof(zero_b),40);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK && !s.changed);
    feed(&f,1,both,sizeof(both),50);
    feed(&f,1,only_a,sizeof(only_a),60);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK);
    assert((s.valid & bit) && s.changed == bit && s.value.lengths[ZA_PROTO_V_TRIP_ENERGY-1] == 4);
    assert(s.value.trip_energy == 88 && s.value.trip_energy_b == 0);
    feed(&f,1,invalid,sizeof(invalid),70);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK && !(s.valid & bit));
    assert(s.value.total_energy == 67 && s.value.dynamic_energy == 99 && s.value.trip_distance == 123);
    puts("PASS independent trip energy A/B, changes, A-only fallback and invalid length");
}

static void average_speed(void)
{
    fixture_t f;
    za_proto_vehicle_snapshot_t s;
    const uint8_t key = ZA_PROTO_V_AVERAGE_SPEED;
    const uint64_t bit = ZA_PROTO_V_PRESENT(ZA_PROTO_V_AVERAGE_SPEED);
    const uint8_t zero[] = {0x24,2,0,0};
    const uint8_t speed[] = {0x01,2,0x34,0x12};
    const uint8_t invalid[] = {0x24,1,7};
    const uint8_t average[] = {0x24,2,0xcd,0xab};
    init(&f,0);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK &&
        !(s.value.present & bit) && s.age_ms[key-1u] == UINT32_MAX);
    feed(&f,1,zero,sizeof(zero),10);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK &&
        za_proto_vehicle_field_ok(&s,key) && s.value.average_speed_raw == 0 && s.changed == bit);
    feed(&f,1,speed,sizeof(speed),20);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK &&
        za_proto_vehicle_field_ok(&s,key) && s.value.average_speed_raw == 0 &&
        !(s.updated & bit) && s.age_ms[key-1u] == 10);
    feed(&f,1,invalid,sizeof(invalid),30);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK &&
        !za_proto_vehicle_field_ok(&s,key) && s.value.lengths[key-1u] == 1);
    feed(&f,1,average,sizeof(average),40);
    assert(za_proto_service_get_vehicle(&f.service,&s) == ZA_PROTO_OK &&
        za_proto_vehicle_field_ok(&s,key) && s.value.average_speed_raw == 0xabcd &&
        s.value.speed == 0x1234 && s.updated == bit && s.changed == bit);
    puts("PASS average speed width, little-endian value, validity and independent age");
}

static void master_and_day_night(void)
{
    fixture_t f, other;
    za_proto_master_snapshot_t s;
    za_proto_vehicle_snapshot_t vehicle;
    za_proto_event_t event;
    const uint8_t all[] = {3,1,1,1,4,255,255,255,255,2,4,0xe8,3,0,0};
    const uint8_t stop[] = {2,4,0,0,0,0};
    const uint8_t invalid[] = {1,2,9,0};
    const uint8_t broken[] = {1,4,1,0,0,0,3,9,1};
    const uint8_t unknown[] = {250,1,7};
    const uint8_t day[] = {35,1,0};
    const uint8_t night[] = {35,1,1};
    const uint8_t invalid_day[] = {35,2,1,0};
    init(&f,0); init(&other,0);
    assert(za_proto_service_get_master(&f.service,&s) == ZA_PROTO_OK && !s.value.present && s.age_ms[0] == UINT32_MAX);
    feed(&f,5,all,sizeof(all),UINT32_MAX-2u);
    assert(za_proto_service_get_master(&f.service,&s) == ZA_PROTO_OK && s.valid == 7 &&
        s.updated == 7 && s.changed == 7 && s.value.heartbeat_count == UINT32_MAX && s.value.heartbeat_interval_ms == 1000);
    feed(&f,5,all,sizeof(all),UINT32_MAX-1u);
    assert(za_proto_service_get_master(&f.service,&s) == ZA_PROTO_OK && !s.changed && f.starts == 2);
    feed(&f,5,stop,sizeof(stop),3);
    assert(za_proto_service_get_master(&f.service,&s) == ZA_PROTO_OK && s.value.heartbeat_interval_ms == 0 &&
        s.updated == 2 && s.changed == 2 && s.age_ms[0] == 5 && s.revision == 3);
    feed(&f,5,invalid,sizeof(invalid),4);
    assert(za_proto_service_get_master(&f.service,&s) == ZA_PROTO_OK && !(s.valid & 1) && s.value.lengths[0] == 2);
    feed(&f,5,broken,sizeof(broken),5);
    assert(za_proto_service_get_master(&f.service,&s) == ZA_PROTO_OK && s.revision == 4 && f.starts == 2);
    feed(&f,5,unknown,sizeof(unknown),6);
    assert(za_proto_service_get_master(&f.service,&s) == ZA_PROTO_OK && !s.updated && !s.changed && s.revision == 4);
    feed(&f,1,day,sizeof(day),7);
    assert(za_proto_service_get_vehicle(&f.service,&vehicle) == ZA_PROTO_OK &&
        za_proto_vehicle_field_ok(&vehicle,35) && vehicle.value.day_night == 0);
    feed(&f,1,night,sizeof(night),8);
    assert(za_proto_service_get_vehicle(&f.service,&vehicle) == ZA_PROTO_OK &&
        vehicle.value.day_night == 1 && vehicle.changed == ZA_PROTO_V_PRESENT(35));
    feed(&f,1,invalid_day,sizeof(invalid_day),9);
    assert(za_proto_service_get_vehicle(&f.service,&vehicle) == ZA_PROTO_OK && !za_proto_vehicle_field_ok(&vehicle,35));
    assert(za_proto_service_poll_event(&f.service,&event) == ZA_PROTO_DONE); /* Master notices are not button events. */
    assert(za_proto_service_get_master(&other.service,&s) == ZA_PROTO_OK && !s.value.present);
    assert(za_proto_service_get_master(NULL,&s) == ZA_PROTO_ERR_ARGUMENT &&
        za_proto_service_get_master(&f.service,NULL) == ZA_PROTO_ERR_ARGUMENT);
    puts("PASS master snapshot, zero interval, startup repeated notifications, ages/wrap and day/night validity");
}

static void sub_mcu_versions(void)
{
    fixture_t f, disabled;
    za_proto_sub_mcu_snapshot_t snapshot, unchanged;
    za_proto_canbox_t canbox;
    za_proto_service_stats_t stats;
    za_proto_service_config_t config;
    uint8_t maximum[257];
    const uint8_t both[] = {3,4,'M','A','I','N',5,4,1,'1','.','0',5,4,2,'2','.','0'};
    const uint8_t repeated[] = {5,2,1,'A',5,3,1,0,'Z'};
    const uint8_t full[] = {5,2,3,'X'};
    const uint8_t invalid[] = {5,2,0,'X',5,0};
    const uint8_t empty[] = {5,1,2};
    const uint8_t broken[] = {5,2,1,'Q',5,9,2};
    init(&f,0); init(&disabled,0);
    memset(&snapshot,0xa5,sizeof(snapshot)); unchanged = snapshot;
    assert(za_proto_service_get_sub_mcu(&f.service,1,&snapshot) == ZA_PROTO_DONE &&
        memcmp(&snapshot,&unchanged,sizeof(snapshot)) == 0);
    feed(&f,3,both,sizeof(both),UINT32_MAX-3u);
    assert(za_proto_service_get_sub_mcu(&f.service,1,&snapshot) == ZA_PROTO_OK &&
        snapshot.mcu_id == 1 && snapshot.version_length == 3 && memcmp(snapshot.version,"1.0",3) == 0);
    assert(za_proto_service_get_sub_mcu(&f.service,2,&snapshot) == ZA_PROTO_OK &&
        memcmp(snapshot.version,"2.0",3) == 0);
    assert(za_proto_service_get_canbox(&f.service,&canbox) == ZA_PROTO_OK &&
        canbox.present == 4 && memcmp(canbox.version,"MAIN",4) == 0);
    feed(&f,3,repeated,sizeof(repeated),2);
    assert(za_proto_service_get_sub_mcu(&f.service,1,&snapshot) == ZA_PROTO_OK &&
        snapshot.version_length == 2 && snapshot.version[0] == 0 && snapshot.version[1] == 'Z' && snapshot.version[2] == 0);
    assert(za_proto_service_get_sub_mcu(&f.service,2,&snapshot) == ZA_PROTO_OK &&
        snapshot.age_ms == 6 && memcmp(snapshot.version,"2.0",3) == 0);
    feed(&f,3,full,sizeof(full),3);
    assert(za_proto_service_get_sub_mcu(&f.service,3,&snapshot) == ZA_PROTO_DONE);
    feed(&f,3,invalid,sizeof(invalid),4);
    feed(&f,1,repeated,sizeof(repeated),5); /* KEY05 in vehicle data cannot update versions. */
    feed(&f,3,broken,sizeof(broken),6);
    assert(za_proto_service_get_stats(&f.service,&stats) == ZA_PROTO_OK &&
        stats.sub_mcu_updates == 4 && stats.sub_mcu_drops == 1);
    feed(&f,3,empty,sizeof(empty),7);
    assert(za_proto_service_get_sub_mcu(&f.service,2,&snapshot) == ZA_PROTO_OK &&
        snapshot.version_length == 0 && snapshot.version[0] == 0 && snapshot.age_ms == 0);
    maximum[0] = 5; maximum[1] = 255; maximum[2] = 1;
    memset(maximum+3,0xa5,254); maximum[3] = 0; maximum[256] = 255;
    feed(&f,3,maximum,sizeof(maximum),8);
    assert(za_proto_service_get_sub_mcu(&f.service,1,&snapshot) == ZA_PROTO_OK &&
        snapshot.version_length == 254 && snapshot.version[0] == 0 && snapshot.version[253] == 255);
    assert(za_proto_service_get_sub_mcu(&f.service,0,&snapshot) == ZA_PROTO_ERR_ARGUMENT &&
        za_proto_service_get_sub_mcu(NULL,1,&snapshot) == ZA_PROTO_ERR_ARGUMENT &&
        za_proto_service_get_sub_mcu(&f.service,1,NULL) == ZA_PROTO_ERR_ARGUMENT);
    config = disabled.service.config;
    config.sub_mcu_slots = NULL; config.sub_mcu_capacity = 0;
    assert(za_proto_service_init(&disabled.service,&config) == ZA_PROTO_OK);
    feed(&disabled,3,both,sizeof(both),1);
    assert(za_proto_service_get_sub_mcu(&disabled.service,1,&snapshot) == ZA_PROTO_ERR_CAPACITY);
    config.sub_mcu_capacity = 1;
    assert(za_proto_service_init(&disabled.service,&config) == ZA_PROTO_ERR_ARGUMENT);
    config.sub_mcu_slots = f.versions; config.sub_mcu_capacity = SIZE_MAX;
    assert(za_proto_service_init(&disabled.service,&config) == ZA_PROTO_ERR_ARGUMENT);
    puts("PASS per-ID child versions, binary/empty values, independent parent, full cache, wrap, disabled cache and bad configuration");
}

static void events(void)
{
    fixture_t f;
    za_proto_event_t event;
    za_proto_service_stats_t stats;
    const uint8_t payload[] = {
        0x1B,3,0x0A,2,254, 0x1B,3,0x0A,2,254, 0x1B,3,0x14,1,255, 0x1B,3,0x19,4,0, 11,4,100,0,0,0};
    const uint8_t unknown[] = {0x1B,3,0xFE,0xFF,1};
    const uint8_t new_buttons[] = {0x1B,3,0x1D,2,2, 0x1B,3,0x28,2,3};
    init(&f, 0);
    feed(&f, 1, payload, sizeof(payload), 10);
    assert(za_proto_service_get_stats(&f.service, &stats) == ZA_PROTO_OK && stats.button_events == 3 && stats.event_drops == 1);
    assert(za_proto_service_poll_event(&f.service, &event) == ZA_PROTO_OK && event.sequence == 254 &&
        event.button == ZA_PROTO_BUTTON_NEXT_TRACK && event.action == ZA_PROTO_BUTTON_SHORT_PRESS);
    assert(za_proto_service_poll_event(&f.service, &event) == ZA_PROTO_OK && event.sequence == 255 &&
        event.button == ZA_PROTO_BUTTON_ANSWER && event.action == ZA_PROTO_BUTTON_PRESS);
    assert(za_proto_service_poll_event(&f.service, &event) == ZA_PROTO_DONE);
    feed(&f, 1, unknown, sizeof(unknown), 15);
    assert(za_proto_service_poll_event(&f.service, &event) == ZA_PROTO_OK &&
        event.button == 0xFE && event.action == 0xFF && event.sequence == 1);
    feed(&f, 1, new_buttons, sizeof(new_buttons), 16);
    assert(za_proto_service_poll_event(&f.service, &event) == ZA_PROTO_OK && event.sequence == 2 &&
        event.button == ZA_PROTO_BUTTON_SCREEN_OFF && event.action == ZA_PROTO_BUTTON_SHORT_PRESS);
    assert(za_proto_service_poll_event(&f.service, &event) == ZA_PROTO_OK && event.sequence == 3 &&
        event.button == ZA_PROTO_BUTTON_BACKLIGHT_ON && event.action == ZA_PROTO_BUTTON_SHORT_PRESS);
    feed(&f, 1, payload, 5, 20); /* Earlier sequence is accepted: only adjacent duplicate suppressed. */
    assert(za_proto_service_poll_event(&f.service, &event) == ZA_PROTO_OK && event.sequence == 254);
    init(&f, 1);
    feed(&f, 1, payload, sizeof(payload), 30);
    assert(f.events == 3 && za_proto_service_poll_event(&f.service, &event) == ZA_PROTO_DONE);
    assert(za_proto_service_get_stats(&f.service, &stats) == ZA_PROTO_OK && stats.event_drops == 0);
    puts("PASS ordered/deduplicated/wrapped button events, observable queue overflow and unlocked callback mode");
}
static void transmission(void)
{
    fixture_t f;
    za_proto_frame_t frame;
    za_proto_item_t item;
    uint8_t data[] = {0x34,0x12};
    size_t length;
    init(&f, 0);
    item.key = 1; item.length = 2; item.value = data;
    assert(za_proto_service_send_items(&f.service,1,&item,1) == ZA_PROTO_OK && f.wire_length == 13);
    assert(za_proto_frame_decode(f.wire,13,NULL,&frame) == ZA_PROTO_OK && frame.id == 0);
    assert(za_proto_service_send_items(&f.service,1,&item,1) == ZA_PROTO_OK && f.wire_length == 26);
    assert(za_proto_frame_decode(f.wire+13,13,NULL,&frame) == ZA_PROTO_OK && frame.id == 1);
    f.fail_write = 1;
    assert(za_proto_service_send_items(&f.service,1,&item,1) == ZA_PROTO_ERR_IO && f.tx_depth == 0);
    memcpy(f.tx,"\x01\x02\x34\x12",4);
    assert(za_proto_frame_encode(8,1,0,f.tx,4,f.tx,sizeof(f.tx),&length) == ZA_PROTO_OK);
    assert(za_proto_frame_decode(f.tx,length,NULL,&frame) == ZA_PROTO_OK && frame.id == 8 && frame.payload[2] == 0x34);
    puts("PASS shared TX IDs, short writes, write failure and overlapping in-place codec");
}
static void timeout_and_metadata(void)
{
    fixture_t f;
    za_proto_canbox_t canbox;
    za_proto_service_stats_t stats;
    const uint8_t metadata[] = {1,1,10,2,4,1,2,3,4,3,3,'V','1','x',4,5,'*','.','z','b','o'};
    const uint8_t empty[] = {4,0};
    const uint8_t header[] = {0x5a,0x4f,0,1,0,4,0};
    init(&f,0);
    feed(&f,3,metadata,sizeof(metadata),100);
    feed(&f,3,empty,sizeof(empty),101);
    assert(za_proto_service_get_canbox(&f.service,&canbox) == ZA_PROTO_OK && canbox.present == 15);
    assert(canbox.vendor_id == 10 && canbox.model_id == UINT32_C(0x04030201));
    assert(canbox.lengths[2] == 3 && canbox.version[2] == 'x' && canbox.lengths[3] == 0);
    assert(za_proto_service_feed(&f.service,header,sizeof(header),UINT32_MAX-10u) == ZA_PROTO_OK);
    assert(za_proto_service_tick(&f.service,88) == ZA_PROTO_OK && f.service.parser.used == sizeof(header));
    assert(za_proto_service_tick(&f.service,89) == ZA_PROTO_OK && f.service.parser.used == 0);
    assert(za_proto_service_get_stats(&f.service,&stats) == ZA_PROTO_OK && stats.timeouts == 1);
    puts("PASS CANBox partial/empty text, exact timeout and unsigned clock wrap");
}
static void master_extensions(void)
{
    fixture_t f; za_proto_master_snapshot_t s;
    static const uint8_t payload[]={6,3,1,0,1,4,8,63,0,0,0,0,0,0,128,
        5,5,4,1,0,185,0,5,5,4,2,0,125,0,6,3,1,0,0};
    static const uint8_t wrong_type[]={5,5,3,1,0,185,0};
    static const uint8_t wrong_event[]={6,5,1,0,1,0,0};
    static const uint8_t trip_ab[]={0x0b,8,12,0,0,0,34,0,0,0};
    static const uint8_t clear_b[]={6,3,1,0,2};
    static const uint8_t display_b[]={6,3,5,0,2};
    static const uint8_t display_default[]={6,3,5,0,0};
    za_proto_vehicle_snapshot_t vehicle;
    static const uint8_t bluetooth[]={6,3,2,0,1};
    static const uint8_t projection[]={6,3,3,0,3};
    init(&f,0); feed(&f,5,payload,sizeof(payload),20);
    assert(za_proto_service_get_master(&f.service,&s)==ZA_PROTO_OK && s.valid==0x38 && s.changed==0x38);
    assert(f.master_events==2 && s.value.function_switches[7]==128 && s.value.reduction_ratio_tenths==125);
    feed(&f,5,payload,sizeof(payload),25);
    assert(za_proto_service_get_master(&f.service,&s)==ZA_PROTO_OK && !s.changed && f.master_events==4);
    feed(&f,1,trip_ab,sizeof(trip_ab),26);
    feed(&f,5,clear_b,sizeof(clear_b),27);
    assert(f.master_events==5 && f.last_event_id==ZA_PROTO_EVENT_CLEAR_TRIP && f.last_event_state==ZA_PROTO_CLEAR_TRIP_B);
    feed(&f,5,display_b,sizeof(display_b),28);
    assert(f.master_events==6 && f.last_event_id==ZA_PROTO_EVENT_TRIP_DISPLAY && f.last_event_state==ZA_PROTO_TRIP_DISPLAY_B);
    feed(&f,5,display_default,sizeof(display_default),29);
    assert(f.master_events==7 && f.last_event_id==ZA_PROTO_EVENT_TRIP_DISPLAY && f.last_event_state==ZA_PROTO_TRIP_DISPLAY_DEFAULT);
    assert(za_proto_service_get_vehicle(&f.service,&vehicle)==ZA_PROTO_OK);
    assert(vehicle.value.trip_distance==12 && vehicle.value.trip_distance_b==34);
    feed(&f,5,wrong_type,sizeof(wrong_type),30);
    assert(za_proto_service_get_master(&f.service,&s)==ZA_PROTO_OK && !(s.valid & 0x10) &&
        (s.valid & 0x28)==0x28 && s.changed==0x10 && s.age_ms[4]==0 && s.age_ms[5]==5);
    feed(&f,5,wrong_event,sizeof(wrong_event),35);
    assert(f.master_events==7 && f.last_event_id==ZA_PROTO_EVENT_TRIP_DISPLAY && f.last_event_state==ZA_PROTO_TRIP_DISPLAY_DEFAULT);
    feed(&f,5,bluetooth,sizeof(bluetooth),36);
    assert(f.master_events==8 && f.last_event_id==ZA_PROTO_EVENT_BLUETOOTH_CONNECTION && f.last_event_state==1);
    feed(&f,5,projection,sizeof(projection),37);
    assert(f.master_events==9 && f.last_event_id==ZA_PROTO_EVENT_PROJECTION_CONNECTION &&
        f.last_event_state==ZA_PROTO_PROJECTION_HICAR);
    puts("PASS CMD05 switches, typed values, trip clear/display, event ordering and invalid widths");
}

static void maintenance_and_reset_reason(void)
{
    fixture_t f;
    za_proto_vehicle_snapshot_t v;
    za_proto_master_snapshot_t s;
    const uint8_t report[] = {0x26,4,0x88,0x13,0,0, 0x27,4,0,0,0,0,
        0x28,4,0,0,0,0x80, 0x29,4,0xff,0xff,0xff,0xff};
    const uint8_t short_report[] = {0x27,2,1,0};
    const uint8_t settings[] = {5,7,6,4,0,42,0,0,0, 5,7,6,5,0,0,0,0,0, 5,7,6,6,0,0x10,0x27,0,0,
        5,7,6,7,0,0xff,0xff,0xff,0xff, 5,7,6,8,0,0,0,0,0x80, 6,3,6,0,3};
    const uint8_t repeated[] = {5,7,6,8,0,10,0,0,0, 5,7,6,8,0,20,0,0,0};
    const uint8_t invalid[] = {5,7,5,4,0,1,0,0,0, 5,7,5,5,0,0,0,0,0, 5,5,6,7,0,1,0};
    const uint8_t reset[] = {6,3,6,0,0xff};
    const uint64_t reported = ZA_PROTO_V_PRESENT(ZA_PROTO_V_TIRE_MAINTENANCE) |
        ZA_PROTO_V_PRESENT(ZA_PROTO_V_OIL_MAINTENANCE) | ZA_PROTO_V_PRESENT(ZA_PROTO_V_OIL_FILTER_MAINTENANCE) |
        ZA_PROTO_V_PRESENT(ZA_PROTO_V_CABIN_FILTER_MAINTENANCE);
    const uint16_t configured = ZA_PROTO_M_TOTAL_DISTANCE_PRESENT | ZA_PROTO_M_TIRE_MAINTENANCE_PRESENT |
        ZA_PROTO_M_OIL_MAINTENANCE_PRESENT | ZA_PROTO_M_OIL_FILTER_MAINTENANCE_PRESENT | ZA_PROTO_M_CABIN_FILTER_MAINTENANCE_PRESENT;
    init(&f,0);
    feed(&f,1,report,sizeof(report),10);
    assert(za_proto_service_get_vehicle(&f.service,&v)==ZA_PROTO_OK);
    assert(v.valid==reported && v.updated==reported && v.changed==reported);
    assert(v.value.tire_maintenance_km==5000 && v.value.oil_maintenance_km==0 &&
        v.value.oil_filter_maintenance_km==UINT32_C(0x80000000) && v.value.cabin_filter_maintenance_km==UINT32_MAX);
    feed(&f,5,settings,sizeof(settings),20);
    assert(za_proto_service_get_master(&f.service,&s)==ZA_PROTO_OK);
    assert(s.valid==configured && s.updated==configured && s.changed==configured && s.value.present==configured);
    assert(s.value.total_distance==42 && s.value.tire_maintenance_km==0 && s.value.oil_maintenance_km==10000 &&
        s.value.oil_filter_maintenance_km==UINT32_MAX && s.value.cabin_filter_maintenance_km==UINT32_C(0x80000000));
    assert(f.master_events==1 && f.last_event_id==ZA_PROTO_EVENT_RESET_REASON && f.last_event_state==ZA_PROTO_RESET_FORCED);
    feed(&f,5,repeated,sizeof(repeated),30);
    assert(za_proto_service_get_master(&f.service,&s)==ZA_PROTO_OK);
    assert(s.valid==configured && s.updated==ZA_PROTO_M_CABIN_FILTER_MAINTENANCE_PRESENT && s.changed==s.updated);
    assert(s.value.cabin_filter_maintenance_km==20 && s.age_ms[11]==0 && s.age_ms[9]==10);
    feed(&f,5,invalid,sizeof(invalid),40);
    assert(za_proto_service_get_master(&f.service,&s)==ZA_PROTO_OK);
    assert(s.valid==(ZA_PROTO_M_OIL_MAINTENANCE_PRESENT | ZA_PROTO_M_CABIN_FILTER_MAINTENANCE_PRESENT));
    assert(s.value.value_types[4]==ZA_PROTO_VALUE_I32 && s.value.lengths[10]==5);
    feed(&f,5,reset,sizeof(reset),50);
    feed(&f,5,reset,sizeof(reset),60);
    assert(f.master_events==3 && f.last_event_id==ZA_PROTO_EVENT_RESET_REASON && f.last_event_state==ZA_PROTO_RESET_UNKNOWN);
    assert(za_proto_service_get_master(&f.service,&s)==ZA_PROTO_OK);
    assert(!s.updated && !s.changed && s.value.oil_maintenance_km==10000 && s.age_ms[9]==40);
    assert(za_proto_service_get_vehicle(&f.service,&v)==ZA_PROTO_OK && v.value.oil_maintenance_km==0 && v.valid==reported);
    feed(&f,1,short_report,sizeof(short_report),70);
    assert(za_proto_service_get_vehicle(&f.service,&v)==ZA_PROTO_OK);
    assert(v.valid==(reported & ~ZA_PROTO_V_PRESENT(ZA_PROTO_V_OIL_MAINTENANCE)) && v.age_ms[40]==60);
    puts("PASS maintenance mileage: CMD01/CMD05 isolation, high bits, invalid data and reset reasons");
}

static void master_time_and_distance(void)
{
    fixture_t f;
    za_proto_master_snapshot_t s;
    za_proto_vehicle_snapshot_t vehicle;
    const uint8_t reported[] = {0x0a,4,42,0,0,0};
    const uint8_t both[] = {5,7,6,3,0,0,0,0,0x80, 5,7,6,4,0,0xff,0xff,0xff,0xff};
    const uint8_t repeated[] = {5,7,6,3,0,7,0,0,0, 5,7,6,3,0,0,0,0,0};
    const uint8_t signed_time[] = {5,7,5,3,0,0,0,0,0};
    const uint8_t short_distance[] = {5,5,6,4,0,1,0};
    const uint8_t clear_total[] = {6,3,4,0,1}, total_idle[] = {6,3,4,0,0};
    const uint8_t utc = ZA_PROTO_M_UTC_TIME_PRESENT;
    const uint8_t distance = ZA_PROTO_M_TOTAL_DISTANCE_PRESENT;
    init(&f,0);
    feed(&f,1,reported,sizeof(reported),10);
    feed(&f,5,both,sizeof(both),20);
    assert(za_proto_service_get_master(&f.service,&s)==ZA_PROTO_OK);
    assert(s.valid==(utc | distance) && s.updated==s.valid && s.changed==s.valid);
    assert(s.value.utc_time==UINT32_C(0x80000000) && s.value.total_distance==UINT32_MAX);
    feed(&f,5,repeated,sizeof(repeated),30);
    assert(za_proto_service_get_master(&f.service,&s)==ZA_PROTO_OK);
    assert(s.valid==(utc | distance) && s.updated==utc && s.changed==utc);
    assert(s.value.utc_time==0 && s.value.total_distance==UINT32_MAX && s.age_ms[6]==0 && s.age_ms[7]==10);
    feed(&f,5,signed_time,sizeof(signed_time),40);
    assert(za_proto_service_get_master(&f.service,&s)==ZA_PROTO_OK && s.valid==distance && s.changed==utc);
    feed(&f,5,short_distance,sizeof(short_distance),50);
    assert(za_proto_service_get_master(&f.service,&s)==ZA_PROTO_OK && !s.valid && s.changed==distance);
    feed(&f,5,both,sizeof(both),60);
    assert(za_proto_service_get_master(&f.service,&s)==ZA_PROTO_OK && s.valid==(utc | distance));
    assert(za_proto_service_get_vehicle(&f.service,&vehicle)==ZA_PROTO_OK && vehicle.value.total_distance==42);
    assert(!f.starts && !f.master_events);

    /* KEY06 event 0004 must not overwrite KEY05 parameter 0004 or CMD01 mileage. */
    feed(&f,5,clear_total,sizeof(clear_total),70);
    assert(f.master_events==1 && f.last_event_id==ZA_PROTO_EVENT_CLEAR_TOTAL_DISTANCE && f.last_event_state==1);
    feed(&f,5,clear_total,sizeof(clear_total),80);
    assert(f.master_events==2 && f.last_event_id==ZA_PROTO_EVENT_CLEAR_TOTAL_DISTANCE && f.last_event_state==1);
    feed(&f,5,total_idle,sizeof(total_idle),90);
    assert(f.master_events==3 && f.last_event_id==ZA_PROTO_EVENT_CLEAR_TOTAL_DISTANCE && f.last_event_state==0);
    assert(za_proto_service_get_master(&f.service,&s)==ZA_PROTO_OK && s.valid==(utc | distance));
    assert(s.value.total_distance==UINT32_MAX && s.age_ms[7]==30);
    assert(za_proto_service_get_vehicle(&f.service,&vehicle)==ZA_PROTO_OK && vehicle.value.total_distance==42);
    puts("PASS CMD05 UTC and total distance: validity, duplicate IDs, ages, clear events and CMD01 isolation");
}

int main(void)
{
    maintenance_and_reset_reason();
    master_time_and_distance();
    gears_and_yellow_warning();
    states(); charging_and_sensor(); trip_and_energy(); trip_energy_ab(); average_speed(); master_and_day_night(); master_extensions(); sub_mcu_versions(); events(); transmission(); timeout_and_metadata();
    puts("All service contract tests passed.");
    return 0;
}
