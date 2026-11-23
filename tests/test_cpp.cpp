#include "za_proto_service.h"
#include "za_proto_port.h"
#include <cassert>
#include <cstdint>
int main()
{
    static_assert(sizeof(((za_proto_vehicle_t *)0)->present)==8,"Presence includes KEY21 bit32");
    za_proto_service_t service{};
    za_proto_service_config_t config{};
    za_proto_vehicle_snapshot_t snapshot{};
    std::uint8_t rx[1024],tx[1024];
    za_proto_event_t events[4]{};
    config.rx_buffer=rx; config.rx_capacity=sizeof(rx);
    config.tx_buffer=tx; config.tx_capacity=sizeof(tx);
    config.events=events; config.event_capacity=4;
    assert(za_proto_service_init(&service,&config)==ZA_PROTO_OK);
    assert(za_proto_service_get_vehicle(&service,&snapshot)==ZA_PROTO_OK && !za_proto_vehicle_field_ok(&snapshot,ZA_PROTO_V_SPEED));
    assert(za_proto_crc16(reinterpret_cast<const std::uint8_t *>("123456789"),9)==0x4b37);
    return 0;
}
