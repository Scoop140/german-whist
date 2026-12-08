/* config.h - persistent configuration and data-directory handling */
#ifndef GW_CONFIG_H
#define GW_CONFIG_H

#include <stdint.h>

#define NAME_LEN 16

enum { DEALER_CUT = 0, DEALER_PLAYER, DEALER_COMPUTER };
enum { SORT_SUIT = 0, SORT_RANK, SORT_NONE };
enum { BG_BLUE = 0, BG_GREEN, BG_BLACK, BG_BURGUNDY, BG_COUNT };
enum { BACK_RED = 0, BACK_BLUE, BACK_GREEN, BACK_BLACK, BACK_COUNT };
enum { ANIM_INSTANT = 0, ANIM_FAST, ANIM_NORMAL, ANIM_SLOW };

typedef struct {
    /* game */
    char    player_name[NAME_LEN];
    char    cpu_name[NAME_LEN];
    uint8_t difficulty;
    uint8_t variant;
    uint8_t scoring;
    uint8_t match_format;
    int     custom_target;
    uint8_t first_dealer;
    uint8_t manual_cut;
    /* display */
    uint8_t fullscreen;
    uint8_t window_scale;     /* 1..4 x 640x480 */
    uint8_t integer_scale;    /* 1 = whole-pixel multiples only */
    uint8_t background;
    uint8_t card_back;
    uint8_t sort_mode;
    uint8_t sort_desc;
    uint8_t trump_first;
    uint8_t highlight_legal;
    uint8_t show_cursor;
    /* gameplay */
    uint8_t anim_speed;
    uint8_t cpu_speed;        /* 0 fast, 1 normal, 2 slow */
    uint8_t auto_collect;
    uint8_t hints_enabled;
    uint8_t confirm_mode;     /* 1 = confirmation (two clicks), 0 = single click */
    uint8_t confirm_new;
    uint8_t autosave;
    uint8_t show_prelim;
    uint8_t show_instructions;
    /* sound */
    uint8_t sound_on;
    uint8_t volume;           /* 0..10 */
    uint8_t pc_speaker;       /* square-wave effects */
    uint8_t card_sounds;
    uint8_t menu_sounds;
    uint8_t fanfares;
} Config;

void config_defaults(Config *c);
void config_validate(Config *c);
int  config_load(Config *c, const char *path);   /* 1 ok, 0 missing/defaults */
int  config_save(const Config *c, const char *path);

/* Data directory: %LOCALAPPDATA%\GermanWhist\ on Windows. Returns "" if
   it cannot be created (the program then runs without persistence). */
const char *data_dir(void);
void data_path(char *buf, int n, const char *file);
void set_data_dir_override(const char *dir);   /* for tests */

/* Write a file safely: temporary file then replace. */
int safe_write_file(const char *path, const void *data, int len);
int read_whole_file(const char *path, void *buf, int cap); /* bytes read or -1 */

#endif
