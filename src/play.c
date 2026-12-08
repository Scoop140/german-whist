/* play.c - the playing screen and its companion screens: results, match
   end, trick review, card history and counting reference, phase change,
   and cutting the pack. */
#include "app.h"
#include "graphics.h"
#include "font.h"
#include "cardart.h"
#include "sound.h"
#include "animation.h"
#include "rules.h"
#include "scoring.h"
#include "ai.h"
#include "savegame.h"
#include "menus.h"
#include <SDL.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

/* ---------------- layout ---------------- */
#define CPU_Y       38
#define HAND_Y      336
#define STOCK_X     30
#define STOCK_Y     150
#define UP_X        108
#define UP_Y        150
#define CPU_TRICK_X 270
#define CPU_TRICK_Y 136
#define HUM_TRICK_X 336
#define HUM_TRICK_Y 168
#define TRUMP_X     520
#define TRUMP_Y     132
#define MSG_Y       276
#define PILE_CPU_X  560
#define PILE_CPU_Y  60
#define PILE_HUM_X  560
#define PILE_HUM_Y  300

enum {
    PS_NONE = 0, PS_DEAL, PS_HUMAN, PS_CPU, PS_PLAYING, PS_TRICK, PS_COLLECT, PS_PHASE_WAIT, PS_END, PS_CUT_WAIT
};

typedef struct {
    int       ps;
    AnimQueue anim;
    int       sel;              /* display index of raised card, -1 none */
    int       cursor;           /* keyboard cursor (display index) */
    Card      hint;
    uint32_t  trick_shown_at;
    int       trick_winner;
    int       pending_phase;
    int       pending_end;
    uint32_t  score_flash_until;
    char      msg[3][160];
    uint32_t  msg_col[3];
    uint32_t  last_tick;
    /* computer thinking */
    SDL_Thread *thread;
    SDL_atomic_t think_done;
    InfoState think_info;
    int       think_level;
    Rng       think_rng;
    Card      think_result;
    uint32_t  think_start;
    int       think_gen;
    /* tutorial recommendation */
    char      rec[2][160];
    int       rec_for_trick;
    int       hand_start_msg;
    Card      cpu_incoming;     /* card flying to the computer's hand */
} Play;

static Play P;

/* ---------------- messages ---------------- */

static void msg_clear(void) { memset(P.msg, 0, sizeof P.msg); }

static void msg_set(int line, uint32_t col, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(P.msg[line], sizeof P.msg[line], fmt, ap);
    va_end(ap);
    P.msg_col[line] = col;
}

static void card_name_short(Card c, char *b, int n)
{
    snprintf(b, (size_t)n, "%s OF %s", rank_name(CARD_RANK(c)), suit_name(CARD_SUIT(c)));
}

/* ---------------- hand display order ---------------- */

static int disp_suit_rank(const Config *cfg, int trump, int suit)
{
    static const int base[4] = { 2, 3, 1, 0 }; /* spades, hearts, clubs, diamonds alternate colours */
    int r = base[suit];
    if (cfg->trump_first && suit == trump) r = -1;
    return r;
}

static int display_order(const App *app, const Card *hand, int n, Card *out)
{
    const Config *cfg = &app->cfg;
    int i, j, trump = app->sess.hand.trump;
    memcpy(out, hand, (size_t)n);
    if (cfg->sort_mode == SORT_NONE) return n;
    for (i = 1; i < n; i++) {
        Card c = out[i];
        for (j = i - 1; j >= 0; j--) {
            Card d = out[j];
            long kc, kd;
            if (cfg->sort_mode == SORT_SUIT) {
                kc = disp_suit_rank(cfg, trump, CARD_SUIT(c)) * 100 + (cfg->sort_desc ? -CARD_RANK(c) : CARD_RANK(c));
                kd = disp_suit_rank(cfg, trump, CARD_SUIT(d)) * 100 + (cfg->sort_desc ? -CARD_RANK(d) : CARD_RANK(d));
            } else {
                kc = (cfg->trump_first && CARD_SUIT(c) == trump ? -1000 : 0) + (cfg->sort_desc ? -CARD_RANK(c) : CARD_RANK(c)) * 10 + disp_suit_rank(cfg, -1, CARD_SUIT(c));
                kd = (cfg->trump_first && CARD_SUIT(d) == trump ? -1000 : 0) + (cfg->sort_desc ? -CARD_RANK(d) : CARD_RANK(d)) * 10 + disp_suit_rank(cfg, -1, CARD_SUIT(d));
            }
            if (kd <= kc) break;
            out[j + 1] = d;
        }
        out[j + 1] = c;
    }
    return n;
}

static int hand_step(int n) { return n <= 1 ? 0 : (n > 11 ? 44 : 50); }
static int hand_x0(int n) { return (SCREEN_W - (hand_step(n) * (n - 1) + CARD_W)) / 2; }
static int cpu_step(int n) { (void)n; return 34; }
static int cpu_x0(int n) { return (SCREEN_W - (cpu_step(n) * (n > 0 ? n - 1 : 0) + CARD_W)) / 2; }

static int slot_of(const App *app, Card c, int *x)
{
    Card ord[13];
    const HandState *h = &app->sess.hand;
    int n = display_order(app, h->hand[0], h->hand_n[0], ord), i;
    for (i = 0; i < n; i++) if (ord[i] == c) { *x = hand_x0(n) + i * hand_step(n); return i; }
    *x = hand_x0(n);
    return -1;
}

/* ---------------- timing ---------------- */

static uint32_t A(const App *app, uint32_t ms) { return anim_scale(app->cfg.anim_speed, ms); }

static void play_snd(int id) { sound_play((SoundId)id); }

/* ---------------- statistics and saving ---------------- */

static void autosave(App *app)
{
    char path[600];
    if (app->tutorial_game) return;
    if (!app->cfg.autosave) { app->unsaved_progress = 1; return; }
    save_slot_path(SAVE_AUTOSLOT, path, sizeof path);
    if (data_dir()[0] && save_session(&app->sess, path)) app->unsaved_progress = 0;
    else { app->unsaved_progress = 1; app_set_status(app, "AUTOMATIC SAVE FAILED."); }
}

void play_abandon_if_needed(App *app)
{
    Session *s = &app->sess;
    if (!app->sess_live || app->tutorial_game || !s->hand_active || !app->unsaved_progress) return;
    stats_record_abandoned(&app->stats, s->difficulty, s->variant, s->hints_this_hand || s->counting_this_hand,
                           s->play_ms_this_hand / 1000);
    app_save_stats(app);
    app->unsaved_progress = 0;
    s->hand_active = 0;
}

void play_record_hand_stats(App *app)
{
    Session *s = &app->sess;
    HandResult *r = &s->last_result;
    int assisted = s->hints_this_hand > 0 || s->counting_this_hand > 0;
    int res = r->winner < 0 ? 0 : (r->winner == 0 ? 1 : -1);
    if (app->tutorial_game) return;
    if (assisted) s->match_assisted = 1;
    stats_record_hand(&app->stats, s->difficulty, s->variant, assisted, res,
                      s->hand.prelim_won[0], s->hand.final_won[0], r->points[0], r->points[1],
                      r->counted[0] - r->counted[1], s->hints_this_hand, s->counting_this_hand,
                      s->play_ms_this_hand / 1000);
    if (s->match.finished)
        stats_record_match(&app->stats, s->difficulty, s->variant, s->match_assisted,
                           s->match.winner < 0 ? 0 : (s->match.winner == 0 ? 1 : -1));
    app_save_stats(app);
}

/* ---------------- computer thinking (background thread) ---------------- */

static int think_fn(void *data)
{
    Play *p = (Play *)data;
    p->think_result = ai_choose(&p->think_info, p->think_level, &p->think_rng, NULL);
    SDL_AtomicSet(&p->think_done, 1);
    return 0;
}

static void think_wait(void)
{
    if (P.thread) { SDL_WaitThread(P.thread, NULL); P.thread = NULL; }
}

static void think_start(App *app)
{
    think_wait();
    make_info(&app->sess.hand, PLAYER_CPU, &P.think_info);    /* only legitimate information */
    P.think_level = app->tutorial_game ? 0 : app->sess.difficulty;
    P.think_rng = app->sess.ai_rng;
    P.think_result = NO_CARD;
    P.think_start = app->now;
    SDL_AtomicSet(&P.think_done, 0);
    P.thread = SDL_CreateThread(think_fn, "gw_ai", &P);
    if (!P.thread) think_fn(&P);  /* fall back to thinking on the main thread */
}

/* ---------------- flow ---------------- */

static void set_turn_messages(App *app)
{
    const HandState *h = &app->sess.hand;
    if (h->turn == PLAYER_HUMAN) {
        if (h->trick[PLAYER_CPU] == NO_CARD) msg_set(2, C_YELLOW, "YOUR LEAD. PLAY ANY CARD.");
        else msg_set(2, C_YELLOW, "YOUR TURN.");
    } else {
        msg_set(2, C_LGRAY, "%s IS THINKING...", app->sess.cpu_name);
    }
}

static void compute_recommendation(App *app)
{
    InfoState inf;
    AiAdvice adv;
    Rng r;
    if (!app->tutorial_game) return;
    think_wait();
    make_info(&app->sess.hand, PLAYER_HUMAN, &inf);
    r = app->sess.ai_rng;
    ai_set_fixed_samples(120);      /* reproducible guidance in the practice hand */
    ai_hint(&inf, &r, &adv);
    ai_set_fixed_samples(0);
    P.hint = adv.card;
    snprintf(P.rec[0], sizeof P.rec[0], "RECOMMENDATION: %.140s", adv.line1 + 4);
    snprintf(P.rec[1], sizeof P.rec[1], "%s", adv.line2);
}

static void next_turn(App *app)
{
    HandState *h = &app->sess.hand;
    P.sel = -1;
    P.hint = NO_CARD;
    P.rec[0][0] = P.rec[1][0] = 0;
    if (h->phase == PHASE_DONE) { P.ps = PS_END; return; }
    if (hand_trick_complete(h)) { P.ps = PS_TRICK; P.trick_shown_at = app->now; return; }
    set_turn_messages(app);
    if (h->turn == PLAYER_HUMAN) {
        P.ps = PS_HUMAN;
        compute_recommendation(app);
    } else {
        P.ps = PS_CPU;
        think_start(app);
    }
}

static void start_hand_anim(App *app)
{
    HandState *h = &app->sess.hand;
    Card ord[13];
    int n, i, k = 0, dx = 290, dy = 180;
    uint32_t step = A(app, 55), dur = A(app, 160);
    anim_clear(&P.anim);
    n = display_order(app, h->hand[0], h->hand_n[0], ord);
    for (i = 0; i < 26; i++) {
        int p = (i % 2 == 0) ? OTHER(h->dealer) : h->dealer, slot = i / 2;
        if (p == PLAYER_HUMAN) {
            /* deal face down; cards turn up in hand when the deal ends */
            anim_move(&P.anim, ord[slot], 0, dx, dy, hand_x0(n) + slot * hand_step(n), HAND_Y, step * (uint32_t)k, dur, SND_DEAL);
        } else {
            anim_move(&P.anim, (Card)(0xC0 + slot), 0, dx, dy, cpu_x0(13) + slot * cpu_step(13), CPU_Y, step * (uint32_t)k, dur, SND_DEAL);
        }
        k++;
    }
    anim_move(&P.anim, 0xE0, 0, dx, dy, STOCK_X, STOCK_Y, step * (uint32_t)k, dur, SND_DEAL);
    anim_flip(&P.anim, hand_upcard(h), UP_X, UP_Y, step * (uint32_t)k + dur, A(app, 240), SND_FLIP);
    anim_start(&P.anim, app->now);
    P.ps = PS_DEAL;
}

static void begin_hand(App *app, int cut_point)
{
    char a[40], b[40];
    HandState *h;
    session_deal(&app->sess, cut_point);
    h = &app->sess.hand;
    msg_clear();
    P.sel = -1;
    P.cursor = 0;
    P.hint = NO_CARD;
    P.pending_phase = P.pending_end = 0;
    card_name_short(h->trump_card, a, sizeof a);
    if (app->sess.cut_human != NO_CARD && app->sess.match.hands_played == 0) {
        char ch[40], cc[40];
        card_name_short(app->sess.cut_human, ch, sizeof ch);
        card_name_short(app->sess.cut_cpu, cc, sizeof cc);
        msg_set(0, C_LCYAN, "YOU CUT THE %s; %s CUT THE %s.", ch, app->sess.cpu_name, cc);
    }
    if (h->dealer == PLAYER_HUMAN)
        msg_set(1, C_WHITE, "YOU DEAL. THE EXPOSED CARD IS THE %s: %s ARE TRUMP.", a, suit_name(h->trump));
    else
        msg_set(1, C_WHITE, "%s DEALS. THE EXPOSED CARD IS THE %s: %s ARE TRUMP.", app->sess.cpu_name, a, suit_name(h->trump));
    if (h->variant == VAR_HIGH_LOW) {
        snprintf(b, sizeof b, "%s", h->high_game ? "RED: A HIGH GAME. WIN TRICKS." : "BLACK: A LOW GAME. AVOID TRICKS.");
        msg_set(2, h->high_game ? C_LRED : C_WHITE, "%s", b);
    } else msg_set(2, C_WHITE, " ");
    app->unsaved_progress = 1;
    start_hand_anim(app);
    autosave(app);
}

static void deal_next_hand(App *app)
{
    /* the non-dealer cuts: the player may choose when that option is on */
    int dealer = app->sess.next_dealer;
    if (app->cfg.manual_cut && dealer == PLAYER_CPU && !app->tutorial_game) {
        P.ps = PS_CUT_WAIT;
        app_push(app, SCR_CUT);
        return;
    }
    begin_hand(app, app->tutorial_game ? 26 : -1);
}

static void enter_play(App *app)
{
    app->sess_live = 1;
    app_goto(app, SCR_PLAY);
}

void play_new_match(App *app)
{
    think_wait();
    app->tutorial_game = 0;
    session_new_match(&app->sess, &app->cfg, 0);
    enter_play(app);
    memset(&P.anim, 0, sizeof P.anim);
    deal_next_hand(app);
}

void play_start_tutorial_hand(App *app)
{
    Config c = app->cfg;
    think_wait();
    c.variant = VAR_TRADITIONAL;
    c.scoring = SCORE_DIFFERENCE;
    c.match_format = MATCH_SINGLE;
    c.difficulty = AI_BEGINNER;
    c.first_dealer = DEALER_COMPUTER;
    session_new_match(&app->sess, &c, 19920315ULL);   /* the same deal every time */
    app->tutorial_game = 1;
    app->sess_live = 1;
    app_push(app, SCR_PLAY);
    deal_next_hand(app);
}

void play_resume(App *app)
{
    think_wait();
    enter_play(app);
    msg_clear();
    anim_clear(&P.anim);
    P.pending_phase = P.pending_end = 0;
    if (!app->sess.hand_active) {
        if (app->sess.match.finished) { app_push(app, SCR_MATCHEND); return; }
        deal_next_hand(app);
        return;
    }
    msg_set(0, C_LCYAN, "SAVED GAME RESTORED. TRUMP IS %s.", suit_name(app->sess.hand.trump));
    next_turn(app);
}

static void human_play(App *app, Card c)
{
    HandState *h = &app->sess.hand;
    int x, r;
    slot_of(app, c, &x);
    r = hand_play(h, PLAYER_HUMAN, c);
    if (r != PLAY_OK) return;
    anim_clear(&P.anim);
    anim_move(&P.anim, c, 1, x, HAND_Y - 14, HUM_TRICK_X, HUM_TRICK_Y, 0, A(app, 180), SND_PLAY);
    anim_start(&P.anim, app->now);
    P.sel = -1;
    P.hint = NO_CARD;
    msg_set(2, C_WHITE, " ");
    P.ps = PS_PLAYING;
}

static void explain_illegal(App *app, Card c)
{
    HandState *h = &app->sess.hand;
    int r = hand_check_play(h, PLAYER_HUMAN, c);
    sound_play(SND_ILLEGAL);
    if (r == PLAY_MUST_FOLLOW) {
        Card lead = h->trick[h->leader];
        msg_set(2, C_LRED, "YOU MUST FOLLOW SUIT. %s WERE LED AND YOU HOLD %s.", suit_name(CARD_SUIT(lead)), suit_name(CARD_SUIT(lead)));
    } else if (r == PLAY_NOT_YOUR_TURN) {
        msg_set(2, C_LRED, "PLEASE WAIT. IT IS NOT YOUR TURN.");
    }
}

static void try_card(App *app, int disp_index)
{
    Card ord[13];
    const HandState *h = &app->sess.hand;
    int n = display_order(app, h->hand[0], h->hand_n[0], ord);
    Card c;
    if (disp_index < 0 || disp_index >= n) return;
    c = ord[disp_index];
    P.cursor = disp_index;
    if (hand_check_play(h, PLAYER_HUMAN, c) != PLAY_OK) { explain_illegal(app, c); return; }
    if (app->cfg.confirm_mode && P.sel != disp_index) {
        P.sel = disp_index;
        sound_play(SND_SELECT);
        if (app->cfg.show_instructions) msg_set(2, C_YELLOW, "CLICK THE CARD AGAIN (OR PRESS ENTER) TO PLAY IT.");
        return;
    }
    human_play(app, c);
}

static void collect_trick(App *app)
{
    HandState *h = &app->sess.hand;
    TrickResult tr;
    Card t0 = h->trick[0], t1 = h->trick[1], up = hand_upcard(h);
    int x, pile_x, pile_y, phase_before = h->phase;
    uint32_t d = 0, dur = A(app, 220);
    char a[40], b[40];

    hand_resolve_trick(h, &tr);
    anim_clear(&P.anim);
    pile_x = tr.winner == PLAYER_HUMAN ? PILE_HUM_X : PILE_CPU_X;
    pile_y = tr.winner == PLAYER_HUMAN ? PILE_HUM_Y : PILE_CPU_Y;
    anim_move(&P.anim, t1, 1, CPU_TRICK_X, CPU_TRICK_Y, pile_x, pile_y, d, dur, SND_PLAY);
    anim_move(&P.anim, t0, 1, HUM_TRICK_X, HUM_TRICK_Y, pile_x, pile_y, d, dur, -1);
    d += dur;
    if (phase_before == PHASE_PRELIM) {
        Card mine = tr.winner == PLAYER_HUMAN ? tr.winner_drew : tr.loser_drew;
        int cpu_n = h->hand_n[1];
        slot_of(app, mine, &x);
        P.cpu_incoming = tr.winner == PLAYER_HUMAN ? 0xD0 : up;
        if (tr.winner == PLAYER_HUMAN) {
            anim_move(&P.anim, up, 1, UP_X, UP_Y, x, HAND_Y, d, dur, SND_DEAL);
            anim_move(&P.anim, 0xD0, 0, STOCK_X, STOCK_Y, cpu_x0(cpu_n) + (cpu_n - 1) * cpu_step(cpu_n), CPU_Y, d + dur / 2, dur, SND_DEAL);
            card_name_short(up, a, sizeof a);
            card_name_short(tr.loser_drew, b, sizeof b);
            msg_set(0, C_LGREEN, "YOU WIN THE TRICK AND RECEIVE THE %s.", a);
            msg_set(1, C_WHITE, "%s DRAWS THE CONCEALED CARD.", app->sess.cpu_name);
        } else {
            anim_move(&P.anim, up, 1, UP_X, UP_Y, cpu_x0(cpu_n) + (cpu_n - 1) * cpu_step(cpu_n), CPU_Y, d, dur, SND_DEAL);
            anim_move(&P.anim, tr.loser_drew, 0, STOCK_X, STOCK_Y, x, HAND_Y, d + dur / 2, dur, SND_DEAL);
            card_name_short(up, a, sizeof a);
            card_name_short(tr.loser_drew, b, sizeof b);
            msg_set(0, C_LRED, "%s WINS THE TRICK AND TAKES THE %s.", app->sess.cpu_name, a);
            msg_set(1, C_WHITE, "YOU RECEIVE THE %s.", b);
        }
        d += dur + dur / 2;
        if (h->phase == PHASE_PRELIM) anim_flip(&P.anim, hand_upcard(h), UP_X, UP_Y, d, A(app, 240), SND_FLIP);
    } else {
        msg_set(0, tr.winner == PLAYER_HUMAN ? C_LGREEN : C_LRED, "%s THE TRICK.",
                tr.winner == PLAYER_HUMAN ? "YOU WIN" : (snprintf(a, sizeof a, "%s WINS", app->sess.cpu_name), a));
        msg_set(1, C_WHITE, " ");
    }
    anim_start(&P.anim, app->now);
    sound_play(tr.winner == PLAYER_HUMAN ? SND_TRICK_WIN : SND_TRICK_LOSE);
    P.pending_phase = tr.phase_changed;
    P.pending_end = tr.hand_over;
    P.ps = PS_COLLECT;
    if (!tr.hand_over) autosave(app);
}

static void finish_hand(App *app)
{
    Session *s = &app->sess;
    char path[600];
    session_finish_hand(s);
    play_record_hand_stats(app);
    P.score_flash_until = app->now + 1500;
    if (s->last_result.winner == 0) sound_play(s->match.finished ? SND_MATCH_WIN : SND_HAND_WIN);
    else if (s->last_result.winner == 1) sound_play(s->match.finished ? SND_MATCH_LOSE : SND_HAND_LOSE);
    if (!app->tutorial_game) {
        save_slot_path(SAVE_AUTOSLOT, path, sizeof path);
        if (s->match.finished) remove(path);      /* nothing left to resume */
        else if (app->cfg.autosave) save_session(s, path);
    }
    app->unsaved_progress = 0;
    app_push(app, SCR_RESULTS);
}

/* ---------------- play screen callbacks ---------------- */

static void play_enter(App *app) { (void)app; P.last_tick = 0; }

void play_shutdown(void) { think_wait(); }

static void new_game_yes(App *app, int yes)
{
    if (!yes) return;
    play_abandon_if_needed(app);
    play_new_match(app);
}

static void do_hint(App *app)
{
    InfoState inf;
    AiAdvice adv;
    Rng r;
    if (P.ps != PS_HUMAN) { app_set_status(app, "A HINT IS AVAILABLE ONLY ON YOUR TURN."); return; }
    if (!app->cfg.hints_enabled && !app->tutorial_game) { app_set_status(app, "HINTS ARE DISABLED IN THE CONFIGURATION."); return; }
    think_wait();
    make_info(&app->sess.hand, PLAYER_HUMAN, &inf);   /* same restrictions as the computer */
    r = app->sess.ai_rng;
    ai_hint(&inf, &r, &adv);
    P.hint = adv.card;
    if (!app->tutorial_game) { app->sess.hints_this_hand++; app->unsaved_progress = 1; }
    msg_set(1, C_YELLOW, "%s", adv.line1);
    msg_set(2, C_WHITE, "%s", adv.line2);
    {
        Card ord[13];
        int n = display_order(app, app->sess.hand.hand[0], app->sess.hand.hand_n[0], ord), i;
        for (i = 0; i < n; i++) if (ord[i] == adv.card) { P.cursor = i; if (app->cfg.confirm_mode) P.sel = i; }
    }
    sound_play(SND_SELECT);
}

static void play_command(App *app, int cmd)
{
    switch (cmd) {
    case 0: help_open_section(app, help_context_section(app)); break;
    case 1:
        if (app->tutorial_game) { app_set_status(app, "FINISH OR LEAVE THE PRACTICE HAND FIRST (F10)."); break; }
        if (app->cfg.confirm_new && app->sess.hand_active)
            dialog_open(app, "NEW GAME", "ABANDON THE CURRENT GAME AND START A NEW ONE?", new_game_yes, 1);
        else new_game_yes(app, 1);
        break;
    case 2:
        if (app->tutorial_game) app_set_status(app, "THE PRACTICE HAND CANNOT BE SAVED.");
        else slots_open(app, 1);
        break;
    case 3: slots_open(app, 0); break;
    case 4: do_hint(app); break;
    case 5:
        app->cfg.sort_mode = (uint8_t)((app->cfg.sort_mode + 1) % 3);
        app_save_config(app);
        app_set_status(app, app->cfg.sort_mode == SORT_SUIT ? "HAND SORTED BY SUIT." :
                            app->cfg.sort_mode == SORT_RANK ? "HAND SORTED BY RANK." : "HAND SHOWN AS DEALT.");
        P.sel = -1;
        sound_play(SND_MENU);
        break;
    case 6: app_push(app, SCR_GAMEMENU); break;
    }
}

static void play_event(App *app, const InputEvent *ev)
{
    int id = -1;
    if (ev->type == EV_CLICK) id = ui_hit(ev->x, ev->y);
    if (ev->type == EV_KEY) {
        switch (ev->key) {
        case SDLK_F1: play_command(app, 0); return;
        case SDLK_F2: play_command(app, 1); return;
        case SDLK_F3: play_command(app, 2); return;
        case SDLK_F4: if (!(ev->mod & KMOD_ALT)) play_command(app, 3); return;
        case SDLK_F5: play_command(app, 4); return;
        case SDLK_F6: play_command(app, 5); return;
        case SDLK_F7: app_push(app, SCR_REVIEW); return;
        case SDLK_F8: app_push(app, SCR_CARDHIST); return;
        case SDLK_F10: play_command(app, 6); return;
        default: break;
        }
    }
    if (id >= 900 && id < 907) { play_command(app, id - 900); return; }

    /* interrupt animations */
    if (anim_busy(&P.anim, app->now) && (ev->type == EV_CLICK || (ev->type == EV_KEY && (ev->key == SDLK_SPACE || ev->key == SDLK_RETURN)))) {
        anim_finish(&P.anim);
        return;
    }
    if (P.ps == PS_TRICK) {
        if ((ev->type == EV_CLICK) || (ev->type == EV_KEY && (ev->key == SDLK_SPACE || ev->key == SDLK_RETURN))) collect_trick(app);
        return;
    }
    if (P.ps != PS_HUMAN) {
        if (ev->type == EV_KEY && ev->key == SDLK_ESCAPE) app_push(app, SCR_GAMEMENU);
        return;
    }
    if (ev->type == EV_CLICK) {
        if (id >= 500 && id < 513) try_card(app, id - 500);
        else P.sel = -1;
    } else if (ev->type == EV_RCLICK) {
        P.sel = -1;
    } else if (ev->type == EV_KEY) {
        Card ord[13];
        int n = display_order(app, app->sess.hand.hand[0], app->sess.hand.hand_n[0], ord);
        switch (ev->key) {
        case SDLK_LEFT: P.cursor = (P.cursor + n - 1) % n; P.sel = -1; sound_play(SND_MENU); break;
        case SDLK_RIGHT: P.cursor = (P.cursor + 1) % n; P.sel = -1; sound_play(SND_MENU); break;
        case SDLK_HOME: P.cursor = 0; break;
        case SDLK_END: P.cursor = n - 1; break;
        case SDLK_RETURN: case SDLK_UP: try_card(app, P.cursor); break;
        case SDLK_DOWN: P.sel = -1; break;
        case SDLK_ESCAPE: if (P.sel >= 0) P.sel = -1; else app_push(app, SCR_GAMEMENU); break;
        default: break;
        }
    }
}

static void play_update(App *app)
{
    HandState *h = &app->sess.hand;
    uint32_t dt = P.last_tick ? app->now - P.last_tick : 0;
    P.last_tick = app->now;
    if (dt > 1000) dt = 1000;
    if (!app->paused && app->sess.hand_active) app->sess.play_ms_this_hand += dt;
    if (anim_busy(&P.anim, app->now)) return;

    switch (P.ps) {
    case PS_DEAL:
        next_turn(app);
        break;
    case PS_CPU: {
        static const uint32_t min_ms[3] = { 250, 650, 1300 };
        if (!SDL_AtomicGet(&P.think_done)) break;
        if (app->now - P.think_start < min_ms[app->cfg.cpu_speed % 3]) break;
        think_wait();
        app->sess.ai_rng = P.think_rng;
        if (P.think_result == NO_CARD || hand_play(h, PLAYER_CPU, P.think_result) != PLAY_OK) {
            /* never happens with a correct AI; keep the game legal regardless */
            Card l[13];
            if (hand_legal_moves(h, PLAYER_CPU, l) > 0) { P.think_result = l[0]; hand_play(h, PLAYER_CPU, l[0]); }
        }
        {
            int n = h->hand_n[1] + 1;
            anim_clear(&P.anim);
            anim_move(&P.anim, P.think_result, 1, cpu_x0(n) + (n - 1) * cpu_step(n), CPU_Y, CPU_TRICK_X, CPU_TRICK_Y, 0, A(app, 200), SND_PLAY);
            anim_start(&P.anim, app->now);
        }
        msg_set(2, C_WHITE, " ");
        P.ps = PS_PLAYING;
        break;
    }
    case PS_PLAYING:
        if (hand_trick_complete(h)) {
            int lead = h->leader, w = trick_winner(h->trump, h->trick[lead], h->trick[OTHER(lead)]) ? OTHER(lead) : lead;
            P.trick_winner = w;
            P.trick_shown_at = app->now;
            P.ps = PS_TRICK;
            msg_set(2, C_YELLOW, "%s%s", w == PLAYER_HUMAN ? "YOU WIN THE TRICK." : "THE COMPUTER WINS THE TRICK.",
                    app->cfg.auto_collect ? "" : "  CLICK OR PRESS SPACE.");
        } else next_turn(app);
        break;
    case PS_TRICK: {
        static const uint32_t show[4] = { 300, 650, 1000, 1700 };
        if (app->cfg.auto_collect && app->now - P.trick_shown_at > show[app->cfg.anim_speed & 3]) collect_trick(app);
        break;
    }
    case PS_COLLECT:
        if (P.pending_end) { P.pending_end = 0; P.ps = PS_END; finish_hand(app); }
        else if (P.pending_phase) { P.pending_phase = 0; P.ps = PS_PHASE_WAIT; sound_play(SND_PHASE); app_push(app, SCR_PHASE); }
        else next_turn(app);
        break;
    case PS_PHASE_WAIT:
        /* returned from the phase screen */
        next_turn(app);
        break;
    default:
        break;
    }
}

/* ---------------- drawing ---------------- */

static void draw_scoreboard(App *app)
{
    const Session *s = &app->sess;
    const HandState *h = &s->hand;
    char line[128], tgt[32];
    int flash = app->now < P.score_flash_until && ((app->now / 150) & 1);
    int tno = h->phase == PHASE_PRELIM ? h->tricks_done + 1 : h->tricks_done - 12;
    if (tno > 13) tno = 13;
    if (s->match.target > 0) snprintf(tgt, sizeof tgt, "TO %d", s->match.target);
    else if (match_hands_needed(s->match_format)) snprintf(tgt, sizeof tgt, "BEST OF %d", s->match_format == MATCH_BEST3 ? 3 : 5);
    else snprintf(tgt, sizeof tgt, "%s", s->match_format == MATCH_SINGLE ? "1 HAND" : "OPEN");
    gfx_fill(0, 0, SCREEN_W, 34, C_BLACK);
    snprintf(line, sizeof line, "MATCH %s  %.9s %d  %.9s %d  TRUMP ", tgt, s->cpu_name, s->match.points[1], s->player_name, s->match.points[0]);
    text_draw(4, 1, line, flash ? C_WHITE : C_YELLOW);
    {
        int x = 4 + text_width(line);
        char sym[2] = { (char)(1 + h->trump), 0 };
        text_draw(x, 1, sym, C_WHITE);
        snprintf(line, sizeof line, "  %s  TRICK %d/13", h->phase == PHASE_PRELIM ? "PRELIM" : "FINAL", tno);
        text_draw(x + 8, 1, line, C_YELLOW);
    }
    if (h->phase == PHASE_PRELIM && !app->cfg.show_prelim)
        snprintf(line, sizeof line, "%s  DEALER: %.12s", variant_short(h->variant), h->dealer == 0 ? s->player_name : s->cpu_name);
    else
        snprintf(line, sizeof line, "PRELIM: YOU %d CPU %d   FINAL: YOU %d CPU %d   %s",
                 h->prelim_won[0], h->prelim_won[1], h->final_won[0], h->final_won[1], variant_short(h->variant));
    text_draw_small(4, 20, line, C_LGRAY);
    if (h->variant == VAR_HIGH_LOW)
        text_draw_small(SCREEN_W - 8 * 22, 20, h->high_game ? "HIGH GAME: WIN TRICKS" : "LOW GAME: AVOID TRICKS", h->high_game ? C_LRED : C_WHITE);
    gfx_hline(0, 33, SCREEN_W, C_DGRAY);
}

static void draw_table(App *app)
{
    const Session *s = &app->sess;
    const HandState *h = &s->hand;
    Card ord[13];
    int n, i, cn, hv = ui_hover();
    uint32_t now = app->now;
    int dealing = P.ps == PS_DEAL && anim_busy(&P.anim, now);

    gfx_clear(app_bg(app));
    draw_scoreboard(app);

    /* computer's hand, face down */
    cn = h->hand_n[1];
    for (i = 0; i < cn; i++) {
        if (dealing) break;
        if (P.anim.running && i == cn - 1 && anim_hides(&P.anim, P.cpu_incoming, now)) continue;
        art_card_back(cpu_x0(cn) + i * cpu_step(cn), CPU_Y, app->cfg.card_back);
    }
    text_draw_small(cpu_x0(13) - 4 - 8 * (int)strlen(s->cpu_name), CPU_Y + 4, s->cpu_name, C_LGRAY);

    /* stock and exposed card */
    if (h->phase == PHASE_PRELIM && !dealing) {
        int left = hand_stock_left(h), k, layers = left > 20 ? 3 : left > 8 ? 2 : 1;
        Card up = hand_upcard(h);
        for (k = layers - 1; k >= 0; k--) art_card_back(STOCK_X - k * 2, STOCK_Y - k * 2, app->cfg.card_back);
        if (up != NO_CARD && !anim_hides(&P.anim, up, now)) art_card_face(UP_X, UP_Y, up);
        {
            char t[32];
            snprintf(t, sizeof t, "STOCK %d", left - 1);
            text_draw_small(STOCK_X, STOCK_Y + CARD_H + 6, t, C_LCYAN);
            text_draw_small(UP_X - 4, UP_Y + CARD_H + 6, "EXPOSED CARD", C_YELLOW);
            gfx_rect(UP_X - 3, UP_Y - 3, CARD_W + 6, CARD_H + 6, C_YELLOW);
        }
    } else if (h->phase != PHASE_PRELIM) {
        char t[48];
        ui_window(18, 146, 190, 100, "FINAL PHASE", C_BLUE);
        snprintf(t, sizeof t, "YOU      %2d", h->final_won[0]);
        text_draw(40, 172, t, C_WHITE);
        snprintf(t, sizeof t, "%-8.8s %2d", s->cpu_name, h->final_won[1]);
        text_draw(40, 192, t, C_WHITE);
        snprintf(t, sizeof t, "TRICKS LEFT %d", 13 - (h->tricks_done - 13));
        text_draw_small(40, 220, t, C_LCYAN);
    }

    /* trump indicator */
    gfx_rect(TRUMP_X, TRUMP_Y, 96, 76, C_YELLOW);
    text_draw(TRUMP_X + 28, TRUMP_Y + 3, "TRUMP", C_YELLOW);
    art_suit(h->trump, 31, TRUMP_X + 32, TRUMP_Y + 24, SUIT_IS_RED(h->trump) ? C_LRED : C_WHITE, 0);
    {
        char t[40];
        snprintf(t, sizeof t, "TRICKS: YOU %d", h->prelim_won[0] + h->final_won[0]);
        if (h->phase != PHASE_PRELIM || app->cfg.show_prelim) {
            snprintf(t, sizeof t, "YOU %d / CPU %d", h->phase == PHASE_PRELIM ? h->prelim_won[0] : h->final_won[0],
                     h->phase == PHASE_PRELIM ? h->prelim_won[1] : h->final_won[1]);
            text_draw_small(TRUMP_X - 4, TRUMP_Y + 84, t, C_LGRAY);
        }
    }

    /* the current trick */
    if (h->trick[1] != NO_CARD && !anim_hides(&P.anim, h->trick[1], now)) art_card_face(CPU_TRICK_X, CPU_TRICK_Y, h->trick[1]);
    if (h->trick[0] != NO_CARD && !anim_hides(&P.anim, h->trick[0], now)) art_card_face(HUM_TRICK_X, HUM_TRICK_Y, h->trick[0]);
    if (P.ps == PS_TRICK && hand_trick_complete(h)) {
        int w = P.trick_winner;
        art_card_highlight(w == 0 ? HUM_TRICK_X : CPU_TRICK_X, w == 0 ? HUM_TRICK_Y : CPU_TRICK_Y, C_YELLOW);
        ui_hot(150, 120, 340, 150, 950);
    }

    /* messages */
    for (i = 0; i < 3; i++) if (P.msg[i][0]) {
        char lines[2][96];
        int nl = text_wrap(P.msg[i], 78, lines, 2), k;
        for (k = 0; k < nl && k < 1; k++) text_draw(8, MSG_Y + i * 16, lines[k], P.msg_col[i]);
    }

    /* player's hand */
    n = display_order(app, h->hand[0], h->hand_n[0], ord);
    if (!dealing) {
        Card legal[13];
        int nl = (P.ps == PS_HUMAN) ? hand_legal_moves(h, PLAYER_HUMAN, legal) : 0;
        int hover_i = (P.ps == PS_HUMAN && hv >= 500 && hv < 513) ? hv - 500 : -1;
        for (i = 0; i < n; i++) {
            int x = hand_x0(n) + i * hand_step(n), y = HAND_Y, k, ok = 0;
            if (anim_hides(&P.anim, ord[i], now)) continue;
            for (k = 0; k < nl; k++) if (legal[k] == ord[i]) ok = 1;
            if (i == P.sel) y -= 14;
            else if (i == hover_i && ok) y -= 6;
            art_card_face(x, y, ord[i]);
            if (P.ps == PS_HUMAN && app->cfg.highlight_legal && !ok) gfx_darken(x + 1, y + 1, CARD_W - 2, CARD_H - 2);
            if (ord[i] == P.hint) art_card_highlight(x, y, C_YELLOW);
            else if (P.ps == PS_HUMAN && i == P.cursor && P.sel != i) gfx_hline(x + 2, HAND_Y + CARD_H + 3, (i == n - 1 ? CARD_W : hand_step(n)) - 4, C_YELLOW);
            if (P.ps == PS_HUMAN) ui_hot(x, y, i == n - 1 ? CARD_W : hand_step(n), CARD_H + (HAND_Y - y), 500 + i);
        }
    }
    text_draw_small(SCREEN_W - 8 - 8 * (int)strlen(s->player_name), HAND_Y - 12, s->player_name, C_LGRAY);

    anim_draw(&P.anim, now, app->cfg.card_back, play_snd);

    /* contextual instructions / tutorial recommendation */
    if (app->tutorial_game && P.ps == PS_HUMAN && P.rec[0][0]) {
        gfx_fill(0, 424, SCREEN_W, 38, 0xFF003000u);
        text_draw_small(6, 426, P.rec[0], C_YELLOW);
        {
            char l2[2][96];
            int nl = text_wrap(P.rec[1], 78, l2, 2), k;
            for (k = 0; k < nl; k++) text_draw_small(6, 437 + k * 10, l2[k], C_WHITE);
        }
    } else if (app->cfg.show_instructions) {
        const char *t = "";
        if (P.ps == PS_HUMAN) t = app->cfg.confirm_mode ? "CLICK A CARD TO RAISE IT, AGAIN TO PLAY. ARROWS+ENTER ALSO WORK. F5 HINT."
                                                        : "CLICK A CARD TO PLAY IT. ARROWS+ENTER ALSO WORK. F5 HINT.";
        else if (P.ps == PS_TRICK && !app->cfg.auto_collect) t = "CLICK THE TABLE OR PRESS SPACE TO COLLECT THE TRICK.";
        else if (P.ps == PS_CPU) t = "F7 REVIEWS THE LAST TRICK.  F8 SHOWS THE CARD HISTORY.";
        text_draw_small((SCREEN_W - 8 * (int)strlen(t)) / 2, 440, t, C_LCYAN);
    }
    {
        static const char *cmds[7] = { "F1 HELP", "F2 NEW", "F3 SAVE", "F4 LOAD", "F5 HINT", "F6 SORT", "F10 MENU" };
        ui_command_bar(cmds, 7, 900, SCREEN_H - 16);
    }
}

static void play_draw(App *app) { draw_table(app); }

const Screen SCREEN_PLAY = { play_enter, play_event, play_update, play_draw, 0 };

/* =================================================================== */
/* PHASE TRANSITION                                                    */
/* =================================================================== */

static void phase_event(App *app, const InputEvent *ev)
{
    if (ev->type == EV_CLICK || ev->type == EV_RCLICK ||
        (ev->type == EV_KEY && (ev->key == SDLK_SPACE || ev->key == SDLK_RETURN || ev->key == SDLK_ESCAPE)))
        app_pop(app);
}

static void phase_draw(App *app)
{
    const HandState *h = &app->sess.hand;
    char t[96];
    app_draw_below(app);
    ui_window(70, 110, 500, 230, "THE ENDGAME", C_BLUE);
    text_draw_center(136, "THE STOCK IS EXHAUSTED.", C_YELLOW);
    if (h->variant == VAR_ALL_TRICKS) {
        text_draw_center(160, "ALL 26 TRICKS COUNT TOWARD THE RESULT.", C_WHITE);
        snprintf(t, sizeof t, "SO FAR: YOU %d, %s %d.", h->prelim_won[0], app->sess.cpu_name, h->prelim_won[1]);
        text_draw_center(180, t, C_WHITE);
    } else {
        text_draw_center(160, "THE FINAL THIRTEEN TRICKS WILL DETERMINE THE WINNER.", C_WHITE);
        snprintf(t, sizeof t, "PRELIMINARY TRICKS (NOT COUNTED): YOU %d, %s %d.", h->prelim_won[0], app->sess.cpu_name, h->prelim_won[1]);
        text_draw_center(180, t, C_LGRAY);
    }
    if (h->variant == VAR_HIGH_LOW)
        text_draw_center(204, h->high_game ? "HIGH GAME: TRY TO WIN TRICKS." : "LOW GAME: TRY TO AVOID TRICKS.", h->high_game ? C_LRED : C_WHITE);
    if (h->leader == PLAYER_HUMAN) snprintf(t, sizeof t, "YOU WON THE LAST TRICK AND LEAD.");
    else snprintf(t, sizeof t, "%s WON THE LAST TRICK AND LEADS.", app->sess.cpu_name);
    text_draw_center(228, t, C_WHITE);
    text_draw_center(252, "EVERY CARD YOU HAVE NOT SEEN IS NOW IN YOUR OPPONENT'S HAND.", C_LCYAN);
    if (app->tutorial_game) text_draw_center(272, "TIP: F8 THEN C SHOWS WHICH CARDS ARE STILL UNACCOUNTED FOR.", C_LGREEN);
    text_draw_center(308, "PRESS SPACE OR CLICK TO CONTINUE", C_YELLOW);
}

const Screen SCREEN_PHASE = { NULL, phase_event, NULL, phase_draw, 1 };

/* =================================================================== */
/* CUTTING THE PACK                                                    */
/* =================================================================== */

static int g_cut = 26;

static void cut_enter(App *app) { (void)app; g_cut = 26; }

static void cut_done(App *app, int point)
{
    app_pop(app);
    begin_hand(app, point);
}

static void cut_event(App *app, const InputEvent *ev)
{
    if (ev->type == EV_KEY) {
        if (ev->key == SDLK_LEFT && g_cut > 4) g_cut--;
        else if (ev->key == SDLK_RIGHT && g_cut < 48) g_cut++;
        else if (ev->key == SDLK_RETURN || ev->key == SDLK_SPACE) cut_done(app, g_cut);
        else if (ev->key == SDLK_ESCAPE) cut_done(app, -1);
    } else if (ev->type == EV_CLICK) {
        int id = ui_hit(ev->x, ev->y);
        if (id >= 1004 && id <= 1048) cut_done(app, id - 1000);
        else if (id == 1) cut_done(app, -1);
    }
}

static void cut_draw(App *app)
{
    int i, hv = ui_hover();
    static const char *cmds[1] = { "ESC CUT AUTOMATICALLY" };
    gfx_clear(app_bg(app));
    ui_title_bar(app, "CUT THE PACK");
    text_draw_center(60, "THE COMPUTER WILL DEAL. CHOOSE WHERE TO CUT THE PACK.", C_WHITE);
    text_draw_center(80, "CLICK A POSITION, OR USE LEFT/RIGHT AND PRESS ENTER.", C_LCYAN);
    if (hv >= 1004 && hv <= 1048) g_cut = hv - 1000;
    for (i = 0; i < 52; i++) {
        int x = 30 + i * 10, y = 180 - (i >= g_cut ? 20 : 0);
        art_card_back(x, y, app->cfg.card_back);
        if (i >= 4 && i <= 48) ui_hot(x, 140, 10, 160, 1000 + i);
    }
    {
        char t[48];
        snprintf(t, sizeof t, "CUT AFTER %d CARDS", g_cut);
        text_draw_center(300, t, C_YELLOW);
    }
    ui_command_bar(cmds, 1, 1, SCREEN_H - 16);
}

const Screen SCREEN_CUT = { cut_enter, cut_event, NULL, cut_draw, 0 };

/* =================================================================== */
/* END OF HAND                                                         */
/* =================================================================== */

static int g_res_sel = 0;

typedef struct { const char *label; int action; } ResOpt;
enum { RA_NEXT, RA_REVIEW, RA_SAVE_MENU, RA_MENU, RA_MATCH, RA_LESSONS, RA_NEW_MATCH };

static int res_options(App *app, ResOpt *o)
{
    int n = 0;
    if (app->tutorial_game) {
        o[n].label = "RETURN TO THE LESSONS"; o[n++].action = RA_LESSONS;
        o[n].label = "REVIEW HAND"; o[n++].action = RA_REVIEW;
        o[n].label = "RETURN TO MAIN MENU"; o[n++].action = RA_MENU;
        return n;
    }
    if (app->sess.match.finished) {
        o[n].label = app->sess.match_format == MATCH_SINGLE ? "CONTINUE" : "MATCH RESULT"; o[n++].action = RA_MATCH;
        o[n].label = "REVIEW HAND"; o[n++].action = RA_REVIEW;
        o[n].label = "RETURN TO MAIN MENU"; o[n++].action = RA_MENU;
    } else {
        o[n].label = "PLAY NEXT HAND"; o[n++].action = RA_NEXT;
        o[n].label = "REVIEW HAND"; o[n++].action = RA_REVIEW;
        o[n].label = "SAVE AND RETURN TO MENU"; o[n++].action = RA_SAVE_MENU;
        o[n].label = "RETURN TO MAIN MENU"; o[n++].action = RA_MENU;
    }
    return n;
}

static int g_review_full = 0;

static void res_do(App *app, int action)
{
    sound_play(SND_SELECT);
    switch (action) {
    case RA_NEXT: app_pop(app); deal_next_hand(app); break;
    case RA_REVIEW: g_review_full = 1; app_push(app, SCR_REVIEW); break;
    case RA_SAVE_MENU: {
        char path[600];
        save_slot_path(SAVE_AUTOSLOT, path, sizeof path);
        if (save_session(&app->sess, path)) {
            app_goto(app, SCR_TITLE);
            app_set_status(app, "GAME SAVED. CHOOSE RESUME SAVED GAME TO CONTINUE.");
        } else dialog_open(app, "SAVE FAILED", "THE GAME COULD NOT BE SAVED.", NULL, 0);
        break;
    }
    case RA_MENU: app->tutorial_game = 0; app_goto(app, SCR_TITLE); break;
    case RA_MATCH: app_pop(app); app_push(app, SCR_MATCHEND); break;
    case RA_LESSONS: app->tutorial_game = 0; app_goto(app, SCR_TITLE); app_push(app, SCR_TUTORIAL); break;
    }
}

static void res_enter(App *app) { (void)app; g_res_sel = 0; }

static void res_event(App *app, const InputEvent *ev)
{
    ResOpt o[5];
    int n = res_options(app, o);
    if (ev->type == EV_KEY) {
        int d = key_digit(ev->key);
        if (d >= 1 && d <= n) { res_do(app, o[d - 1].action); return; }
        if (ev->key == SDLK_UP) g_res_sel = (g_res_sel + n - 1) % n;
        else if (ev->key == SDLK_DOWN) g_res_sel = (g_res_sel + 1) % n;
        else if (ev->key == SDLK_RETURN || ev->key == SDLK_SPACE) res_do(app, o[g_res_sel].action);
        else if (ev->key == SDLK_F1) help_open_section(app, 10);
    } else if (ev->type == EV_CLICK) {
        int id = ui_hit(ev->x, ev->y);
        if (id >= 100 && id < 100 + n) res_do(app, o[id - 100].action);
    }
}

static void res_draw(App *app)
{
    const Session *s = &app->sess;
    const HandState *h = &s->hand;
    const HandResult *r = &s->last_result;
    ResOpt o[5];
    const char *labels[5];
    char t[96];
    int n = res_options(app, o), i, hv = ui_hover();
    gfx_clear(app_bg(app));
    text_block_title(SCREEN_W / 2, 14, "END OF HAND", 3, 0xFFFF2020u, 0xFF900000u, C_BLACK);
    text_draw(300, 70, "YOU", C_YELLOW);
    snprintf(t, sizeof t, "%.10s", s->cpu_name);
    text_draw(400, 70, t, C_YELLOW);
    text_draw(96, 92, "PRELIMINARY TRICKS", C_WHITE);
    snprintf(t, sizeof t, "%3d", h->prelim_won[0]); text_draw(300, 92, t, C_WHITE);
    snprintf(t, sizeof t, "%3d", h->prelim_won[1]); text_draw(416, 92, t, C_WHITE);
    text_draw(96, 112, "FINAL TRICKS", C_WHITE);
    snprintf(t, sizeof t, "%3d", h->final_won[0]); text_draw(300, 112, t, C_WHITE);
    snprintf(t, sizeof t, "%3d", h->final_won[1]); text_draw(416, 112, t, C_WHITE);
    if (h->variant == VAR_ALL_TRICKS) {
        text_draw(96, 132, "TOTAL TRICKS COUNTED", C_WHITE);
        snprintf(t, sizeof t, "%3d", r->counted[0]); text_draw(300, 132, t, C_WHITE);
        snprintf(t, sizeof t, "%3d", r->counted[1]); text_draw(416, 132, t, C_WHITE);
    }
    text_draw(96, 152, "POINTS EARNED", C_WHITE);
    snprintf(t, sizeof t, "%3d", r->points[0]); text_draw(300, 152, t, C_LGREEN);
    snprintf(t, sizeof t, "%3d", r->points[1]); text_draw(416, 152, t, C_LGREEN);
    if (h->variant == VAR_HIGH_LOW) text_draw_center(174, h->high_game ? "(A HIGH GAME: MORE TRICKS WON)" : "(A LOW GAME: FEWER TRICKS WON)", C_LGRAY);
    snprintf(t, sizeof t, "%s", r->winner == 0 ? "YOU WIN THE HAND!" : r->winner == 1 ? "THE COMPUTER WINS THE HAND." : "THE HAND IS DRAWN.");
    text_draw_scaled((SCREEN_W - text_width(t) * 2) / 2, 194, t, r->winner == 0 ? C_YELLOW : C_LRED, 2, 2);
    if (!app->tutorial_game && s->match_format != MATCH_SINGLE) {
        text_draw_center(236, "MATCH SCORE", C_YELLOW);
        snprintf(t, sizeof t, "YOU: %4d        %.10s: %4d", s->match.points[0], s->cpu_name, s->match.points[1]);
        text_draw_center(256, t, (app->now < P.score_flash_until && ((app->now / 150) & 1)) ? C_WHITE : C_LGRAY);
        if (match_hands_needed(s->match_format)) {
            snprintf(t, sizeof t, "HANDS WON: YOU %d, COMPUTER %d (FIRST TO %d)", s->match.hands_won[0], s->match.hands_won[1], match_hands_needed(s->match_format));
            text_draw_center(274, t, C_LGRAY);
        } else if (s->match.target) {
            snprintf(t, sizeof t, "FIRST TO %d POINTS WINS THE MATCH", s->match.target);
            text_draw_center(274, t, C_LGRAY);
        }
    }
    if (app->tutorial_game) text_draw_center(250, "PRACTICE HAND COMPLETE. STATISTICS WERE NOT AFFECTED.", C_LGREEN);
    for (i = 0; i < n; i++) labels[i] = o[i].label;
    if (hv >= 100 && hv < 100 + n) g_res_sel = hv - 100;
    ui_menu_list(180, 310, labels, n, g_res_sel, 0, 100, 280);
}

const Screen SCREEN_RESULTS = { res_enter, res_event, NULL, res_draw, 0 };

/* =================================================================== */
/* MATCH END                                                           */
/* =================================================================== */

static void me_event(App *app, const InputEvent *ev)
{
    int id = ev->type == EV_CLICK ? ui_hit(ev->x, ev->y) : -1;
    if ((ev->type == EV_KEY && (ev->key == SDLK_1 || ev->key == SDLK_KP_1)) || id == 100) play_new_match(app);
    else if ((ev->type == EV_KEY && (ev->key == SDLK_2 || ev->key == SDLK_KP_2 || ev->key == SDLK_ESCAPE)) || id == 101) app_goto(app, SCR_TITLE);
}

static void me_draw(App *app)
{
    const Session *s = &app->sess;
    static const char *items[2] = { "PLAY A NEW MATCH", "RETURN TO MAIN MENU" };
    char t[96];
    int w = s->match.winner;
    gfx_clear(app_bg(app));
    title_draw_cards_decoration();
    text_block_title(SCREEN_W / 2, 50, w == 0 ? "VICTORY!" : w == 1 ? "DEFEAT" : "DRAWN", 4, w == 0 ? C_YELLOW : 0xFFFF2020u, w == 0 ? C_BROWN : 0xFF900000u, C_BLACK);
    text_draw_center(130, w == 0 ? "YOU WIN THE MATCH!" : w == 1 ? "THE COMPUTER WINS THE MATCH." : "THE MATCH IS DRAWN.", C_WHITE);
    snprintf(t, sizeof t, "%s", match_name(s->match_format));
    text_draw_center(160, t, C_LGRAY);
    snprintf(t, sizeof t, "FINAL SCORE:  YOU %d   %.10s %d", s->match.points[0], s->cpu_name, s->match.points[1]);
    text_draw_center(186, t, C_YELLOW);
    snprintf(t, sizeof t, "HANDS: WON %d  LOST %d  DRAWN %d", s->match.hands_won[0], s->match.hands_won[1], s->match.hands_drawn);
    text_draw_center(206, t, C_WHITE);
    ui_menu_list(200, 270, items, 2, -1, 0, 100, 240);
}

const Screen SCREEN_MATCHEND = { NULL, me_event, NULL, me_draw, 0 };

/* =================================================================== */
/* TRICK REVIEW (F7) AND FULL-HAND REVIEW                              */
/* =================================================================== */

static int g_rev_page = 0;

static void rev_enter(App *app) { (void)app; g_rev_page = 0; }

static void rev_event(App *app, const InputEvent *ev)
{
    int id = ev->type == EV_CLICK ? ui_hit(ev->x, ev->y) : -1;
    if ((ev->type == EV_KEY && (ev->key == SDLK_n || ev->key == SDLK_RIGHT || ev->key == SDLK_PAGEDOWN)) || id == 2) { if (g_review_full && g_rev_page < 2) g_rev_page++; }
    else if ((ev->type == EV_KEY && (ev->key == SDLK_p || ev->key == SDLK_LEFT || ev->key == SDLK_PAGEUP)) || id == 1) { if (g_rev_page > 0) g_rev_page--; }
    else if (ev->type == EV_RCLICK || id == 3 || (ev->type == EV_KEY && (ev->key == SDLK_ESCAPE || ev->key == SDLK_RETURN || ev->key == SDLK_F7 || ev->key == SDLK_r))) {
        g_review_full = 0;
        app_pop(app);
    }
}

static void draw_trick_row(App *app, int t, int x, int y)
{
    const HandState *h = &app->sess.hand;
    char buf[48];
    int lead = h->hist_leader[t], w = h->hist_winner[t];
    snprintf(buf, sizeof buf, "%2d", t + 1);
    text_draw_small(x, y + 12, buf, C_LGRAY);
    art_card_mini(x + 20, y, h->hist_card[t][lead]);
    art_card_mini(x + 48, y, h->hist_card[t][OTHER(lead)]);
    snprintf(buf, sizeof buf, "%s LED, %s WON", lead == 0 ? "YOU" : "CPU", w == 0 ? "YOU" : "CPU");
    text_draw_small(x + 80, y + 4, buf, w == 0 ? C_LGREEN : C_LRED);
    if (t < 13) {
        char cn[8];
        card_short_name(h->exposed[t], cn, sizeof cn);
        snprintf(buf, sizeof buf, "EXPOSED %s TO %s", cn, w == 0 ? "YOU" : "CPU");
        text_draw_small(x + 80, y + 16, buf, C_YELLOW);
    }
}

static void rev_draw(App *app)
{
    const HandState *h = &app->sess.hand;
    static const char *cmds[3] = { "P PREVIOUS", "N NEXT", "R RETURN" };
    gfx_clear(app_bg(app));
    if (!g_review_full) {
        int t = h->tricks_done - 1;
        ui_title_bar(app, "REVIEW LAST TRICK");
        if (t < 0) text_draw_center(200, "NO TRICK HAS BEEN COMPLETED YET.", C_WHITE);
        else {
            char buf[96], a[40], b[40];
            int lead = h->hist_leader[t], w = h->hist_winner[t];
            snprintf(buf, sizeof buf, "TRICK %d (%s PHASE)", t < 13 ? t + 1 : t - 12, t < 13 ? "PRELIMINARY" : "FINAL");
            text_draw_center(40, buf, C_YELLOW);
            art_card_face(220, 80, h->hist_card[t][1]);
            art_card_face(360, 80, h->hist_card[t][0]);
            text_draw(224, 170, app->sess.cpu_name, C_LGRAY);
            text_draw(364, 170, "YOU", C_LGRAY);
            snprintf(buf, sizeof buf, "%s LED. %s WON THE TRICK.", lead == 0 ? "YOU" : app->sess.cpu_name, w == 0 ? "YOU" : app->sess.cpu_name);
            text_draw_center(200, buf, w == 0 ? C_LGREEN : C_LRED);
            if (t < 13) {
                card_name_short(h->exposed[t], a, sizeof a);
                snprintf(buf, sizeof buf, "THE EXPOSED %s WENT TO %s.", a, w == 0 ? "YOU" : app->sess.cpu_name);
                text_draw_center(224, buf, C_YELLOW);
                if (w == 1) {
                    card_name_short(h->concealed[t], b, sizeof b);
                    snprintf(buf, sizeof buf, "YOU DREW THE %s FROM THE STOCK.", b);
                    text_draw_center(244, buf, C_WHITE);
                } else text_draw_center(244, "THE COMPUTER DREW A CONCEALED CARD.", C_WHITE);
            }
        }
        ui_command_bar(cmds + 2, 1, 3, SCREEN_H - 16);
        return;
    }
    /* full hand review after the hand has ended */
    if (g_rev_page < 2) {
        int t, base = g_rev_page * 13;
        ui_title_bar(app, g_rev_page == 0 ? "REVIEW HAND: PRELIMINARY TRICKS" : "REVIEW HAND: FINAL TRICKS");
        for (t = 0; t < 13 && base + t < h->tricks_done; t++)
            draw_trick_row(app, base + t, t < 7 ? 16 : 330, 26 + (t % 7) * 40);
    } else {
        /* reconstruct the dealt hands and the endgame hands */
        Card dealt[2][13], endh[2][13];
        int nd[2] = {0, 0}, ne[2] = {0, 0}, p, t, i;
        ui_title_bar(app, "REVIEW HAND: COMPLETE HANDS");
        for (p = 0; p < 2; p++) {
            uint8_t held[52] = {0};
            for (t = 0; t < h->tricks_done; t++) held[h->hist_card[t][p]] = 1;
            for (t = 0; t < 13 && t < h->tricks_done; t++) {
                Card drew = h->hist_winner[t] == p ? h->exposed[t] : h->concealed[t];
                if (drew < 52) held[drew] = 0;
            }
            for (i = 0; i < 52; i++) if (held[i] && nd[p] < 13) dealt[p][nd[p]++] = (Card)i;
            for (t = 13; t < h->tricks_done; t++) endh[p][ne[p]++] = h->hist_card[t][p];
        }
        for (p = 0; p < 2; p++) {
            int y = 30 + p * 210;
            text_draw(16, y, p == 0 ? "YOUR DEALT HAND" : "COMPUTER'S DEALT HAND", C_YELLOW);
            for (i = 0; i < nd[p]; i++) art_card_mini(16 + i * 30, y + 20, dealt[p][i]);
            text_draw(16, y + 64, p == 0 ? "YOUR ENDGAME HAND" : "COMPUTER'S ENDGAME HAND", C_YELLOW);
            for (i = 0; i < ne[p]; i++) art_card_mini(16 + i * 30, y + 84, endh[p][i]);
        }
    }
    ui_command_bar(cmds, 3, 1, SCREEN_H - 16);
}

const Screen SCREEN_REVIEW = { rev_enter, rev_event, NULL, rev_draw, 0 };

/* =================================================================== */
/* CARD HISTORY AND COUNTING REFERENCE (F8)                            */
/* =================================================================== */

static int g_ch_page = 0, g_ch_counted = 0;

static void ch_enter(App *app) { (void)app; g_ch_page = 0; g_ch_counted = 0; }

static void ch_show_counting(App *app)
{
    g_ch_page = 2;
    if (!g_ch_counted && !app->tutorial_game && app->sess.hand_active) {
        app->sess.counting_this_hand++;   /* recorded in statistics as assistance */
        app->unsaved_progress = 1;
        g_ch_counted = 1;
    }
}

static void ch_event(App *app, const InputEvent *ev)
{
    int id = ev->type == EV_CLICK ? ui_hit(ev->x, ev->y) : -1;
    if ((ev->type == EV_KEY && ev->key == SDLK_c) || id == 3) ch_show_counting(app);
    else if ((ev->type == EV_KEY && (ev->key == SDLK_n || ev->key == SDLK_RIGHT)) || id == 2) { if (g_ch_page < 1) g_ch_page++; else if (g_ch_page == 1) ch_show_counting(app); }
    else if ((ev->type == EV_KEY && (ev->key == SDLK_p || ev->key == SDLK_LEFT)) || id == 1) { if (g_ch_page > 0) g_ch_page--; }
    else if (ev->type == EV_RCLICK || id == 4 || (ev->type == EV_KEY && (ev->key == SDLK_ESCAPE || ev->key == SDLK_F8 || ev->key == SDLK_r || ev->key == SDLK_RETURN)))
        app_pop(app);
}

static void ch_draw(App *app)
{
    const HandState *h = &app->sess.hand;
    static const char *cmds[4] = { "P PREVIOUS", "N NEXT", "C COUNTING AID", "R RETURN" };
    gfx_clear(app_bg(app));
    if (g_ch_page < 2) {
        int t, base = g_ch_page * 13, shown = 0;
        ui_title_bar(app, g_ch_page == 0 ? "CARD HISTORY: PRELIMINARY TRICKS" : "CARD HISTORY: FINAL TRICKS");
        for (t = 0; t < 13 && base + t < h->tricks_done; t++, shown++)
            draw_trick_row(app, base + t, t < 7 ? 16 : 330, 26 + (t % 7) * 40);
        if (!shown) text_draw_center(200, "NO TRICKS IN THIS PHASE YET.", C_WHITE);
        {
            char buf[96];
            snprintf(buf, sizeof buf, "PRELIMINARY: YOU %d CPU %d    ENDGAME: YOU %d CPU %d",
                     h->prelim_won[0], h->prelim_won[1], h->final_won[0], h->final_won[1]);
            text_draw_center(312, buf, C_YELLOW);
        }
        text_draw_center(340, "CONCEALED CARDS DRAWN BY THE COMPUTER ARE NEVER SHOWN.", C_LCYAN);
    } else {
        InfoState inf;
        int s, r;
        static const int order[4] = { SPADES, HEARTS, CLUBS, DIAMONDS };
        make_info(h, PLAYER_HUMAN, &inf);
        ui_title_bar(app, "CARD-COUNTING REFERENCE");
        text_draw_small(16, 24, "WHAT YOU CAN KNOW FROM PLAY SO FAR. NOTHING HIDDEN IS REVEALED.", C_LCYAN);
        for (s = 0; s < 4; s++) {
            int suit = order[s], y = 50 + s * 64;
            char sym[2] = { (char)(1 + suit), 0 };
            text_draw_scaled(16, y + 10, sym, C_WHITE, 2, 2);
            for (r = 12; r >= 0; r--) {
                Card c = MAKE_CARD(suit, r);
                int x = 56 + (12 - r) * 44, loc = inf.card_loc[c];
                if (loc == LOC_PLAYED || loc == LOC_OPP_TRICK) {
                    int px, py;
                    art_card_mini(x, y, c);
                    for (py = y + 1; py < y + MINI_H - 1; py += 2)      /* light screen = played */
                        for (px = x + 1 + ((py / 2) & 1); px < x + MINI_W - 1; px += 3) gfx_pixel(px, py, C_LGRAY);
                    gfx_hline(x + 2, y + MINI_H / 2, MINI_W - 4, C_DGRAY);
                } else if (loc == LOC_MINE) {
                    art_card_mini(x, y, c);
                    gfx_rect(x - 1, y - 1, MINI_W + 2, MINI_H + 2, C_LGREEN);
                } else if (loc == LOC_OPP_KNOWN) {
                    art_card_mini(x, y, c);
                    gfx_rect(x - 1, y - 1, MINI_W + 2, MINI_H + 2, C_LRED);
                    gfx_rect(x - 2, y - 2, MINI_W + 4, MINI_H + 4, C_LRED);
                } else if (loc == LOC_UPCARD) {
                    art_card_mini(x, y, c);
                    gfx_rect(x - 1, y - 1, MINI_W + 2, MINI_H + 2, C_YELLOW);
                } else {
                    gfx_rect(x, y, MINI_W, MINI_H, C_DGRAY);
                    text_draw_small(x + 5, y + 4, rank_short(r), C_LGRAY);
                    text_draw_small(x + 9, y + 18, "?", C_DGRAY);
                }
            }
        }
        text_draw_small(16, 316, "DIMMED: PLAYED   GREEN: IN YOUR HAND   RED: KNOWN IN COMPUTER'S HAND", C_WHITE);
        text_draw_small(16, 328, "YELLOW: EXPOSED STOCK CARD   OUTLINE ONLY: NOT YET SEEN", C_WHITE);
        if (h->phase == PHASE_FINAL)
            text_draw_small(16, 344, "THE STOCK IS GONE: EVERY UNSEEN CARD IS IN THE COMPUTER'S HAND.", C_YELLOW);
        else {
            char buf[96];
            int unk = 0, i;
            for (i = 0; i < 52; i++) if (inf.card_loc[i] == LOC_UNKNOWN) unk++;
            snprintf(buf, sizeof buf, "UNSEEN CARDS: %d (IN THE COMPUTER'S HAND OR STILL IN THE STOCK)", unk);
            text_draw_small(16, 344, buf, C_YELLOW);
        }
        text_draw_small(16, 360, "USING THIS SCREEN IS RECORDED AS ASSISTANCE IN YOUR STATISTICS.", C_LGRAY);
    }
    ui_command_bar(cmds, 4, 1, SCREEN_H - 16);
}

const Screen SCREEN_CARDHIST = { ch_enter, ch_event, NULL, ch_draw, 0 };
