/* main.c - German Whist 1.0: program entry, main loop, screen stack */
#include <SDL.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app.h"
#include "graphics.h"
#include "font.h"
#include "cardart.h"
#include "sound.h"
#include "savegame.h"

static SDL_Window *g_win;
static SDL_Renderer *g_ren;
static SDL_Texture *g_tex;
static App g_app;

static const Screen *SCREENS[SCR_COUNT] = {
    &SCREEN_TITLE, &SCREEN_PLAY, &SCREEN_CONFIG, &SCREEN_HELP, &SCREEN_HISTORY, &SCREEN_STATS,
    &SCREEN_ABOUT, &SCREEN_TUTORIAL, &SCREEN_SLOTS, &SCREEN_RESULTS, &SCREEN_MATCHEND, &SCREEN_REVIEW,
    &SCREEN_CARDHIST, &SCREEN_GAMEMENU, &SCREEN_DIALOG, &SCREEN_PHASE, &SCREEN_CUT
};

/* ---------------- screen stack ---------------- */

int app_top(const App *app) { return app->depth > 0 ? app->stack[app->depth - 1] : SCR_TITLE; }

void app_push(App *app, int id)
{
    if (app->depth >= 10) app->depth = 9;
    app->stack[app->depth++] = id;
    if (SCREENS[id]->enter) SCREENS[id]->enter(app);
}

void app_pop(App *app)
{
    if (app->depth > 1) app->depth--;
}

void app_goto(App *app, int id)
{
    app->depth = 0;
    app_push(app, id);
}

static void draw_level(App *app, int level)
{
    int id = app->stack[level];
    if (SCREENS[id]->overlay && level > 0) draw_level(app, level - 1);
    SCREENS[id]->draw(app);
}

void app_draw_below(App *app)
{
    if (app->depth >= 2) draw_level(app, app->depth - 2);
}

uint32_t app_bg(const App *app)
{
    switch (app->cfg.background) {
    case BG_GREEN: return C_FELT;
    case BG_BLACK: return C_BLACK;
    case BG_BURGUNDY: return C_BURGUNDY;
    default: return C_NAVY;
    }
}

void app_set_status(App *app, const char *msg)
{
    snprintf(app->status, sizeof app->status, "%s", msg);
    app->status_until = app->now + 2500;
}

void app_save_config(App *app)
{
    char path[600];
    data_path(path, sizeof path, "CONFIG.INI");
    if (!data_dir()[0] || !config_save(&app->cfg, path))
        app_set_status(app, "UNABLE TO SAVE THE CONFIGURATION FILE.");
}

void app_save_stats(App *app)
{
    char path[600];
    data_path(path, sizeof path, "STATS.DAT");
    if (!data_dir()[0] || !stats_save(&app->stats, path))
        app_set_status(app, "UNABLE TO SAVE PLAYER STATISTICS.");
}

void app_apply_display(App *app)
{
    if (!g_win) return;
    if (app->cfg.fullscreen) {
        SDL_SetWindowFullscreen(g_win, SDL_WINDOW_FULLSCREEN_DESKTOP);
    } else {
        SDL_DisplayMode dm;
        int s = app->cfg.window_scale, w, h;
        SDL_SetWindowFullscreen(g_win, 0);
        if (SDL_GetDesktopDisplayMode(SDL_GetWindowDisplayIndex(g_win), &dm) == 0)
            while (s > 1 && (640 * s > dm.w || 480 * s > dm.h - 60)) s--;
        w = 640 * s; h = 480 * s;
        SDL_SetWindowSize(g_win, w, h);
        SDL_SetWindowPosition(g_win, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
    SDL_RenderSetIntegerScale(g_ren, app->cfg.integer_scale ? SDL_TRUE : SDL_FALSE);
    SDL_ShowCursor(SDL_DISABLE);
}

void app_apply_sound(App *app)
{
    SoundSettings s;
    s.enabled = app->cfg.sound_on;
    s.volume = app->cfg.volume;
    s.square = app->cfg.pc_speaker;
    s.card_sounds = app->cfg.card_sounds;
    s.menu_sounds = app->cfg.menu_sounds;
    s.fanfares = app->cfg.fanfares;
    sound_settings(&s);
}

static void quit_answer(App *app, int yes)
{
    if (!yes) return;
    if (app->sess_live && app->sess.hand_active && !app->tutorial_game) {
        if (app->cfg.autosave) {
            char path[600];
            save_slot_path(SAVE_AUTOSLOT, path, sizeof path);
            if (!save_session(&app->sess, path)) play_abandon_if_needed(app);
        } else play_abandon_if_needed(app);
    }
    app->quit = 1;
}

void app_request_quit(App *app)
{
    if (app->sess_live && app->sess.hand_active && !app->tutorial_game)
        dialog_open(app, "EXIT TO WINDOWS",
                    app->cfg.autosave ? "A HAND IS IN PROGRESS. IT WILL BE SAVED IN THE AUTOMATIC SAVE SLOT. EXIT TO WINDOWS?"
                                      : "A HAND IS IN PROGRESS AND AUTOMATIC SAVING IS OFF. THE HAND WILL BE ABANDONED. EXIT TO WINDOWS?",
                    quit_answer, 1);
    else
        app->quit = 1;
}

/* ---------------- shared UI helpers ---------------- */

void ui_window(int x, int y, int w, int h, const char *title, uint32_t face)
{
    gfx_shade(x + 8, y + 8, w, h);
    gfx_fill(x, y, w, h, face);
    gfx_frame_double(x + 2, y + 2, w - 4, h - 4, C_WHITE);
    if (title && title[0]) {
        int tw = text_width(title) + 16;
        gfx_fill(x + (w - tw) / 2, y + 1, tw, 16, face);
        text_draw(x + (w - tw) / 2 + 8, y + 1, title, C_YELLOW);
    }
}

int ui_menu_list(int x, int y, const char **items, int n, int sel, int disabled_mask, int base_id, int width)
{
    int i;
    for (i = 0; i < n; i++) {
        char num[16];
        int dis = (disabled_mask >> i) & 1, yy = y + i * 20;
        snprintf(num, sizeof num, "%d.", i + 1);
        if (i == sel && !dis) {
            gfx_fill(x - 6, yy - 2, width + 12, 20, C_LGRAY);
            text_draw(x, yy, num, C_BLUE);
            text_draw(x + 32, yy, items[i], C_BLACK);
        } else {
            text_draw(x, yy, num, dis ? C_DGRAY : C_YELLOW);
            text_draw(x + 32, yy, items[i], dis ? C_DGRAY : C_WHITE);
        }
        if (!dis) ui_hot(x - 6, yy - 2, width + 12, 20, base_id + i);
    }
    return n;
}

void ui_command_bar(const char **items, int n, int base_id, int y)
{
    int i, x = 4;
    gfx_fill(0, y, SCREEN_W, 16, C_LGRAY);
    for (i = 0; i < n; i++) {
        const char *s = items[i], *sp = strchr(s, ' ');
        int klen = sp ? (int)(sp - s) : 0, w = text_width(s);
        char key[8];
        int hover = ui_hover() == base_id + i;
        if (hover) gfx_fill(x - 3, y, w + 6, 16, C_CYAN);
        snprintf(key, sizeof key, "%.*s", klen, s);
        text_draw(x, y, s, C_BLACK);
        text_draw(x, y, key, C_RED);
        ui_hot(x - 3, y, w + 6, 16, base_id + i);
        x += w + 6;
        if (i < n - 1) { gfx_vline(x, y + 2, 12, C_DGRAY); x += 6; }
    }
}

void ui_title_bar(App *app, const char *title)
{
    (void)app;
    gfx_fill(0, 0, SCREEN_W, 18, C_BLUE);
    gfx_hline(0, 18, SCREEN_W, C_LGRAY);
    text_draw((SCREEN_W - text_width(title)) / 2, 1, title, C_YELLOW);
}

void ui_footer(const char *text)
{
    gfx_fill(0, SCREEN_H - 16, SCREEN_W, 16, C_LGRAY);
    text_draw(8, SCREEN_H - 16, text, C_BLACK);
}

/* ---------------- dialog ---------------- */

static struct {
    char title[40];
    char text[300];
    DialogFn fn;
    int yes_no;
    int sel;
} g_dlg;

void dialog_open(App *app, const char *title, const char *text, DialogFn fn, int yes_no)
{
    snprintf(g_dlg.title, sizeof g_dlg.title, "%s", title);
    snprintf(g_dlg.text, sizeof g_dlg.text, "%s", text);
    g_dlg.fn = fn;
    g_dlg.yes_no = yes_no;
    g_dlg.sel = 1;
    app_push(app, SCR_DIALOG);
}

static void dlg_answer(App *app, int yes)
{
    DialogFn fn = g_dlg.fn;
    app_pop(app);
    if (fn) fn(app, yes);
}

static void dlg_event(App *app, const InputEvent *ev)
{
    if (ev->type == EV_KEY) {
        switch (ev->key) {
        case SDLK_y: if (g_dlg.yes_no) dlg_answer(app, 1); break;
        case SDLK_n: case SDLK_ESCAPE: dlg_answer(app, 0); break;
        case SDLK_LEFT: case SDLK_RIGHT: case SDLK_TAB: g_dlg.sel = !g_dlg.sel; sound_play(SND_MENU); break;
        case SDLK_RETURN: case SDLK_SPACE: dlg_answer(app, g_dlg.yes_no ? g_dlg.sel : 1); break;
        default: break;
        }
    } else if (ev->type == EV_CLICK) {
        int id = ui_hit(ev->x, ev->y);
        if (id == 1) dlg_answer(app, 1);
        else if (id == 2) dlg_answer(app, 0);
    } else if (ev->type == EV_RCLICK) {
        dlg_answer(app, 0);
    }
}

static void dlg_draw(App *app)
{
    char lines[8][96];
    int n = text_wrap(g_dlg.text, 52, lines, 8), i, w = 460, h = 90 + n * 16, x = (SCREEN_W - w) / 2, y = (SCREEN_H - h) / 2;
    (void)app;
    ui_window(x, y, w, h, g_dlg.title, C_RED);
    for (i = 0; i < n; i++) text_draw(x + (w - text_width(lines[i])) / 2, y + 24 + i * 16, lines[i], C_WHITE);
    if (g_dlg.yes_no) {
        int bx = x + w / 2 - 110, by = y + h - 36;
        gfx_fill(bx, by, 90, 20, g_dlg.sel ? C_LGRAY : C_DKRED);
        text_draw(bx + 21, by + 2, "Y. YES", g_dlg.sel ? C_BLACK : C_WHITE);
        ui_hot(bx, by, 90, 20, 1);
        bx += 130;
        gfx_fill(bx, by, 90, 20, !g_dlg.sel ? C_LGRAY : C_DKRED);
        text_draw(bx + 25, by + 2, "N. NO", !g_dlg.sel ? C_BLACK : C_WHITE);
        ui_hot(bx, by, 90, 20, 2);
    } else {
        int bx = x + w / 2 - 45, by = y + h - 36;
        gfx_fill(bx, by, 90, 20, C_LGRAY);
        text_draw(bx + 33, by + 2, "OK", C_BLACK);
        ui_hot(bx, by, 90, 20, 1);
    }
}

const Screen SCREEN_DIALOG = { NULL, dlg_event, NULL, dlg_draw, 1 };

/* ---------------- window icon (original pixel art) ---------------- */

static void set_icon(void)
{
    static const char *ICON[32] = {
        "                                ",
        "   KKKKKKKKKKKKKKKKKKKKKKKKK    ",
        "   KWWWWWWWWWWWWWWWWWWWWWWWK    ",
        "   KWKKWWWWWWWWWWWWWWWWWWWWKS   ",
        "   KWKWKWWWWWWWWWWWWWWWWWWWKS   ",
        "   KWKKWWWWWWWWWWWWWWWWWWWWKS   ",
        "   KWWWWWWWWWWWKWWWWWWWWWWWKS   ",
        "   KWWWWWWWWWWKKKWWWWWWWWWWKS   ",
        "   KWWWWWWWWWKKKKKWWWWWWWWWKS   ",
        "   KWWWWWWWWKKKKKKKWWWWWWWWKS   ",
        "   KWWWWWWWKKKKKKKKKWWWWWWWKS   ",
        "   KWWWWWWKKKKKKKKKKKWWWWWWKS   ",
        "   KWWWWWKKKKKKKKKKKKKWWWWWKS   ",
        "   KWWWWKKKKKKKKKKKKKKKWWWWKS   ",
        "   KWWWWKKKKKKKKKKKKKKKWWWWKS   ",
        "   KWWWWKKKKKKKKKKKKKKKWWWWKS   ",
        "   KWWWWWKKKKKWKWKKKKKWWWWWKS   ",
        "   KWWWWWWKKKWWKWWKKKWWWWWWKS   ",
        "   KWWWWWWWWWWWKWWWWWWWWWWWKS   ",
        "   KWWWWWWWWWWKKKWWWWWWWWWWKS   ",
        "   KWWWWWWWWWKKKKKWWWWWWWWWKS   ",
        "   KWWWWWWWWWWWWWWWWWWWWWWWKS   ",
        "   KWWWWWWWWWWWWWWWWWWWWWWWKS   ",
        "   KWWWWWWWWWWWWWWWWWWWWWWWKS   ",
        "   KWWWWWWWWWWWWWWWWWWWWRRRKS   ",
        "   KWWWWWWWWWWWWWWWWWWWWRWRKS   ",
        "   KWWWWWWWWWWWWWWWWWWWWRRRKS   ",
        "   KWWWWWWWWWWWWWWWWWWWWWWWKS   ",
        "   KKKKKKKKKKKKKKKKKKKKKKKKKS   ",
        "    SSSSSSSSSSSSSSSSSSSSSSSSS   ",
        "                                ",
        "                                "
    };
    static Uint32 px[32 * 32];
    SDL_Surface *s;
    int x, y;
    for (y = 0; y < 32; y++)
        for (x = 0; x < 32; x++) {
            char c = ICON[y][x];
            px[y * 32 + x] = c == 'K' ? 0xFF000000u : c == 'W' ? 0xFFFFFFFFu : c == 'R' ? 0xFFD00000u :
                             c == 'S' ? 0x80000000u : 0x00000000u;
        }
    s = SDL_CreateRGBSurfaceFrom(px, 32, 32, 32, 32 * 4, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000);
    if (s) { SDL_SetWindowIcon(g_win, s); SDL_FreeSurface(s); }
}

/* ---------------- developer test script ----------------
   --script "TOKENS" injects input after start-up so rendering can be checked
   without a person at the keyboard.  Tokens are separated by spaces:
   a single character (key), F1..F12, RET, ESC, SPC, LEFT, RIGHT, UP, DOWN,
   TAB, WAIT, or C:x,y for a mouse click at virtual coordinates. */
static const char *g_script = NULL;
static uint32_t g_script_next = 0;

static void script_step(uint32_t now)
{
    char tok[32];
    int n = 0;
    SDL_Event e;
    if (!g_script || !*g_script || now < g_script_next) return;
    while (*g_script == ' ') g_script++;
    while (*g_script && *g_script != ' ' && n < 31) tok[n++] = *g_script++;
    tok[n] = 0;
    g_script_next = now + 450;
    if (!n || strcmp(tok, "WAIT") == 0) return;
    memset(&e, 0, sizeof e);
    if (tok[0] == 'C' && tok[1] == ':') {
        int x = 0, y = 0;
        sscanf(tok + 2, "%d,%d", &x, &y);
        e.type = SDL_MOUSEBUTTONDOWN;
        e.button.button = SDL_BUTTON_LEFT;
        e.button.x = x; e.button.y = y;
        SDL_PushEvent(&e);
        return;
    }
    e.type = SDL_KEYDOWN;
    if (n == 1) e.key.keysym.sym = (SDL_Keycode)(tok[0] >= 'A' && tok[0] <= 'Z' ? tok[0] + 32 : tok[0]);
    else if (tok[0] == 'F' && tok[1] >= '1' && tok[1] <= '9') e.key.keysym.sym = SDLK_F1 + atoi(tok + 1) - 1;
    else if (!strcmp(tok, "RET")) e.key.keysym.sym = SDLK_RETURN;
    else if (!strcmp(tok, "ESC")) e.key.keysym.sym = SDLK_ESCAPE;
    else if (!strcmp(tok, "SPC")) e.key.keysym.sym = SDLK_SPACE;
    else if (!strcmp(tok, "LEFT")) e.key.keysym.sym = SDLK_LEFT;
    else if (!strcmp(tok, "RIGHT")) e.key.keysym.sym = SDLK_RIGHT;
    else if (!strcmp(tok, "UP")) e.key.keysym.sym = SDLK_UP;
    else if (!strcmp(tok, "DOWN")) e.key.keysym.sym = SDLK_DOWN;
    else if (!strcmp(tok, "TAB")) e.key.keysym.sym = SDLK_TAB;
    else return;
    SDL_PushEvent(&e);
}

/* ---------------- main ---------------- */

static void present(void)
{
    SDL_UpdateTexture(g_tex, NULL, gfx_fb(), SCREEN_W * 4);
    SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255);
    SDL_RenderClear(g_ren);
    SDL_RenderCopy(g_ren, g_tex, NULL, NULL);
    SDL_RenderPresent(g_ren);
}

static void global_key(App *app, const InputEvent *ev, int *consumed)
{
    *consumed = 0;
    if (ev->type != EV_KEY) return;
    if (ev->key == SDLK_RETURN && (ev->mod & KMOD_ALT)) {
        app->cfg.fullscreen = !app->cfg.fullscreen;
        app_apply_display(app);
        app_save_config(app);
        *consumed = 1;
    } else if (ev->key == SDLK_F9) {
        app->cfg.sound_on = !app->cfg.sound_on;
        app_apply_sound(app);
        app_save_config(app);
        app_set_status(app, app->cfg.sound_on ? "SOUND ON." : "SOUND OFF.");
        sound_play(SND_MENU);
        *consumed = 1;
    } else if (ev->key == SDLK_F4 && (ev->mod & KMOD_ALT)) {
        app_request_quit(app);
        *consumed = 1;
    }
}

int main(int argc, char *argv[])
{
    App *app = &g_app;
    char path[600];
    int screenshot_mode = 0;
    const char *shot_path = NULL;
    uint32_t shot_at = 0;
    int i;

    for (i = 1; i < argc; i++) {
        /* --screenshot FILE MS : developer aid used to verify rendering */
        if (strcmp(argv[i], "--screenshot") == 0 && i + 2 < argc) {
            screenshot_mode = 1; shot_path = argv[i + 1]; shot_at = (uint32_t)atoi(argv[i + 2]); i += 2;
        } else if (strcmp(argv[i], "--script") == 0 && i + 1 < argc) {
            g_script = argv[++i];
        } else if (strcmp(argv[i], "--datadir") == 0 && i + 1 < argc) {
            set_data_dir_override(argv[++i]);
        }
    }

    memset(app, 0, sizeof(*app));
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "German Whist", SDL_GetError(), NULL);
        return 1;
    }

    data_path(path, sizeof path, "CONFIG.INI");
    if (!config_load(&app->cfg, path)) config_defaults(&app->cfg);
    data_path(path, sizeof path, "STATS.DAT");
    stats_load(&app->stats, path);

    g_win = SDL_CreateWindow("German Whist 1.0", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                             640 * 2, 480 * 2, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!g_win) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "German Whist", SDL_GetError(), NULL);
        return 1;
    }
    SDL_SetWindowMinimumSize(g_win, 320, 240);
    SDL_StopTextInput();   /* enabled only while a name is being typed */
    set_icon();
    g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!g_ren) g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_SOFTWARE);
    if (!g_ren) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "German Whist", SDL_GetError(), g_win);
        return 1;
    }
    SDL_RenderSetLogicalSize(g_ren, SCREEN_W, SCREEN_H);   /* 4:3 with letterboxing */
    g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);
    app_apply_display(app);

    sound_init();             /* the game runs silently if no audio device */
    app_apply_sound(app);

    app->now = SDL_GetTicks();
    app_goto(app, SCR_TITLE);
    if (!data_dir()[0]) app_set_status(app, "NOTE: SETTINGS AND SAVED GAMES CANNOT BE STORED ON THIS COMPUTER.");

    while (!app->quit) {
        SDL_Event e;
        InputEvent ev;
        int top;
        app->now = SDL_GetTicks();
        script_step(app->now);
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) { app_request_quit(app); continue; }
            if (e.type == SDL_WINDOWEVENT) {
                if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) app->paused = 1;
                if (e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) app->paused = 0;
                continue;
            }
            if (input_translate(&e, &ev)) {
                int consumed;
                global_key(app, &ev, &consumed);
                if (!consumed) {
                    top = app_top(app);
                    if (SCREENS[top]->event) SCREENS[top]->event(app, &ev);
                }
            }
        }
        top = app_top(app);
        if (SCREENS[top]->update) SCREENS[top]->update(app);
        ui_begin();
        draw_level(app, app->depth - 1);
        if (app->status[0] && app->now < app->status_until) {
            int w = text_width(app->status) + 16;
            gfx_fill((SCREEN_W - w) / 2, 440, w, 18, C_RED);
            text_draw((SCREEN_W - w) / 2 + 8, 441, app->status, C_WHITE);
        }
        if (app->cfg.show_cursor) {
            int mx = mouse_x(), my = mouse_y();
            if (mx >= 0 && my >= 0 && mx < SCREEN_W && my < SCREEN_H) gfx_draw_cursor(mx, my);
        }
        present();
        if (screenshot_mode && SDL_GetTicks() >= shot_at) {
            SDL_Surface *s = SDL_CreateRGBSurfaceFrom(gfx_fb(), SCREEN_W, SCREEN_H, 32, SCREEN_W * 4,
                                                      0x00FF0000, 0x0000FF00, 0x000000FF, 0);
            if (s) { SDL_SaveBMP(s, shot_path); SDL_FreeSurface(s); }
            break;
        }
        SDL_Delay(app->paused ? 30 : 8);
    }

    play_shutdown();
    sound_shutdown();
    SDL_DestroyTexture(g_tex);
    SDL_DestroyRenderer(g_ren);
    SDL_DestroyWindow(g_win);
    SDL_Quit();
    return 0;
}
