#include "papaya/display.h"
#include "registers.h"
#include "clock_config.h"
#include <stddef.h>
static bool initialized;
#define CR1 REG32(SPI2)
#define SR REG32(SPI2+8u)
#define DR REG8(SPI2+12u)
#define DR16 (*(volatile uint16_t*)(uintptr_t)(SPI2+12u))
#define DFF (1u<<11)
#define SPE (1u<<6)
static bool wait_spi(uint32_t mask,uint32_t value)
{
    for (uint32_t n=0;n<10000u;++n) if ((SR&mask)==value) return true;
    return false;
}
static bool tx(uint8_t value)
{
    if (!wait_spi(2u,2u)) return false; /* TXE */
    DR=value;
    return true;
}
static bool idle(void) { return wait_spi(0x82u,2u); } /* TXE, !BSY */
/* STM32F411 DFF may change only with SPE clear and the bus idle.
   Commands stay byte-oriented; RGB565 uses a single MSB-first halfword. */
static bool frame_width(bool pixels)
{
    if(!idle())return false;
    uint32_t cr=CR1;
    uint32_t desired=pixels?cr|DFF:cr&~DFF;
    if(desired!=cr){CR1=cr&~SPE;CR1=desired&~SPE;CR1=desired;}
    return true;
}
static bool pixel(papaya_color_t color)
{
    if(!wait_spi(2u,2u))return false;
    DR16=color;return true;
}
static bool command(uint8_t c,const uint8_t *data,unsigned n)
{
    if (!frame_width(false)) return false;
    gpio_write(GPIOB,14,0);
    if (!tx(c)||!idle()) return false;
    gpio_write(GPIOB,14,1);
    while (n--) if (!tx(*data++)) return false;
    return idle();
}
static bool rect(uint16_t x,uint16_t y,uint16_t w,uint16_t h,papaya_color_t color)
{
    const uint16_t xe=x+w-1u,ye=y+h-1u;
    uint8_t xs[]={x>>8,x&255u,xe>>8,xe&255u};
    uint8_t ys[]={y>>8,y&255u,ye>>8,ye&255u};
    if (!command(0x2A,xs,4)||!command(0x2B,ys,4)||!command(0x2C,NULL,0)||!frame_width(true)) return false;
    for (uint32_t n=(uint32_t)w*h;n>0;--n)
        if (!pixel(color)) return false;
    return idle();
}
static papaya_status_t fail(void)
{
    initialized=false;
    gpio_write(GPIOB,12,0); /* hide incomplete frame */
    return PAPAYA_TIMEOUT;
}
papaya_status_t papaya_display_init(void)
{
    if (!papaya_platform_ready()) return PAPAYA_NOT_INITIALIZED;
    if (initialized) return PAPAYA_OK;
    RCC_AHB1ENR |= 3u;
    RCC_APB1ENR |= 1u<<14;
    (void)RCC_APB1ENR;
    RCC_APB1RSTR |= 1u<<14; RCC_APB1RSTR &= ~(1u<<14);
    gpio_output(GPIOB,12,0); gpio_output(GPIOB,14,1); gpio_output(GPIOA,8,0);
    gpio_af_spi2(GPIOB,13); gpio_af_spi2(GPIOB,15);
    /* Master, mode 3, software NSS, transmit-only, fPCLK/2, MSB first. */
    CR1=(1u<<15)|(1u<<14)|(1u<<9)|(1u<<8)|(1u<<2)|3u|SPI_DISPLAY_BR;
    CR1|=1u<<6;
    if (papaya_delay_ms(15)!=PAPAYA_OK) return fail();
    gpio_write(GPIOA,8,1);
    if (papaya_delay_ms(120)!=PAPAYA_OK||!command(0x01,NULL,0)||
        papaya_delay_ms(120)!=PAPAYA_OK||!command(0x11,NULL,0)||
        papaya_delay_ms(120)!=PAPAYA_OK) return fail();
    const uint8_t format=0x55,orientation=0x08;
    if (!command(0x3A,&format,1)||!command(0x36,&orientation,1)||
        !command(0x21,NULL,0)||!command(0x13,NULL,0)||!command(0x29,NULL,0)||
        !rect(0,0,240,240,0)) return fail();
    gpio_write(GPIOB,12,1);
    initialized=true;
    return PAPAYA_OK;
}
papaya_status_t papaya_display_fill_rect(uint16_t x,uint16_t y,uint16_t w,uint16_t h,papaya_color_t color)
{
    if (!initialized) return PAPAYA_NOT_INITIALIZED;
    if (!w||!h||x>=240||y>=240||w>240u-x||h>240u-y) return PAPAYA_INVALID_ARGUMENT;
    return rect(x,y,w,h,color) ? PAPAYA_OK : fail();
}

/* New drawing paths share the existing panel protocol and failure handling.
   All validation precedes a panel command; no allocation is performed. */
static bool region_ok(uint16_t x,uint16_t y,uint32_t w,uint32_t h)
{
    return w&&h&&x<240u&&y<240u&&w<=240u-x&&h<=240u-y;
}
static bool window(uint16_t x,uint16_t y,uint16_t w,uint16_t h)
{
    uint16_t xe=x+w-1u,ye=y+h-1u;
    uint8_t xs[]={x>>8,x&255u,xe>>8,xe&255u};
    uint8_t ys[]={y>>8,y&255u,ye>>8,ye&255u};
    return command(0x2A,xs,4)&&command(0x2B,ys,4)&&command(0x2C,NULL,0)&&frame_width(true);
}
/* Avoid overflow even when stride/count originate outside the application. */
static bool buffer_ok(size_t width,size_t height,size_t stride,size_t count)
{
    return width&&height&&stride>=width&&count>=width&&
           height-1u<=(count-width)/stride;
}
papaya_status_t papaya_display_blit(uint16_t x,uint16_t y,uint16_t w,uint16_t h,
                                    const papaya_color_t *pixels,size_t stride,size_t count)
{
    if(!initialized)return PAPAYA_NOT_INITIALIZED;
    if(!pixels||stride>SIZE_MAX/sizeof(*pixels)||count>SIZE_MAX/sizeof(*pixels)||
       !region_ok(x,y,w,h)||!buffer_ok(w,h,stride,count))return PAPAYA_INVALID_ARGUMENT;
    if(!window(x,y,w,h))return fail();
    for(unsigned row=0;row<h;++row){
        const papaya_color_t *p=pixels+(size_t)row*stride;
        for(unsigned col=0;col<w;++col)if(!pixel(p[col]))return fail();
    }
    return idle()?PAPAYA_OK:fail();
}
/* Return a rectangular next slice bounded by the caller's pixel budget.
   Full rows are coalesced; a partial row is a separate address window. */
static void slice_geometry(uint16_t w,uint16_t h,uint32_t pos,uint32_t budget,
                           uint16_t *col,uint16_t *row,uint16_t *sw,uint16_t *sh)
{
    *row=(uint16_t)(pos/w);*col=(uint16_t)(pos%w);
    if(*col||budget<w){
        uint32_t remaining=w-*col;
        *sw=(uint16_t)(budget<remaining?budget:remaining);*sh=1;
    }else{
        uint32_t lines=budget/w,remaining=h-*row;
        *sw=w;*sh=(uint16_t)(lines<remaining?lines:remaining);
    }
}
papaya_status_t papaya_display_fill_slice(uint16_t x,uint16_t y,uint16_t w,uint16_t h,
                                          papaya_color_t color,uint32_t budget,uint32_t *cursor)
{
    if(!initialized)return PAPAYA_NOT_INITIALIZED;
    uint32_t total=(uint32_t)w*h;
    if(!cursor||!budget||!region_ok(x,y,w,h)||*cursor>total)return PAPAYA_INVALID_ARGUMENT;
    if(*cursor==total)return PAPAYA_OK;
    uint16_t col,row,sw,sh;
    slice_geometry(w,h,*cursor,budget,&col,&row,&sw,&sh);
    if(!rect(x+col,y+row,sw,sh,color))return fail();
    *cursor+=(uint32_t)sw*sh;return PAPAYA_OK;
}
papaya_status_t papaya_display_blit_slice(uint16_t x,uint16_t y,uint16_t w,uint16_t h,
    const papaya_color_t *pixels,size_t stride,size_t count,uint32_t budget,uint32_t *cursor)
{
    if(!initialized)return PAPAYA_NOT_INITIALIZED;
    uint32_t total=(uint32_t)w*h;
    if(!cursor||!budget||!pixels||stride>SIZE_MAX/sizeof(*pixels)||count>SIZE_MAX/sizeof(*pixels)||
       !region_ok(x,y,w,h)||!buffer_ok(w,h,stride,count)||*cursor>total)return PAPAYA_INVALID_ARGUMENT;
    if(*cursor==total)return PAPAYA_OK;
    uint16_t col,row,sw,sh;
    slice_geometry(w,h,*cursor,budget,&col,&row,&sw,&sh);
    size_t offset=(size_t)row*stride+col;
    papaya_status_t r=papaya_display_blit(x+col,y+row,sw,sh,pixels+offset,stride,count-offset);
    if(r==PAPAYA_OK)*cursor+=(uint32_t)sw*sh;
    return r;
}
papaya_status_t papaya_display_blit_mono(uint16_t x,uint16_t y,uint16_t w,uint16_t h,
                                         const uint8_t *bits,size_t stride,size_t count,
                                         papaya_color_t fg,papaya_color_t bg)
{
    if(!initialized)return PAPAYA_NOT_INITIALIZED;
    if(!bits||!region_ok(x,y,w,h)||!buffer_ok((w+7u)/8u,h,stride,count))return PAPAYA_INVALID_ARGUMENT;
    if(!window(x,y,w,h))return fail();
    for(unsigned row=0;row<h;++row){
        const uint8_t *p=bits+(size_t)row*stride;
        for(unsigned col=0;col<w;++col)
            if(!pixel((p[col/8u]&(0x80u>>(col%8u)))?fg:bg))return fail();
    }
    return idle()?PAPAYA_OK:fail();
}
papaya_status_t papaya_display_rect(uint16_t x,uint16_t y,uint16_t w,uint16_t h,papaya_color_t color)
{
    if(!initialized)return PAPAYA_NOT_INITIALIZED;
    if(!region_ok(x,y,w,h))return PAPAYA_INVALID_ARGUMENT;
    if(w<=2u||h<=2u)return papaya_display_fill_rect(x,y,w,h,color);
    if(!rect(x,y,w,1,color)||!rect(x,y+h-1u,w,1,color)||
       !rect(x,y+1u,1,h-2u,color)||!rect(x+w-1u,y+1u,1,h-2u,color))return fail();
    return PAPAYA_OK;
}
papaya_status_t papaya_display_line(uint16_t x0,uint16_t y0,uint16_t x1,uint16_t y1,papaya_color_t color)
{
    if(!initialized)return PAPAYA_NOT_INITIALIZED;
    if(!region_ok(x0,y0,1,1)||!region_ok(x1,y1,1,1))return PAPAYA_INVALID_ARGUMENT;
    int x=x0,y=y0,dx=(int)x1-x,dy=(int)y1-y;
    int sx=dx<0?-1:1,sy=dy<0?-1:1;
    if(dx<0)dx=-dx;
    if(dy<0)dy=-dy;
    /* Coalesce consecutive samples sharing a row/column into one window. */
    bool steep=dy>dx;
    int major=steep?dy:dx,minor=steep?dx:dy;
    int error=major/2,run_x=x,run_y=y;
    for(int i=0;i<=major;++i){
        error-=minor;
        bool step=error<0;
        if(i==major||step){
            uint16_t left=(uint16_t)(x<run_x?x:run_x);
            uint16_t top=(uint16_t)(y<run_y?y:run_y);
            uint16_t width=(uint16_t)((x<run_x?run_x-x:x-run_x)+1);
            uint16_t height=(uint16_t)((y<run_y?run_y-y:y-run_y)+1);
            if(!rect(left,top,width,height,color))return fail();
            if(i==major)break;
        }
        if(steep)y+=sy;else x+=sx;
        if(step){
            if(steep)x+=sx;else y+=sy;
            error+=major;
            run_x=x;run_y=y;
        }
    }
    return PAPAYA_OK;
}
papaya_status_t papaya_display_text(uint16_t x,uint16_t y,const papaya_font_t *font,
                                    const char *text,size_t length,uint16_t scale,
                                    papaya_color_t fg,papaya_color_t bg)
{
    if(!initialized)return PAPAYA_NOT_INITIALIZED;
    if(!font||!font->bitmap||!text||!length||!scale||!font->width||!font->height||
       !font->count||font->count>256u-font->first)return PAPAYA_INVALID_ARGUMENT;
    uint32_t cell_w=(uint32_t)font->width*scale,h=(uint32_t)font->height*scale;
    if(cell_w>240u||h>240u||length>240u/cell_w||!region_ok(x,y,cell_w*length,h))
        return PAPAYA_INVALID_ARGUMENT;
    size_t row_bytes=(font->width+7u)/8u,glyph_bytes=row_bytes*font->height;
    if(font->bitmap_bytes/glyph_bytes<font->count)return PAPAYA_INVALID_ARGUMENT;
    for(size_t i=0;i<length;++i){
        unsigned c=(uint8_t)text[i];
        if(c<font->first||c-font->first>=font->count)return PAPAYA_INVALID_ARGUMENT;
    }
    if(!window(x,y,(uint16_t)(cell_w*length),(uint16_t)h))return fail();
    for(unsigned row=0;row<font->height;++row)
        for(unsigned ry=0;ry<scale;++ry)
            for(size_t i=0;i<length;++i){
                const uint8_t *p=font->bitmap+((uint8_t)text[i]-font->first)*glyph_bytes+row*row_bytes;
                for(unsigned col=0;col<font->width;++col){
                    papaya_color_t c=(p[col/8u]&(0x80u>>(col%8u)))?fg:bg;
                    for(unsigned rx=0;rx<scale;++rx)if(!pixel(c))return fail();
                }
            }
    return idle()?PAPAYA_OK:fail();
}
