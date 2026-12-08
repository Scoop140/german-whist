/* history.c - "History of German Whist" essay and bibliography */
#include "help.h"
#include "app.h"

static const DocSection HISTORY[] = {
{ "FROM TRIUMPH TO WHIST",
"Whist belongs to the old family of trick-taking games descended from\n"
"Triumph. In seventeenth-century England its most popular relative was\n"
"Ruff and Honours, described in The Complete Gamester in 1674. Whist was\n"
"a plainer, quieter form of that game; its name is usually connected\n"
"with an old word meaning silent or attentive.\n"
"\n"
"During the eighteenth century Whist, played by four people in two\n"
"partnerships with the full 52-card pack, displaced its rivals. Daines\n"
"Barrington recalled gentlemen studying it seriously at the Crown Coffee\n"
"House in London around 1728, and in 1742 Edmond Hoyle published A Short\n"
"Treatise on the Game of Whist, the standard authority for a century." },
{ "A NATIONAL PASTIME",
"Through the eighteenth and nineteenth centuries Whist was played\n"
"throughout Britain, in clubs, drawing rooms and country houses. In 1862\n"
"Henry Jones, writing as 'Cavendish', published The Principles of Whist,\n"
"which became the new standard text, and London's Portland Club later\n"
"kept the official rules. In the early 1890s Bridge rapidly replaced\n"
"Whist in the clubs, although Whist survived as a social game and in\n"
"the 'whist drives' held for charity.\n"
"\n"
"A game for four players is of little use to two. Card players have\n"
"long adapted partnership games for pairs, and German Whist is one such\n"
"adaptation: a two-handed Whist without bidding, in which the first half\n"
"of the hand is spent building the hand that will fight the second." },
{ "A BRITISH GAME WITH A GERMAN NAME",
"!ESTABLISHED: Despite its name, the specifically two-handed game seems\n"
"!to have originated in Britain. The reference works consulted describe\n"
"!it as British, not German.\n"
"\n"
"Care is needed, because nineteenth-century writers also used 'German\n"
"whist' loosely: for the way Whist was played in Germany, for a\n"
"four-handed German form, and even for packs of cards sold there.\n"
"\n"
"!UNCERTAIN: Why the two-handed game came to be called German is not\n"
"!known. No reliable source explains the name, and this program does\n"
"!not offer a guess.\n"
"\n"
"!REPORTED: A magazine of 1901 (Country Life) said the game was popular\n"
"!'at Vienna among the diplomats'. This is a report of fashion, not\n"
"!evidence of where the game began." },
{ "THE GAME IN PRINT",
"!ESTABLISHED: The earliest rules cited by the modern sources appeared\n"
"!on 29 December 1894 in the London weekly Home Notes, under 'Home\n"
"!Amusements'. In that version the winner was the player who took the\n"
"!majority of all 26 tricks, scoring the difference in tricks.\n"
"\n"
"!ESTABLISHED: Three years later, in 1897, the game appeared in America\n"
"!in R. F. Foster's Encyclopedia of Games, which says it is 'usually\n"
"!played for so much a point', the winner receiving the difference\n"
"!between the two players' tricks. Each hand was a separate game.\n"
"\n"
"Other names have attached themselves to the game. It is also called\n"
"Chinese Whist and Honeymoon Whist, and in Sweden it is sometimes known\n"
"as Hamburger Whist. The modern Pagat website uses the name Honeymoon\n"
"Whist for a particular variant, credited to Jonny Groves, that adds\n"
"two jokers." },
{ "SCORING AND ENDURING APPEAL",
"Scoring conventions have varied. Home Notes counted all 26 tricks;\n"
"most modern descriptions count only the final thirteen, played after\n"
"the stock is gone. Other conventions score only tricks beyond the\n"
"sixth, and one variation lets the colour of the first exposed card\n"
"decide whether the endgame is played to win tricks or to avoid them.\n"
"This program offers each of these as an option.\n"
"\n"
"The game has lasted because it rewards exactly the qualities Whist\n"
"players prized: memory, patience and judgment. In the first half a\n"
"player must decide, trick by trick, whether a card is worth winning.\n"
"In the second, everything can be known. A player who has counted the\n"
"cards knows the opponent's whole hand, and the endgame becomes a\n"
"contest of pure calculation. Two players, one pack and a quiet table\n"
"are all it needs." },
{ "BIBLIOGRAPHY",
"#SOURCES CONSULTED FOR THIS PROGRAM\n"
"Wikipedia contributors. \"German whist.\" Wikipedia, The Free\n"
"  Encyclopedia (copy of December 2026). Its sources include:\n"
"  - \"Card Games. - German Whist.\" Home Notes, No. 50, Vol. IV,\n"
"    29 December 1894, p. 678. London: C. Arthur Pearson.\n"
"  - Foster, R. F. Foster's Complete Hoyle: An Encyclopedia of Games,\n"
"    1897, pp. 146-147.\n"
"  - Country Life, 1901, p. 127.\n"
"  - Werner, Einar. Kortoxen. 1989.\n"
"Wikipedia contributors. \"Whist.\" Wikipedia, The Free Encyclopedia\n"
"  (consulted December 2026). Cites Parlett, D. (2008) on German Whist.\n"
"McLeod, John, ed. \"German Whist.\" Pagat.com: Card Game Rules.\n"
"  https://www.pagat.com/whist/german_whist.html (consulted Dec. 2026).\n"
"\n"
"~THE PRIMARY SOURCES ABOVE WERE KNOWN THROUGH THESE SECONDARY WORKS AND\n"
"~WERE NOT EXAMINED DIRECTLY." }
};

static Pager g_hist;

static void hist_enter(App *app)
{
    (void)app;
    pager_init(&g_hist, "HISTORY OF GERMAN WHIST", HISTORY, (int)(sizeof HISTORY / sizeof HISTORY[0]));
    g_hist.page = 1;
}

static void hist_event(App *app, const InputEvent *ev)
{
    if (pager_event(&g_hist, ev)) app_pop(app);
}

static void hist_draw(App *app) { pager_draw(&g_hist, app); }

const Screen SCREEN_HISTORY = { hist_enter, hist_event, NULL, hist_draw, 0 };
