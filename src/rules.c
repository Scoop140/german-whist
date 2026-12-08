/* rules.c - German Whist rules engine */
#include "rules.h"
#include <string.h>

static const char *VAR_NAMES[VAR_COUNT] = {
    "TRADITIONAL GERMAN WHIST",
    "ALL-TRICKS GERMAN WHIST",
    "RELAXED FOLLOWING OF SUIT",
    "HIGH-LOW GERMAN WHIST"
};
static const char *VAR_SHORT[VAR_COUNT] = { "TRADITIONAL", "ALL TRICKS", "RELAXED", "HIGH-LOW" };

const char *variant_name(int v) { return (v >= 0 && v < VAR_COUNT) ? VAR_NAMES[v] : "?"; }
const char *variant_short(int v) { return (v >= 0 && v < VAR_COUNT) ? VAR_SHORT[v] : "?"; }

int trick_winner(int trump, Card lead, Card follow)
{
    int ls = CARD_SUIT(lead), fs = CARD_SUIT(follow);
    if (ls == fs) return CARD_RANK(follow) > CARD_RANK(lead) ? 1 : 0;
    if (fs == trump) return 1;
    return 0;
}

void hand_deal(HandState *h, int variant, int dealer, const Deck *shuffled, int cut_point)
{
    Card order[NUM_CARDS];
    int i, nondealer = OTHER(dealer);

    memset(h, 0, sizeof(*h));
    if (cut_point < 0 || cut_point >= NUM_CARDS) cut_point = 0;
    for (i = 0; i < NUM_CARDS; i++) order[i] = shuffled->cards[(i + cut_point) % NUM_CARDS];

    h->variant = (uint8_t)variant;
    h->dealer = (uint8_t)dealer;
    h->cut_point = (uint8_t)cut_point;
    for (i = 0; i < 2 * HAND_SIZE; i++) {
        int p = (i % 2 == 0) ? nondealer : dealer; /* non-dealer receives first */
        h->hand[p][h->hand_n[p]++] = order[i];
    }
    for (i = 0; i < STOCK_SIZE; i++) h->stock[i] = order[2 * HAND_SIZE + i];
    h->stock_pos = 0;
    h->trump_card = h->stock[0];
    h->trump = (uint8_t)CARD_SUIT(h->trump_card);
    h->high_game = (variant == VAR_HIGH_LOW) ? (uint8_t)SUIT_IS_RED(h->trump) : 1;
    h->phase = PHASE_PRELIM;
    h->leader = (uint8_t)nondealer;
    h->turn = (uint8_t)nondealer;
    h->trick[0] = h->trick[1] = NO_CARD;
    for (i = 0; i < HAND_SIZE; i++) h->exposed[i] = h->concealed[i] = NO_CARD;
    for (i = 0; i < TOTAL_TRICKS; i++) h->hist_card[i][0] = h->hist_card[i][1] = NO_CARD;
}

Card hand_upcard(const HandState *h)
{
    return (h->phase == PHASE_PRELIM && h->stock_pos < STOCK_SIZE) ? h->stock[h->stock_pos] : NO_CARD;
}

int hand_stock_left(const HandState *h)
{
    return h->phase == PHASE_PRELIM ? STOCK_SIZE - h->stock_pos : 0;
}

int hand_has_card(const HandState *h, int player, Card c)
{
    int i;
    for (i = 0; i < h->hand_n[player]; i++)
        if (h->hand[player][i] == c) return 1;
    return 0;
}

int hand_follow_required(const HandState *h)
{
    if (h->phase == PHASE_PRELIM && h->variant == VAR_RELAXED) return 0;
    return 1;
}

int hand_check_play(const HandState *h, int player, Card c)
{
    if (h->phase == PHASE_DONE) return PLAY_HAND_OVER;
    if (player != h->turn) return PLAY_NOT_YOUR_TURN;
    if (!hand_has_card(h, player, c)) return PLAY_NOT_IN_HAND;
    if (player != h->leader && hand_follow_required(h)) {
        Card lead = h->trick[h->leader];
        int ls = CARD_SUIT(lead), i;
        if (CARD_SUIT(c) != ls) {
            for (i = 0; i < h->hand_n[player]; i++)
                if (CARD_SUIT(h->hand[player][i]) == ls) return PLAY_MUST_FOLLOW;
        }
    }
    return PLAY_OK;
}

int hand_legal_moves(const HandState *h, int player, Card *out)
{
    int i, n = 0;
    if (h->phase == PHASE_DONE || player != h->turn) return 0;
    for (i = 0; i < h->hand_n[player]; i++)
        if (hand_check_play(h, player, h->hand[player][i]) == PLAY_OK) out[n++] = h->hand[player][i];
    return n;
}

int hand_play(HandState *h, int player, Card c)
{
    int i, r = hand_check_play(h, player, c);
    if (r != PLAY_OK) return r;
    for (i = 0; i < h->hand_n[player]; i++) {
        if (h->hand[player][i] == c) {
            h->hand[player][i] = h->hand[player][h->hand_n[player] - 1];
            h->hand_n[player]--;
            break;
        }
    }
    h->trick[player] = c;
    h->turn = (uint8_t)OTHER(player);
    return PLAY_OK;
}

int hand_trick_complete(const HandState *h)
{
    return h->trick[0] != NO_CARD && h->trick[1] != NO_CARD;
}

void hand_resolve_trick(HandState *h, TrickResult *res)
{
    int lead = h->leader, fol = OTHER(lead);
    int w = trick_winner(h->trump, h->trick[lead], h->trick[fol]) ? fol : lead;
    int t = h->tricks_done;

    memset(res, 0, sizeof(*res));
    res->winner = w;
    res->winner_drew = res->loser_drew = NO_CARD;

    h->hist_card[t][0] = h->trick[0];
    h->hist_card[t][1] = h->trick[1];
    h->hist_leader[t] = (uint8_t)lead;
    h->hist_winner[t] = (uint8_t)w;

    if (h->phase == PHASE_PRELIM) {
        Card up = h->stock[h->stock_pos], hid = h->stock[h->stock_pos + 1];
        h->exposed[t] = up;
        h->concealed[t] = hid;
        h->hand[w][h->hand_n[w]++] = up;
        h->hand[OTHER(w)][h->hand_n[OTHER(w)]++] = hid;
        h->stock_pos += 2;
        h->prelim_won[w]++;
        res->winner_drew = up;
        res->loser_drew = hid;
        if (h->stock_pos >= STOCK_SIZE) {
            h->phase = PHASE_FINAL;
            res->phase_changed = 1;
        }
    } else {
        h->final_won[w]++;
    }
    h->tricks_done++;
    h->trick[0] = h->trick[1] = NO_CARD;
    h->leader = h->turn = (uint8_t)w;
    if (h->tricks_done >= TOTAL_TRICKS) {
        h->phase = PHASE_DONE;
        res->hand_over = 1;
    }
}

int hand_check_integrity(const HandState *h)
{
    int count[NUM_CARDS] = {0};
    int i, p, t;
    for (p = 0; p < 2; p++) {
        if (h->hand_n[p] > HAND_SIZE) return 0;
        for (i = 0; i < h->hand_n[p]; i++) {
            if (h->hand[p][i] >= NUM_CARDS) return 0;
            count[h->hand[p][i]]++;
        }
        if (h->trick[p] != NO_CARD) {
            if (h->trick[p] >= NUM_CARDS) return 0;
            count[h->trick[p]]++;
        }
    }
    for (t = 0; t < h->tricks_done; t++)
        for (p = 0; p < 2; p++) {
            if (h->hist_card[t][p] >= NUM_CARDS) return 0;
            count[h->hist_card[t][p]]++;
        }
    if (h->phase == PHASE_PRELIM)
        for (i = h->stock_pos; i < STOCK_SIZE; i++) count[h->stock[i]]++;
    for (i = 0; i < NUM_CARDS; i++)
        if (count[i] != 1) return 0;
    /* hand sizes must match the stage of play */
    {
        int on_trick0 = h->trick[0] != NO_CARD, on_trick1 = h->trick[1] != NO_CARD;
        int expect = (h->phase == PHASE_PRELIM) ? HAND_SIZE : TOTAL_TRICKS - h->tricks_done;
        if (h->phase == PHASE_DONE) expect = 0;
        if (h->hand_n[0] + on_trick0 != expect || h->hand_n[1] + on_trick1 != expect) return 0;
    }
    if (h->prelim_won[0] + h->prelim_won[1] + h->final_won[0] + h->final_won[1] != h->tricks_done) return 0;
    return 1;
}

void make_info(const HandState *h, int player, InfoState *s)
{
    int opp = OTHER(player), i, t;
    memset(s, 0, sizeof(*s));
    s->me = (uint8_t)player;
    s->variant = h->variant;
    s->phase = h->phase;
    s->trump = h->trump;
    s->high_game = h->high_game;
    s->leader = h->leader;
    s->turn = h->turn;
    s->tricks_done = h->tricks_done;
    s->stock_left = (uint8_t)hand_stock_left(h);
    s->hand_n = h->hand_n[player];
    for (i = 0; i < h->hand_n[player]; i++) s->hand[i] = h->hand[player][i];
    s->opp_hand_n = h->hand_n[opp];
    s->opp_card = h->trick[opp];
    s->upcard = hand_upcard(h);
    for (i = 0; i < 2; i++) { s->prelim_won[i] = h->prelim_won[i]; s->final_won[i] = h->final_won[i]; }

    for (i = 0; i < NUM_CARDS; i++) s->card_loc[i] = LOC_UNKNOWN;
    for (t = 0; t < h->tricks_done; t++) {
        s->card_loc[h->hist_card[t][0]] = LOC_PLAYED;
        s->card_loc[h->hist_card[t][1]] = LOC_PLAYED;
    }
    if (h->trick[player] != NO_CARD) s->card_loc[h->trick[player]] = LOC_PLAYED;
    if (s->opp_card != NO_CARD) s->card_loc[s->opp_card] = LOC_OPP_TRICK;
    for (i = 0; i < s->hand_n; i++) s->card_loc[s->hand[i]] = LOC_MINE;
    if (s->upcard != NO_CARD) s->card_loc[s->upcard] = LOC_UPCARD;

    /* Replay public history: exposed cards won by the opponent, and suits
       the opponent has shown out of. */
    for (t = 0; t < h->tricks_done; t++) {
        int lead = h->hist_leader[t];
        Card lc = h->hist_card[t][lead], oc = h->hist_card[t][opp];
        int required = !(h->variant == VAR_RELAXED && t < HAND_SIZE);
        if (lead != opp && required && CARD_SUIT(oc) != CARD_SUIT(lc))
            s->opp_void[CARD_SUIT(lc)] = 1;
        if (t < HAND_SIZE) {
            if (h->hist_winner[t] == opp) {
                Card e = h->exposed[t];
                if (s->card_loc[e] == LOC_UNKNOWN) s->card_loc[e] = LOC_OPP_KNOWN;
            } else {
                memset(s->opp_void, 0, sizeof(s->opp_void)); /* unseen card drawn */
            }
        }
    }
}

int info_legal_moves(const InfoState *s, Card *out)
{
    int i, n = 0, must = 0, ls = -1;
    if (s->phase == PHASE_DONE || s->turn != s->me) return 0;
    if (s->opp_card != NO_CARD) {
        ls = CARD_SUIT(s->opp_card);
        if (!(s->phase == PHASE_PRELIM && s->variant == VAR_RELAXED))
            for (i = 0; i < s->hand_n; i++)
                if (CARD_SUIT(s->hand[i]) == ls) must = 1;
    }
    for (i = 0; i < s->hand_n; i++)
        if (!must || CARD_SUIT(s->hand[i]) == ls) out[n++] = s->hand[i];
    return n;
}

static int cut_value(Card c) { return (CARD_RANK(c) + 1) % 13; } /* ace low when cutting */

int cut_for_deal(Rng *r, Card *human_cut, Card *cpu_cut)
{
    for (;;) {
        Deck d;
        deck_init(&d);
        deck_shuffle(&d, r);
        *human_cut = d.cards[rng_bounded(r, 26)];
        *cpu_cut = d.cards[26 + rng_bounded(r, 26)];
        if (cut_value(*human_cut) != cut_value(*cpu_cut))
            return cut_value(*human_cut) < cut_value(*cpu_cut) ? PLAYER_HUMAN : PLAYER_CPU;
    }
}
