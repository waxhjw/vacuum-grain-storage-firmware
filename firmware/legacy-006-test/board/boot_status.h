#ifndef C1_LED_BOOT_STATUS_H
#define C1_LED_BOOT_STATUS_H
#include <stdint.h>

/* 固定32字节只读诊断窗口。heartbeat是工作计数，不是毫秒时间。 */
#define C1_BOOT_MAGIC 0x43315061UL
#define C1_PHASE_LED_ON 2UL
#define C1_PHASE_FAULT 3UL
#define C1_PHASE_CLOCK_ERROR 4UL
typedef struct {
    uint32_t magic;
    uint32_t phase;
    uint32_t heartbeat;
    uint32_t exception;
    uint32_t clock_result; /* 0成功，1校准格式，2HSI未就绪，3时钟未切换。 */
    uint32_t led_cycles; /* 兼容004/005窗口：006表示测试主循环次数，非灯切换次数。 */
    uint32_t led_on; /* 沿用005高电平命令字段；LED1/2不作为006验收对象。 */
    uint32_t frame_count;
} C1BootStatus;
_Static_assert(sizeof(C1BootStatus)==32U, "Debugger status layout must stay 32 bytes");
extern volatile C1BootStatus c1_boot_status;
#endif
