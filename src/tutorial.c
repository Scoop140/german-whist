/* tutorial.c - interactive lessons using predetermined positions */
#include "app.h"
#include "graphics.h"
#include "font.h"
#include "cardart.h"
#include "sound.h"
#include "rules.h"
#include <stdio.h>
#include <string.h>

enum { ST_TEXT, ST_PICK, ST_WINNER, ST_CHOICE, ST_PRACTICE };

typedef struct {
    int type;
    const char *text;
    const char *cards;    /* TEXT: illustration; PICK: hand; WINNER: "LEAD FOLLOW" */
    int trump;            /* -1: none shown */
    const char *led;      /* opponent's led card */
    const char *up;       /* exposed stock card */
    const char *correct;  /* PICK/WINNER: acceptable cards; CHOICE: options "A|B|C" */
    int answer;           /* CHOICE: correct option */
    const char *right;
    const char *wrong;
} TutStep;

typedef struct { const char *title; const TutStep *steps; int n; } Lesson;

#define N(x) ((int)(sizeof(x) / sizeof((x)[0])))

static const TutStep L1[] = {
    { ST_TEXT, "WELCOME TO GERMAN WHIST. This is a card game for two players: you and the computer. It is a TRICK-TAKING game: in each round, called a trick, both players play one card and the better card wins.", "AS KH QD JC", -1 },
    { ST_TEXT, "A hand of German Whist has two halves. In the first half you play for the card shown on top of the stock, building your hand. In the second half you play out the thirteen cards you have built. Under the usual rules, only the tricks of the second half count.", NULL, -1 },
    { ST_TEXT, "These lessons assume you have never played a trick-taking game. Each lesson explains one idea and then asks you to try it. If you choose wrongly, the lesson explains why and lets you try again. Press SPACE or click to continue.", NULL, -1 },
};
static const TutStep L2[] = {
    { ST_TEXT, "German Whist uses an ordinary pack of 52 cards with no jokers. There are four SUITS of thirteen cards each: clubs, diamonds, hearts and spades.", "AC AD AH AS", -1 },
    { ST_TEXT, "Hearts and diamonds are RED suits. Clubs and spades are BLACK suits. Each suit has an ace, king, queen and jack, and the number cards 10 down to 2.", "KH QH JH 10H 2H", -1 },
    { ST_PICK, "Click the QUEEN OF SPADES.", "2C 9D QS KH 5S 7C", -1, NULL, NULL, "QS", 0,
      "CORRECT. The queen of spades: a black court card.", "THAT IS NOT THE QUEEN OF SPADES. Look for the Q in the corner and the black spade symbol." },
    { ST_PICK, "Click any card from a RED suit.", "3C JS 8H 4S AC", -1, NULL, NULL, "8H", 0,
      "CORRECT. Hearts are red.", "THAT CARD IS FROM A BLACK SUIT. Red suits are hearts and diamonds." },
};
static const TutStep L3[] = {
    { ST_TEXT, "Within each suit the cards rank from ACE (highest) through KING, QUEEN, JACK, 10, 9 and so on down to 2 (lowest). The ace is always the highest card of its suit.", "AD KD QD JD 10D 2D", -1 },
    { ST_PICK, "Click the HIGHEST of these clubs.", "4C JC 9C KC 7C", -1, NULL, NULL, "KC", 0,
      "CORRECT. The king outranks the jack, 9, 7 and 4.", "THAT IS NOT THE HIGHEST. The order is A K Q J 10 9 8 7 6 5 4 3 2." },
    { ST_PICK, "Click the LOWEST of these hearts.", "QH 6H 10H 3H 8H", -1, NULL, NULL, "3H", 0,
      "CORRECT. The 3 is the lowest heart here.", "THERE IS A LOWER HEART. The 2 is the lowest card of any suit, then the 3." },
};
static const TutStep L4[] = {
    { ST_TEXT, "A TRICK is one card from each player. The first card is LED. The second player then plays a card. If both cards are of the same suit, the HIGHER card wins the trick.", "7C KC", -1 },
    { ST_TEXT, "The winner of a trick leads the first card of the next trick. Winning a trick therefore also gives you the choice of which suit to play next.", NULL, -1 },
    { ST_WINNER, "The 7 of clubs was led and the king of clubs was played. Click the card that WINS this trick.", "7C KC", -1, NULL, NULL, "KC", 0,
      "CORRECT. Same suit, so the higher card - the king - wins.", "BOTH CARDS ARE CLUBS, SO THE HIGHER CARD WINS. The king is higher than the 7." },
    { ST_WINNER, "The jack of diamonds was led and the 5 of diamonds was played. Click the WINNER.", "JD 5D", -1, NULL, NULL, "JD", 0,
      "CORRECT. The jack is higher than the 5.", "THE 5 IS LOWER THAN THE JACK, SO THE CARD LED WINS." },
};
static const TutStep L5[] = {
    { ST_TEXT, "You must FOLLOW SUIT: if you hold a card of the suit that was led, you must play one. You may choose WHICH card of that suit to play.", "9D -- JD 4D", -1 },
    { ST_TEXT, "Only if you have NO cards of the suit led may you play a card of another suit. A card of another suit cannot win - unless it is a trump (next lesson).", NULL, -1 },
    { ST_PICK, "The computer led the 9 of DIAMONDS. Play a LEGAL card.", "KS JD 3C 4D QH 8S", -1, "9D", NULL, "JD 4D", 0,
      "CORRECT. You held diamonds, so you had to play one.", "YOU HOLD DIAMONDS, SO YOU MUST FOLLOW SUIT WITH A DIAMOND." },
    { ST_PICK, "The computer led the 6 of CLUBS. You want to WIN the trick. Which card?", "2C 9C AH 5S QD", -1, "6C", NULL, "9C", 0,
      "CORRECT. You must play a club, and only the 9 beats the 6.", "TO WIN YOU MUST PLAY A CLUB HIGHER THAN THE 6." },
};
static const TutStep L6[] = {
    { ST_TEXT, "One suit each hand is TRUMP. A trump beats every card of the other suits, even an ace. In German Whist the trump suit is the suit of the first card turned up from the stock.", "7S XX", SPADES },
    { ST_TEXT, "You may only play a trump to a trick led in another suit when you cannot follow suit. If trumps are led, the higher trump wins.", NULL, SPADES },
    { ST_WINNER, "SPADES ARE TRUMP. The ace of hearts was led and you had no hearts, so you played the 2 of spades. Click the WINNER.", "AH 2S", SPADES, NULL, NULL, "2S", 0,
      "CORRECT. Any trump beats any card of another suit.", "SPADES ARE TRUMP. The 2 of spades is a trump and beats the ace of hearts." },
    { ST_WINNER, "HEARTS ARE TRUMP. The 10 of clubs was led and the king of diamonds was played. Click the WINNER.", "10C KD", HEARTS, NULL, NULL, "10C", 0,
      "CORRECT. The king of diamonds is neither a club nor a trump, so it cannot win.", "THE KING OF DIAMONDS DID NOT FOLLOW SUIT AND IS NOT A TRUMP, SO IT CANNOT WIN." },
    { ST_PICK, "HEARTS ARE TRUMP. The computer led the queen of clubs. You have no clubs. Win the trick.", "5H KH 3D 9S", HEARTS, "QC", NULL, "5H KH", 0,
      "CORRECT. Playing a trump when void in the suit led wins the trick. The 5 would have been cheaper than the king!", "A DIAMOND OR SPADE CANNOT WIN: IT IS NOT A CLUB AND NOT A TRUMP. PLAY A HEART (TRUMP)." },
};
static const TutStep L7[] = {
    { ST_TEXT, "Each player cuts a card; the LOWER card deals first (ace counts low). The dealer deals thirteen cards to each player, one at a time, starting with the other player.", "XX XX XX", -1 },
    { ST_TEXT, "The other 26 cards form the STOCK, face down. The top card of the stock is turned face up. Its suit is TRUMP for the whole hand. The non-dealer leads to the first trick, and the deal alternates each hand.", "XX 8H", HEARTS },
    { ST_CHOICE, "The first card turned up from the stock is the 8 of hearts. Later the jack of spades is turned up. Which suit is trump?", NULL, HEARTS, NULL, NULL, "HEARTS|SPADES|IT CHANGES EACH TRICK", 0,
      "CORRECT. The first exposed card sets trump for the whole hand.", "THE TRUMP SUIT NEVER CHANGES DURING A HAND. IT IS SET BY THE FIRST CARD TURNED UP." },
};
static const TutStep L8[] = {
    { ST_TEXT, "In the PRELIMINARY PHASE, every trick is played for the card face up on the stock. The WINNER takes that exposed card. The LOSER takes the next card, face down, without showing it.", "KH XX", -1 },
    { ST_TEXT, "So both players always hold thirteen cards. Under the traditional rules the thirteen preliminary tricks do not count - they only decide who gets which cards.", NULL, -1 },
    { ST_PICK, "CLUBS ARE TRUMP. The exposed card is the 2 of diamonds - not worth much. The computer led the ACE of spades. You have no spades. Discard an unwanted card.", "3H 10C KD 7D 4H", CLUBS, "AS", "2D", "3H 4H 7D", 0,
      "CORRECT. Discarding a low, useless card loses nothing important.", "THE 2 OF DIAMONDS IS NOT WORTH A TRUMP, AND THE KING OF DIAMONDS IS TOO GOOD TO THROW AWAY. DISCARD A LOW CARD YOU DO NOT NEED." },
};
static const TutStep L9[] = {
    { ST_TEXT, "Every trick in the first half is a chance to improve your hand. When the exposed card is strong - an ace or a high trump - it is usually worth winning.", "AH", -1 },
    { ST_PICK, "DIAMONDS ARE TRUMP. The exposed card is the ACE OF DIAMONDS, the best trump. The computer led the 10 of hearts. Win the ace as CHEAPLY as you can.", "QH AH 4H 9C 2D", DIAMONDS, "10H", "AD", "QH", 0,
      "CORRECT. The queen wins the trick and you keep your ace of hearts.", "WIN WITH THE LOWEST CARD THAT BEATS THE 10 - THE QUEEN. DO NOT WASTE THE ACE, AND THE 4 WOULD LOSE." },
};
static const TutStep L10[] = {
    { ST_TEXT, "Losing a trick on purpose is often right. If the exposed card is poor, the hidden card you get for losing is just as likely to be better - and you keep your high cards.", "3C XX", -1 },
    { ST_PICK, "SPADES ARE TRUMP. The exposed card is the 3 of clubs. The computer led the 8 of hearts. Sacrifice this trick.", "KH 5H JC 9S", SPADES, "8H", "3C", "5H", 0,
      "CORRECT. The 5 loses cheaply; your king is saved for a better prize.", "THE 3 OF CLUBS IS NOT WORTH YOUR KING. YOU MUST FOLLOW WITH A HEART, SO PLAY THE 5." },
    { ST_PICK, "SPADES ARE TRUMP. The exposed card is the 4 of diamonds. The computer led the king of clubs. You have no clubs. Save your valuable trump.", "AS 6D 10H 7H", SPADES, "KC", "4D", "6D 10H 7H", 0,
      "CORRECT. Keep the ace of spades for the endgame, where it is a certain winner.", "TRUMPING WITH THE ACE OF SPADES TO WIN A 4 OF DIAMONDS WASTES YOUR BEST CARD." },
};
static const TutStep L11[] = {
    { ST_TEXT, "When the stock is gone, the FINAL THIRTEEN TRICKS are played with no more drawing. Follow suit as always. Whoever wins seven or more of these tricks wins the hand.", NULL, -1 },
    { ST_TEXT, "A long suit can be ESTABLISHED: once your opponent has run out of it (and of trumps), even your small cards in that suit become winners.", "AC KC 8C 6C 4C", -1 },
    { ST_PICK, "ENDGAME. HEARTS ARE TRUMP and all trumps are gone. The computer has no clubs left. You lead. Which card wins for certain?", "8C 4C QD 3S", HEARTS, NULL, NULL, "8C 4C", 0,
      "CORRECT. Your clubs are established: the computer cannot follow and has no trumps.", "THE COMPUTER MAY HOLD HIGHER DIAMONDS OR SPADES. YOUR CLUBS CANNOT BE BEATEN." },
};
static const TutStep L12[] = {
    { ST_TEXT, "With the default DIFFERENCE SCORING, the winner of the hand scores the difference between the two players' final tricks. 9 tricks to 4 scores 5 points.", NULL, -1 },
    { ST_TEXT, "Other options: TRICKS ABOVE SIX gives a point for each final trick beyond six. HANDS WON gives one point per hand. Matches can be one hand, best of three or five, or first to a points target.", NULL, -1 },
    { ST_CHOICE, "Traditional rules, difference scoring. You win 8 of the final 13 tricks. How many points do you score?", NULL, -1, NULL, NULL, "8|3|5", 1,
      "CORRECT. 8 tricks to 5 is a difference of 3.", "THE COMPUTER TOOK 13 - 8 = 5 TRICKS. THE DIFFERENCE IS 8 - 5 = 3." },
    { ST_CHOICE, "Same hand, but scoring TRICKS ABOVE SIX. How many points?", NULL, -1, NULL, NULL, "2|3|8", 0,
      "CORRECT. 8 tricks is 2 above six.", "COUNT ONLY THE TRICKS BEYOND SIX: 8 - 6 = 2." },
};
static const TutStep L13[] = {
    { ST_TEXT, "CARD COUNTING. Every card is somewhere: in your hand, already played, or in your opponent's hand. In the endgame nothing is left in the stock, so you can know your opponent's hand exactly.", NULL, -1 },
    { ST_TEXT, "Watch especially the exposed cards your opponent wins: you know they hold them. And note when a player fails to follow suit: they are void in it (until they draw an unseen card).", NULL, -1 },
    { ST_CHOICE, "Endgame. Of the spades, the A, K, Q and 10 have been played. You hold the 9 and 8. Which is now the HIGHEST spade left?", NULL, -1, NULL, NULL, "THE JACK|YOUR 9|THE ACE", 0,
      "CORRECT. With A, K and Q gone, the jack is the master spade.", "THE JACK OF SPADES HAS NOT BEEN PLAYED, AND IT RANKS ABOVE THE 9." },
    { ST_PICK, "ENDGAME, CLUBS TRUMP. By counting, you know the computer's last two cards are the JACK OF HEARTS and the 2 OF CLUBS. You hold the queen and 5 of hearts, and you lead. Which lead takes the most tricks?", "QH 5H", CLUBS, NULL, NULL, "QH", 0,
      "CORRECT. The queen forces out the jack and wins. Your 5 will then lose to the 2 of clubs, a trump. Counting shows that one trick is the most you can make.",
      "IF YOU LEAD THE 5, THE JACK WINS; THEN THE COMPUTER LEADS THE 2 OF CLUBS (A TRUMP) AND YOUR QUEEN IS WASTED. YOU WOULD TAKE NO TRICKS." },
};
static const TutStep L14[] = {
    { ST_TEXT, "Now play a complete practice hand against a beginner-level computer. The same deal is used every time. Throughout both phases a RECOMMENDATION and its reason appear in the message area. You may follow it or not. This hand does not affect your statistics.", NULL, -1 },
    { ST_PRACTICE, "PRESS SPACE OR CLICK TO BEGIN THE PRACTICE HAND.", NULL, -1 },
};

static const Lesson LESSONS[14] = {
    { "INTRODUCTION TO GERMAN WHIST", L1, N(L1) },
    { "UNDERSTANDING THE DECK", L2, N(L2) },
    { "CARD RANKS AND SUITS", L3, N(L3) },
    { "UNDERSTANDING TRICKS", L4, N(L4) },
    { "FOLLOWING SUIT", L5, N(L5) },
    { "UNDERSTANDING TRUMP", L6, N(L6) },
    { "THE INITIAL DEAL", L7, N(L7) },
    { "THE PRELIMINARY PHASE", L8, N(L8) },
    { "IMPROVING YOUR HAND", L9, N(L9) },
    { "WHEN TO LOSE A TRICK", L10, N(L10) },
    { "THE FINAL THIRTEEN TRICKS", L11, N(L11) },
    { "SCORING AND WINNING", L12, N(L12) },
    { "CARD COUNTING AND STRATEGY", L13, N(L13) },
    { "A GUIDED PRACTICE HAND", L14, N(L14) }
};

static struct {
    int lesson;       /* -1: lesson list */
    int step;
    int sel;
    int answered;     /* 0 none, 1 right, -1 wrong */
    int picked;       /* card or option picked */
    char feedback[200];
    int done[14];
} T;

static int parse_cards(const char *s, Card *out, int max)
{
    static const char *R[13] = { "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A" };
    int n = 0;
    if (!s) return 0;
    while (*s && n < max) {
        char tok[8];
        int k = 0, r, rank = -1, suit;
        while (*s == ' ') s++;
        while (*s && *s != ' ' && k < 7) tok[k++] = *s++;
        tok[k] = 0;
        if (k < 2) continue;
        suit = tok[k - 1] == 'C' ? CLUBS : tok[k - 1] == 'D' ? DIAMONDS : tok[k - 1] == 'H' ? HEARTS : tok[k - 1] == 'S' ? SPADES : -1;
        tok[k - 1] = 0;
        for (r = 0; r < 13; r++) if (strcmp(tok, R[r]) == 0) rank = r;
        if (strcmp(tok, "X") == 0) out[n++] = 0xFE;          /* face-down card */
        else if (strcmp(tok, "-") == 0) out[n++] = 0xFD;     /* gap */
        else if (rank >= 0 && suit >= 0) out[n++] = MAKE_CARD(suit, rank);
    }
    return n;
}

static const TutStep *cur(void) { return &LESSONS[T.lesson].steps[T.step]; }

static void tut_enter(App *app)
{
    (void)app;
    T.lesson = -1;
    T.sel = 0;
}

static void start_step(void)
{
    T.answered = 0;
    T.picked = -1;
    T.feedback[0] = 0;
}

static void next_step(App *app)
{
    if (T.step + 1 < LESSONS[T.lesson].n) { T.step++; start_step(); sound_play(SND_MENU); }
    else {
        T.done[T.lesson] = 1;
        T.sel = T.lesson + 1 < 14 ? T.lesson + 1 : T.lesson;
        T.lesson = -1;
        app_set_status(app, "LESSON COMPLETE.");
        sound_play(SND_TRICK_WIN);
    }
}

static int card_in(const char *list, Card c)
{
    Card l[16];
    int n = parse_cards(list, l, 16), i;
    for (i = 0; i < n; i++) if (l[i] == c) return 1;
    return 0;
}

static void answer_card(App *app, Card c)
{
    const TutStep *st = cur();
    (void)app;
    if (T.answered == 1) return;
    T.picked = c;
    if (card_in(st->correct, c)) {
        T.answered = 1;
        snprintf(T.feedback, sizeof T.feedback, "%s", st->right);
        sound_play(SND_TRICK_WIN);
        return;
    }
    T.answered = -1;
    sound_play(SND_ILLEGAL);
    /* specific explanation for breaking the follow-suit rule */
    if (st->type == ST_PICK && st->led) {
        Card led, hand[13];
        int n = parse_cards(st->cards, hand, 13), i, has = 0;
        parse_cards(st->led, &led, 1);
        for (i = 0; i < n; i++) if (CARD_SUIT(hand[i]) == CARD_SUIT(led)) has = 1;
        if (has && CARD_SUIT(c) != CARD_SUIT(led)) {
            snprintf(T.feedback, sizeof T.feedback, "NOT ALLOWED: A %s WAS LED AND YOU HOLD %s, SO YOU MUST FOLLOW SUIT. TRY AGAIN.",
                     suit_name_singular(CARD_SUIT(led)), suit_name(CARD_SUIT(led)));
            return;
        }
    }
    snprintf(T.feedback, sizeof T.feedback, "%s TRY AGAIN.", st->wrong);
}

static void answer_choice(App *app, int k)
{
    const TutStep *st = cur();
    (void)app;
    if (T.answered == 1) return;
    T.picked = k;
    if (k == st->answer) { T.answered = 1; snprintf(T.feedback, sizeof T.feedback, "%s", st->right); sound_play(SND_TRICK_WIN); }
    else { T.answered = -1; snprintf(T.feedback, sizeof T.feedback, "%s TRY AGAIN.", st->wrong); sound_play(SND_ILLEGAL); }
}

static void advance(App *app)
{
    const TutStep *st = cur();
    if (st->type == ST_PRACTICE) {
        T.done[13] = 1;
        T.lesson = -1;
        play_start_tutorial_hand(app);
        return;
    }
    if (st->type == ST_TEXT || T.answered == 1) next_step(app);
}

static void tut_event(App *app, const InputEvent *ev)
{
    int id = -1;
    if (ev->type == EV_CLICK) id = ui_hit(ev->x, ev->y);
    if (T.lesson < 0) {
        if (ev->type == EV_KEY) {
            int k = ev->key;
            if (k == SDLK_ESCAPE) { app_pop(app); return; }
            if (k == SDLK_UP) T.sel = (T.sel + 13) % 14;
            else if (k == SDLK_DOWN) T.sel = (T.sel + 1) % 14;
            else if (k == SDLK_LEFT || k == SDLK_RIGHT) T.sel = (T.sel + 7) % 14;
            else if (k == SDLK_RETURN || k == SDLK_SPACE) id = 100 + T.sel;
            else if (key_digit(k)) id = 100 + key_digit(k) - 1;
            else if (k == SDLK_0) id = 109;
            else if (k >= SDLK_a && k <= SDLK_d) id = 110 + (k - SDLK_a);
            sound_play(SND_MENU);
        }
        if (ev->type == EV_RCLICK || id == 99) { app_pop(app); return; }
        if (id >= 100 && id < 114) {
            T.lesson = id - 100;
            T.step = 0;
            T.sel = id - 100;
            start_step();
            sound_play(SND_SELECT);
        }
        return;
    }
    if (ev->type == EV_KEY) {
        const TutStep *st = cur();
        switch (ev->key) {
        case SDLK_ESCAPE: T.lesson = -1; return;
        case SDLK_p: case SDLK_BACKSPACE: if (T.step > 0) { T.step--; start_step(); } return;
        case SDLK_SPACE: case SDLK_RETURN:
            if ((st->type == ST_PICK || st->type == ST_WINNER) && T.answered != 1 && T.sel >= 0) {
                Card l[13];
                int n = st->type == ST_WINNER ? parse_cards(st->cards, l, 13) : parse_cards(st->cards, l, 13);
                if (T.sel < n) answer_card(app, l[T.sel]);
                return;
            }
            if (st->type == ST_CHOICE && T.answered != 1) { answer_choice(app, T.sel); return; }
            advance(app);
            return;
        case SDLK_LEFT: case SDLK_UP: if (T.sel > 0) T.sel--; return;
        case SDLK_RIGHT: case SDLK_DOWN: T.sel++; {
            Card l[13];
            int n = st->type == ST_CHOICE ? 3 : parse_cards(st->cards, l, 13);
            if (T.sel >= n) T.sel = n - 1;
        } return;
        case SDLK_F1: help_open_section(app, 0); return;
        default:
            if (st->type == ST_CHOICE && key_digit(ev->key)) answer_choice(app, key_digit(ev->key) - 1);
            return;
        }
    }
    if (ev->type == EV_RCLICK) { T.lesson = -1; return; }
    if (id >= 200 && id < 300) {
        const TutStep *st = cur();
        Card l[13];
        parse_cards(st->cards, l, 13);
        T.sel = id - 200;
        answer_card(app, l[id - 200]);
    } else if (id >= 300 && id < 310) answer_choice(app, id - 300);
    else if (id == 1) advance(app);
    else if (id == 2) { if (T.step > 0) { T.step--; start_step(); } }
    else if (id == 3) T.lesson = -1;
}

static void draw_trump_box(int x, int y, int trump)
{
    if (trump < 0) return;
    gfx_rect(x, y, 80, 54, C_YELLOW);
    text_draw(x + 16, y + 3, "TRUMP", C_YELLOW);
    art_suit(trump, 23, x + 28, y + 24, trump == DIAMONDS || trump == HEARTS ? C_LRED : C_WHITE, 0);
}

static void tut_draw(App *app)
{
    static const char *cmds[3] = { "SPC CONTINUE", "P PREVIOUS", "ESC LESSONS" };
    gfx_clear(app_bg(app));
    if (T.lesson < 0) {
        int i, hv = ui_hover();
        static const char *c1[1] = { "ESC RETURN TO MAIN MENU" };
        ui_title_bar(app, "LEARN TO PLAY GERMAN WHIST");
        text_draw_center(30, "CHOOSE A LESSON. BEGINNERS SHOULD START WITH LESSON 1.", C_WHITE);
        if (hv >= 100 && hv < 114) T.sel = hv - 100;
        for (i = 0; i < 14; i++) {
            int col = i / 7, row = i % 7, x = 24 + col * 306, y = 70 + row * 46;
            char t[64], k[4];
            snprintf(k, sizeof k, "%c.", i < 9 ? '1' + i : i == 9 ? '0' : 'A' + (i - 10));
            snprintf(t, sizeof t, "%s", LESSONS[i].title);
            if (i == T.sel) gfx_fill(x - 4, y - 4, 298, 40, C_LGRAY);
            else gfx_rect(x - 4, y - 4, 298, 40, C_BLUE);
            text_draw(x, y, k, i == T.sel ? C_BLUE : C_YELLOW);
            text_draw(x + 24, y, t, i == T.sel ? C_BLACK : C_WHITE);
            snprintf(t, sizeof t, "LESSON %d%s", i + 1, T.done[i] ? "  - COMPLETED" : "");
            text_draw_small(x + 24, y + 20, t, i == T.sel ? C_DGRAY : (T.done[i] ? C_LGREEN : C_LGRAY));
            ui_hot(x - 4, y - 4, 298, 40, 100 + i);
        }
        text_draw_center(408, "KEYS 1-9, 0, A-D OR CLICK A LESSON.  TUTORIAL PLAY DOES NOT AFFECT STATISTICS.", C_LCYAN);
        ui_command_bar(c1, 1, 99, SCREEN_H - 16);
        return;
    }
    {
        const TutStep *st = cur();
        char lines[10][96], hdr[96];
        int n, i, y;
        Card cards[13];
        int nc = parse_cards(st->cards, cards, 13);
        snprintf(hdr, sizeof hdr, "LESSON %d: %s   (STEP %d OF %d)", T.lesson + 1, LESSONS[T.lesson].title, T.step + 1, LESSONS[T.lesson].n);
        ui_title_bar(app, hdr);
        n = text_wrap(st->text, 74, lines, 10);
        y = 28;
        for (i = 0; i < n; i++) text_draw(24, y + i * 16, lines[i], st->type == ST_TEXT || st->type == ST_PRACTICE ? C_WHITE : C_YELLOW);
        y += n * 16 + 10;

        if (st->type == ST_TEXT || st->type == ST_PRACTICE) {
            int x = 40;
            for (i = 0; i < nc; i++) {
                if (cards[i] == 0xFD) { x += 30; continue; }
                if (cards[i] == 0xFE) art_card_back(x, y + 20, app->cfg.card_back); else art_card_face(x, y + 20, cards[i]);
                x += 70;
            }
            draw_trump_box(530, y + 20, st->trump);
        } else if (st->type == ST_CHOICE) {
            char opts[3][40];
            const char *p = st->correct;
            int k = 0, hv = ui_hover();
            while (k < 3 && *p) {
                int j = 0;
                while (*p && *p != '|' && j < 39) opts[k][j++] = *p++;
                opts[k][j] = 0;
                if (*p == '|') p++;
                k++;
            }
            if (hv >= 300 && hv < 300 + k) T.sel = hv - 300;
            if (T.sel >= k) T.sel = k - 1;
            if (T.sel < 0) T.sel = 0;
            for (i = 0; i < k; i++) {
                char t[128];
                int yy = y + 20 + i * 30;
                uint32_t fg = C_WHITE;
                snprintf(t, sizeof t, "%d. %s", i + 1, opts[i]);
                if (T.answered && T.picked == i) gfx_fill(76, yy - 4, 320, 24, T.answered > 0 ? C_GREEN : C_RED);
                else if (i == T.sel) { gfx_fill(76, yy - 4, 320, 24, C_LGRAY); fg = C_BLACK; }
                text_draw(84, yy, t, fg);
                ui_hot(76, yy - 4, 320, 24, 300 + i);
            }
            draw_trump_box(530, y + 20, st->trump);
        } else {
            /* PICK or WINNER */
            int hx, hv = ui_hover();
            draw_trump_box(530, y, st->trump);
            if (st->up) {
                Card u;
                parse_cards(st->up, &u, 1);
                art_card_back(60, y + 4, app->cfg.card_back);
                art_card_face(72, y + 10, u);
                text_draw_small(60, y + 98, "EXPOSED CARD", C_LCYAN);
            }
            if (st->led) {
                Card l;
                parse_cards(st->led, &l, 1);
                art_card_face(290, y + 4, l);
                text_draw_small(270, y + 92, "COMPUTER LED", C_LCYAN);
            }
            if (st->type == ST_WINNER) {
                for (i = 0; i < nc && i < 2; i++) {
                    int x = 220 + i * 140, yy = y + 30;
                    if (hv == 200 + i) T.sel = i;
                    art_card_face(x, yy, cards[i]);
                    if (i == T.sel && T.answered != 1) art_card_highlight(x, yy, C_YELLOW);
                    if (T.answered && cards[i] == (Card)T.picked) art_card_highlight(x, yy, T.answered > 0 ? C_LGREEN : C_LRED);
                    text_draw_small(x + 2, yy + 92, i == 0 ? "CARD LED" : "CARD PLAYED", C_LCYAN);
                    ui_hot(x, yy, CARD_W, CARD_H, 200 + i);
                }
            } else {
                int step = nc > 9 ? 44 : 66;
                hx = (SCREEN_W - (step * (nc - 1) + CARD_W)) / 2;
                text_draw_small(hx, 262, "YOUR HAND - CLICK A CARD", C_LCYAN);
                for (i = 0; i < nc; i++) {
                    int x = hx + i * step, yy = 276;
                    if (hv == 200 + i) T.sel = i;
                    if (i == T.sel && T.answered != 1) yy -= 8;
                    art_card_face(x, yy, cards[i]);
                    if (T.answered && cards[i] == (Card)T.picked) art_card_highlight(x, yy, T.answered > 0 ? C_LGREEN : C_LRED);
                    ui_hot(x, yy, i == nc - 1 ? CARD_W : step, CARD_H, 200 + i);
                }
            }
        }
        if (T.feedback[0]) {
            char fl[4][96];
            int fn = text_wrap(T.feedback, 72, fl, 4);
            gfx_fill(16, 374, 608, 70, T.answered > 0 ? 0xFF004000u : 0xFF500000u);
            gfx_rect(16, 374, 608, 70, C_WHITE);
            for (i = 0; i < fn; i++) text_draw(28, 380 + i * 16, fl[i], C_WHITE);
        } else if (st->type == ST_PICK || st->type == ST_WINNER || st->type == ST_CHOICE) {
            text_draw_center(400, "CHOOSE WITH THE MOUSE, OR WITH THE ARROW KEYS AND ENTER.", C_LCYAN);
        }
        if ((st->type == ST_TEXT || st->type == ST_PRACTICE) || T.answered == 1) {
            text_draw_center(448, ">> PRESS SPACE OR CLICK HERE TO CONTINUE <<", C_YELLOW);
            ui_hot(120, 446, 400, 18, 1);
        }
        ui_command_bar(cmds, 3, 1, SCREEN_H - 16);
    }
}

const Screen SCREEN_TUTORIAL = { tut_enter, tut_event, NULL, tut_draw, 0 };
