#include "board.h"
#include "boot_status.h"
#include "pump_control.h"
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
void c1_main(void);
static jmp_buf exit_loop;
static unsigned pauses,bits,clock_error,lit,unlit,power_on,starts,stops;
static uint32_t virtual_us,first_hall,first_start,first_stop,second_start;
static bool data_ready,clock_called,inputs_ready,pump_on;
void board_pump_inputs_init(void) { inputs_ready=true; }
uint32_t board_pump_inputs_read(void)
{
    assert(inputs_ready && clock_error==0U);
    uint32_t raw=C1_HALL_INPUT | C1_PRESSURE_INPUT;
    if(virtual_us>=3000000U && virtual_us<7400000U) {
        raw &= ~C1_HALL_INPUT;
        if(first_hall==0U) { first_hall=c1_pump_status.now_ms; }
    }
    if(virtual_us>=5000000U && virtual_us<5500000U) { raw &= ~C1_PRESSURE_INPUT; }
    return raw;
}
void board_pump_set(bool on)
{
    if(on) {
        assert(clock_error==0U && c1_pump_status.hall_active==1U && c1_pump_status.pressure_reached==0U);
        if(pump_on==false) {
            ++starts;
            if(starts==1U) { first_start=c1_pump_status.now_ms; }
            else { second_start=c1_pump_status.now_ms; }
        }
    } else if(pump_on) {
        ++stops;
        if(stops==1U) { first_stop=c1_pump_status.now_ms; }
    }
    pump_on=on;
}
uint32_t board_timer_ticks(void) { return (0xFFFFFFU-virtual_us*24U)&0xFFFFFFU; }
void board_display_data_init(void) { data_ready=true; }
void board_display_power(bool on) { assert(on && data_ready); ++power_on; }
uint32_t board_clock_init(void) { assert(power_on==1U); clock_called=true; return clock_error; }
void board_delay_ms(uint32_t ms)
{
    assert(clock_called && clock_error==0U && (ms==100U || ms==1U));
    virtual_us+=ms*1000U;
    ++c1_boot_status.heartbeat;
    if(virtual_us>=8000000U) { longjmp(exit_loop,1); }
}
void board_display_data(bool high) { (void)high; ++bits; assert(clock_error==0U); }
void board_delay_us(uint32_t us) { assert(us==4000U); virtual_us+=us; }
void board_display_bit_delay_us(uint32_t us) { assert(us==52U || us==100U); virtual_us+=us; }
void board_watchdog_feed(void) { ++c1_boot_status.heartbeat; }
void board_led_set(bool on) { if(on) { ++lit; } else { ++unlit; } }
void board_blink_pause(void)
{
    assert(power_on>1U && clock_error!=0U && pump_on==false);
    ++c1_boot_status.heartbeat;
    if(++pauses==20U) { longjmp(exit_loop,1); }
}
int main(void)
{
    for(clock_error=0U;clock_error<=3U;++clock_error) {
        pauses=bits=lit=unlit=power_on=starts=stops=0U;
        virtual_us=first_hall=first_start=first_stop=second_start=0U;
        data_ready=clock_called=inputs_ready=pump_on=false;
        if(setjmp(exit_loop)==0) { c1_main(); }
        assert(unlit==0U && inputs_ready && c1_boot_status.clock_result==clock_error);
        if(clock_error==0U) {
            assert(c1_boot_status.phase==C1_PHASE_LED_ON && bits>0U && c1_boot_status.frame_count>=7U);
            assert(lit==c1_boot_status.frame_count && power_on==lit+1U);
            assert(starts==2U && stops==2U && pump_on==false);
            assert(first_start>=first_hall+1000U && first_start>=2000U);
            assert(second_start>=first_stop+2000U);
            assert(c1_pump_status.reason==C1_PUMP_HALL_ABSENT && c1_pump_status.service_count>7000U);
        } else {
            assert(lit==10U && power_on==11U && c1_boot_status.led_cycles==9U);
            assert(c1_boot_status.phase==C1_PHASE_CLOCK_ERROR && bits==0U && c1_boot_status.frame_count==0U);
            assert(c1_pump_status.reason==C1_PUMP_CLOCK_ERROR && starts==0U && c1_pump_status.service_count==0U);
        }
    }
    puts("PASS: real 006 main retains display/5V/clock-error behavior and services Hall/pressure start-stop-restart without 1s blocking");
    return 0;
}
