/* scoring.c - hand results and match handling */
#include "scoring.h"
#include <string.h>

static const char *SCORE_NAMES[SCORE_COUNT] = {
    "DIFFERENCE SCORING", "TRICKS ABOVE SIX", "HANDS WON"
};
static const char *MATCH_NAMES[MATCH_COUNT] = {
    "SINGLE HAND", "BEST OF THREE HANDS", "BEST OF FIVE HANDS",
    "FIRST TO 5 POINTS", "FIRST TO 10 POINTS", "FIRST TO 15 POINTS",
    "FIRST TO 25 POINTS", "FIRST TO 50 POINTS", "CUSTOM POINT TARGET",
    "CONTINUOUS PLAY"
};

const char *scoring_name(int m) { return (m >= 0 && m < SCORE_COUNT) ? SCORE_NAMES[m] : "?"; }
const char *match_name(int f) { return (f >= 0 && f < MATCH_COUNT) ? MATCH_NAMES[f] : "?"; }

/* Tricks Above Six is defined on the 13 final-phase tricks, so it cannot
   be combined with All-Tricks German Whist. */
int scoring_allowed(int variant, int method)
{
    if (method < 0 || method >= SCORE_COUNT) return 0;
    if (variant == VAR_ALL_TRICKS && method == SCORE_ABOVE_SIX) return 0;
    return 1;
}

void score_hand(const HandState *h, int method, HandResult *r)
{
    int p, a, b;
    memset(r, 0, sizeof(*r));
    for (p = 0; p < 2; p++)
        r->counted[p] = (h->variant == VAR_ALL_TRICKS) ? h->prelim_won[p] + h->final_won[p] : h->final_won[p];
    a = r->counted[0];
    b = r->counted[1];
    if (a == b) { r->winner = -1; return; }
    if (h->high_game) r->winner = a > b ? 0 : 1;
    else r->winner = a < b ? 0 : 1;   /* low game: fewer tricks wins */

    switch (method) {
    case SCORE_ABOVE_SIX: {
        int w = r->winner;
        int good = h->high_game ? r->counted[w] : HAND_SIZE - r->counted[w];
        r->points[w] = good > 6 ? good - 6 : 0;
        break;
    }
    case SCORE_HANDS_WON:
        r->points[r->winner] = 1;
        break;
    default:
        r->points[r->winner] = a > b ? a - b : b - a;
        break;
    }
}

int match_target_points(int format, int custom_target)
{
    switch (format) {
    case MATCH_TO5: return 5;
    case MATCH_TO10: return 10;
    case MATCH_TO15: return 15;
    case MATCH_TO25: return 25;
    case MATCH_TO50: return 50;
    case MATCH_CUSTOM: return custom_target < 1 ? 1 : custom_target;
    default: return 0;
    }
}

int match_hands_needed(int format)
{
    if (format == MATCH_BEST3) return 2;
    if (format == MATCH_BEST5) return 3;
    return 0;
}

void match_init(MatchState *m, int format, int custom_target)
{
    memset(m, 0, sizeof(*m));
    m->format = (uint8_t)format;
    m->target = match_target_points(format, custom_target);
    m->winner = -1;
}

void match_record(MatchState *m, const HandResult *r)
{
    int p, need;
    m->hands_played++;
    if (r->winner < 0) m->hands_drawn++;
    else m->hands_won[r->winner]++;
    for (p = 0; p < 2; p++) m->points[p] += r->points[p];

    if (m->format == MATCH_SINGLE) {
        m->finished = 1;
        m->winner = r->winner;
        return;
    }
    need = match_hands_needed(m->format);
    if (need) {
        for (p = 0; p < 2; p++)
            if (m->hands_won[p] >= need) { m->finished = 1; m->winner = p; }
        return;
    }
    if (m->target > 0) {
        for (p = 0; p < 2; p++)
            if (m->points[p] >= m->target) { m->finished = 1; m->winner = p; }
    }
    /* MATCH_CONTINUOUS never finishes */
}
