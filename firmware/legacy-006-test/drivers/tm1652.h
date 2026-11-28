#ifndef C1_TM1652_H
#define C1_TM1652_H
#include <stdbool.h>
#include <stdint.h>

/* 显示驱动只负责协议；不控制电源、不承担抽气产品流程。 */
void tm1652_initialize(void);
void tm1652_enable(void);
void tm1652_write(uint8_t left, uint8_t right, uint8_t status);
void tm1652_off(void);
/* 平台提供：true释放开漏数据线、false下拉，延时单位为微秒。 */
void tm1652_port_write(bool high);
void tm1652_port_delay_us(uint32_t us);
/* 完整字节停止位结束后调用，不在数据位中执行计数或喂狗。 */
void tm1652_port_feed_watchdog(void);
#endif
