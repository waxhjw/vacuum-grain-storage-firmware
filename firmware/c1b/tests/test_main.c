#include "board.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef TEST_SQUARE
#error Supply the screen profile that matches c1_main.
#endif

_Noreturn void c1_main(void);

static uint32_t now_ms, rail_since, first_start, starts, frames, measured;
static bool boost, pump;
static C1Display last_display;

bool c1_board_init(void) { return true; }
uint32_t c1_now(void) { return now_ms; }
void c1_watchdog_feed(void) {}

uint32_t c1_board_inputs(void)
{
    const bool key = (now_ms >= 20U && now_ms < 3100U) ||
                     (now_ms >= 7200U && now_ms < 7300U) ||
                     (now_ms >= 8000U && now_ms < 11200U);
    const bool closed = now_ms < 7000U;
    const bool reached = now_ms >= 4110U && now_ms < 4300U;
    return (key ? 0U : 1U << 4) | (closed ? 0U : C1_HALL_INPUT) |
           (reached ? 0U : C1_PRESSURE_INPUT);
}

void c1_board_apply(bool power, bool command)
{
    if (power && !boost) { rail_since = now_ms; }
    boost = power;
    if (command && !pump) {
        if (starts == 0) { first_start = now_ms; }
        ++starts;
    }
    pump = command;
    if (pump) {
        assert(boost && now_ms - rail_since >= 50U);
        assert((c1_board_inputs() & C1_HALL_INPUT) == 0U);
        assert((c1_board_inputs() & C1_PRESSURE_INPUT) != 0U);
    }
}

void c1_board_screen(C1Display data, bool write, bool enable)
{
    assert(write && enable && boost && now_ms - rail_since >= 50U);
    last_display = data;
    ++frames;
}

C1Voltages c1_measure(void)
{
    assert(boost);
    ++measured;
    return (C1Voltages){true, 4200, 5000};
}

void c1_wait(void)
{
    if (now_ms < 3020U) { assert(!boost && !pump && frames == 0); }
    if (now_ms == 4070U) { assert(first_start == now_ms); }
    if (now_ms == 4110U) {
        assert(!pump);
        if (TEST_SQUARE) {
            assert(last_display.green && !last_display.red && last_display.scanned_icons == 3U);
        } else { assert(last_display.scanned_icons == (C1_DAYS | C1_POWER | C1_VACUUM)); }
    }
    if (now_ms == 6100U) { assert(!pump); }
    if (now_ms == 6110U) { assert(pump && starts == 2); }
    if (now_ms == 7000U) { assert(!pump); }
    if (now_ms == 7320U) {
        assert(last_display.left == 0x3f && last_display.right == 0x06);
        assert(TEST_SQUARE ? last_display.scanned_icons == 5U :
               last_display.scanned_icons == (C1_POWER | C1_OPENS));
    }
    if (now_ms == 11000U) { assert(!boost && !pump); }
    if (now_ms == 11500U) {
        assert(starts == 2U && frames > 10U && measured > 10U);
        printf("PASS C1 main %s: real loop, first frame, power, ADC, pressure, lid and sleep\n",
               TEST_SQUARE ? "square6" : "wide4");
        exit(EXIT_SUCCESS);
    }
    now_ms += 10;
}

_Noreturn void c1_fault_stop(void) { abort(); }

int main(void) { c1_main(); }
