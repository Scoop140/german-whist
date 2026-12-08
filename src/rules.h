/* rules.h - German Whist rules engine (no graphics dependencies) */
#ifndef GW_RULES_H
#define GW_RULES_H

#include "cards.h"

#define PLAYER_HUMAN 0
#define PLAYER_CPU   1
#define OTHER(p)     (1 - (p))

#define HAND_SIZE    13
#define STOCK_SIZE   26
#define TOTAL_TRICKS 26

typedef enum {
    VAR_TRADITIONAL = 0,  /* only final 13 tricks count, follow suit always */
    VAR_ALL_TRICKS,       /* all 26 tricks count, 13-13 is a draw */
    VAR_RELAXED,          /* any card may be played in the preliminary phase */
    VAR_HIGH_LOW,         /* colour of first exposed card: red high, black low */
    VAR_COUNT
} RuleVariant;

enum { PHASE_PRELIM = 1, PHASE_FINAL = 2, PHASE_DONE = 3 };

/* Reasons a play can be refused */
enum {
    PLAY_OK = 0,
    PLAY_NOT_YOUR_TURN,
    PLAY_NOT_IN_HAND,
    PLAY_MUST_FOLLOW,
    PLAY_HAND_OVER
};

typedef struct {
    uint8_t variant;
    uint8_t dealer;
    uint8_t trump;
    uint8_t high_game;        /* 1: aim to win final tricks; 0: avoid them */
    Card    trump_card;       /* original exposed card (sets trump) */
    uint8_t cut_point;

    Card    hand[2][HAND_SIZE];
    uint8_t hand_n[2];

    Card    stock[STOCK_SIZE]; /* stock[stock_pos] is the exposed card */
    uint8_t stock_pos;

    uint8_t phase;
    uint8_t leader;
    uint8_t turn;
    Card    trick[2];          /* cards on the current trick, by player */
    uint8_t tricks_done;
    uint8_t prelim_won[2];
    uint8_t final_won[2];

    /* history of completed tricks */
    Card    hist_card[TOTAL_TRICKS][2];
    uint8_t hist_leader[TOTAL_TRICKS];
    uint8_t hist_winner[TOTAL_TRICKS];
    Card    exposed[HAND_SIZE];   /* exposed stock card contested in trick i */
    Card    concealed[HAND_SIZE]; /* concealed card received by loser (private) */
} HandState;

typedef struct {
    int  winner;
    Card winner_drew;   /* NO_CARD in final phase */
    Card loser_drew;
    int  phase_changed; /* stock just ran out */
    int  hand_over;
} TrickResult;

/* Where a card is, as far as one player can legitimately know. */
enum {
    LOC_UNKNOWN = 0,   /* opponent's hand or concealed stock */
    LOC_MINE,
    LOC_PLAYED,
    LOC_OPP_KNOWN,     /* in opponent's hand, known (won from the stock) */
    LOC_UPCARD,        /* exposed stock card */
    LOC_OPP_TRICK      /* opponent's card on the current trick */
};

/* Information state: everything one player may legitimately know.
   The computer opponent and the hint system receive only this. */
typedef struct {
    uint8_t me;
    uint8_t variant;
    uint8_t phase;
    uint8_t trump;
    uint8_t high_game;
    uint8_t leader;
    uint8_t turn;
    uint8_t tricks_done;
    uint8_t stock_left;      /* cards still in stock, including exposed card */
    Card    hand[HAND_SIZE];
    uint8_t hand_n;
    uint8_t opp_hand_n;
    Card    opp_card;        /* opponent's card on the current trick */
    Card    upcard;
    uint8_t card_loc[NUM_CARDS];
    uint8_t opp_void[4];     /* opponent proven void in suit since last unseen draw */
    uint8_t prelim_won[2];   /* indexed by absolute player */
    uint8_t final_won[2];
} InfoState;

const char *variant_name(int v);
const char *variant_short(int v);

int  trick_winner(int trump, Card lead, Card follow); /* 0 = leader wins, 1 = follower */
void hand_deal(HandState *h, int variant, int dealer, const Deck *shuffled, int cut_point);
int  hand_follow_required(const HandState *h);
int  hand_check_play(const HandState *h, int player, Card c);
int  hand_legal_moves(const HandState *h, int player, Card *out);
int  hand_play(HandState *h, int player, Card c);
int  hand_trick_complete(const HandState *h);
void hand_resolve_trick(HandState *h, TrickResult *res);
int  hand_has_card(const HandState *h, int player, Card c);
int  hand_check_integrity(const HandState *h); /* 1 if all 52 cards accounted once */
Card hand_upcard(const HandState *h);
int  hand_stock_left(const HandState *h);

void make_info(const HandState *h, int player, InfoState *info);
int  info_legal_moves(const InfoState *s, Card *out);

/* Cutting for first deal: returns 0 or 1 = dealer; fills cut cards */
int  cut_for_deal(Rng *r, Card *human_cut, Card *cpu_cut);

#endif
