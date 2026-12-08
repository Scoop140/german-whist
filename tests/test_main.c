/* test_main.c - automated tests for the German Whist rules engine, scoring,
   AI legality and fairness, save files, configuration and statistics.
   Runs without a graphical window.  Usage: gw_tests [hands-per-config] */
#include "../src/cards.h"
#include "../src/rules.h"
#include "../src/scoring.h"
#include "../src/ai.h"
#include "../src/ai_search.h"
#include "../src/game.h"
#include "../src/savegame.h"
#include "../src/config.h"
#include "../src/statistics.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_pass = 0, g_fail = 0;
#define CHECK(cond, msg) do { if (cond) g_pass++; else { g_fail++; printf("  FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); } } while (0)

static void section(const char *s) { printf("[%s]\n", s); }

static void test_deck(void)
{
    Deck d;
    Rng r;
    int i, counts[52][52];
    section("deck construction and shuffle");
    deck_init(&d);
    CHECK(deck_is_complete(&d), "fresh deck complete");
    rng_seed(&r, 12345, 1);
    for (i = 0; i < 1000; i++) {
        deck_shuffle(&d, &r);
        if (!deck_is_complete(&d)) break;
    }
    CHECK(i == 1000, "1000 shuffles keep 52 unique cards");
    /* uniformity: position of each card over many shuffles */
    memset(counts, 0, sizeof counts);
    rng_seed(&r, 99, 7);
    for (i = 0; i < 52000; i++) {
        int k;
        deck_init(&d);
        deck_shuffle(&d, &r);
        for (k = 0; k < 52; k++) counts[d.cards[k]][k]++;
    }
    {
        double chi = 0, exp = 1000.0;
        int c, k;
        for (c = 0; c < 52; c++) for (k = 0; k < 52; k++) chi += (counts[c][k] - exp) * (counts[c][k] - exp) / exp;
        /* 2704 cells, df = 51*51 = 2601: mean 2601, sd ~72 */
        printf("  chi-square position test: %.1f (df 2601)\n", chi);
        CHECK(chi > 2300 && chi < 2950, "shuffle positions uniform (chi-square)");
    }
    /* bounded sampling unbiased */
    {
        int b[3] = {0, 0, 0};
        rng_seed(&r, 5, 5);
        for (i = 0; i < 300000; i++) b[rng_bounded(&r, 3)]++;
        CHECK(abs(b[0] - 100000) < 1500 && abs(b[1] - 100000) < 1500 && abs(b[2] - 100000) < 1500, "rng_bounded uniform");
    }
    /* determinism */
    {
        Rng a, c2;
        Deck d1, d2;
        rng_seed(&a, 42, 3); rng_seed(&c2, 42, 3);
        deck_init(&d1); deck_init(&d2);
        deck_shuffle(&d1, &a); deck_shuffle(&d2, &c2);
        CHECK(memcmp(d1.cards, d2.cards, 52) == 0, "deterministic seed reproduces deal");
    }
}

static void test_deal(void)
{
    Deck d;
    Rng r;
    HandState h;
    int i;
    section("dealing and trump");
    rng_seed(&r, 7, 7);
    deck_init(&d);
    deck_shuffle(&d, &r);
    hand_deal(&h, VAR_TRADITIONAL, PLAYER_HUMAN, &d, 0);
    CHECK(h.hand_n[0] == 13 && h.hand_n[1] == 13, "13 cards each");
    CHECK(h.hand[PLAYER_CPU][0] == d.cards[0], "non-dealer receives first card");
    CHECK(h.hand[PLAYER_HUMAN][0] == d.cards[1], "dealer receives second card");
    CHECK(h.stock[0] == d.cards[26], "27th card is the exposed card");
    CHECK(h.trump == CARD_SUIT(d.cards[26]), "trump is suit of exposed card");
    CHECK(h.leader == PLAYER_CPU && h.turn == PLAYER_CPU, "non-dealer leads first");
    CHECK(hand_check_integrity(&h), "integrity after deal");
    CHECK(hand_upcard(&h) == d.cards[26], "upcard visible");
    CHECK(hand_stock_left(&h) == 26, "26 stock cards");
    /* cut rotates the deck */
    hand_deal(&h, VAR_TRADITIONAL, PLAYER_CPU, &d, 10);
    CHECK(h.hand[PLAYER_HUMAN][0] == d.cards[10], "cut point honoured");
    /* high-low objective from colour */
    for (i = 0; i < 20; i++) {
        deck_shuffle(&d, &r);
        hand_deal(&h, VAR_HIGH_LOW, PLAYER_CPU, &d, 0);
        if (h.high_game != (SUIT_IS_RED(h.trump) ? 1 : 0)) break;
    }
    CHECK(i == 20, "High-Low: red = high, black = low");
    /* cutting for deal */
    {
        int dealer, k, ok = 1;
        Card a, b;
        for (k = 0; k < 500; k++) {
            dealer = cut_for_deal(&r, &a, &b);
            int va = (CARD_RANK(a) + 1) % 13, vb = (CARD_RANK(b) + 1) % 13;
            if (va == vb || a == b) ok = 0;
            if ((va < vb) != (dealer == PLAYER_HUMAN)) ok = 0;
        }
        CHECK(ok, "cut for deal: lower card deals, ace low, ties re-cut");
    }
}

static HandState fixed_hand(void)
{
    /* build a known position by hand */
    HandState h;
    Deck d;
    deck_init(&d);
    hand_deal(&h, VAR_TRADITIONAL, PLAYER_HUMAN, &d, 0);
    return h;
}

static void test_tricks(void)
{
    HandState h;
    TrickResult tr;
    Card lead, f;
    section("trick resolution and following suit");
    CHECK(trick_winner(HEARTS, MAKE_CARD(CLUBS, 5), MAKE_CARD(CLUBS, 7)) == 1, "higher same suit wins");
    CHECK(trick_winner(HEARTS, MAKE_CARD(CLUBS, 7), MAKE_CARD(CLUBS, 5)) == 0, "lower same suit loses");
    CHECK(trick_winner(HEARTS, MAKE_CARD(CLUBS, 12), MAKE_CARD(HEARTS, 0)) == 1, "trump beats side suit");
    CHECK(trick_winner(HEARTS, MAKE_CARD(CLUBS, 0), MAKE_CARD(SPADES, 12)) == 0, "off-suit discard loses");
    CHECK(trick_winner(HEARTS, MAKE_CARD(HEARTS, 3), MAKE_CARD(HEARTS, 2)) == 0, "lower trump loses to led trump");

    /* ordered deck, dealer human: CPU gets even positions 0,2,4.. = clubs 2,4,6.., human odd */
    h = fixed_hand();
    /* CPU holds cards 0,2,..,24 ; human holds 1,3,..,25 ; stock 26..51 ; trump = suit(26)=hearts */
    CHECK(h.trump == HEARTS, "ordered deck trump hearts");
    lead = MAKE_CARD(CLUBS, 0);
    CHECK(hand_play(&h, PLAYER_HUMAN, MAKE_CARD(CLUBS, 1)) == PLAY_NOT_YOUR_TURN, "out of turn refused");
    CHECK(hand_play(&h, PLAYER_CPU, lead) == PLAY_OK, "lead accepted");
    /* human has clubs (1,3,5,..) -> must follow; diamonds 13+... human has 13+1? */
    f = MAKE_CARD(DIAMONDS, 1); /* card 14: index 14 is even -> CPU; use 15 */
    f = (Card)15; /* diamond, human holds odd indexes */
    CHECK(hand_play(&h, PLAYER_HUMAN, f) == PLAY_MUST_FOLLOW, "must follow suit");
    CHECK(h.trick[PLAYER_HUMAN] == NO_CARD && hand_has_card(&h, PLAYER_HUMAN, f), "illegal play changes nothing");
    CHECK(hand_play(&h, PLAYER_HUMAN, (Card)40) == PLAY_NOT_IN_HAND, "card not held refused");
    CHECK(hand_play(&h, PLAYER_HUMAN, (Card)3) == PLAY_OK, "follow suit accepted");
    hand_resolve_trick(&h, &tr);
    CHECK(tr.winner == PLAYER_HUMAN, "five of clubs beats two");
    CHECK(tr.winner_drew == 26 && tr.loser_drew == 27, "winner takes exposed, loser concealed");
    CHECK(hand_has_card(&h, PLAYER_HUMAN, 26) && hand_has_card(&h, PLAYER_CPU, 27), "stock cards in correct hands");
    CHECK(h.hand_n[0] == 13 && h.hand_n[1] == 13, "hands stay at 13");
    CHECK(h.leader == PLAYER_HUMAN && h.turn == PLAYER_HUMAN, "winner leads next");
    CHECK(h.prelim_won[PLAYER_HUMAN] == 1 && h.final_won[0] == 0, "preliminary trick counted separately");
    CHECK(hand_upcard(&h) == 28, "next card exposed");
    CHECK(hand_check_integrity(&h), "integrity after trick");

    /* relaxed variant: no follow requirement in phase 1 */
    {
        Deck d;
        deck_init(&d);
        hand_deal(&h, VAR_RELAXED, PLAYER_HUMAN, &d, 0);
        hand_play(&h, PLAYER_CPU, 0);
        CHECK(hand_play(&h, PLAYER_HUMAN, 15) == PLAY_OK, "relaxed: any card in preliminary phase");
    }
}

/* play a full hand with two AIs, checking invariants all the way */
typedef struct { int hands, ok, conserv_fail, illegal, size_fail, phase_fail, ended_wrong, hidden_fail, draws; } SimStats;

static int info_hides_secrets(const HandState *h, const InfoState *s)
{
    int i, opp = OTHER(s->me);
    /* every card the info marks as known in opponent hand must truly be there */
    for (i = 0; i < NUM_CARDS; i++) {
        if (s->card_loc[i] == LOC_OPP_KNOWN && !hand_has_card(h, opp, (Card)i)) return 0;
        if (s->card_loc[i] == LOC_MINE && !hand_has_card(h, s->me, (Card)i)) return 0;
    }
    if (h->phase == PHASE_PRELIM) {
        /* concealed cards received by the opponent, still unplayed, must be UNKNOWN */
        int t;
        for (t = 0; t < h->tricks_done && t < HAND_SIZE; t++) {
            if (h->hist_winner[t] == s->me) {
                Card c = h->concealed[t];
                if (hand_has_card(h, opp, c) && s->card_loc[c] != LOC_UNKNOWN) return 0;
            }
        }
        /* unrevealed stock cards must be UNKNOWN */
        for (i = h->stock_pos + 1; i < STOCK_SIZE; i++)
            if (s->card_loc[h->stock[i]] != LOC_UNKNOWN) return 0;
    }
    return 1;
}

static void sim_hand(int variant, int lv0, int lv1, uint64_t seed, SimStats *st, int scoring)
{
    Session s;
    Config cfg;
    int guard = 0;
    Rng ai;
    config_defaults(&cfg);
    cfg.variant = (uint8_t)variant;
    cfg.scoring = (uint8_t)scoring;
    session_new_match(&s, &cfg, seed);
    session_deal(&s, -1);
    rng_seed(&ai, seed * 31 + 1, 9);
    st->hands++;
    while (s.hand.phase != PHASE_DONE && guard++ < 200) {
        HandState *h = &s.hand;
        int p = h->turn, level = p == 0 ? lv0 : lv1;
        InfoState info;
        Card c, legal[13];
        int nl;
        if (!hand_check_integrity(h)) { st->conserv_fail++; return; }
        make_info(h, p, &info);
        if (!info_hides_secrets(h, &info)) st->hidden_fail++;
        nl = hand_legal_moves(h, p, legal);
        {
            Card il[13];
            int ni = info_legal_moves(&info, il);
            if (ni != nl) st->illegal++;
        }
        c = ai_choose(&info, level, &ai, NULL);
        if (hand_play(h, p, c) != PLAY_OK) { st->illegal++; c = legal[0]; hand_play(h, p, c); }
        if (hand_trick_complete(h)) {
            TrickResult tr;
            int before = h->phase;
            hand_resolve_trick(h, &tr);
            if (before == PHASE_PRELIM && h->tricks_done == 13 && h->phase != PHASE_FINAL) st->phase_fail++;
            if (tr.phase_changed && h->tricks_done != 13) st->phase_fail++;
            if (h->phase != PHASE_DONE && (h->hand_n[0] != h->hand_n[1])) st->size_fail++;
            if (h->phase == PHASE_PRELIM && h->hand_n[0] != 13) st->size_fail++;
        }
    }
    if (s.hand.phase != PHASE_DONE || s.hand.tricks_done != 26 ||
        s.hand.prelim_won[0] + s.hand.prelim_won[1] != 13 ||
        s.hand.final_won[0] + s.hand.final_won[1] != 13 || !hand_check_integrity(&s.hand)) {
        st->ended_wrong++;
        return;
    }
    session_finish_hand(&s);
    if (s.last_result.winner < 0) st->draws++;
    st->ok++;
}

static void test_simulation(int per_config)
{
    int v, k, total = 0, sc;
    SimStats st;
    section("computer-versus-computer simulation");
    memset(&st, 0, sizeof st);
    for (v = 0; v < VAR_COUNT; v++) {
        for (sc = 0; sc < SCORE_COUNT; sc++) {
            if (!scoring_allowed(v, sc)) continue;
            for (k = 0; k < per_config; k++) {
                int l0 = k % 2, l1 = (k / 2) % 2; /* beginner/intermediate (fast) */
                sim_hand(v, l0, l1, (uint64_t)(v * 1000003 + sc * 7919 + k + 1), &st, sc);
                total++;
            }
        }
    }
    printf("  %d hands simulated (fast levels), %d completed, %d draws\n", st.hands, st.ok, st.draws);
    CHECK(st.ok == total, "every simulated hand terminated correctly");
    CHECK(st.conserv_fail == 0, "card conservation throughout");
    CHECK(st.illegal == 0, "AI only plays legal cards; info legal moves match engine");
    CHECK(st.size_fail == 0, "hand sizes correct");
    CHECK(st.phase_fail == 0, "phase transition after 13 tricks");
    CHECK(st.ended_wrong == 0, "26 tricks, 13 + 13");
    CHECK(st.hidden_fail == 0, "information state hides concealed cards and stock");
}

static void test_strong_levels(int n)
{
    SimStats st;
    int k, v;
    uint64_t t0 = ai_clock_ms();
    section("advanced and expert levels");
    memset(&st, 0, sizeof st);
    for (k = 0; k < n; k++) {
        v = k % VAR_COUNT;
        sim_hand(v, AI_ADVANCED + (k % 2), AI_INTERMEDIATE + (k % 3), (uint64_t)(777 + k), &st, SCORE_DIFFERENCE);
    }
    printf("  %d hands with advanced/expert players in %.1f s\n", st.hands, (ai_clock_ms() - t0) / 1000.0);
    CHECK(st.ok == n && st.illegal == 0 && st.conserv_fail == 0 && st.hidden_fail == 0, "strong levels legal and complete");
}

/* Strength check: stronger level should beat weaker on average over paired deals */
static int play_match_levels(int lv_a, int lv_b, int deals, int *a_wins)
{
    int k, side, a_tricks = 0, b_tricks = 0;
    *a_wins = 0;
    for (k = 0; k < deals; k++) {
        for (side = 0; side < 2; side++) { /* same deal, swapped seats */
            Session s;
            Config cfg;
            Rng ai;
            int la = side == 0 ? lv_a : lv_b, lb = side == 0 ? lv_b : lv_a, guard = 0;
            config_defaults(&cfg);
            session_new_match(&s, &cfg, (uint64_t)(5000 + k));
            s.next_dealer = 0;
            session_deal(&s, 10);
            rng_seed(&ai, (uint64_t)k * 13 + (uint64_t)side, 3);
            while (s.hand.phase != PHASE_DONE && guard++ < 200) {
                InfoState info;
                int p = s.hand.turn;
                make_info(&s.hand, p, &info);
                hand_play(&s.hand, p, ai_choose(&info, p == 0 ? la : lb, &ai, NULL));
                if (hand_trick_complete(&s.hand)) { TrickResult tr; hand_resolve_trick(&s.hand, &tr); }
            }
            {
                int ta = side == 0 ? s.hand.final_won[0] : s.hand.final_won[1];
                a_tricks += ta;
                b_tricks += 13 - ta;
                if (ta >= 7) (*a_wins)++;
            }
        }
    }
    return a_tricks - b_tricks;
}

static void test_strength(int deals)
{
    int wins, diff;
    section("relative playing strength (paired deals, seats swapped)");
    diff = play_match_levels(AI_INTERMEDIATE, AI_BEGINNER, deals, &wins);
    printf("  intermediate vs beginner: %d of %d hands won, trick margin %+d\n", wins, deals * 2, diff);
    CHECK(diff > 0, "intermediate stronger than beginner");
    diff = play_match_levels(AI_ADVANCED, AI_INTERMEDIATE, deals / 2, &wins);
    printf("  advanced vs intermediate: %d of %d hands won, trick margin %+d\n", wins, deals, diff);
    CHECK(diff > 0, "advanced stronger than intermediate");
    diff = play_match_levels(AI_EXPERT, AI_INTERMEDIATE, deals / 4, &wins);
    printf("  expert vs intermediate: %d of %d hands won, trick margin %+d\n", wins, deals / 2, diff);
    CHECK(diff > 0, "expert stronger than intermediate");
}

static void test_dd(void)
{
    DDPosition p;
    DDResult r;
    uint64_t t0;
    section("final-phase search");
    memset(&p, 0, sizeof p);
    /* me: AS KS ; opp: QS 2H ; trump hearts ; I lead: should win 2 tricks?
       lead AS (opp plays QS), then KS: opp has 2H, void spades -> trumps. so 1.
       Better: I can't do better than 1. */
    p.hand[0] = (1ULL << MAKE_CARD(SPADES, 12)) | (1ULL << MAKE_CARD(SPADES, 11));
    p.hand[1] = (1ULL << MAKE_CARD(SPADES, 10)) | (1ULL << MAKE_CARD(HEARTS, 0));
    p.trump = HEARTS; p.high = 1; p.leader = 0; p.led = NO_CARD;
    dd_search(&p, 0, &r);
    CHECK(r.complete && r.value == 1, "two-card position solved (1 trick)");
    /* low game: I want to avoid tricks */
    p.high = 0;
    dd_search(&p, 0, &r);
    CHECK(r.complete && r.value == 1, "low objective solved");
    /* full 13-card random positions: timing */
    {
        Rng rng;
        int k, worst = 0, ok = 1;
        rng_seed(&rng, 1, 1);
        for (k = 0; k < 30; k++) {
            Deck d;
            int i;
            deck_init(&d);
            deck_shuffle(&d, &rng);
            memset(&p, 0, sizeof p);
            for (i = 0; i < 13; i++) { p.hand[0] |= 1ULL << d.cards[i]; p.hand[1] |= 1ULL << d.cards[13 + i]; }
            p.trump = k % 4; p.high = (k % 3) != 0; p.leader = 0; p.led = NO_CARD;
            t0 = ai_clock_ms();
            dd_search(&p, 0, &r);
            if (!r.complete || r.value < 0 || r.value > 13) ok = 0;
            if ((int)(ai_clock_ms() - t0) > worst) worst = (int)(ai_clock_ms() - t0);
        }
        printf("  30 full 13-trick solves, slowest %d ms\n", worst);
        CHECK(ok, "13-trick positions solved exactly");
    }
    /* time-limited search returns a legal move */
    {
        Rng rng;
        Deck d;
        int i;
        rng_seed(&rng, 2, 2);
        deck_init(&d);
        deck_shuffle(&d, &rng);
        memset(&p, 0, sizeof p);
        for (i = 0; i < 13; i++) { p.hand[0] |= 1ULL << d.cards[i]; p.hand[1] |= 1ULL << d.cards[13 + i]; }
        p.trump = 0; p.high = 1;
        dd_search(&p, 1, &r);
        CHECK(r.best != NO_CARD && (p.hand[0] & (1ULL << r.best)), "time-limited search returns a legal move");
    }
}

static void test_scoring(void)
{
    HandState h;
    HandResult r;
    MatchState m;
    section("scoring and matches");
    memset(&h, 0, sizeof h);
    h.variant = VAR_TRADITIONAL; h.high_game = 1;
    h.prelim_won[0] = 6; h.prelim_won[1] = 7; h.final_won[0] = 9; h.final_won[1] = 4;
    score_hand(&h, SCORE_DIFFERENCE, &r);
    CHECK(r.winner == 0 && r.points[0] == 5 && r.points[1] == 0, "difference: 9-4 gives 5");
    score_hand(&h, SCORE_ABOVE_SIX, &r);
    CHECK(r.winner == 0 && r.points[0] == 3, "above six: 9 tricks gives 3");
    score_hand(&h, SCORE_HANDS_WON, &r);
    CHECK(r.points[0] == 1 && r.points[1] == 0, "hands won: 1 point");
    h.variant = VAR_HIGH_LOW; h.high_game = 0;
    h.final_won[0] = 10; h.final_won[1] = 3;
    score_hand(&h, SCORE_ABOVE_SIX, &r);
    CHECK(r.winner == 1 && r.points[1] == 4, "low game: 10 vs 3 gives 4 to the player with 3");
    score_hand(&h, SCORE_DIFFERENCE, &r);
    CHECK(r.winner == 1 && r.points[1] == 7, "low game difference");
    h.variant = VAR_ALL_TRICKS; h.high_game = 1;
    h.prelim_won[0] = 7; h.prelim_won[1] = 6; h.final_won[0] = 6; h.final_won[1] = 7;
    score_hand(&h, SCORE_DIFFERENCE, &r);
    CHECK(r.winner == -1 && r.points[0] == 0 && r.points[1] == 0, "all tricks 13-13 is a draw");
    h.final_won[0] = 8; h.final_won[1] = 5;
    score_hand(&h, SCORE_DIFFERENCE, &r);
    CHECK(r.counted[0] == 15 && r.counted[1] == 11 && r.points[0] == 4, "all tricks counts 26");
    CHECK(!scoring_allowed(VAR_ALL_TRICKS, SCORE_ABOVE_SIX), "incompatible combination disabled");
    CHECK(scoring_allowed(VAR_HIGH_LOW, SCORE_ABOVE_SIX), "high-low with above six allowed");

    /* match termination */
    {
        HandResult w0 = {{9, 4}, 0, {5, 0}}, w1 = {{4, 9}, 1, {0, 5}}, d = {{13, 13}, -1, {0, 0}};
        match_init(&m, MATCH_SINGLE, 0);
        match_record(&m, &w1);
        CHECK(m.finished && m.winner == 1, "single hand ends after one hand");
        match_init(&m, MATCH_BEST3, 0);
        match_record(&m, &w0); CHECK(!m.finished, "best of 3 continues 1-0");
        match_record(&m, &d); CHECK(!m.finished, "draw does not count");
        match_record(&m, &w0); CHECK(m.finished && m.winner == 0, "best of 3 won 2-0");
        match_init(&m, MATCH_BEST5, 0);
        match_record(&m, &w0); match_record(&m, &w1); match_record(&m, &w1); match_record(&m, &w0);
        CHECK(!m.finished, "best of 5 continues at 2-2");
        match_record(&m, &w1); CHECK(m.finished && m.winner == 1, "best of 5 won 3-2");
        match_init(&m, MATCH_TO10, 0);
        match_record(&m, &w0); CHECK(!m.finished && m.points[0] == 5, "first to 10 continues at 5");
        match_record(&m, &w0); CHECK(m.finished && m.winner == 0, "first to 10 reached");
        match_init(&m, MATCH_CUSTOM, 3);
        match_record(&m, &w1); CHECK(m.finished && m.winner == 1 && m.target == 3, "custom target");
        match_init(&m, MATCH_CONTINUOUS, 0);
        { int i; for (i = 0; i < 50; i++) match_record(&m, &w0); }
        CHECK(!m.finished, "continuous play never ends");
    }
}

static void test_dealer_alternation(void)
{
    Session s;
    Config cfg;
    int k, ok = 1, prev;
    section("dealer alternation");
    config_defaults(&cfg);
    cfg.match_format = MATCH_CONTINUOUS;
    session_new_match(&s, &cfg, 1234);
    session_deal(&s, -1);
    prev = s.hand.dealer;
    for (k = 0; k < 10; k++) {
        session_deal(&s, -1);
        if (s.hand.dealer == prev) ok = 0;
        prev = s.hand.dealer;
    }
    CHECK(ok, "dealer alternates every hand");
    cfg.first_dealer = DEALER_PLAYER;
    session_new_match(&s, &cfg, 1);
    session_deal(&s, -1);
    CHECK(s.hand.dealer == PLAYER_HUMAN, "first dealer option: player");
}

static void test_hint_fairness(void)
{
    /* The hint/AI must give the same answer whatever the hidden cards are. */
    Session s, s2;
    Config cfg;
    InfoState a, b;
    Rng r1, r2;
    int k, same = 1, same_info = 1, legal = 1;
    section("fair play: decisions depend only on legitimate information");
    config_defaults(&cfg);
    ai_set_fixed_samples(60);
    for (k = 0; k < 40; k++) {
        Card c1, c2, l[13];
        int n, i, ok = 0;
        session_new_match(&s, &cfg, (uint64_t)(900 + k));
        session_deal(&s, -1);
        /* play a few tricks */
        {
            Rng pr; int t;
            rng_seed(&pr, (uint64_t)k, 1);
            for (t = 0; t < 2 * (k % 6); t++) {
                InfoState inf;
                make_info(&s.hand, s.hand.turn, &inf);
                hand_play(&s.hand, s.hand.turn, ai_choose(&inf, AI_INTERMEDIATE, &pr, NULL));
                if (hand_trick_complete(&s.hand)) { TrickResult tr; hand_resolve_trick(&s.hand, &tr); }
            }
        }
        /* s2: same public situation, but swap the opponent's concealed cards with hidden stock */
        s2 = s;
        if (s2.hand.phase == PHASE_PRELIM && s2.hand.stock_pos + 2 < STOCK_SIZE) {
            int me = s2.hand.turn, opp = OTHER(me), j;
            for (j = 0; j < s2.hand.hand_n[opp]; j++) {
                Card c = s2.hand.hand[opp][j];
                make_info(&s2.hand, me, &a);
                if (a.card_loc[c] == LOC_UNKNOWN) {
                    Card t = s2.hand.stock[STOCK_SIZE - 1];
                    if (a.card_loc[t] == LOC_UNKNOWN && t != hand_upcard(&s2.hand)) {
                        s2.hand.stock[STOCK_SIZE - 1] = c;
                        s2.hand.hand[opp][j] = t;
                    }
                    break;
                }
            }
        }
        make_info(&s.hand, s.hand.turn, &a);
        make_info(&s2.hand, s2.hand.turn, &b);
        if (memcmp(&a, &b, sizeof a) != 0) same_info = 0;
        rng_seed(&r1, 77, 1); rng_seed(&r2, 77, 1);
        c1 = ai_choose(&a, AI_ADVANCED, &r1, NULL);
        c2 = ai_choose(&b, AI_ADVANCED, &r2, NULL);
        if (c1 != c2) same = 0;
        n = hand_legal_moves(&s.hand, s.hand.turn, l);
        {
            AiAdvice adv;
            Card hc = ai_hint(&a, &r1, &adv);
            for (i = 0; i < n; i++) if (l[i] == hc) ok = 1;
            if (!ok || adv.line1[0] == 0 || adv.line2[0] == 0) legal = 0;
        }
    }
    ai_set_fixed_samples(0);
    CHECK(same_info, "information state identical when hidden cards differ");
    CHECK(same, "AI choice identical when hidden cards differ");
    CHECK(legal, "hints are legal and explained");
}

static void test_save(void)
{
    Session s, t;
    Config cfg;
    uint8_t buf[2048];
    int n, k;
    char path[512];
    section("save files");
    config_defaults(&cfg);
    cfg.variant = VAR_HIGH_LOW;
    cfg.scoring = SCORE_ABOVE_SIX;
    cfg.match_format = MATCH_TO25;
    session_new_match(&s, &cfg, 4242);
    session_deal(&s, -1);
    for (k = 0; k < 11; k++) {
        InfoState inf;
        make_info(&s.hand, s.hand.turn, &inf);
        hand_play(&s.hand, s.hand.turn, ai_choose(&inf, AI_INTERMEDIATE, &s.ai_rng, NULL));
        if (hand_trick_complete(&s.hand)) { TrickResult tr; hand_resolve_trick(&s.hand, &tr); }
    }
    n = encode_session(&s, buf, sizeof buf);
    CHECK(n > 0, "encode");
    memset(&t, 0, sizeof t);
    CHECK(decode_session(&t, buf, n) == 1, "decode");
    CHECK(memcmp(&t.hand, &s.hand, sizeof s.hand) == 0, "hand state identical after reload");
    CHECK(t.deal_rng.state == s.deal_rng.state && t.ai_rng.state == s.ai_rng.state, "rng state restored");
    CHECK(t.match.target == 25 && t.scoring == SCORE_ABOVE_SIX && t.variant == VAR_HIGH_LOW, "settings restored");
    /* continue play identically */
    {
        Session a = s, b = t;
        int g = 0;
        while (a.hand.phase != PHASE_DONE && g++ < 100) {
            InfoState ia, ib;
            Card ca, cb;
            make_info(&a.hand, a.hand.turn, &ia);
            make_info(&b.hand, b.hand.turn, &ib);
            ca = ai_choose(&ia, AI_INTERMEDIATE, &a.ai_rng, NULL);
            cb = ai_choose(&ib, AI_INTERMEDIATE, &b.ai_rng, NULL);
            if (ca != cb) break;
            hand_play(&a.hand, a.hand.turn, ca); hand_play(&b.hand, b.hand.turn, cb);
            if (hand_trick_complete(&a.hand)) { TrickResult tr; hand_resolve_trick(&a.hand, &tr); hand_resolve_trick(&b.hand, &tr); }
        }
        CHECK(a.hand.phase == PHASE_DONE && memcmp(&a.hand, &b.hand, sizeof a.hand) == 0, "reloaded game continues identically");
    }
    /* corruption */
    buf[40] ^= 0x55;
    CHECK(decode_session(&t, buf, n) == -1, "corrupted file rejected (CRC)");
    buf[40] ^= 0x55;
    buf[8] = 9;
    CHECK(decode_session(&t, buf, n) == -2, "incompatible version rejected");
    buf[8] = 1;
    CHECK(decode_session(&t, buf, n - 3) == -1, "truncated file rejected");
    {
        uint8_t junk[100];
        memset(junk, 'X', sizeof junk);
        CHECK(decode_session(&t, junk, 100) == -1, "garbage rejected");
    }
    /* semantic corruption with valid CRC: duplicate card */
    {
        Session bad = s;
        bad.hand.hand[0][0] = bad.hand.hand[1][0];
        n = encode_session(&bad, buf, sizeof buf);
        CHECK(decode_session(&t, buf, n) == -1, "duplicate card rejected by validation");
    }
    /* files */
    save_slot_path(3, path, sizeof path);
    CHECK(save_session(&s, path) == 1, "save to slot file");
    memset(&t, 0, sizeof t);
    CHECK(load_session(&t, path) == 1 && memcmp(&t.hand, &s.hand, sizeof s.hand) == 0, "load from slot file");
    {
        SaveInfo si;
        CHECK(save_peek(path, &si) == 1 && si.valid && si.summary[0], "slot summary readable");
    }
    save_slot_path(4, path, sizeof path);
    remove(path);
    CHECK(load_session(&t, path) == 0, "missing file reported");
    CHECK(save_session(&s, "/nonexistent_dir_gw/x/y.gws") == 0, "failed write reported, no crash");
}

static void test_config_stats(void)
{
    Config c, d;
    Stats st, st2;
    StatRecord r;
    char path[512];
    section("configuration and statistics persistence");
    config_defaults(&c);
    strcpy(c.player_name, "luther");
    c.difficulty = AI_EXPERT;
    c.background = BG_BURGUNDY;
    c.variant = VAR_ALL_TRICKS;
    c.scoring = SCORE_ABOVE_SIX; /* incompatible -> corrected */
    config_validate(&c);
    CHECK(c.scoring == SCORE_DIFFERENCE, "incompatible scoring corrected");
    CHECK(strcmp(c.player_name, "LUTHER") == 0, "name normalised");
    data_path(path, sizeof path, "CONFIG.INI");
    CHECK(config_save(&c, path), "config saved");
    CHECK(config_load(&d, path) == 1, "config loaded");
    CHECK(memcmp(&c, &d, sizeof c) == 0, "config identical after reload");
    {
        FILE *f = fopen(path, "w");
        fputs("difficulty=99\nwindow_scale=-4\nvolume=abc\nplayer_name=\n", f);
        fclose(f);
        config_load(&d, path);
        CHECK(d.difficulty < AI_LEVELS && d.window_scale >= 1 && d.window_scale <= 4 && d.player_name[0], "invalid values replaced");
    }
    remove(path);
    CHECK(config_load(&d, path) == 0 && d.difficulty == AI_INTERMEDIATE, "missing config gives defaults");

    stats_reset(&st);
    stats_record_hand(&st, 1, 0, 0, 1, 6, 9, 5, 0, 5, 0, 0, 100);
    stats_record_hand(&st, 1, 0, 0, 1, 7, 8, 3, 0, 3, 0, 0, 100);
    stats_record_hand(&st, 1, 0, 1, -1, 5, 4, 0, 5, 0, 2, 1, 100);
    stats_record_match(&st, 1, 0, 0, 1);
    data_path(path, sizeof path, "STATS.DAT");
    CHECK(stats_save(&st, path), "stats saved");
    CHECK(stats_load(&st2, path) && memcmp(&st, &st2, sizeof st) == 0, "stats identical after reload");
    stats_sum(&st2, -1, -1, -1, &r);
    CHECK(r.hands_played == 3 && r.hands_won == 2 && r.hands_lost == 1 && r.largest_victory == 5 && r.longest_streak == 2, "aggregates");
    stats_sum(&st2, -1, -1, 1, &r);
    CHECK(r.hands_played == 1 && r.hints == 2 && r.counting == 1, "assisted games separated");
    remove(path);
}

int main(int argc, char **argv)
{
    int per = argc > 1 ? atoi(argv[1]) : 1000;
    int strong = argc > 2 ? atoi(argv[2]) : 40;
    int strength = argc > 3 ? atoi(argv[3]) : 60;
    printf("GERMAN WHIST 1.0 - AUTOMATED TESTS\n");
    set_data_dir_override("gw_test_data");
    test_deck();
    test_deal();
    test_tricks();
    test_scoring();
    test_dealer_alternation();
    test_dd();
    test_save();
    test_config_stats();
    test_hint_fairness();
    test_simulation(per);
    test_strong_levels(strong);
    if (strength > 0) test_strength(strength);
    printf("\nRESULT: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
