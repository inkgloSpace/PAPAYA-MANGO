#include "papaya/display.h"
#include "papaya/controls.h"
#include "papaya/dac.h"
/* Read-only calibration indicator. Explicit encoder press arms 0V DAC frame.
   After arming, FN held requests CH1 +1V; release returns it to zero.
   Use only on disconnected development outputs until measured. */
static void halt(void) { (void)papaya_dac_zero(); (void)papaya_display_fill_rect(0,0,240,12,0xF800);for(;;)__asm volatile("wfi"); }
static bool fill(uint16_t x,uint16_t y,uint16_t w,uint16_t h,uint16_t c)
{return papaya_display_fill_rect(x,y,w,h,c)==PAPAYA_OK;}
int main(void)
{
    if(papaya_platform_init()!=PAPAYA_OK||papaya_display_init()!=PAPAYA_OK||
       papaya_controls_init()!=PAPAYA_OK) halt();
    papaya_calibration_info_t info;
    if(papaya_calibration_load()!=PAPAYA_OK||papaya_calibration_info(&info)!=PAPAYA_OK)halt();
    for(unsigned i=0;i<8;++i)
        if(!fill(8+(i%4u)*58,20+(i/4u)*45,50,32,(info.output_valid_mask&(1u<<i))?0x07E0:0xF800))halt();
    for(unsigned i=0;i<4;++i)
        if(!fill(8+i*58,116,50,24,(info.input_valid_mask&(1u<<i))?0x07FF:0xF800))halt();
    if(!fill(16,176,208,48,0x4208))halt();
    static const papaya_dac_range_t ranges[8]={PAPAYA_DAC_0_5V,PAPAYA_DAC_0_5V,PAPAYA_DAC_0_5V,PAPAYA_DAC_0_5V,
        PAPAYA_DAC_0_5V,PAPAYA_DAC_0_5V,PAPAYA_DAC_0_5V,PAPAYA_DAC_0_5V};
    static int32_t mv[8];
    bool active=false,encoder_armed=false,fn_armed=false,high=false;
    for(;;){
        papaya_controls_event_t e;
        if(papaya_controls_poll(&e)!=PAPAYA_OK)halt();
        if(!(e.held&PAPAYA_BUTTON_ENCODER))encoder_armed=true;
        if(!active&&encoder_armed&&(e.pressed&PAPAYA_BUTTON_ENCODER)){
            if(papaya_dac_init(ranges)!=PAPAYA_OK)halt();
            active=true;
            if(!fill(16,176,208,48,0x07E0))halt();
        }
        if(active){
            if(!(e.held&PAPAYA_BUTTON_FN))fn_armed=true;
            bool next=fn_armed&&(e.held&PAPAYA_BUTTON_FN);
            if(next!=high){
                mv[0]=next?1000:0;
                if(papaya_dac_write(mv)!=PAPAYA_OK)halt();
                high=next;
                if(!fill(16,176,208,48,high?0xFFE0:0x07E0))halt();
            }
        }
        if(papaya_delay_ms(1)!=PAPAYA_OK)halt();
    }
}
