/* font.c - bitmap text rendering */
#include "font.h"
#include "graphics.h"
#include "cardart.h"
#include <string.h>

int text_width(const char *s) { return (int)strlen(s) * 8; }

static void glyph16(int x, int y, unsigned char ch, uint32_t fg, int sx, int sy)
{
    int r, c, i, j;
    if (ch >= 128) ch = '?';
    if (ch >= 1 && ch <= 4) {
        int suit = ch - 1;
        uint32_t col = (suit == 1 || suit == 2) ? C_LRED : fg;
        if (sx == 1 && sy == 1) art_suit(suit, 7, x, y + 5, col, 0);
        else art_suit(suit, 7 * (sx < sy ? sx : sy), x, y + 4 * sy, col, 0);
        return;
    }
    for (r = 0; r < 16; r++) {
        unsigned char bits = font_8x16[ch][r];
        if (!bits) continue;
        for (c = 0; c < 8; c++)
            if (bits & (0x80 >> c))
                for (j = 0; j < sy; j++)
                    for (i = 0; i < sx; i++) gfx_pixel(x + c * sx + i, y + r * sy + j, fg);
    }
}

void text_draw_scaled(int x, int y, const char *s, uint32_t fg, int sx, int sy)
{
    for (; *s; s++, x += 8 * sx) glyph16(x, y, (unsigned char)*s, fg, sx, sy);
}

void text_draw(int x, int y, const char *s, uint32_t fg) { text_draw_scaled(x, y, s, fg, 1, 1); }

void text_draw_bg(int x, int y, const char *s, uint32_t fg, uint32_t bg)
{
    gfx_fill(x, y, text_width(s), 16, bg);
    text_draw(x, y, s, fg);
}

void text_draw_center(int y, const char *s, uint32_t fg)
{
    text_draw((SCREEN_W - text_width(s)) / 2, y, s, fg);
}

void text_draw_shadow(int x, int y, const char *s, uint32_t fg, uint32_t sh, int sx, int sy)
{
    text_draw_scaled(x + sx, y + sy, s, sh, sx, sy);
    text_draw_scaled(x, y, s, fg, sx, sy);
}

void glyph_small(int x, int y, unsigned char ch, uint32_t fg, int flip)
{
    int r, c;
    if (ch >= 128) ch = '?';
    for (r = 0; r < 8; r++) {
        unsigned char bits = font_8x8[ch][r];
        for (c = 0; c < 8; c++)
            if (bits & (0x80 >> c)) {
                if (flip) gfx_pixel(x + 7 - c, y + 7 - r, fg);
                else gfx_pixel(x + c, y + r, fg);
            }
    }
}

void text_draw_small(int x, int y, const char *s, uint32_t fg)
{
    for (; *s; s++, x += 8) {
        unsigned char ch = (unsigned char)*s;
        if (ch >= 1 && ch <= 4) {
            int suit = ch - 1;
            art_suit(suit, 7, x, y, (suit == 1 || suit == 2) ? C_LRED : fg, 0);
        } else glyph_small(x, y, ch, fg, 0);
    }
}

/* Original block lettering: each font pixel becomes a bevelled block. */
void text_block_title(int cx, int y, const char *s, int scale, uint32_t fill, uint32_t edge, uint32_t shadow)
{
    int len = (int)strlen(s), x0 = cx - len * 8 * scale / 2, k, r, c, pass;
    for (pass = 0; pass < 2; pass++) {
        for (k = 0; k < len; k++) {
            unsigned char ch = (unsigned char)s[k];
            for (r = 1; r < 14; r++) {
                unsigned char bits = font_8x16[ch & 127][r];
                for (c = 0; c < 8; c++) {
                    int bx = x0 + (k * 8 + c) * scale, by = y + (r - 1) * scale;
                    if (!(bits & (0x80 >> c))) continue;
                    if (pass == 0) {
                        gfx_fill(bx + 3, by + 3, scale, scale, shadow);
                    } else {
                        gfx_fill(bx, by, scale, scale, fill);
                        gfx_hline(bx, by + scale - 1, scale, edge);
                        gfx_vline(bx + scale - 1, by, scale, edge);
                    }
                }
            }
        }
    }
}

int text_wrap(const char *s, int width, char lines[][96], int max_lines)
{
    int n = 0, len;
    if (width > 95) width = 95;
    while (*s && n < max_lines) {
        const char *nl = strchr(s, '\n');
        int seg = nl ? (int)(nl - s) : (int)strlen(s);
        if (seg <= width) {
            memcpy(lines[n], s, (size_t)seg);
            lines[n][seg] = 0;
            n++;
            s += seg + (nl ? 1 : 0);
            continue;
        }
        len = width;
        while (len > 0 && s[len] != ' ') len--;
        if (len == 0) len = width;
        memcpy(lines[n], s, (size_t)len);
        lines[n][len] = 0;
        n++;
        s += len;
        while (*s == ' ') s++;
    }
    return n;
}
