
          ========================================================
                         G E R M A N   W H I S T
                               Version 1.0
                  A Classic Card Game for Two Players
          ========================================================


 CONTENTS
 --------
   1. What is German Whist?
   2. System requirements
   3. Installation
   4. Starting the game
   5. Quick start
   6. Keys
   7. Files the game creates
   8. Troubleshooting
   9. Credits and licences


 1. WHAT IS GERMAN WHIST?
 ------------------------
 German Whist is a trick-taking card game for two players, probably of
 British origin despite its name. You play against the computer.

 The hand has two halves. In the first thirteen tricks you play for the
 card turned face up on the stock: the winner takes it, the loser takes
 the hidden card beneath it. In the last thirteen tricks you play out
 the hand you have built. Under the traditional rules only these last
 thirteen tricks count.

 New to card games? Choose 4. LEARN TO PLAY from the main menu.


 2. SYSTEM REQUIREMENTS
 ----------------------
   * Windows 10 or Windows 11, 64-bit
   * Keyboard and/or mouse
   * Sound card optional
   * About 2 MB of disk space. No internet connection is needed.


 3. INSTALLATION
 ---------------
 There is nothing to install. Unzip GermanWhist-1.0-Windows.zip into any
 folder you like, for example:

        C:\Games\GermanWhist

 No administrator rights are needed. Everything the game needs (graphics,
 fonts, sounds, help text) is built into GERMANWHIST.EXE.


 4. STARTING THE GAME
 --------------------
 Double-click GermanWhist.exe.

 Windows SmartScreen may warn that the program is from an unknown
 publisher, because the file is not digitally signed. Choose "More info"
 and then "Run anyway" if you trust where your copy came from.

 Press ALT+ENTER at any time to switch between a window and full screen.


 5. QUICK START
 --------------
   1. Choose 1. PLAY GERMAN WHIST.
   2. When it is your turn, click a card to raise it and click it again
      to play it (or use LEFT/RIGHT and ENTER).
   3. Press F5 for a hint, F1 for the rules, F10 for the game menu.


 6. KEYS
 -------
   F1  Help (rules)           F6  Sort hand
   F2  New game               F7  Review last trick
   F3  Save game              F8  Card and trick history
   F4  Load game              F9  Sound on/off
   F5  Hint                   F10 Game menu
   ALT+ENTER  Full screen     ESC Cancel / return


 7. FILES THE GAME CREATES
 -------------------------
 Settings, statistics and saved games are kept in:

        %LOCALAPPDATA%\GermanWhist\

        CONFIG.INI      your settings
        STATS.DAT       player statistics
        SAVE1.GWS ...   saved games in slots 1 to 5
        AUTOSAVE.GWS    the automatic save

 To remove the game completely, delete its folder and the folder above.


 8. TROUBLESHOOTING
 ------------------
 "Resume Saved Game" is grey:   there is no valid saved game yet.
 No sound:                      press F9, and check CONFIGURE > SOUND.
                                The game runs silently if Windows has no
                                working sound device.
 Picture too small or large:    CONFIGURE > DISPLAY > WINDOW SIZE, or
                                ALT+ENTER for full screen. You can also
                                drag the window edges; the picture keeps
                                its 4:3 shape with black borders.
 Uneven pixels or fuzzy symbols: on screens that are not an exact
                                multiple of 640 x 480 (e.g. 1920 x 1200)
                                set CONFIGURE > DISPLAY > PIXEL SCALING
                                to WHOLE PIXELS.
 A saved game will not load:    the file is damaged or from another
                                version; the game refuses it safely.
 Settings are not remembered:   the folder above could not be written.
                                The game shows a note on the title screen.
 Checking your copy:            run RUN-TESTS.BAT. It runs the automated
                                test suite and writes TEST-RESULTS.TXT.


 9. CREDITS AND LICENCES
 -----------------------
 Written in C with SDL2. Written with Claude, an AI model by Anthropic.
 All artwork and sounds are original. Fonts: public-domain VGA bitmap
 fonts from the console-setup project. See LICENSE.TXT for the SDL2
 (zlib) licence and other notices. Not affiliated with Moonlite Software.

                                                      -- END OF FILE --
