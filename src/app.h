/* app.h - application state and the screen state machine */
#ifndef GW_APP_H
#define GW_APP_H

#include <stdint.h>
#include "config.h"
#include "statistics.h"
#include "game.h"
#include "input.h"

#define APP_VERSION "1.0.0"

typedef enum {
    SCR_TITLE = 0, SCR_PLAY, SCR_CONFIG, SCR_HELP, SCR_HISTORY, SCR_STATS,
    SCR_ABOUT, SCR_TUTORIAL, SCR_SLOTS, SCR_RESULTS, SCR_MATCHEND, SCR_REVIEW,
    SCR_CARDHIST, SCR_GAMEMENU, SCR_DIALOG, SCR_PHASE, SCR_CUT, SCR_COUNT
} ScreenId;

typedef struct App App;
typedef void (*DialogFn)(App *app, int yes);

struct App {
    Config   cfg;
    Stats    stats;
    Session  sess;
    int      sess_live;        /* a match is loaded and playable */
    int      tutorial_game;    /* the guided practice hand is running */
    int      unsaved_progress; /* hand in progress not saved since last change */
    int      stack[10];
    int      depth;
    int      quit;
    uint32_t now;
    int      paused;           /* window lost focus */
    char     status[96];       /* transient message for menus */
    uint32_t status_until;
};

typedef struct {
    void (*enter)(App *app);
    void (*event)(App *app, const InputEvent *ev);
    void (*update)(App *app);
    void (*draw)(App *app);
    int  overlay;              /* draws on top of the screen beneath */
} Screen;

void app_push(App *app, int id);
void app_pop(App *app);
void app_goto(App *app, int id);        /* replace whole stack */
int  app_top(const App *app);
void app_draw_below(App *app);          /* used by overlays */
void app_apply_display(App *app);       /* fullscreen / window size */
void app_apply_sound(App *app);
void app_save_config(App *app);
void app_save_stats(App *app);
void app_set_status(App *app, const char *msg);
void app_request_quit(App *app);
uint32_t app_bg(const App *app);        /* configured background colour */

/* dialog */
void dialog_open(App *app, const char *title, const char *text, DialogFn fn, int yes_no);

/* screen tables provided by modules */
extern const Screen SCREEN_TITLE, SCREEN_PLAY, SCREEN_CONFIG, SCREEN_HELP, SCREEN_HISTORY,
                    SCREEN_STATS, SCREEN_ABOUT, SCREEN_TUTORIAL, SCREEN_SLOTS, SCREEN_RESULTS,
                    SCREEN_MATCHEND, SCREEN_REVIEW, SCREEN_CARDHIST, SCREEN_GAMEMENU,
                    SCREEN_DIALOG, SCREEN_PHASE, SCREEN_CUT;

/* shared helpers */
void ui_window(int x, int y, int w, int h, const char *title, uint32_t face);
int  ui_menu_list(int x, int y, const char **items, int n, int sel, int disabled_mask, int base_id, int width);
void ui_command_bar(const char **items, int n, int base_id, int y);
void ui_title_bar(App *app, const char *title);
void ui_footer(const char *text);

/* entry points between modules */
void play_new_match(App *app);           /* start a match with current settings */
void play_resume(App *app);              /* continue the loaded session */
void play_start_tutorial_hand(App *app); /* guided practice hand */
void help_open_section(App *app, int section);
int  help_context_section(App *app);
void slots_open(App *app, int save_mode);
int  any_saved_game(void);
void play_abandon_if_needed(App *app);
void play_record_hand_stats(App *app);
void play_shutdown(void);

#endif
