#include "papaya/display.h"
#include "papaya/controls.h"
/* Visual bench example: turn to move the marker, press either button to highlight its square. */
static bool fill(uint16_t x,uint16_t y,uint16_t w,uint16_t h,uint16_t c)
{
    return papaya_display_fill_rect(x,y,w,h,c)==PAPAYA_OK;
}
static void halt(void) { for (;;) __asm volatile("wfi"); }
int main(void)
{
    if (papaya_platform_init()!=PAPAYA_OK||papaya_display_init()!=PAPAYA_OK||
        papaya_controls_init()!=PAPAYA_OK) halt();
    /* Distinct colors and two controls, without a framebuffer or font. */
    if (!fill(12,16,68,30,0xF800)||!fill(86,16,68,30,0x07E0)||!fill(160,16,68,30,0x001F)||
        !fill(16,84,208,32,0x2104)||!fill(20,88,20,24,0xFFFF)||
        !fill(24,160,80,56,0x4208)||!fill(136,160,80,56,0x4208)) halt();
    unsigned pos=0;
    uint8_t held=0;
    for (;;) {
        papaya_controls_event_t e;
        if (papaya_controls_poll(&e)!=PAPAYA_OK) halt();
        if (e.rotation) {
            unsigned next=(unsigned)((int)pos+e.rotation+10)%10u;
            if (!fill(20+pos*20,88,20,24,0x2104)||!fill(20+next*20,88,20,24,0xFFFF)) halt();
            pos=next;
        }
        if ((held^e.held)&PAPAYA_BUTTON_ENCODER)
            if (!fill(24,160,80,56,(e.held&PAPAYA_BUTTON_ENCODER)?0xFFE0:0x4208)) halt();
        if ((held^e.held)&PAPAYA_BUTTON_FN)
            if (!fill(136,160,80,56,(e.held&PAPAYA_BUTTON_FN)?0xFFE0:0x4208)) halt();
        held=e.held;
        if (papaya_delay_ms(1)!=PAPAYA_OK) halt();
    }
}
