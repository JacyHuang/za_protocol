#ifndef TEST_LUBAN_TYPES_H
#define TEST_LUBAN_TYPES_H
#include <stddef.h>
#include <stdint.h>
typedef int rt_err_t;
typedef intptr_t rt_base_t;
typedef uint16_t rt_uint16_t;
typedef size_t rt_size_t;
#define RT_NULL NULL
#define RT_EOK 0
rt_base_t rt_hw_interrupt_disable(void);
void rt_hw_interrupt_enable(rt_base_t);
#endif
