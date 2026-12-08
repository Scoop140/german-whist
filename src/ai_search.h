/* ai_search.h - perfect-information endgame search for the final phase.
   Once the stock is exhausted every card is accounted for, so a player who
   has counted cards knows the opponent's hand exactly.  This search uses
   minimax with alpha-beta pruning, a transposition table, move ordering,
   equivalent-card pruning and iterative deepening under a time limit. */
#ifndef GW_AI_SEARCH_H
#define GW_AI_SEARCH_H

#include "cards.h"

typedef struct {
    uint64_t hand[2];   /* [0] = searching player, [1] = opponent */
    int      trump;
    int      high;      /* 1: player 0 wants tricks; 0: wants to avoid them */
    int      leader;    /* 0 or 1 */
    Card     led;       /* card already led by the opponent, or NO_CARD */
} DDPosition;

typedef struct {
    Card     best;
    int      value;         /* tricks player 0 takes from here with best play */
    int      depth_done;    /* tricks searched in the last complete iteration */
    int      complete;      /* 1 if the search reached the end of the hand */
    long     nodes;
    int      move_count;
    Card     moves[13];
    int      move_value[13];
} DDResult;

/* time_ms <= 0 means unlimited.  Returns 1 on success. */
int dd_search(const DDPosition *pos, int time_ms, DDResult *res);

/* Quick exact solve (unlimited time); returns tricks for player 0. */
int dd_value(const DDPosition *pos);

uint64_t ai_clock_ms(void);

#endif
