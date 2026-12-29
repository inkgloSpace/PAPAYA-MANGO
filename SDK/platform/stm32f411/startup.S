.syntax unified
.cpu cortex-m4
.thumb
.section .isr_vector,"a",%progbits
.balign 512
.word _estack
.word Reset_Handler
.word NMI_Handler
.word HardFault_Handler
.word MemManage_Handler
.word BusFault_Handler
.word UsageFault_Handler
.word 0, 0, 0, 0
.word SVC_Handler
.word DebugMon_Handler
.word 0
.word PendSV_Handler
.word SysTick_Handler
/* STM32F411 external IRQ slots, override weak handlers in an application. */
.word WWDG_IRQHandler /* 0 */
.word PVD_IRQHandler /* 1 */
.word TAMP_STAMP_IRQHandler /* 2 */
.word RTC_WKUP_IRQHandler /* 3 */
.word FLASH_IRQHandler /* 4 */
.word RCC_IRQHandler /* 5 */
.word EXTI0_IRQHandler /* 6 */
.word EXTI1_IRQHandler /* 7 */
.word EXTI2_IRQHandler /* 8 */
.word EXTI3_IRQHandler /* 9 */
.word EXTI4_IRQHandler /* 10 */
.word DMA1_Stream0_IRQHandler /* 11 */
.word DMA1_Stream1_IRQHandler /* 12 */
.word DMA1_Stream2_IRQHandler /* 13 */
.word DMA1_Stream3_IRQHandler /* 14 */
.word DMA1_Stream4_IRQHandler /* 15 */
.word DMA1_Stream5_IRQHandler /* 16 */
.word DMA1_Stream6_IRQHandler /* 17 */
.word ADC_IRQHandler /* 18 */
.word Default_Handler /* 19 */
.word Default_Handler /* 20 */
.word Default_Handler /* 21 */
.word Default_Handler /* 22 */
.word EXTI9_5_IRQHandler /* 23 */
.word TIM1_BRK_TIM9_IRQHandler /* 24 */
.word TIM1_UP_TIM10_IRQHandler /* 25 */
.word TIM1_TRG_COM_TIM11_IRQHandler /* 26 */
.word TIM1_CC_IRQHandler /* 27 */
.word TIM2_IRQHandler /* 28 */
.word TIM3_IRQHandler /* 29 */
.word TIM4_IRQHandler /* 30 */
.word I2C1_EV_IRQHandler /* 31 */
.word I2C1_ER_IRQHandler /* 32 */
.word I2C2_EV_IRQHandler /* 33 */
.word I2C2_ER_IRQHandler /* 34 */
.word SPI1_IRQHandler /* 35 */
.word SPI2_IRQHandler /* 36 */
.word USART1_IRQHandler /* 37 */
.word USART2_IRQHandler /* 38 */
.word Default_Handler /* 39 */
.word EXTI15_10_IRQHandler /* 40 */
.word RTC_Alarm_IRQHandler /* 41 */
.word OTG_FS_WKUP_IRQHandler /* 42 */
.word Default_Handler /* 43 */
.word Default_Handler /* 44 */
.word Default_Handler /* 45 */
.word Default_Handler /* 46 */
.word DMA1_Stream7_IRQHandler /* 47 */
.word Default_Handler /* 48 */
.word SDIO_IRQHandler /* 49 */
.word TIM5_IRQHandler /* 50 */
.word SPI3_IRQHandler /* 51 */
.word Default_Handler /* 52 */
.word Default_Handler /* 53 */
.word Default_Handler /* 54 */
.word Default_Handler /* 55 */
.word DMA2_Stream0_IRQHandler /* 56 */
.word DMA2_Stream1_IRQHandler /* 57 */
.word DMA2_Stream2_IRQHandler /* 58 */
.word DMA2_Stream3_IRQHandler /* 59 */
.word DMA2_Stream4_IRQHandler /* 60 */
.word Default_Handler /* 61 */
.word Default_Handler /* 62 */
.word Default_Handler /* 63 */
.word Default_Handler /* 64 */
.word Default_Handler /* 65 */
.word Default_Handler /* 66 */
.word OTG_FS_IRQHandler /* 67 */
.word DMA2_Stream5_IRQHandler /* 68 */
.word DMA2_Stream6_IRQHandler /* 69 */
.word DMA2_Stream7_IRQHandler /* 70 */
.word USART6_IRQHandler /* 71 */
.word I2C3_EV_IRQHandler /* 72 */
.word I2C3_ER_IRQHandler /* 73 */
.word Default_Handler /* 74 */
.word Default_Handler /* 75 */
.word Default_Handler /* 76 */
.word Default_Handler /* 77 */
.word Default_Handler /* 78 */
.word Default_Handler /* 79 */
.word Default_Handler /* 80 */
.word FPU_IRQHandler /* 81 */
.word Default_Handler /* 82 */
.word Default_Handler /* 83 */
.word SPI4_IRQHandler /* 84 */
.word SPI5_IRQHandler /* 85 */

.section .text.Reset_Handler,"ax",%progbits
.global Reset_Handler
.thumb_func
Reset_Handler:
    cpsid i
    /* Clear boot-time system exceptions once, before application code. */
    ldr r0, =0xE000ED04
    ldr r1, =0x0A000000
    str r1, [r0]
#if defined(__ARM_FP) && __ARM_FP != 0
    /* Enable CP10/CP11 before entering compiled floating-point code. */
    ldr r0, =0xE000ED88
    ldr r1, [r0]
    orr r1, r1, #0x00f00000
    str r1, [r0]
    dsb
    isb
#endif
    ldr r0, =0xE000ED08 /* SCB->VTOR */
    ldr r1, =0x08010000
    str r1, [r0]
    dsb
    isb
    ldr r0, =_sidata
    ldr r1, =_sdata
    ldr r2, =_edata
1:  cmp r1, r2
    bhs 2f
    ldr r3, [r0], #4
    str r3, [r1], #4
    b 1b
2:  ldr r1, =_sbss
    ldr r2, =_ebss
    movs r3, #0
3:  cmp r1, r2
    bhs 4f
    str r3, [r1], #4
    b 3b
4:
#ifdef PAPAYA_CPP_RUNTIME
    bl papaya_runtime_init
#endif
    bl main
#ifdef PAPAYA_CPP_RUNTIME
    cpsid i
    bl papaya_runtime_fini
#endif
    b Default_Handler
.weak WWDG_IRQHandler
.thumb_set WWDG_IRQHandler, Default_Handler
.weak PVD_IRQHandler
.thumb_set PVD_IRQHandler, Default_Handler
.weak TAMP_STAMP_IRQHandler
.thumb_set TAMP_STAMP_IRQHandler, Default_Handler
.weak RTC_WKUP_IRQHandler
.thumb_set RTC_WKUP_IRQHandler, Default_Handler
.weak FLASH_IRQHandler
.thumb_set FLASH_IRQHandler, Default_Handler
.weak RCC_IRQHandler
.thumb_set RCC_IRQHandler, Default_Handler
.weak EXTI0_IRQHandler
.thumb_set EXTI0_IRQHandler, Default_Handler
.weak EXTI1_IRQHandler
.thumb_set EXTI1_IRQHandler, Default_Handler
.weak EXTI2_IRQHandler
.thumb_set EXTI2_IRQHandler, Default_Handler
.weak EXTI3_IRQHandler
.thumb_set EXTI3_IRQHandler, Default_Handler
.weak EXTI4_IRQHandler
.thumb_set EXTI4_IRQHandler, Default_Handler
.weak DMA1_Stream0_IRQHandler
.thumb_set DMA1_Stream0_IRQHandler, Default_Handler
.weak DMA1_Stream1_IRQHandler
.thumb_set DMA1_Stream1_IRQHandler, Default_Handler
.weak DMA1_Stream2_IRQHandler
.thumb_set DMA1_Stream2_IRQHandler, Default_Handler
.weak DMA1_Stream3_IRQHandler
.thumb_set DMA1_Stream3_IRQHandler, Default_Handler
.weak DMA1_Stream4_IRQHandler
.thumb_set DMA1_Stream4_IRQHandler, Default_Handler
.weak DMA1_Stream5_IRQHandler
.thumb_set DMA1_Stream5_IRQHandler, Default_Handler
.weak DMA1_Stream6_IRQHandler
.thumb_set DMA1_Stream6_IRQHandler, Default_Handler
.weak ADC_IRQHandler
.thumb_set ADC_IRQHandler, Default_Handler
.weak EXTI9_5_IRQHandler
.thumb_set EXTI9_5_IRQHandler, Default_Handler
.weak TIM1_BRK_TIM9_IRQHandler
.thumb_set TIM1_BRK_TIM9_IRQHandler, Default_Handler
.weak TIM1_UP_TIM10_IRQHandler
.thumb_set TIM1_UP_TIM10_IRQHandler, Default_Handler
.weak TIM1_TRG_COM_TIM11_IRQHandler
.thumb_set TIM1_TRG_COM_TIM11_IRQHandler, Default_Handler
.weak TIM1_CC_IRQHandler
.thumb_set TIM1_CC_IRQHandler, Default_Handler
.weak TIM2_IRQHandler
.thumb_set TIM2_IRQHandler, Default_Handler
.weak TIM3_IRQHandler
.thumb_set TIM3_IRQHandler, Default_Handler
.weak TIM4_IRQHandler
.thumb_set TIM4_IRQHandler, Default_Handler
.weak I2C1_EV_IRQHandler
.thumb_set I2C1_EV_IRQHandler, Default_Handler
.weak I2C1_ER_IRQHandler
.thumb_set I2C1_ER_IRQHandler, Default_Handler
.weak I2C2_EV_IRQHandler
.thumb_set I2C2_EV_IRQHandler, Default_Handler
.weak I2C2_ER_IRQHandler
.thumb_set I2C2_ER_IRQHandler, Default_Handler
.weak SPI1_IRQHandler
.thumb_set SPI1_IRQHandler, Default_Handler
.weak SPI2_IRQHandler
.thumb_set SPI2_IRQHandler, Default_Handler
.weak USART1_IRQHandler
.thumb_set USART1_IRQHandler, Default_Handler
.weak USART2_IRQHandler
.thumb_set USART2_IRQHandler, Default_Handler
.weak EXTI15_10_IRQHandler
.thumb_set EXTI15_10_IRQHandler, Default_Handler
.weak RTC_Alarm_IRQHandler
.thumb_set RTC_Alarm_IRQHandler, Default_Handler
.weak OTG_FS_WKUP_IRQHandler
.thumb_set OTG_FS_WKUP_IRQHandler, Default_Handler
.weak DMA1_Stream7_IRQHandler
.thumb_set DMA1_Stream7_IRQHandler, Default_Handler
.weak SDIO_IRQHandler
.thumb_set SDIO_IRQHandler, Default_Handler
.weak TIM5_IRQHandler
.thumb_set TIM5_IRQHandler, Default_Handler
.weak SPI3_IRQHandler
.thumb_set SPI3_IRQHandler, Default_Handler
.weak DMA2_Stream0_IRQHandler
.thumb_set DMA2_Stream0_IRQHandler, Default_Handler
.weak DMA2_Stream1_IRQHandler
.thumb_set DMA2_Stream1_IRQHandler, Default_Handler
.weak DMA2_Stream2_IRQHandler
.thumb_set DMA2_Stream2_IRQHandler, Default_Handler
.weak DMA2_Stream3_IRQHandler
.thumb_set DMA2_Stream3_IRQHandler, Default_Handler
.weak DMA2_Stream4_IRQHandler
.thumb_set DMA2_Stream4_IRQHandler, Default_Handler
.weak OTG_FS_IRQHandler
.thumb_set OTG_FS_IRQHandler, Default_Handler
.weak DMA2_Stream5_IRQHandler
.thumb_set DMA2_Stream5_IRQHandler, Default_Handler
.weak DMA2_Stream6_IRQHandler
.thumb_set DMA2_Stream6_IRQHandler, Default_Handler
.weak DMA2_Stream7_IRQHandler
.thumb_set DMA2_Stream7_IRQHandler, Default_Handler
.weak USART6_IRQHandler
.thumb_set USART6_IRQHandler, Default_Handler
.weak I2C3_EV_IRQHandler
.thumb_set I2C3_EV_IRQHandler, Default_Handler
.weak I2C3_ER_IRQHandler
.thumb_set I2C3_ER_IRQHandler, Default_Handler
.weak FPU_IRQHandler
.thumb_set FPU_IRQHandler, Default_Handler
.weak SPI4_IRQHandler
.thumb_set SPI4_IRQHandler, Default_Handler
.weak SPI5_IRQHandler
.thumb_set SPI5_IRQHandler, Default_Handler
.weak NMI_Handler
.thumb_set NMI_Handler, Default_Handler
.weak HardFault_Handler
.thumb_set HardFault_Handler, Default_Handler
.weak MemManage_Handler
.thumb_set MemManage_Handler, Default_Handler
.weak BusFault_Handler
.thumb_set BusFault_Handler, Default_Handler
.weak UsageFault_Handler
.thumb_set UsageFault_Handler, Default_Handler
.weak SVC_Handler
.thumb_set SVC_Handler, Default_Handler
.weak DebugMon_Handler
.thumb_set DebugMon_Handler, Default_Handler
.weak PendSV_Handler
.thumb_set PendSV_Handler, Default_Handler
.weak SysTick_Handler
.thumb_set SysTick_Handler, Default_Handler
.thumb_func
Default_Handler:
    cpsid i
5:  wfi
    b 5b
