/* game.h - a playing session: the current hand, the match, and settings
   that were fixed when the match began.  No graphics dependencies. */
#ifndef GW_GAME_H
#define GW_GAME_H

#include "rules.h"
#include "scoring.h"
#include "config.h"

typedef struct {
    HandState  hand;
    MatchState match;
    uint8_t    variant, scoring, difficulty, match_format;
    int        custom_target;
    uint8_t    hand_active;     /* a hand is in progress */
    uint8_t    hand_scored;     /* result already added to match */
    uint8_t    next_dealer;
    uint8_t    cut_human, cut_cpu; /* cards cut for first deal (NO_CARD if none) */
    Rng        deal_rng;
    Rng        ai_rng;
    uint32_t   hints_this_hand;
    uint32_t   counting_this_hand;
    uint32_t   play_ms_this_hand;
    uint8_t    match_assisted;  /* hints or counting aid used in this match */
    char       player_name[NAME_LEN];
    char       cpu_name[NAME_LEN];
    HandResult last_result;
} Session;

/* Begin a new match using the rule settings in cfg.  seed 0 = time-based. */
void session_new_match(Session *s, const Config *cfg, uint64_t seed);
/* Deal the next hand.  cut_point < 0 chooses a random cut. */
void session_deal(Session *s, int cut_point);
/* Score the completed hand into the match (once). */
void session_finish_hand(Session *s);
int  session_match_over(const Session *s);

#endif
