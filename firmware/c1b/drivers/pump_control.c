#include "pump_control.h"

void c1_pump_clock_init(C1PumpClock *clock, uint32_t ticks)
{
    clock->last_ticks = ticks & 0x00FFFFFFUL;
    clock->remainder_ticks = 0U;
    clock->now_ms = 0U;
}

uint32_t c1_pump_clock_sample(C1PumpClock *clock, uint32_t ticks)
{
    const uint32_t elapsed = (clock->last_ticks - ticks) & 0x00FFFFFFUL;
    const uint32_t total = clock->remainder_ticks + elapsed;
    clock->last_ticks = ticks & 0x00FFFFFFUL;
    clock->now_ms += total / 24000U;
    clock->remainder_ticks = total % 24000U;
    return clock->now_ms;
}

void c1_pump_init(volatile C1PumpStatus *s)
{
    s->magic = C1_PUMP_STATUS_MAGIC;
    s->now_ms = 0U;
    s->state = C1_PUMP_IDLE;
    s->hall_active = 0U;
    s->pressure_reached = 0U;
    s->command_on = 0U;
    s->reason = C1_PUMP_BOOT;
    s->starts = 0U;
    s->stops = 0U;
    s->hall_since_ms = 0U;
    s->last_stop_ms = 0U;
    s->run_since_ms = 0U;
    s->run_elapsed_ms = 0U;
    s->hall_tracking = 0U;
    s->raw_gpio_b = 0U;
    s->service_count = 0U;
}

static void stop_running(volatile C1PumpStatus *s, uint32_t now)
{
    if (s->state == C1_PUMP_RUNNING) {
        ++s->stops;
        s->last_stop_ms = now;
    }
    s->state = C1_PUMP_IDLE;
    s->command_on = 0U;
}

bool c1_pump_step(volatile C1PumpStatus *s, uint32_t now, uint32_t gpio_b)
{
    s->now_ms = now;
    s->raw_gpio_b = gpio_b;
    /* 指定输入低才是有效；压力脚为高仅说明开关未闭合，不能推算压力值。 */
    s->hall_active = (gpio_b & C1_HALL_INPUT) == 0U;
    s->pressure_reached = (gpio_b & C1_PRESSURE_INPUT) == 0U;
    ++s->service_count;
    if (s->state == C1_PUMP_RUNNING) { s->run_elapsed_ms = now - s->run_since_ms; }

    if (s->hall_active == 0U) {
        /* 磁铁移开立即停泵，并按原程序霍尔无效分支清除超时锁定。 */
        stop_running(s, now);
        s->hall_tracking = 0U;
        s->reason = C1_PUMP_HALL_ABSENT;
        return false;
    }
    if (s->hall_tracking == 0U) {
        s->hall_tracking = 1U;
        s->hall_since_ms = now;
    }
    if (s->state == C1_PUMP_TIMEOUT) {
        s->reason = C1_PUMP_TIMED_OUT;
        return false;
    }
    if (s->pressure_reached != 0U) {
        stop_running(s, now);
        s->reason = C1_PUMP_PRESSURE_REACHED;
        return false;
    }
    if (s->state == C1_PUMP_RUNNING) {
        if (s->run_elapsed_ms >= C1_PUMP_MAX_RUN_MS) {
            /* 原程序超时停泵置状态2，不更新正常停泵间隔，不自动重试。 */
            s->state = C1_PUMP_TIMEOUT;
            s->command_on = 0U;
            ++s->stops;
            s->reason = C1_PUMP_TIMED_OUT;
            return false;
        }
        s->reason = C1_PUMP_RUN;
        return true;
    }
    if ((uint32_t)(now - s->hall_since_ms) < C1_HALL_SETTLE_MS) {
        s->reason = C1_PUMP_HALL_SETTLE;
        return false;
    }
    if ((uint32_t)(now - s->last_stop_ms) < C1_PUMP_RESTART_MS) {
        s->reason = C1_PUMP_RESTART_WAIT;
        return false;
    }
    s->run_since_ms = now;
    s->run_elapsed_ms = 0U;
    s->state = C1_PUMP_RUNNING;
    s->command_on = 1U;
    s->reason = C1_PUMP_RUN;
    ++s->starts;
    return true;
}
