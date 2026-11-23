#ifndef TEST_RTDEVICE_H
#define TEST_RTDEVICE_H
#include "rtthread.h"
#define BAUD_RATE_115200 115200u
#define DATA_BITS_8 8
#define STOP_BITS_1 1
#define PARITY_NONE 0
#define RT_SERIAL_GET_CONFIG 10
#define RT_DEVICE_CTRL_CONFIG 11
#define RT_DEVICE_FLAG_DMA_RX 1u
#define RT_DEVICE_FLAG_INT_RX 2u
#define RT_DEVICE_OFLAG_RDWR 4u
struct serial_configure
{
    uint32_t baud_rate;
    unsigned data_bits, stop_bits, parity, bufsz;
    unsigned uart_index, dma_tag;
};
struct test_device;
typedef struct test_device *rt_device_t;
typedef rt_err_t (*test_rx_fn)(rt_device_t, rt_size_t);
struct test_device
{
    unsigned flag, ref_count, open_mode;
    void *user_data;
    struct serial_configure config;
    test_rx_fn indicate;
    uint8_t rx[4096], tx[4096];
    size_t rx_length, tx_length, max_write;
};
rt_device_t rt_device_find(const char *);
int rt_device_control(rt_device_t, int, void *);
int rt_device_open(rt_device_t, unsigned);
int rt_device_close(rt_device_t);
int rt_device_set_rx_indicate(rt_device_t, test_rx_fn);
rt_size_t rt_device_read(rt_device_t, unsigned, void *, rt_size_t);
rt_size_t rt_device_write(rt_device_t, unsigned, const void *, rt_size_t);
#endif
