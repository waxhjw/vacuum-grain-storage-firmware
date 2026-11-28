#include "board.h"
#include "boot_status.h"
#include "ms32c001x2.h"

static void prepare_outputs(void)
{
    RCC->IOPENR |= RCC_IOPENR_GPIOAEN | RCC_IOPENR_GPIOBEN | RCC_IOPENR_GPIOCEN;
    (void)RCC->IOPENR;
    /* 先锁定输出电平，再切输出模式：5V/泵/阀关闭，诊断灯暂灭。 */
    GPIOA->BSRR = C1_LED_MASK;
    GPIOA->BRR = C1_SAFE_A_MASK;
    GPIOB->BRR = C1_VALVE_MASK;
    GPIOA->OTYPER &= ~C1_OUTPUT_A_MASK;
    GPIOA->PUPDR &= ~C1_MODE_A_MASK;
    GPIOA->OSPEEDR &= ~C1_MODE_A_MASK;
    GPIOA->MODER = (GPIOA->MODER & ~C1_MODE_A_MASK) | C1_MODE_A_OUTPUT;
    GPIOB->OTYPER &= ~C1_VALVE_MASK;
    GPIOB->PUPDR &= ~3UL;
    GPIOB->OSPEEDR &= ~3UL;
    GPIOB->MODER = (GPIOB->MODER & ~3UL) | 1UL;
}

void board_led_boot_init(void)
{
    prepare_outputs();
    /* 006对照：保持prepare_outputs预置的PA4高电平；泵和5V控制先低。
     * 后续主流程按004初始化并持续开启5V，不反接灯珠电源。
     */
    GPIOA->BRR = C1_SAFE_A_MASK;
}

void board_watchdog_feed(void)
{
    /* 沿用001/002：仅喂已有硬件看门狗，不启动它、不改选项字节。 */
    IWDG->KR = 0xAAAAU;
    ++c1_boot_status.heartbeat;
}

void board_led_set(bool on)
{
    /* 用户授权的软件反向输出对照：测试开启时输出高。
     * on表示施加测试电平，不表示实物已经发光。
     */
    if (on) { GPIOA->BSRR = C1_LED_MASK; }
    else { GPIOA->BRR = C1_LED_MASK; }
    c1_boot_status.led_on = on ? 1U : 0U;
}

uint32_t board_clock_init(void)
{
    /* 按厂商REG GPIO例程补齐PWR/SYSCFG外设时钟。
     * 共享5V已在调用前开启；下面的失败码只作诊断，不关闭5V。
     */
    RCC->APBENR1 |= RCC_APBENR1_PWREN;
    RCC->APBENR2 |= RCC_APBENR2_SYSCFGEN;
    (void)RCC->APBENR2;
#ifdef C1_REGISTER_MODEL
    const uint32_t trim = c1_test_trim & 0xFFFFUL;
#else
    const uint32_t trim = (*(const volatile uint32_t *)0x1FFF0100UL) & 0xFFFFUL;
#endif
    if (((trim >> RCC_ICSCR_HSI_FS_Pos) & 7UL) != 4UL) { return 1U; }
    RCC->CR = (RCC->CR & ~RCC_CR_HSIDIV) | RCC_CR_HSION;
    RCC->ICSCR = (RCC->ICSCR & 0xFFFF0000UL) | trim;
    uint32_t timeout = 1000000UL;
    while ((RCC->CR & RCC_CR_HSIRDY) == 0U) {
        if (--timeout == 0U) { return 2U; }
        board_watchdog_feed();
    }
    FLASH->ACR &= ~FLASH_ACR_LATENCY;
    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE | RCC_CFGR_SW);
    timeout = 1000000UL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSISYS) {
        if (--timeout == 0U) { return 3U; }
        board_watchdog_feed();
    }
    SCB->VTOR = 0x08000000UL;
    SysTick->LOAD = 0x00FFFFFFUL;
    SysTick->VAL = 0U;
    /* 使用24MHz内核计时，不开节拍中断，避免打断TM1652单线帧。 */
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
    return 0U;
}

void board_display_data_init(void)
{
    /* PC1开漏释放为高，小板Q1完成3V到5V电平转换，不做逻辑反相。 */
    GPIOC->BSRR = 2UL;
    GPIOC->OTYPER |= 2UL;
    GPIOC->PUPDR &= ~(3UL << 2);
    GPIOC->OSPEEDR &= ~(3UL << 2);
    GPIOC->MODER = (GPIOC->MODER & ~(3UL << 2)) | (1UL << 2);
}

void board_display_power(bool enabled)
{
    GPIOB->BRR = C1_VALVE_MASK;
    if (enabled) { GPIOA->BSRR = C1_POWER_MASK; }
    else { GPIOA->BRR = C1_POWER_MASK | C1_PUMP_MASK; }
    /* 5V每轮保持开启时不再清PA1；否则会把运行中的泵每秒打断一次。 */
}

void board_pump_inputs_init(void)
{
    /* PB1压力、PB7霍尔：原程序使用输入上拉；保留PB4按键和PB6调试配置。 */
    const uint32_t fields = (3UL << 2) | (3UL << 14);
    RCC->IOPENR |= RCC_IOPENR_GPIOBEN;
    (void)RCC->IOPENR;
    GPIOB->MODER &= ~fields;
    GPIOB->PUPDR = (GPIOB->PUPDR & ~fields) | (1UL << 2) | (1UL << 14);
}

uint32_t board_pump_inputs_read(void) { return GPIOB->IDR; }

void board_pump_set(bool on)
{
    /* PA1高使Q4导通，给泵接通回地电流；PA1低关闭。只改泵引脚。 */
    if (on) { GPIOA->BSRR = C1_PUMP_MASK; }
    else { GPIOA->BRR = C1_PUMP_MASK; }
}

void board_display_data(bool high)
{
    if (high) { GPIOC->BSRR = 2UL; }
    else { GPIOC->BRR = 2UL; }
}

static uint32_t display_timer_read(void)
{
#ifdef C1_REGISTER_MODEL
    return c1_test_systick_read();
#else
    return SysTick->VAL;
#endif
}

uint32_t board_timer_ticks(void) { return display_timer_read(); }

void board_display_bit_delay_us(uint32_t us)
{
    /* 前提：board_clock_init成功，SysTick使用24MHz内核时钟。
     * 只轮询倒计时；24位取模处理一次回绕，不在数据位中做喂狗/状态更新。
     * 公开驱动只传52或100；喂狗移到每个字节末尾，间隔小于原1ms等待块。
     */
    const uint32_t start = display_timer_read();
    const uint32_t ticks = us * 24U;
    while (((start - display_timer_read()) & 0x00FFFFFFUL) < ticks) { }
}

void board_delay_us(uint32_t us)
{
    while (us != 0U) {
        const uint32_t chunk = us > 1000U ? 1000U : us;
        const uint32_t start = SysTick->VAL;
        const uint32_t ticks = chunk * 24U;
        while (((start - SysTick->VAL) & 0x00FFFFFFUL) < ticks) { }
        us -= chunk;
        board_watchdog_feed();
    }
}

void board_delay_ms(uint32_t ms)
{
    while (ms-- != 0U) { board_delay_us(1000U); }
}

void board_blink_pause(void)
{
    if (c1_boot_status.clock_result == 0U) { board_delay_ms(500U); }
    else {
        /* 校准失败仍保持测试电平和5V；此时无准确时基，不发送串行数据。 */
        for (volatile uint32_t count = 0U; count < 500000UL; ++count) {
            board_watchdog_feed();
        }
    }
}

void board_fault_stop(uint32_t exception)
{
    __disable_irq();
    prepare_outputs(); /* 故障时灭诊断灯，5V/泵/阀继续关闭。 */
    c1_boot_status.magic = C1_BOOT_MAGIC;
    c1_boot_status.phase = C1_PHASE_FAULT;
    c1_boot_status.exception = exception;
    for (;;) { __NOP(); }
}
