#include "pump_control.h"
#include <assert.h>
#include <stdio.h>
#include <stdint.h>

/* 输入是实际GPIOB电平：高表示未触发，低表示有效。 */
#define OPEN (C1_HALL_INPUT | C1_PRESSURE_INPUT)
#define CLOSED C1_PRESSURE_INPUT
#define REACHED 0U

static void check_boundaries(void)
{
    C1PumpStatus s;
    c1_pump_init(&s);
    assert(c1_pump_step(&s, 5000U, OPEN) == false);
    assert(c1_pump_step(&s, 5000U, CLOSED) == false);
    assert(c1_pump_step(&s, 5999U, CLOSED) == false);
    assert(c1_pump_step(&s, 6000U, CLOSED) == true);
    assert(s.starts == 1U && s.run_since_ms == 6000U);
    assert(c1_pump_step(&s, 6500U, REACHED) == false);
    assert(s.last_stop_ms == 6500U && s.reason == C1_PUMP_PRESSURE_REACHED);
    assert(c1_pump_step(&s, 6501U, CLOSED) == false);
    assert(c1_pump_step(&s, 8499U, CLOSED) == false);
    assert(c1_pump_step(&s, 8500U, CLOSED) == true);
    assert(s.starts == 2U);
    assert(c1_pump_step(&s, 9000U, OPEN) == false);
    assert(s.state == C1_PUMP_IDLE && s.stops == 2U);
    assert(c1_pump_step(&s, 9001U, CLOSED) == false);
    assert(c1_pump_step(&s, 10001U, CLOSED) == false);
    assert(s.reason == C1_PUMP_RESTART_WAIT);
    assert(c1_pump_step(&s, 11000U, CLOSED) == true);
}

static void check_startup_and_input_bounce(void)
{
    C1PumpStatus s;
    c1_pump_init(&s);
    assert(c1_pump_step(&s, 0U, CLOSED) == false);
    assert(c1_pump_step(&s, 1000U, CLOSED) == false);
    assert(s.reason == C1_PUMP_RESTART_WAIT);
    assert(c1_pump_step(&s, 1999U, CLOSED) == false);
    assert(c1_pump_step(&s, 2000U, CLOSED) == true);
    c1_pump_init(&s);
    assert(c1_pump_step(&s, 3000U, REACHED) == false);
    assert(c1_pump_step(&s, 6000U, REACHED) == false);
    assert(s.starts == 0U); /* 达标时不会因为磁铁存在而反复抽气。 */
    c1_pump_init(&s);
    assert(c1_pump_step(&s, 3000U, CLOSED) == false);
    assert(c1_pump_step(&s, 3999U, OPEN) == false);
    assert(c1_pump_step(&s, 4000U, CLOSED) == false);
    assert(c1_pump_step(&s, 4999U, CLOSED) == false);
    assert(c1_pump_step(&s, 5000U, CLOSED) == true);
}

static void check_timeout_and_recovery(void)
{
    C1PumpStatus s;
    c1_pump_init(&s);
    assert(c1_pump_step(&s, 2000U, CLOSED) == false);
    assert(c1_pump_step(&s, 3000U, CLOSED) == true);
    /* 运行期间重复调用不能刷新启动时间，否则永远到不了3分钟。 */
    for (uint32_t t = 4000U; t < 183000U; t += 1000U) {
        assert(c1_pump_step(&s, t, CLOSED) == true);
        assert(s.run_since_ms == 3000U && s.starts == 1U);
    }
    assert(c1_pump_step(&s, 182999U, CLOSED) == true);
    assert(c1_pump_step(&s, 183000U, CLOSED) == false);
    assert(s.state == C1_PUMP_TIMEOUT && s.stops == 1U && s.command_on == 0U);
    assert(c1_pump_step(&s, 900000U, CLOSED) == false);
    assert(c1_pump_step(&s, 900001U, REACHED) == false);
    assert(s.state == C1_PUMP_TIMEOUT); /* 达标也不清除超时锁定。 */
    assert(c1_pump_step(&s, 900002U, OPEN) == false);
    assert(s.state == C1_PUMP_IDLE);
    assert(c1_pump_step(&s, 900003U, CLOSED) == false);
    assert(c1_pump_step(&s, 901002U, CLOSED) == false);
    assert(c1_pump_step(&s, 901003U, CLOSED) == true);
}

static void check_millisecond_wrap(void)
{
    C1PumpStatus s;
    c1_pump_init(&s);
    const uint32_t start = UINT32_MAX - 1500U;
    s.last_stop_ms = start - 2000U;
    assert(c1_pump_step(&s, start, CLOSED) == false);
    assert(c1_pump_step(&s, start + 999U, CLOSED) == false);
    assert(c1_pump_step(&s, start + 1000U, CLOSED) == true);
    assert(c1_pump_step(&s, start + 180999U, CLOSED) == true);
    assert(c1_pump_step(&s, start + 181000U, CLOSED) == false);
    assert(s.state == C1_PUMP_TIMEOUT);
}

static void check_clock_wrap_and_fraction(void)
{
    C1PumpClock c;
    c1_pump_clock_init(&c, 20U);
    assert(c1_pump_clock_sample(&c, (20U - 12000U) & 0xFFFFFFU) == 0U);
    assert(c1_pump_clock_sample(&c, (20U - 24000U) & 0xFFFFFFU) == 1U);
    uint32_t ticks = 20U, expected = 0U;
    c1_pump_clock_init(&c, ticks);
    /* 三分钟离线计时，包含反复24位回绕和显示发送造成的13ms采样间隔。 */
    for (uint32_t i = 0U; i < 180000U; ++i) {
        const uint32_t elapsed = i % 1000U == 0U ? 13U : 1U;
        ticks = (ticks - elapsed * 24000U) & 0xFFFFFFU;
        expected += elapsed;
        assert(c1_pump_clock_sample(&c, ticks) == expected);
    }
}

int main(void)
{
    check_boundaries();
    check_startup_and_input_bounce();
    check_timeout_and_recovery();
    check_millisecond_wrap();
    check_clock_wrap_and_fraction();
    puts("PASS: pump Hall/pressure polarity, 1s/2s boundaries, dropout/restart, 180s latch/recovery, 32-bit ms and 24-bit timer wrap");
    return 0;
}
