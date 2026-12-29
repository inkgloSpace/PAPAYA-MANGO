#include "papaya/timer.h"
#include "papaya/dac.h"
#include "papaya/display.h"
#include "papaya/controls.h"
#include "papaya/time.h"
#define EXAMPLE_RATE_HZ 10000u
static const papaya_dac_range_t ranges[8]={0};
static const int32_t voltages[2][8]={{0},{1000}};
static uint16_t frames[2][8];
static uint32_t phase;
static bool render(const papaya_timer_tick_t *tick,void *context)
{
    (void)context;
    if(tick->elapsed_periods!=1u)return false;
    unsigned frame=phase<EXAMPLE_RATE_HZ/4u?1u:0u;
    if(++phase==EXAMPLE_RATE_HZ/2u)phase=0;
    return papaya_dac_write_codes_until(frames[frame],tick->deadline_cycles)==PAPAYA_OK;
}
static void halt(void)
{
    (void)papaya_timer_stop();
    (void)papaya_dac_release();
    if(papaya_dac_zero()!=PAPAYA_OK&&papaya_dac_init(ranges)==PAPAYA_OK)
        (void)papaya_dac_zero();
    (void)papaya_display_fill_rect(0,0,240,12,0xF800);
    for(;;)__asm volatile("wfi");
}
int main(void)
{
    if(papaya_platform_init()!=PAPAYA_OK||papaya_time_init()!=PAPAYA_OK||
       papaya_display_init()!=PAPAYA_OK||papaya_controls_init()!=PAPAYA_OK||
       papaya_calibration_load()!=PAPAYA_OK) {
        (void)papaya_display_fill_rect(0,0,240,12,0xF800);
        for(;;)__asm volatile("wfi");
    }
    (void)papaya_display_fill_rect(16,176,208,48,0x4208);
    __asm volatile("cpsie i" ::: "memory");
    bool active=false,encoder_armed=false,fn_armed=false;
    for(;;){
        papaya_controls_event_t e;
        if(papaya_controls_poll(&e)!=PAPAYA_OK){
            if(active)halt();
            for(;;)__asm volatile("wfi");
        }
        if(!(e.held&PAPAYA_BUTTON_ENCODER))encoder_armed=true;
        if(!(e.held&PAPAYA_BUTTON_FN))fn_armed=true;
        if(!active&&encoder_armed&&(e.pressed&PAPAYA_BUTTON_ENCODER)){
            phase=0;
            if(papaya_dac_init(ranges)!=PAPAYA_OK||
               papaya_dac_encode_frame(voltages[0],frames[0])!=PAPAYA_OK||
               papaya_dac_encode_frame(voltages[1],frames[1])!=PAPAYA_OK||
               papaya_dac_acquire()!=PAPAYA_OK||
               papaya_timer_start(papaya_core_hz()/EXAMPLE_RATE_HZ,2,render,0)!=PAPAYA_OK)halt();
            active=true;fn_armed=false;
            if(papaya_display_fill_rect(16,176,208,48,0x07E0)!=PAPAYA_OK)halt();
        }
        if(active){
            papaya_timer_stats_t s;
            if(papaya_timer_stats(&s)!=PAPAYA_OK||!s.running||s.overruns)halt();
            if(fn_armed&&(e.pressed&PAPAYA_BUTTON_FN)){
                if(papaya_timer_stop()!=PAPAYA_OK||papaya_dac_release()!=PAPAYA_OK||
                   papaya_dac_zero()!=PAPAYA_OK)halt();
                active=false;
                if(papaya_display_fill_rect(16,176,208,48,0x4208)!=PAPAYA_OK)halt();
            }
        }
    }
}
