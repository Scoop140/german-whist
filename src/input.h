/* input.h - input events and clickable hotspots */
#ifndef GW_INPUT_H
#define GW_INPUT_H

#include <SDL.h>

typedef enum { EV_NONE = 0, EV_KEY, EV_CLICK, EV_RCLICK, EV_WHEEL, EV_TEXT } EvType;

typedef struct {
    int  type;
    int  key;      /* SDL_Keycode */
    int  mod;      /* SDL_Keymod */
    int  x, y;     /* virtual 640x480 coordinates */
    int  wheel;
    char text[8];
} InputEvent;

int  input_translate(const SDL_Event *e, InputEvent *out); /* 1 if usable */
void input_set_mouse(int x, int y);
int  mouse_x(void);
int  mouse_y(void);

/* Hotspots are registered while a screen draws and tested on the next
   event, so every clickable thing on screen is exactly where it is drawn. */
void ui_begin(void);
void ui_hot(int x, int y, int w, int h, int id);
int  ui_hit(int x, int y);
int  ui_hover(void);

/* Digit key helper: returns 1..9 for '1'..'9' / keypad, else 0 */
int  key_digit(int key);

#endif
