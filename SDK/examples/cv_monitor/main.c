#include "papaya/cv.h"
#include "papaya/time.h"
#include "papaya/display.h"
#include "papaya/controls.h"
/* Four raw CV bars A-D (top-to-bottom), encoder position, button states. */
static bool fill(uint16_t x,uint16_t y,uint16_t w,uint16_t h,uint16_t c)
{ return !w||papaya_display_fill_rect(x,y,w,h,c)==PAPAYA_OK; }
static void halt(void)
{
    (void)papaya_display_fill_rect(0,0,240,12,0xF800);
    for (;;) __asm volatile("wfi");
}
int main(void)
{
    if (papaya_platform_init()!=PAPAYA_OK||papaya_display_init()!=PAPAYA_OK||
        papaya_controls_init()!=PAPAYA_OK||papaya_time_init()!=PAPAYA_OK||
        papaya_cv_init()!=PAPAYA_OK) halt();
    static const uint16_t colors[4]={0xFFE0,0x07E0,0x07FF,0xF81F};
    uint16_t widths[4]={0};
    unsigned pos=0;
    uint8_t held=0;
    for (unsigned i=0;i<4;++i)
        if (!fill(16,16+i*35,208,24,0x2104)) halt();
    if (!fill(16,160,208,20,0x2104)||!fill(20,162,20,16,0xFFFF)||
        !fill(24,198,80,30,0x4208)||!fill(136,198,80,30,0x4208)) halt();
    uint32_t anchor;
    if (papaya_time_us(&anchor)!=PAPAYA_OK) halt();
    for (;;) {
        papaya_controls_event_t e;
        if (papaya_controls_poll(&e)!=PAPAYA_OK) halt();
        if (e.rotation) {
            unsigned next=(unsigned)((int)pos+e.rotation+10)%10u;
            if (!fill(20+pos*20,162,20,16,0x2104)||!fill(20+next*20,162,20,16,0xFFFF)) halt();
            pos=next;
        }
        if ((held^e.held)&PAPAYA_BUTTON_ENCODER)
            if (!fill(24,198,80,30,(e.held&1u)?0xFFE0:0x4208)) halt();
        if ((held^e.held)&PAPAYA_BUTTON_FN)
            if (!fill(136,198,80,30,(e.held&2u)?0xFFE0:0x4208)) halt();
        held=e.held;
        uint32_t now,count;
        if (papaya_time_us(&now)!=PAPAYA_OK||
            papaya_periods_due(now,50000u,&anchor,&count)!=PAPAYA_OK) halt();
        if (count) {
            papaya_cv_snapshot_t frame;
            papaya_status_t r=papaya_cv_read(&frame);
            if (r==PAPAYA_BUSY) continue;
            if (r!=PAPAYA_OK) halt();
            for (unsigned i=0;i<4;++i) {
                uint16_t w=(uint16_t)(((4095u-frame.raw[i])*200u+2047u)/4095u);
                uint16_t prev=widths[i];
                if (w>prev) { if (!fill(20+prev,18+i*35,w-prev,20,colors[i])) halt(); }
                else if (w<prev) { if (!fill(20+w,18+i*35,prev-w,20,0x2104)) halt(); }
                widths[i]=w;
            }
        }
        if (papaya_delay_ms(1)!=PAPAYA_OK) halt();
    }
}
