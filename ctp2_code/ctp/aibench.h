//----------------------------------------------------------------------------
//
// Project      : Call To Power 2
// File type    : C++ header
// Description  : AI benchmark mode: lets the AI play every civilisation for a
//                fixed number of turns and logs per-turn statistics to a CSV,
//                so that AI changes can be measured.
//
//----------------------------------------------------------------------------
//
// Command line options (all off by default; normal play is unaffected):
//
//   aibench:<turns>        Make every player an AI, play <turns> turns from
//                          the loaded/started turn, log statistics, then exit.
//   aibenchout:<file>      CSV file (default aibench.csv in the working dir).
//                          A side log <file>.log records what happened.
//   aibenchseed:<n>        Reseed the game's random generator when the
//                          autoplay starts. Without it a game from a save
//                          plays out the same every time (the save holds the
//                          random generator's state); with it each seed gives
//                          a different, again reproducible, game.
//   aibenchnew:<seed>     Start a new game directly (no shell) with the fixed
//                          random seed <seed> (non-zero) and the profile's
//                          new game settings.
//   aibenchplayers:<n>     With aibenchnew: number of players (incl. barbarians).
//   aibenchmapsize:<n>     With aibenchnew: map size 0 (small) .. 3 (gigantic).
//   aibenchsave:<file>     With aibenchnew: save the game at the first human
//                          turn (turn 1 start position) to <file>; exits after
//                          saving unless aibench:<turns> is given as well.
//   aibenchcapture:<0|1>   Switch the "city capture options" rule (raze,
//                          liberate or occupy a captured city) when the
//                          autoplay starts; otherwise the save's setting.
//   aibenchwatch           Do not fast-forward the director (unit animations
//                          play as in a normal game; slower).
//   windowdisplay:<n>      Open the window on display <n> (0-based SDL index).
//   windowsize:<w>x<h>     Window size (the frame is scaled into it).
//   framedump:<prefix>     The Pause key saves the frame as <prefix>NNN.bmp.
//   mapshots               With framedump: a scripted tour of the map's zoom
//                          levels with frame dumps, a picking check and a pan
//                          timing, then quit (aibench.cpp, mapshots_Frame).
//   uishots                With framedump: frame dumps of the control panel
//                          with a unit selected and of Great Library pages
//                          (unit, building, wonder, advance), the city
//                          window and a message box, then quit
//                          (aibench.cpp, uishots_Frame).
//   menushots              With framedump: frame dumps of the start screen
//                          (main menu) and of a message box over it, then
//                          quit (aibench.cpp, menushots_Frame).
//   setupshots             With framedump: frame dumps of the single player
//                          new game screen and each of its popups, then quit
//                          (aibench.cpp, setupshots_Frame).
//   optionsshots[:click]   With framedump: from the main menu, open Options,
//                          each of its screens in turn and close them, eight
//                          times, logging every step; with :click through
//                          SDL mouse events at the buttons (aibench.cpp,
//                          optionsshots_Frame).
//   menubarshots           With framedump and a loaded game: clicks the top
//                          menu bar buttons through SDL mouse events (twice,
//                          then the map, then another button) and checks
//                          which menus are open after each click (aibench.cpp,
//                          menubarshots_Frame).
//   cursordump:<folder>    Save every mouse cursor at every size (CursorScale
//                          75, 100, 150) as a BMP to <folder>, to check the art
//                          (see doc/HIGHRES.md). Works without the benchmark.
//
// Scenario tests (see tools/scentest/README.md), with a save given by -l:
//
//   scentest:<file.slc>    Load the SLIC file <file.slc> on top of the game's
//                          scripts, then play with every player an AI (like
//                          aibench). The script's function TestSetup() runs
//                          once before the first turn, TestTurn(<n>) at the
//                          start of every new round (n = rounds played) if
//                          defined. TestCheck/TestLog/TestFinish (SLIC)
//                          record the results; TestFinish() ends the game.
//                          aibench:<turns> limits the rounds (default 10);
//                          a test that has not finished by then fails.
//   scentestout:<file>     Result file (default scentest.txt); a side log
//                          goes to <file>.log. Exit code 0: all checks
//                          passed, 1: a check failed, 2: error (script did
//                          not load, a SLIC error, no checks, unfinished).
//
//----------------------------------------------------------------------------

#ifndef AIBENCH_H__
#define AIBENCH_H__

// True while the benchmark autoplay runs: every player is an AI and the turn
// of the "stop player" (normally the human) ends on its own as well.
extern bool g_aiBenchAutoplay;

// Display index for the game window, -1 for the default placement.
extern int  g_windowDisplay;
// windowsize:<w>x<h>: the window's size, when the game's real resolution does
// not fit the display (the frame is scaled to it). framedump:<prefix>: the
// Pause key saves the frame at its real resolution as <prefix>NNN.bmp.
extern int  g_windowWidth;
extern int  g_windowHeight;
extern char g_frameDumpPrefix[];
extern bool g_mapShots;
extern bool g_uiShots;
extern bool g_hiddenWindow;     // automated run: the window is created hidden
extern bool g_menuShots;
extern bool g_setupShots;
extern bool g_optionsShots;
extern bool g_menuBarShots;

// Folder to save the mouse cursors to (cursordump:<folder>), empty if off.
extern char g_cursorDumpFolder[];

void aibench_ParseCommandLine(const char * cmdLine);
bool aibench_IsEnabled();
bool aibench_WantsNewGame();
void aibench_PrepareNewGame();  // after InitializeApp, before StartGame
void aibench_Frame();           // once per main loop iteration
void aibench_NewYear();         // a new round starts (all players have moved)
void aibench_CityRazed(sint32 player);  // an AI razed a city it had just captured (counter)
int  aibench_ExitCode();        // process exit code (scenario test result)

// Scenario tests
bool scentest_IsEnabled();
void scentest_Log(char const * text);
bool scentest_Check(bool condition, char const * text);
void scentest_Finish();
// A SLIC parse or run time error; returns true if the test reported it (no
// dialog needed).
bool scentest_SlicError(char const * text);
// A message (SLIC messagebox) was shown to the player; counted for
// TestMessages.
void scentest_Message(char const * name, sint32 player);
sint32 scentest_MessageCount(char const * name, sint32 player);

#endif
