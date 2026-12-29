#include "papaya/timer.h"
#include "papaya/time.h"
#include "registers.h"
#define TIM2 0x40000000u
#define T_CR1 REG32(TIM2)
#define T_DIER REG32(TIM2+0x0Cu)
#define T_SR REG32(TIM2+0x10u)
#define T_CNT REG32(TIM2+0x24u)
#define IRQ_MASK (1u<<28)
#define IRQ_ENABLE REG32(0xE000E100u)
#define IRQ_DISABLE REG32(0xE000E180u)
#define IRQ_CLEAR REG32(0xE000E280u)
static papaya_timer_callback_t callback;
static void *callback_context;
static uint32_t period,boundary,index;
static uint32_t ref_us,ref_limit_us;
static bool ref_enabled,configured;
static volatile papaya_timer_stats_t stats;
static void timer_stop(void)
{
    T_DIER=0;T_CR1=0;IRQ_DISABLE=IRQ_MASK;
    T_SR=0;IRQ_CLEAR=IRQ_MASK;stats.running=false;
}
static void timebase_fault(void)
{
    stats.timebase_fault=true;
    timer_stop();
}
papaya_status_t papaya_timer_start(uint32_t cycles,uint8_t priority,
                                  papaya_timer_callback_t cb,void *context)
{
    if(stats.running)return PAPAYA_BUSY;
    if(cycles<2u||cycles>PAPAYA_TIMER_MAX_PERIOD||priority>15u||!cb)return PAPAYA_INVALID_ARGUMENT;
    if(!papaya_platform_ready())return PAPAYA_NOT_INITIALIZED;
    period=cycles;callback=cb;callback_context=context;
    stats.callbacks=0;stats.missed=0;stats.overruns=0;
    stats.max_entry_cycles=0;stats.max_work_cycles=0;
    stats.period_cycles=cycles;stats.timebase_fault=false;
    index=0;configured=true;
    IRQ_DISABLE=IRQ_MASK;
    RCC_APB1ENR|=1u;(void)RCC_APB1ENR;
    RCC_APB1RSTR|=1u;RCC_APB1RSTR&=~1u;
    T_CR1=0;T_DIER=0;
    REG32(TIM2+0x28u)=0;
    REG32(TIM2+0x2Cu)=cycles-1u;
    REG32(TIM2+0x14u)=1;
    T_SR=0;T_CNT=0;
    REG8(0xE000E400u+28u)=(uint8_t)(priority<<4);
    IRQ_CLEAR=IRQ_MASK;
    /* The optional TIM5 monitor detects intervals outside the unambiguous
       DWT half-wrap window. It does not claim or start TIM5. */
    const uint32_t cycles_per_us=papaya_core_hz()/1000000u;
    ref_limit_us=(0x80000000u+cycles_per_us-1u)/cycles_per_us;
    uint32_t primask;
    __asm volatile("mrs %0,primask\ncpsid i":"=r"(primask)::"memory");
    ref_enabled=papaya_time_us(&ref_us)==PAPAYA_OK;
    stats.running=true;
    T_DIER=1;
    boundary=DWT_CYCCNT;
    T_CR1=1;
    IRQ_ENABLE=IRQ_MASK;
    __asm volatile("dsb\nisb\nmsr primask,%0"::"r"(primask):"memory");
    return PAPAYA_OK;
}
void TIM2_IRQHandler(void)
{
    if(!(T_SR&1u))return;
    if(!stats.running){T_SR=0;return;}
    uint32_t start=0,entry=0,now=0,primask;
    bool coherent=false;
    /* Only the hardware timestamp snapshot is atomic. A higher-priority
       ISR must not split DWT and CNT reads. Retry if a hardware update
       crosses the snapshot; use the latest boundary, counting missed
       periods rather than forcing catch-up callbacks. */
    __asm volatile("mrs %0,primask\ncpsid i":"=r"(primask)::"memory");
    for(unsigned attempt=0;attempt<3u;++attempt){
        T_SR=0;
        start=DWT_CYCCNT;
        entry=T_CNT;
        if(ref_enabled)now=REG32(TIM5_BASE+0x24u);
        if(entry<period&&!(T_SR&1u)){coherent=true;break;}
    }
    __asm volatile("msr primask,%0"::"r"(primask):"memory");
    if(!coherent){timebase_fault();return;}
    if(ref_enabled){
        if((uint32_t)(now-ref_us)>=ref_limit_us){timebase_fault();return;}
        ref_us=now;
    }
    /* Compare timer phase to the original cycle-domain boundary; rounding
       tolerates the handful of cycles between peripheral/counter reads. */
    uint32_t delta=start-entry-boundary;
    if(delta>0x7fffffffu){timebase_fault();return;}
    uint32_t due=(delta+period/2u)/period;
    if(!due){timebase_fault();return;}
    boundary+=due*period;
    stats.missed+=due-1u;
    index+=due-1u;
    if(entry>stats.max_entry_cycles)stats.max_entry_cycles=entry;
    papaya_timer_tick_t tick={index++,due,start+period-entry,entry};
    bool keep=callback(&tick,callback_context);
    ++stats.callbacks;
    uint32_t work=DWT_CYCCNT-start;
    if(work>stats.max_work_cycles)stats.max_work_cycles=work;
    if((T_SR&1u)||work>=period-entry)++stats.overruns;
    if(!keep)timer_stop();
}
papaya_status_t papaya_timer_stats(papaya_timer_stats_t *out)
{
    if(!out)return PAPAYA_INVALID_ARGUMENT;
    uint32_t primask;
    __asm volatile("mrs %0,primask\ncpsid i":"=r"(primask)::"memory");
    out->callbacks=stats.callbacks;out->missed=stats.missed;out->overruns=stats.overruns;
    out->max_entry_cycles=stats.max_entry_cycles;out->max_work_cycles=stats.max_work_cycles;
    out->period_cycles=stats.period_cycles;out->running=stats.running;
    out->timebase_fault=stats.timebase_fault;
    __asm volatile("msr primask,%0"::"r"(primask):"memory");
    return PAPAYA_OK;
}
papaya_status_t papaya_timer_stop(void)
{
    if(!configured)return PAPAYA_NOT_INITIALIZED;
    IRQ_DISABLE=IRQ_MASK;
    __asm volatile("dsb\nisb" ::: "memory");
    timer_stop();configured=false;
    return PAPAYA_OK;
}
