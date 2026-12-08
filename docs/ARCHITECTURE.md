# German Whist 1.0: architecture and file formats

## Separation of concerns

The rules engine (`cards`, `rules`, `scoring`, `ai`, `ai_search`, `game`,
`savegame`, `config`, `statistics`) uses only the C standard library. It builds
into `gwengine` and is exercised by `tests/test_main.c` without SDL.

The user interface uses SDL2 only in `main.c`, `input.c`, `sound.c` and the
screen modules. Everything is drawn into a 640x480 ARGB framebuffer
(`graphics.c`) which is uploaded to a streaming texture each frame.
`SDL_RenderSetLogicalSize(640, 480)` provides 4:3 letterboxing and translates
mouse coordinates; the scale-quality hint is "0" (nearest neighbour).

## State machine

`App` holds a stack of screen IDs (`app.h`). Each screen supplies `enter`,
`event`, `update`, `draw` and an `overlay` flag; overlays (dialogs, game menu,
save slots, phase transition) draw the screen beneath first. The play screen
has its own internal states: `DEAL, HUMAN, CPU, PLAYING, TRICK, COLLECT,
PHASE_WAIT, END, CUT_WAIT`. Game state changes happen immediately; animations
only decide what is drawn, so interrupting an animation (click or space) is
always safe.

## Fair play

`make_info(hand, player, &info)` builds an `InfoState` containing only the
player's own cards, played cards, the exposed stock card, exposed cards the
opponent won (and has not yet played), voids proven by failing to follow suit
(cleared whenever the opponent draws an unseen card), counts, and trick totals.
`ai_choose` and `ai_hint` accept only an `InfoState`. The test suite checks that
the information state never marks a concealed or unrevealed card as known, and
that swapping the opponent's concealed cards with unseen stock cards leaves both
the information state and the computer's decision unchanged.

## Computer opponent

| Level | Preliminary phase | Final phase |
|---|---|---|
| Beginner | heuristic without card memory; 30% random legal card | same |
| Intermediate | heuristic: value of exposed card vs. expected concealed card, cheapest win / cheapest loss, card memory | heuristic; exact search with 6 or fewer cards |
| Advanced | Monte Carlo: samples hidden cards consistent with the information state, plays each candidate out with the heuristic, 250 ms | exact search, 600 ms limit |
| Expert | as Advanced, 700 ms | exact search, 2000 ms limit |

The endgame search (`ai_search.c`) is minimax over tricks with alpha-beta
pruning, a 2^20-entry transposition table with bound flags, move ordering
(suit-top cards first, cheapest winners first), equivalent-card pruning
(touching cards of one player are searched once), null-window bisection at the
root, and iterative deepening with a time check every 1024 nodes. If time runs
out the best move of the deepest completed iteration is used.

## Save file format (version 1)

All integers little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | magic `GWHIST\x1A\0` |
| 8 | 2 | version (1) |
| 10 | 4 | payload length N |
| 14 | N | payload |
| 14+N | 4 | CRC-32 (IEEE) of the payload |

Payload, in order: timestamp (u64), summary (64 bytes); variant, scoring,
difficulty, match format (u8 each); custom target (u32); hand active, hand
scored, next dealer, cut cards (u8 each); deal RNG state and increment, AI RNG
state and increment (u64 each); hints, counting uses, play milliseconds (u32
each); match-assisted (u8); player and computer names (16 bytes each); match:
format (u8), target (u32), points and hands won for each player (u32), hands
drawn, hands played (u32), finished (u8), winner+1 (u8); last result: counted
(u8) and points (u16) for each player, winner+1 (u8); hand: variant, dealer,
trump, high game, trump card, cut point (u8); for each player: card count (u8)
and 13 card bytes; 26 stock bytes and stock position; phase, leader, turn, the
two trick cards, tricks done (u8); preliminary and final tricks per player (u8);
26 history records of 4 bytes (two cards, leader, winner); 13 exposed and 13
concealed card bytes.

Loading checks the magic, version, length, CRC, then validates the decoded
session (ranges, scoring compatibility, card conservation, hand sizes, turn
consistency) before accepting it. Writes go to `name.tmp` and replace the old
file with `MoveFileEx(..., MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`.

## Configuration and statistics

`CONFIG.INI` is `key=value` text; unknown keys are ignored and invalid values
are replaced by defaults. `STATS.DAT` is text: one `R difficulty variant
assisted` line with 18 counters for each of the 32 records.
