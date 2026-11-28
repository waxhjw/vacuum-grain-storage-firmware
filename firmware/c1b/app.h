#ifndef C1_PRODUCT_H
#define C1_PRODUCT_H

#include <stdbool.h>
#include <stdint.h>

#include "pump_control.h"

enum C1Icons {
    C1_POWER = 1U << 0,
    C1_VACUUM = 1U << 1,
    C1_ALARM = 1U << 2,
    C1_DAYS = 1U << 3,
    C1_OPENS = 1U << 4
};

typedef struct {
    uint32_t gpio_b;
    uint16_t battery_mv;
    bool battery_valid;
} C1Inputs;

typedef struct {
    bool power;
    bool ready;
    bool pump;
    uint8_t number;
    uint8_t icons;
} C1Outputs;

typedef struct {
    C1PumpStatus pump;
    uint32_t key_edge_ms, key_down_ms, opened_ms, last_day_tick_ms, day_ms, powered_ms;
    uint8_t days, opens;
    bool key_raw, key, long_sent, on, open_cycle, lid_seen, previous_closed, show_opens;
} C1Product;

typedef struct {
    uint8_t left, right, scanned_icons;
    bool green, red;
} C1Display;

void c1_product_init(C1Product *product, uint32_t now);
C1Outputs c1_product_step(C1Product *product, uint32_t now, C1Inputs input);
C1Display c1_display_encode(C1Outputs output, bool square);

#endif
