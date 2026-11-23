#include "za_proto_service.h"
#include <string.h>
static za_proto_service_t link;
static uint8_t rx[1024], tx[1024];
static za_proto_event_t events[8];
/* board_write returns the number of bytes written, or a negative error. */
int example_baremetal_start(za_proto_write_fn board_write,void *board)
{
    za_proto_service_config_t config;
    memset(&config,0,sizeof(config));
    config.rx_buffer=rx; config.rx_capacity=sizeof(rx);
    config.tx_buffer=tx; config.tx_capacity=sizeof(tx);
    config.events=events; config.event_capacity=8;
    config.write=board_write; config.tx_user=board; config.idle_timeout_ms=100;
    return za_proto_service_init(&link,&config)==ZA_PROTO_OK?0:-1;
}
int example_baremetal_receive(const uint8_t *bytes,size_t count,uint32_t now_ms)
{
    /* Drain the board UART/DMA buffer here in the single main-loop owner. */
    if(za_proto_service_feed(&link,bytes,count,now_ms)!=ZA_PROTO_OK) { return -1; }
    return za_proto_service_tick(&link,now_ms)==ZA_PROTO_OK?0:-1;
}

/* Call periodically even when no UART data arrives. */
int example_baremetal_poll(uint32_t now_ms)
{
    return za_proto_service_tick(&link,now_ms)==ZA_PROTO_OK?0:-1;
}
