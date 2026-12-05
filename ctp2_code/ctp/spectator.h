//----------------------------------------------------------------------------
//
// Project      : Call To Power 2
// File type    : C++ header
// Description  : Spectator mode: the AI plays the human player's
//                civilisation while the player watches.
//
//----------------------------------------------------------------------------
//
// In a single player game the player can hand the civilisation to the AI
// (options screen button "Watch the AI", or the SPECTATOR key, Ctrl+O by
// default) and take it back the same way. The AI is the game's normal AI,
// with the robot's difficulty settings, as in the AI benchmark (aibench.h).
//
// - Starting: the player becomes a robot at once. If it is the player's
//   turn, the AI takes over that turn (as the benchmark does for the former
//   human player of a loaded game).
// - Watching: each new round is held for the spectator delay (profile
//   option SpectatorDelay in milliseconds, cycled with the SPECTATOR_SPEED
//   key, Shift+O by default: 0, 500, 1500, 3000 ms) so that the player can
//   follow. A watchdog ends a turn the AI does not finish.
// - Taking back control: takes effect at the next new round (all players
//   have moved), before anyone's turn, so the player starts a clean turn of
//   its own.
//
// Not available in network, hotseat and e-mail games.
//
// Automated test (command line, with -l<save>): spectatortest:<rounds> plays
// <rounds> rounds as a spectator from the loaded save, takes back control,
// checks that the game then waits for the human player's turn, writes the
// result to spectatortest.txt and quits (exit code 0: passed, 1: failed).
//
//----------------------------------------------------------------------------

#ifndef SPECTATOR_H__
#define SPECTATOR_H__

bool spectator_IsActive();          // the AI plays the human player's civilisation
bool spectator_IsPlayer(sint32 player); // the player is the one watching (saved as human)
bool spectator_IsAvailable();       // a single player game is running
bool spectator_StopRequested();     // control goes back to the player at the next round
void spectator_Toggle();            // start, or take back control at the next round
void spectator_CycleSpeed();        // next spectator delay
uint32 spectator_GetDelay();        // milliseconds a new round is held

void spectator_ParseCommandLine(const char * cmdLine);
bool spectator_IsTesting();         // spectatortest: given
void spectator_Frame();             // once per main loop iteration
void spectator_NewYear();           // a new round starts
int  spectator_ExitCode();

#endif
