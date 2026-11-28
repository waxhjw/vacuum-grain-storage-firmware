#include "tm1652.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static bool level;
static unsigned bit_count, byte_count, frame_count, feeds, complete_bytes;
static unsigned bits[10], frames[8][8], lengths[8];
void tm1652_port_write(bool high) { level=high; }
void tm1652_port_delay_us(uint32_t us)
{
    if (us==52U) {
        assert(bit_count<10U);
        bits[bit_count++]=level?1U:0U;
    } else if(us==100U) {
            unsigned data=0U,ones=0U;
            assert(bit_count==10U && bits[0]==0U && level);
            for(unsigned i=0U;i<8U;++i) { data|=bits[i+1U]<<i; ones+=bits[i+1U]; }
            assert(((ones+bits[9])&1U)==1U);
            assert(byte_count<8U && frame_count<8U);
            frames[frame_count][byte_count++]=data;
            ++complete_bytes;
            bit_count=0U;
    } else {
        assert(us==4000U && level && bit_count==0U);
        if(byte_count) { lengths[frame_count++]=byte_count; byte_count=0U; }
    }
}
void tm1652_port_feed_watchdog(void)
{
    assert(level && bit_count==0U && complete_bytes==feeds+1U);
    ++feeds;
}
static void reset(void)
{
    bit_count=byte_count=frame_count=feeds=complete_bytes=0U;
    memset(frames,0,sizeof(frames)); memset(lengths,0,sizeof(lengths));
}
int main(void)
{
    tm1652_initialize();
    assert(frame_count==3U && lengths[0]==2U && frames[0][0]==0x18U && frames[0][1]==0U);
    assert(lengths[1]==7U && frames[1][0]==8U);
    for(unsigned i=1U;i<7U;++i) { assert(frames[1][i]==0U); }
    assert(lengths[2]==2U && frames[2][0]==0x18U && frames[2][1]==0xF3U);
    assert(feeds==11U);
    for(unsigned value=0U;value<256U;++value) {
        reset();
        tm1652_write((uint8_t)value,(uint8_t)(255U-value),(uint8_t)value);
        assert(frame_count==1U && lengths[0]==7U && frames[0][0]==8U);
        assert(frames[0][1]==(value&127U) && frames[0][2]==((255U-value)&127U));
        assert(frames[0][3]==(value&31U));
        assert(frames[0][4]==0U && frames[0][5]==0U && frames[0][6]==0U);
        assert(feeds==7U && level);
    }
    reset(); tm1652_write(0x7FU,0x7FU,0x1FU); tm1652_enable();
    const unsigned expected[7]={0x08U,0x7FU,0x7FU,0x1FU,0U,0U,0U};
    assert(memcmp(frames[0],expected,sizeof(expected))==0);
    assert(lengths[1]==2U && frames[1][0]==0x18U && frames[1][1]==0xF3U);
    puts("PASS: 256 decoded writes; 7-segment/6-grid frames, F3, LSB-first, odd parity, 52us bits, 100us stop, 4ms gaps and byte-boundary watchdog feed");
    return 0;
}
