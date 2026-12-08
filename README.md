# German Whist 1.0: source distribution

A single-player German Whist card game for Windows 10/11, written in C99 with SDL2,
styled after early-1990s MS-DOS graphical card games.

## Layout

```
src/            C sources (engine and user interface)
  cards.*       card type, deck, PCG32 random numbers, Fisher-Yates shuffle
  rules.*       rules engine: deal, legality, trick resolution, stock, InfoState
  scoring.*     hand scoring, match formats
  ai.*          computer opponent and hints (Monte Carlo sampling, heuristics)
  ai_search.*   endgame search: minimax, alpha-beta, TT, iterative deepening
  game.*        session (hand + match + settings fixed at match start)
  savegame.*    versioned, CRC-checked save format
  config.*      configuration file, data directory, safe file writes
  statistics.*  persistent statistics
  graphics.*    640x480 software framebuffer and primitives
  font.*, font_data.c   VGA bitmap fonts and text drawing
  cardart.*     original procedural / pixel-art playing cards
  animation.*   nonblocking card animations
  sound.*       square-wave sound synthesis
  input.*       event translation and clickable hotspots
  menus.c       title, configuration, statistics, about, save slots, game menu
  help.*        DOS-style pager and rules reference
  history.c     history essay
  tutorial.c    interactive lessons
  play.c        game screen, results, match end, reviews, counting aid, cut
  main.c        SDL setup, main loop, screen stack, dialogs
tests/          automated tests (no window needed)
assets/         icon and Windows resource script (all other art is code)
docs/           architecture notes and the user manual
tools/          font converter and screenshot helpers used during development
dist-files/     README.TXT, CHANGELOG.TXT, RUN-TESTS.BAT for the release zip
```

The suggested file `cards.c` holds the deck logic; card *pictures* are in
`cardart.c`, and the game screen is `play.c`. This split keeps the rules engine
free of graphics so it can be tested headless.

## Building on Windows

1. Install MinGW-w64 (gcc, mingw32-make, windres) and CMake 3.16+.
2. Download `SDL2-devel-2.30.10-mingw.tar.gz` (or later 2.x) from the SDL releases
   page and unpack it, e.g. to `C:\SDL2-2.30.10`.
3. `set SDL2_ROOT=C:\SDL2-2.30.10`
4. `build.bat`

`build.bat` checks the tools, configures CMake, builds `GermanWhist.exe`
(statically linked, GUI subsystem, icon and version resource embedded), runs the
automated tests, and packages `GermanWhist-1.0-Windows.zip`.

## Building on Linux (development)

```
sudo apt install libsdl2-dev
make build/germanwhist build/gw_tests
make test
```

Cross-compiling the Windows release from Linux:

```
make windows SDL2DIR=/path/to/SDL2-2.30.10/x86_64-w64-mingw32
```

## Tests

`gw_tests [hands-per-config] [strong-level-hands] [strength-deals]`
(defaults 1000, 40, 60). With the defaults it simulates 11,000 complete
computer-versus-computer hands across every rule variation and scoring method,
plus the checks listed in TEST-REPORT.txt.

## Developer aids

`germanwhist --datadir DIR --script "KEYS" --screenshot FILE.bmp MS` injects
keys/clicks and saves the virtual screen, which is how the screens were checked
during development.
