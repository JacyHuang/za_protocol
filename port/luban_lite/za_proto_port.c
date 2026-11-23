#include "za_proto_port.h"
#include <rtdevice.h>
#include <rthw.h>
#include <limits.h>
#include <string.h>

#ifndef ZA_PROTO_LUBAN_MAX_PORTS
#define ZA_PROTO_LUBAN_MAX_PORTS 4
#endif
struct za_proto_port
{
    rt_device_t device;
    za_proto_port_rx_fn on_rx;
    void *user;
    int ready, dma_rx;
};
static struct za_proto_port ports[ZA_PROTO_LUBAN_MAX_PORTS];

/* Only the UART ISR registry needs this local interrupt critical section.
 * The project owns thread-level synchronization and serializes open/close.
 * This implementation targets the current single-core Luban BSP. */
static za_proto_port_t *reserve_port(rt_device_t device, const za_proto_port_config_t *config)
{
    za_proto_port_t *slot = NULL;
    int i;
    rt_base_t level = rt_hw_interrupt_disable();
    for (i = 0; i < ZA_PROTO_LUBAN_MAX_PORTS; ++i)
    {
        if (ports[i].device == device) { slot = NULL; break; }
        if (!ports[i].device && !slot) { slot = &ports[i]; }
    }
    if (slot)
    {
        slot->device = device; slot->on_rx = config->on_rx; slot->user = config->user;
    }
    rt_hw_interrupt_enable(level);
    return slot;
}
static void release_port(za_proto_port_t *port)
{
    rt_base_t level = rt_hw_interrupt_disable();
    memset(port, 0, sizeof(*port));
    rt_hw_interrupt_enable(level);
}
static rt_err_t rx_indicate(rt_device_t device, rt_size_t available)
{
    int i;
    if (!available) { return RT_EOK; }
    for (i = 0; i < ZA_PROTO_LUBAN_MAX_PORTS; ++i)
    {
        za_proto_port_t *port = &ports[i];
        if (port->ready && port->device == device)
        {
            if (port->on_rx) { port->on_rx(port->user, available); }
            break;
        }
    }
    return RT_EOK;
}
void za_proto_port_config_default(za_proto_port_config_t *config)
{
    if (!config) { return; }
    memset(config, 0, sizeof(*config));
    config->device_name = "uart3";
    config->baud_rate = 115200;
    config->rx_fifo_size = 2048;
}
int za_proto_port_init(za_proto_port_t **out, const za_proto_port_config_t *config)
{
    rt_device_t device;
    za_proto_port_t *port;
    struct serial_configure serial;
    rt_uint16_t mode;
    int opened = 0;
    if (!out || *out || !config || !config->device_name ||
        !config->baud_rate || !config->rx_fifo_size) { return ZA_PROTO_PORT_ERR_ARGUMENT; }
    device = rt_device_find(config->device_name);
    if (!device) { return ZA_PROTO_PORT_ERR_NOT_FOUND; }
    if (device->ref_count) { return ZA_PROTO_PORT_ERR_BUSY; }
    port = reserve_port(device, config);
    if (!port) { return ZA_PROTO_PORT_ERR_CAPACITY; }
#ifdef RT_SERIAL_GET_CONFIG
    /* Preserve AIC UART index, clock and DMA configuration registered by BSP. */
    if (rt_device_control(device, RT_SERIAL_GET_CONFIG, &serial) != RT_EOK) { goto fail; }
#else
    {
        struct serial_configure defaults = RT_SERIAL_CONFIG_DEFAULT;
        serial = defaults;
    }
#endif
    serial.baud_rate = config->baud_rate; serial.data_bits = DATA_BITS_8;
    serial.stop_bits = STOP_BITS_1; serial.parity = PARITY_NONE;
    serial.bufsz = config->rx_fifo_size;
    if (rt_device_control(device, RT_DEVICE_CTRL_CONFIG, &serial) != RT_EOK) { goto fail; }
    port->dma_rx = (device->flag & RT_DEVICE_FLAG_DMA_RX) != 0;
    mode = port->dma_rx ? RT_DEVICE_FLAG_DMA_RX : RT_DEVICE_FLAG_INT_RX;
    /* Preserve the existing synchronous TX mode; only RX selects DMA/INT. */
    if (rt_device_open(device, RT_DEVICE_OFLAG_RDWR | mode) != RT_EOK) { goto fail; }
    opened = 1; port->ready = 1;
    if (rt_device_set_rx_indicate(device, rx_indicate) != RT_EOK) { goto fail; }
    *out = port;
    return ZA_PROTO_PORT_OK;
fail:
    port->ready = 0;
    if (opened) { rt_device_close(device); }
    release_port(port);
    return ZA_PROTO_PORT_ERR_IO;
}
int za_proto_port_deinit(za_proto_port_t *port)
{
    if (!port || !port->ready) { return ZA_PROTO_PORT_ERR_ARGUMENT; }
    if (rt_device_set_rx_indicate(port->device, RT_NULL) != RT_EOK) { return ZA_PROTO_PORT_ERR_IO; }
    if (rt_device_close(port->device) != RT_EOK)
    {
        (void)rt_device_set_rx_indicate(port->device, rx_indicate);
        return ZA_PROTO_PORT_ERR_IO;
    }
    release_port(port);
    return ZA_PROTO_PORT_OK;
}
int za_proto_port_read(za_proto_port_t *port, uint8_t *bytes, size_t capacity)
{
    rt_size_t count;
    if (!port || !port->ready || (!bytes && capacity) || capacity > INT_MAX)
    {
        return ZA_PROTO_PORT_ERR_ARGUMENT;
    }
    if (!capacity) { return 0; }
    count = rt_device_read(port->device, 0, bytes, capacity);
    return count <= capacity ? (int)count : ZA_PROTO_PORT_ERR_IO;
}
int za_proto_port_write(za_proto_port_t *port, const uint8_t *bytes, size_t length)
{
    rt_size_t count;
    if (!port || !port->ready || (!bytes && length) || length > INT_MAX)
    {
        return ZA_PROTO_PORT_ERR_ARGUMENT;
    }
    if (!length) { return 0; }
    count = rt_device_write(port->device, 0, bytes, length);
    return count <= length ? (int)count : ZA_PROTO_PORT_ERR_IO;
}
int za_proto_port_rx_uses_dma(const za_proto_port_t *port)
{
    return port && port->ready && port->dma_rx;
}
