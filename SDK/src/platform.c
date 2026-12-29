#include "papaya/platform.h"
#include "registers.h"
static bool ready;
#include "clock_config.h"
static bool wait_bits(volatile uint32_t *reg,uint32_t mask,uint32_t wanted)
{
    for (uint32_t n=0;n<1000000u;++n) if ((*reg&mask)==wanted) return true;
    return false;
}
papaya_status_t papaya_platform_init(void)
{
    if (ready) return PAPAYA_OK;
    RCC_CR |= 1u;                    /* HSI on */
    if (!wait_bits(&RCC_CR,2u,2u)) return PAPAYA_TIMEOUT;
    RCC_CFGR &= ~3u;                 /* HSI system clock */
    if (!wait_bits(&RCC_CFGR,12u,0u)) return PAPAYA_TIMEOUT;
    RCC_CFGR &= ~((15u<<4)|(7u<<10)|(7u<<13)); /* AHB/APB /1 */
#ifdef PAPAYA_RT_CLOCK
    /* 25 MHz HSE /25 *200 /2 = 100 MHz, APB1 /2, APB2 /1.
       F411 regulator scale may only change with PLL disabled. */
    RCC_CR &= ~(1u<<24);
    if (!wait_bits(&RCC_CR,1u<<25,0)) return PAPAYA_TIMEOUT;
    RCC_APB1ENR |= 1u<<28; (void)RCC_APB1ENR;
    REG32(0x40007000u) |= 3u<<14;
    if ((REG32(0x40007000u)&(3u<<14))!=(3u<<14)) return PAPAYA_IO_ERROR;
    RCC_CR &= ~((1u<<19)|(1u<<16));
    if (!wait_bits(&RCC_CR,1u<<17,0)) return PAPAYA_TIMEOUT;
    RCC_CR &= ~(1u<<18);
    RCC_CR |= 1u<<16;
    if (!wait_bits(&RCC_CR,1u<<17,1u<<17)) return PAPAYA_TIMEOUT;
    REG32(0x40023C00u) = (REG32(0x40023C00u)&~7u)|3u|(7u<<8);
    if ((REG32(0x40023C00u)&7u)!=3u) return PAPAYA_IO_ERROR;
    RCC_CFGR |= 4u<<10;
    REG32(RCC_BASE+4u)=25u|(200u<<6)|(1u<<22)|(5u<<24);
    RCC_CR |= 1u<<24;
    if (!wait_bits(&RCC_CR,1u<<25,1u<<25)||
        !wait_bits(&REG32(0x40007004u),1u<<14,1u<<14)) return PAPAYA_TIMEOUT;
    RCC_CFGR=(RCC_CFGR&~3u)|2u;
    if (!wait_bits(&RCC_CFGR,12u,8u)) return PAPAYA_TIMEOUT;
#endif
    DEMCR |= 1u<<24;                 /* DWT cycle counter */
    DWT_CYCCNT=0;
    DWT_CTRL|=1u;
    uint32_t start=DWT_CYCCNT;
    for (uint32_t n=0;n<10000u;++n) {
        if (DWT_CYCCNT!=start) { ready=true; return PAPAYA_OK; }
    }
    return PAPAYA_TIMEOUT;
}
bool papaya_platform_ready(void) { return ready; }
uint32_t papaya_cycles(void) { return ready ? DWT_CYCCNT : 0u; }
uint32_t papaya_core_hz(void) { return ready ? CORE_HZ : 0u; }
papaya_status_t papaya_delay_ms(uint32_t ms)
{
    if (!ready) return PAPAYA_NOT_INITIALIZED;
    if (ms>1000u) return PAPAYA_INVALID_ARGUMENT;
    uint32_t target=ms*(CORE_HZ/1000u),start=DWT_CYCCNT;
    /* If the counter stops, fail rather than spinning forever. */
    for (uint32_t n=0;n<=target+10000u;++n)
        if ((uint32_t)(DWT_CYCCNT-start)>=target) return PAPAYA_OK;
    return PAPAYA_TIMEOUT;
}
