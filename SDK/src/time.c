#include "papaya/time.h"
#include "registers.h"
#include "clock_config.h"
static bool initialized;
papaya_status_t papaya_time_init(void)
{
    if (!papaya_platform_ready()) return PAPAYA_NOT_INITIALIZED;
    if (initialized) return PAPAYA_OK;
    if (papaya_core_hz()!=CORE_HZ) return PAPAYA_INVALID_ARGUMENT;
    RCC_APB1ENR|=1u<<3; (void)RCC_APB1ENR;
    RCC_APB1RSTR|=1u<<3; RCC_APB1RSTR&=~(1u<<3);
    REG32(TIM5_BASE)=0;
    REG32(TIM5_BASE+0x0Cu)=0; /* DIER: no interrupts or DMA */
    REG32(TIM5_BASE+0x28u)=TIM5_HZ/1000000u-1u;
    REG32(TIM5_BASE+0x2Cu)=UINT32_MAX;
    REG32(TIM5_BASE+0x14u)=1u; /* latch PSC, ARR */
    REG32(TIM5_BASE+0x10u)=0;
    REG32(TIM5_BASE+0x24u)=0;
    REG32(TIM5_BASE)=1u;
    uint32_t before=REG32(TIM5_BASE+0x24u);
    for (unsigned n=0;n<10000u;++n)
        if (REG32(TIM5_BASE+0x24u)!=before) { initialized=true; return PAPAYA_OK; }
    REG32(TIM5_BASE)=0;
    return PAPAYA_TIMEOUT;
}
papaya_status_t papaya_time_us(uint32_t *now)
{
    if (!now) return PAPAYA_INVALID_ARGUMENT;
    if (!initialized) return PAPAYA_NOT_INITIALIZED;
    *now=REG32(TIM5_BASE+0x24u);
    return PAPAYA_OK;
}
