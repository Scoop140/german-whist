/* graphics.h - virtual 640x480 framebuffer, palette and primitives */
#ifndef GW_GRAPHICS_H
#define GW_GRAPHICS_H

#include <stdint.h>

#define SCREEN_W 640
#define SCREEN_H 480

/* VGA/EGA-inspired palette */
#define C_BLACK     0xFF000000u
#define C_NAVY      0xFF00005Au
#define C_BLUE      0xFF0000AAu
#define C_GREEN     0xFF00AA00u
#define C_CYAN      0xFF00AAAAu
#define C_RED       0xFFAA0000u
#define C_MAGENTA   0xFFAA00AAu
#define C_BROWN     0xFFAA5500u
#define C_LGRAY     0xFFAAAAAAu
#define C_DGRAY     0xFF555555u
#define C_LBLUE     0xFF5555FFu
#define C_LGREEN    0xFF55FF55u
#define C_LCYAN     0xFF55FFFFu
#define C_LRED      0xFFFF5555u
#define C_LMAGENTA  0xFFFF55FFu
#define C_YELLOW    0xFFFFFF55u
#define C_WHITE     0xFFFFFFFFu
#define C_GOLD      0xFFFFCC00u
#define C_CARDFACE  0xFFE4E4E4u
#define C_SKIN      0xFFFFCC99u
#define C_DKRED     0xFF6A0000u
#define C_FELT      0xFF004A10u
#define C_BURGUNDY  0xFF500014u
#define C_SHADOW    0xFF000020u

typedef struct { int x, y, w, h; } Rect;

uint32_t *gfx_fb(void);
void gfx_clear(uint32_t c);
void gfx_pixel(int x, int y, uint32_t c);
void gfx_fill(int x, int y, int w, int h, uint32_t c);
void gfx_rect(int x, int y, int w, int h, uint32_t c);
void gfx_hline(int x, int y, int w, uint32_t c);
void gfx_vline(int x, int y, int h, uint32_t c);
void gfx_box3d(int x, int y, int w, int h, uint32_t face, uint32_t light, uint32_t dark);
void gfx_frame_double(int x, int y, int w, int h, uint32_t c); /* DOS double-line box */
void gfx_shade(int x, int y, int w, int h);  /* darken (drop shadow) */
void gfx_dither(int x, int y, int w, int h, uint32_t c); /* 50% checker overlay */
void gfx_darken(int x, int y, int w, int h);  /* flat 40% darker, no pattern */
int  rect_hit(Rect r, int x, int y);

/* clip region for card drawing (e.g. narrowing for flip animation) */
void gfx_set_clip(int x, int y, int w, int h);
void gfx_reset_clip(void);

/* Mouse cursor (drawn in software, DOS style) */
void gfx_draw_cursor(int x, int y);

#endif
