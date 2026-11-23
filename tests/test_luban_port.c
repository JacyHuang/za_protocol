#include "za_proto_port.h"
#include <rtdevice.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

static struct test_device devices[2];
static int fail_get_config, fail_open, fail_notify, fail_close;
static unsigned irq_depth;
rt_base_t rt_hw_interrupt_disable(void) { assert(!irq_depth); irq_depth = 1; return 0; }
void rt_hw_interrupt_enable(rt_base_t value) { (void)value; assert(irq_depth == 1); irq_depth = 0; }
rt_device_t rt_device_find(const char *name)
{
    return !strcmp(name,"uart3") ? &devices[0] : !strcmp(name,"uart4") ? &devices[1] : NULL;
}
int rt_device_control(rt_device_t d, int op, void *arg)
{
    if (op == RT_SERIAL_GET_CONFIG)
    {
        if (fail_get_config) { return -1; }
        *(struct serial_configure *)arg = d->config;
    }
    else if (op == RT_DEVICE_CTRL_CONFIG) { d->config = *(struct serial_configure *)arg; }
    else { assert(0); }
    return 0;
}
int rt_device_open(rt_device_t d, unsigned mode)
{
    if (fail_open) { return -1; }
    assert(!d->ref_count); d->ref_count = 1; d->open_mode = mode;
    return 0;
}
int rt_device_close(rt_device_t d)
{
    if (fail_close) { return -1; }
    assert(d->ref_count == 1); d->ref_count = 0;
    return 0;
}
int rt_device_set_rx_indicate(rt_device_t d, test_rx_fn fn)
{
    if (fail_notify) { return -1; }
    d->indicate = fn; return 0;
}
rt_size_t rt_device_read(rt_device_t d, unsigned position, void *out, rt_size_t count)
{
    (void)position;
    if (count > d->rx_length) { count = d->rx_length; }
    memcpy(out,d->rx,count); memmove(d->rx,d->rx+count,d->rx_length-count);
    d->rx_length -= count; return count;
}
rt_size_t rt_device_write(rt_device_t d, unsigned position, const void *bytes, rt_size_t count)
{
    (void)position;
    if (count > d->max_write) { count = d->max_write; }
    assert(d->tx_length + count <= sizeof(d->tx));
    memcpy(d->tx+d->tx_length,bytes,count); d->tx_length += count; return count;
}
static unsigned notifications[2];
static void notified(void *user, size_t count)
{
    unsigned index = *(unsigned *)user;
    assert(irq_depth && count == 3); ++notifications[index];
}
int main(void)
{
    za_proto_port_t *a = NULL, *b = NULL, *duplicate = NULL;
    za_proto_port_config_t config;
    uint8_t bytes[8], source[] = {1,2,3};
    unsigned indexes[] = {0,1}, i;
    for (i=0;i<2;++i)
    {
        devices[i].config.uart_index = i+3; devices[i].config.dma_tag = 0x1234;
        devices[i].user_data = &devices[i].config; devices[i].max_write = 2;
    }
    devices[0].flag = RT_DEVICE_FLAG_DMA_RX;
    za_proto_port_config_default(&config); config.on_rx = notified; config.user = &indexes[0];
    assert(za_proto_port_init(NULL,&config) == ZA_PROTO_PORT_ERR_ARGUMENT);
    fail_get_config = 1; assert(za_proto_port_init(&a,&config) < 0 && !a && !devices[0].ref_count);
    fail_get_config = 0; fail_open = 1;
    assert(za_proto_port_init(&a,&config) < 0 && !a && !devices[0].ref_count);
    fail_open = 0; fail_notify = 1;
    assert(za_proto_port_init(&a,&config) < 0 && !a && !devices[0].ref_count);
    fail_notify = 0;
    assert(za_proto_port_init(&a,&config) == 0);
    assert(za_proto_port_init(&duplicate,&config) == ZA_PROTO_PORT_ERR_BUSY && !duplicate);
    assert(devices[0].user_data == &devices[0].config && devices[0].config.uart_index == 3);
    assert(devices[0].config.dma_tag == 0x1234 && devices[0].config.bufsz == 2048);
    assert(devices[0].config.baud_rate == 115200 && devices[0].config.data_bits == 8);
    assert(devices[0].config.stop_bits == 1 && devices[0].config.parity == 0);
    assert(za_proto_port_rx_uses_dma(a) && (devices[0].open_mode & RT_DEVICE_FLAG_DMA_RX));
    config.device_name = "uart4"; config.user = &indexes[1];
    assert(za_proto_port_init(&b,&config) == 0 && !za_proto_port_rx_uses_dma(b));
    assert(devices[1].open_mode & RT_DEVICE_FLAG_INT_RX);
    for (i=0;i<2;++i)
    {
        memcpy(devices[i].rx,source,sizeof(source)); devices[i].rx_length = sizeof(source);
        rt_hw_interrupt_disable();
        devices[i].indicate(&devices[i],3);
        rt_hw_interrupt_enable(0);
        assert(notifications[i] == 1 && devices[i].rx_length == 3);
    }
    assert(za_proto_port_read(a,bytes,sizeof(bytes)) == 3 && !memcmp(bytes,source,3));
    assert(za_proto_port_read(a,bytes,sizeof(bytes)) == 0 && devices[1].rx_length == 3);
    assert(za_proto_port_read(b,bytes,sizeof(bytes)) == 3 && !memcmp(bytes,source,3));
    assert(za_proto_port_write(a,source,sizeof(source)) == 2 && devices[0].tx_length == 2);
    assert(!memcmp(devices[0].tx,source,2));
    assert(za_proto_port_read(a,NULL,1) == ZA_PROTO_PORT_ERR_ARGUMENT);
    assert(za_proto_port_write(a,NULL,1) == ZA_PROTO_PORT_ERR_ARGUMENT);
    fail_close = 1;
    assert(za_proto_port_deinit(a) == ZA_PROTO_PORT_ERR_IO && devices[0].indicate);
    fail_close = 0;
    assert(za_proto_port_deinit(a) == 0 && !devices[0].indicate && !devices[0].ref_count); a = NULL;
    assert(za_proto_port_deinit(b) == 0); b = NULL;
    config.device_name = "missing"; assert(za_proto_port_init(&a,&config) == ZA_PROTO_PORT_ERR_NOT_FOUND);
    config.device_name = "uart3"; config.on_rx = NULL;
    assert(za_proto_port_init(&a,&config) == 0 && za_proto_port_deinit(a) == 0);
    puts("PASS UART-only Luban port: BSP configuration, DMA/INT, ISR notification, read/write, ownership and failure cleanup");
    return 0;
}
