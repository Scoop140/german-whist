"""Builds docs/GermanWhist-UserManual.pdf from text below and screenshots in docs/img."""
import os, sys
from reportlab.lib.pagesizes import letter
from reportlab.platypus import (SimpleDocTemplate, Paragraph, Spacer, PageBreak, Image, Table, TableStyle, KeepTogether)
from reportlab.lib.styles import getSampleStyleSheet, ParagraphStyle
from reportlab.lib import colors
from reportlab.lib.units import inch

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IMG = os.path.join(ROOT, 'docs', 'img')
OUT = os.path.join(ROOT, 'docs', 'GermanWhist-UserManual.pdf')
NAVY = colors.HexColor('#00005A')
RED = colors.HexColor('#AA0000')

ss = getSampleStyleSheet()
H1 = ParagraphStyle('H1', parent=ss['Heading1'], textColor=NAVY, fontName='Helvetica-Bold', fontSize=18, spaceAfter=8)
H2 = ParagraphStyle('H2', parent=ss['Heading2'], textColor=RED, fontName='Helvetica-Bold', fontSize=13, spaceBefore=10, spaceAfter=4)
B = ParagraphStyle('B', parent=ss['BodyText'], fontName='Times-Roman', fontSize=11, leading=14.5, spaceAfter=6)
CAP = ParagraphStyle('CAP', parent=B, fontName='Helvetica-Oblique', fontSize=9, textColor=colors.HexColor('#444444'), alignment=1)
TITLE = ParagraphStyle('T', parent=H1, fontSize=34, alignment=1, textColor=RED, spaceAfter=10)
SUB = ParagraphStyle('S', parent=B, fontSize=14, alignment=1, fontName='Helvetica')

def p(t): return Paragraph(t, B)
def shot(name, caption, w=5.6):
    im = Image(os.path.join(IMG, name + '.png'), width=w * inch, height=w * 0.75 * inch)
    return KeepTogether([im, Paragraph(caption, CAP), Spacer(1, 8)])
CELL = ParagraphStyle('CELL', parent=B, fontName='Helvetica', fontSize=9.5, leading=12, spaceAfter=0)
CELLH = ParagraphStyle('CELLH', parent=CELL, fontName='Helvetica-Bold', textColor=colors.yellow)
def table(rows, widths):
    rows = [[Paragraph(c, CELLH if i == 0 else CELL) for c in r] for i, r in enumerate(rows)]
    t = Table(rows, colWidths=[w * inch for w in widths])
    t.setStyle(TableStyle([('FONT', (0, 0), (-1, -1), 'Helvetica', 9.5), ('FONT', (0, 0), (-1, 0), 'Helvetica-Bold', 9.5),
                           ('BACKGROUND', (0, 0), (-1, 0), NAVY), ('TEXTCOLOR', (0, 0), (-1, 0), colors.yellow),
                           ('GRID', (0, 0), (-1, -1), 0.4, colors.grey), ('VALIGN', (0, 0), (-1, -1), 'TOP'),
                           ('ROWBACKGROUNDS', (0, 1), (-1, -1), [colors.white, colors.HexColor('#EEEEF6')])]))
    return t

def footer(c, doc):
    c.saveState(); c.setFont('Helvetica', 8); c.setFillColor(colors.grey)
    c.drawString(0.75 * inch, 0.5 * inch, 'German Whist 1.0 User Manual')
    c.drawRightString(7.75 * inch, 0.5 * inch, 'Page %d' % doc.page); c.restoreState()

S = []
S += [Spacer(1, 1.2 * inch), Paragraph('GERMAN WHIST', TITLE), Paragraph('Version 1.0', SUB), Spacer(1, 6),
      Paragraph('A Classic Card Game for Two Players', SUB), Spacer(1, 18), Paragraph('USER MANUAL', SUB), Spacer(1, 24),
      shot('title', 'The title screen.', 5.0), PageBreak()]

S += [Paragraph('Contents', H1)]
for i, t in enumerate(['Installation and launching', 'The rules of German Whist', 'Scoring, variations and match formats',
                       'Playing the game', 'Keyboard commands', 'Mouse controls', 'Configuration', 'The tutorial',
                       'Historical background', 'Strategy guide', 'Troubleshooting'], 1):
    S.append(p('%d.&nbsp;&nbsp;%s' % (i, t)))
S.append(PageBreak())

S += [Paragraph('1. Installation and launching', H1),
      p('German Whist runs on 64-bit Windows 10 and Windows 11. It needs no installation, no administrator rights, no internet connection and no DOS emulator. Everything the game uses (graphics, fonts, sounds and help text) is built into the single file <b>GermanWhist.exe</b>.'),
      p('<b>To install</b>, unzip <i>GermanWhist-1.0-Windows.zip</i> into any folder, for example C:\\Games\\GermanWhist. <b>To start</b>, double-click GermanWhist.exe. Because the program is not digitally signed, Windows SmartScreen may show a warning; choose <i>More info</i> and then <i>Run anyway</i> if you trust your copy.'),
      p('Press <b>Alt+Enter</b> at any time to switch between a window and full screen. The picture is always drawn at 640 by 480 pixels and scaled up without smoothing, keeping a 4:3 shape with black borders when the window has another shape.'),
      p('Settings, statistics and saved games are kept in <b>%LOCALAPPDATA%\\GermanWhist\\</b>. To remove the game, delete its folder and that folder.'),
      p('The zip also contains <b>RUN-TESTS.BAT</b>, which runs the automated test suite on your computer and writes the results to TEST-RESULTS.TXT.')]

S += [Paragraph('2. The rules of German Whist', H1),
      Paragraph('Players and cards', H2),
      p('Two players use a standard 52-card pack without jokers. In each suit the cards rank Ace (high), King, Queen, Jack, 10, 9, 8, 7, 6, 5, 4, 3, 2 (low).'),
      Paragraph('The deal', H2),
      p('To choose the first dealer each player cuts a card; the lower card deals, the ace counting low, and equal cards are cut again. The non-dealer cuts the pack, and the dealer deals thirteen cards to each player one at a time, beginning with the non-dealer. The remaining 26 cards form the stock. Its top card is turned face up, and its suit is <b>trump</b> for the whole hand. The deal alternates from hand to hand.'),
      Paragraph('Tricks', H2),
      p('The non-dealer leads to the first trick; afterwards the winner of each trick leads. The second player must follow suit if able; otherwise any card may be played. A player is never required to trump. A trick is won by the higher trump if any trump was played, otherwise by the higher card of the suit led.'),
      Paragraph('The preliminary phase', H2),
      p('While the stock lasts, the winner of each trick takes the exposed card from the top of the stock and the loser takes the next card, face down, without showing it. The next card is then turned up. Each player therefore keeps thirteen cards. Under the traditional rules these thirteen tricks do not count; they decide only who gets which cards.'),
      Paragraph('The endgame', H2),
      p('When the stock is gone the winner of the thirteenth trick leads, and the last thirteen tricks are played without drawing. The player who takes the majority of these thirteen tricks wins the hand. Because every card is then accounted for, a careful player can know the opponent\'s whole hand.'),
      shot('game', 'The playing screen. The computer has led the 2 of hearts; a hint recommends winning cheaply with the 3 to take the exposed 4 of clubs, a trump. Cards that may not be played are dimmed.'),
      shot('phase', 'The transition screen when the stock is exhausted.')]

S += [Paragraph('3. Scoring, variations and match formats', H1),
      table([['Scoring method', 'How points are awarded'],
             ['Difference (default)', 'The winner scores the difference in counted tricks: 9 to 4 scores 5.'],
             ['Tricks above six', 'One point per final-phase trick above six. In a low game the player who avoided tricks scores the same advantage (10 against 3 gives 4 to the player with 3). Not available with All-Tricks.'],
             ['Hands won', 'One point for each hand won.']], [1.6, 4.9]), Spacer(1, 10),
      table([['Rule variation', 'Description'],
             ['Traditional (default)', 'Only the final thirteen tricks count. Following suit is compulsory throughout.'],
             ['All-Tricks', 'All 26 tricks count; 13 to 13 is a draw. This is how the 1894 rules in Home Notes counted.'],
             ['Relaxed following', 'Any card may be played in the preliminary phase; following is compulsory in the endgame. Normal rules decide each trick.'],
             ['High-Low', 'A red first exposed card means a high game (win tricks); black means low (avoid tricks). The card still sets trump. The objective is shown throughout the hand.']], [1.6, 4.9]), Spacer(1, 10),
      p('<b>Match formats</b> are options of this program, not traditional conventions: a single hand (the default), best of three or five hands, first to 5, 10, 15, 25 or 50 points, a custom target, or continuous play. In best-of formats drawn hands do not count.'),
      PageBreak()]

S += [Paragraph('4. Playing the game', H1),
      p('Choose <b>1. Play German Whist</b>. The scoreboard across the top shows the match target, both scores, the trump suit, the phase and the trick number, with preliminary and final trick totals on the second line. The computer\'s cards are face down at the top; the stock and the exposed card are at the left; trump is shown at the right; your cards are at the bottom. Messages appear above your hand.'),
      p('When it is your turn, click a card to raise it and click it again to play it (or choose single-click play in the configuration). A card you may not play is refused with an explanation, and nothing changes.'),
      p('<b>F5</b> gives a hint with its reasoning. <b>F7</b> shows the last trick. <b>F8</b> shows the history of tricks and, with <b>C</b>, a card-counting reference that marks every card as played, in your hand, known to be in the computer\'s hand, exposed, or not yet seen. The counting reference never reveals hidden cards. Hints and the counting reference are recorded as assistance in your statistics.'),
      shot('count', 'The card-counting reference (F8, then C).'),
      p('At the end of each hand a results screen shows the preliminary and final tricks, the points earned and the match score. From there you may play the next hand, review the whole hand (including both players\' dealt and endgame hands), save and return to the menu, or return to the menu.'),
      shot('review', 'Reviewing the last trick (F7).'),
      p('<b>Saving.</b> F3 saves to one of five slots; F4 loads. When automatic saving is on, the game is saved after every trick in the automatic slot, and <b>2. Resume Saved Game</b> continues from it.')]

S += [Paragraph('5. Keyboard commands', H1),
      table([['Key', 'Function'], ['F1', 'Help: the rules reference, opened at the relevant page'], ['F2', 'Start a new game'], ['F3', 'Save game'],
             ['F4', 'Load game'], ['F5', 'Hint'], ['F6', 'Sort hand (by suit, by rank, as dealt)'], ['F7', 'Review last trick'],
             ['F8', 'Card and trick history; C for the counting reference'], ['F9', 'Sound on or off'], ['F10', 'Game menu'],
             ['Left / Right', 'Choose a card or menu item'], ['Up / Down', 'Move through menus'], ['Enter', 'Confirm, or play the chosen card'],
             ['Space', 'Continue: collect a trick, turn a page, advance the tutorial'], ['Escape', 'Cancel or return'],
             ['Alt+Enter', 'Toggle full screen'], ['1 to 9', 'Select numbered menu items']], [1.4, 5.1]),
      Paragraph('6. Mouse controls', H1),
      p('The whole game can be played with the mouse alone. Click menu items, buttons and the command bar at the bottom of the screen. In <b>confirmation mode</b> (the default) the first click raises a card and a second click plays it; in <b>single-click mode</b> one click plays it. Click the table to collect a trick when manual collection is set. A right click cancels a selection or closes a window, and the mouse wheel turns pages in the help and history screens. Everything that can be done with the mouse can also be done with the keyboard.'),
      PageBreak()]

S += [Paragraph('7. Configuration', H1),
      p('Choose <b>3. Configure German Whist</b> (or F10, Configure, during play). Settings are grouped on four pages: Game, Display, Gameplay and Sound. Use Up and Down to choose a setting and Left, Right or a click to change it. <b>S</b> saves, <b>R</b> restores the defaults, and <b>C</b> cancels. Changes to rules, scoring, match format or difficulty take effect when the next match begins; display and sound changes take effect at once.'),
      shot('config', 'The configuration screen, Display page.'),
      table([['Page', 'Settings'],
             ['Game', 'Player and computer names; difficulty (Beginner, Intermediate, Advanced, Expert); rule variation; scoring method; match format and custom target; first dealer; whether you choose the cut.'],
             ['Display', 'Window or full screen; window size; pixel scaling (Fill Screen, or Whole Pixels for perfectly even pixels with wider borders); blue, green, black or burgundy background; red, blue, green or black card backs; sort by suit or rank, ascending or descending, trumps first; legal-card highlighting; mouse pointer.'],
             ['Gameplay', 'Animation speed (instant, fast, normal, slow); computer play speed; automatic or manual trick collection; hints; single-click or confirmation play; confirm new game; automatic saving; show preliminary totals; contextual instructions.'],
             ['Sound', 'Sound on or off; volume; PC-speaker or soft tone; card, menu and fanfare sounds.']], [1.0, 5.5]),
      Paragraph('Difficulty levels', H2),
      p('<b>Beginner</b> knows the rules and card values but remembers nothing and sometimes plays carelessly. <b>Intermediate</b> weighs the exposed card against the hidden one, wins and loses cheaply, and remembers played cards. <b>Advanced</b> imagines many possible arrangements of the unseen cards and plays each candidate card through to the end of the hand, and analyses the endgame exactly. <b>Expert</b> does the same with more thinking time. The computer never looks at your hidden cards or the order of the stock: it is given only what a human opponent could know.'),
      PageBreak()]

S += [Paragraph('8. The tutorial', H1),
      p('Choose <b>4. Learn to Play</b>. Fourteen lessons teach the game from the beginning, using real game graphics and predetermined positions: the deck; ranks and suits; tricks; following suit; trump; the deal; the preliminary phase; improving your hand; when to lose a trick; the final thirteen tricks; scoring; card counting; and a guided practice hand.'),
      p('Most lessons ask you to choose a card or identify the winner of a trick. A wrong answer is explained, and you may try again. The guided practice hand uses the same deal every time and shows a recommendation with its reason on every turn in both phases. Tutorial play does not affect your statistics.'),
      shot('tut', 'A tutorial question on trump.'),
      shot('practice', 'The guided practice hand, with the recommendation bar at the bottom.')]

S += [Paragraph('9. Historical background', H1),
      p('Whist descends from the old family of trick-taking games related to Triumph, and in seventeenth-century England its best-known relative was Ruff and Honours (described in <i>The Complete Gamester</i>, 1674). Edmond Hoyle\'s <i>A Short Treatise on the Game of Whist</i> (1742) became its standard authority, and Whist was widely played in Britain through the eighteenth and nineteenth centuries until Bridge displaced it in the clubs in the early 1890s.'),
      p('German Whist is a two-handed adaptation of Whist which, despite its name, appears to have originated in Britain. Why it is called German is not known. Its rules were printed in the London weekly <i>Home Notes</i> on 29 December 1894, counting all 26 tricks; in 1897 it appeared in R. F. Foster\'s encyclopedia of games, which says it was played for so much a point. A 1901 report described it as popular among diplomats in Vienna. It is also called Chinese Whist and Honeymoon Whist.'),
      p('The in-game history essay (main menu item 6) gives more detail, separates established facts from uncertain traditions, and lists the sources consulted: the Wikipedia articles "German whist" and "Whist", and the Pagat.com page on German Whist.'),
      shot('hist', 'The history essay.', 4.6)]

S += [Paragraph('10. Strategy guide', H1)]
for t, d in [('Value the exposed card.', 'Compare it with the average card you might receive instead. High trumps and aces are worth fighting for; small cards in suits you do not want are not.'),
             ('Win cheaply, lose cheaply.', 'Win with the lowest card that does the job. When a trick is not worth winning, play your least useful card.'),
             ('Keep your trumps.', 'Trumps decide the endgame. Do not spend them on poor stock cards.'),
             ('Remember the exposed cards.', 'Each exposed card your opponent wins is a card you know they hold until they play it.'),
             ('Watch for voids.', 'A player who fails to follow suit has none of that suit, at least until drawing an unseen card.'),
             ('Track the master cards.', 'When the ace of a suit has gone the king is master; when the top three have gone, the jack is master.'),
             ('Count everything in the endgame.', 'Your opponent holds exactly the cards that are not in your hand and have not been played. Play the endgame as a problem with full information.'),
             ('Establish long suits.', 'Once your opponent is out of a suit and out of trumps, even your small cards in it win.'),
             ('In low games, think in reverse.', 'Low cards are valuable; shed single high cards early and build long suits from the bottom.')]:
    S.append(p('<b>%s</b> %s' % (t, d)))

S += [Paragraph('11. Troubleshooting', H1),
      table([['Problem', 'What to do'],
             ['Resume Saved Game is grey', 'There is no valid saved game yet.'],
             ['No sound', 'Press F9, and check the Sound page of the configuration. The game runs silently if Windows has no working sound device.'],
             ['Picture too small or too large', 'Change Window Size on the Display page, press Alt+Enter for full screen, or drag the window edges.'],
             ['Pixels look uneven or symbols fuzzy', 'On screens that are not an exact multiple of 640 by 480 (for example 1920 by 1200), set Pixel Scaling to Whole Pixels on the Display page.'],
             ['A saved game will not load', 'The file is damaged or from an incompatible version; the game refuses it safely and says so.'],
             ['Settings are not remembered', 'The folder %LOCALAPPDATA%\\GermanWhist could not be written. The title screen shows a note when this happens.'],
             ['SmartScreen warning', 'The program is not digitally signed. Choose More info, then Run anyway.'],
             ['Checking your copy', 'Run RUN-TESTS.BAT and read TEST-RESULTS.TXT.']], [2.0, 4.5]),
      Spacer(1, 16), p('<i>German Whist 1.0 was written in C with SDL2. All artwork and sounds are original. It is not affiliated with Moonlite Software. See LICENSE.TXT for third-party notices.</i>')]

doc = SimpleDocTemplate(OUT, pagesize=letter, leftMargin=0.85 * inch, rightMargin=0.85 * inch, topMargin=0.8 * inch, bottomMargin=0.8 * inch,
                        title='German Whist 1.0 User Manual', author='German Whist 1.0')
doc.build(S, onFirstPage=footer, onLaterPages=footer)
print('wrote', OUT)
