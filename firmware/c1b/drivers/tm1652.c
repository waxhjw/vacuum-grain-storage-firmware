#include "tm1652.h"
#include <stddef.h>

/* 对照10月28日历史原程序0x08001728：8位低位先发、奇校验。
 * 起始/数据/校验各等待1248个24MHz计数（52us）；停止高电平100us。
 * 以下为等待目标，真实引脚位宽仍须示波器核对47~57us。
 */
static void send_bit(bool high)
{
    tm1652_port_write(high);
    tm1652_port_delay_us(52U);
}

static void send_byte(uint8_t data)
{
    uint8_t parity = 1U;
    send_bit(false); /* 起始位。 */
    for (uint8_t bit = 0U; bit < 8U; ++bit) {
        const uint8_t value = (data >> bit) & 1U;
        parity ^= value;
        send_bit(value != 0U);
    }
    send_bit(parity != 0U); /* 包含校验位后，“1”的总数为奇数。 */
    tm1652_port_write(true);
    tm1652_port_delay_us(100U); /* 原程序停止高电平等待2400个计数。 */
    tm1652_port_feed_watchdog(); /* 每个完整字节之后喂狗，不插入数据位。 */
}

static void send_frame(const uint8_t *bytes, size_t count)
{
    for (size_t i = 0U; i < count; ++i) { send_byte(bytes[i]); }
    tm1652_port_write(true);
    tm1652_port_delay_us(4000U); /* 帧结束提交，不插入到同帧字节之间。 */
}

void tm1652_write(uint8_t left, uint8_t right, uint8_t status)
{
    /* 0x08从GR1起写。原图：GR1左数字、GR2右数字、GR3五个状态灯。
     * 原程序使用7段6位模式，6个GR地址全部写入；GR4~6始终写0。
     */
    const uint8_t frame[] = {0x08U, left & 0x7FU, right & 0x7FU, status & 0x1FU, 0U, 0U, 0U};
    send_frame(frame, sizeof(frame));
}

void tm1652_off(void)
{
    const uint8_t frame[] = {0x18U, 0x00U};
    send_frame(frame, sizeof(frame));
}

void tm1652_enable(void)
{
    /* 历史原程序0x08001710：F3，7段6位、15/16占空比、5/8段电流。
     * 这是已发现的原程序配置；尚不代表已在当前测试板点亮。
     */
    const uint8_t frame[] = {0x18U, 0xF3U};
    send_frame(frame, sizeof(frame));
}

void tm1652_initialize(void)
{
    tm1652_port_write(true);
    tm1652_port_delay_us(4000U);
    /* 保留005初始化顺序：关闭显示、清空六个地址，再开启显示。
     * 后续刷新只使用enable，不重复关屏或清零。
     */
    tm1652_off();
    tm1652_write(0U, 0U, 0U);
    tm1652_enable();
}
