/* scoring.h - hand results and match handling */
#ifndef GW_SCORING_H
#define GW_SCORING_H

#include "rules.h"

typedef enum {
    SCORE_DIFFERENCE = 0,  /* winner scores the difference in counted tricks */
    SCORE_ABOVE_SIX,       /* one point per final-phase trick above six */
    SCORE_HANDS_WON,       /* one point per hand won */
    SCORE_COUNT
} ScoringMethod;

typedef enum {
    MATCH_SINGLE = 0, MATCH_BEST3, MATCH_BEST5,
    MATCH_TO5, MATCH_TO10, MATCH_TO15, MATCH_TO25, MATCH_TO50,
    MATCH_CUSTOM, MATCH_CONTINUOUS, MATCH_COUNT
} MatchFormat;

typedef struct {
    int counted[2];  /* tricks that count under the rule variant */
    int winner;      /* 0, 1, or -1 for a draw */
    int points[2];
} HandResult;

typedef struct {
    uint8_t format;
    int     target;          /* points, for point-target formats */
    int     points[2];
    int     hands_won[2];
    int     hands_drawn;
    int     hands_played;
    int     finished;
    int     winner;          /* -1 draw / undecided */
} MatchState;

const char *scoring_name(int m);
const char *match_name(int f);
int  scoring_allowed(int variant, int method);
void score_hand(const HandState *h, int method, HandResult *r);
void match_init(MatchState *m, int format, int custom_target);
int  match_target_points(int format, int custom_target); /* 0 if not point-based */
int  match_hands_needed(int format);                     /* 0 if not best-of */
void match_record(MatchState *m, const HandResult *r);

#endif
