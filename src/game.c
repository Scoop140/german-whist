/* game.c - session and match flow */
#include "game.h"
#include <string.h>
#include <time.h>

void session_new_match(Session *s, const Config *cfg, uint64_t seed)
{
    memset(s, 0, sizeof(*s));
    if (seed == 0) seed = (uint64_t)time(NULL) ^ ((uint64_t)clock() << 32) ^ (uint64_t)(uintptr_t)s;
    rng_seed(&s->deal_rng, seed, 0x5EED0001u);
    rng_seed(&s->ai_rng, seed ^ 0xA5A5A5A5DEADBEEFULL, 0x5EED0002u);
    s->variant = cfg->variant;
    s->scoring = scoring_allowed(cfg->variant, cfg->scoring) ? cfg->scoring : SCORE_DIFFERENCE;
    s->difficulty = cfg->difficulty;
    s->match_format = cfg->match_format;
    s->custom_target = cfg->custom_target;
    memcpy(s->player_name, cfg->player_name, NAME_LEN);
    memcpy(s->cpu_name, cfg->cpu_name, NAME_LEN);
    match_init(&s->match, s->match_format, s->custom_target);
    s->cut_human = s->cut_cpu = NO_CARD;
    if (cfg->first_dealer == DEALER_PLAYER) s->next_dealer = PLAYER_HUMAN;
    else if (cfg->first_dealer == DEALER_COMPUTER) s->next_dealer = PLAYER_CPU;
    else {
        Card a, b;
        s->next_dealer = (uint8_t)cut_for_deal(&s->deal_rng, &a, &b);
        s->cut_human = a;
        s->cut_cpu = b;
    }
}

void session_deal(Session *s, int cut_point)
{
    Deck d;
    deck_init(&d);
    deck_shuffle(&d, &s->deal_rng);
    if (cut_point < 0) cut_point = 4 + (int)rng_bounded(&s->deal_rng, NUM_CARDS - 8);
    hand_deal(&s->hand, s->variant, s->next_dealer, &d, cut_point);
    s->next_dealer = (uint8_t)OTHER(s->next_dealer);  /* deal alternates */
    s->hand_active = 1;
    s->hand_scored = 0;
    s->hints_this_hand = 0;
    s->counting_this_hand = 0;
    s->play_ms_this_hand = 0;
}

void session_finish_hand(Session *s)
{
    if (s->hand.phase != PHASE_DONE || s->hand_scored) return;
    score_hand(&s->hand, s->scoring, &s->last_result);
    match_record(&s->match, &s->last_result);
    s->hand_scored = 1;
    s->hand_active = 0;
}

int session_match_over(const Session *s) { return s->match.finished; }
