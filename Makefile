# German Whist 1.0 - Makefile (native Linux build and MinGW cross build)
CC      ?= gcc
CFLAGS  ?= -std=c99 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers
ENGINE  = src/cards.c src/rules.c src/scoring.c src/ai.c src/ai_search.c src/game.c \
          src/savegame.c src/config.c src/statistics.c
UI      = src/main.c src/graphics.c src/font.c src/font_data.c src/cardart.c src/input.c \
          src/animation.c src/sound.c src/menus.c src/help.c src/history.c src/tutorial.c src/play.c

# Native (Linux) build, used for development and automated tests
build/germanwhist: $(ENGINE) $(UI) src/*.h
	@mkdir -p build
	$(CC) $(CFLAGS) -D_POSIX_C_SOURCE=200809L $(shell sdl2-config --cflags) -o $@ $(ENGINE) $(UI) $(shell sdl2-config --libs) -lm

build/gw_tests: $(ENGINE) tests/test_main.c src/*.h
	@mkdir -p build
	$(CC) $(CFLAGS) -D_POSIX_C_SOURCE=200809L -o $@ tests/test_main.c $(ENGINE) -lm

test: build/gw_tests
	cd build && ./gw_tests

# Windows cross build with MinGW-w64 and the SDL2 MinGW development package
MINGW   ?= x86_64-w64-mingw32
SDL2DIR ?= ../dl/SDL2-2.30.10/x86_64-w64-mingw32
WINFLAGS = -std=c99 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -I$(SDL2DIR)/include/SDL2 -Dmain=SDL_main
WINLIBS  = -L$(SDL2DIR)/lib -static -lmingw32 -lSDL2main -lSDL2 -mwindows \
           -lm -ldinput8 -ldxguid -ldxerr8 -luser32 -lgdi32 -lwinmm -limm32 -lole32 \
           -loleaut32 -lshell32 -lsetupapi -lversion -luuid -lhid

build/win/GermanWhist.exe: $(ENGINE) $(UI) src/*.h build/win/resource.o
	$(MINGW)-gcc $(WINFLAGS) -o $@ $(ENGINE) $(UI) build/win/resource.o $(WINLIBS)
	$(MINGW)-strip $@

build/win/resource.o: assets/GermanWhist.rc assets/GermanWhist.ico
	@mkdir -p build/win
	$(MINGW)-windres assets/GermanWhist.rc -O coff -o $@

build/win/gw_tests.exe: $(ENGINE) tests/test_main.c src/*.h
	@mkdir -p build/win
	$(MINGW)-gcc -std=c99 -O2 -Wall -Wextra -Wno-unused-parameter -o $@ tests/test_main.c $(ENGINE) -static -lm

windows: build/win/GermanWhist.exe build/win/gw_tests.exe

clean:
	rm -rf build

.PHONY: test windows clean
