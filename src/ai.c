/* ai.c - computer opponent: heuristics, Monte Carlo sampling of the hidden
   cards for the preliminary phase, and exact search for the final phase.
   All decisions are made from an InfoState only. */
#include "ai.h"
#include "ai_search.h"
#include <stdio.h>
#include <string.h>

#define BIT(c) (1ULL << (c))

static const char *LEVEL_NAMES[AI_LEVELS] = { "BEGINNER", "INTERMEDIATE", "ADVANCED", "EXPERT" };
const char *ai_level_name(int level) { return (level >= 0 && level < AI_LEVELS) ? LEVEL_NAMES[level] : "?"; }

static int g_fixed_samples = 0;
void ai_set_fixed_samples(int n) { g_fixed_samples = n < 0 ? 0 : n; }

int ai_time_limit(int level, int phase)
{
    static const int prelim[AI_LEVELS] = { 0, 0, 250, 700 };
    static const int final_[AI_LEVELS] = { 0, 150, 600, 2000 };
    if (level < 0 || level >= AI_LEVELS) return 0;
    return phase == PHASE_PRELIM ? prelim[level] : final_[level];
}

/* ------------------------------------------------------------------ */
/* View: a compact bitmask form of what one player knows.             */

typedef struct {
    int      trump, high, phase, relaxed, all_tricks;
    uint64_t gone, mine, opp_known, unknown;
    Card     upcard, opp_card;
    int      opp_n;       /* cards in opponent's hand */
    uint8_t  opp_void[4];
} View;

static int popc(uint64_t x) { return __builtin_popcountll(x); }

static void view_from_info(const InfoState *s, int memory, View *v)
{
    int i;
    memset(v, 0, sizeof(*v));
    v->trump = s->trump;
    v->high = s->high_game;
    v->phase = s->phase;
    v->relaxed = (s->variant == VAR_RELAXED && s->phase == PHASE_PRELIM);
    v->all_tricks = (s->variant == VAR_ALL_TRICKS);
    v->upcard = s->upcard;
    v->opp_card = s->opp_card;
    v->opp_n = s->opp_hand_n;
    for (i = 0; i < NUM_CARDS; i++) {
        switch (s->card_loc[i]) {
        case LOC_MINE: v->mine |= BIT(i); break;
        case LOC_PLAYED: case LOC_OPP_TRICK: v->gone |= BIT(i); break;
        case LOC_OPP_KNOWN: v->opp_known |= BIT(i); break;
        case LOC_UPCARD: break;
        default: v->unknown |= BIT(i); break;
        }
    }
    if (memory) memcpy(v->opp_void, s->opp_void, 4);
    else {
        /* a forgetful player treats played and known cards as unknown */
        v->unknown |= (v->gone | v->opp_known) & ~(s->opp_card != NO_CARD ? BIT(s->opp_card) : 0);
        v->gone = s->opp_card != NO_CARD ? BIT(s->opp_card) : 0;
        v->opp_known = 0;
    }
}

/* effective rank: promoted by higher cards of the suit already played */
static int eff_rank(const View *v, Card c)
{
    int s = CARD_SUIT(c), r = CARD_RANK(c), e = r, k;
    for (k = r + 1; k < 13; k++) if (v->gone & BIT(s * 13 + k)) e++;
    return e > 12 ? 12 : e;
}

static double worth(const View *v, Card c)
{
    int trump = CARD_SUIT(c) == v->trump;
    if (v->high) return eff_rank(v, c) + (trump ? 9.0 : 0.0);
    {
        int s = CARD_SUIT(c), r = CARD_RANK(c), e = r, k;
        for (k = 0; k < r; k++) if (v->gone & BIT(s * 13 + k)) e--;
        return (12 - e) - (trump ? 3.0 : 0.0);
    }
}

static double expected_unknown(const View *v)
{
    double sum = 0;
    int n = 0, c;
    for (c = 0; c < NUM_CARDS; c++)
        if (v->unknown & BIT(c)) { sum += worth(v, c); n++; }
    return n ? sum / n : 0.0;
}

static double pow_d(double b, int e) { double r = 1; while (e-- > 0) r *= b; return r; }

/* Probability that a led card wins the trick, assuming the opponent tries. */
static double lead_win_prob(const View *v, Card c)
{
    int s = CARD_SUIT(c), r, h_unk = 0, h_known = 0, u_s = 0, k_s = 0, u_t = 0, k_t = 0;
    int slots = v->opp_n - popc(v->opp_known), nunk = popc(v->unknown);
    double q = (nunk > 0 && slots > 0) ? (double)slots / nunk : 0.0, p_nohigh, p_void, p_trump;
    if (q > 1) q = 1;
    for (r = CARD_RANK(c) + 1; r < 13; r++) {
        if (v->unknown & BIT(s * 13 + r)) h_unk++;
        if (v->opp_known & BIT(s * 13 + r)) h_known++;
    }
    for (r = 0; r < 13; r++) {
        if (v->unknown & BIT(s * 13 + r)) u_s++;
        if (v->opp_known & BIT(s * 13 + r)) k_s++;
        if (v->unknown & BIT(v->trump * 13 + r)) u_t++;
        if (v->opp_known & BIT(v->trump * 13 + r)) k_t++;
    }
    if (v->opp_void[s] && k_s == 0) { h_unk = 0; u_s = 0; }
    p_nohigh = h_known ? 0.0 : pow_d(1 - q, h_unk);
    if (s == v->trump) return p_nohigh;
    p_void = (k_s > 0) ? 0.0 : (v->opp_void[s] ? 1.0 : pow_d(1 - q, u_s));
    p_trump = k_t > 0 ? 1.0 : 1 - pow_d(1 - q, u_t);
    return p_nohigh * (1 - p_void * p_trump);
}

static int must_follow_list(const View *v, Card *hand, int n, Card *out)
{
    int i, k = 0, has = 0, ls;
    if (v->opp_card == NO_CARD || v->relaxed) { memcpy(out, hand, (size_t)n); return n; }
    ls = CARD_SUIT(v->opp_card);
    for (i = 0; i < n; i++) if (CARD_SUIT(hand[i]) == ls) has = 1;
    for (i = 0; i < n; i++) if (!has || CARD_SUIT(hand[i]) == ls) out[k++] = hand[i];
    return k;
}

/* Is c the highest card of its suit not yet played (ignoring own cards)? */
static int is_master(const View *v, Card c)
{
    int s = CARD_SUIT(c), r;
    for (r = CARD_RANK(c) + 1; r < 13; r++) {
        Card h = (Card)(s * 13 + r);
        if (!(v->gone & BIT(h)) && !(v->mine & BIT(h))) return 0;
    }
    return 1;
}

/* Heuristic choice among the legal moves (preliminary and final phases). */
static Card heur_choose(const View *v, const Card *legal, int n)
{
    int i, best = 0;
    double bv = -1e9;
    if (n <= 0) return NO_CARD;
    if (n == 1) return legal[0];

    if (v->phase == PHASE_PRELIM) {
        double up = worth(v, v->upcard), E = expected_unknown(v);
        double bonus = v->all_tricks ? 3.0 : 0.3;
        int opp_wants = up > E;
        for (i = 0; i < n; i++) {
            Card c = legal[i];
            double val;
            if (v->opp_card == NO_CARD) {
                double p = lead_win_prob(v, c);
                if (!opp_wants && !v->all_tricks) p = 1 - (1 - p) * 0.35;
                val = -worth(v, c) + p * (up + bonus) + (1 - p) * E;
            } else {
                int wins = trick_winner(v->trump, v->opp_card, c);
                val = -worth(v, c) + (wins ? up + bonus : E);
            }
            val -= CARD_RANK(c) * 0.001; /* tie-break: lower card */
            if (val > bv) { bv = val; best = i; }
        }
        return legal[best];
    }

    /* final phase */
    if (v->high) {
        if (v->opp_card == NO_CARD) {
            /* lead a master in a side suit the opponent can still follow */
            for (i = 0; i < n; i++) {
                Card c = legal[i];
                int s = CARD_SUIT(c);
                double val = 0;
                if (is_master(v, c)) {
                    val = 50 + (s == v->trump ? -5 : 0) + (v->opp_void[s] ? -30 : 0);
                } else {
                    int len = 0, r;
                    for (r = 0; r < 13; r++) if (v->mine & BIT(s * 13 + r)) len++;
                    val = len * 2 - CARD_RANK(c) - (s == v->trump ? 8 : 0);
                }
                if (val > bv) { bv = val; best = i; }
            }
            return legal[best];
        } else {
            /* follow: cheapest winner, otherwise least valuable card */
            int found = -1;
            for (i = 0; i < n; i++) {
                if (trick_winner(v->trump, v->opp_card, legal[i])) {
                    if (found < 0 || worth(v, legal[i]) < worth(v, legal[found])) found = i;
                }
            }
            if (found >= 0) return legal[found];
            for (i = 0; i < n; i++) {
                double val = -worth(v, legal[i]);
                if (val > bv) { bv = val; best = i; }
            }
            return legal[best];
        }
    } else {
        /* low game: avoid tricks */
        if (v->opp_card == NO_CARD) {
            for (i = 0; i < n; i++) {
                double val = -lead_win_prob(v, legal[i]) * 20 - CARD_RANK(legal[i]) * 0.1;
                if (val > bv) { bv = val; best = i; }
            }
            return legal[best];
        } else {
            int found = -1;
            /* highest card that still loses */
            for (i = 0; i < n; i++)
                if (!trick_winner(v->trump, v->opp_card, legal[i])) {
                    int sc = CARD_RANK(legal[i]) + (CARD_SUIT(legal[i]) == v->trump ? 13 : 0);
                    if (found < 0 || sc > CARD_RANK(legal[found]) + (CARD_SUIT(legal[found]) == v->trump ? 13 : 0)) found = i;
                }
            if (found >= 0) return legal[found];
            /* forced to win: win with the highest, shedding danger */
            for (i = 0; i < n; i++) {
                double val = CARD_RANK(legal[i]);
                if (val > bv) { bv = val; best = i; }
            }
            return legal[best];
        }
    }
}

/* ------------------------------------------------------------------ */
/* Sampling the hidden cards consistently with the information state. */

typedef struct {
    HandState h;
    int me;
} World;

static int sample_world(const InfoState *s, Rng *rng, World *w)
{
    Card U[NUM_CARDS], elig[NUM_CARDS], rest[NUM_CARDS];
    int nu = 0, ne = 0, nr = 0, i, me = s->me, opp = OTHER(me), slots, hidden, known = 0;
    HandState *h = &w->h;

    memset(h, 0, sizeof(*h));
    w->me = me;
    for (i = 0; i < NUM_CARDS; i++) {
        if (s->card_loc[i] == LOC_UNKNOWN) U[nu++] = (Card)i;
        if (s->card_loc[i] == LOC_OPP_KNOWN) h->hand[opp][known++] = (Card)i;
    }
    slots = s->opp_hand_n - known;
    hidden = (s->phase == PHASE_PRELIM) ? s->stock_left - 1 : 0;
    if (slots < 0 || slots + hidden != nu) return 0;

    /* shuffle unknown pool */
    for (i = nu - 1; i > 0; i--) {
        int j = (int)rng_bounded(rng, (uint32_t)(i + 1));
        Card t = U[i]; U[i] = U[j]; U[j] = t;
    }
    for (i = 0; i < nu; i++) {
        if (s->opp_void[CARD_SUIT(U[i])]) rest[nr++] = U[i]; else elig[ne++] = U[i];
    }
    if (ne < slots) { /* inference impossible: ignore voids */
        memcpy(elig, U, (size_t)nu); ne = nu; nr = 0;
    }
    h->hand_n[opp] = (uint8_t)known;
    for (i = 0; i < slots; i++) h->hand[opp][h->hand_n[opp]++] = elig[i];
    for (i = slots; i < ne; i++) rest[nr++] = elig[i];
    /* re-shuffle remainder so void-suit cards are not bunched in the stock */
    for (i = nr - 1; i > 0; i--) {
        int j = (int)rng_bounded(rng, (uint32_t)(i + 1));
        Card t = rest[i]; rest[i] = rest[j]; rest[j] = t;
    }

    h->variant = s->variant;
    h->trump = s->trump;
    h->high_game = s->high_game;
    h->phase = s->phase;
    h->leader = s->leader;
    h->turn = s->turn;
    h->tricks_done = s->tricks_done;
    for (i = 0; i < 2; i++) { h->prelim_won[i] = s->prelim_won[i]; h->final_won[i] = s->final_won[i]; }
    h->hand_n[me] = s->hand_n;
    memcpy(h->hand[me], s->hand, s->hand_n);
    h->trick[0] = h->trick[1] = NO_CARD;
    h->trick[opp] = s->opp_card;
    if (s->phase == PHASE_PRELIM) {
        h->stock_pos = (uint8_t)(STOCK_SIZE - s->stock_left);
        h->stock[h->stock_pos] = s->upcard;
        for (i = 0; i < hidden; i++) h->stock[h->stock_pos + 1 + i] = rest[i];
    }
    return 1;
}

/* Build a View for a simulated player (knows own hand, played cards, upcard). */
static void view_from_world(const HandState *h, int p, uint64_t gone, View *v)
{
    int i;
    memset(v, 0, sizeof(*v));
    v->trump = h->trump;
    v->high = h->high_game;
    v->phase = h->phase;
    v->relaxed = (h->variant == VAR_RELAXED && h->phase == PHASE_PRELIM);
    v->all_tricks = (h->variant == VAR_ALL_TRICKS);
    v->upcard = hand_upcard(h);
    v->opp_card = h->trick[OTHER(p)];
    v->opp_n = h->hand_n[OTHER(p)];
    v->gone = gone;
    if (v->opp_card != NO_CARD) v->gone |= BIT(v->opp_card);
    for (i = 0; i < h->hand_n[p]; i++) v->mine |= BIT(h->hand[p][i]);
    v->unknown = ~(v->gone | v->mine) & ((1ULL << 52) - 1);
    if (v->upcard != NO_CARD) v->unknown &= ~BIT(v->upcard);
}

static uint64_t gone_mask_of(const InfoState *s)
{
    uint64_t g = 0;
    int i;
    for (i = 0; i < NUM_CARDS; i++)
        if (s->card_loc[i] == LOC_PLAYED || s->card_loc[i] == LOC_OPP_TRICK) g |= BIT(i);
    return g;
}

static void dd_from_world(const HandState *h, int me, DDPosition *p)
{
    int i, opp = OTHER(me);
    memset(p, 0, sizeof(*p));
    for (i = 0; i < h->hand_n[me]; i++) p->hand[0] |= BIT(h->hand[me][i]);
    for (i = 0; i < h->hand_n[opp]; i++) p->hand[1] |= BIT(h->hand[opp][i]);
    p->trump = h->trump;
    p->high = h->high_game;
    p->leader = (h->leader == me) ? 0 : 1;
    p->led = h->trick[opp] != NO_CARD && h->leader == opp ? h->trick[opp] : NO_CARD;
}

/* Play the world out to the end. Returns value from me's perspective. */
static double rollout(World *w, uint64_t gone, int dd_endgame)
{
    HandState *h = &w->h;
    int me = w->me, opp = OTHER(me), safety = 80;
    while (h->phase != PHASE_DONE && safety-- > 0) {
        if (hand_trick_complete(h)) {
            TrickResult tr;
            gone |= BIT(h->trick[0]) | BIT(h->trick[1]);
            hand_resolve_trick(h, &tr);
            continue;
        }
        if (h->phase == PHASE_FINAL && dd_endgame && h->trick[0] == NO_CARD && h->trick[1] == NO_CARD) {
            DDPosition p;
            int mine;
            dd_from_world(h, me, &p);
            mine = dd_value(&p);
            h->final_won[me] = (uint8_t)(h->final_won[me] + mine);
            h->final_won[opp] = (uint8_t)(h->final_won[opp] + (TOTAL_TRICKS - h->tricks_done - mine));
            h->phase = PHASE_DONE;
            break;
        }
        {
            Card legal[HAND_SIZE];
            View v;
            int n, p = h->turn;
            Card c;
            view_from_world(h, p, gone, &v);
            {
                Card hand[HAND_SIZE];
                memcpy(hand, h->hand[p], h->hand_n[p]);
                n = must_follow_list(&v, hand, h->hand_n[p], legal);
            }
            c = heur_choose(&v, legal, n);
            if (hand_play(h, p, c) != PLAY_OK) return 0; /* should not happen */
        }
    }
    {
        int a, b;
        if (h->variant == VAR_ALL_TRICKS) {
            a = h->prelim_won[me] + h->final_won[me];
            b = h->prelim_won[opp] + h->final_won[opp];
        } else {
            a = h->final_won[me];
            b = h->final_won[opp];
        }
        return h->high_game ? (double)(a - b) : (double)(b - a);
    }
}

static Card monte_carlo(const InfoState *s, const Card *legal, int n, Rng *rng,
                        int time_ms, int dd_endgame, Card fallback)
{
    double sum[HAND_SIZE] = {0};
    int samples = 0, i, best = -1;
    uint64_t deadline = ai_clock_ms() + (uint64_t)time_ms;
    uint64_t gone = gone_mask_of(s);
    int max_samples = g_fixed_samples ? g_fixed_samples : 4000;

    if (n <= 1) return n ? legal[0] : NO_CARD;
    while (samples < max_samples) {
        World base;
        if (!sample_world(s, rng, &base)) break;
        for (i = 0; i < n; i++) {
            World w = base;
            if (hand_play(&w.h, s->me, legal[i]) != PLAY_OK) continue;
            sum[i] += rollout(&w, gone, dd_endgame);
        }
        samples++;
        if (!g_fixed_samples && samples >= 6 && ai_clock_ms() > deadline) break;
    }
    if (samples == 0) return fallback;
    for (i = 0; i < n; i++) {
        double bias = (legal[i] == fallback) ? 0.25 : 0.0; /* prefer heuristic on near-ties */
        if (best < 0 || sum[i] + bias * samples > sum[best] + ((legal[best] == fallback) ? 0.25 : 0.0) * samples)
            best = i;
    }
    return legal[best];
}

/* Final phase: everything is known by counting. */
static void final_position(const InfoState *s, DDPosition *p)
{
    int i;
    memset(p, 0, sizeof(*p));
    for (i = 0; i < NUM_CARDS; i++) {
        if (s->card_loc[i] == LOC_MINE) p->hand[0] |= BIT(i);
        else if (s->card_loc[i] == LOC_UNKNOWN || s->card_loc[i] == LOC_OPP_KNOWN) p->hand[1] |= BIT(i);
    }
    p->trump = s->trump;
    p->high = s->high_game;
    p->leader = (s->leader == s->me) ? 0 : 1;
    p->led = s->opp_card;
}

/* ------------------------------------------------------------------ */

static void name_card(Card c, char *buf, int n)
{
    snprintf(buf, (size_t)n, "%s OF %s", rank_name(CARD_RANK(c)), suit_name(CARD_SUIT(c)));
}

static void explain(const InfoState *s, const View *v, Card c, const DDResult *dd, AiAdvice *adv)
{
    char cn[40], un[40];
    name_card(c, cn, sizeof cn);
    snprintf(adv->line1, sizeof adv->line1, "THE COMPUTER RECOMMENDS THE %s.", cn);
    adv->analysed_tricks = -1;
    if (s->phase == PHASE_PRELIM) {
        double up = worth(v, s->upcard), E = expected_unknown(v);
        int good = up > E + 1.5;
        name_card(s->upcard, un, sizeof un);
        if (s->opp_card == NO_CARD) {
            double p = lead_win_prob(v, c);
            if (good && p >= 0.55)
                snprintf(adv->line2, sizeof adv->line2, "THE %s IS WORTH WINNING. LEAD A LIKELY WINNER.", un);
            else if (good)
                snprintf(adv->line2, sizeof adv->line2, "THE EXPOSED CARD IS GOOD, BUT YOUR SURE WINNERS ARE WORTH MORE.");
            else if (v->high)
                snprintf(adv->line2, sizeof adv->line2, "THE EXPOSED STOCK CARD IS WEAK. SAVE YOUR HIGH CARDS FOR A BETTER OPPORTUNITY.");
            else
                snprintf(adv->line2, sizeof adv->line2, "THE EXPOSED CARD WOULD HURT A LOW ENDGAME. LEAD A CARD YOU CAN SPARE.");
        } else {
            int wins = trick_winner(s->trump, s->opp_card, c);
            int could = 0, i, follows = 0;
            Card legal[HAND_SIZE];
            int n = info_legal_moves(s, legal);
            for (i = 0; i < n; i++) {
                if (trick_winner(s->trump, s->opp_card, legal[i])) could = 1;
                if (CARD_SUIT(legal[i]) == CARD_SUIT(s->opp_card)) follows = 1;
            }
            if (wins && CARD_SUIT(c) == s->trump && CARD_SUIT(s->opp_card) != s->trump)
                snprintf(adv->line2, sizeof adv->line2, "YOU HAVE NO %s. TRUMP IN TO WIN THE %s.", suit_name(CARD_SUIT(s->opp_card)), un);
            else if (wins)
                snprintf(adv->line2, sizeof adv->line2, "WIN AS CHEAPLY AS POSSIBLE. THE %s IS WORTH HAVING.", un);
            else if (could)
                snprintf(adv->line2, sizeof adv->line2, "LET THIS TRICK GO. THE CONCEALED CARD SHOULD BE AS USEFUL AS THE %s.", un);
            else if (follows)
                snprintf(adv->line2, sizeof adv->line2, "YOU CANNOT WIN THIS TRICK, SO PLAY YOUR LEAST USEFUL CARD.");
            else
                snprintf(adv->line2, sizeof adv->line2, "YOU HAVE NO %s. DISCARD A CARD YOU WILL NOT NEED IN THE ENDGAME.", suit_name(CARD_SUIT(s->opp_card)));
        }
    } else {
        int left = s->hand_n;
        if (dd && dd->complete) {
            adv->analysed_tricks = dd->value;
            if (s->high_game)
                snprintf(adv->line2, sizeof adv->line2, "BY COUNTING CARDS, THIS PLAY WINS %d OF THE REMAINING %d TRICKS.", dd->value, left);
            else
                snprintf(adv->line2, sizeof adv->line2, "BY COUNTING CARDS, THIS PLAY TAKES ONLY %d OF THE REMAINING %d TRICKS.", dd->value, left);
        } else if (s->opp_card == NO_CARD && is_master(v, c))
            snprintf(adv->line2, sizeof adv->line2, "THE %s IS THE HIGHEST %s LEFT. CASH YOUR WINNERS.", cn, suit_name_singular(CARD_SUIT(c)));
        else
            snprintf(adv->line2, sizeof adv->line2, "COUNT THE CARDS: YOUR OPPONENT HOLDS EVERY CARD YOU HAVE NOT SEEN.");
    }
}

static Card choose_internal(const InfoState *s, int level, Rng *rng, AiAdvice *adv, int for_hint)
{
    Card legal[HAND_SIZE], c, h;
    int n = info_legal_moves(s, legal);
    View v;
    DDResult dd;
    int have_dd = 0;

    if (adv) memset(adv, 0, sizeof(*adv));
    if (n == 0) return NO_CARD;

    view_from_info(s, level >= AI_INTERMEDIATE, &v);
    h = heur_choose(&v, legal, n);
    c = h;

    switch (level) {
    case AI_BEGINNER:
        if (rng_bounded(rng, 100) < 30) c = legal[rng_bounded(rng, (uint32_t)n)];
        break;
    case AI_INTERMEDIATE:
        if (s->phase == PHASE_FINAL && s->hand_n <= 6) {
            DDPosition p;
            final_position(s, &p);
            if (dd_search(&p, ai_time_limit(level, s->phase), &dd) && dd.complete) { c = dd.best; have_dd = 1; }
        }
        break;
    default: /* advanced, expert */
        if (s->phase == PHASE_FINAL) {
            DDPosition p;
            final_position(s, &p);
            if (dd_search(&p, ai_time_limit(level, s->phase), &dd)) { c = dd.best; have_dd = 1; }
        } else {
            int dd_end = 0; /* exact search inside rollouts is too slow to help */
            c = monte_carlo(s, legal, n, rng, ai_time_limit(level, s->phase), dd_end, h);
        }
        break;
    }
    if (adv) {
        View ve;
        view_from_info(s, 1, &ve);
        adv->card = c;
        explain(s, &ve, c, have_dd ? &dd : NULL, adv);
    }
    (void)for_hint;
    return c;
}

Card ai_choose(const InfoState *s, int level, Rng *rng, AiAdvice *advice)
{
    return choose_internal(s, level, rng, advice, 0);
}

Card ai_hint(const InfoState *s, Rng *rng, AiAdvice *advice)
{
    return choose_internal(s, AI_ADVANCED, rng, advice, 1);
}
