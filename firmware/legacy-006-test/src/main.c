#include "board.h"
#include "boot_status.h"
#include "tm1652.h"
#include "pump_control.h"

__attribute__((used, section(".version")))
const char c1_firmware_version[] = "C1_DISPLAY_REFERENCE_006 v0.6.1 2026-11-06 HALL_PUMP MS32C001x2";

/* 链接到0x20000000，下方显式初始化32字节；不依赖C运行库。 */
__attribute__((used, section(".boot_status")))
volatile C1BootStatus c1_boot_status;

__attribute__((used, section(".pump_status")))
volatile C1PumpStatus c1_pump_status;

static void pump_service(C1PumpClock *clock)
{
    const uint32_t now = c1_pump_clock_sample(clock, board_timer_ticks());
    const bool on = c1_pump_step(&c1_pump_status, now, board_pump_inputs_read());
    board_pump_set(on);
}

void c1_main(void) __attribute__((noreturn));
void c1_main(void)
{
    C1PumpClock pump_clock;
    c1_boot_status.magic = C1_BOOT_MAGIC;
    c1_boot_status.phase = 1U;
    c1_boot_status.heartbeat = 0U;
    c1_boot_status.exception = 0U;
    c1_boot_status.clock_result = 0U;
    c1_boot_status.led_cycles = 0U;
    c1_boot_status.led_on = 1U;
    c1_boot_status.frame_count = 0U;
    c1_pump_init(&c1_pump_status);
    board_pump_set(false);
    board_pump_inputs_init();
    board_display_data_init();
    board_display_power(true); /* 先保持显示5V开启，后续不因校准结果关电。 */
    c1_boot_status.clock_result = board_clock_init();
    if (c1_boot_status.clock_result == 0U) {
        board_delay_ms(100U);
        tm1652_initialize();
        c1_pump_clock_init(&pump_clock, board_timer_ticks());
        c1_boot_status.phase = C1_PHASE_LED_ON;
    } else {
        c1_boot_status.phase = C1_PHASE_CLOCK_ERROR;
        c1_pump_status.reason = C1_PUMP_CLOCK_ERROR;
    }
    for (;;) {
        /* 沿用005的PA4高电平和5V常开；用户只验收数码管。
         * 显示驱动按历史原程序发送6字节数据和F3控制字。
         */
        board_display_power(true);
        board_led_set(true);
        if (c1_boot_status.clock_result == 0U) {
            pump_service(&pump_clock);
            tm1652_write(0x7FU, 0x7FU, 0x1FU);
            tm1652_enable();
            ++c1_boot_status.frame_count;
            /* 两段500ms显示间隔仍保留，但每1ms检查泵条件。
             * 显示帧发送期间不插入泵服务，避免改变已经点亮的通信位时序。
             */
            for (uint32_t half = 0U; half < 2U; ++half) {
                for (uint32_t ms = 0U; ms < 500U; ++ms) {
                    board_delay_ms(1U);
                    pump_service(&pump_clock);
                }
            }
        } else {
            board_pump_set(false);
            board_blink_pause();
            board_blink_pause();
        }
        ++c1_boot_status.led_cycles;
    }
}

void tm1652_port_write(bool high) { board_display_data(high); }
void tm1652_port_delay_us(uint32_t us)
{
    if (us == 52U || us == 100U) { board_display_bit_delay_us(us); }
    else { board_delay_us(us); }
}
void tm1652_port_feed_watchdog(void) { board_watchdog_feed(); }
