/* statistics.c - persistent player statistics (plain text file) */
#include "statistics.h"
#include "config.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define NFIELDS 18

static uint32_t *field(StatRecord *r, int i)
{
    uint32_t *f[NFIELDS] = {
        &r->hands_played, &r->hands_won, &r->hands_lost, &r->hands_drawn,
        &r->matches_played, &r->matches_won, &r->matches_lost,
        &r->prelim_tricks, &r->final_tricks, &r->points_for, &r->points_against,
        &r->largest_victory, &r->longest_streak, &r->current_streak,
        &r->hints, &r->counting, &r->play_seconds, &r->abandoned
    };
    return f[i];
}

void stats_reset(Stats *s) { memset(s, 0, sizeof(*s)); }

int stats_load(Stats *s, const char *path)
{
    FILE *f;
    char line[512];
    stats_reset(s);
    if (!path || !path[0]) return 0;
    f = fopen(path, "r");
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        int d, v, a, i;
        char *p;
        if (sscanf(line, "R %d %d %d", &d, &v, &a) != 3) continue;
        if (d < 0 || d > 3 || v < 0 || v > 3 || a < 0 || a > 1) continue;
        p = line + 2;
        for (i = 0; i < 3; i++) { strtoul(p, &p, 10); }
        for (i = 0; i < NFIELDS; i++) {
            char *e;
            unsigned long x = strtoul(p, &e, 10);
            if (e == p) break;
            *field(&s->rec[d][v][a], i) = (uint32_t)x;
            p = e;
        }
    }
    fclose(f);
    return 1;
}

int stats_save(const Stats *s, const char *path)
{
    static char buf[16384];
    int n = 0, d, v, a, i;
    n += snprintf(buf + n, sizeof buf - (size_t)n, "; GERMAN WHIST 1.0 STATISTICS\n; R difficulty variant assisted fields...\n");
    for (d = 0; d < 4; d++)
        for (v = 0; v < 4; v++)
            for (a = 0; a < 2; a++) {
                StatRecord r = s->rec[d][v][a];
                n += snprintf(buf + n, sizeof buf - (size_t)n, "R %d %d %d", d, v, a);
                for (i = 0; i < NFIELDS; i++) n += snprintf(buf + n, sizeof buf - (size_t)n, " %u", *field(&r, i));
                n += snprintf(buf + n, sizeof buf - (size_t)n, "\n");
            }
    return safe_write_file(path, buf, n);
}

void stats_sum(const Stats *s, int difficulty, int variant, int assisted, StatRecord *out)
{
    int d, v, a, i;
    memset(out, 0, sizeof(*out));
    for (d = 0; d < 4; d++) {
        if (difficulty >= 0 && d != difficulty) continue;
        for (v = 0; v < 4; v++) {
            if (variant >= 0 && v != variant) continue;
            for (a = 0; a < 2; a++) {
                StatRecord r = s->rec[d][v][a];
                if (assisted >= 0 && a != assisted) continue;
                for (i = 0; i < NFIELDS; i++) {
                    uint32_t *o = field(out, i), x = *field(&r, i);
                    if (i == 11 || i == 12) { if (x > *o) *o = x; }   /* maxima */
                    else if (i == 13) { if (x > *o) *o = x; }
                    else *o += x;
                }
            }
        }
    }
}

void stats_record_hand(Stats *s, int difficulty, int variant, int assisted, int result,
                       int prelim, int final_, int pts_for, int pts_against, int margin,
                       uint32_t hints, uint32_t counting, uint32_t seconds)
{
    StatRecord *r;
    if (difficulty < 0 || difficulty > 3 || variant < 0 || variant > 3) return;
    r = &s->rec[difficulty][variant][assisted ? 1 : 0];
    r->hands_played++;
    if (result > 0) {
        r->hands_won++;
        r->current_streak++;
        if (r->current_streak > r->longest_streak) r->longest_streak = r->current_streak;
        if ((uint32_t)margin > r->largest_victory) r->largest_victory = (uint32_t)margin;
    } else {
        if (result < 0) r->hands_lost++; else r->hands_drawn++;
        r->current_streak = 0;
    }
    r->prelim_tricks += (uint32_t)prelim;
    r->final_tricks += (uint32_t)final_;
    r->points_for += (uint32_t)pts_for;
    r->points_against += (uint32_t)pts_against;
    r->hints += hints;
    r->counting += counting;
    r->play_seconds += seconds;
}

void stats_record_match(Stats *s, int difficulty, int variant, int assisted, int result)
{
    StatRecord *r;
    if (difficulty < 0 || difficulty > 3 || variant < 0 || variant > 3) return;
    r = &s->rec[difficulty][variant][assisted ? 1 : 0];
    r->matches_played++;
    if (result > 0) r->matches_won++;
    else if (result < 0) r->matches_lost++;
}

void stats_record_abandoned(Stats *s, int difficulty, int variant, int assisted, uint32_t seconds)
{
    StatRecord *r;
    if (difficulty < 0 || difficulty > 3 || variant < 0 || variant > 3) return;
    r = &s->rec[difficulty][variant][assisted ? 1 : 0];
    r->abandoned++;
    r->play_seconds += seconds;
}
