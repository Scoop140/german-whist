/* cards.c - deck handling and random numbers */
#include "cards.h"
#include <stdio.h>
#include <string.h>

void rng_seed(Rng *r, uint64_t seed, uint64_t stream)
{
    r->state = 0u;
    r->inc = (stream << 1u) | 1u;
    rng_next(r);
    r->state += seed;
    rng_next(r);
}

uint32_t rng_next(Rng *r)
{
    uint64_t old = r->state;
    uint32_t xorshifted, rot;
    r->state = old * 6364136223846793005ULL + r->inc;
    xorshifted = (uint32_t)(((old >> 18u) ^ old) >> 27u);
    rot = (uint32_t)(old >> 59u);
    return (xorshifted >> rot) | (xorshifted << ((32u - rot) & 31u));
}

/* Rejection sampling: discards the biased low region so every value is
   equally likely. */
uint32_t rng_bounded(Rng *r, uint32_t bound)
{
    uint32_t threshold, v;
    if (bound <= 1) return 0;
    threshold = (uint32_t)(-bound) % bound;
    for (;;) {
        v = rng_next(r);
        if (v >= threshold) return v % bound;
    }
}

void deck_init(Deck *d)
{
    int i;
    for (i = 0; i < NUM_CARDS; i++) d->cards[i] = (Card)i;
    d->count = NUM_CARDS;
}

void deck_shuffle(Deck *d, Rng *r)
{
    int i;
    for (i = d->count - 1; i > 0; i--) {
        int j = (int)rng_bounded(r, (uint32_t)(i + 1));
        Card t = d->cards[i];
        d->cards[i] = d->cards[j];
        d->cards[j] = t;
    }
}

int deck_is_complete(const Deck *d)
{
    int seen[NUM_CARDS] = {0};
    int i;
    if (d->count != NUM_CARDS) return 0;
    for (i = 0; i < NUM_CARDS; i++) {
        if (d->cards[i] >= NUM_CARDS || seen[d->cards[i]]) return 0;
        seen[d->cards[i]] = 1;
    }
    return 1;
}

static const char *RANK_NAMES[13] = {
    "TWO", "THREE", "FOUR", "FIVE", "SIX", "SEVEN", "EIGHT",
    "NINE", "TEN", "JACK", "QUEEN", "KING", "ACE"
};
static const char *RANK_SHORT[13] = {
    "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A"
};
static const char *SUIT_NAMES[4] = { "CLUBS", "DIAMONDS", "HEARTS", "SPADES" };
static const char *SUIT_SING[4] = { "CLUB", "DIAMOND", "HEART", "SPADE" };

const char *rank_name(int rank) { return (rank >= 0 && rank < 13) ? RANK_NAMES[rank] : "?"; }
const char *rank_short(int rank) { return (rank >= 0 && rank < 13) ? RANK_SHORT[rank] : "?"; }
const char *suit_name(int suit) { return (suit >= 0 && suit < 4) ? SUIT_NAMES[suit] : "?"; }
const char *suit_name_singular(int suit) { return (suit >= 0 && suit < 4) ? SUIT_SING[suit] : "?"; }

void card_long_name(Card c, char *buf, int n)
{
    if (c >= NUM_CARDS) { snprintf(buf, (size_t)n, "NO CARD"); return; }
    snprintf(buf, (size_t)n, "THE %s OF %s", rank_name(CARD_RANK(c)), suit_name(CARD_SUIT(c)));
}

void card_short_name(Card c, char *buf, int n)
{
    static const char SL[4] = { 'C', 'D', 'H', 'S' };
    if (c >= NUM_CARDS) { snprintf(buf, (size_t)n, "--"); return; }
    snprintf(buf, (size_t)n, "%s%c", rank_short(CARD_RANK(c)), SL[CARD_SUIT(c)]);
}
