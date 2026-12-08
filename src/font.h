/* font.h - embedded bitmap fonts (VGA 8x16 and 8x8) and text drawing.
   Characters 1..4 in a string draw the club, diamond, heart and spade
   symbols (red suits in red, black suits in the text colour). */
#ifndef GW_FONT_H
#define GW_FONT_H

#include <stdint.h>

extern const unsigned char font_8x16[128][16];
extern const unsigned char font_8x8[128][8];

#define SYM_CLUB    "\x01"
#define SYM_DIAMOND "\x02"
#define SYM_HEART   "\x03"
#define SYM_SPADE   "\x04"

int  text_width(const char *s);
void text_draw(int x, int y, const char *s, uint32_t fg);
void text_draw_bg(int x, int y, const char *s, uint32_t fg, uint32_t bg);
void text_draw_center(int y, const char *s, uint32_t fg);
void text_draw_small(int x, int y, const char *s, uint32_t fg);
void text_draw_scaled(int x, int y, const char *s, uint32_t fg, int sx, int sy);
void text_draw_shadow(int x, int y, const char *s, uint32_t fg, uint32_t sh, int sx, int sy);
void glyph_small(int x, int y, unsigned char ch, uint32_t fg, int flip);
void text_block_title(int cx, int y, const char *s, int scale, uint32_t fill, uint32_t edge, uint32_t shadow);
/* word-wrap into width (chars); returns number of lines written */
int  text_wrap(const char *s, int width, char lines[][96], int max_lines);

#endif
