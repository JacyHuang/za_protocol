#include "za_proto_master_app.h"
#include "za_proto_mcu_host.h"
#include <assert.h>
#include <string.h>

typedef struct
{
    uint8_t wire[128];
    uint8_t packet[4 + ZA_PROTO_MAX_FIRMWARE_DATA];
    uint8_t bytes[16];
    uint8_t bitmap[2];
    size_t wire_length, packet_length;
    unsigned writes, allocations, frees;
    uint8_t key;
    int reject_write;
} fixture_t;

static int write_frame(void *user, const uint8_t *data, size_t length)
{
    fixture_t *f = user;

    if (f->reject_write) return -1;
    assert(length <= sizeof(f->wire));
    memcpy(f->wire, data, length);
    f->wire_length = length;
    ++f->writes;
    return (int)length;
}

static void check_master(fixture_t *f, uint8_t key, const uint8_t *bytes, size_t length)
{
    za_proto_frame_t frame;
    za_proto_iterator_t it;
    za_proto_item_t item;

    assert(za_proto_frame_decode(f->wire, f->wire_length, NULL, &frame) == ZA_PROTO_OK);
    assert(frame.command == ZA_PROTO_CMD_MASTER);
    assert(za_proto_iterator_init(&it, &frame) == ZA_PROTO_OK);
    assert(za_proto_iterator_next(&it, &item) == ZA_PROTO_OK);
    assert(item.key == key && item.length == length);
    assert(!memcmp(item.value, bytes, length));
    assert(za_proto_iterator_next(&it, &item) == ZA_PROTO_DONE);
}

static void check_heartbeat(void)
{
    fixture_t f = {0};
    uint8_t rx[128], tx[128], value[7];
    za_proto_heartbeat_t heartbeat;
    za_proto_service_t service;
    const uint64_t start = UINT64_C(4294967000);
    const uint8_t stopped[] = {1}, first[] = {0, 0, 0, 0}, second[] = {1, 0, 0, 0};
    const uint8_t clear_states[] = {ZA_PROTO_CLEAR_TRIP_IDLE, ZA_PROTO_CLEAR_TRIP_A, ZA_PROTO_CLEAR_TRIP_B};
    const uint8_t display_states[] = {ZA_PROTO_TRIP_DISPLAY_DEFAULT, ZA_PROTO_TRIP_DISPLAY_A, ZA_PROTO_TRIP_DISPLAY_B};
    uint8_t state;
    const uint8_t clear_total[] = {4, 0, 1}, total_idle[] = {4, 0, 0};
    const uint8_t bluetooth[] = {2, 0, 1}, android_auto[] = {3, 0, 2}, hicar[] = {3, 0, 3};
    const uint8_t tire[] = {ZA_PROTO_VALUE_U16, ZA_PROTO_VALUE_TIRE_SIZE, 0, 185, 0};
    const uint8_t utc[] = {6,3,0,0x78,0x56,0x34,0x12};
    const uint8_t distance[] = {6,4,0,0xff,0xff,0xff,0xff};
    const uint8_t maintenance[] = {6,5,0,0x88,0x13,0,0};
    const uint8_t reasons[] = {ZA_PROTO_RESET_SOFTWARE, ZA_PROTO_RESET_UPGRADE, ZA_PROTO_RESET_FORCED, ZA_PROTO_RESET_UNKNOWN};
    const za_proto_service_config_t config = {
        .rx_buffer = rx, .rx_capacity = sizeof(rx),
        .tx_buffer = tx, .tx_capacity = sizeof(tx),
        .write = write_frame, .tx_user = &f,
    };
    za_proto_item_t item;

    assert(za_proto_service_init(&service, &config) == ZA_PROTO_OK);
    assert(za_proto_master_send_started(&service) == ZA_PROTO_OK);
    check_master(&f, ZA_PROTO_M_SYSTEM_STARTED, stopped, sizeof(stopped));
    za_proto_heartbeat_init(&heartbeat, start);
    assert(za_proto_heartbeat_poll(&heartbeat, &service, start + 999) == 1 && f.writes == 1);
    za_proto_heartbeat_set_interval(&heartbeat, 1000, start + 999);
    assert(za_proto_heartbeat_poll(&heartbeat, &service, start + 1000) == 1000 && f.writes == 2);
    check_master(&f, ZA_PROTO_M_HEARTBEAT, first, sizeof(first));

    za_proto_heartbeat_set_interval(&heartbeat, 0, start + 1500);
    assert(za_proto_heartbeat_poll(&heartbeat, &service, start + 2000) == UINT32_MAX && f.writes == 2);
    za_proto_heartbeat_set_interval(&heartbeat, UINT32_MAX, start + 2500);
    assert(za_proto_heartbeat_poll(&heartbeat, &service, start + 2501) == UINT32_MAX - 1u);
    za_proto_heartbeat_set_interval(&heartbeat, 10, start + 2501);
    f.reject_write = 1;
    assert(za_proto_heartbeat_poll(&heartbeat, &service, start + 2511) == 10 && f.writes == 2);
    f.reject_write = 0;
    assert(za_proto_heartbeat_poll(&heartbeat, &service, start + 2521) == 10 && f.writes == 3);
    check_master(&f, ZA_PROTO_M_HEARTBEAT, second, sizeof(second));

    for (state = 0; state <= 2; ++state)
    {
        const uint8_t clear[] = {1, 0, state};
        const uint8_t display[] = {5, 0, state};
        assert(za_proto_master_send_event(&service, ZA_PROTO_EVENT_CLEAR_TRIP, clear_states[state]) == ZA_PROTO_OK);
        check_master(&f, ZA_PROTO_M_EVENT, clear, sizeof(clear));
        assert(za_proto_master_send_event(&service, ZA_PROTO_EVENT_TRIP_DISPLAY, display_states[state]) == ZA_PROTO_OK);
        check_master(&f, ZA_PROTO_M_EVENT, display, sizeof(display));
    }
    assert(za_proto_master_send_event(&service, ZA_PROTO_EVENT_CLEAR_TRIP, 3) == ZA_PROTO_ERR_ARGUMENT);
    assert(za_proto_master_send_event(&service, ZA_PROTO_EVENT_TRIP_DISPLAY, 3) == ZA_PROTO_ERR_ARGUMENT);
    assert(za_proto_master_send_event(&service, ZA_PROTO_EVENT_CLEAR_TOTAL_DISTANCE, 1) == ZA_PROTO_OK);
    check_master(&f, ZA_PROTO_M_EVENT, clear_total, sizeof(clear_total));
    assert(za_proto_master_send_event(&service, ZA_PROTO_EVENT_CLEAR_TOTAL_DISTANCE, 0) == ZA_PROTO_OK);
    check_master(&f, ZA_PROTO_M_EVENT, total_idle, sizeof(total_idle));
    assert(za_proto_master_send_event(&service, ZA_PROTO_EVENT_CLEAR_TOTAL_DISTANCE, 2) == ZA_PROTO_ERR_ARGUMENT);
    assert(za_proto_master_send_event(&service, ZA_PROTO_EVENT_BLUETOOTH_CONNECTION, 1) == ZA_PROTO_OK);
    check_master(&f, ZA_PROTO_M_EVENT, bluetooth, sizeof(bluetooth));
    assert(za_proto_master_send_event(&service, ZA_PROTO_EVENT_BLUETOOTH_CONNECTION, 2) == ZA_PROTO_ERR_ARGUMENT);
    assert(za_proto_master_send_event(&service, ZA_PROTO_EVENT_PROJECTION_CONNECTION,
        ZA_PROTO_PROJECTION_ANDROID_AUTO) == ZA_PROTO_OK);
    check_master(&f, ZA_PROTO_M_EVENT, android_auto, sizeof(android_auto));
    assert(za_proto_master_send_event(&service, ZA_PROTO_EVENT_PROJECTION_CONNECTION,
        ZA_PROTO_PROJECTION_HICAR) == ZA_PROTO_OK);
    check_master(&f, ZA_PROTO_M_EVENT, hicar, sizeof(hicar));
    assert(za_proto_master_send_event(&service, ZA_PROTO_EVENT_PROJECTION_CONNECTION, 4) == ZA_PROTO_ERR_ARGUMENT);
    item = za_proto_master_u16_item(value, ZA_PROTO_VALUE_TIRE_SIZE, 185);
    assert(za_proto_service_send_items(&service, ZA_PROTO_CMD_MASTER, &item, 1) == ZA_PROTO_OK);
    check_master(&f, ZA_PROTO_M_VALUE, tire, sizeof(tire));
    item = za_proto_master_u32_item(value, ZA_PROTO_VALUE_UTC_TIME, UINT32_C(0x12345678));
    assert(za_proto_service_send_items(&service, ZA_PROTO_CMD_MASTER, &item, 1) == ZA_PROTO_OK);
    check_master(&f, ZA_PROTO_M_VALUE, utc, sizeof(utc));
    item = za_proto_master_u32_item(value, ZA_PROTO_VALUE_TOTAL_DISTANCE, UINT32_MAX);
    assert(za_proto_service_send_items(&service, ZA_PROTO_CMD_MASTER, &item, 1) == ZA_PROTO_OK);
    check_master(&f, ZA_PROTO_M_VALUE, distance, sizeof(distance));
    item = za_proto_master_u32_item(value, ZA_PROTO_VALUE_TIRE_MAINTENANCE, 5000);
    assert(za_proto_service_send_items(&service, ZA_PROTO_CMD_MASTER, &item, 1) == ZA_PROTO_OK);
    check_master(&f, ZA_PROTO_M_VALUE, maintenance, sizeof(maintenance));
    for (state = 0; state < sizeof(reasons); ++state)
    {
        const uint8_t reset[] = {6, 0, reasons[state]};
        assert(za_proto_master_send_event(&service, ZA_PROTO_EVENT_RESET_REASON, reasons[state]) == ZA_PROTO_OK);
        check_master(&f, ZA_PROTO_M_EVENT, reset, sizeof(reset));
    }
    {
        unsigned writes = f.writes;
        assert(za_proto_master_send_event(&service, ZA_PROTO_EVENT_RESET_REASON, 0) == ZA_PROTO_ERR_ARGUMENT);
        assert(za_proto_master_send_event(&service, ZA_PROTO_EVENT_RESET_REASON, 4) == ZA_PROTO_ERR_ARGUMENT);
        assert(za_proto_master_send_event(&service, ZA_PROTO_EVENT_RESET_REASON, 0xfe) == ZA_PROTO_ERR_ARGUMENT);
        assert(f.writes == writes);
    }
}

static int read_image(void *user, uint32_t offset, uint8_t *data, size_t length)
{
    fixture_t *f = user;

    assert(offset <= sizeof(f->bytes) && length <= sizeof(f->bytes) - offset);
    memcpy(data, f->bytes + offset, length);
    return 0;
}

static int write_item(void *user, uint8_t key, const uint8_t *data, uint8_t length)
{
    fixture_t *f = user;

    if (f->reject_write) return -1;
    memcpy(f->packet, data, length);
    f->key = key;
    f->packet_length = length;
    ++f->writes;
    return 0;
}

static void *alloc_bitmap(void *user, size_t bytes)
{
    fixture_t *f = user;

    assert(bytes <= sizeof(f->bitmap));
    ++f->allocations;
    memset(f->bitmap, 0xff, sizeof(f->bitmap));
    return f->bitmap;
}

static void free_bitmap(void *user, void *memory)
{
    fixture_t *f = user;

    assert(memory == f->bitmap);
    ++f->frees;
}

static void dispatch(za_proto_mcu_host_t *host, uint8_t key, const uint8_t *data, uint8_t length, uint32_t now)
{
    const za_proto_item_t item = { .key = key, .length = length, .value = data };
    za_proto_mcu_request_t request;

    assert(za_proto_mcu_request_decode(&item, &request));
    za_proto_mcu_host_request(host, &request, now);
}

static void check_mcu(void)
{
    fixture_t f = { .bytes = {1, 2, 3, 4, 5} };
    za_proto_mcu_host_t host = {0};
    za_proto_mcu_io_t io = {
        .read = read_image, .send = write_item,
        .alloc_bitmap = alloc_bitmap, .free_bitmap = free_bitmap,
        .user = &f, .max_file_size = 600000, .max_bitmap_size = sizeof(f.bitmap),
    };
    const uint32_t start = UINT32_MAX - 500u;
    const uint8_t chunk[] = {3}, small[] = {1}, reboot[] = {1};
    const uint8_t index_0[] = {0, 0, 0, 0}, data_1[] = {1, 0, 0, 0, 4, 5};
    const za_proto_item_t wrong_direction = { .key = ZA_PROTO_U_PACKET_DATA, .length = 6, .value = data_1 };
    za_proto_mcu_request_t request;

    assert(!za_proto_mcu_request_decode(&wrong_direction, &request));
    assert(!za_proto_mcu_host_start(&host, 2, 5, start, &io));
    assert(f.key == ZA_PROTO_U_FILE_SIZE && f.packet_length == 5);
    assert(f.packet[0] == 2 && za_proto_read_u32le(f.packet + 1) == 5);
    za_proto_mcu_host_tick(&host, start + 1000u);
    assert(f.writes == 2);

    dispatch(&host, ZA_PROTO_U_CHUNK_SIZE, chunk, 1, start + 1001u);
    assert(f.key == ZA_PROTO_U_PACKET_COUNT && za_proto_read_u32le(f.packet) == 2);
    assert(f.allocations == 1 && f.bitmap[0] == 0);
    dispatch(&host, ZA_PROTO_U_CHUNK_SIZE, chunk, 1, start + 1002u);
    assert(f.allocations == 1);

    dispatch(&host, ZA_PROTO_U_PACKET_REQUEST, data_1, 4, start + 1003u);
    assert(f.key == ZA_PROTO_U_PACKET_DATA && f.packet_length == sizeof(data_1));
    assert(!memcmp(f.packet, data_1, sizeof(data_1)));
    dispatch(&host, ZA_PROTO_U_PACKET_REQUEST, data_1, 4, start + 1004u);
    assert(host.sent == 1 && host.bytes == 2);
    dispatch(&host, ZA_PROTO_U_COMPLETE, reboot, 1, start + 1005u);
    assert(host.state == ZA_PROTO_MCU_SENDING && !host.reboot);

    dispatch(&host, ZA_PROTO_U_PACKET_REQUEST, index_0, 4, start + 1006u);
    dispatch(&host, ZA_PROTO_U_COMPLETE, reboot, 1, start + 1007u);
    assert(host.state == ZA_PROTO_MCU_DONE && host.reboot && host.bytes == 5 && f.frees == 1);
    za_proto_mcu_host_dispose(&host);
    assert(f.frees == 1);

    /* Emulate a 16-bit platform limit. The 65537-byte map must not truncate to 1. */
    io.max_bitmap_size = UINT16_MAX;
    assert(!za_proto_mcu_host_start(&host, 0, 524296, 0, &io));
    dispatch(&host, ZA_PROTO_U_CHUNK_SIZE, small, 1, 1);
    assert(host.state == ZA_PROTO_MCU_ERROR && f.allocations == 1);

    io.max_bitmap_size = sizeof(f.bitmap);
    assert(!za_proto_mcu_host_start(&host, 0, 5, start, &io));
    za_proto_mcu_host_tick(&host, start + 30000u);
    assert(host.state == ZA_PROTO_MCU_ERROR);
}

int main(void)
{
    check_heartbeat();
    check_mcu();
    return 0;
}
