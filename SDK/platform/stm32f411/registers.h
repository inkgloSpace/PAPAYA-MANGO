#ifndef PAPAYA_REGISTERS_H
#define PAPAYA_REGISTERS_H
#include <stdint.h>
#define REG32(addr) (*(volatile uint32_t *)(uintptr_t)(addr))
#define REG8(addr) (*(volatile uint8_t *)(uintptr_t)(addr))
#define RCC_BASE 0x40023800u
#define RCC_CR REG32(RCC_BASE)
#define RCC_CFGR REG32(RCC_BASE+8u)
#define RCC_AHB1ENR REG32(RCC_BASE+0x30u)
#define RCC_APB1ENR REG32(RCC_BASE+0x40u)
#define RCC_APB1RSTR REG32(RCC_BASE+0x20u)
#define RCC_APB2ENR REG32(RCC_BASE+0x44u)
#define RCC_APB2RSTR REG32(RCC_BASE+0x24u)
#define TIM5_BASE 0x40000C00u
#define ADC1_BASE 0x40012000u
#define ADC_COMMON_BASE 0x40012300u
#define DMA2_BASE 0x40026400u
#define DMA2_S0 (DMA2_BASE+0x10u)
#define GPIOA 0x40020000u
#define GPIOB 0x40020400u
#define GPIOC 0x40020800u
#define SPI2 0x40003800u
#define DWT_CTRL REG32(0xE0001000u)
#define DWT_CYCCNT REG32(0xE0001004u)
#define DEMCR REG32(0xE000EDFCu)
static inline void gpio_write(uint32_t port, unsigned pin, uint32_t high)
{
    REG32(port+0x18u) = 1u << (pin + (high ? 0u : 16u));
}
static inline void gpio_mode(uint32_t port, unsigned pin, unsigned mode, unsigned pull)
{
    unsigned shift=pin*2u;
    REG32(port+0x0Cu)=(REG32(port+0x0Cu)&~(3u<<shift))|(pull<<shift);
    REG32(port)=(REG32(port)&~(3u<<shift))|(mode<<shift);
}
static inline void gpio_output(uint32_t port,unsigned pin,unsigned high)
{
    gpio_write(port,pin,high);
    REG32(port+4u)&=~(1u<<pin);
    gpio_mode(port,pin,1u,0u);
}
static inline void gpio_af_spi2(uint32_t port,unsigned pin)
{
    unsigned shift=(pin%8u)*4u;
    uint32_t addr=port+0x20u+(pin/8u)*4u;
    REG32(addr)=(REG32(addr)&~(15u<<shift))|(5u<<shift);
    REG32(port+4u)&=~(1u<<pin);
    shift=pin*2u;
    REG32(port+8u)=(REG32(port+8u)&~(3u<<shift))|(2u<<shift);
    gpio_mode(port,pin,2u,0u);
}
#endif
