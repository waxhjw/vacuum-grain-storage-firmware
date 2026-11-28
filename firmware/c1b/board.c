#include "board.h"
#include "tm1652.h"

#define REG(base, offset) (*(volatile uint32_t *)((base) + (offset)))
#define BIT(n) (1UL << (n))
#define GPIO_A 0x50000000UL
#define GPIO_B 0x50000400UL
#define GPIO_C 0x50000800UL
#define RCC 0x40021000UL
#define ADC 0x40012400UL
#define IWDG 0x40003000UL
#define SYSTICK 0xE000E010UL
#define SYST_CVR REG(SYSTICK, 8UL)
#define TICK_MS 10U
#define CPU_CYCLES_PER_US 8U
#define TICK_CYCLES (TICK_MS * 1000U * CPU_CYCLES_PER_US)

#define GPIO_MODE 0x00UL
#define GPIO_TYPE 0x04UL
#define GPIO_SPEED 0x08UL
#define GPIO_PULL 0x0CUL
#define GPIO_IN 0x10UL
#define GPIO_SET 0x18UL
#define GPIO_CLEAR 0x28UL
#define BOOST BIT(0)
#define PUMP BIT(1)
#define VALVE BIT(0)
#define LED_GREEN BIT(3)
#define LED_RED BIT(4)
#define DIN BIT(1)

#define ADC_STATUS REG(ADC, 0x00UL)
#define ADC_CONTROL REG(ADC, 0x08UL)
#define ADC_EOC BIT(2)
#define ADC_ENABLE BIT(0)
#define ADC_START BIT(2)
#define ADC_CALIBRATE BIT(30)
#define ADC_CALIBRATING BIT(31)
#define ADC_VBAT_CHANNEL 3U
#define ADC_VUSB_CHANNEL 4U
#ifndef C1_ADC_VCC_MV
#define C1_ADC_VCC_MV 3300U
#endif
_Static_assert(C1_ADC_VCC_MV >= 2900U && C1_ADC_VCC_MV <= 3500U, "Check ADC reference voltage");

static volatile uint32_t milliseconds;
static uint32_t pending_stop_inputs;
static bool pump_on;
static bool adc_ready;
static uint32_t din_bit_start;
static bool din_bit_pending;

static void stop_on_raw_input(void);

static void set_fields(uint32_t port, unsigned offset, uint32_t fields, uint32_t value)
{
    REG(port, offset) = (REG(port, offset) & ~fields) | value;
}

static void safe_gpio(void)
{
    REG(RCC, 0x34) |= BIT(0) | BIT(1) | BIT(2);
    (void)REG(RCC, 0x34);
    // 先写低电平，再把脚改成输出，避免复位启动瞬间拉高泵或阀。
    REG(GPIO_A, GPIO_CLEAR) = PUMP | BOOST;
    REG(GPIO_B, GPIO_CLEAR) = VALVE;
    REG(GPIO_A, GPIO_SET) = LED_GREEN | LED_RED;
    set_fields(GPIO_A, GPIO_TYPE, PUMP | BOOST | LED_GREEN | LED_RED, LED_GREEN | LED_RED);
    set_fields(GPIO_A, GPIO_PULL, 0x3CFU, 0);
    set_fields(GPIO_A, GPIO_SPEED, 0x3CFU, 0);
    set_fields(GPIO_A, GPIO_MODE, 0x3CFU, 0x145U);  // PA0/1/3/4；保留 SWCLK PA2。
    set_fields(GPIO_B, GPIO_TYPE, VALVE, 0);
    set_fields(GPIO_B, GPIO_SPEED, 3U, 0);
    set_fields(GPIO_B, GPIO_PULL, 3U, 0);
    set_fields(GPIO_B, GPIO_MODE, 3U, 1U);
}

static void wait_since(uint32_t start, uint32_t ticks)
{
    uint32_t elapsed;
    // 单次延时至多 4ms，小于 SysTick 周期。计算经过的周期数，兼顾回绕。
    do {
        const uint32_t current = SYST_CVR;
        elapsed = start >= current ? start - current : start + (TICK_CYCLES - current);
    } while (elapsed < ticks);
}

static void delay_us(uint32_t us)
{
    wait_since(SYST_CVR, us * CPU_CYCLES_PER_US);
}

static bool wait_clear(volatile uint32_t *reg, uint32_t bits, uint32_t timeout_us)
{
    while ((*reg & bits) != 0U) {
        if (timeout_us < 10U) { return false; }
        delay_us(10U);
        stop_on_raw_input();
        timeout_us -= 10U;
    }
    return true;
}

static bool initialize_adc(void)
{
    const uint32_t analog = (3U << 12) | (3U << 14);
    set_fields(GPIO_A, GPIO_PULL, analog, 0);
    set_fields(GPIO_A, GPIO_MODE, analog, analog);
    REG(RCC, 0x40) |= BIT(20);
    (void)REG(RCC, 0x40);
    REG(RCC, 0x30) |= BIT(20);
    (void)REG(RCC, 0x30);
    REG(RCC, 0x30) &= ~BIT(20);
    // 由复位的 8MHz 时钟工作，12 位右对齐，外部分压使用最长采样时间。
    // 按 B 系列 SQR1 单通道转换，旧芯片的通道配置和校准寄存器用法不同。
    REG(ADC, 0x0C) = 0;
    REG(ADC, 0x10) = 0;
    REG(ADC, 0x14) = 7U;
    ADC_CONTROL = ADC_CALIBRATE;
    delay_us(200U);
    if (!wait_clear(&ADC_CONTROL, ADC_CALIBRATING, 3000U)) { return false; }
    ADC_CONTROL = ADC_ENABLE;
    delay_us(50U);
    return (ADC_CONTROL & ADC_ENABLE) != 0U;
}

static void watchdog_start(void)
{
    // /8 与 2048 计数在 32.768kHz 下约 500ms；只使用运行寄存器。
    REG(IWDG, 0) = 0xCCCCU;
    REG(IWDG, 0) = 0x5555U;
    REG(IWDG, 4) = 1U;
    REG(IWDG, 8) = 2047U;
    if (!wait_clear(&REG(IWDG, 0xC), 3U, 3000U)) { c1_fault_stop(); }
    c1_watchdog_feed();
}

bool c1_board_init(void)
{
    safe_gpio();
    // 保留 B 系列复位后自动校准的 HSI 8MHz。旧 24MHz 工厂字不能沿用。
    if ((REG(RCC, 0) & BIT(10)) == 0 || (REG(RCC, 0) & (7U << 11)) != 0 ||
        (REG(RCC, 8) & ((7U << 3) | (15U << 8) | (7U << 12))) != 0) {
        return false;
    }
    const uint32_t input_b = (3U << 2) | (3U << 4) | (3U << 6) | (3U << 8) | (3U << 14);
    set_fields(GPIO_B, GPIO_MODE, input_b, 0);
    set_fields(GPIO_B, GPIO_PULL, input_b, (1U << 2) | (1U << 4) | (1U << 6) | (1U << 8) | (1U << 14));
    REG(GPIO_C, GPIO_SET) = DIN;
    set_fields(GPIO_C, GPIO_TYPE, DIN, DIN);
    set_fields(GPIO_C, GPIO_PULL, 3U << 2, 0);
    set_fields(GPIO_C, GPIO_SPEED, 3U << 2, 0);
    set_fields(GPIO_C, GPIO_MODE, 3U << 2, 1U << 2);

    REG(SYSTICK, 4) = TICK_CYCLES - 1U;
    SYST_CVR = 0U;
    REG(SYSTICK, 0) = 7U;
    watchdog_start();
    adc_ready = initialize_adc();
    return true;
}

void SysTick_Handler(void)
{
    milliseconds += TICK_MS;
}

uint32_t c1_now(void) { return milliseconds; }
void c1_wait(void) { __asm volatile("wfi" ::: "memory"); }
void c1_watchdog_feed(void) { REG(IWDG, 0) = 0xAAAAU; }

static void set_pump(bool on)
{
    if (on) { REG(GPIO_A, GPIO_SET) = PUMP; }
    else { REG(GPIO_A, GPIO_CLEAR) = PUMP; }
    pump_on = on;
}

static uint32_t stop_reason(void)
{
    const uint32_t pins = REG(GPIO_B, GPIO_IN);
    if ((pins & C1_HALL_INPUT) != 0U) { return 1U; }
    return (pins & C1_PRESSURE_INPUT) == 0U ? 2U : 0U;
}

static void stop_on_raw_input(void)
{
    if (!pump_on) { return; }
    const uint32_t reason = stop_reason();
    if (reason != 0U) {
        set_pump(false);
        pending_stop_inputs = reason;
    }
}

uint32_t c1_board_inputs(void)
{
    uint32_t pins = REG(GPIO_B, GPIO_IN);
    // 若显示期间曾检测到禁泵，通知状态机记下这次停泵，防止触点回跳后直接重启。
    if (pending_stop_inputs == 1U) { pins |= C1_HALL_INPUT; }
    if (pending_stop_inputs == 2U) { pins &= ~C1_PRESSURE_INPUT; }
    pending_stop_inputs = 0;
    return pins;
}

void c1_board_apply(bool power, bool pump)
{
    if (!power) {
        set_pump(false);
        REG(GPIO_B, GPIO_CLEAR) = VALVE;
        REG(GPIO_A, GPIO_SET) = LED_GREEN | LED_RED;
        REG(GPIO_A, GPIO_CLEAR) = BOOST;
        return;
    }
    REG(GPIO_A, GPIO_SET) = BOOST;
    if (pump) {
        const uint32_t reason = stop_reason();
        if (reason != 0U) {
            pending_stop_inputs = reason;
            pump = false;
        }
    }
    set_pump(pump);
}

void tm1652_port_write(bool high)
{
    volatile uint32_t *const line = &REG(GPIO_C, high ? GPIO_SET : GPIO_CLEAR);
    if (din_bit_pending) {
        din_bit_pending = false;
        wait_since(din_bit_start, 52U * CPU_CYCLES_PER_US);
    }
    *line = DIN;
    din_bit_start = SYST_CVR;
}

void tm1652_port_delay_us(uint32_t us)
{
    if (us == 52U) {
        // 在下一次 GPIO 写入前等到上一位的截止点，把协议函数开销计入位宽。
        din_bit_pending = true;
    } else if (us == 4000U) {
        // 帧间线保持高，1ms 检查一次关泵输入。
        for (unsigned i = 0U; i < 4U; ++i) {
            delay_us(1000U);
            stop_on_raw_input();
        }
    } else { delay_us(us); }
}

void tm1652_port_feed_watchdog(void)
{
    c1_watchdog_feed();
    stop_on_raw_input();
}

void c1_board_screen(C1Display screen, bool write_data, bool send_control)
{
    const uint32_t leds = (screen.green ? LED_GREEN : 0U) | (screen.red ? LED_RED : 0U);
    REG(GPIO_A, GPIO_SET) = (LED_GREEN | LED_RED) & ~leds;
    REG(GPIO_A, GPIO_CLEAR) = leds;
    // 一次仅屏蔽一个协议帧的中断，最长一帧约 8.4ms，小于 10ms。
    // 两帧之间恢复中断，使时基能补处理这段期间挂起的 SysTick。
    if (write_data) {
        __asm volatile("cpsid i" ::: "memory");
        tm1652_write(screen.left, screen.right, screen.scanned_icons);
        __asm volatile("cpsie i" ::: "memory");
    }
    if (send_control) {
        __asm volatile("cpsid i" ::: "memory");
        tm1652_enable();
        __asm volatile("cpsie i" ::: "memory");
    }
}

static bool adc_sample(unsigned channel, uint16_t *value)
{
    if (!wait_clear(&ADC_CONTROL, ADC_START, 1000U)) { return false; }
    REG(ADC, 0x1C) = channel << 6;
    ADC_STATUS = ADC_EOC | BIT(3) | BIT(4);
    ADC_CONTROL |= ADC_START;
    for (unsigned elapsed = 0; elapsed < 1000U; elapsed += 10U) {
        if ((ADC_STATUS & ADC_EOC) != 0U) {
            const uint32_t raw = REG(ADC, 0x28) & 0x0FFFU;
            *value = (uint16_t)((raw * (2U * C1_ADC_VCC_MV) + 2047U) / 4095U);
            return true;
        }
        delay_us(10U);
        stop_on_raw_input();
    }
    return false;
}

C1Voltages c1_measure(void)
{
    C1Voltages result = {0};
    if (!adc_ready) { adc_ready = initialize_adc(); }
    if (adc_ready) {
        result.valid = adc_sample(ADC_VBAT_CHANNEL, &result.battery_mv);
        adc_ready = result.valid && adc_sample(ADC_VUSB_CHANNEL, &result.usb_mv);
    }
    return result;
}

_Noreturn void c1_fault_stop(void)
{
    __asm volatile("cpsid i" ::: "memory");
    safe_gpio();
    c1_board_apply(false, false);
    for (;;) { c1_wait(); }
}
