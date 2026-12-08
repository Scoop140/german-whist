/* cardart.c - playing-card graphics, drawn from code at a fixed pixel size.
   All artwork here is original to this program. */
#include "cardart.h"
#include "graphics.h"
#include "font.h"
#include <string.h>
#include <math.h>

uint32_t art_suit_color(int suit) { return (suit == DIAMONDS || suit == HEARTS) ? 0xFFD00000u : C_BLACK; }

/* Hand-drawn 7x7 suit symbols for corner indices and text */
static const char *SUIT7[4][7] = {
    { "..XXX..", "..XXX..", "XX.X.XX", "XXXXXXX", "XX.X.XX", "...X...", "..XXX.." },
    { "...X...", "..XXX..", ".XXXXX.", "XXXXXXX", ".XXXXX.", "..XXX..", "...X..." },
    { ".XX.XX.", "XXXXXXX", "XXXXXXX", "XXXXXXX", ".XXXXX.", "..XXX..", "...X..." },
    { "...X...", "..XXX..", ".XXXXX.", "XXXXXXX", "XXXXXXX", "...X...", "..XXX.." }
};

static int in_circle(double u, double v, double cx, double cy, double r)
{
    return (u - cx) * (u - cx) + (v - cy) * (v - cy) <= r * r;
}

/* analytic shapes in the unit square */
static int suit_inside(int suit, double u, double v)
{
    double a;
    switch (suit) {
    case DIAMONDS:
        return (u > 0.5 ? u - 0.5 : 0.5 - u) / 0.40 + (v > 0.5 ? v - 0.5 : 0.5 - v) / 0.5 <= 1.0;
    case HEARTS:
        if (in_circle(u, v, 0.27, 0.30, 0.25) || in_circle(u, v, 0.73, 0.30, 0.25)) return 1;
        if (v >= 0.30 && v <= 0.97) { a = 0.48 * (0.97 - v) / 0.67; return (u > 0.5 ? u - 0.5 : 0.5 - u) <= a; }
        return 0;
    case SPADES:
        if (in_circle(u, v, 0.28, 0.58, 0.23) || in_circle(u, v, 0.72, 0.58, 0.23)) return 1;
        if (v >= 0.02 && v <= 0.60) { a = 0.48 * (v - 0.02) / 0.58; if ((u > 0.5 ? u - 0.5 : 0.5 - u) <= a) return 1; }
        if (v >= 0.62 && v <= 1.0) { a = 0.04 + 0.16 * (v - 0.62) / 0.38; return (u > 0.5 ? u - 0.5 : 0.5 - u) <= a; }
        return 0;
    default: /* clubs */
        if (in_circle(u, v, 0.50, 0.25, 0.22) || in_circle(u, v, 0.25, 0.57, 0.22) || in_circle(u, v, 0.75, 0.57, 0.22)) return 1;
        if (in_circle(u, v, 0.5, 0.52, 0.14)) return 1;
        if (v >= 0.55 && v <= 1.0) { a = 0.04 + 0.16 * (v - 0.55) / 0.45; return (u > 0.5 ? u - 0.5 : 0.5 - u) <= a; }
        return 0;
    }
}

void art_suit(int suit, int size, int x, int y, uint32_t color, int flip)
{
    int i, j;
    if (size <= 7) {
        for (j = 0; j < 7; j++)
            for (i = 0; i < 7; i++)
                if (SUIT7[suit][flip ? 6 - j : j][i] == 'X') gfx_pixel(x + i, y + j, color);
        return;
    }
    for (j = 0; j < size; j++)
        for (i = 0; i < size; i++) {
            double u = (i + 0.5) / size, v = (j + 0.5) / size;
            if (flip) v = 1.0 - v;
            if (suit_inside(suit, u, v)) gfx_pixel(x + i, y + j, color);
        }
}

/* ---- court figures: 32 x 27 top halves, rotated for the lower half ----
   K black, Y gold, W white, S skin, C main colour, A second colour,
   N brown, R red, B blue, G grey; anything else is transparent. */
static const char *KING[27] = {
    "            Y   Y   Y",
    "           YYY YYY YYY",
    "           YYYYYYYYYYY",
    "           YRYYYBYYYRY",
    "           YYYYYYYYYYY",
    "          KSSSSSSSSSSSK",
    "          KSKKKSSSKKKSK",
    "          KSWKSSSSSWKSK",
    "          KSSSSSKSSSSSK",
    "          KSSSSSKKSSSSK",
    "          KNSSSSSSSSSNK",
    "          KNNNKRRRKNNNK",
    "          KNNNNNNNNNNNK",
    "           KNNNNNNNNNK",
    "            KNNNNNNNK",
    "      CCCCCCKNNNNNKCCCCCC",
    "     CCAACCWWKNNNKWWCCAACC",
    "    CCAAACCWKWWKWWKWCCAAACC",
    "    CAAAACCWWWWWWWWWCCAAAAC",
    "   CCAAACCCYYYYYYYYYCCCAAACC",
    "   CAAAACCCCYKYYYKYCCCCAAAAC",
    "   CCAAACCCYYYYYYYYYCCCAAACC",
    "   CAAAACCCCCCYYYCCCCCCAAAAC",
    "  YCCAAACCCCCCYKYCCCCCCAAACCY",
    "  YYCAAACCCCCCYYYCCCCCCAAACYY",
    "  YKCCAACCCCCCYKYCCCCCCAACCKY",
    "  YYCAAACCCCCCYYYCCCCCCAAACYY"
};
static const char *QUEEN[27] = {
    "             Y  Y  Y",
    "            YYYYYYYYY",
    "            YRYYBYYRY",
    "          NNYYYYYYYYYNN",
    "         NNKSSSSSSSSSKNN",
    "        NNNKSKKSSSKKSKNNN",
    "        NNNKSWKSSSWKSKNNN",
    "        NNNKSSSSKSSSSKNNN",
    "        NNNKSSSSKSSSSKNNN",
    "        NNNKSSSRRRSSSKNNN",
    "        NNNNKSSSSSSSKNNNN",
    "        NNNNNKSSSSSKNNNNN",
    "        NNNNNNKSSSKNNNNNN",
    "       NNNNNCCKSSSKCCNNNNN",
    "      NNNCCCWWSSSSSWWCCCNNN",
    "     CCCCCWWKWSSSSWKWWCCCCC",
    "    CCAACCWWWWWWWWWWWCCAACC",
    "   CCAAAACCCYYYYYYYCCCAAAACC",
    "   CAAAAACCCCYYRYYCCCCAAAAAC",
    "   CCAAAACCCCYRRRYCCCCAAAACC",
    "   CAAAAACCCCYYRYYCCCCAAAAAC",
    "   CCAAAACCCCCYGYCCCCCAAAACC",
    "   CAAAAACCCCCCGCCCCCCAAAAAC",
    "   CCAAAACCCCCCGCCCCCCAAAACC",
    "   CAAAAACCCCCCGCCCCCCAAAAAC",
    "   CCAAAACCCCCCCCCCCCCAAAACC",
    "   CAAAAACCCCCCCCCCCCCAAAAAC"
};
static const char *JACK[27] = {
    "           AAAAAAAAA",
    "          AAAAAAAAAAA  W",
    "         AAYAAAAAAAAA WW",
    "         YYYYYYYYYYYYYW",
    "          KSSSSSSSSSKNN",
    "          KSKKSSSKKSKNN",
    "          KSWKSSSWKSKNN",
    "          KSSSSKSSSSKNN",
    "          KSSSSKKSSSKNN",
    "          KSSSSSSSSSKN",
    "          KSSSRRRSSSK",
    "           KSSSSSSSK",
    "            KSSSSSK",
    "         CCCCKSSSKCCCC",
    "       CCCCWWWWWWWWWCCCC",
    "      CCAACWKWWKWWKWCAACC",
    "     CCAAACCWWWWWWWCCAAACC",
    "     CAAAACCCCYYYCCCCAAAAC",
    "     CCAAACCCCYKYCCCCAAACC",
    "     CAAAACCCCYYYCCCCAAAAC",
    "     CCAAACCCCYKYCCCCAAACC   G",
    "     CAAAACCCCYYYCCCCAAAAC  GGG",
    "     CCAAACCCCYKYCCCCAAACC  GGG",
    "     CAAAACCCCYYYCCCCAAAAC   N",
    "     CCAAACCCCCCCCCCCCAAACC  N",
    "     CAAAACCCCCCCCCCCCAAAAC  N",
    "     CCAAACCCCCCCCCCCCAAACC  N"
};

static uint32_t art_colour(char ch, int suit)
{
    int red = (suit == DIAMONDS || suit == HEARTS);
    switch (ch) {
    case 'K': return C_BLACK;
    case 'Y': return C_GOLD;
    case 'W': return C_WHITE;
    case 'S': return C_SKIN;
    case 'C': return red ? 0xFFC00000u : 0xFF0000AAu;
    case 'A': return red ? 0xFF0000AAu : 0xFFC00000u;
    case 'N': return C_BROWN;
    case 'R': return 0xFFD00000u;
    case 'B': return C_BLUE;
    case 'G': return C_DGRAY;
    default: return 0;
    }
}

static void draw_court(int x, int y, int rank, int suit)
{
    const char **art = rank == RANK_K ? KING : rank == RANK_Q ? QUEEN : JACK;
    int fx = x + 13, fy = y + 13, i, j;
    gfx_fill(fx + 1, fy + 1, 32, 54, C_CARDFACE);
    for (j = 0; j < 27; j++) {
        int len = (int)strlen(art[j]);
        for (i = 0; i < len && i < 32; i++) {
            uint32_t col = art_colour(art[j][i], suit);
            if (!col) continue;
            gfx_pixel(fx + 1 + i, fy + 1 + j, col);                 /* upper half */
            gfx_pixel(fx + 1 + 31 - i, fy + 1 + 53 - j, col);       /* rotated lower half */
        }
    }
    gfx_rect(fx, fy, 34, 56, C_BLACK);
    gfx_hline(fx + 1, fy + 28, 32, C_DGRAY);
    art_suit(suit, 7, fx + 2, fy + 2, art_suit_color(suit), 0);
    art_suit(suit, 7, fx + 25, fy + 47, art_suit_color(suit), 1);
}

/* pip centres for ranks 2..10 in a 3 x 7 grid: column (0,1,2), row (0..6 sixths) */
static const signed char PIPS[9][10][2] = {
    { {1, 0}, {1, 6} },
    { {1, 0}, {1, 3}, {1, 6} },
    { {0, 0}, {2, 0}, {0, 6}, {2, 6} },
    { {0, 0}, {2, 0}, {1, 3}, {0, 6}, {2, 6} },
    { {0, 0}, {2, 0}, {0, 3}, {2, 3}, {0, 6}, {2, 6} },
    { {0, 0}, {2, 0}, {1, 1}, {0, 3}, {2, 3}, {0, 6}, {2, 6} },
    { {0, 0}, {2, 0}, {1, 1}, {0, 3}, {2, 3}, {1, 5}, {0, 6}, {2, 6} },
    { {0, 0}, {2, 0}, {0, 2}, {2, 2}, {1, 3}, {0, 4}, {2, 4}, {0, 6}, {2, 6} },
    { {0, 0}, {2, 0}, {1, 1}, {0, 2}, {2, 2}, {0, 4}, {2, 4}, {1, 5}, {0, 6}, {2, 6} }
};

static void draw_index(int x, int y, int rank, int suit)
{
    uint32_t col = art_suit_color(suit);
    const char *rs = rank_short(rank);
    if (rank == RANK_10) {
        /* condensed "10" so the index fits the corner */
        glyph_small(x + 1, y + 3, '1', col, 0);
        glyph_small(x + 6, y + 3, '0', col, 0);
        glyph_small(x + CARD_W - 9 - 4, y + CARD_H - 11, '0', col, 1);
        glyph_small(x + CARD_W - 9 + 1, y + CARD_H - 11, '1', col, 1);
    } else {
        glyph_small(x + 3, y + 3, (unsigned char)rs[0], col, 0);
        glyph_small(x + CARD_W - 11, y + CARD_H - 11, (unsigned char)rs[0], col, 1);
    }
    art_suit(suit, 7, x + 3, y + 12, col, 0);
    art_suit(suit, 7, x + CARD_W - 10, y + CARD_H - 19, col, 1);
}

void art_card_face(int x, int y, Card c)
{
    int suit = CARD_SUIT(c), rank = CARD_RANK(c);
    uint32_t col = art_suit_color(suit);
    gfx_fill(x + 1, y + 1, CARD_W - 2, CARD_H - 2, C_CARDFACE);
    gfx_rect(x, y, CARD_W, CARD_H, C_BLACK);
    gfx_pixel(x, y, 0); /* leave corners for a slightly cut look */
    draw_index(x, y, rank, suit);

    if (rank <= RANK_10) {
        const int colx[3] = { 14, 25, 36 }, ps = 11;
        int k, n = rank + 2;
        for (k = 0; k < n; k++) {
            int cx = PIPS[rank][k][0], ry = PIPS[rank][k][1];
            int py = y + 10 + ry * 9 + (ry * 6) / 6;  /* 10..64 */
            art_suit(suit, ps, x + colx[cx], py, col, ry > 3);
        }
    } else if (rank == RANK_A) {
        if (suit == SPADES) {
            int k;
            /* ornamental double ring of alternating red and black dots */
            for (k = 0; k < 72; k++) {
                double t = k * 6.283185307179586 / 72.0;
                gfx_pixel(x + 29 + (int)(25 * cos(t)), y + 40 + (int)(29 * sin(t)), (k % 2) ? 0xFFD00000u : C_BLACK);
            }
            art_suit(SPADES, 35, x + 12, y + 22, C_BLACK, 0);
            art_suit(SPADES, 9, x + 25, y + 33, C_CARDFACE, 0);
            art_suit(SPADES, 5, x + 27, y + 35, 0xFFD00000u, 0);
        } else {
            art_suit(suit, 25, x + 17, y + 29, col, 0);
        }
    } else {
        draw_court(x, y, rank, suit);
    }
}

void art_card_back(int x, int y, int style)
{
    static const uint32_t base[4] = { 0xFFB00000u, 0xFF0000A0u, 0xFF006000u, 0xFF202020u };
    static const uint32_t line[4] = { 0xFFFF6060u, 0xFF6080FFu, 0xFF40C040u, 0xFF808080u };
    int i, j;
    if (style < 0 || style > 3) style = 0;
    gfx_fill(x + 1, y + 1, CARD_W - 2, CARD_H - 2, C_WHITE);
    gfx_rect(x, y, CARD_W, CARD_H, C_BLACK);
    for (j = 4; j < CARD_H - 4; j++)
        for (i = 4; i < CARD_W - 4; i++) {
            int a = (i + j) % 5 == 0, b = (i - j + 100) % 5 == 0;
            gfx_pixel(x + i, y + j, (a || b) ? line[style] : base[style]);
        }
    gfx_rect(x + 4, y + 4, CARD_W - 8, CARD_H - 8, base[style]);
    gfx_rect(x + 3, y + 3, CARD_W - 6, CARD_H - 6, line[style]);
}

void art_card_highlight(int x, int y, uint32_t color)
{
    gfx_rect(x - 1, y - 1, CARD_W + 2, CARD_H + 2, color);
    gfx_rect(x - 2, y - 2, CARD_W + 4, CARD_H + 4, color);
}

void art_card_mini(int x, int y, Card c)
{
    int suit = CARD_SUIT(c), rank = CARD_RANK(c);
    uint32_t col = art_suit_color(suit);
    gfx_fill(x + 1, y + 1, MINI_W - 2, MINI_H - 2, C_CARDFACE);
    gfx_rect(x, y, MINI_W, MINI_H, C_BLACK);
    if (rank == RANK_10) {
        glyph_small(x + 3, y + 3, '1', col, 0);
        glyph_small(x + 9, y + 3, '0', col, 0);
    } else glyph_small(x + 3, y + 3, (unsigned char)rank_short(rank)[0], col, 0);
    art_suit(suit, 11, x + 12, y + 18, col, 0);
}

void art_card_mini_back(int x, int y, int style)
{
    static const uint32_t base[4] = { 0xFFB00000u, 0xFF0000A0u, 0xFF006000u, 0xFF202020u };
    static const uint32_t line[4] = { 0xFFFF6060u, 0xFF6080FFu, 0xFF40C040u, 0xFF808080u };
    int i, j;
    gfx_fill(x + 1, y + 1, MINI_W - 2, MINI_H - 2, C_WHITE);
    gfx_rect(x, y, MINI_W, MINI_H, C_BLACK);
    for (j = 3; j < MINI_H - 3; j++)
        for (i = 3; i < MINI_W - 3; i++)
            gfx_pixel(x + i, y + j, ((i + j) % 4 == 0 || (i - j + 100) % 4 == 0) ? line[style & 3] : base[style & 3]);
}

void art_card_empty(int x, int y, uint32_t color)
{
    int i;
    for (i = 0; i < CARD_W; i += 2) { gfx_pixel(x + i, y, color); gfx_pixel(x + i, y + CARD_H - 1, color); }
    for (i = 0; i < CARD_H; i += 2) { gfx_pixel(x, y + i, color); gfx_pixel(x + CARD_W - 1, y + i, color); }
}
