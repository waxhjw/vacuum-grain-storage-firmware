#include "app.h"
#include "board.h"

#ifndef C1_SQUARE_DISPLAY
#error Choose the actual four-pin or six-pin display at build time.
#endif

// 固定 SRAM 窗口供 SWD 读取。泵和电源字段代表命令，实物状态须测。
typedef struct {
    uint32_t magic, revision, square, now_ms, input_b, battery_mv, usb_mv, adc_valid;
    uint32_t power, pump_command, pump_state, pump_reason, starts, stops, run_ms;
    uint32_t days, opens, number, icons, display_frames;
} C1Runtime;

__attribute__((section(".diag"), used)) volatile C1Runtime c1_runtime;
static C1Product product;

static bool different(C1Display a, C1Display b)
{
    return a.left != b.left || a.right != b.right || a.scanned_icons != b.scanned_icons ||
           a.green != b.green || a.red != b.red;
}

static void update_runtime(uint32_t now, C1Inputs input, C1Voltages volts, C1Outputs out)
{
    c1_runtime.now_ms = now;
    c1_runtime.input_b = input.gpio_b;
    c1_runtime.battery_mv = volts.battery_mv;
    c1_runtime.usb_mv = volts.usb_mv;
    c1_runtime.adc_valid = volts.valid;
    c1_runtime.power = out.power;
    c1_runtime.pump_command = out.pump;
    c1_runtime.pump_state = product.pump.state;
    c1_runtime.pump_reason = product.pump.reason;
    c1_runtime.starts = product.pump.starts;
    c1_runtime.stops = product.pump.stops;
    c1_runtime.run_ms = product.pump.run_elapsed_ms;
    c1_runtime.days = product.days;
    c1_runtime.opens = product.opens;
    c1_runtime.number = out.number;
    c1_runtime.icons = out.icons;
}

_Noreturn void c1_main(void)
{
    if (!c1_board_init()) { c1_fault_stop(); }
    c1_product_init(&product, c1_now());
    c1_runtime.magic = 0x43314231U;  // C1B1
    c1_runtime.revision = 0x00000101U;
    c1_runtime.square = C1_SQUARE_DISPLAY;

    C1Voltages volts = {0};
    C1Display previous = {0};
    bool screen_ready = false;
    uint32_t frame_ms = 0;
    uint32_t adc_ms = c1_now() - 250U;
    for (;;) {
        const uint32_t now = c1_now();
        c1_watchdog_feed();
        const C1Inputs input = {c1_board_inputs(), volts.battery_mv, volts.valid};
        const C1Outputs out = c1_product_step(&product, now, input);
        c1_board_apply(out.power, out.pump);
        if (out.ready) {
            const C1Display display = c1_display_encode(out, C1_SQUARE_DISPLAY != 0);
            if (!screen_ready || different(display, previous) || now - frame_ms >= 500U) {
                // 初次也是数据先发、控制后发，避免显示 RAM 未初始化时点亮。
                c1_board_screen(display, true, true);
                previous = display;
                frame_ms = now;
                screen_ready = true;
                ++c1_runtime.display_frames;
            }
        } else { screen_ready = false; }

        if (out.power && now - adc_ms >= 250U) {
            volts = c1_measure();
            adc_ms = now;
        }
        update_runtime(now, input, volts, out);
        // 关机时硬件断开 5V，每 10ms 用 SysTick 唤醒以检测 PB4 长按。
        c1_wait();
    }
}
