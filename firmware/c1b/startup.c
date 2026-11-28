#include <stddef.h>
#include <stdint.h>
#include "board.h"

extern uint32_t c1_stack_top, c1_data_start, c1_data_end, c1_data_load, c1_bss_start, c1_bss_end;
void SysTick_Handler(void);
_Noreturn void c1_main(void);

void *memset(void *dest, int value, size_t length)
{
    unsigned char *out = dest;
    for (size_t i = 0; i < length; ++i) { out[i] = (unsigned char)value; }
    return dest;
}

void *memcpy(void *dest, const void *src, size_t length)
{
    unsigned char *out = dest;
    const unsigned char *in = src;
    for (size_t i = 0; i < length; ++i) { out[i] = in[i]; }
    return dest;
}

_Noreturn void reset_handler(void)
{
    __asm volatile("cpsid i" ::: "memory");
    const uint32_t *src = &c1_data_load;
    for (uint32_t *out = &c1_data_start; out < &c1_data_end; ++out) { *out = *src++; }
    for (uint32_t *out = &c1_bss_start; out < &c1_bss_end; ++out) { *out = 0; }
    *(volatile uint32_t *)0xE000ED08U = 0x08000000U;
    __asm volatile("dsb\nisb\ncpsie i" ::: "memory");
    c1_main();
}

__attribute__((section(".vectors"), used))
const uintptr_t c1_vectors[48] = {
    [0] = (uintptr_t)&c1_stack_top, [1] = (uintptr_t)reset_handler,
    [2 ... 3] = (uintptr_t)c1_fault_stop, [11] = (uintptr_t)c1_fault_stop,
    [14] = (uintptr_t)c1_fault_stop, [15] = (uintptr_t)SysTick_Handler,
    [16 ... 47] = (uintptr_t)c1_fault_stop,
};
