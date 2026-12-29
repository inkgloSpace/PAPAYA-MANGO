#include "papaya/display.h"
static const papaya_color_t tile[]={0xF800,0x07E0,0x001F,0xFFFF,0xFFE0,0x07FF};
static const uint8_t mark[]={0x81,0x42,0x24,0x18,0x18,0x24,0x42,0x81};
int main(void)
{
    if(papaya_platform_init()==PAPAYA_OK&&papaya_display_init()==PAPAYA_OK){
        (void)papaya_display_text(18,18,&papaya_font_5x7,"Graphics",8,3,0xFFFF,0);
        (void)papaya_display_rect(18,50,204,104,0x7BEF);
        (void)papaya_display_line(20,130,218,70,0x07E0);
        (void)papaya_display_text(18,174,&papaya_font_5x7,"RGB565",6,2,0xFFFF,0);
        (void)papaya_display_blit(18,198,3,2,tile,3,6);
        (void)papaya_display_blit_mono(30,198,8,8,mark,1,8,0xFFE0,0);
    }
    for(;;)__asm volatile("wfi");
}
