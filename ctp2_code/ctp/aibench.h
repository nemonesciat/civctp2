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
//   aibenchwatch           Do not fast-forward the director (unit animations
//                          play as in a normal game; slower).
//   aibenchcapture:<0|1>   Switch the "city capture options" game rule (raze,
//                          liberate or occupy a captured city) off or on when
//                          the autoplay starts; otherwise the save's setting.
//   windowdisplay:<n>      Open the window on display <n> (0-based SDL index).
//
//----------------------------------------------------------------------------

#ifndef AIBENCH_H__
#define AIBENCH_H__

// True while the benchmark autoplay runs: every player is an AI and the turn
// of the "stop player" (normally the human) ends on its own as well.
extern bool g_aiBenchAutoplay;

// Display index for the game window, -1 for the default placement.
extern int  g_windowDisplay;

void aibench_ParseCommandLine(const char * cmdLine);
bool aibench_IsEnabled();
bool aibench_WantsNewGame();
void aibench_PrepareNewGame();  // after InitializeApp, before StartGame
void aibench_Frame();           // once per main loop iteration
void aibench_NewYear();         // a new round starts (all players have moved)

// Counters for the CSV, called from the game; they do nothing unless the
// autoplay runs and never change the game.
void aibench_UnitHealed(sint32 owner, double hp);  // a unit regained hp at the end of a turn
void aibench_UnitOutOfFuel(sint32 owner);          // a unit crashed for lack of fuel
void aibench_CityRazed(sint32 player);             // an AI razed a city it had just captured

#endif
