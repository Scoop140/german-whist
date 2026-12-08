/* ai_search.c - final-phase adversarial search */
#include "ai_search.h"
#include <string.h>

#ifdef _WIN32
#include <windows.h>
uint64_t ai_clock_ms(void) { return (uint64_t)GetTickCount64(); }
#else
#include <time.h>
uint64_t ai_clock_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)(ts.tv_nsec / 1000000);
}
#endif

#define SUITMASK(s) (0x1FFFULL << (13 * (s)))
#define BIT(c)      (1ULL << (c))
#define TT_BITS     20
#define TT_SIZE     (1u << TT_BITS)

enum { TT_EXACT = 1, TT_LOWER = 2, TT_UPPER = 3 };

typedef struct {
    uint64_t k0, k1;
    uint32_t gen;
    int8_t   depth;
    int8_t   value;
    uint8_t  flag;
    uint8_t  leader;
} TTEntry;

/* The transposition table is a fixed static cache.  Only one search runs at
   a time (the computer thinks only on its own turn and hints only on the
   player's turn), so a single table suffices. */
static TTEntry g_tt[TT_SIZE];
static uint32_t g_tt_gen = 0;

typedef struct {
    int      trump;
    int      maxp;      /* relative player who maximises player 0's tricks */
    uint64_t deadline;  /* 0 = none */
    long     nodes;
    int      abort;
} Ctx;

static int popc(uint64_t x) { return __builtin_popcountll(x); }

static uint32_t tt_index(uint64_t a, uint64_t b, int leader)
{
    uint64_t h = a * 0x9E3779B97F4A7C15ULL ^ (b + 0x632BE59BD9B4E019ULL + (a << 6) + (a >> 2));
    h ^= (uint64_t)leader * 0xD6E8FEB86659FD93ULL;
    h ^= h >> 29;
    h *= 0xBF58476D1CE4E5B9ULL;
    h ^= h >> 32;
    return (uint32_t)(h & (TT_SIZE - 1));
}

static int winner_of(int trump, Card lead, Card fol)
{
    int ls = CARD_SUIT(lead), fs = CARD_SUIT(fol);
    if (ls == fs) return CARD_RANK(fol) > CARD_RANK(lead);
    return fs == trump;
}

/* One representative per run of touching cards held by the same player
   (cards between them that have already been played do not separate them). */
static int gen_reps(uint64_t own, uint64_t other, Card *out)
{
    int n = 0, s, r;
    for (s = 0; s < 4; s++) {
        int prev_own = 0;
        for (r = 12; r >= 0; r--) {
            int c = s * 13 + r;
            if (own & BIT(c)) {
                if (!prev_own) out[n++] = (Card)c;
                prev_own = 1;
            } else if (other & BIT(c)) {
                prev_own = 0;
            }
        }
    }
    return n;
}

/* Static estimate used only when a depth limit is reached. */
static int estimate(uint64_t h0, uint64_t h1)
{
    int s, r, sure[2] = {0, 0}, n = popc(h0), e;
    for (s = 0; s < 4; s++) {
        int owner = -1;
        for (r = 12; r >= 0; r--) {
            int c = s * 13 + r, o = -1;
            if (h0 & BIT(c)) o = 0; else if (h1 & BIT(c)) o = 1;
            if (o < 0) continue;
            if (owner < 0) owner = o;
            if (o != owner) break;
            sure[o]++;
        }
    }
    if (sure[0] > n) sure[0] = n;
    if (sure[1] > n - sure[0]) sure[1] = n - sure[0];
    e = sure[0] + (n - sure[0] - sure[1]) / 2;
    return e;
}

static int lead_node(Ctx *x, uint64_t h0, uint64_t h1, int leader, int alpha, int beta, int depth);

static int follow_node(Ctx *x, uint64_t h0, uint64_t h1, int leader, Card lead,
                       int alpha, int beta, int depth)
{
    int f = 1 - leader, ismax = (f == x->maxp), i, n, best;
    uint64_t fh = f ? h1 : h0, lh = f ? h0 : h1, sm = SUITMASK(CARD_SUIT(lead)), pool;
    Card mv[13], win[13], lose[13];
    int nw = 0, nl = 0;

    pool = (fh & sm) ? (fh & sm) : fh;
    n = gen_reps(pool, lh, mv);
    /* order: cheapest winners first, then losers from the bottom */
    for (i = 0; i < n; i++) {
        if (winner_of(x->trump, lead, mv[i])) win[nw++] = mv[i]; else lose[nl++] = mv[i];
    }
    n = 0;
    for (i = nw - 1; i >= 0; i--) mv[n++] = win[i];   /* reps come high-to-low */
    for (i = nl - 1; i >= 0; i--) mv[n++] = lose[i];

    best = ismax ? -1 : 99;
    for (i = 0; i < n; i++) {
        Card F = mv[i];
        uint64_t n0 = h0, n1 = h1;
        int w, w0, v;
        if (f == 0) n0 &= ~BIT(F); else n1 &= ~BIT(F);
        w = winner_of(x->trump, lead, F) ? f : leader;
        w0 = (w == 0);
        v = w0 + lead_node(x, n0, n1, w, alpha - w0, beta - w0, depth - 1);
        if (x->abort) return 0;
        if (ismax) {
            if (v > best) best = v;
            if (best > alpha) alpha = best;
        } else {
            if (v < best) best = v;
            if (best < beta) beta = best;
        }
        if (alpha >= beta) break;
    }
    return best;
}

static int lead_node(Ctx *x, uint64_t h0, uint64_t h1, int leader, int alpha, int beta, int depth)
{
    int n = popc(h0), ismax = (leader == x->maxp), i, nm, best, a0 = alpha, b0 = beta;
    uint64_t lh = leader ? h1 : h0, oh = leader ? h0 : h1;
    Card mv[13];
    TTEntry *e;
    uint32_t idx;

    if (n == 0) return 0;
    if (depth <= 0) return estimate(h0, h1);
    x->nodes++;
    if (x->deadline && (x->nodes & 1023) == 0 && ai_clock_ms() > x->deadline) {
        x->abort = 1;
        return 0;
    }
    idx = tt_index(h0, h1, leader);
    e = &g_tt[idx];
    if (e->gen == g_tt_gen && e->k0 == h0 && e->k1 == h1 && e->leader == leader &&
        (e->depth >= depth || e->depth >= n)) {
        if (e->flag == TT_EXACT) return e->value;
        if (e->flag == TT_LOWER && e->value > alpha) alpha = e->value;
        if (e->flag == TT_UPPER && e->value < beta) beta = e->value;
        if (alpha >= beta) return e->value;
    }

    nm = gen_reps(lh, oh, mv);
    /* order: suit tops (likely winners) first, keep others high to low */
    {
        Card ord[13];
        int k = 0, j;
        for (j = 0; j < nm; j++) {
            int s = CARD_SUIT(mv[j]), r, top = 1;
            for (r = CARD_RANK(mv[j]) + 1; r < 13; r++)
                if (oh & BIT(s * 13 + r)) { top = 0; break; }
            if (top) ord[k++] = mv[j];
        }
        for (j = 0; j < nm; j++) {
            int s = CARD_SUIT(mv[j]), r, top = 1;
            for (r = CARD_RANK(mv[j]) + 1; r < 13; r++)
                if (oh & BIT(s * 13 + r)) { top = 0; break; }
            if (!top) ord[k++] = mv[j];
        }
        for (j = 0; j < k; j++) mv[j] = ord[j];
    }

    best = ismax ? -1 : 99;
    for (i = 0; i < nm; i++) {
        Card L = mv[i];
        uint64_t n0 = h0, n1 = h1;
        int v;
        if (leader == 0) n0 &= ~BIT(L); else n1 &= ~BIT(L);
        v = follow_node(x, n0, n1, leader, L, alpha, beta, depth);
        if (x->abort) return 0;
        if (ismax) {
            if (v > best) best = v;
            if (best > alpha) alpha = best;
        } else {
            if (v < best) best = v;
            if (best < beta) beta = best;
        }
        if (alpha >= beta) break;
    }

    e->k0 = h0; e->k1 = h1; e->leader = (uint8_t)leader;
    e->gen = g_tt_gen; e->depth = (int8_t)depth; e->value = (int8_t)best;
    if (best <= a0) e->flag = TT_UPPER;
    else if (best >= b0) e->flag = TT_LOWER;
    else e->flag = TT_EXACT;
    return best;
}

/* Value of one root move for player 0 within a window. */
static int root_move_value(Ctx *x, const DDPosition *p, Card m, int depth, int alpha, int beta)
{
    uint64_t h0 = p->hand[0] & ~BIT(m), h1 = p->hand[1];
    if (p->led != NO_CARD) {
        int w0 = winner_of(p->trump, p->led, m) ? 1 : 0; /* player 0 follows */
        return w0 + lead_node(x, h0, h1, w0 ? 0 : 1, alpha - w0, beta - w0, depth - 1);
    }
    return follow_node(x, h0, h1, 0, m, alpha, beta, depth);
}

/* Root node with a window; returns value and best move for player 0. */
static int root_search(Ctx *x, const DDPosition *p, const Card *mv, int nm, int depth,
                       int alpha, int beta, int *best_i)
{
    int ismax = (x->maxp == 0), i, best = ismax ? -1 : 99;
    *best_i = 0;
    for (i = 0; i < nm; i++) {
        int v = root_move_value(x, p, mv[i], depth, alpha, beta);
        if (x->abort) return 0;
        if (ismax ? v > best : v < best) { best = v; *best_i = i; }
        if (ismax) { if (best > alpha) alpha = best; }
        else { if (best < beta) beta = best; }
        if (alpha >= beta) break;
    }
    return best;
}

/* Exact value by null-window bisection (each probe asks "value >= k?"). */
static int root_exact(Ctx *x, const DDPosition *p, const Card *mv, int nm, int depth, int n, int *best_i)
{
    int lo = 0, hi = n, bi = 0, ismax = (x->maxp == 0);
    *best_i = 0;
    while (lo < hi) {
        int mid = (lo + hi + 1) / 2, v;
        v = root_search(x, p, mv, nm, depth, mid - 1, mid, &bi);
        if (x->abort) return -1;
        if (v >= mid) { lo = mid; if (ismax) *best_i = bi; }
        else { hi = mid - 1; if (!ismax) *best_i = bi; }
    }
    return lo;
}

int dd_search(const DDPosition *p, int time_ms, DDResult *res)
{
    Ctx x;
    Card mv[13];
    int nm = 0, i, depth, n = popc(p->hand[0]);
    uint64_t sm;

    memset(res, 0, sizeof(*res));
    res->best = NO_CARD;
    if (n == 0) return 0;
    if (p->led == NO_CARD && p->leader != 0) return 0;

    sm = (p->led != NO_CARD) ? SUITMASK(CARD_SUIT(p->led)) : 0;
    {
        uint64_t pool = p->hand[0];
        if (sm && (pool & sm)) pool &= sm;
        for (i = 0; i < 52; i++) if (pool & BIT(i)) mv[nm++] = (Card)i;
    }
    res->move_count = nm;
    memcpy(res->moves, mv, (size_t)nm);

    memset(&x, 0, sizeof(x));
    x.trump = p->trump;
    x.maxp = p->high ? 0 : 1;
    x.deadline = time_ms > 0 ? ai_clock_ms() + (uint64_t)time_ms : 0;
    g_tt_gen++;
    if (g_tt_gen == 0) { memset(g_tt, 0, sizeof(g_tt)); g_tt_gen = 1; }

    /* iterative deepening: shallow passes give a fallback move if time runs
       out; the final pass searches to the end of the hand */
    depth = n <= 4 ? n : 2;
    for (;;) {
        int bi, v = root_exact(&x, p, mv, nm, depth, n, &bi);
        if (x.abort || v < 0) break;
        res->best = mv[bi];
        res->value = v;
        res->depth_done = depth;
        if (depth == n) { res->complete = 1; break; }
        depth += 3;
        if (depth > n) depth = n;
    }
    res->nodes = x.nodes;
    if (res->best == NO_CARD) res->best = mv[0];
    return 1;
}

int dd_value(const DDPosition *p)
{
    DDResult r;
    dd_search(p, 0, &r);
    return r.value;
}
