#ifndef TEST_MS32C001X2_H
#define TEST_MS32C001X2_H
#include <stdint.h>
typedef struct {
    uint32_t MODER, OTYPER, OSPEEDR, PUPDR, IDR, ODR, BSRR, LCKR, AFR[2], BRR;
} TestGPIO;
typedef struct { uint32_t IOPENR, CR, CFGR, ICSCR, APBENR1, APBENR2; } TestRCC;
typedef struct { uint32_t KR; } TestIWDG;
typedef struct { uint32_t ACR; } TestFlash;
typedef struct { uint32_t VTOR; } TestSCB;
typedef struct { uint32_t LOAD, VAL, CTRL; } TestSysTick;
extern TestGPIO test_gpioa, test_gpiob, test_gpioc;
extern TestRCC test_rcc;
extern TestIWDG test_iwdg;
extern TestFlash test_flash;
extern TestSCB test_scb;
extern TestSysTick test_systick;
extern uint32_t c1_test_trim;
uint32_t c1_test_systick_read(void);
#define GPIOA (&test_gpioa)
#define GPIOB (&test_gpiob)
#define GPIOC (&test_gpioc)
#define RCC (&test_rcc)
#define IWDG (&test_iwdg)
#define FLASH (&test_flash)
#define SCB (&test_scb)
#define SysTick (&test_systick)
#define RCC_IOPENR_GPIOAEN 1U
#define RCC_IOPENR_GPIOBEN 2U
#define RCC_IOPENR_GPIOCEN 4U
#define RCC_APBENR1_PWREN (1UL<<28)
#define RCC_APBENR2_SYSCFGEN 1UL
#define RCC_ICSCR_HSI_FS_Pos 13U
#define RCC_CR_HSIDIV (7UL<<11)
#define RCC_CR_HSION (1UL<<8)
#define RCC_CR_HSIRDY (1UL<<10)
#define RCC_CFGR_HPRE (15UL<<8)
#define RCC_CFGR_PPRE (7UL<<12)
#define RCC_CFGR_SW 7UL
#define RCC_CFGR_SWS (7UL<<3)
#define RCC_CFGR_SWS_HSISYS 0UL
#define FLASH_ACR_LATENCY 7UL
#define SysTick_CTRL_CLKSOURCE_Msk 4UL
#define SysTick_CTRL_ENABLE_Msk 1UL
void test_disable_irq(void);
void test_nop(void);
#define __disable_irq() test_disable_irq()
#define __NOP() test_nop()
#endif
