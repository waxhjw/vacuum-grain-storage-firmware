#include "app.h"

#include <assert.h>
#include <stdio.h>

static C1Product product;

static C1Outputs step(uint32_t time, bool key, bool closed, bool reached, unsigned battery)
{
    uint32_t pins = (key ? 0U : 1U << 4) |
                    (closed ? 0U : C1_HALL_INPUT) |
                    (reached ? 0U : C1_PRESSURE_INPUT);
    return c1_product_step(&product, time, (C1Inputs){pins, (uint16_t)battery, battery != 0});
}

static void start_closed(void)
{
    c1_product_init(&product, 0);
    assert(!step(0, false, true, false, 4200).power);
    assert(!step(10, true, true, false, 4200).power);
    assert(!step(30, true, true, false, 4200).power);
    assert(!step(3009, true, true, false, 4200).power);
    C1Outputs out = step(3010, true, true, false, 4200);
    assert(out.power && !out.ready && !out.pump && out.number == 0);
    assert(step(3100, false, true, false, 4200).ready);
    assert(step(3120, false, true, false, 4200).icons == (C1_DAYS | C1_POWER));
}

static void key_mode_and_supply(void)
{
    start_closed();
    assert(!step(3140, false, true, false, 4200).pump);
    assert(!step(4099, false, true, false, 4200).pump);
    assert(step(4100, false, true, false, 4200).pump);
    assert(!step(4200, false, false, false, 4200).pump);
    assert(product.opens == 1U);
    step(4210, true, false, false, 4200);
    step(4230, true, false, false, 4200);
    step(4300, false, false, false, 4200);
    assert(step(4320, false, false, false, 4200).number == 1U);
    assert(product.show_opens);
    step(4410, true, false, false, 4200);
    step(4430, true, false, false, 4200);
    step(5410, false, false, false, 4200);
    assert(step(5430, false, false, false, 4200).icons & C1_OPENS);
    step(5500, true, false, false, 4200);
    step(5520, true, false, false, 4200);
    // 恰好在长按门槛松手也识别，且只切换一次。
    step(8500, false, false, false, 4200);
    assert(!step(8520, false, false, false, 4200).power);
    assert(product.opens == 1U);
    step(9000, true, false, false, 4200);
    step(9020, true, false, false, 4200);
    assert(step(12000, true, false, false, 4200).power);
    assert(step(15100, true, false, false, 4200).power);
    assert(!product.show_opens && product.opens == 1U);
}

static void pressure_and_timeout(void)
{
    start_closed();
    assert(step(4100, false, true, false, 4200).pump);
    assert(!step(4130, false, true, true, 4200).pump);
    assert(step(4130, false, true, true, 4200).icons & C1_VACUUM);
    assert(!step(6129, false, true, false, 4200).pump);
    assert(step(6130, false, true, false, 4200).pump);
    assert(step(186129, false, true, false, 4200).pump);
    C1Outputs out = step(186130, false, true, false, 4200);
    assert(!out.pump && (out.icons & C1_ALARM) && !(out.icons & C1_VACUUM));
    assert(!(step(186500, false, true, true, 4200).icons & C1_VACUUM));
    step(190000, true, true, false, 4200);
    step(190020, true, true, false, 4200);
    assert(!step(193000, true, true, false, 4200).power);
    step(193010, false, true, false, 4200);
    step(193030, false, true, false, 4200);
    step(194000, true, true, false, 4200);
    step(194020, true, true, false, 4200);
    assert(step(197000, true, true, false, 4200).power);
    assert(!step(199000, false, true, false, 4200).pump && product.pump.state == C1_PUMP_TIMEOUT);
    assert(!step(199500, false, false, false, 4200).pump && product.pump.state == C1_PUMP_IDLE);
    assert(!step(200000, false, true, false, 4200).pump);
    assert(step(201000, false, true, false, 4200).pump);
}

static void counters_and_battery(void)
{
    start_closed();
    assert(step(86403009U, false, true, true, 3400).number == 0U);
    assert(step(86403010U, false, true, true, 3400).number == 1U);
    step(86403100U, false, false, false, 3399);
    assert(product.opens == 1U);
    assert(step(86463099U, false, true, true, 3399).number == 1U);
    assert(product.opens == 1U);
    step(86463100U, false, false, false, 3399);
    step(86523100U, false, true, true, 3399);
    assert(!product.opens && !product.days && !product.day_ms);
    for (unsigned i = 0; i < 105U; ++i) {
        step(86524000U + 100U * i, false, false, true, 3400);
        step(86524050U + 100U * i, false, true, true, 3400);
    }
    assert(product.opens == 99U);
    assert(step(86535000U, false, true, true, 3399).icons & C1_POWER);
    assert(!(step(86535500U, false, true, true, 3399).icons & C1_POWER));
    assert(step(86535500U, false, true, true, 3400).icons & C1_POWER);
    assert(!(step(86535500U, false, true, true, 0).icons & C1_POWER));

    c1_product_init(&product, UINT32_MAX - 2000U);
    step(UINT32_MAX - 1000U, true, false, true, 4200);
    step(UINT32_MAX - 980U, true, false, true, 4200);
    assert(!step(1998U, true, false, true, 4200).power);
    assert(step(1999U, true, false, true, 4200).power);
    assert(product.opens == 0);
}

static void display_profiles(void)
{
    const C1Outputs output = {.power = true, .number = 42,
        .icons = C1_POWER | C1_VACUUM | C1_ALARM | C1_DAYS};
    C1Display wide = c1_display_encode(output, false);
    assert(wide.left == 0x66 && wide.right == 0x5b);
    assert(wide.scanned_icons == 0x0f && !wide.red && !wide.green);
    C1Display square = c1_display_encode(output, true);
    assert(square.left == 0x66 && square.right == 0x5b);
    assert(square.scanned_icons == 3 && square.red && square.green);
    square = c1_display_encode((C1Outputs){.power = true, .number = 120, .icons = C1_OPENS}, true);
    assert(square.left == 0x6f && square.right == 0x6f && square.scanned_icons == 4);
}

int main(void)
{
    key_mode_and_supply();
    pressure_and_timeout();
    counters_and_battery();
    display_profiles();
    puts("PASS C1 product: key boundaries, rail, stop/restart/timeout, sleep, refill, counts, battery and both displays");
    return 0;
}
