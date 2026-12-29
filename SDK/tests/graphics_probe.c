#include "papaya/display.h"
volatile uint32_t graphics_phase,graphics_errors;
#define CHECK(expr) do{if(!(expr))++graphics_errors;}while(0)
static const papaya_color_t colors[]={0xF800,0x07E0,0x001F,0x1234,0xFFFF,0xFFE0,0x07FF,0x4321};
static const uint8_t bits[]={0xAA,0x80,0xFF,0x55,0x00,0xFF};
static const uint8_t glyphs[]={0x80,0x80,0x7F,0x00,0xFF,0x80,0x00,0x00};
static const papaya_font_t font={9,2,2,'A',glyphs,sizeof(glyphs)};
int main(void)
{
    CHECK(papaya_platform_init()==PAPAYA_OK);
    CHECK(papaya_display_init()==PAPAYA_OK);
    graphics_phase=1;
    CHECK(papaya_display_blit(239,239,2,2,colors,4,8)==PAPAYA_INVALID_ARGUMENT);
    CHECK(papaya_display_blit(0,0,3,2,colors,2,8)==PAPAYA_INVALID_ARGUMENT);
    CHECK(papaya_display_blit(0,0,3,2,colors,4,6)==PAPAYA_INVALID_ARGUMENT);
    CHECK(papaya_display_blit(0,0,3,2,colors,SIZE_MAX,SIZE_MAX)==PAPAYA_INVALID_ARGUMENT);
    CHECK(papaya_display_blit_mono(0,0,9,2,bits,1,6,1,0)==PAPAYA_INVALID_ARGUMENT);
    CHECK(papaya_display_text(0,0,&font,"AC",2,1,1,0)==PAPAYA_INVALID_ARGUMENT);
    CHECK(papaya_display_text(0,0,&font,"AA",2,65535,1,0)==PAPAYA_INVALID_ARGUMENT);
    CHECK(papaya_display_line(0,0,240,0,1)==PAPAYA_INVALID_ARGUMENT);
    CHECK(papaya_display_rect(0,0,0,1,1)==PAPAYA_INVALID_ARGUMENT);
    uint32_t cursor=0;
    CHECK(papaya_display_fill_slice(0,0,3,2,1,0,&cursor)==PAPAYA_INVALID_ARGUMENT&&cursor==0);
    CHECK(papaya_display_blit_slice(0,0,3,2,colors,4,6,4,&cursor)==PAPAYA_INVALID_ARGUMENT&&cursor==0);
    graphics_phase=2;
    CHECK(papaya_display_fill_slice(4,30,3,3,0xABCD,7,&cursor)==PAPAYA_OK&&cursor==6);
    CHECK(papaya_display_fill_slice(4,30,3,3,0xABCD,2,&cursor)==PAPAYA_OK&&cursor==8);
    CHECK(papaya_display_fill_slice(4,30,3,3,0xABCD,2,&cursor)==PAPAYA_OK&&cursor==9);
    CHECK(papaya_display_fill_slice(4,30,3,3,0xABCD,2,&cursor)==PAPAYA_OK&&cursor==9);
    cursor=0;
    while(cursor<6) {
        uint32_t before=cursor;
        CHECK(papaya_display_blit_slice(12,30,3,2,colors,4,7,2,&cursor)==PAPAYA_OK);
        if(cursor<=before){++graphics_errors;break;}
        CHECK(cursor-before<=2);
    }
    CHECK(papaya_display_blit(2,3,3,2,colors,4,7)==PAPAYA_OK);
    CHECK(papaya_display_blit_mono(10,3,9,2,bits,3,5,0xABCD,0x1234)==PAPAYA_OK);
    CHECK(papaya_display_text(20,3,&font,"AB",2,2,0xF800,0x001F)==PAPAYA_OK);
    CHECK(papaya_display_text(0,20,&papaya_font_5x7,"A",1,1,0xFFFF,0)==PAPAYA_OK);
    CHECK(papaya_display_rect(4,40,9,5,0x7BEF)==PAPAYA_OK);
    CHECK(papaya_display_rect(16,40,1,5,0x7BEF)==PAPAYA_OK);
    static const int8_t dx[]={8,3,-3,-8,-8,-3,3,8};
    static const int8_t dy[]={3,8,8,3,-3,-8,-8,-3};
    for(unsigned i=0;i<8;++i){
        uint16_t x=16+25u*i;
        CHECK(papaya_display_line(x,70,(uint16_t)(x+dx[i]),(uint16_t)(70+dy[i]),0x07E0)==PAPAYA_OK);
    }
    CHECK(papaya_display_line(25,100,5,100,0xF800)==PAPAYA_OK);
    CHECK(papaya_display_line(1,105,1,100,0xF800)==PAPAYA_OK);
    CHECK(papaya_display_line(239,239,239,239,0xF800)==PAPAYA_OK);
    graphics_phase=3; /* model injects stalled SPI */
    cursor=0;
    CHECK(papaya_display_fill_slice(0,0,1,1,0,1,&cursor)==PAPAYA_TIMEOUT&&cursor==0);
    CHECK(papaya_display_fill_rect(0,0,1,1,0)==PAPAYA_NOT_INITIALIZED);
    graphics_phase=4;
    for(;;)__asm volatile("wfi");
}
