/* Call init/poll from the project's own main loop or serialized RX task.
 * The project supplies notification handling, time and locks if multi-tasked. */
#include "za_proto_service.h"
#include "za_proto_port.h"
static za_proto_service_t link;
static za_proto_port_t *uart;
static uint8_t rx[1024], tx[1024];
static za_proto_event_t events[16];
static int write_uart(void *user, const uint8_t *bytes, size_t length)
{
    (void)user;
    return za_proto_port_write(uart, bytes, length);
}
int example_luban_start(za_proto_port_rx_fn notify, void *user)
{
    za_proto_service_config_t service = {0};
    za_proto_port_config_t config;
    service.rx_buffer = rx; service.rx_capacity = sizeof(rx);
    service.tx_buffer = tx; service.tx_capacity = sizeof(tx);
    service.events = events; service.event_capacity = 16;
    service.write = write_uart; service.idle_timeout_ms = 100;
    if (za_proto_service_init(&link, &service) != ZA_PROTO_OK) { return -1; }
    za_proto_port_config_default(&config);
    config.on_rx = notify; config.user = user;
    return za_proto_port_init(&uart, &config);
}
int example_luban_poll(uint32_t now_ms)
{
    uint8_t bytes[256];
    int count;
    while ((count = za_proto_port_read(uart, bytes, sizeof(bytes))) > 0)
    {
        if (za_proto_service_feed(&link, bytes, (size_t)count, now_ms) != ZA_PROTO_OK) { return -1; }
    }
    if (count < 0) { return count; }
    return za_proto_service_tick(&link, now_ms) == ZA_PROTO_OK ? 0 : -1;
}
void example_luban_ui(void (*set_speed_tenths)(uint16_t), void (*button)(const za_proto_event_t *))
{
    za_proto_vehicle_snapshot_t snapshot;
    za_proto_event_t event;
    if (set_speed_tenths && za_proto_service_get_vehicle(&link, &snapshot) == ZA_PROTO_OK && za_proto_vehicle_field_ok(&snapshot, ZA_PROTO_V_SPEED))
    {
        set_speed_tenths(snapshot.value.speed);
    }
    while (za_proto_service_poll_event(&link, &event) == ZA_PROTO_OK)
    {
        if (button) { button(&event); }
    }
}
