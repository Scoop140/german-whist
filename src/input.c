/* input.c - event translation and hotspots */
#include "input.h"
#include "graphics.h"
#include <string.h>

#define MAX_HOT 160

typedef struct { int x, y, w, h, id; } Hot;

static Hot g_hot[MAX_HOT], g_prev[MAX_HOT];
static int g_nhot = 0, g_nprev = 0;
static int g_mx = -100, g_my = -100;

void input_set_mouse(int x, int y) { g_mx = x; g_my = y; }
int mouse_x(void) { return g_mx; }
int mouse_y(void) { return g_my; }

void ui_begin(void)
{
    memcpy(g_prev, g_hot, sizeof(Hot) * (size_t)g_nhot);
    g_nprev = g_nhot;
    g_nhot = 0;
}

void ui_hot(int x, int y, int w, int h, int id)
{
    if (g_nhot >= MAX_HOT) return;
    g_hot[g_nhot].x = x; g_hot[g_nhot].y = y; g_hot[g_nhot].w = w; g_hot[g_nhot].h = h; g_hot[g_nhot].id = id;
    g_nhot++;
}

/* later registrations are on top, so search backwards */
static int hit_list(const Hot *list, int n, int x, int y)
{
    int i;
    for (i = n - 1; i >= 0; i--)
        if (x >= list[i].x && y >= list[i].y && x < list[i].x + list[i].w && y < list[i].y + list[i].h)
            return list[i].id;
    return -1;
}

int ui_hit(int x, int y)
{
    /* events are handled before the next draw: use the most recent frame */
    return g_nhot ? hit_list(g_hot, g_nhot, x, y) : hit_list(g_prev, g_nprev, x, y);
}

int ui_hover(void) { return ui_hit(g_mx, g_my); }

int key_digit(int key)
{
    if (key >= SDLK_1 && key <= SDLK_9) return key - SDLK_1 + 1;
    if (key >= SDLK_KP_1 && key <= SDLK_KP_9) return key - SDLK_KP_1 + 1;
    return 0;
}

int input_translate(const SDL_Event *e, InputEvent *o)
{
    memset(o, 0, sizeof(*o));
    switch (e->type) {
    case SDL_KEYDOWN:
        o->type = EV_KEY;
        o->key = e->key.keysym.sym;
        o->mod = e->key.keysym.mod;
        if (o->key == SDLK_KP_ENTER) o->key = SDLK_RETURN;
        return 1;
    case SDL_MOUSEMOTION:
        g_mx = e->motion.x; g_my = e->motion.y;
        return 0;
    case SDL_MOUSEBUTTONDOWN:
        g_mx = e->button.x; g_my = e->button.y;
        if (g_mx < 0 || g_my < 0 || g_mx >= SCREEN_W || g_my >= SCREEN_H) return 0; /* letterbox */
        o->type = e->button.button == SDL_BUTTON_RIGHT ? EV_RCLICK : EV_CLICK;
        if (e->button.button != SDL_BUTTON_LEFT && e->button.button != SDL_BUTTON_RIGHT) return 0;
        o->x = g_mx; o->y = g_my;
        return 1;
    case SDL_MOUSEWHEEL:
        o->type = EV_WHEEL;
        o->wheel = e->wheel.y;
        o->x = g_mx; o->y = g_my;
        return 1;
    case SDL_TEXTINPUT:
        o->type = EV_TEXT;
        memcpy(o->text, e->text.text, sizeof(o->text) - 1);
        o->text[sizeof(o->text) - 1] = 0;
        return 1;
    default:
        return 0;
    }
}
