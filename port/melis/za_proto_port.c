#include "za_proto_port.h"
#include <rtdevice.h>
#include <rthw.h>
#include <waitqueue.h>
#include <dfs_file.h>
#include <hal_uart.h>
#include <hal_cfg.h>
#include <sunxi_drv_uart.h>
#include <limits.h>
#include <string.h>

#if !defined(CONFIG_SUNXI_UART_SUPPORT_POLL) || !defined(RT_USING_POSIX)
#error "The Melis UART port requires the SDK UART poll support"
#endif

/* No worker or synchronization object is created here. The node subscribes to
 * the driver's existing queue; the project owns scheduling and serialization.
 * This registry and callback lifetime follow the single-core Melis IRQ model. */
struct za_proto_port {
    rt_device_t device;
    int uart;
    int ready;
    int subscribed;
    int standalone;
    za_proto_port_rx_fn on_rx;
    void *user;
    rt_pollreq_t request;
    struct rt_wqueue_node notification;
};

static za_proto_port_t ports[UART_MAX];

static za_proto_port_t *ready_port(const za_proto_port_t *handle)
{
    unsigned i;
    for (i = 0; i < UART_MAX; ++i) {
        if (handle == &ports[i] && ports[i].ready) { return &ports[i]; }
    }
    return NULL;
}

static int uart_number(const char *name)
{
    unsigned number = 0;
    const char *p;
    if (!name || strncmp(name, "uart", 4) || !name[4]) { return -1; }
    if (name[4] == '0' && name[5]) { return -1; }
    for (p = name + 4; *p; ++p) {
        if (*p < '0' || *p > '9') { return -1; }
        number = number * 10 + (unsigned)(*p - '0');
        if (number >= UART_MAX) { return -1; }
    }
    return (int)number;
}

static int baudrate(uint32_t value, uart_baudrate_t *baud)
{
    static const struct { uint32_t value; uart_baudrate_t baud; } rates[] = {
        {300, UART_BAUDRATE_300}, {600, UART_BAUDRATE_600},
        {1200, UART_BAUDRATE_1200}, {2400, UART_BAUDRATE_2400},
        {4800, UART_BAUDRATE_4800}, {9600, UART_BAUDRATE_9600},
        {19200, UART_BAUDRATE_19200}, {38400, UART_BAUDRATE_38400},
        {57600, UART_BAUDRATE_57600}, {115200, UART_BAUDRATE_115200},
        {230400, UART_BAUDRATE_230400}, {460800, UART_BAUDRATE_460800},
        {576000, UART_BAUDRATE_576000}, {921600, UART_BAUDRATE_921600},
        {1000000, UART_BAUDRATE_1000000}, {1500000, UART_BAUDRATE_1500000},
        {2000000, UART_BAUDRATE_2000000}, {3000000, UART_BAUDRATE_3000000},
        {3750000, UART_BAUDRATE_3750000}, {4000000, UART_BAUDRATE_4000000},
        {6250000, UART_BAUDRATE_6250000}, {10000000, UART_BAUDRATE_10000000}
    };
    size_t i;
    for (i = 0; i < sizeof(rates) / sizeof(rates[0]); ++i) {
        if (rates[i].value == value) { *baud = rates[i].baud; return 1; }
    }
    return 0;
}

static int notify_rx(struct rt_wqueue_node *node, void *key)
{
    za_proto_port_t *port = rt_container_of(node, za_proto_port_t, notification);
    if (port->ready && port->on_rx && ((uintptr_t)key & POLLIN)) {
        /* The HAL exposes readiness, not the mailbox length. This is a hint;
         * the project must drain read() until it returns zero. */
        port->on_rx(port->user, 1);
    }
    /* Keep the subscription. There is no polling_thread to resume. */
    return -1;
}

static void subscribe_rx(rt_wqueue_t *queue, rt_pollreq_t *request)
{
    za_proto_port_t *port = rt_container_of(request, za_proto_port_t, request);
    if (queue == &port->device->wait_queue && !port->subscribed) {
        rt_wqueue_add(queue, &port->notification);
        port->subscribed = 1;
    }
}

static void release_port(za_proto_port_t *port)
{
    rt_base_t level = rt_hw_interrupt_disable();
    if (port->subscribed) { rt_wqueue_remove(&port->notification); }
    if (!port->standalone) { port->device->flag &= ~RT_DEVICE_FLAG_STANDALONE; }
    memset(port, 0, sizeof(*port));
    rt_hw_interrupt_enable(level);
}

void za_proto_port_config_default(za_proto_port_config_t *config)
{
    if (!config) { return; }
    memset(config, 0, sizeof(*config));
    /* The project must explicitly select its UART; never claim console/BT. */
    config->baud_rate = 115200;
    config->rx_fifo_size = UART_MAILBOX_SIZE;
}

int za_proto_port_init(za_proto_port_t **out, const za_proto_port_config_t *config)
{
    za_proto_port_t *port;
    rt_device_t device;
    _uart_config_t uart_config;
    struct dfs_fd fd;
    rt_base_t level;
    int uart, result;
#ifdef CONFIG_UART_DMA
    int dma_rx;
    char uart_name[sizeof("uart4294967295")];
    char dma_rx_key[] = "dma_rx_used";
#endif
    if (!out || *out || !config || !config->rx_fifo_size) {
        return ZA_PROTO_PORT_ERR_ARGUMENT;
    }
    uart = uart_number(config->device_name);
    memset(&uart_config, 0, sizeof(uart_config));
    if (uart < 0 || !baudrate(config->baud_rate, &uart_config.baudrate)) {
        return ZA_PROTO_PORT_ERR_ARGUMENT;
    }
    /* The SDK owns a fixed mailbox, not a runtime-resizable serial FIFO. */
    if (config->rx_fifo_size > UART_MAILBOX_SIZE) { return ZA_PROTO_PORT_ERR_CAPACITY; }
    device = rt_device_find(config->device_name);
    if (!device || device->user_data != (void *)device ||
        ((sunxi_driver_uart_t *)device)->dev_id != uart) {
        return ZA_PROTO_PORT_ERR_NOT_FOUND;
    }
    if (config->on_rx && (!device->fops || !device->fops->poll)) {
        return ZA_PROTO_PORT_ERR_IO;
    }
#ifdef CONFIG_UART_DMA
    /* This port uses the interrupt mailbox. With global DMA enabled, require
     * an explicit per-UART RX setting; never guess the HAL's fallback mode. */
    /* The legacy FEX API takes mutable names; retain the caller's const data. */
    memcpy(uart_name, config->device_name, strlen(config->device_name) + 1);
    if (hal_cfg_get_keyvalue(uart_name, dma_rx_key, &dma_rx, 1) != 0 || dma_rx) {
        return ZA_PROTO_PORT_ERR_ARGUMENT;
    }
#endif
    port = &ports[uart];
    level = rt_hw_interrupt_disable();
    if (port->device || device->ref_count || (device->flag & RT_DEVICE_FLAG_ACTIVATED)) {
        rt_hw_interrupt_enable(level);
        return ZA_PROTO_PORT_ERR_BUSY;
    }
    port->device = device;
    port->uart = uart;
    port->on_rx = config->on_rx;
    port->user = config->user;
    port->standalone = !!(device->flag & RT_DEVICE_FLAG_STANDALONE);
    device->flag |= RT_DEVICE_FLAG_STANDALONE;
    rt_hw_interrupt_enable(level);

    result = rt_device_open(device, RT_DEVICE_OFLAG_RDWR);
    if (result != RT_EOK) {
        release_port(port);
        /* This HAL reports UNINITIALIZED when a direct HAL user already owns it. */
        return result == HAL_UART_STATUS_ERROR_UNINITIALIZED || result == -RT_EBUSY
            ? ZA_PROTO_PORT_ERR_BUSY : ZA_PROTO_PORT_ERR_IO;
    }
    uart_config.word_length = UART_WORD_LENGTH_8;
    uart_config.stop_bit = UART_STOP_BIT_1;
    uart_config.parity = UART_PARITY_NONE;
    if (hal_uart_control(uart, 0, &uart_config) != HAL_UART_STATUS_OK) {
        rt_device_close(device);
        release_port(port);
        return ZA_PROTO_PORT_ERR_IO;
    }
    hal_uart_disable_flowcontrol((uart_port_t)uart);
    if (port->on_rx) {
        memset(&fd, 0, sizeof(fd));
        fd.data = device;
        rt_list_init(&port->notification.list);
        port->notification.wakeup = notify_rx;
        port->notification.key = POLLIN;
        port->request._proc = subscribe_rx;
        /* key=0 forces the SDK to attach even if RX arrived during init.
         * Its own poll callback remains the shared HAL-to-device dispatcher. */
        port->request._key = 0;
        result = device->fops->poll(&fd, &port->request);
        if (result < 0 || !port->subscribed) {
            rt_device_close(device);
            release_port(port);
            return ZA_PROTO_PORT_ERR_IO;
        }
    }
    level = rt_hw_interrupt_disable();
    port->ready = 1;
    *out = port;
    if (port->on_rx && (hal_uart_check_poll_state(uart, POLLIN) & POLLIN)) {
        port->on_rx(port->user, 1);
    }
    rt_hw_interrupt_enable(level);
    return ZA_PROTO_PORT_OK;
}

int za_proto_port_deinit(za_proto_port_t *handle)
{
    za_proto_port_t *port = ready_port(handle);
    rt_base_t level;
    int result;
    if (!port) { return ZA_PROTO_PORT_ERR_ARGUMENT; }
    if (port->device->ref_count != 1) { return ZA_PROTO_PORT_ERR_BUSY; }
    level = rt_hw_interrupt_disable();
    port->ready = 0;
    if (port->subscribed) {
        rt_wqueue_remove(&port->notification);
        port->subscribed = 0;
    }
    rt_hw_interrupt_enable(level);
    /* Melis consumes the RT-device reference even on close failure. The
     * callback and handle are retired in either case; do not retry this handle. */
    result = rt_device_close(port->device);
    release_port(port);
    return result == RT_EOK ? ZA_PROTO_PORT_OK : ZA_PROTO_PORT_ERR_IO;
}

int za_proto_port_read(za_proto_port_t *handle, uint8_t *bytes, size_t capacity)
{
    za_proto_port_t *port = ready_port(handle);
    int32_t count;
    if (!port || (!bytes && capacity) || capacity > INT_MAX) { return ZA_PROTO_PORT_ERR_ARGUMENT; }
    if (!capacity) { return 0; }
    count = hal_uart_receive_no_block(port->uart, bytes, (uint32_t)capacity, 0);
    return count >= 0 && (size_t)count <= capacity ? (int)count : ZA_PROTO_PORT_ERR_IO;
}

int za_proto_port_write(za_proto_port_t *handle, const uint8_t *bytes, size_t length)
{
    za_proto_port_t *port = ready_port(handle);
    int32_t count;
    if (!port || (!bytes && length) || length > INT_MAX) { return ZA_PROTO_PORT_ERR_ARGUMENT; }
    if (!length) { return 0; }
#ifdef CONFIG_UART_DMA
    /* CPU TX finishes consuming the caller's memory before returning. */
    count = hal_uart_cpu_send(port->uart, bytes, (uint32_t)length);
#else
    count = hal_uart_send(port->uart, bytes, (uint32_t)length);
#endif
    return count >= 0 && (size_t)count <= length ? (int)count : ZA_PROTO_PORT_ERR_IO;
}

int za_proto_port_rx_uses_dma(const za_proto_port_t *port)
{
    (void)port;
    return 0;
}
