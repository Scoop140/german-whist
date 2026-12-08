/* help.c - pager and the built-in rules reference */
#include "help.h"
#include "graphics.h"
#include "font.h"
#include "cardart.h"
#include "sound.h"
#include <stdio.h>
#include <string.h>

#define PAGE_LINES 24
#define ILLUS_LINES 6
#define LINE_Y0 26

/* ---------------- pager ---------------- */

static int line_count(const char *t)
{
    int n = 1;
    for (; *t; t++) if (*t == '\n') n++;
    return n;
}

static const char *line_at(const char *t, int idx, int *len)
{
    while (idx > 0 && *t) { if (*t == '\n') idx--; t++; }
    *len = 0;
    while (t[*len] && t[*len] != '\n') (*len)++;
    return t;
}

static int line_height(const char *s, int len)
{
    return (len > 0 && s[0] == '%') ? ILLUS_LINES : 1;
}

void pager_init(Pager *p, const char *title, const DocSection *secs, int nsec)
{
    int s;
    memset(p, 0, sizeof(*p));
    p->doc_title = title;
    p->sections = secs;
    p->nsec = nsec;
    p->npages = 1; /* contents */
    for (s = 0; s < nsec; s++) {
        int nl = line_count(secs[s].text), l = 0, used = 0;
        p->sec_first_page[s] = p->npages;
        p->page_sec[p->npages] = s;
        p->page_line[p->npages] = 0;
        p->npages++;
        for (l = 0; l < nl; l++) {
            int len, h;
            const char *ln = line_at(secs[s].text, l, &len);
            h = line_height(ln, len);
            if (used + h > PAGE_LINES - 2 && p->npages < MAX_DOC_PAGES) {
                p->page_sec[p->npages] = s;
                p->page_line[p->npages] = l;
                p->npages++;
                used = 0;
            }
            used += h;
        }
    }
}

void pager_goto_section(Pager *p, int sec)
{
    if (sec < 0 || sec >= p->nsec) p->page = 0;
    else p->page = p->sec_first_page[sec];
}

int pager_event(Pager *p, const InputEvent *ev)
{
    int id = -1;
    if (ev->type == EV_CLICK) id = ui_hit(ev->x, ev->y);
    if (ev->type == EV_RCLICK) return 1;
    if (ev->type == EV_WHEEL) id = ev->wheel < 0 ? 1001 : 1000;
    if (ev->type == EV_KEY && p->page == 0 && ev->key >= SDLK_a && ev->key <= SDLK_z && ev->key - SDLK_a < p->nsec) {
        /* on the contents page every letter selects a topic */
        pager_goto_section(p, ev->key - SDLK_a);
        sound_play(SND_SELECT);
        return 0;
    }
    if (ev->type == EV_KEY) {
        switch (ev->key) {
        case SDLK_n: case SDLK_RIGHT: case SDLK_PAGEDOWN: case SDLK_SPACE: case SDLK_DOWN: id = 1001; break;
        case SDLK_p: case SDLK_LEFT: case SDLK_PAGEUP: case SDLK_UP: id = 1000; break;
        case SDLK_c: case SDLK_HOME: id = 1002; break;
        case SDLK_r: case SDLK_ESCAPE: return 1;
        case SDLK_RETURN: if (p->page != 0) id = 1001; break;
        default: break;
        }
    }
    if (id == 1001 && p->page < p->npages - 1) { p->page++; sound_play(SND_MENU); }
    else if (id == 1000 && p->page > 0) { p->page--; sound_play(SND_MENU); }
    else if (id == 1002) { p->page = 0; sound_play(SND_MENU); }
    else if (id == 1003) return 1;
    else if (id >= 2000 && id < 2000 + p->nsec) { pager_goto_section(p, id - 2000); sound_play(SND_SELECT); }
    return 0;
}

static void draw_illustration(const char *s, int len, int y)
{
    static const char *R[13] = { "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A" };
    int x = 32, i = 1;
    while (i < len) {
        char tok[64];
        int n = 0;
        while (i < len && s[i] == ' ') i++;
        if (i >= len) break;
        if (s[i] == '"') {
            i++;
            while (i < len && s[i] != '"' && n < 63) tok[n++] = s[i++];
            i++;
            tok[n] = 0;
            text_draw_small(x + 18, y + 38, tok, C_YELLOW);
            x += text_width(tok) + 26;
            continue;
        }
        while (i < len && s[i] != ' ' && n < 63) tok[n++] = s[i++];
        tok[n] = 0;
        if (strcmp(tok, "--") == 0) x += 24;
        else if (strcmp(tok, "XX") == 0) { art_card_back(x, y, BACK_RED); x += 46; }
        else if (n >= 2) {
            int rank = -1, suit, k;
            char sc = tok[n - 1];
            suit = sc == 'C' ? CLUBS : sc == 'D' ? DIAMONDS : sc == 'H' ? HEARTS : sc == 'S' ? SPADES : -1;
            tok[n - 1] = 0;
            for (k = 0; k < 13; k++) if (strcmp(tok, R[k]) == 0) rank = k;
            if (rank >= 0 && suit >= 0) { art_card_face(x, y, MAKE_CARD(suit, rank)); x += 46; }
        }
    }
}

void pager_draw(Pager *p, App *app)
{
    static const char *cmds[4] = { "P PREVIOUS PAGE", "N NEXT PAGE", "C CONTENTS", "R RETURN" };
    char hdr[96];
    gfx_clear(app_bg(app));
    gfx_fill(0, 0, SCREEN_W, 18, C_BLUE);
    gfx_hline(0, 18, SCREEN_W, C_LGRAY);
    text_draw(8, 1, p->doc_title, C_YELLOW);
    snprintf(hdr, sizeof hdr, "PAGE %d OF %d", p->page + 1, p->npages);
    text_draw(SCREEN_W - 8 - text_width(hdr), 1, hdr, C_WHITE);

    if (p->page == 0) {
        int s, col = 0, row = 0;
        text_draw_center(28, "TABLE OF CONTENTS", C_YELLOW);
        for (s = 0; s < p->nsec; s++) {
            char t[80];
            int x, y, h = ui_hover() == 2000 + s;
            col = p->nsec > 12 ? s / ((p->nsec + 1) / 2) : 0;
            row = p->nsec > 12 ? s % ((p->nsec + 1) / 2) : s;
            x = p->nsec > 12 ? 24 + col * 308 : 90;
            y = 56 + row * 22;
            snprintf(t, sizeof t, "%c. %s", 'A' + s, p->sections[s].title);
            {
                int bw = p->nsec > 12 ? 300 : 460;
                if (h) gfx_fill(x - 4, y - 2, bw, 20, C_CYAN);
            text_draw(x, y, t, h ? C_BLACK : C_WHITE);
            text_draw(x, y, (char[]){ (char)('A' + s), 0 }, h ? C_BLUE : C_YELLOW);
            snprintf(t, sizeof t, "%d", p->sec_first_page[s] + 1);
            text_draw(x + bw - 12 - text_width(t), y, t, h ? C_BLACK : C_LGRAY);
            ui_hot(x - 4, y - 2, bw, 20, 2000 + s);
            }
        }
        text_draw_center(SCREEN_H - 40, "PRESS A LETTER OR CLICK A TOPIC. PAGE DOWN = NEXT PAGE. ESC = RETURN.", C_LCYAN);
    } else {
        int s = p->page_sec[p->page], l = p->page_line[p->page];
        int last = (p->page + 1 < p->npages && p->page_sec[p->page + 1] == s) ? p->page_line[p->page + 1] : line_count(p->sections[s].text);
        int y = LINE_Y0;
        if (l == 0) {
            text_draw_scaled(16, y, p->sections[s].title, C_LRED, 1, 1);
            gfx_hline(16, y + 17, text_width(p->sections[s].title), C_LRED);
        } else {
            char t[96];
            snprintf(t, sizeof t, "%s (CONTINUED)", p->sections[s].title);
            text_draw(16, y, t, C_LRED);
        }
        y += 24;
        for (; l < last; l++) {
            int len;
            const char *ln = line_at(p->sections[s].text, l, &len);
            char buf[100];
            int n = len > 98 ? 98 : len;
            if (len > 0 && ln[0] == '%') { draw_illustration(ln, len, y + 4); y += 16 * ILLUS_LINES; continue; }
            memcpy(buf, ln, (size_t)n);
            buf[n] = 0;
            if (buf[0] == '#') text_draw(16, y, buf + 1, C_YELLOW);
            else if (buf[0] == '!') text_draw(16, y, buf + 1, C_LRED);
            else if (buf[0] == '~') text_draw_small(16, y + 4, buf + 1, C_LGRAY);
            else text_draw(16, y, buf, C_WHITE);
            y += 16;
        }
    }
    ui_command_bar(cmds, 4, 1000, SCREEN_H - 16);
}

/* ---------------- rules reference text ---------------- */

static const DocSection RULES[] = {
{ "OBJECT OF THE GAME",
"German Whist is a trick-taking game for exactly two players. The hand\n"
"is played in two halves of thirteen tricks each.\n"
"\n"
"#THE PRELIMINARY PHASE (BUILDING THE HAND)\n"
"While cards remain in the stock, each trick is played for the exposed\n"
"card on top of the stock. The winner of the trick takes that card; the\n"
"loser takes the concealed card beneath it.\n"
"\n"
"#THE FINAL PHASE (THE ENDGAME)\n"
"When the stock is gone, the last thirteen tricks are played out. Under\n"
"the traditional rules, ONLY these thirteen tricks count. The player who\n"
"wins the majority of them - seven or more - wins the hand.\n"
"\n"
"The art of the game is to finish the first half holding the cards that\n"
"will win the second, and then to count every card so that you know\n"
"exactly what your opponent holds." },
{ "PLAYERS AND EQUIPMENT",
"#PLAYERS\n"
"Two. In this program you play against the computer.\n"
"\n"
"#THE PACK\n"
"A standard 52-card pack without jokers: four suits of thirteen cards.\n"
"%AC AD AH AS \"CLUBS, DIAMONDS, HEARTS, SPADES\"\n"
"Hearts and diamonds are red suits. Clubs and spades are black suits.\n"
"\n"
"Nothing else is needed. The program keeps the score for you." },
{ "CARD RANKINGS",
"In every suit the cards rank, from highest to lowest:\n"
"\n"
"#ACE, KING, QUEEN, JACK, 10, 9, 8, 7, 6, 5, 4, 3, 2\n"
"%AH KH QH JH 10H 9H 8H\n"
"%7H 6H 5H 4H 3H 2H\n"
"The ace is always high. Suits have no rank among themselves, except\n"
"that the trump suit beats every other suit (see TRUMP)." },
{ "CUTTING AND DEALING",
"#CHOOSING THE FIRST DEALER\n"
"Each player cuts a card. The player who cuts the LOWER card deals\n"
"first; for this purpose the ace counts low. Equal cards are cut again.\n"
"The configuration menu also lets you choose the first dealer directly.\n"
"\n"
"#THE DEAL\n"
"The non-dealer cuts the pack. The dealer then deals thirteen cards to\n"
"each player, one at a time, beginning with the non-dealer.\n"
"\n"
"The remaining 26 cards form the STOCK, placed face down. The top card\n"
"of the stock (the 27th card) is turned face up and left on the stock.\n"
"\n"
"#ALTERNATION\n"
"The deal alternates between the players from hand to hand.\n"
"~THE PROGRAM CUTS AUTOMATICALLY UNLESS 'CUTTING THE DECK' IS SET TO PLAYER CHOOSES." },
{ "TRUMP",
"The suit of the first card turned up from the stock is TRUMP for the\n"
"whole hand. It never changes, even though new stock cards are exposed.\n"
"%7S XX \"SPADES ARE TRUMP\"\n"
"A trump beats any card of another suit, however high. Between two\n"
"trumps, the higher trump wins.\n"
"\n"
"You may play a trump only when you cannot follow the suit that was led,\n"
"or when trumps themselves were led. You are never REQUIRED to trump:\n"
"when you cannot follow suit you may discard any card." },
{ "LEADING AND FOLLOWING SUIT",
"#LEADING\n"
"The non-dealer leads to the first trick. Afterwards the winner of each\n"
"trick leads to the next. The leader may play any card.\n"
"\n"
"#FOLLOWING\n"
"The second player MUST play a card of the suit led if able. A player\n"
"who has no card of that suit may play any card - a trump to win, or\n"
"any other card as a discard.\n"
"%9D -- JD 4D -- KS \"LEAD 9D: YOU MUST PLAY JD OR 4D, NOT KS\"\n"
"The program will not let you play an illegal card, and it explains\n"
"why. (In the RELAXED variation, following suit is optional during the\n"
"preliminary phase.)" },
{ "DETERMINING THE WINNER OF A TRICK",
"A trick is won by:\n"
"\n"
"#1. THE HIGHER TRUMP, if any trump was played; otherwise\n"
"#2. THE HIGHER CARD OF THE SUIT LED.\n"
"\n"
"A card of a different suit that is not a trump can never win.\n"
"%8C QC \"QUEEN WINS\" -- 8C 2H \"HEARTS TRUMP: 2H WINS\"\n"
"%8C AD \"8C WINS: AD IS A DISCARD\"\n"
"The winner of the trick leads to the next one." },
{ "DRAWING REPLACEMENT CARDS",
"During the preliminary phase, after every trick:\n"
"\n"
"#1. The WINNER takes the exposed card from the top of the stock.\n"
"#2. The LOSER takes the next card, face down, and does not show it.\n"
"#3. The following card of the stock is turned face up.\n"
"%KH XX \"WINNER TAKES KH; LOSER TAKES THE HIDDEN CARD\"\n"
"So each player always holds thirteen cards until the stock is gone.\n"
"The winner of a trick always receives a card the loser has seen; the\n"
"loser receives a card the winner has not seen." },
{ "PRELIMINARY PLAY",
"The first thirteen tricks are played for the exposed stock cards.\n"
"Under the traditional rules these tricks do NOT count toward winning\n"
"the hand; they are kept separately, and the program shows them as\n"
"PRELIMINARY TRICKS.\n"
"\n"
"Ask yourself each time: IS THE EXPOSED CARD WORTH WINNING?\n"
"\n"
"!A HIGH TRUMP OR AN ACE: usually worth winning.\n"
"!A LOW CARD IN A SUIT YOU DO NOT WANT: let it go. The hidden card is\n"
"!just as likely to be better.\n"
"\n"
"Winning a trick with your best card to take a poor card simply swaps\n"
"a strong card in your hand for a weak one." },
{ "ENDGAME",
"When the stock is exhausted the endgame begins. The winner of the\n"
"thirteenth (last preliminary) trick leads to the first endgame trick.\n"
"\n"
"The remaining thirteen tricks are played with no more drawing. Follow\n"
"suit is compulsory, as always.\n"
"\n"
"#EVERY CARD CAN BE KNOWN\n"
"Your opponent holds exactly those cards that are not in your hand and\n"
"have not been played. A player who has kept count can therefore play\n"
"the endgame with complete knowledge - like a problem in chess.\n"
"\n"
"Under the traditional rules the player who wins seven or more of these\n"
"thirteen tricks wins the hand." },
{ "SCORING",
"Each hand is a separate game. Choose a scoring method in the\n"
"configuration menu:\n"
"\n"
"#DIFFERENCE SCORING (DEFAULT)\n"
"The winner scores the difference between the players' counted tricks.\n"
"A final-phase result of 9-4 scores 5 points. This follows the old rule\n"
"that the game is played 'for so much a point' (Foster, 1897).\n"
"\n"
"#TRICKS ABOVE SIX\n"
"The winner scores one point for each final-phase trick above six:\n"
"nine tricks score three. In a LOW game the player who avoided tricks\n"
"scores the same advantage: 10 tricks against 3 gives 4 points to the\n"
"player who took 3. Not available with All-Tricks German Whist.\n"
"\n"
"#HANDS WON\n"
"The winner of each hand scores one point." },
{ "RULE VARIATIONS",
"#TRADITIONAL GERMAN WHIST (DEFAULT)\n"
"Only the final thirteen tricks count. Following suit is compulsory.\n"
"\n"
"#ALL-TRICKS GERMAN WHIST\n"
"All twenty-six tricks count. A 13-13 result is a draw. The 1894 rules\n"
"printed in Home Notes counted all 26 tricks in this way.\n"
"\n"
"#RELAXED FOLLOWING OF SUIT\n"
"During the preliminary phase either player may play any card. The\n"
"normal rules still decide the trick: only a higher card of the suit led\n"
"or a trump can win. Following suit is compulsory in the endgame.\n"
"\n"
"#HIGH-LOW GERMAN WHIST\n"
"The colour of the first exposed card sets the endgame objective: RED\n"
"means HIGH (win tricks); BLACK means LOW (avoid tricks). The card still\n"
"sets trump as usual. The objective is shown throughout the hand.\n"
"~THE PROGRAM DISABLES COMBINATIONS THAT NO SOURCE DESCRIBES." },
{ "MATCH FORMATS",
"These are options of this program, NOT traditional conventions of\n"
"German Whist. Traditionally each hand is a separate game.\n"
"\n"
"#SINGLE HAND (DEFAULT)\n"
"#BEST OF THREE / BEST OF FIVE HANDS\n"
"First to win two (or three) hands. Drawn hands do not count.\n"
"#FIRST TO 5, 10, 15, 25 OR 50 POINTS, OR A CUSTOM TARGET\n"
"Hands are played until one player's points reach the target.\n"
"#CONTINUOUS PLAY\n"
"Play as long as you like. The running score is kept until you return\n"
"to the main menu." },
{ "ELEMENTARY STRATEGY",
"#1. VALUE THE EXPOSED CARD\n"
"Compare it with the average card you might get instead. Fight for high\n"
"trumps and aces; let small cards go.\n"
"#2. WIN CHEAPLY\n"
"If you want a trick, win it with the lowest card that will do the job.\n"
"#3. LOSE CHEAPLY\n"
"If you do not want a trick, play your least useful card.\n"
"#4. KEEP YOUR TRUMPS\n"
"Trumps decide the endgame. Do not spend them on poor stock cards.\n"
"#5. REMEMBER WHAT YOU HAVE SEEN\n"
"Every exposed card your opponent takes is a card you know they hold.\n"
"#6. KEEP THE LEAD WHEN IT HELPS\n"
"The leader chooses the suit. The Wikipedia article's advice: try to\n"
"keep the lead, but not at any cost." },
{ "ADVANCED STRATEGY",
"#COUNT EVERY CARD\n"
"By the endgame you can know your opponent's whole hand: the cards not\n"
"in yours and not yet played. Use the F8 history screen while learning.\n"
"#PROMOTED CARDS\n"
"When the ace of a suit has gone, the king is the master card; when the\n"
"top three have gone, the jack is master. Track the master in each suit.\n"
"#VOID SUITS\n"
"A player who fails to follow suit has none of that suit - until they\n"
"draw an unseen card from the stock.\n"
"#ESTABLISHING A SUIT\n"
"In the endgame, lead your long suit until its small cards become\n"
"winners once your opponent is out of the suit.\n"
"#LOW GAMES\n"
"In High-Low, low cards are valuable and long suits built from the\n"
"bottom are safest. Shed single high cards early." },
{ "GLOSSARY OF TERMS",
"#DISCARD   a card of another suit played when unable to follow suit\n"
"#ENDGAME   the final thirteen tricks, played after the stock is gone\n"
"#EXPOSED CARD   the face-up card on top of the stock\n"
"#FOLLOW SUIT   play a card of the suit that was led\n"
"#LEAD   play the first card to a trick\n"
"#MASTER CARD   the highest card of a suit not yet played\n"
"#STOCK   the face-down pile of undealt cards (also called the talon)\n"
"#TRICK   one card from each player, won by the higher as the rules say\n"
"#TRUMP   the suit that beats all others for the hand\n"
"#VOID   having no cards of a suit\n"
"#UPCARD   another name for the exposed card" },
{ "KEYBOARD COMMANDS",
"#F1   HELP (THIS REFERENCE, OPENED AT THE RELEVANT PAGE)\n"
"#F2   START A NEW GAME          #F3   SAVE GAME\n"
"#F4   LOAD GAME                 #F5   HINT\n"
"#F6   SORT HAND                 #F7   REVIEW LAST TRICK\n"
"#F8   CARD AND TRICK HISTORY    #F9   SOUND ON/OFF\n"
"#F10  GAME MENU                 #ALT+ENTER   FULL SCREEN\n"
"\n"
"#LEFT / RIGHT   choose a card or menu item\n"
"#UP / DOWN      move through menus\n"
"#ENTER          confirm, or play the chosen card\n"
"#SPACE          continue (collect a trick, advance a page)\n"
"#ESC            cancel or return\n"
"#1 - 9          select numbered menu items" },
{ "MOUSE COMMANDS",
"#LEFT CLICK on a menu item, command or button selects it.\n"
"\n"
"#PLAYING A CARD\n"
"In CONFIRMATION mode (the default) the first click raises a card and a\n"
"second click on it plays it. In SINGLE-CLICK mode one click plays it.\n"
"Clicking a card you may not play explains why, and nothing changes.\n"
"\n"
"#OTHER ACTIONS\n"
"Click the command bar at the bottom of the screen for help, new game,\n"
"save, load, hint, sort and menu. Click the table or press SPACE to\n"
"collect a trick when manual collection is set.\n"
"#RIGHT CLICK cancels a selection or closes a window.\n"
"#MOUSE WHEEL turns pages in the help and history screens." }
};

#define NRULES ((int)(sizeof RULES / sizeof RULES[0]))

/* section indices used for context-sensitive help */
enum { H_CONTENTS = -1, H_DEALING = 3, H_PRELIM = 8, H_ENDGAME = 9, H_SCORING = 10 };

static Pager g_rules;
static int g_rules_init = 0;

void help_open_section(App *app, int section)
{
    if (!g_rules_init) { pager_init(&g_rules, "RULES OF GERMAN WHIST", RULES, NRULES); g_rules_init = 1; }
    pager_goto_section(&g_rules, section);
    if (section == 0) g_rules.page = 0;  /* section 0 request = contents */
    app_push(app, SCR_HELP);
}

int help_context_section(App *app)
{
    if (!app->sess_live || !app->sess.hand_active) return H_SCORING;
    if (app->sess.hand.phase == PHASE_PRELIM) return app->sess.hand.tricks_done == 0 ? H_DEALING : H_PRELIM;
    return H_ENDGAME;
}

static void help_event(App *app, const InputEvent *ev)
{
    if (pager_event(&g_rules, ev)) app_pop(app);
}

static void help_draw(App *app) { pager_draw(&g_rules, app); }

const Screen SCREEN_HELP = { NULL, help_event, NULL, help_draw, 0 };
