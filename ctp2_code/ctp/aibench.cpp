//----------------------------------------------------------------------------
//
// Project      : Call To Power 2
// File type    : C++ source
// Description  : AI benchmark mode, see aibench.h.
//
//----------------------------------------------------------------------------
//
// How it works
//
// - After the game is loaded every player is made a robot, like the debug
//   "attach" command does. g_aiBenchAutoplay then lets the AI end the turn of
//   the stop player (the former human) as well, so the turns cycle on their
//   own (see CtpAi_ProcessMatchesEvent).
// - Unless "aibenchwatch" is given, the director is caught up and the event
//   queue processed repeatedly within a frame, so the game is not held back
//   by animations or by the 30 frames per second main loop.
// - A watchdog notices when nothing happens (no events, director idle): the
//   turn of a loaded game's current player first gets an AI turn, any later
//   stall ends the current player's turn by force; both are logged.
// - NewTurnCount::StartNewYear calls aibench_NewYear: one CSV line per player
//   for the round that just ended, then the exit check.
//
//----------------------------------------------------------------------------

#include "c3.h"
#include "aibench.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <vector>

#include "SDL2/SDL.h"

#include "Advances.h"
#include "Civilisation.h"
#include "civapp.h"                 // g_civApp
#include "director.h"               // g_director
#include "Events.h"                 // STDEHANDLER
#include "GameEventManager.h"       // g_gevManager
#include "GameEventHook.h"
#include "GameEventArgList.h"
#include "GameFile.h"
#include "GameSettings.h"          // g_theGameSettings
#include "Gold.h"
#include "newturncount.h"
#include "player.h"                 // g_player
#include "profileDB.h"              // g_theProfileDB
#include "RandGen.h"                // g_rand
#include "Score.h"
#include "SelItem.h"                // g_selected_item
#include "AICause.h"                // CAUSE_REMOVE_ARMY_OUTOFFUEL
#include "Unit.h"
#include "UnitData.h"
#include "UnitDynArr.h"

extern BOOL             gDone;
extern CivApp *         g_civApp;
extern sint32           g_oldRandSeed;
extern sint32           g_modalWindow;
extern sint32           g_isScenario;

bool g_aiBenchAutoplay  = false;
int  g_windowDisplay    = -1;

namespace
{
	bool            s_enabled       = false;    // any benchmark option given
	sint32          s_turns         = 0;        // turns to play, 0: none
	uint32          s_seed          = 0;        // new game seed, 0: no new game
	bool            s_reseed        = false;    // reseed the game's random generator
	sint32          s_reseedValue   = 0;
	sint32          s_players       = 0;        // new game players, 0: profile
	sint32          s_mapSize       = -1;       // new game map size, -1: profile
	bool            s_watch         = false;
	sint32          s_capture       = -1;       // city capture options rule, -1: save's
	char            s_outFile[_MAX_PATH]  = "aibench.csv";
	char            s_saveFile[_MAX_PATH] = "";

	bool            s_initialised   = false;
	bool            s_saved         = false;
	bool            s_finished      = false;
	FILE *          s_csv           = NULL;
	FILE *          s_log           = NULL;

	sint32          s_startRound    = 0;
	uint32          s_roundStart    = 0;        // ticks at the start of the round
	uint32          s_benchStart    = 0;

	uint32          s_idleSince     = 0;        // 0: not idle
	uint32          s_lastProgress  = 0;
	sint32          s_lastPlayer    = -1;
	sint32          s_lastRound     = -1;
	sint32          s_kickPlayer    = -1;
	sint32          s_kickRound     = -1;
	sint32          s_aiKicks       = 0;
	sint32          s_forcedEnds    = 0;
	sint32          s_inputUnblocks = 0;

	sint32          s_unitsLost[k_MAX_PLAYERS];
	double          s_hpHealed[k_MAX_PLAYERS];  // hit points regained at turn ends
	sint32          s_fuelLost[k_MAX_PLAYERS];  // units crashed for lack of fuel
	sint32          s_captured[k_MAX_PLAYERS];  // cities captured
	sint32          s_razed[k_MAX_PLAYERS];     // captured cities razed
	sint32          s_woundedLost[k_MAX_PLAYERS];   // wounded units gone by the next round
	std::vector<uint32> s_woundedIds[k_MAX_PLAYERS];  // wounded at the last round start
	bool            s_present[k_MAX_PLAYERS];

	uint32 const    k_IDLE_KICK_MS     = 2000;
	uint32 const    k_HARD_STALL_MS    = 120000;

	// Finds "name" (e.g. "aibench:") as a word of the command line and
	// copies its value (quoted or up to the next blank) to value.
	bool GetOption(char const * cmdLine, char const * name, char * value, size_t size)
	{
		size_t const    len = strlen(name);
		char const *    pos = cmdLine;

		while ((pos = strstr(pos, name)) != NULL)
		{
			if (pos == cmdLine || pos[-1] == ' ' || pos[-1] == '\t' || pos[-1] == '"')
			{
				char const *    v       = pos + len;
				size_t          n       = 0;
				bool const      quoted  = (*v == '"');
				if (quoted) ++v;

				while (*v && n + 1 < size
				       && (quoted ? (*v != '"') : (*v != ' ' && *v != '\t'))
				      )
				{
					value[n++] = *v++;
				}
				value[n] = '\0';
				return true;
			}
			pos += len;
		}

		return false;
	}

	void Log(char const * format, ...)
	{
		if (!s_log) return;

		uint32 const    ms = GetTickCount() - s_benchStart;
		fprintf(s_log, "[%7u.%03u] ", ms / 1000, ms % 1000);

		va_list args;
		va_start(args, format);
		vfprintf(s_log, format, args);
		va_end(args);

		fputc('\n', s_log);
		fflush(s_log);
	}

	sint32 CurrentRound()
	{
		sint32 round = 0;
		for (sint32 i = 1; i < k_MAX_PLAYERS; ++i)
		{
			if (g_player[i] && !g_player[i]->IsDead() && g_player[i]->GetCurRound() > round)
			{
				round = g_player[i]->GetCurRound();
			}
		}
		return round;
	}

	void CivName(sint32 index, Player * player, char * name, size_t size)
	{
		name[0] = '\0';
		if (player && player->m_civilisation)
		{
			MBCHAR buf[k_MAX_NAME_LEN + 1] = "";
			player->m_civilisation->GetSingularCivName(buf);
			strncpy(name, buf, size - 1);
			name[size - 1] = '\0';
		}

		if (!name[0])
		{
			snprintf(name, size, "Player%d", index);
		}

		// Keep the CSV simple
		for (char * c = name; *c; ++c)
		{
			if (*c == ',' || *c == '"' || *c == '\n' || *c == '\r') *c = ' ';
		}
	}

	void LogDisplays()
	{
		int const count = SDL_GetNumVideoDisplays();
		Log("displays: %d (window requested on display %d)", count, g_windowDisplay);
		for (int i = 0; i < count; ++i)
		{
			SDL_Rect bounds;
			if (SDL_GetDisplayBounds(i, &bounds) != 0)
			{
				bounds.x = bounds.y = bounds.w = bounds.h = 0;
			}
			char const * name = SDL_GetDisplayName(i);
			Log("display %d: \"%s\" %dx%d at %d,%d%s", i, name ? name : "?",
			    bounds.w, bounds.h, bounds.x, bounds.y,
			    (bounds.x == 0 && bounds.y == 0) ? " (primary)" : "");
		}
	}

	void Initialise()
	{
		s_initialised = true;
		s_benchStart  = GetTickCount();

		char logFile[_MAX_PATH + 8];
		snprintf(logFile, sizeof(logFile), "%s.log", s_outFile);
		s_log = fopen(logFile, "w");

		time_t const now = time(NULL);
		char started[32];
		strftime(started, sizeof(started), "%Y-%m-%d %H:%M:%S", localtime(&now));
		Log("aibench: turns=%d seed=%u players=%d mapsize=%d watch=%d out=%s save=%s started %s",
		    s_turns, s_seed, s_players, s_mapSize, s_watch ? 1 : 0, s_outFile,
		    s_saveFile[0] ? s_saveFile : "-", started);
		LogDisplays();

		if (s_turns > 0)
		{
			s_csv = fopen(s_outFile, "w");
			if (s_csv)
			{
				// New columns go at the end, so older scripts and result sets still fit.
				fprintf(s_csv, "turn,rel_turn,player,civ,alive,score,cities,population,advances,"
				               "gold,military,units,units_lost,knowledge,land,turn_ms,"
				               "wounded,hp_healed,fuel_lost,captured,razed,wounded_lost\n");
				fflush(s_csv);
			}
			else
			{
				Log("ERROR: cannot write %s", s_outFile);
			}
		}

		memset(s_unitsLost, 0, sizeof(s_unitsLost));
		memset(s_fuelLost,  0, sizeof(s_fuelLost));
		memset(s_captured,  0, sizeof(s_captured));
		memset(s_razed,     0, sizeof(s_razed));
		memset(s_woundedLost, 0, sizeof(s_woundedLost));
		for (sint32 i = 0; i < k_MAX_PLAYERS; ++i)
		{
			s_hpHealed[i] = 0.0;
		}
		for (sint32 i = 0; i < k_MAX_PLAYERS; ++i)
		{
			s_present[i] = (g_player[i] != NULL);
		}
	}

	void Finish(char const * reason)
	{
		if (s_finished) return;

		s_finished = true;
		Log("finished: %s; rounds played %d, AI kicks %d, forced turn ends %d, input unblocks %d, total %u ms",
		    reason, CurrentRound() - s_startRound, s_aiKicks, s_forcedEnds, s_inputUnblocks,
		    GetTickCount() - s_benchStart);

		if (s_csv)
		{
			fclose(s_csv);
			s_csv = NULL;
		}
		if (s_log)
		{
			fclose(s_log);
			s_log = NULL;
		}

		gDone = TRUE;
	}
}

// Counts units killed by another player (combat, nukes, ...) per owner.
STDEHANDLER(AiBench_KillUnitEvent)
{
	Unit    u;
	sint32  cause;
	sint32  killer;

	if (!args->GetUnit(0, u) || !u.IsValid())
		return GEV_HD_Continue;
	if (!args->GetInt(0, cause))
		return GEV_HD_Continue;
	if (!args->GetPlayer(0, killer))
		killer = -1;

	sint32 const owner = u.GetOwner();
	if (owner >= 0 && owner < k_MAX_PLAYERS && killer >= 0 && killer != owner)
	{
		++s_unitsLost[owner];
	}

	return GEV_HD_Continue;
}

// Counts captured cities per new owner.
STDEHANDLER(AiBench_CaptureCityEvent)
{
	Unit    city;
	sint32  newOwner;

	if (args->GetCity(0, city) && args->GetPlayer(0, newOwner)
	    && newOwner >= 0 && newOwner < k_MAX_PLAYERS)
	{
		++s_captured[newOwner];
	}

	return GEV_HD_Continue;
}

namespace
{
	// Units of a player with less than half of their hit points, the
	// threshold the AI uses (ArmyData::IsWounded). Also counts the units
	// that were wounded at the previous round start and are gone now (most
	// of them killed before they healed).
	sint32 CountWounded(sint32 index, Player * player)
	{
		std::vector<uint32> & ids = s_woundedIds[index];
		for (size_t k = 0; k < ids.size(); ++k)
		{
			if (!Unit(ids[k]).IsValid())
			{
				++s_woundedLost[index];
			}
		}
		ids.clear();

		if (!player || !player->m_all_units) return 0;

		for (sint32 i = 0; i < player->m_all_units->Num(); ++i)
		{
			Unit const & u = player->m_all_units->Access(i);
			if (u.IsValid() && u.GetHP() < 0.5 * u.AccessData()->CalculateTotalHP())
			{
				ids.push_back(u.m_id);
			}
		}
		return static_cast<sint32>(ids.size());
	}

	void StartAutoplay()
	{
		g_aiBenchAutoplay = true;

		// A game continues the random sequence stored in the save, so it plays
		// out identically every time; a new seed gives another variant.
		if (s_reseed && g_rand)
		{
			g_rand->Initialize(s_reseedValue);
			Log("random generator reseeded with %d", s_reseedValue);
		}

		for (sint32 i = 0; i < k_MAX_PLAYERS; ++i)
		{
			if (g_player[i] && !g_player[i]->IsRobot())
			{
				Log("player %d is now an AI", i);
				g_player[i]->m_playerType = PLAYER_TYPE_ROBOT;
			}
		}

		g_gevManager->AddCallback(GEV_KillUnit, GEV_PRI_Pre, &s_AiBench_KillUnitEvent);
		g_gevManager->AddCallback(GEV_CaptureCity, GEV_PRI_Pre, &s_AiBench_CaptureCityEvent);

		if (s_capture >= 0 && g_theGameSettings)
		{
			g_theGameSettings->SetCityCaptureOptions(s_capture != 0);
			Log("city capture options %s", s_capture ? "on" : "off");
		}

		s_startRound   = CurrentRound();
		s_roundStart   = GetTickCount();
		s_lastProgress = GetTickCount();
		Log("autoplay from round %d, current player %d, visible player %d",
		    s_startRound, g_selected_item->GetCurPlayer(), g_selected_item->GetVisiblePlayer());
	}

	bool SaveStartPosition()
	{
		if (g_director) g_director->CatchUp();

		g_isScenario = FALSE;
		uint32 const result = GameFile().Save(s_saveFile, NULL);
		Log("saved start position %s (round %d, player %d): result %u",
		    s_saveFile, CurrentRound(), g_selected_item->GetCurPlayer(), result);
		return true;
	}

	// Called when the game made no progress for a while.
	void Kick(uint32 idleMs)
	{
		sint32 const player = g_selected_item->GetCurPlayer();
		sint32 const round  = g_player[player] ? g_player[player]->GetCurRound() : -1;

		if (g_modalWindow)
		{
			Log("stall: modal window open (count %d)", g_modalWindow);
		}

		if (g_gevManager->NeedUserInput())
		{
			++s_inputUnblocks;
			Log("stall: events wait for user input (player %d, round %d) - continuing", player, round);
			g_gevManager->GotUserInput();
			return;
		}

		if (s_kickPlayer != player || s_kickRound != round)
		{
			// Typically the first turn of a loaded game: the AI of the former
			// human player has not been asked to finish its turn yet.
			s_kickPlayer = player;
			s_kickRound  = round;
			++s_aiKicks;
			Log("idle %u ms: starting an AI turn for player %d, round %d", idleMs, player, round);
			// The AI planning, then its scheduler, which ends the turn
			// (diplomacy already ran when the turn began).
			g_gevManager->AddEvent(GEV_INSERT_Tail, GEV_AiBeginTurn,
			                       GEA_Player, player,
			                       GEA_End);
			g_director->AddBeginScheduler(player);
		}
		else
		{
			++s_forcedEnds;
			Log("WARNING idle %u ms: AI did not end its turn, ending turn of player %d, round %d by force",
			    idleMs, player, round);
			NewTurnCount::StartNextPlayer(false);
		}
	}
}

void aibench_ParseCommandLine(const char * cmdLine)
{
	char value[_MAX_PATH];

	if (GetOption(cmdLine, "windowdisplay:", value, sizeof(value)))
	{
		g_windowDisplay = atoi(value);
	}

	if (GetOption(cmdLine, "aibench:", value, sizeof(value)))
	{
		s_turns   = atoi(value);
		s_enabled = true;
	}
	if (GetOption(cmdLine, "aibenchout:", value, sizeof(value)) && value[0])
	{
		strcpy(s_outFile, value);
		s_enabled = true;
	}
	if (GetOption(cmdLine, "aibenchnew:", value, sizeof(value)))
	{
		s_seed    = static_cast<uint32>(strtoul(value, NULL, 10));
		if (s_seed == 0) s_seed = 1;
		s_enabled = true;
	}
	if (GetOption(cmdLine, "aibenchseed:", value, sizeof(value)))
	{
		s_reseed      = true;
		s_reseedValue = atoi(value);
	}
	if (GetOption(cmdLine, "aibenchplayers:", value, sizeof(value)))
	{
		s_players = atoi(value);
	}
	if (GetOption(cmdLine, "aibenchmapsize:", value, sizeof(value)))
	{
		s_mapSize = atoi(value);
	}
	if (GetOption(cmdLine, "aibenchsave:", value, sizeof(value)) && value[0])
	{
		strcpy(s_saveFile, value);
		s_enabled = true;
	}
	if (GetOption(cmdLine, "aibenchcapture:", value, sizeof(value)))
	{
		s_capture = (atoi(value) != 0) ? 1 : 0;
	}
	if (strstr(cmdLine, "aibenchwatch"))
	{
		s_watch = true;
	}
}

bool aibench_IsEnabled()
{
	return s_enabled;
}

bool aibench_WantsNewGame()
{
	return s_enabled && s_seed != 0;
}

void aibench_PrepareNewGame()
{
	if (!aibench_WantsNewGame()) return;

	// Used by the game initialisation instead of the tick count.
	g_oldRandSeed = static_cast<sint32>(s_seed);

	if (s_players >= 3 && s_players <= k_MAX_PLAYERS)
	{
		g_theProfileDB->SetNPlayers(s_players);
	}
	if (s_mapSize >= 0 && s_mapSize <= 3)
	{
		g_theProfileDB->SetMapSize(static_cast<MAPSIZE>(s_mapSize));
	}
	g_theProfileDB->SetIsScenario(FALSE);
}

void aibench_Frame()
{
	if (!s_enabled || s_finished) return;
	if (!g_civApp || !g_civApp->IsGameLoaded() || !g_gevManager || !g_director || !g_selected_item)
		return;

	if (!s_initialised)
	{
		Initialise();

		if (!s_saveFile[0] || !aibench_WantsNewGame())
		{
			if (s_turns <= 0)
			{
				Finish("nothing to do");
				return;
			}
			StartAutoplay();
		}
	}

	uint32 const now = GetTickCount();

	if (!s_watch)
	{
		// Fast forward: let the game logic run without waiting for the
		// director's animations or the next frame, but keep the window
		// responsive.
		for (int i = 0; i < 10000 && !s_finished && GetTickCount() - now < 250; ++i)
		{
			bool work = false;

			if (!g_director->CaughtUp())
			{
				g_director->CatchUp();
				work = true;
			}

			if (g_gevManager->EventsPending() && !g_gevManager->NeedUserInput())
			{
				g_gevManager->Process();
				work = true;
			}

			if (!work) break;
		}

		if (s_finished) return;
	}

	bool const idle = !g_gevManager->EventsPending() && g_director->CaughtUp();

	// Start position: save at the first turn of the human player
	if (s_saveFile[0] && !s_saved && aibench_WantsNewGame())
	{
		sint32 const player = g_selected_item->GetCurPlayer();
		if (idle && g_player[player] && !g_player[player]->IsRobot()
		    && player == g_selected_item->GetVisiblePlayer())
		{
			s_saved = SaveStartPosition();
			if (s_turns <= 0)
			{
				Finish("start position saved");
				return;
			}
			StartAutoplay();
		}
		return;
	}

	if (!g_aiBenchAutoplay) return;

	sint32 const player = g_selected_item->GetCurPlayer();
	sint32 const round  = CurrentRound();
	if (player != s_lastPlayer || round != s_lastRound)
	{
		s_lastPlayer   = player;
		s_lastRound    = round;
		s_lastProgress = now;
	}

	if (idle)
	{
		if (s_aiKicks == 0 && s_forcedEnds == 0 && round == s_startRound
		    && (!aibench_WantsNewGame() || s_saved))
		{
			// A loaded game waits for its former human player right away:
			// no need to wait for the watchdog.
			Kick(0);
			s_lastProgress = now;
		}
		else if (s_idleSince == 0)
		{
			s_idleSince = now;
		}
		else if (now - s_idleSince > k_IDLE_KICK_MS)
		{
			Kick(now - s_idleSince);
			s_idleSince    = 0;
			s_lastProgress = now;
		}
	}
	else
	{
		s_idleSince = 0;

		if (now - s_lastProgress > k_HARD_STALL_MS)
		{
			Log("WARNING no progress for %u ms with work pending (player %d, events %d, director %s) - catching up",
			    now - s_lastProgress, player, g_gevManager->EventsPending() ? 1 : 0,
			    g_director->CaughtUp() ? "idle" : "busy");
			g_director->CatchUp();
			if (g_gevManager->NeedUserInput())
			{
				++s_inputUnblocks;
				g_gevManager->GotUserInput();
			}
			s_lastProgress = now;
		}
	}
}

void aibench_NewYear()
{
	if (!g_aiBenchAutoplay || s_finished) return;

	uint32 const    now     = GetTickCount();
	uint32 const    turnMs  = now - s_roundStart;
	s_roundStart            = now;

	sint32 const    round   = CurrentRound();
	sint32 const    rel     = round - s_startRound;  // rounds ended since the start

	if (s_csv)
	{
		for (sint32 i = 0; i < k_MAX_PLAYERS; ++i)
		{
			Player * player = g_player[i];
			bool const alive = player && !player->IsDead();

			if (!alive)
			{
				if (!s_present[i]) continue;
				player = Player::GetDeadPlayer(i);
			}
			else
			{
				s_present[i] = true;
			}

			char name[64];
			CivName(i, player, name, sizeof(name));

			sint32 const wounded = CountWounded(i, alive ? player : NULL);

			if (alive)
			{
				sint32 advances = 0;
				for (sint32 a = 0; a < player->m_advances->GetNum(); ++a)
				{
					if (player->m_advances->HasAdvance(a)) ++advances;
				}

				fprintf(s_csv, "%d,%d,%d,%s,1,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%u,%d,%.0f,%d,%d,%d,%d\n",
				        round, rel, i, name,
				        player->m_score->GetTotalScore(),
				        player->m_all_cities->Num(),
				        player->GetTotalPopulation(),
				        advances,
				        player->m_gold->GetLevel(),
				        player->GetMilitaryStrength(),
				        player->m_all_units->Num(),
				        s_unitsLost[i],
				        player->GetKnowledgeStrength(),
				        player->GetLandArea(),
				        turnMs,
				        wounded,
				        s_hpHealed[i],
				        s_fuelLost[i],
				        s_captured[i],
				        s_razed[i],
				        s_woundedLost[i]);
			}
			else
			{
				sint32 const score = (player && player->m_score) ? player->m_score->GetTotalScore() : 0;
				fprintf(s_csv, "%d,%d,%d,%s,0,%d,0,0,0,0,0,0,%d,0,0,%u,0,%.0f,%d,%d,%d,%d\n",
				        round, rel, i, name, score, s_unitsLost[i], turnMs,
				        s_hpHealed[i], s_fuelLost[i], s_captured[i], s_razed[i], s_woundedLost[i]);
			}
		}
		fflush(s_csv);
	}

	if (rel % 10 == 0)
	{
		Log("round %d (%d played), last round %u ms", round, rel, turnMs);
	}

	if (rel >= s_turns)
	{
		Finish("turns played");
	}
}

void aibench_UnitHealed(sint32 owner, double hp)
{
	if (g_aiBenchAutoplay && owner >= 0 && owner < k_MAX_PLAYERS && hp > 0.0)
	{
		s_hpHealed[owner] += hp;
	}
}

void aibench_UnitOutOfFuel(sint32 owner)
{
	if (g_aiBenchAutoplay && owner >= 0 && owner < k_MAX_PLAYERS)
	{
		++s_fuelLost[owner];
	}
}

void aibench_CityRazed(sint32 player)
{
	if (g_aiBenchAutoplay && player >= 0 && player < k_MAX_PLAYERS)
	{
		++s_razed[player];
	}
}
