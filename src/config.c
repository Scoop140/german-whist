/* config.c - configuration file, data directory, safe file writes */
#include "config.h"
#include "rules.h"
#include "scoring.h"
#include "ai.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define SEP "\\"
#else
#include <sys/stat.h>
#define MKDIR(p) mkdir(p, 0755)
#define SEP "/"
#endif

static char g_dir[512];
static int g_dir_init = 0;

void set_data_dir_override(const char *dir)
{
    snprintf(g_dir, sizeof g_dir, "%s%s", dir, SEP);
    MKDIR(dir);
    g_dir_init = 1;
}

const char *data_dir(void)
{
    if (!g_dir_init) {
        const char *base;
        char d[480];
        g_dir_init = 1;
        g_dir[0] = 0;
#ifdef _WIN32
        base = getenv("LOCALAPPDATA");
        if (!base) base = getenv("APPDATA");
#else
        base = getenv("XDG_DATA_HOME");
        if (!base) {
            static char tmp[400];
            const char *home = getenv("HOME");
            if (home) { snprintf(tmp, sizeof tmp, "%s/.local/share", home); MKDIR(tmp); base = tmp; }
        }
#endif
        if (base) {
            FILE *f;
            char probe[520];
            snprintf(d, sizeof d, "%s%sGermanWhist", base, SEP);
            MKDIR(d);
            snprintf(probe, sizeof probe, "%s%s.probe", d, SEP);
            f = fopen(probe, "wb");
            if (f) {
                fclose(f);
                remove(probe);
                snprintf(g_dir, sizeof g_dir, "%s%s", d, SEP);
            }
        }
    }
    return g_dir;
}

void data_path(char *buf, int n, const char *file)
{
    snprintf(buf, (size_t)n, "%s%s", data_dir(), file);
}

int safe_write_file(const char *path, const void *data, int len)
{
    char tmp[600];
    FILE *f;
    size_t w;
    if (!path || !path[0]) return 0;
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    f = fopen(tmp, "wb");
    if (!f) return 0;
    w = fwrite(data, 1, (size_t)len, f);
    if (fflush(f) != 0 || w != (size_t)len) { fclose(f); remove(tmp); return 0; }
    if (fclose(f) != 0) { remove(tmp); return 0; }
#ifdef _WIN32
    if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { remove(tmp); return 0; }
#else
    if (rename(tmp, path) != 0) { remove(tmp); return 0; }
#endif
    return 1;
}

int read_whole_file(const char *path, void *buf, int cap)
{
    FILE *f = fopen(path, "rb");
    int n;
    if (!f) return -1;
    n = (int)fread(buf, 1, (size_t)cap, f);
    if (ferror(f)) n = -1;
    fclose(f);
    return n;
}

void config_defaults(Config *c)
{
    memset(c, 0, sizeof(*c));
    strcpy(c->player_name, "PLAYER");
    strcpy(c->cpu_name, "COMPUTER");
    c->difficulty = AI_INTERMEDIATE;
    c->variant = VAR_TRADITIONAL;
    c->scoring = SCORE_DIFFERENCE;
    c->match_format = MATCH_SINGLE;
    c->custom_target = 20;
    c->first_dealer = DEALER_CUT;
    c->manual_cut = 0;
    c->fullscreen = 0;
    c->window_scale = 2;
    c->integer_scale = 0;
    c->background = BG_BLUE;
    c->card_back = BACK_RED;
    c->sort_mode = SORT_SUIT;
    c->sort_desc = 1;
    c->trump_first = 1;
    c->highlight_legal = 1;
    c->show_cursor = 1;
    c->anim_speed = ANIM_NORMAL;
    c->cpu_speed = 1;
    c->auto_collect = 1;
    c->hints_enabled = 1;
    c->confirm_mode = 1;
    c->confirm_new = 1;
    c->autosave = 1;
    c->show_prelim = 1;
    c->show_instructions = 1;
    c->sound_on = 1;
    c->volume = 6;
    c->pc_speaker = 1;
    c->card_sounds = 1;
    c->menu_sounds = 1;
    c->fanfares = 1;
}

static void clean_name(char *s, const char *fallback)
{
    int i, j = 0;
    char out[NAME_LEN];
    for (i = 0; s[i] && j < NAME_LEN - 1; i++) {
        unsigned char ch = (unsigned char)s[i];
        if (ch >= 32 && ch < 127) out[j++] = (char)toupper(ch);
    }
    out[j] = 0;
    while (j > 0 && out[j - 1] == ' ') out[--j] = 0;
    if (!j) strcpy(out, fallback);
    strcpy(s, out);
}

#define CLAMP(v, lo, hi) do { if ((v) < (lo) || (v) > (hi)) (v) = (lo); } while (0)

void config_validate(Config *c)
{
    Config d;
    config_defaults(&d);
    c->player_name[NAME_LEN - 1] = 0;
    c->cpu_name[NAME_LEN - 1] = 0;
    clean_name(c->player_name, d.player_name);
    clean_name(c->cpu_name, d.cpu_name);
    if (c->difficulty >= AI_LEVELS) c->difficulty = d.difficulty;
    if (c->variant >= VAR_COUNT) c->variant = d.variant;
    if (c->scoring >= SCORE_COUNT) c->scoring = d.scoring;
    if (!scoring_allowed(c->variant, c->scoring)) c->scoring = SCORE_DIFFERENCE;
    if (c->match_format >= MATCH_COUNT) c->match_format = d.match_format;
    if (c->custom_target < 1 || c->custom_target > 500) c->custom_target = d.custom_target;
    if (c->first_dealer > DEALER_COMPUTER) c->first_dealer = DEALER_CUT;
    if (c->window_scale < 1 || c->window_scale > 4) c->window_scale = d.window_scale;
    if (c->background >= BG_COUNT) c->background = BG_BLUE;
    if (c->card_back >= BACK_COUNT) c->card_back = BACK_RED;
    if (c->sort_mode > SORT_NONE) c->sort_mode = SORT_SUIT;
    if (c->anim_speed > ANIM_SLOW) c->anim_speed = ANIM_NORMAL;
    if (c->cpu_speed > 2) c->cpu_speed = 1;
    if (c->volume > 10) c->volume = 6;
    c->manual_cut = c->manual_cut ? 1 : 0;
    c->fullscreen = c->fullscreen ? 1 : 0;
    c->integer_scale = c->integer_scale ? 1 : 0;
    c->sort_desc = c->sort_desc ? 1 : 0;
    c->trump_first = c->trump_first ? 1 : 0;
    c->highlight_legal = c->highlight_legal ? 1 : 0;
    c->show_cursor = c->show_cursor ? 1 : 0;
    c->auto_collect = c->auto_collect ? 1 : 0;
    c->hints_enabled = c->hints_enabled ? 1 : 0;
    c->confirm_mode = c->confirm_mode ? 1 : 0;
    c->confirm_new = c->confirm_new ? 1 : 0;
    c->autosave = c->autosave ? 1 : 0;
    c->show_prelim = c->show_prelim ? 1 : 0;
    c->show_instructions = c->show_instructions ? 1 : 0;
    c->sound_on = c->sound_on ? 1 : 0;
    c->pc_speaker = c->pc_speaker ? 1 : 0;
    c->card_sounds = c->card_sounds ? 1 : 0;
    c->menu_sounds = c->menu_sounds ? 1 : 0;
    c->fanfares = c->fanfares ? 1 : 0;
}

typedef struct { const char *key; int kind; size_t off; } KeyDef; /* kind 0 = u8, 1 = int, 2 = name */
#define K8(n)   { #n, 0, offsetof(Config, n) }
#define KI(n)   { #n, 1, offsetof(Config, n) }
#define KS(n)   { #n, 2, offsetof(Config, n) }
#include <stddef.h>

static const KeyDef KEYS[] = {
    KS(player_name), KS(cpu_name), K8(difficulty), K8(variant), K8(scoring), K8(match_format),
    KI(custom_target), K8(first_dealer), K8(manual_cut), K8(fullscreen), K8(window_scale), K8(integer_scale),
    K8(background), K8(card_back), K8(sort_mode), K8(sort_desc), K8(trump_first),
    K8(highlight_legal), K8(show_cursor), K8(anim_speed), K8(cpu_speed), K8(auto_collect),
    K8(hints_enabled), K8(confirm_mode), K8(confirm_new), K8(autosave), K8(show_prelim),
    K8(show_instructions), K8(sound_on), K8(volume), K8(pc_speaker), K8(card_sounds),
    K8(menu_sounds), K8(fanfares)
};
#define NKEYS ((int)(sizeof KEYS / sizeof KEYS[0]))

int config_load(Config *c, const char *path)
{
    FILE *f;
    char line[256];
    config_defaults(c);
    if (!path || !path[0]) return 0;
    f = fopen(path, "r");
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '='), *val, *end;
        int i;
        if (line[0] == ';' || line[0] == '#' || line[0] == '[' || !eq) continue;
        *eq = 0;
        val = eq + 1;
        end = val + strlen(val);
        while (end > val && (end[-1] == '\n' || end[-1] == '\r')) *--end = 0;
        for (i = 0; i < NKEYS; i++) {
            if (strcmp(line, KEYS[i].key) == 0) {
                char *p = (char *)c + KEYS[i].off;
                if (KEYS[i].kind == 2) { strncpy(p, val, NAME_LEN - 1); p[NAME_LEN - 1] = 0; }
                else {
                    long v = strtol(val, NULL, 10);
                    if (KEYS[i].kind == 0) *(uint8_t *)p = (uint8_t)((v < 0 || v > 255) ? 255 : v);
                    else *(int *)p = (int)v;
                }
            }
        }
    }
    fclose(f);
    config_validate(c);
    return 1;
}

int config_save(const Config *c, const char *path)
{
    char buf[4096];
    int n = 0, i;
    n += snprintf(buf + n, sizeof buf - (size_t)n, "; GERMAN WHIST 1.0 CONFIGURATION\n[german_whist]\n");
    for (i = 0; i < NKEYS; i++) {
        const char *p = (const char *)c + KEYS[i].off;
        if (KEYS[i].kind == 2) n += snprintf(buf + n, sizeof buf - (size_t)n, "%s=%s\n", KEYS[i].key, p);
        else if (KEYS[i].kind == 0) n += snprintf(buf + n, sizeof buf - (size_t)n, "%s=%d\n", KEYS[i].key, *(const uint8_t *)p);
        else n += snprintf(buf + n, sizeof buf - (size_t)n, "%s=%d\n", KEYS[i].key, *(const int *)p);
    }
    return safe_write_file(path, buf, n);
}
