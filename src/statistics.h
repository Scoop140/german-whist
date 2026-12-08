/* statistics.h - persistent player statistics */
#ifndef GW_STATISTICS_H
#define GW_STATISTICS_H

#include <stdint.h>

typedef struct {
    uint32_t hands_played, hands_won, hands_lost, hands_drawn;
    uint32_t matches_played, matches_won, matches_lost;
    uint32_t prelim_tricks, final_tricks;
    uint32_t points_for, points_against;
    uint32_t largest_victory;
    uint32_t longest_streak, current_streak;
    uint32_t hints, counting;
    uint32_t play_seconds;
    uint32_t abandoned;
} StatRecord;

/* [difficulty][variant][assisted] */
typedef struct {
    StatRecord rec[4][4][2];
} Stats;

void stats_reset(Stats *s);
int  stats_load(Stats *s, const char *path);
int  stats_save(const Stats *s, const char *path);
/* Aggregate: difficulty / variant of -1 means all; assisted -1 means both */
void stats_sum(const Stats *s, int difficulty, int variant, int assisted, StatRecord *out);

void stats_record_hand(Stats *s, int difficulty, int variant, int assisted,
                       int result /* 1 win, 0 draw, -1 loss */, int prelim, int final_,
                       int pts_for, int pts_against, int margin, uint32_t hints,
                       uint32_t counting, uint32_t seconds);
void stats_record_match(Stats *s, int difficulty, int variant, int assisted, int result);
void stats_record_abandoned(Stats *s, int difficulty, int variant, int assisted, uint32_t seconds);

#endif
