#ifndef PAPAYA_DISPLAY_H
#define PAPAYA_DISPLAY_H
#include "papaya/platform.h"
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { PAPAYA_DISPLAY_WIDTH = 240, PAPAYA_DISPLAY_HEIGHT = 240 };
/* RGB565 color, 0xF800 red, 0x07E0 green, 0x001F blue. */
typedef uint16_t papaya_color_t;
papaya_status_t papaya_display_init(void);
/* Rectangle must fit entirely within the panel; no implicit clipping. */
papaya_status_t papaya_display_fill_rect(uint16_t x, uint16_t y,
                                        uint16_t w, uint16_t h, papaya_color_t color);
/* Row-major RGB565 pixels, stride in pixels, count is available uint16_t elements.
   A region must fit on screen. No framebuffer or retained pointer. */
papaya_status_t papaya_display_blit(uint16_t x,uint16_t y,uint16_t w,uint16_t h,
                                    const papaya_color_t *pixels,size_t stride,size_t count);
/* Cooperative transfer: cursor starts at 0, advances only on success, and
   reaches w*h when complete. Each call draws at most budget pixels and
   returns immediately after that slice. Keep arguments stable until done.
   No retained buffer or global job ownership; foreground only. */
papaya_status_t papaya_display_fill_slice(uint16_t x,uint16_t y,uint16_t w,uint16_t h,
                                          papaya_color_t color,uint32_t budget,uint32_t *cursor);
papaya_status_t papaya_display_blit_slice(uint16_t x,uint16_t y,uint16_t w,uint16_t h,
    const papaya_color_t *pixels,size_t stride,size_t count,uint32_t budget,uint32_t *cursor);
/* Packed monochrome image: MSB first, rows independently byte-aligned.
   stride and count are in bytes. Foreground and background are both drawn. */
papaya_status_t papaya_display_blit_mono(uint16_t x,uint16_t y,uint16_t w,uint16_t h,
                                         const uint8_t *bits,size_t stride,size_t count,
                                         papaya_color_t foreground,papaya_color_t background);
papaya_status_t papaya_display_rect(uint16_t x,uint16_t y,uint16_t w,uint16_t h,papaya_color_t color);
papaya_status_t papaya_display_line(uint16_t x0,uint16_t y0,uint16_t x1,uint16_t y1,papaya_color_t color);
/* Fixed-cell, caller-owned bitmap font. Glyphs are consecutive; each glyph
   consists of height rows of ceil(width/8) bytes, MSB first. */
typedef struct {
    uint16_t width,height,count;
    uint8_t first;
    const uint8_t *bitmap;
    size_t bitmap_bytes;
} papaya_font_t;
/* One line of byte-indexed glyphs, no implicit wrapping or substitution.
   Scale is integer >=1; the entire line must fit. Opaque background. */
papaya_status_t papaya_display_text(uint16_t x,uint16_t y,const papaya_font_t *font,
                                    const char *text,size_t length,uint16_t scale,
                                    papaya_color_t foreground,papaya_color_t background);
/* Optional compact printable ASCII 5x7 font (6x7 cell including spacing).
   Applications may define their own fonts using the same format. */
extern const papaya_font_t papaya_font_5x7;
#ifdef __cplusplus
}
#endif
#endif
