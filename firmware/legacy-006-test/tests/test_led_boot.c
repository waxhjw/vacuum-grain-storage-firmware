#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "boot_status.h"
#include "ms32c001x2.h"

TestGPIO test_gpioa, test_gpiob, test_gpioc;
TestRCC test_rcc;
TestIWDG test_iwdg;
TestFlash test_flash;
TestSCB test_scb;
TestSysTick test_systick;
uint32_t c1_test_trim;
volatile C1BootStatus c1_boot_status;
static jmp_buf fault_exit;
static unsigned irq_disabled;
static uint32_t display_counter, display_reads;
uint32_t c1_test_systick_read(void)
{
    ++display_reads;
    const uint32_t value = display_counter;
    display_counter = (display_counter - 1U) & 0x00FFFFFFU;
    return value;
}
void test_disable_irq(void) { ++irq_disabled; }
void test_nop(void) { longjmp(fault_exit, 1); }

int main(void)
{
    /* 用非默认值检查仅改目标引脚，保留SWD及共享按键的绿灯引脚。 */
    memset(&test_gpioa, 0xAA, sizeof(test_gpioa));
    memset(&test_gpiob, 0xAA, sizeof(test_gpiob));
    const uint32_t old_a = test_gpioa.MODER;
    const uint32_t old_b = test_gpiob.MODER;
    test_rcc.CR = 0x12345678U;
    test_rcc.CFGR = 0x87654321U;
    board_led_boot_init();
    assert(test_rcc.IOPENR == 7U);
    assert(test_rcc.CR == 0x12345678U && test_rcc.CFGR == 0x87654321U);
    assert((test_gpioa.MODER & 0x30FU) == 0x105U);
    assert((test_gpioa.MODER & ~0x30FU) == (old_a & ~0x30FU));
    assert((test_gpiob.MODER & 3U) == 1U);
    assert((test_gpiob.MODER & ~3U) == (old_b & ~3U));
    assert((test_gpioa.OTYPER & 0x13U) == 0U);
    assert((test_gpioa.PUPDR & 0x30FU) == 0U);
    assert(test_gpioa.BSRR == 0x10U && test_gpioa.BRR == 3U);
    assert(test_gpiob.BRR == 1U);
    board_watchdog_feed();
    assert(test_iwdg.KR == 0xAAAAU);
    board_led_set(false);
    assert(test_gpioa.BRR == 0x10U && c1_boot_status.led_on == 0U);
    board_led_set(true);
    assert(test_gpioa.BSRR == 0x10U && c1_boot_status.led_on == 1U);
    board_display_data_init();
    assert((test_gpioc.MODER & 12U) == 4U && (test_gpioc.OTYPER & 2U));
    board_display_power(true);
    assert(test_gpioa.BSRR == 1U && test_gpioa.BRR == 0x10U && test_gpiob.BRR == 1U);
    board_pump_set(true);
    assert(test_gpioa.BSRR==2U);
    test_gpioa.BRR=0xDEADU;
    board_display_power(true);
    assert(test_gpioa.BRR==0xDEADU); /* 维持5V不能暗中关闭泵。 */
    board_pump_set(false);
    assert(test_gpioa.BRR==2U);
    board_display_power(false);
    assert(test_gpioa.BRR==3U && test_gpiob.BRR==1U);
    board_display_power(true);
    const uint32_t before_input_mode=test_gpiob.MODER;
    const uint32_t before_pull=test_gpiob.PUPDR;
    board_pump_inputs_init();
    assert((test_gpiob.MODER&0xC00CU)==0U && (test_gpiob.PUPDR&0xC00CU)==0x4004U);
    assert((test_gpiob.MODER&~0xC00CU)==(before_input_mode&~0xC00CU));
    assert((test_gpiob.PUPDR&~0xC00CU)==(before_pull&~0xC00CU));
    test_gpiob.IDR=0x82U;
    assert(board_pump_inputs_read()==0x82U);
    c1_test_trim=0x90E5U;
    test_rcc.CR=RCC_CR_HSIRDY;
    test_rcc.CFGR=0U;
    assert(board_clock_init()==0U);
    assert(test_rcc.APBENR1 & RCC_APBENR1_PWREN);
    assert(test_rcc.APBENR2 & RCC_APBENR2_SYSCFGEN);
    assert(test_rcc.ICSCR==0x90E5U && test_systick.CTRL==5U);
    assert(test_scb.VTOR==0x08000000U);
    /* 独立检查通信等待跨24位回绕，以及位内不更新工作计数。 */
    for (unsigned i=0U;i<2U;++i) {
        const uint32_t us = i==0U ? 52U : 100U;
        const uint32_t before=c1_boot_status.heartbeat;
        display_counter=20U; display_reads=0U;
        board_display_bit_delay_us(us);
        assert(display_reads==us*24U+1U);
        assert(c1_boot_status.heartbeat==before);
    }
    c1_test_trim=0U;
    assert(board_clock_init()==1U);
    assert(test_gpioa.BSRR==1U); /* 时钟异常不会把显示5V关掉。 */
    c1_test_trim=0x90E5U;
    test_rcc.CR=0U;
    assert(board_clock_init()==2U);
    test_rcc.CR=RCC_CR_HSIRDY;
    test_rcc.CFGR=8U;
    assert(board_clock_init()==3U);
    if (setjmp(fault_exit) == 0) { board_fault_stop(3U); }
    assert(irq_disabled == 1U);
    assert(test_gpioa.BSRR == 0x10U && test_gpioa.BRR == 3U);
    assert(test_gpiob.BRR == 1U);
    assert(c1_boot_status.magic == C1_BOOT_MAGIC);
    assert(c1_boot_status.phase == C1_PHASE_FAULT && c1_boot_status.exception == 3U);
    puts("PASS: GPIO command levels (no visible-LED acceptance), SWD preservation, PC1 open drain, 24MHz init/errors, timer wrap and 5V retention");
    return 0;
}
