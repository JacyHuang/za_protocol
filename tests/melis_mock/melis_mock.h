#ifndef ZA_MELIS_MOCK_H
#define ZA_MELIS_MOCK_H
#include <stddef.h>
#include <stdint.h>
#define CONFIG_SUNXI_UART_SUPPORT_POLL 1
#define RT_USING_POSIX 1
#define UART_MAX 6
#define UART_MAILBOX_SIZE 1024
#define RT_EOK 0
#define RT_EBUSY 7
#define RT_DEVICE_FLAG_ACTIVATED 0x10
#define RT_DEVICE_FLAG_STANDALONE 0x08
#define RT_DEVICE_OFLAG_RDWR 3
#define POLLIN 1
#define POLLOUT 2
#define rt_container_of(p, type, member) ((type *)((char *)(p) - offsetof(type, member)))
typedef intptr_t rt_base_t;
typedef int uart_port_t;
typedef struct { int initialized; } rt_list_t;
struct rt_wqueue_node;
typedef struct { struct rt_wqueue_node *node; } rt_wqueue_t;
typedef struct rt_pollreq {
    void (*_proc)(rt_wqueue_t *, struct rt_pollreq *);
    short _key;
} rt_pollreq_t;
struct rt_wqueue_node {
    void *polling_thread;
    rt_list_t list;
    int (*wakeup)(struct rt_wqueue_node *, void *);
    uint32_t key;
};
struct dfs_fd { void *data; };
struct dfs_file_ops { int (*poll)(struct dfs_fd *, rt_pollreq_t *); };
struct rt_device {
    unsigned flag, ref_count;
    void *user_data;
    const struct dfs_file_ops *fops;
    rt_wqueue_t wait_queue;
};
typedef struct rt_device *rt_device_t;
typedef struct { struct rt_device base; int32_t dev_id; const void *hal_drv; } sunxi_driver_uart_t;
typedef enum {
    UART_BAUDRATE_300, UART_BAUDRATE_600, UART_BAUDRATE_1200, UART_BAUDRATE_2400,
    UART_BAUDRATE_4800, UART_BAUDRATE_9600, UART_BAUDRATE_19200, UART_BAUDRATE_38400,
    UART_BAUDRATE_57600, UART_BAUDRATE_115200, UART_BAUDRATE_230400, UART_BAUDRATE_460800,
    UART_BAUDRATE_576000, UART_BAUDRATE_921600, UART_BAUDRATE_1000000, UART_BAUDRATE_1500000,
    UART_BAUDRATE_2000000, UART_BAUDRATE_3000000, UART_BAUDRATE_3750000, UART_BAUDRATE_4000000,
    UART_BAUDRATE_6250000, UART_BAUDRATE_10000000
} uart_baudrate_t;
#define UART_WORD_LENGTH_8 3
#define UART_STOP_BIT_1 0
#define UART_PARITY_NONE 0
#define HAL_UART_STATUS_OK 0
#define HAL_UART_STATUS_ERROR_UNINITIALIZED (-2)
typedef struct {
    uart_baudrate_t baudrate;
    int word_length, stop_bit, parity;
    uint32_t rs485_ctrl;
#ifdef CONFIG_UART_DMA
    uint32_t uart_rx_trigger_size;
    int rx_buf_len;
    void (*callback)(void);
#endif
} _uart_config_t;
rt_base_t rt_hw_interrupt_disable(void);
void rt_hw_interrupt_enable(rt_base_t level);
void rt_list_init(rt_list_t *list);
void rt_wqueue_add(rt_wqueue_t *queue, struct rt_wqueue_node *node);
void rt_wqueue_remove(struct rt_wqueue_node *node);
rt_device_t rt_device_find(const char *name);
int rt_device_open(rt_device_t device, unsigned flags);
int rt_device_close(rt_device_t device);
int32_t hal_uart_control(int32_t uart, int cmd, void *config);
void hal_uart_disable_flowcontrol(uart_port_t uart);
int32_t hal_uart_check_poll_state(int32_t uart, short key);
int32_t hal_uart_receive_no_block(int32_t uart, uint8_t *bytes, uint32_t length, int32_t timeout);
int32_t hal_uart_send(int32_t uart, const uint8_t *bytes, uint32_t length);
int32_t hal_uart_cpu_send(int32_t uart, const uint8_t *bytes, uint32_t length);
int hal_cfg_get_keyvalue(char *section, char *key, int *value, int count);
#endif
