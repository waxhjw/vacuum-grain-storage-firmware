.syntax unified
.cpu cortex-m0plus
.thumb

.section .isr_vector,"a",%progbits
.align 8
.global c1_vectors
c1_vectors:
    .word _estack
    .word Reset_Handler
    .word Default_Handler
    .word Default_Handler
    .rept 7
    .word 0
    .endr
    .word Default_Handler
    .word 0
    .word 0
    .word Default_Handler
    .word Default_Handler
    .rept 32
    .word Default_Handler
    .endr

.section .text.Reset_Handler,"ax",%progbits
.thumb_func
.global Reset_Handler
Reset_Handler:
    cpsid i
    /* 最先把PA4置为测试高电平；随后开启004的时钟、5V和显示初始化。 */
    bl board_led_boot_init
    /* 诊断状态由c1_main显式初始化，不调用C运行库或SystemInit。 */
    bl c1_main
    b Default_Handler

.section .text.Default_Handler,"ax",%progbits
.thumb_func
.global Default_Handler
Default_Handler:
    mrs r0, ipsr
    ldr r1, =_estack
    mov sp, r1
    bl board_fault_stop
    b .
