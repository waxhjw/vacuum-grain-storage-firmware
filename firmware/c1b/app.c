#include "app.h"

#define KEY_MASK (1U << 4)
#define KEY_DEBOUNCE_MS 20U
#define KEY_SHORT_MIN_MS 40U
#define KEY_SHORT_LIMIT_MS 1000U
#define KEY_LONG_MS 3000U
#define REFILL_MS 60000U
#define DAY_MS 86400000U
#define FLASH_PERIOD_MS 500U
#define DISPLAY_POWER_SETTLE_MS 50U
#define LOW_BATTERY_MV 3400U

void c1_product_init(C1Product *product, uint32_t now)
{
    *product = (C1Product){0};
    c1_pump_init(&product->pump);
    product->pump.last_stop_ms = now;
    product->last_day_tick_ms = now;
}

static void toggle_power(C1Product *p, uint32_t now)
{
    p->long_sent = true;
    p->on = !p->on;
    if (p->on) {
        p->powered_ms = now;
        p->last_day_tick_ms = now;
        p->show_opens = false;
        p->lid_seen = false;
        p->open_cycle = false;
    }
}

static void update_key(C1Product *p, uint32_t now, bool pressed)
{
    if (p->key_raw != pressed) {
        p->key_raw = pressed;
        p->key_edge_ms = now;
    }
    if (p->key != pressed && now - p->key_edge_ms >= KEY_DEBOUNCE_MS) {
        p->key = pressed;
        if (pressed) {
            p->key_down_ms = p->key_edge_ms;
            p->long_sent = false;
        } else {
            const uint32_t held_ms = p->key_edge_ms - p->key_down_ms;
            if (!p->long_sent && held_ms >= KEY_LONG_MS) {
                toggle_power(p, now);
            } else if (p->on && !p->long_sent && held_ms >= KEY_SHORT_MIN_MS &&
                       held_ms < KEY_SHORT_LIMIT_MS) {
                p->show_opens = !p->show_opens;
            }
        }
    }
    if (p->key && pressed && !p->long_sent && now - p->key_down_ms >= KEY_LONG_MS) {
        toggle_power(p, now);
    }
}

static void update_counters(C1Product *p, uint32_t now, bool closed)
{
    // 电池仍连接的休眠保留计数。只有开机时间计入储粮天数。
    uint32_t elapsed = now - p->last_day_tick_ms;
    p->last_day_tick_ms = now;
    while (elapsed >= DAY_MS - p->day_ms) {
        elapsed -= DAY_MS - p->day_ms;
        p->day_ms = 0;
        if (p->days < 99U) { ++p->days; }
    }
    p->day_ms += elapsed;

    // 只有观察到由合盖变成开盖，才加一次次数。首次上电开着不加。
    if (p->lid_seen && p->previous_closed && !closed && p->opens < 99U) {
        ++p->opens;
    }
    if (!closed && !p->open_cycle) {
        p->open_cycle = true;
        p->opened_ms = now;
    }
    if (closed && p->open_cycle) {
        // 沿用旧程序在重新合盖那一刻认定换粮，两个计数同时归零。
        if (now - p->opened_ms >= REFILL_MS) {
            p->days = 0;
            p->opens = 0;
            p->day_ms = 0;
        }
        p->open_cycle = false;
    }
    p->lid_seen = true;
    p->previous_closed = closed;
}

C1Outputs c1_product_step(C1Product *p, uint32_t now, C1Inputs input)
{
    const bool closed = (input.gpio_b & C1_HALL_INPUT) == 0;
    const bool reached = (input.gpio_b & C1_PRESSURE_INPUT) == 0;
    update_key(p, now, (input.gpio_b & KEY_MASK) == 0);

    const bool rail_ready = p->on && now - p->powered_ms >= DISPLAY_POWER_SETTLE_MS;
    // 关机或等待 5V 建立时，阻止状态机请求启动。仍传入真实霍尔，
    // 因此保持合盖的休眠不能解除超时锁定。实际开盖才解除锁定。
    uint32_t pump_input = input.gpio_b;
    if (!rail_ready) { pump_input &= ~C1_PRESSURE_INPUT; }
    const bool pump = c1_pump_step(&p->pump, now, pump_input);
    if (!rail_ready) {
        p->pump.pressure_reached = reached;
        p->pump.hall_tracking = 0;
    }

    C1Outputs result = {0};
    result.power = p->on;
    result.ready = rail_ready;
    if (!p->on) { return result; }
    update_counters(p, now, closed);
    result.pump = pump;
    result.number = p->show_opens ? p->opens : p->days;

    const bool blink = ((now / FLASH_PERIOD_MS) & 1U) == 0;
    result.icons = p->show_opens ? C1_OPENS : C1_DAYS;
    if (input.battery_valid && (input.battery_mv >= LOW_BATTERY_MV || blink)) {
        result.icons |= C1_POWER;
    }
    if (p->pump.state == C1_PUMP_TIMEOUT) {
        if (blink) { result.icons |= C1_ALARM; }
    } else if ((pump && blink) || (rail_ready && closed && reached)) {
        result.icons |= C1_VACUUM;
    }
    return result;
}

C1Display c1_display_encode(C1Outputs output, bool square)
{
    static const uint8_t segments[] = {0x3f, 0x06, 0x5b, 0x4f, 0x66,
                                      0x6d, 0x7d, 0x07, 0x7f, 0x6f};
    C1Display display = {0};
    if (!output.power) { return display; }

    unsigned value = output.number > 99U ? 99U : output.number;
    display.left = segments[value / 10U];
    display.right = segments[value % 10U];
    if (square) {
        display.scanned_icons = (output.icons & C1_POWER) |
                                ((output.icons & (C1_DAYS | C1_OPENS)) >> 2);
        display.green = (output.icons & C1_VACUUM) != 0U;
        display.red = (output.icons & C1_ALARM) != 0U;
    } else {
        display.scanned_icons = output.icons;
    }
    return display;
}
