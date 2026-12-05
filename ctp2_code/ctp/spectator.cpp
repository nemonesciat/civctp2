//----------------------------------------------------------------------------
//
// Project      : Call To Power 2
// File type    : C++ source
// Description  : Spectator mode, see spectator.h.
//
//----------------------------------------------------------------------------
//
// How it works (the same means as the AI benchmark, aibench.cpp)
//
// - The player's m_playerType becomes PLAYER_TYPE_ROBOT: the AI plans and
//   moves for it at the start of each of its turns, and spectator_IsActive()
//   lets the AI end the turn of the stop player as well (CtpAi, see
//   CtpAi_ProcessMatchesEvent; GameEventManager::EndTurnRequest).
// - Started during the player's own turn, the AI turn is started at once
//   (GEV_AiBeginTurn and the scheduler), as the benchmark does for the
//   former human player of a loaded game.
// - A new round is held for the spectator delay: the event manager is paused
//   while the director keeps animating.
// - A watchdog: when nothing happens in the player's turn (no events, the
//   director idle) for a while, the AI turn is started, and later the turn
//   is ended by force.
// - Taking back control waits for the next new round, so the player becomes
//   human again before any player of the new round has moved.
//
//----------------------------------------------------------------------------

#include "c3.h"
#include "spectator.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "aibench.h"                // aibench_IsEnabled
#include "civapp.h"                 // CivApp
#include "director.h"               // g_director
#include "GameEventManager.h"       // g_gevManager
#include "network.h"                // g_network
#include "newturncount.h"           // NewTurnCount
#include "player.h"                 // g_player
#include "profileDB.h"              // g_theProfileDB
#include "SelItem.h"                // g_selected_item
#include "TurnCnt.h"                // g_turn

extern BOOL             gDone;
extern CivApp *         g_civApp;

namespace
{
	uint32 const    k_DELAYS[]          = { 0, 500, 1500, 3000 };
	uint32 const    k_IDLE_KICK_MS      = 3000;   // idle in the player's turn: start the AI turn
	uint32 const    k_IDLE_END_MS       = 6000;   // still idle afterwards: end the turn

	bool            s_active            = false;
	bool            s_stopRequested     = false;
	sint32          s_player            = -1;
	bool            s_holding           = false;
	uint32          s_holdUntil         = 0;
	uint32          s_idleSince         = 0;
	sint32          s_kickRound         = -1;     // round the AI turn was started by us
	sint32          s_rounds            = 0;      // new rounds while spectating

	// spectatortest:<rounds>
	sint32          s_testRounds        = 0;
	bool            s_testStarted       = false;
	bool            s_testHandedBack    = false;
	sint32          s_testBackRound     = -1;
	uint32          s_testIdleSince     = 0;
	uint32          s_testStart         = 0;
	int             s_exitCode          = 0;
	FILE *          s_testOut           = NULL;

	sint32 CurrentRound()
	{
		sint32 const player = g_selected_item ? g_selected_item->GetCurPlayer() : -1;
		return (player >= 0 && g_player[player]) ? g_player[player]->GetCurRound() : -1;
	}

	void TestLine(char const * kind, char const * text)
	{
		if (!s_testOut) return;
		fprintf(s_testOut, "%-5s %s\n", kind, text);
		fflush(s_testOut);
		if (strcmp(kind, "FAIL") == 0)
		{
			s_exitCode = 1;
		}
	}

	void TestFinish(char const * reason)
	{
		char text[256];
		snprintf(text, sizeof(text), "%s; result %s", reason, s_exitCode == 0 ? "PASS" : "FAIL");
		TestLine("END", text);
		if (s_testOut)
		{
			fclose(s_testOut);
			s_testOut = NULL;
		}
		s_testRounds = 0;
		gDone        = TRUE;
	}

	// The AI planning, then its scheduler, which ends the turn (diplomacy
	// already ran when the turn began).
	void StartAiTurn(sint32 player)
	{
		s_kickRound = CurrentRound();
		g_gevManager->AddEvent(GEV_INSERT_Tail, GEV_AiBeginTurn,
		                       GEA_Player, player,
		                       GEA_End);
		g_director->AddBeginScheduler(player);
	}

	void Start()
	{
		sint32 const player = g_selected_item->GetVisiblePlayer();
		if (!g_player[player] || g_player[player]->IsRobot() || g_player[player]->IsDead())
			return;

		g_selected_item->Deselect(player);
		g_player[player]->m_playerType = PLAYER_TYPE_ROBOT;
		s_player        = player;
		s_active        = true;
		s_stopRequested = false;
		s_idleSince     = 0;
		s_kickRound     = -1;
		s_rounds        = 0;

		if (g_selected_item->GetCurPlayer() == player)
		{
			StartAiTurn(player);
		}
	}

	void HandBack()
	{
		if (s_player >= 0 && g_player[s_player])
		{
			g_player[s_player]->m_playerType = PLAYER_TYPE_HUMAN;
		}
		s_active        = false;
		s_stopRequested = false;
		if (s_holding)
		{
			s_holding = false;
			g_gevManager->Resume();
		}
	}
}

bool spectator_IsActive()
{
	return s_active;
}

bool spectator_IsPlayer(sint32 player)
{
	return s_active && player == s_player;
}

bool spectator_StopRequested()
{
	return s_active && s_stopRequested;
}

bool spectator_IsAvailable()
{
	return g_civApp && g_civApp->IsGameLoaded() && g_selected_item && g_gevManager && g_director
	    && !g_network.IsActive() && !(g_turn && (g_turn->IsHotSeat() || g_turn->IsEmail()))
	    && (!aibench_IsEnabled() || s_testRounds > 0);
}

void spectator_Toggle()
{
	if (!s_active)
	{
		if (spectator_IsAvailable())
		{
			Start();
		}
	}
	else
	{
		// Takes effect at the next new round; pressing again cancels it.
		s_stopRequested = !s_stopRequested;
	}
}

uint32 spectator_GetDelay()
{
	sint32 const delay = g_theProfileDB ? g_theProfileDB->GetSpectatorDelay() : 0;
	return delay > 0 ? static_cast<uint32>(delay) : 0;
}

void spectator_CycleSpeed()
{
	if (!g_theProfileDB) return;

	uint32 const current = spectator_GetDelay();
	size_t const count   = sizeof(k_DELAYS) / sizeof(k_DELAYS[0]);
	size_t       next    = 0;
	for (size_t i = 0; i < count; ++i)
	{
		if (k_DELAYS[i] > current)
		{
			next = i;
			break;
		}
	}
	g_theProfileDB->SetSpectatorDelay(static_cast<sint32>(k_DELAYS[next]));
}

void spectator_ParseCommandLine(const char * cmdLine)
{
	char const * opt = strstr(cmdLine, "spectatortest:");
	if (opt)
	{
		s_testRounds = atoi(opt + strlen("spectatortest:"));
		if (s_testRounds <= 0)
		{
			s_testRounds = 3;
		}
	}
}

bool spectator_IsTesting()
{
	return s_testRounds > 0;
}

int spectator_ExitCode()
{
	return s_exitCode;
}

void spectator_NewYear()
{
	if (s_active)
	{
		++s_rounds;
		if (s_stopRequested)
		{
			HandBack();
			if (s_testRounds > 0)
			{
				s_testHandedBack = true;
				s_testBackRound  = g_player[s_player] ? g_player[s_player]->GetCurRound() : -1;
				char text[128];
				snprintf(text, sizeof(text), "control handed back at a new round after %d rounds", s_rounds);
				TestLine("LOG", text);
			}
		}
		else
		{
			if (s_testRounds > 0 && s_rounds >= s_testRounds)
			{
				spectator_Toggle();     // request: back at the next new round
			}

			uint32 const delay = spectator_GetDelay();
			if (delay > 0 && !s_holding)
			{
				s_holding   = true;
				s_holdUntil = GetTickCount() + delay;
				g_gevManager->Pause();
			}
		}
	}
}

void spectator_Frame()
{
	if (s_testRounds > 0 && g_civApp && g_civApp->IsGameLoaded() && g_selected_item && g_gevManager && g_director)
	{
		uint32 const now = GetTickCount();
		if (!s_testStarted)
		{
			s_testStarted = true;
			s_testStart   = now;
			s_testOut     = fopen("spectatortest.txt", "w");
			// A turn with nothing to do would end by itself, and the check
			// that the game waits for the player could not tell.
			if (g_theProfileDB)
			{
				g_theProfileDB->SetAutoTurnCycle(FALSE);
			}
			sint32 const player = g_selected_item->GetVisiblePlayer();
			char text[160];
			snprintf(text, sizeof(text), "player %d human %d, round %d, current player %d",
			         player, (g_player[player] && !g_player[player]->IsRobot()) ? 1 : 0,
			         CurrentRound(), g_selected_item->GetCurPlayer());
			TestLine("LOG", text);
			spectator_Toggle();
			TestLine(s_active ? "PASS" : "FAIL", "the AI takes over the human player's civilisation");
			if (!s_active)
			{
				TestFinish("spectator mode did not start");
				return;
			}
		}
		else if (s_testHandedBack)
		{
			sint32 const player = s_player;
			bool const   idle   = !g_gevManager->EventsPending() && g_director->CaughtUp();
			if (idle && g_selected_item->GetCurPlayer() == player)
			{
				if (s_testIdleSince == 0)
				{
					s_testIdleSince = now;
				}
				else if (now - s_testIdleSince > 3000)
				{
					// The player's own round when control came back was that of
					// its last turn; the turn it waits in must be the next one.
					sint32 const round = g_player[player] ? g_player[player]->GetCurRound() : -1;
					char text[200];
					snprintf(text, sizeof(text), "the game waits in the human player's first turn after the hand back (player %d, its round %d, %d at the hand back)",
					         player, round, s_testBackRound);
					TestLine(round == s_testBackRound + 1 ? "PASS" : "FAIL", text);
					TestLine(g_player[player] && !g_player[player]->IsRobot() ? "PASS" : "FAIL",
					         "the player is human again");
					snprintf(text, sizeof(text), "the AI played %d rounds for the player", s_rounds);
					TestLine(s_rounds >= s_testRounds ? "PASS" : "FAIL", text);
					TestFinish("done");
					return;
				}
			}
			else
			{
				s_testIdleSince = 0;
			}
		}

		if (now - s_testStart > 60000u + 20000u * static_cast<uint32>(s_testRounds))
		{
			TestLine("FAIL", "the test did not finish in time");
			TestFinish("timeout");
			return;
		}
	}

	if (!s_active) return;

	if (!g_player[s_player] || g_player[s_player]->IsDead() || !g_gevManager || !g_director)
	{
		s_active = false;
		s_holding = false;
		return;
	}

	uint32 const now = GetTickCount();

	if (s_holding)
	{
		if (static_cast<sint32>(now - s_holdUntil) >= 0)
		{
			s_holding = false;
			g_gevManager->Resume();
		}
		s_idleSince = 0;
		return;
	}

	bool const idle = !g_gevManager->EventsPending() && g_director->CaughtUp();
	if (!idle || g_selected_item->GetCurPlayer() != s_player || g_gevManager->NeedUserInput())
	{
		s_idleSince = 0;
		return;
	}

	if (s_idleSince == 0)
	{
		s_idleSince = now;
	}
	else if (s_kickRound != CurrentRound() && now - s_idleSince > k_IDLE_KICK_MS)
	{
		StartAiTurn(s_player);
		s_idleSince = 0;
	}
	else if (s_kickRound == CurrentRound() && now - s_idleSince > k_IDLE_END_MS)
	{
		NewTurnCount::StartNextPlayer(false);
		s_idleSince = 0;
	}
}
