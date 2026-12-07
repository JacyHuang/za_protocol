#include "za_proto_port.h"
#include "melis_mock.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static sunxi_driver_uart_t devices[UART_MAX];
static _uart_config_t settings[UART_MAX];
static unsigned notifications[UART_MAX], flow_disabled[UART_MAX];
static unsigned irq_depth, opens, closes, poll_dispatches;
static int fail_open, fail_control, fail_poll, fail_close, direct_owner;
static int fail_read, fail_write, dma_rx, missing_dma_config;
static int seed_rx_on_open, sdk_poll_installed;
static uint8_t rx[UART_MAX][32], tx[UART_MAX][32];
static size_t rx_length[UART_MAX], tx_length[UART_MAX];
static unsigned max_write = 32;

rt_base_t rt_hw_interrupt_disable(void) { return (rt_base_t)irq_depth++; }
void rt_hw_interrupt_enable(rt_base_t level) { assert(irq_depth == (unsigned)level + 1); --irq_depth; }
void rt_list_init(rt_list_t *list) { list->initialized = 1; }
void rt_wqueue_add(rt_wqueue_t *queue, struct rt_wqueue_node *node)
{
    assert(!queue->node && node->list.initialized && !node->polling_thread);
    queue->node = node;
}
void rt_wqueue_remove(struct rt_wqueue_node *node)
{
    unsigned i;
    for (i = 0; i < UART_MAX; ++i) {
        if (devices[i].base.wait_queue.node == node) {
            devices[i].base.wait_queue.node = NULL; return;
        }
    }
    assert(0);
}
rt_device_t rt_device_find(const char *name)
{
    if (!strcmp(name, "uart2")) { return &devices[2].base; }
    if (!strcmp(name, "uart3")) { return &devices[3].base; }
    return NULL;
}
int rt_device_open(rt_device_t device, unsigned flags)
{
    int uart = ((sunxi_driver_uart_t *)device)->dev_id;
    ++opens;
    if (fail_open) { return -1; }
    if (direct_owner) { return HAL_UART_STATUS_ERROR_UNINITIALIZED; }
    assert(flags == RT_DEVICE_OFLAG_RDWR && !device->ref_count);
    assert(device->flag & RT_DEVICE_FLAG_STANDALONE);
    device->ref_count = 1; device->flag |= RT_DEVICE_FLAG_ACTIVATED;
    if (seed_rx_on_open) { rx[uart][0] = 0x5a; rx_length[uart] = 1; }
    return RT_EOK;
}
int rt_device_close(rt_device_t device)
{
    ++closes;
    assert(device->ref_count == 1);
    device->ref_count = 0; device->flag &= ~RT_DEVICE_FLAG_ACTIVATED;
    return fail_close ? -1 : RT_EOK;
}
int32_t hal_uart_control(int32_t uart, int cmd, void *config)
{
    assert(!irq_depth && cmd == 0 && devices[uart].base.ref_count == 1);
    if (fail_control) { return -1; }
    settings[uart] = *(_uart_config_t *)config;
    return HAL_UART_STATUS_OK;
}
void hal_uart_disable_flowcontrol(uart_port_t uart) { ++flow_disabled[uart]; }
int32_t hal_uart_check_poll_state(int32_t uart, short key)
{
    return key & POLLIN && rx_length[uart] ? POLLIN : 0;
}
static int sdk_poll(struct dfs_fd *fd, rt_pollreq_t *request)
{
    rt_device_t device = fd->data;
    int uart = ((sunxi_driver_uart_t *)device)->dev_id;
    int mask = hal_uart_check_poll_state(uart, request->_key);
    if (fail_poll) { return -1; }
    /* Match uart_drv.c: the shared dispatcher is installed only on !mask. */
    if (!mask && request->_proc) {
        sdk_poll_installed = 1;
        request->_proc(&device->wait_queue, request);
    }
    return mask;
}
static const struct dfs_file_ops fops = {sdk_poll};
int32_t hal_uart_receive_no_block(int32_t uart, uint8_t *bytes, uint32_t length, int32_t timeout)
{
    size_t count = length;
    assert(!irq_depth && timeout == 0);
    if (fail_read) { return fail_read == 1 ? -1 : (int32_t)length + 1; }
    if (count > rx_length[uart]) { count = rx_length[uart]; }
    memcpy(bytes, rx[uart], count);
    memmove(rx[uart], rx[uart] + count, rx_length[uart] - count);
    rx_length[uart] -= count;
    return (int32_t)count;
}
static int32_t send_sync(int32_t uart, const uint8_t *bytes, uint32_t length)
{
    size_t count = length;
    assert(!irq_depth);
    if (fail_write) { return fail_write == 1 ? -1 : (int32_t)length + 1; }
    if (count > max_write) { count = max_write; }
    assert(tx_length[uart] + count <= sizeof(tx[uart]));
    memcpy(tx[uart] + tx_length[uart], bytes, count);
    tx_length[uart] += count;
    return (int32_t)count;
}
int32_t hal_uart_send(int32_t uart, const uint8_t *bytes, uint32_t length)
{
#ifdef CONFIG_UART_DMA
    assert(0); /* The generic send could submit DMA and hide failure. */
#endif
    return send_sync(uart, bytes, length);
}
int32_t hal_uart_cpu_send(int32_t uart, const uint8_t *bytes, uint32_t length)
{
    return send_sync(uart, bytes, length);
}
int hal_cfg_get_keyvalue(char *section, char *key, int *value, int count)
{
    assert(rt_device_find(section) && !strcmp(key, "dma_rx_used") && count == 1);
    if (missing_dma_config) { return -1; }
    *value = dma_rx; return 0;
}
static void notify(void *user, size_t available)
{
    unsigned uart = *(unsigned *)user;
    assert(irq_depth && available == 1);
    ++notifications[uart];
}
static void receive(unsigned uart, const uint8_t *bytes, size_t length)
{
    rt_base_t level;
    struct rt_wqueue_node *node;
    assert(rx_length[uart] + length <= sizeof(rx[uart]));
    memcpy(rx[uart] + rx_length[uart], bytes, length); rx_length[uart] += length;
    level = rt_hw_interrupt_disable();
    if (sdk_poll_installed) {
        ++poll_dispatches;
        node = devices[uart].base.wait_queue.node;
        if (node) { assert(node->wakeup(node, (void *)(uintptr_t)POLLIN) != 0); }
    }
    rt_hw_interrupt_enable(level);
}
static void clean_device(unsigned uart)
{
    assert(!devices[uart].base.ref_count && !devices[uart].base.wait_queue.node);
    assert(!(devices[uart].base.flag & RT_DEVICE_FLAG_ACTIVATED));
    assert(!(devices[uart].base.flag & RT_DEVICE_FLAG_STANDALONE));
}
int main(void)
{
    za_proto_port_t *a = NULL, *b = NULL, *duplicate = NULL;
    za_proto_port_config_t config;
    unsigned indexes[] = {2, 3}, i, before;
    uint8_t bytes[8], source[] = {0x5a, 0x4f, 0x00};
    for (i = 0; i < UART_MAX; ++i) {
        devices[i].dev_id = (int)i;
        devices[i].base.user_data = &devices[i];
        devices[i].base.fops = &fops;
    }
    za_proto_port_config_default(NULL);
    za_proto_port_config_default(&config);
    assert(!config.device_name && config.baud_rate == 115200 && config.rx_fifo_size == 1024);
    assert(za_proto_port_init(NULL, &config) == ZA_PROTO_PORT_ERR_ARGUMENT);
    assert(za_proto_port_init(&a, &config) == ZA_PROTO_PORT_ERR_ARGUMENT);
    config.device_name = "uart3"; config.on_rx = notify; config.user = &indexes[1];
    config.baud_rate = 12345;
    assert(za_proto_port_init(&a, &config) == ZA_PROTO_PORT_ERR_ARGUMENT && !opens);
    config.baud_rate = 1500000; config.rx_fifo_size = 2048;
    assert(za_proto_port_init(&a, &config) == ZA_PROTO_PORT_ERR_CAPACITY && !opens);
    config.rx_fifo_size = 1024; config.device_name = "uart33";
    assert(za_proto_port_init(&a, &config) == ZA_PROTO_PORT_ERR_ARGUMENT);
    config.device_name = "uart1";
    assert(za_proto_port_init(&a, &config) == ZA_PROTO_PORT_ERR_NOT_FOUND);
    config.device_name = "uart3";
#ifdef CONFIG_UART_DMA
    dma_rx = 1;
    assert(za_proto_port_init(&a, &config) == ZA_PROTO_PORT_ERR_ARGUMENT && !opens);
    dma_rx = 0; missing_dma_config = 1;
    assert(za_proto_port_init(&a, &config) == ZA_PROTO_PORT_ERR_ARGUMENT && !opens);
    missing_dma_config = 0;
#endif
    devices[3].base.ref_count = 1;
    assert(za_proto_port_init(&a, &config) == ZA_PROTO_PORT_ERR_BUSY && !opens);
    devices[3].base.ref_count = 0; devices[3].base.flag |= RT_DEVICE_FLAG_ACTIVATED;
    assert(za_proto_port_init(&a, &config) == ZA_PROTO_PORT_ERR_BUSY && !opens);
    devices[3].base.flag = 0; direct_owner = 1;
    assert(za_proto_port_init(&a, &config) == ZA_PROTO_PORT_ERR_BUSY && !a); clean_device(3);
    direct_owner = 0; fail_open = 1;
    assert(za_proto_port_init(&a, &config) == ZA_PROTO_PORT_ERR_IO && !a); clean_device(3);
    fail_open = 0; fail_control = 1;
    assert(za_proto_port_init(&a, &config) == ZA_PROTO_PORT_ERR_IO && !a); clean_device(3);
    fail_control = 0; fail_poll = 1;
    assert(za_proto_port_init(&a, &config) == ZA_PROTO_PORT_ERR_IO && !a); clean_device(3);
    fail_poll = 0; seed_rx_on_open = 1;
    assert(za_proto_port_init(&a, &config) == 0 && notifications[3] == 1);
    assert(settings[3].baudrate == UART_BAUDRATE_1500000 && settings[3].word_length == UART_WORD_LENGTH_8);
    assert(!settings[3].parity && !settings[3].stop_bit && !settings[3].rs485_ctrl && flow_disabled[3]);
    assert(!za_proto_port_rx_uses_dma(a));
    assert(za_proto_port_init(&duplicate, &config) == ZA_PROTO_PORT_ERR_BUSY && !duplicate);
    assert(za_proto_port_init(&a, &config) == ZA_PROTO_PORT_ERR_ARGUMENT);
    assert(za_proto_port_read(a, bytes, sizeof(bytes)) == 1 && bytes[0] == 0x5a);
    seed_rx_on_open = 0; config.device_name = "uart2"; config.user = &indexes[0];
    assert(za_proto_port_init(&b, &config) == 0);
    config.on_rx = NULL; config.user = NULL; /* config is no longer borrowed. */
    receive(2, source, sizeof(source)); receive(3, source, sizeof(source));
    receive(3, source, sizeof(source));
    assert(notifications[2] == 1 && notifications[3] == 3);
    assert(rx_length[2] == 3 && rx_length[3] == 6); /* Notification did not consume RX. */
    assert(za_proto_port_read(a, bytes, 2) == 2 && !memcmp(bytes, source, 2));
    assert(za_proto_port_read(a, bytes, sizeof(bytes)) == 4);
    assert(za_proto_port_read(a, bytes, sizeof(bytes)) == 0 && rx_length[2] == 3);
    assert(za_proto_port_read(b, bytes, sizeof(bytes)) == 3 && !memcmp(bytes, source, 3));
    max_write = 2;
    assert(za_proto_port_write(a, source, sizeof(source)) == 2);
    source[0] = 0xff; assert(tx[3][0] == 0x5a); /* Lifetime ends on return. */
    assert(za_proto_port_read(a, NULL, 0) == 0 && za_proto_port_write(a, NULL, 0) == 0);
    assert(za_proto_port_read(a, NULL, 1) == ZA_PROTO_PORT_ERR_ARGUMENT);
    assert(za_proto_port_write(a, NULL, 1) == ZA_PROTO_PORT_ERR_ARGUMENT);
    assert(za_proto_port_read(a, bytes, (size_t)INT_MAX + 1) == ZA_PROTO_PORT_ERR_ARGUMENT);
    assert(za_proto_port_write(a, source, (size_t)INT_MAX + 1) == ZA_PROTO_PORT_ERR_ARGUMENT);
    for (i = 1; i <= 2; ++i) {
        fail_read = (int)i; fail_write = (int)i;
        assert(za_proto_port_read(a, bytes, sizeof(bytes)) == ZA_PROTO_PORT_ERR_IO);
        assert(za_proto_port_write(a, source, sizeof(source)) == ZA_PROTO_PORT_ERR_IO);
    }
    fail_read = fail_write = 0;
    devices[3].base.ref_count = 2;
    assert(za_proto_port_deinit(a) == ZA_PROTO_PORT_ERR_BUSY && devices[3].base.wait_queue.node);
    devices[3].base.ref_count = 1;
    assert(za_proto_port_deinit(a) == 0); clean_device(3);
    assert(za_proto_port_read(a, bytes, 1) == ZA_PROTO_PORT_ERR_ARGUMENT);
    before = notifications[3]; receive(3, source, 1); assert(notifications[3] == before);
    assert(za_proto_port_deinit(b) == 0); clean_device(2);
    a = NULL; b = NULL; config.device_name = "uart3";
    devices[3].base.fops = NULL;
    assert(za_proto_port_init(&a, &config) == 0); /* Polling-only use needs no subscription. */
    fail_close = 1;
    assert(za_proto_port_deinit(a) == ZA_PROTO_PORT_ERR_IO); clean_device(3);
    assert(za_proto_port_deinit(a) == ZA_PROTO_PORT_ERR_ARGUMENT); a = NULL;
    fail_close = 0; devices[3].base.fops = &fops;
    assert(za_proto_port_init(&a, &config) == 0 && za_proto_port_deinit(a) == 0);
    assert(!irq_depth && closes > 0 && poll_dispatches >= 4);
    puts("PASS Melis UART: IRQ notification, pending RX, independent ports, synchronous TX, nonblocking RX, ownership and failure cleanup");
    return 0;
}
