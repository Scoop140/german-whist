/* graphics.c - software framebuffer primitives */
#include "graphics.h"
#include <string.h>

static uint32_t g_fb[SCREEN_W * SCREEN_H];
static int clip_x0 = 0, clip_y0 = 0, clip_x1 = SCREEN_W, clip_y1 = SCREEN_H;

uint32_t *gfx_fb(void) { return g_fb; }

void gfx_set_clip(int x, int y, int w, int h)
{
    clip_x0 = x < 0 ? 0 : x;
    clip_y0 = y < 0 ? 0 : y;
    clip_x1 = x + w > SCREEN_W ? SCREEN_W : x + w;
    clip_y1 = y + h > SCREEN_H ? SCREEN_H : y + h;
}

void gfx_reset_clip(void) { clip_x0 = 0; clip_y0 = 0; clip_x1 = SCREEN_W; clip_y1 = SCREEN_H; }

void gfx_clear(uint32_t c)
{
    int i;
    for (i = 0; i < SCREEN_W * SCREEN_H; i++) g_fb[i] = c;
}

void gfx_pixel(int x, int y, uint32_t c)
{
    if (x < clip_x0 || y < clip_y0 || x >= clip_x1 || y >= clip_y1) return;
    g_fb[y * SCREEN_W + x] = c;
}

void gfx_fill(int x, int y, int w, int h, uint32_t c)
{
    int i, j, x0 = x, y0 = y, x1 = x + w, y1 = y + h;
    if (x0 < clip_x0) x0 = clip_x0;
    if (y0 < clip_y0) y0 = clip_y0;
    if (x1 > clip_x1) x1 = clip_x1;
    if (y1 > clip_y1) y1 = clip_y1;
    for (j = y0; j < y1; j++)
        for (i = x0; i < x1; i++) g_fb[j * SCREEN_W + i] = c;
}

void gfx_hline(int x, int y, int w, uint32_t c) { gfx_fill(x, y, w, 1, c); }
void gfx_vline(int x, int y, int h, uint32_t c) { gfx_fill(x, y, 1, h, c); }

void gfx_rect(int x, int y, int w, int h, uint32_t c)
{
    gfx_hline(x, y, w, c);
    gfx_hline(x, y + h - 1, w, c);
    gfx_vline(x, y, h, c);
    gfx_vline(x + w - 1, y, h, c);
}

void gfx_box3d(int x, int y, int w, int h, uint32_t face, uint32_t light, uint32_t dark)
{
    gfx_fill(x, y, w, h, face);
    gfx_hline(x, y, w, light);
    gfx_vline(x, y, h, light);
    gfx_hline(x, y + h - 1, w, dark);
    gfx_vline(x + w - 1, y, h, dark);
}

void gfx_frame_double(int x, int y, int w, int h, uint32_t c)
{
    gfx_rect(x, y, w, h, c);
    gfx_rect(x + 3, y + 3, w - 6, h - 6, c);
}

void gfx_shade(int x, int y, int w, int h)
{
    int i, j;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++) {
            if (i < clip_x0 || j < clip_y0 || i >= clip_x1 || j >= clip_y1) continue;
            g_fb[j * SCREEN_W + i] = 0xFF000000u | ((g_fb[j * SCREEN_W + i] >> 2) & 0x003F3F3Fu);
        }
}

void gfx_dither(int x, int y, int w, int h, uint32_t c)
{
    int i, j;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++)
            if (((i + j) & 1) == 0) gfx_pixel(i, j, c);
}

void gfx_darken(int x, int y, int w, int h)
{
    int i, j;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++) {
            uint32_t p, r, g, b;
            if (i < clip_x0 || j < clip_y0 || i >= clip_x1 || j >= clip_y1) continue;
            p = g_fb[j * SCREEN_W + i];
            r = ((p >> 16) & 0xFF) * 5 / 8; g = ((p >> 8) & 0xFF) * 5 / 8; b = (p & 0xFF) * 5 / 8;
            g_fb[j * SCREEN_W + i] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
}

int rect_hit(Rect r, int x, int y) { return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h; }

/* Original arrow pointer: 'K' black outline, 'W' white fill */
static const char *CURSOR[16] = {
    "K",
    "KK",
    "KWK",
    "KWWK",
    "KWWWK",
    "KWWWWK",
    "KWWWWWK",
    "KWWWWWWK",
    "KWWWWWWWK",
    "KWWWWWKKKK",
    "KWWKWWK",
    "KWK KWWK",
    "KK  KWWK",
    "K    KWWK",
    "     KWWK",
    "      KK"
};

void gfx_draw_cursor(int x, int y)
{
    int i, j;
    gfx_reset_clip();
    for (j = 0; j < 16; j++)
        for (i = 0; CURSOR[j][i]; i++) {
            if (CURSOR[j][i] == 'K') gfx_pixel(x + i, y + j, C_BLACK);
            else if (CURSOR[j][i] == 'W') gfx_pixel(x + i, y + j, C_WHITE);
        }
}
