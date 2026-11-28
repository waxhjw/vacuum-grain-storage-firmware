#ifndef C1_LED_BOOT_BOARD_H
#define C1_LED_BOOT_BOARD_H
#include <stdint.h>
#include <stdbool.h>

/* 主板ACKF-Z1-main-V1.0，MS32C001 SOP16。
 * PA4沿用005固定高；用户确认LED1/LED2本来不亮，不作为验收信号。
 * PA0/7脚共享5V：初始化后持续为高；PA1/8脚按霍尔和压力控制泵，PB0阀保持低。
 * PB4与按键复用，不选作诊断灯；PA2/PB6调试脚保持原配置。
 */
#define C1_LED_MASK       (1UL << 4)
#define C1_POWER_MASK     (1UL << 0)
#define C1_PUMP_MASK      (1UL << 1)
#define C1_VALVE_MASK     (1UL << 0)
#define C1_SAFE_A_MASK    (C1_POWER_MASK | C1_PUMP_MASK)
#define C1_OUTPUT_A_MASK  (C1_SAFE_A_MASK | C1_LED_MASK)
#define C1_MODE_A_MASK    ((3UL << 0) | (3UL << 2) | (3UL << 8))
#define C1_MODE_A_OUTPUT  ((1UL << 0) | (1UL << 2) | (1UL << 8))

void board_led_boot_init(void);
void board_led_set(bool on);
uint32_t board_clock_init(void);
void board_display_data_init(void);
void board_display_power(bool enabled);
void board_display_data(bool high);
void board_pump_inputs_init(void);
uint32_t board_pump_inputs_read(void);
void board_pump_set(bool on);
uint32_t board_timer_ticks(void);
void board_delay_us(uint32_t us);
/* 仅供52/100us通信等待；24MHz下对应1248/2400计数，无位内喂狗。 */
void board_display_bit_delay_us(uint32_t us);
void board_delay_ms(uint32_t ms);
void board_blink_pause(void);
void board_watchdog_feed(void);
void board_fault_stop(uint32_t exception) __attribute__((noreturn));
#endif
