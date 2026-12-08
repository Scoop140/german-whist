/* cards.h - card representation, deck, pseudorandom numbers, shuffle */
#ifndef GW_CARDS_H
#define GW_CARDS_H

#include <stdint.h>

/* A card is 0..51: suit * 13 + rank.  Rank 0 = deuce ... rank 12 = ace. */
typedef uint8_t Card;
#define NO_CARD   ((Card)0xFF)
#define NUM_CARDS 52
#define CARD_SUIT(c) ((int)(c) / 13)
#define CARD_RANK(c) ((int)(c) % 13)
#define MAKE_CARD(s, r) ((Card)((s) * 13 + (r)))

enum { CLUBS = 0, DIAMONDS = 1, HEARTS = 2, SPADES = 3 };
enum { RANK_2 = 0, RANK_10 = 8, RANK_J = 9, RANK_Q = 10, RANK_K = 11, RANK_A = 12 };

#define SUIT_IS_RED(s) ((s) == DIAMONDS || (s) == HEARTS)

typedef struct {
    Card cards[NUM_CARDS];
    int  count;
} Deck;

/* PCG32 generator (O'Neill), small state that can be saved and restored. */
typedef struct {
    uint64_t state;
    uint64_t inc;
} Rng;

void     rng_seed(Rng *r, uint64_t seed, uint64_t stream);
uint32_t rng_next(Rng *r);
uint32_t rng_bounded(Rng *r, uint32_t bound); /* unbiased, 0..bound-1 */

void deck_init(Deck *d);                 /* ordered 52 cards */
void deck_shuffle(Deck *d, Rng *r);      /* Fisher-Yates */
int  deck_is_complete(const Deck *d);    /* exactly one of each card */

const char *rank_name(int rank);         /* "TWO" ... "ACE" */
const char *rank_short(int rank);        /* "2" ... "10", "J", "Q", "K", "A" */
const char *suit_name(int suit);         /* "CLUBS" ... */
const char *suit_name_singular(int suit);/* "CLUB" ... */
void card_long_name(Card c, char *buf, int n);  /* "THE ACE OF HEARTS" */
void card_short_name(Card c, char *buf, int n); /* "AH", "10C" */

#endif
