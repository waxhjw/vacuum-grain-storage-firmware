#ifndef C1_BOARD_H
#define C1_BOARD_H

#include "app.h"

typedef struct {
    bool valid;
    uint16_t battery_mv, usb_mv;
} C1Voltages;

bool c1_board_init(void);
uint32_t c1_now(void);
uint32_t c1_board_inputs(void);
void c1_board_apply(bool power, bool pump);
void c1_board_screen(C1Display screen, bool write_data, bool send_control);
void c1_wait(void);
void c1_watchdog_feed(void);
C1Voltages c1_measure(void);
_Noreturn void c1_fault_stop(void);

#endif
