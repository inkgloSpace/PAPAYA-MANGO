#include "papaya/cv.h"
#include "cv_state.h"
#include "registers.h"
#include "clock_config.h"
static _Alignas(4) volatile uint16_t scans[8];
static bool initialized;
#define ADC_SR REG32(ADC1_BASE)
#define ADC_CR2 REG32(ADC1_BASE+8u)
#define DMA_FLAGS REG32(DMA2_BASE)
#define DMA_CLEAR REG32(DMA2_BASE+8u)
#define DMA_CR REG32(DMA2_S0)
#define DMA_NDTR REG32(DMA2_S0+4u)
#define DMA_ERROR_MASK 0x0Du
#define DMA_ALL_FLAGS 0x3Du
#define ADC_OVR (1u<<5)
static bool disable_dma(void)
{
    DMA_CR&=~1u;
    for (unsigned n=0;n<100000u;++n) if (!(DMA_CR&1u)) return true;
    return false;
}
papaya_status_t papaya_cv_stop(void)
{
    if (!papaya_platform_ready()) return PAPAYA_NOT_INITIALIZED;
    if (!initialized) return PAPAYA_NOT_INITIALIZED;
    ADC_CR2=0;
    initialized=false;
    if (!disable_dma()) return PAPAYA_TIMEOUT;
    DMA_CLEAR=DMA_ALL_FLAGS;
    ADC_SR=0u;
    return PAPAYA_OK;
}
static papaya_status_t fail(papaya_status_t reason)
{
    ADC_CR2=0;
    initialized=false;
    if (!disable_dma()) return PAPAYA_TIMEOUT;
    DMA_CLEAR=DMA_ALL_FLAGS;
    ADC_SR=0;
    return reason;
}
papaya_status_t papaya_cv_init(void)
{
    if (!papaya_platform_ready()) return PAPAYA_NOT_INITIALIZED;
    if (initialized) return PAPAYA_OK;
    if (papaya_core_hz()!=CORE_HZ) return PAPAYA_INVALID_ARGUMENT;
    RCC_AHB1ENR|=(1u<<22)|3u; /* DMA2 GPIOA GPIOB */
    RCC_APB2ENR|=1u<<8;     /* ADC1 */
    (void)RCC_AHB1ENR; (void)RCC_APB2ENR;
    gpio_mode(GPIOA,4,3,0); gpio_mode(GPIOA,6,3,0);
    gpio_mode(GPIOB,0,3,0); gpio_mode(GPIOB,1,3,0);
    ADC_CR2=0;
    if (!disable_dma()) return PAPAYA_TIMEOUT;
    RCC_APB2RSTR|=1u<<8; RCC_APB2RSTR&=~(1u<<8);
    REG32(ADC_COMMON_BASE+4u)=(REG32(ADC_COMMON_BASE+4u)&~(3u<<16))|(1u<<16); /* /4 */
    REG32(ADC1_BASE+4u)=1u<<8; /* SCAN, 12-bit */
    REG32(ADC1_BASE+0x0Cu)=0;
    REG32(ADC1_BASE+0x10u)=(6u<<12)|(6u<<18)|(6u<<24)|(6u<<27); /* 144 cycles */
    REG32(ADC1_BASE+0x2Cu)=3u<<20;
    REG32(ADC1_BASE+0x30u)=0;
    REG32(ADC1_BASE+0x34u)=4u|(6u<<5)|(8u<<10)|(9u<<15);
    DMA_CLEAR=DMA_ALL_FLAGS;
    DMA_CR=0;
    DMA_NDTR=8u;
    REG32(DMA2_S0+8u)=ADC1_BASE+0x4Cu;
    REG32(DMA2_S0+12u)=(uint32_t)(uintptr_t)scans;
    REG32(DMA2_S0+16u)=0;
    REG32(DMA2_S0+20u)=0; /* direct mode */
    /* Channel 0, P->M, high priority, 16-bit peripheral/memory, MINC, circular. */
    DMA_CR=(2u<<16)|(1u<<13)|(1u<<11)|(1u<<10)|(1u<<8)|1u;
    ADC_CR2=(1u<<8)|(1u<<9)|(1u<<1)|1u; /* DMA, DDS, CONT, ADON */
    if (papaya_delay_ms(1)!=PAPAYA_OK) return fail(PAPAYA_TIMEOUT);
    ADC_CR2|=1u<<30;
    /* Wait for both halves to have completed once; bounded if ADC/DMA is absent. */
    uint32_t start=papaya_cycles();
    for (unsigned n=0;n<200000u;++n) {
        uint32_t flags=DMA_FLAGS;
        if ((flags&DMA_ERROR_MASK)||(ADC_SR&ADC_OVR)) return fail(PAPAYA_IO_ERROR);
        if ((flags&0x30u)==0x30u) { initialized=true; return PAPAYA_OK; }
        if ((uint32_t)(papaya_cycles()-start)>CORE_HZ/100u) break;
    }
    return fail(PAPAYA_TIMEOUT);
}
papaya_status_t papaya_cv_read(papaya_cv_snapshot_t *snapshot)
{
    if (!snapshot) return PAPAYA_INVALID_ARGUMENT;
    if (!initialized) return PAPAYA_NOT_INITIALIZED;
    for (unsigned retry=0;retry<4;++retry) {
        uint32_t start=papaya_cycles(),flags=DMA_FLAGS;
        if ((flags&DMA_ERROR_MASK)||(ADC_SR&ADC_OVR)||!(DMA_CR&1u))
            return fail(PAPAYA_IO_ERROR);
        uint32_t before=DMA_NDTR;
        int half=cv_completed_half(before,flags);
        if (half<0) continue;
        __asm volatile("dmb" ::: "memory");
        uint16_t raw[4];
        for (unsigned i=0;i<4;++i) raw[i]=scans[4u*(unsigned)half+i]&0xFFFu;
        __asm volatile("dmb" ::: "memory");
        uint32_t after=DMA_NDTR,afterflags=DMA_FLAGS;
        uint32_t end=papaya_cycles();
        if ((afterflags&DMA_ERROR_MASK)||(ADC_SR&ADC_OVR)||!(DMA_CR&1u))
            return fail(PAPAYA_IO_ERROR);
        /* Bound the copy to less than one full ADC scan in either clock profile. */
        if (cv_completed_half(after,afterflags)!=half||
            (uint32_t)(end-start)>=CV_COPY_CYCLES) continue;
        for (unsigned i=0;i<4;++i) snapshot->raw[i]=raw[i];
        snapshot->captured_cycles=end;
        return PAPAYA_OK;
    }
    return PAPAYA_BUSY;
}
