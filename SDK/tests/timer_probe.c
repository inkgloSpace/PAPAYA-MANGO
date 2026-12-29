#include "papaya/timer.h"
#include "papaya/dac.h"
volatile papaya_timer_tick_t observed_tick;
volatile uint32_t custom_irq_count;
bool timer_only(const papaya_timer_tick_t *tick,void *context)
{
    (void)context;
    observed_tick=*tick;
    return true;
}
void TIM3_IRQHandler(void){++custom_irq_count;}
