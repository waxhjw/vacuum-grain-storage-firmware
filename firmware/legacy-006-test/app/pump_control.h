#ifndef C1_PUMP_CONTROL_H
#define C1_PUMP_CONTROL_H
#include <stdint.h>
#include <stdbool.h>

/* 当前板写006前原程序：PB7霍尔、PB1压力开关，均为上拉输入、低有效。 */
#define C1_HALL_INPUT (1UL << 7)
#define C1_PRESSURE_INPUT (1UL << 1)
#define C1_HALL_SETTLE_MS 1000UL
#define C1_PUMP_RESTART_MS 2000UL
#define C1_PUMP_MAX_RUN_MS 180000UL
#define C1_PUMP_STATUS_MAGIC 0x43315050UL

enum { C1_PUMP_IDLE = 0U, C1_PUMP_RUNNING = 1U, C1_PUMP_TIMEOUT = 2U };
enum {
    C1_PUMP_BOOT = 0U, C1_PUMP_HALL_ABSENT = 1U, C1_PUMP_HALL_SETTLE = 2U,
    C1_PUMP_PRESSURE_REACHED = 3U, C1_PUMP_RESTART_WAIT = 4U,
    C1_PUMP_RUN = 5U, C1_PUMP_TIMED_OUT = 6U, C1_PUMP_CLOCK_ERROR = 7U
};

/* 固定在0x20000020的64字节诊断窗口；原32字节显示窗口位置不变。
 * command_on是软件输出命令，不表示已测到泵转动或真空建立。
 */
typedef struct {
    uint32_t magic, now_ms, state, hall_active, pressure_reached, command_on;
    uint32_t reason, starts, stops, hall_since_ms, last_stop_ms, run_since_ms;
    uint32_t run_elapsed_ms, hall_tracking, raw_gpio_b, service_count;
} C1PumpStatus;
_Static_assert(sizeof(C1PumpStatus) == 64U, "Pump diagnostic layout must stay 64 bytes");
extern volatile C1PumpStatus c1_pump_status;

/* SysTick沿用006的24MHz无中断倒计时；每次采样间隔须小于一次回绕约699ms。 */
typedef struct { uint32_t last_ticks, remainder_ticks, now_ms; } C1PumpClock;
void c1_pump_clock_init(C1PumpClock *clock, uint32_t ticks);
uint32_t c1_pump_clock_sample(C1PumpClock *clock, uint32_t ticks);
void c1_pump_init(volatile C1PumpStatus *status);
bool c1_pump_step(volatile C1PumpStatus *status, uint32_t now_ms, uint32_t gpio_b);
#endif
