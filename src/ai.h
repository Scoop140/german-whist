/* ai.h - computer opponent and hint system.
   Every function here receives only an InfoState: the AI cannot see the
   opponent's concealed cards, unrevealed stock cards, or the deck order. */
#ifndef GW_AI_H
#define GW_AI_H

#include "rules.h"

enum { AI_BEGINNER = 0, AI_INTERMEDIATE, AI_ADVANCED, AI_EXPERT, AI_LEVELS };

typedef struct {
    Card card;
    char line1[160];
    char line2[160];
    int  analysed_tricks;   /* final phase: tricks the search expects (-1 if n/a) */
} AiAdvice;

const char *ai_level_name(int level);

/* Choose a card.  speed_scale scales the thinking-time limit (1.0 normal).
   advice may be NULL. */
Card ai_choose(const InfoState *s, int level, Rng *rng, AiAdvice *advice);

/* Hint for the human player: same restrictions as the computer. */
Card ai_hint(const InfoState *s, Rng *rng, AiAdvice *advice);

/* Testing aid: run exactly n Monte Carlo samples instead of using the
   clock, so results are reproducible (0 restores normal timing). */
void ai_set_fixed_samples(int n);

/* Time limits in milliseconds per level (exposed for tests). */
int ai_time_limit(int level, int phase);

#endif
