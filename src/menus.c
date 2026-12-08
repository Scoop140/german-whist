/* menus.c - title screen, configuration, statistics, about, save slots,
   and the in-game menu */
#include "menus.h"
#include "graphics.h"
#include "font.h"
#include "cardart.h"
#include "sound.h"
#include "savegame.h"
#include "scoring.h"
#include "ai.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

/* =================================================================== */
/* TITLE SCREEN                                                        */
/* =================================================================== */

static const char *MAIN_ITEMS[9] = {
    "PLAY GERMAN WHIST", "RESUME SAVED GAME", "CONFIGURE GERMAN WHIST", "LEARN TO PLAY",
    "RULES OF GERMAN WHIST", "HISTORY OF GERMAN WHIST", "PLAYER STATISTICS",
    "ABOUT GERMAN WHIST", "EXIT TO WINDOWS"
};
static int g_title_sel = 0;
static int g_have_save = 0;
static uint32_t g_save_checked = 0;

int any_saved_game(void)
{
    int i;
    for (i = 0; i <= SAVE_SLOTS; i++) {
        char path[600];
        SaveInfo si;
        save_slot_path(i, path, sizeof path);
        if (save_peek(path, &si) == 1) return 1;
    }
    return 0;
}

void title_draw_cards_decoration(void)
{
    static const Card left[5] = { 51, 37, 10, 22, 0xFE };
    static const Card right[5] = { 0xFE, 38, 24, 9, 25 };
    int i;
    for (i = 0; i < 5; i++) {
        int x = 22 + i * 10, y = 150 + i * 26;
        if (left[i] == 0xFE) art_card_back(x, y, BACK_RED); else art_card_face(x, y, left[i]);
    }
    for (i = 0; i < 5; i++) {
        int x = 558 - i * 10, y = 150 + i * 26;
        if (right[i] == 0xFE) art_card_back(x, y, BACK_RED); else art_card_face(x, y, right[i]);
    }
}

static void new_game_answer(App *app, int yes)
{
    if (!yes) return;
    play_abandon_if_needed(app);
    play_new_match(app);
}

static void title_select(App *app, int i)
{
    sound_play(SND_SELECT);
    switch (i) {
    case 0:
        if (app->sess_live && app->sess.hand_active && app->unsaved_progress && app->cfg.confirm_new && !app->tutorial_game)
            dialog_open(app, "NEW GAME", "THE GAME IN PROGRESS HAS NOT BEEN SAVED AND WILL BE ABANDONED. START A NEW GAME?", new_game_answer, 1);
        else new_game_answer(app, 1);
        break;
    case 1:
        if (g_have_save) slots_open(app, 0);
        else app_set_status(app, "NO SAVED GAME IS AVAILABLE.");
        break;
    case 2: app_push(app, SCR_CONFIG); break;
    case 3: app_push(app, SCR_TUTORIAL); break;
    case 4: help_open_section(app, 0); break;
    case 5: app_push(app, SCR_HISTORY); break;
    case 6: app_push(app, SCR_STATS); break;
    case 7: app_push(app, SCR_ABOUT); break;
    case 8: app_request_quit(app); break;
    }
}

static void title_enter(App *app) { (void)app; g_save_checked = 0; }

static void title_update(App *app)
{
    if (g_save_checked == 0 || app->now - g_save_checked > 2000) {
        g_have_save = any_saved_game();
        g_save_checked = app->now ? app->now : 1;
    }
}

static void title_event(App *app, const InputEvent *ev)
{
    int d;
    if (ev->type == EV_KEY) {
        if ((d = key_digit(ev->key)) != 0) { if (d != 2 || g_have_save) { g_title_sel = d - 1; title_select(app, d - 1); } else app_set_status(app, "NO SAVED GAME IS AVAILABLE."); return; }
        switch (ev->key) {
        case SDLK_UP: do { g_title_sel = (g_title_sel + 8) % 9; } while (g_title_sel == 1 && !g_have_save); sound_play(SND_MENU); break;
        case SDLK_DOWN: do { g_title_sel = (g_title_sel + 1) % 9; } while (g_title_sel == 1 && !g_have_save); sound_play(SND_MENU); break;
        case SDLK_RETURN: case SDLK_SPACE: title_select(app, g_title_sel); break;
        case SDLK_ESCAPE: app_request_quit(app); break;
        case SDLK_F1: help_open_section(app, 0); break;
        default: break;
        }
    } else if (ev->type == EV_CLICK) {
        int id = ui_hit(ev->x, ev->y);
        if (id >= 100 && id < 109) { g_title_sel = id - 100; title_select(app, id - 100); }
    }
}

static void title_draw(App *app)
{
    int hover = ui_hover();
    gfx_clear(app_bg(app));
    text_block_title(SCREEN_W / 2, 30, "GERMAN WHIST", 4, 0xFFFF2020u, 0xFF900000u, C_BLACK);
    text_draw_center(96, "A Classic Card Game for Two Players", C_WHITE);
    gfx_hline(170, 118, 300, C_RED);
    title_draw_cards_decoration();
    if (hover >= 100 && hover < 109 && !(hover == 101 && !g_have_save)) g_title_sel = hover - 100;
    ui_menu_list(196, 140, MAIN_ITEMS, 9, g_title_sel, g_have_save ? 0 : 2, 100, 250);
    text_draw_center(342, "PRESS THE NUMBER OR CLICK TO SELECT A MENU ITEM.", C_YELLOW);
    text_draw_center(362, "ESC EXITS THE PROGRAM.", C_YELLOW);
    text_draw_center(410, "GERMAN WHIST VERSION 1.0", C_LGRAY);
    text_draw_small(SCREEN_W / 2 - 4 * 30, 430, "WRITTEN IN C FOR THE PC", C_DGRAY);
}

const Screen SCREEN_TITLE = { title_enter, title_event, title_update, title_draw, 0 };

/* =================================================================== */
/* CONFIGURATION                                                       */
/* =================================================================== */

enum { T_ENUM, T_BOOL, T_NAME, T_NUM };

typedef struct {
    int section;
    const char *label;
    int type;
    size_t off;
    int is_int;
    int n;
    const char *const *names;
    int lo, hi;
} CfgItem;

static const char *const N_DIFF[] = { "BEGINNER", "INTERMEDIATE", "ADVANCED", "EXPERT" };
static const char *const N_VAR[] = { "TRADITIONAL", "ALL TRICKS COUNT", "RELAXED FOLLOWING", "HIGH-LOW" };
static const char *const N_SCORE[] = { "DIFFERENCE", "TRICKS ABOVE SIX", "HANDS WON" };
static const char *const N_MATCH[] = { "SINGLE HAND", "BEST OF THREE", "BEST OF FIVE", "FIRST TO 5", "FIRST TO 10",
                                       "FIRST TO 15", "FIRST TO 25", "FIRST TO 50", "CUSTOM TARGET", "CONTINUOUS" };
static const char *const N_DEALER[] = { "CUT FOR DEAL", "PLAYER", "COMPUTER" };
static const char *const N_CUT[] = { "AUTOMATIC", "PLAYER CHOOSES" };
static const char *const N_WIN[] = { "WINDOW", "FULL SCREEN" };
static const char *const N_SIZE[] = { "640 X 480", "1280 X 960", "1920 X 1440", "2560 X 1920" };
static const char *const N_SCALE[] = { "FILL SCREEN", "WHOLE PIXELS" };
static const char *const N_BG[] = { "BLUE", "GREEN", "BLACK", "BURGUNDY" };
static const char *const N_BACK[] = { "RED", "BLUE", "GREEN", "BLACK" };
static const char *const N_SORT[] = { "BY SUIT", "BY RANK", "AS DEALT" };
static const char *const N_ORDER[] = { "ASCENDING", "DESCENDING" };
static const char *const N_ANIM[] = { "INSTANT", "FAST", "NORMAL", "SLOW" };
static const char *const N_CPU[] = { "FAST", "NORMAL", "SLOW" };
static const char *const N_COLLECT[] = { "MANUAL (CLICK)", "AUTOMATIC" };
static const char *const N_SELECT[] = { "SINGLE CLICK", "CONFIRMATION" };
static const char *const N_SHOWHIDE[] = { "HIDE", "SHOW" };
static const char *const N_WAVE[] = { "SOFT TONE", "PC SPEAKER" };

#define OFS(f) offsetof(Config, f)
#include <stddef.h>

static const CfgItem CFG_ITEMS[] = {
    { 0, "PLAYER NAME", T_NAME, OFS(player_name), 0, 0, NULL, 0, 0 },
    { 0, "COMPUTER NAME", T_NAME, OFS(cpu_name), 0, 0, NULL, 0, 0 },
    { 0, "DIFFICULTY LEVEL", T_ENUM, OFS(difficulty), 0, 4, N_DIFF, 0, 0 },
    { 0, "RULE VARIATION", T_ENUM, OFS(variant), 0, 4, N_VAR, 0, 0 },
    { 0, "SCORING METHOD", T_ENUM, OFS(scoring), 0, 3, N_SCORE, 0, 0 },
    { 0, "MATCH FORMAT", T_ENUM, OFS(match_format), 0, 10, N_MATCH, 0, 0 },
    { 0, "CUSTOM POINT TARGET", T_NUM, OFS(custom_target), 1, 0, NULL, 1, 500 },
    { 0, "FIRST DEALER", T_ENUM, OFS(first_dealer), 0, 3, N_DEALER, 0, 0 },
    { 0, "CUTTING THE DECK", T_ENUM, OFS(manual_cut), 0, 2, N_CUT, 0, 0 },
    { 1, "DISPLAY MODE", T_ENUM, OFS(fullscreen), 0, 2, N_WIN, 0, 0 },
    { 1, "WINDOW SIZE", T_NUM, OFS(window_scale), 0, 4, N_SIZE, 1, 4 },
    { 1, "PIXEL SCALING", T_ENUM, OFS(integer_scale), 0, 2, N_SCALE, 0, 0 },
    { 1, "BACKGROUND COLOUR", T_ENUM, OFS(background), 0, 4, N_BG, 0, 0 },
    { 1, "CARD BACK DESIGN", T_ENUM, OFS(card_back), 0, 4, N_BACK, 0, 0 },
    { 1, "SORT HAND", T_ENUM, OFS(sort_mode), 0, 3, N_SORT, 0, 0 },
    { 1, "SORT ORDER", T_ENUM, OFS(sort_desc), 0, 2, N_ORDER, 0, 0 },
    { 1, "TRUMPS FIRST", T_BOOL, OFS(trump_first), 0, 0, NULL, 0, 0 },
    { 1, "HIGHLIGHT LEGAL CARDS", T_BOOL, OFS(highlight_legal), 0, 0, NULL, 0, 0 },
    { 1, "MOUSE POINTER", T_ENUM, OFS(show_cursor), 0, 2, N_SHOWHIDE, 0, 0 },
    { 2, "ANIMATION SPEED", T_ENUM, OFS(anim_speed), 0, 4, N_ANIM, 0, 0 },
    { 2, "COMPUTER PLAY SPEED", T_ENUM, OFS(cpu_speed), 0, 3, N_CPU, 0, 0 },
    { 2, "TRICK COLLECTION", T_ENUM, OFS(auto_collect), 0, 2, N_COLLECT, 0, 0 },
    { 2, "HINTS AVAILABLE", T_BOOL, OFS(hints_enabled), 0, 0, NULL, 0, 0 },
    { 2, "CARD SELECTION", T_ENUM, OFS(confirm_mode), 0, 2, N_SELECT, 0, 0 },
    { 2, "CONFIRM NEW GAME", T_BOOL, OFS(confirm_new), 0, 0, NULL, 0, 0 },
    { 2, "AUTOMATIC SAVING", T_BOOL, OFS(autosave), 0, 0, NULL, 0, 0 },
    { 2, "PRELIMINARY TRICK TOTALS", T_ENUM, OFS(show_prelim), 0, 2, N_SHOWHIDE, 0, 0 },
    { 2, "CONTEXTUAL INSTRUCTIONS", T_ENUM, OFS(show_instructions), 0, 2, N_SHOWHIDE, 0, 0 },
    { 3, "SOUND", T_BOOL, OFS(sound_on), 0, 0, NULL, 0, 0 },
    { 3, "VOLUME", T_NUM, OFS(volume), 0, 0, NULL, 0, 10 },
    { 3, "SOUND STYLE", T_ENUM, OFS(pc_speaker), 0, 2, N_WAVE, 0, 0 },
    { 3, "CARD MOVEMENT SOUNDS", T_BOOL, OFS(card_sounds), 0, 0, NULL, 0, 0 },
    { 3, "MENU SELECTION SOUNDS", T_BOOL, OFS(menu_sounds), 0, 0, NULL, 0, 0 },
    { 3, "VICTORY AND DEFEAT FANFARES", T_BOOL, OFS(fanfares), 0, 0, NULL, 0, 0 }
};
#define NCFG ((int)(sizeof CFG_ITEMS / sizeof CFG_ITEMS[0]))
static const char *SECTIONS[4] = { "GAME", "DISPLAY", "GAMEPLAY", "SOUND" };

static Config g_edit;
static int g_cfg_sel = 0, g_cfg_section = 0, g_editing_name = 0;

static int item_value(const CfgItem *it)
{
    const char *p = (const char *)&g_edit + it->off;
    return it->is_int ? *(const int *)p : *(const uint8_t *)p;
}

static void item_set(const CfgItem *it, int v)
{
    char *p = (char *)&g_edit + it->off;
    if (it->is_int) *(int *)p = v; else *(uint8_t *)p = (uint8_t)v;
}

static int item_disabled(const CfgItem *it)
{
    if (it->off == OFS(custom_target)) return g_edit.match_format != MATCH_CUSTOM;
    if (it->off == OFS(window_scale)) return g_edit.fullscreen;
    if (it->off == OFS(sort_desc) || it->off == OFS(trump_first)) return g_edit.sort_mode == SORT_NONE;
    return 0;
}

static void item_change(const CfgItem *it, int dir)
{
    int v = item_value(it);
    if (item_disabled(it)) return;
    switch (it->type) {
    case T_BOOL: v = !v; break;
    case T_ENUM:
        do {
            v = (v + dir + it->n) % it->n;
        } while (it->off == OFS(scoring) && !scoring_allowed(g_edit.variant, v));
        break;
    case T_NUM: {
        int step = (it->off == OFS(custom_target)) ? 5 : 1;
        v += dir * step;
        if (v < it->lo) v = it->hi;
        if (v > it->hi) v = it->lo;
        break;
    }
    default: return;
    }
    item_set(it, v);
    if (it->off == OFS(variant) && !scoring_allowed(g_edit.variant, g_edit.scoring)) g_edit.scoring = SCORE_DIFFERENCE;
    sound_play(SND_MENU);
}

static void value_text(const CfgItem *it, char *buf, int n)
{
    int v = item_value(it);
    switch (it->type) {
    case T_NAME: snprintf(buf, (size_t)n, "%s%s", (const char *)&g_edit + it->off, g_editing_name ? "_" : ""); break;
    case T_BOOL: snprintf(buf, (size_t)n, "%s", v ? "ON" : "OFF"); break;
    case T_ENUM: snprintf(buf, (size_t)n, "%s", it->names[v % it->n]); break;
    case T_NUM:
        if (it->names) snprintf(buf, (size_t)n, "%s", it->names[(v - 1) % 4]);
        else if (it->off == OFS(volume)) {
            int k;
            for (k = 0; k < 10 && k < n - 1; k++) buf[k] = k < v ? '#' : '.';
            buf[k] = 0;
        } else snprintf(buf, (size_t)n, "%d POINTS", v);
        break;
    }
}

static void cfg_enter(App *app)
{
    g_edit = app->cfg;
    g_cfg_sel = 0;
    g_cfg_section = 0;
    g_editing_name = 0;
}

static int section_items(int sec, int *idx)
{
    int i, n = 0;
    for (i = 0; i < NCFG; i++) if (CFG_ITEMS[i].section == sec) idx[n++] = i;
    return n;
}

static void cfg_save(App *app)
{
    int rules_changed = g_edit.variant != app->cfg.variant || g_edit.scoring != app->cfg.scoring ||
                        g_edit.match_format != app->cfg.match_format || g_edit.difficulty != app->cfg.difficulty ||
                        g_edit.custom_target != app->cfg.custom_target;
    config_validate(&g_edit);
    app->cfg = g_edit;
    app_apply_display(app);
    app_apply_sound(app);
    app_save_config(app);
    app_pop(app);
    if (rules_changed && app->sess_live && !app->sess.match.finished)
        app_set_status(app, "RULE CHANGES TAKE EFFECT WHEN A NEW MATCH BEGINS.");
    else app_set_status(app, "SETTINGS SAVED.");
}

static void cfg_command(App *app, int c)
{
    sound_play(SND_SELECT);
    if (c == 0) cfg_save(app);
    else if (c == 1) {
        char pn[NAME_LEN], cn[NAME_LEN];
        memcpy(pn, g_edit.player_name, NAME_LEN);
        memcpy(cn, g_edit.cpu_name, NAME_LEN);
        config_defaults(&g_edit);
        memcpy(g_edit.player_name, pn, NAME_LEN);
        memcpy(g_edit.cpu_name, cn, NAME_LEN);
        app_set_status(app, "DEFAULT SETTINGS RESTORED. CHOOSE SAVE SETTINGS TO KEEP THEM.");
    } else app_pop(app);
}

static void name_key(const InputEvent *ev, char *name)
{
    size_t len = strlen(name);
    if (ev->type == EV_TEXT) {
        char ch = ev->text[0];
        if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
        if (ch >= 32 && ch < 127 && len < NAME_LEN - 1) { name[len] = ch; name[len + 1] = 0; }
    } else if (ev->type == EV_KEY && ev->key == SDLK_BACKSPACE && len > 0) name[len - 1] = 0;
}

static void cfg_event(App *app, const InputEvent *ev)
{
    int idx[NCFG], n = section_items(g_cfg_section, idx), id;
    const CfgItem *it = &CFG_ITEMS[idx[g_cfg_sel < n ? g_cfg_sel : 0]];
    if (g_editing_name) {
        char *name = (char *)&g_edit + it->off;
        if (ev->type == EV_KEY && (ev->key == SDLK_RETURN || ev->key == SDLK_ESCAPE || ev->key == SDLK_TAB)) {
            g_editing_name = 0;
            SDL_StopTextInput();
            config_validate(&g_edit);
        } else if (ev->type == EV_CLICK) {
            g_editing_name = 0;
            SDL_StopTextInput();
            config_validate(&g_edit);
        } else name_key(ev, name);
        return;
    }
    if (ev->type == EV_KEY) {
        switch (ev->key) {
        case SDLK_UP: g_cfg_sel = (g_cfg_sel + n - 1) % n; sound_play(SND_MENU); break;
        case SDLK_DOWN: g_cfg_sel = (g_cfg_sel + 1) % n; sound_play(SND_MENU); break;
        case SDLK_LEFT: item_change(it, -1); break;
        case SDLK_RIGHT: case SDLK_SPACE: item_change(it, 1); break;
        case SDLK_RETURN:
            if (it->type == T_NAME) { g_editing_name = 1; SDL_StartTextInput(); }
            else item_change(it, 1);
            break;
        case SDLK_TAB: case SDLK_PAGEDOWN: g_cfg_section = (g_cfg_section + 1) % 4; g_cfg_sel = 0; sound_play(SND_MENU); break;
        case SDLK_PAGEUP: g_cfg_section = (g_cfg_section + 3) % 4; g_cfg_sel = 0; sound_play(SND_MENU); break;
        case SDLK_s: cfg_command(app, 0); break;
        case SDLK_r: cfg_command(app, 1); break;
        case SDLK_c: case SDLK_ESCAPE: cfg_command(app, 2); break;
        case SDLK_F1: help_open_section(app, 0); break;
        default: {
            int d = key_digit(ev->key);
            if (d >= 1 && d <= 4) { g_cfg_section = d - 1; g_cfg_sel = 0; sound_play(SND_MENU); }
        }
        }
    } else if (ev->type == EV_CLICK || ev->type == EV_RCLICK) {
        id = ui_hit(ev->x, ev->y);
        if (id >= 200 && id < 200 + n) {
            g_cfg_sel = id - 200;
            it = &CFG_ITEMS[idx[g_cfg_sel]];
            if (it->type == T_NAME) { g_editing_name = 1; SDL_StartTextInput(); }
            else item_change(it, ev->type == EV_RCLICK ? -1 : 1);
        } else if (id >= 300 && id < 304) { g_cfg_section = id - 300; g_cfg_sel = 0; sound_play(SND_MENU); }
        else if (id >= 400 && id < 403) cfg_command(app, id - 400);
        else if (id >= 500 && id < 500 + n) { g_cfg_sel = id - 500; item_change(&CFG_ITEMS[idx[g_cfg_sel]], -1); }
        else if (id >= 600 && id < 600 + n) { g_cfg_sel = id - 600; item_change(&CFG_ITEMS[idx[g_cfg_sel]], 1); }
    }
}

static void cfg_draw(App *app)
{
    int idx[NCFG], n = section_items(g_cfg_section, idx), i, x;
    static const char *cmds[3] = { "S SAVE SETTINGS", "R RESTORE DEFAULTS", "C CANCEL" };
    (void)app;
    gfx_clear(app_bg(app));
    ui_title_bar(app, "CONFIGURE GERMAN WHIST");
    /* section tabs */
    x = 40;
    for (i = 0; i < 4; i++) {
        char t[24];
        int w;
        snprintf(t, sizeof t, "%d %s", i + 1, SECTIONS[i]);
        w = text_width(t) + 24;
        if (i == g_cfg_section) { gfx_fill(x, 30, w, 20, C_LGRAY); text_draw(x + 12, 32, t, C_BLACK); }
        else { gfx_rect(x, 30, w, 20, C_LGRAY); text_draw(x + 12, 32, t, C_WHITE); }
        ui_hot(x, 30, w, 20, 300 + i);
        x += w + 12;
    }
    ui_window(30, 60, 580, 330, NULL, C_BLUE);
    for (i = 0; i < n; i++) {
        const CfgItem *it = &CFG_ITEMS[idx[i]];
        char val[40];
        int y = 74 + i * 28, dis = item_disabled(it);
        value_text(it, val, sizeof val);
        if (it->off == OFS(scoring) && g_edit.variant == VAR_ALL_TRICKS)
            text_draw_small(330, y + 16, "(ABOVE SIX N/A WITH ALL TRICKS)", C_LCYAN);
        if (i == g_cfg_sel) gfx_fill(44, y - 3, 552, 22, C_CYAN);
        text_draw(56, y, it->label, dis ? C_DGRAY : (i == g_cfg_sel ? C_BLACK : C_WHITE));
        if (it->type != T_NAME) {
            text_draw(300, y, "<", dis ? C_DGRAY : C_YELLOW);
            ui_hot(296, y - 3, 16, 22, 500 + i);
            text_draw(560, y, ">", dis ? C_DGRAY : C_YELLOW);
            ui_hot(556, y - 3, 16, 22, 600 + i);
        }
        text_draw(320, y, val, dis ? C_DGRAY : (i == g_cfg_sel ? C_BLUE : C_YELLOW));
        ui_hot(44, y - 3, 252, 22, 200 + i);
        ui_hot(316, y - 3, 236, 22, 200 + i);
    }
    text_draw_small(44, 366, g_editing_name ? "TYPE A NAME AND PRESS ENTER." :
                    "UP/DOWN: CHOOSE  LEFT/RIGHT OR CLICK: CHANGE  TAB: NEXT PAGE", C_LCYAN);
    text_draw_center(400, "RULE CHANGES TAKE EFFECT WHEN THE NEXT MATCH BEGINS.", C_LGRAY);
    ui_command_bar(cmds, 3, 400, SCREEN_H - 16);
}

const Screen SCREEN_CONFIG = { cfg_enter, cfg_event, NULL, cfg_draw, 0 };

/* =================================================================== */
/* STATISTICS                                                          */
/* =================================================================== */

static int g_st_diff = -1, g_st_var = -1;

static void reset_answer(App *app, int yes)
{
    if (!yes) return;
    stats_reset(&app->stats);
    app_save_stats(app);
    app_set_status(app, "STATISTICS RESET.");
}

static void stats_event(App *app, const InputEvent *ev)
{
    int id = -1;
    if (ev->type == EV_CLICK) id = ui_hit(ev->x, ev->y);
    if ((ev->type == EV_KEY && ev->key == SDLK_d) || id == 1) { g_st_diff = g_st_diff >= 3 ? -1 : g_st_diff + 1; sound_play(SND_MENU); }
    else if ((ev->type == EV_KEY && ev->key == SDLK_v) || id == 2) { g_st_var = g_st_var >= 3 ? -1 : g_st_var + 1; sound_play(SND_MENU); }
    else if ((ev->type == EV_KEY && ev->key == SDLK_r) || id == 3)
        dialog_open(app, "RESET STATISTICS", "ERASE ALL PLAYER STATISTICS? THIS CANNOT BE UNDONE.", reset_answer, 1);
    else if ((ev->type == EV_KEY && (ev->key == SDLK_ESCAPE || ev->key == SDLK_RETURN)) || id == 4 || ev->type == EV_RCLICK) app_pop(app);
    else if (ev->type == EV_KEY && ev->key == SDLK_F1) help_open_section(app, 0);
}

static void fmt_time(uint32_t secs, char *b, int n)
{
    snprintf(b, (size_t)n, "%u:%02u:%02u", secs / 3600, (secs / 60) % 60, secs % 60);
}

static void stats_draw(App *app)
{
    StatRecord r[3];
    int a, i;
    char buf[3][32], t[64];
    static const char *cmds[4] = { "D DIFFICULTY", "V VARIATION", "R RESET", "ESC RETURN" };
    static const char *labels[] = {
        "HANDS PLAYED", "HANDS WON", "HANDS LOST", "HANDS DRAWN", "WINNING PERCENTAGE",
        "MATCHES PLAYED", "MATCHES WON", "MATCHES LOST", "PRELIMINARY TRICKS WON", "ENDGAME TRICKS WON",
        "AVERAGE FINAL TRICKS PER HAND", "TOTAL POINTS EARNED", "TOTAL OPPONENT POINTS", "LARGEST VICTORY",
        "LONGEST WINNING STREAK", "CURRENT WINNING STREAK", "HINTS REQUESTED", "CARD-COUNTING AID USED",
        "TOTAL PLAYING TIME", "ABANDONED GAMES"
    };
    gfx_clear(app_bg(app));
    ui_title_bar(app, "PLAYER STATISTICS");
    snprintf(t, sizeof t, "DIFFICULTY: %s", g_st_diff < 0 ? "ALL LEVELS" : ai_level_name(g_st_diff));
    text_draw(24, 26, t, C_YELLOW);
    ui_hot(20, 24, 260, 18, 1);
    snprintf(t, sizeof t, "RULES: %s", g_st_var < 0 ? "ALL VARIATIONS" : variant_short(g_st_var));
    text_draw(330, 26, t, C_YELLOW);
    ui_hot(326, 24, 290, 18, 2);
    for (a = 0; a < 2; a++) stats_sum(&app->stats, g_st_diff, g_st_var, a, &r[a]);
    stats_sum(&app->stats, g_st_diff, g_st_var, -1, &r[2]);
    gfx_fill(16, 46, 608, 18, C_BLUE);
    text_draw(24, 47, "STATISTIC", C_WHITE);
    text_draw(316, 47, "UNASSISTED", C_YELLOW);
    text_draw(426, 47, "ASSISTED", C_YELLOW);
    text_draw(546, 47, "TOTAL", C_YELLOW);
    for (i = 0; i < 20; i++) {
        int y = 68 + i * 18, k;
        if (i % 2 == 0) gfx_fill(16, y - 1, 608, 18, 0xFF000080u);
        text_draw(24, y, labels[i], C_WHITE);
        for (k = 0; k < 3; k++) {
            StatRecord *s = &r[k];
            switch (i) {
            case 0: snprintf(buf[k], 32, "%u", s->hands_played); break;
            case 1: snprintf(buf[k], 32, "%u", s->hands_won); break;
            case 2: snprintf(buf[k], 32, "%u", s->hands_lost); break;
            case 3: snprintf(buf[k], 32, "%u", s->hands_drawn); break;
            case 4: if (s->hands_played) snprintf(buf[k], 32, "%.1f%%", 100.0 * s->hands_won / s->hands_played); else strcpy(buf[k], "--"); break;
            case 5: snprintf(buf[k], 32, "%u", s->matches_played); break;
            case 6: snprintf(buf[k], 32, "%u", s->matches_won); break;
            case 7: snprintf(buf[k], 32, "%u", s->matches_lost); break;
            case 8: snprintf(buf[k], 32, "%u", s->prelim_tricks); break;
            case 9: snprintf(buf[k], 32, "%u", s->final_tricks); break;
            case 10: if (s->hands_played) snprintf(buf[k], 32, "%.2f", (double)s->final_tricks / s->hands_played); else strcpy(buf[k], "--"); break;
            case 11: snprintf(buf[k], 32, "%u", s->points_for); break;
            case 12: snprintf(buf[k], 32, "%u", s->points_against); break;
            case 13: snprintf(buf[k], 32, "%u", s->largest_victory); break;
            case 14: snprintf(buf[k], 32, "%u", s->longest_streak); break;
            case 15: snprintf(buf[k], 32, "%u", s->current_streak); break;
            case 16: snprintf(buf[k], 32, "%u", s->hints); break;
            case 17: snprintf(buf[k], 32, "%u", s->counting); break;
            case 18: fmt_time(s->play_seconds, buf[k], 32); break;
            default: snprintf(buf[k], 32, "%u", s->abandoned); break;
            }
            text_draw(390 + k * 112 - text_width(buf[k]), y, buf[k], k == 2 ? C_YELLOW : C_LGRAY);
        }
    }
    text_draw_small(24, 432, "ASSISTED GAMES ARE HANDS IN WHICH HINTS OR THE CARD-COUNTING AID WERE USED.", C_LCYAN);
    ui_command_bar(cmds, 4, 1, SCREEN_H - 16);
}

const Screen SCREEN_STATS = { NULL, stats_event, NULL, stats_draw, 0 };

/* =================================================================== */
/* ABOUT                                                               */
/* =================================================================== */

static int g_about_page = 0;

static void about_enter(App *app) { (void)app; g_about_page = 0; }

static void about_event(App *app, const InputEvent *ev)
{
    int id = ev->type == EV_CLICK ? ui_hit(ev->x, ev->y) : -1;
    if ((ev->type == EV_KEY && (ev->key == SDLK_n || ev->key == SDLK_RIGHT || ev->key == SDLK_PAGEDOWN)) || id == 1) g_about_page = 1;
    else if ((ev->type == EV_KEY && (ev->key == SDLK_p || ev->key == SDLK_LEFT || ev->key == SDLK_PAGEUP)) || id == 0) g_about_page = 0;
    else if ((ev->type == EV_KEY && (ev->key == SDLK_ESCAPE || ev->key == SDLK_RETURN || ev->key == SDLK_r)) || id == 2 || ev->type == EV_RCLICK) app_pop(app);
}

static void about_draw(App *app)
{
    static const char *cmds[3] = { "P PREVIOUS PAGE", "N NEXT PAGE", "R RETURN" };
    gfx_clear(app_bg(app));
    if (g_about_page == 0) {
        static const char *credits[] = {
            "PROGRAMMING, GRAPHICS AND SOUND EFFECTS:",
            "  WRITTEN WITH CLAUDE, AN AI MODEL BY ANTHROPIC, TO A",
            "  SPECIFICATION SUPPLIED BY ITS OWNER. ALL CARD ART, THE TITLE",
            "  LETTERING, THE POINTER AND ALL SOUNDS ARE ORIGINAL.",
            "BITMAP FONTS:",
            "  VGA-STYLE 8X16 AND 8X8 GLYPHS FROM THE LAT15-VGA FONTS OF THE",
            "  CONSOLE-SETUP PROJECT (DISTRIBUTED AS PUBLIC DOMAIN).",
            "LIBRARIES:",
            "  SIMPLE DIRECTMEDIA LAYER (SDL2), ZLIB LICENCE. SEE NEXT PAGE.",
            "HISTORICAL REFERENCES:",
            "  WIKIPEDIA, \"GERMAN WHIST\"; J. MCLEOD, PAGAT.COM \"GERMAN WHIST\".",
            "  SEE THE HISTORY SECTION FOR THE FULL BIBLIOGRAPHY.",
            "",
            "NOT AFFILIATED WITH MOONLITE SOFTWARE OR ANY OTHER PUBLISHER."
        };
        int i;
        text_block_title(SCREEN_W / 2, 20, "GERMAN WHIST", 3, 0xFFFF2020u, 0xFF900000u, C_BLACK);
        text_draw_center(70, "VERSION 1.0.0", C_YELLOW);
        text_draw_center(90, "A CLASSIC CARD GAME FOR TWO PLAYERS", C_WHITE);
        text_draw_center(110, "WRITTEN IN THE C PROGRAMMING LANGUAGE", C_WHITE);
        text_draw_center(130, "INSPIRED BY THE GRAPHICAL CARD GAMES OF THE MS-DOS ERA", C_WHITE);
        ui_window(30, 158, 580, 290, "CREDITS", C_BLUE);
        for (i = 0; i < 14; i++)
            text_draw(48, 180 + i * 18, credits[i], credits[i][0] == ' ' ? C_LGRAY : C_YELLOW);
    } else {
        static const char *lic[] = {
            "SIMPLE DIRECTMEDIA LAYER",
            "COPYRIGHT (C) 1997-2024 SAM LANTINGA <SLOUKEN@LIBSDL.ORG>",
            "",
            "This software is provided 'as-is', without any express or implied",
            "warranty. In no event will the authors be held liable for any damages",
            "arising from the use of this software.",
            "Permission is granted to anyone to use this software for any purpose,",
            "including commercial applications, and to alter it and redistribute it",
            "freely, subject to the following restrictions:",
            "1. The origin of this software must not be misrepresented; you must not",
            "   claim that you wrote the original software. If you use this software",
            "   in a product, an acknowledgment in the product documentation would be",
            "   appreciated but is not required.",
            "2. Altered source versions must be plainly marked as such, and must not",
            "   be misrepresented as being the original software.",
            "3. This notice may not be removed or altered from any source distribution.",
            "",
            "FONTS: CONSOLE-SETUP STATES THAT ITS CONSOLE FONTS ARE PUBLIC DOMAIN.",
            "MINGW-W64 RUNTIME: SEE LICENSE.TXT IN THE DISTRIBUTION."
        };
        int i;
        ui_title_bar(app, "THIRD-PARTY LICENCE NOTICES");
        for (i = 0; i < 19; i++) text_draw(24, 30 + i * 20, lic[i], i == 0 ? C_YELLOW : C_WHITE);
    }
    ui_command_bar(cmds, 3, 0, SCREEN_H - 16);
}

const Screen SCREEN_ABOUT = { about_enter, about_event, NULL, about_draw, 0 };

/* =================================================================== */
/* SAVE / LOAD SLOTS                                                   */
/* =================================================================== */

static int g_slot_save = 0, g_slot_sel = 1;
static SaveInfo g_slot_info[SAVE_SLOTS + 1];
static int g_slot_code[SAVE_SLOTS + 1];
static int g_slot_pending = -1;

static void slots_refresh(void)
{
    int i;
    for (i = 0; i <= SAVE_SLOTS; i++) {
        char path[600];
        save_slot_path(i, path, sizeof path);
        g_slot_code[i] = save_peek(path, &g_slot_info[i]);
    }
}

void slots_open(App *app, int save_mode)
{
    g_slot_save = save_mode;
    app_push(app, SCR_SLOTS);
}

static void slots_enter(App *app)
{
    int i;
    (void)app;
    slots_refresh();
    g_slot_sel = g_slot_save ? 1 : -1;
    if (!g_slot_save)
        for (i = 0; i <= SAVE_SLOTS && g_slot_sel < 0; i++) if (g_slot_code[i] == 1) g_slot_sel = i;
    if (g_slot_sel < 0) g_slot_sel = 0;
}

static void do_save(App *app, int slot)
{
    char path[600];
    save_slot_path(slot, path, sizeof path);
    if (!data_dir()[0] || !save_session(&app->sess, path)) {
        dialog_open(app, "SAVE FAILED", "THE GAME COULD NOT BE SAVED. CHECK THAT THE DISK IS NOT FULL OR WRITE-PROTECTED.", NULL, 0);
        return;
    }
    app->unsaved_progress = 0;
    app_pop(app);
    {
        char m[64];
        snprintf(m, sizeof m, "GAME SAVED IN SLOT %d.", slot);
        app_set_status(app, m);
    }
}

static void overwrite_answer(App *app, int yes)
{
    if (yes && g_slot_pending > 0) do_save(app, g_slot_pending);
}

static void slot_choose(App *app, int slot)
{
    char path[600];
    sound_play(SND_SELECT);
    if (g_slot_save) {
        if (slot == SAVE_AUTOSLOT) { app_set_status(app, "THE AUTOMATIC SLOT IS RESERVED. CHOOSE SLOT 1 TO 5."); return; }
        if (g_slot_code[slot] == 1) {
            g_slot_pending = slot;
            dialog_open(app, "OVERWRITE", "REPLACE THE GAME ALREADY SAVED IN THIS SLOT?", overwrite_answer, 1);
        } else do_save(app, slot);
        return;
    }
    if (g_slot_code[slot] != 1) {
        app_set_status(app, g_slot_code[slot] == 0 ? "THAT SLOT IS EMPTY." :
                            g_slot_code[slot] == -2 ? "THAT FILE WAS SAVED BY AN INCOMPATIBLE VERSION." :
                                                      "THAT SAVED GAME IS DAMAGED AND CANNOT BE LOADED.");
        sound_play(SND_ILLEGAL);
        return;
    }
    {
        Session s;
        save_slot_path(slot, path, sizeof path);
        if (load_session(&s, path) != 1) {
            app_set_status(app, "THAT SAVED GAME IS DAMAGED AND CANNOT BE LOADED.");
            sound_play(SND_ILLEGAL);
            return;
        }
        play_abandon_if_needed(app);
        app->sess = s;
        app->sess_live = 1;
        app->tutorial_game = 0;
        app->unsaved_progress = 0;
        play_resume(app);
        app_set_status(app, "SAVED GAME LOADED.");
    }
}

static void slots_event(App *app, const InputEvent *ev)
{
    if (ev->type == EV_KEY) {
        int d = key_digit(ev->key);
        if (d >= 1 && d <= SAVE_SLOTS) { g_slot_sel = d; slot_choose(app, d); return; }
        if (ev->key == SDLK_a || ev->key == SDLK_0) { g_slot_sel = 0; slot_choose(app, 0); return; }
        switch (ev->key) {
        case SDLK_UP: g_slot_sel = (g_slot_sel + SAVE_SLOTS) % (SAVE_SLOTS + 1); sound_play(SND_MENU); break;
        case SDLK_DOWN: g_slot_sel = (g_slot_sel + 1) % (SAVE_SLOTS + 1); sound_play(SND_MENU); break;
        case SDLK_RETURN: slot_choose(app, g_slot_sel); break;
        case SDLK_ESCAPE: app_pop(app); break;
        default: break;
        }
    } else if (ev->type == EV_CLICK) {
        int id = ui_hit(ev->x, ev->y);
        if (id >= 10 && id <= 10 + SAVE_SLOTS) { g_slot_sel = id - 10; slot_choose(app, id - 10); }
        else if (id == 99) app_pop(app);
    } else if (ev->type == EV_RCLICK) app_pop(app);
}

static void slots_draw(App *app)
{
    int i;
    static const char *cmds[1] = { "ESC CANCEL" };
    if (app->depth > 1) app_draw_below(app); else gfx_clear(app_bg(app));
    ui_window(60, 80, 520, 300, g_slot_save ? "SAVE GAME" : "LOAD GAME", C_BLUE);
    for (i = 0; i <= SAVE_SLOTS; i++) {
        int y = 110 + i * 36;
        char label[24], when[40];
        uint32_t fg = C_WHITE;
        if (i == 0) snprintf(label, sizeof label, "A. AUTOMATIC");
        else snprintf(label, sizeof label, "%d. SLOT %d", i, i);
        if (g_slot_code[i] == 1) {
            time_t tt = (time_t)g_slot_info[i].timestamp;
            struct tm *tmv = localtime(&tt);
            if (tmv) strftime(when, sizeof when, "%Y-%m-%d %H:%M", tmv); else strcpy(when, "");
        } else strcpy(when, g_slot_code[i] == 0 ? "EMPTY" : "DAMAGED OR INCOMPATIBLE");
        if (i == g_slot_sel) { gfx_fill(76, y - 3, 488, 34, C_CYAN); fg = C_BLACK; }
        if ((g_slot_save && i == 0) || (!g_slot_save && g_slot_code[i] != 1)) fg = (i == g_slot_sel) ? C_DGRAY : C_LGRAY;
        text_draw(84, y, label, i == g_slot_sel ? C_BLACK : C_YELLOW);
        text_draw(250, y, when, fg);
        if (g_slot_code[i] == 1) text_draw_small(250, y + 18, g_slot_info[i].summary, i == g_slot_sel ? C_BLUE : C_LCYAN);
        ui_hot(76, y - 3, 488, 34, 10 + i);
    }
    text_draw_small(84, 344, g_slot_save ? "CHOOSE A SLOT (1-5) FOR THIS GAME." : "CHOOSE A SAVED GAME TO CONTINUE.", C_LGRAY);
    ui_command_bar(cmds, 1, 99, SCREEN_H - 16);
}

const Screen SCREEN_SLOTS = { slots_enter, slots_event, NULL, slots_draw, 1 };

/* =================================================================== */
/* IN-GAME MENU (F10)                                                  */
/* =================================================================== */

static const char *GM_ITEMS[8] = {
    "RESUME PLAY", "RULES OF GERMAN WHIST", "SAVE GAME", "LOAD GAME",
    "CONFIGURE GERMAN WHIST", "START A NEW GAME", "RETURN TO MAIN MENU", "EXIT TO WINDOWS"
};
static int g_gm_sel = 0;

static void gm_enter(App *app) { (void)app; g_gm_sel = 0; }

static void leave_to_menu(App *app, int yes)
{
    if (!yes) return;
    if (app->sess_live && app->sess.hand_active && !app->tutorial_game) {
        if (app->cfg.autosave) {
            char path[600];
            save_slot_path(SAVE_AUTOSLOT, path, sizeof path);
            if (save_session(&app->sess, path)) app->unsaved_progress = 0;
        }
        play_abandon_if_needed(app);
    }
    app->tutorial_game = 0;
    app_goto(app, SCR_TITLE);
}

static void gm_select(App *app, int i)
{
    sound_play(SND_SELECT);
    switch (i) {
    case 0: app_pop(app); break;
    case 1: app_pop(app); help_open_section(app, help_context_section(app)); break;
    case 2:
        app_pop(app);
        if (app->tutorial_game) app_set_status(app, "THE PRACTICE HAND CANNOT BE SAVED.");
        else slots_open(app, 1);
        break;
    case 3: app_pop(app); slots_open(app, 0); break;
    case 4: app_pop(app); app_push(app, SCR_CONFIG); break;
    case 5:
        app_pop(app);
        if (app->cfg.confirm_new && app->sess.hand_active)
            dialog_open(app, "NEW GAME", "ABANDON THE CURRENT GAME AND START A NEW ONE?", new_game_answer, 1);
        else new_game_answer(app, 1);
        break;
    case 6:
        app_pop(app);
        if (app->sess.hand_active && !app->cfg.autosave && !app->tutorial_game && app->unsaved_progress)
            dialog_open(app, "MAIN MENU", "AUTOMATIC SAVING IS OFF. THE CURRENT HAND WILL BE ABANDONED. RETURN TO THE MAIN MENU?", leave_to_menu, 1);
        else leave_to_menu(app, 1);
        break;
    case 7: app_pop(app); app_request_quit(app); break;
    }
}

static void gm_event(App *app, const InputEvent *ev)
{
    if (ev->type == EV_KEY) {
        int d = key_digit(ev->key);
        if (d >= 1 && d <= 8) { gm_select(app, d - 1); return; }
        switch (ev->key) {
        case SDLK_UP: g_gm_sel = (g_gm_sel + 7) % 8; sound_play(SND_MENU); break;
        case SDLK_DOWN: g_gm_sel = (g_gm_sel + 1) % 8; sound_play(SND_MENU); break;
        case SDLK_RETURN: gm_select(app, g_gm_sel); break;
        case SDLK_ESCAPE: case SDLK_F10: app_pop(app); break;
        default: break;
        }
    } else if (ev->type == EV_CLICK) {
        int id = ui_hit(ev->x, ev->y);
        if (id >= 100 && id < 108) gm_select(app, id - 100);
    } else if (ev->type == EV_RCLICK) app_pop(app);
}

static void gm_draw(App *app)
{
    int h = ui_hover();
    app_draw_below(app);
    if (h >= 100 && h < 108) g_gm_sel = h - 100;
    ui_window(160, 110, 320, 220, "GAME MENU", C_BLUE);
    ui_menu_list(188, 140, GM_ITEMS, 8, g_gm_sel, 0, 100, 264);
}

const Screen SCREEN_GAMEMENU = { gm_enter, gm_event, NULL, gm_draw, 1 };
