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
// - Scenario tests: once the save is loaded the game's SLIC scripts are
//   reloaded together with the test script (the same reload the game does
//   for saves of older versions), the autoplay starts, then the script's
//   TestSetup() runs; TestTurn(<n>) runs at every new round. A player the
//   script made human again (DetachRobot) has its turns ended as soon as
//   nothing is left to do, so its units stay where the test put them.
//
//----------------------------------------------------------------------------

#include "c3.h"
#include "aibench.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <string>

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
#include "Gold.h"
#include "newturncount.h"
#include "player.h"                 // g_player
#include "profileDB.h"              // g_theProfileDB
#include "RandGen.h"                // g_rand
#include "Score.h"
#include "SelItem.h"                // g_selected_item
#include "SlicEngine.h"             // g_slicEngine, g_slic_filename
#include "SlicFunc.h"               // SlicArgList
#include "SlicObject.h"
#include "SlicSegment.h"
#include "SlicSymbol.h"
#include "Unit.h"
#include "UnitDynArr.h"
#include "c3ui.h"                   // g_c3ui (frame dumps)
#include "maputils.h"
#include "radarmap.h"               // g_radarMap
#include "tiledmap.h"               // g_tiledMap
#include "World.h"                  // g_theWorld
#include "SpriteGroup.h"            // SpriteGroup::s_hdEnabled
#include "UnitActor.h"
#include "AdvanceRecord.h"          // g_theAdvanceDB (uishots)
#include "BuildingRecord.h"         // g_theBuildingDB
#include "WonderRecord.h"           // g_theWonderDB
#include "greatlibrary.h"           // g_greatLibrary
#include "screenutils.h"            // open_GreatLibrary
#include "optionswindow.h"          // optionsshots
#include "ctp2_menubar.h"           // menubarshots
#include "ctp2_Menu.h"
#include "ctp2_MenuButton.h"
extern sint32 g_ScreenHeight, g_ScreenWidth;
extern OptionsWindow * g_optionsWindow;
#include "graphicsscreen.h"
#include "soundscreen.h"
#include "musicscreen.h"
#include "gameplayoptions.h"
#include "citywindow.h"             // CityWindow (uishots)
#include "MessageBoxDialog.h"       // uishots, menushots
#include "radarwindow.h"            // g_radarWindow (mapshots)
#include "ctp2_Window.h"
#include "AgreementMatrix.h"          // aibench CSV: alliances, pacts, wars
#include "Diffcly.h"                 // diffutil_GetPlayerLevel
#include "GameSettings.h"
#include "bldque.h"                   // BuildNode
#include "UnitData.h"
#include "citydata.h"                 // aibench log: best city
#include "BuildListSequenceRecord.h"   // aibench log: build list sequences            // aibench log: empire traits setting
#include "Diplomat.h"                // aibench log: personalities
#include "spnewgamewindow.h"       // setupshots: the new game screens
#include "spnewgameplayersscreen.h"
#include <typeinfo>
#include "aui_ldl.h"
#include "aui_dropdown.h"
#include "initialplaywindow.h"     // initialplayscreen_removeMyWindow
#include "custommapscreen.h"
#include "spnewgamediffscreen.h"
#include "spnewgamemapsizescreen.h"
#include "spnewgamemapshapescreen.h"
#include "spnewgamerandomcustomscreen.h"
#include "spnewgamerulesscreen.h"
#include "spnewgametribescreen.h"

extern BOOL             gDone;
extern C3UI *           g_c3ui;
extern CivApp *         g_civApp;
extern sint32           g_oldRandSeed;
extern sint32           g_modalWindow;
extern sint32           g_isScenario;
extern MBCHAR           g_slic_filename[_MAX_PATH];

bool g_aiBenchAutoplay  = false;
int  g_windowDisplay    = -1;
int  g_windowWidth      = 0;
int  g_windowHeight     = 0;
char g_frameDumpPrefix[_MAX_PATH] = "";
bool g_mapShots         = false;
bool g_uiShots          = false;
bool g_hiddenWindow     = false;
bool g_menuShots        = false;
bool g_setupShots       = false;
bool g_optionsShots     = false;
bool g_menuBarShots     = false;
static bool s_optionsShotsClick = false;  // optionsshots:click
char g_cursorDumpFolder[_MAX_PATH] = "";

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
	sint32          s_capture       = -1;       // aibenchcapture: city capture options rule, -1: save's
	sint32          s_captured[k_MAX_PLAYERS];  // cities captured, by new owner
	sint32          s_razed[k_MAX_PLAYERS];     // captured cities an AI razed
	uint32          s_turnDelayMs   = 0;     // aibenchdelay: pause at each round start (watching)
	uint32          s_holdUntil     = 0;
	bool            s_holding       = false;
	// roundshots:<n> (with framedump): every n-th round, a frame dump of
	// the map as the game's own redraws left it, then one after a full
	// redraw (Refresh): the two must be the same.
	sint32          s_roundShots    = 0;
	sint32          s_rsStep        = 0;     // 0 idle, 1 dump as is, 2 refresh, 3 dump refreshed
	uint32          s_rsAt          = 0;
	bool            s_rsCentred     = false;
	char            s_outFile[_MAX_PATH]  = "aibench.csv";
	char            s_saveFile[_MAX_PATH] = "";

	// Scenario test
	char            s_testFile[_MAX_PATH] = "";
	char            s_testOut[_MAX_PATH]  = "scentest.txt";
	FILE *          s_testResult    = NULL;
	sint32          s_testPassed    = 0;
	sint32          s_testFailed    = 0;
	sint32          s_testErrors    = 0;
	bool            s_testFinished  = false;    // TestFinish called
	sint32          s_testRound     = 0;        // rounds played, for the result lines
	std::map<std::string, sint32> s_testMessages;   // shown messages: "<player> <name>"
	sint32          s_endedPlayer   = -1;       // human turn ended: player and round
	sint32          s_endedRound    = -1;
	int             s_exitCode      = 0;

	bool            s_initialised   = false;
	bool            s_saved         = false;
	bool            s_finished      = false;
	FILE *          s_csv           = NULL;
	FILE *          s_log           = NULL;

	sint32          s_startRound    = 0;
	sint32          s_roundsEnded   = 0;        // aibench_NewYear calls since the start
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

	// Wonders the player owns.
	sint32 WonderCount(Player const * player)
	{
		uint64 built = player->m_builtWonders;
		sint32 count = 0;
		for (; built; built &= built - 1) ++count;
		return count;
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
		snprintf(logFile, sizeof(logFile), "%s.log", s_testFile[0] ? s_testOut : s_outFile);
		s_log = fopen(logFile, "w");

		time_t const now = time(NULL);
		char started[32];
		strftime(started, sizeof(started), "%Y-%m-%d %H:%M:%S", localtime(&now));
		Log("aibench: turns=%d seed=%u players=%d mapsize=%d watch=%d out=%s save=%s test=%s started %s",
		    s_turns, s_seed, s_players, s_mapSize, s_watch ? 1 : 0, s_outFile,
		    s_saveFile[0] ? s_saveFile : "-", s_testFile[0] ? s_testFile : "-", started);
		LogDisplays();

		// Who plays: each player's empire and AI personality.
		for (sint32 i = 1; i < k_MAX_PLAYERS; ++i)
		{
			if (!g_player[i]) continue;
			char name[k_MAX_NAME_LEN + 1];
			CivName(i, g_player[i], name, sizeof(name));
			sint32 const civ = g_player[i]->m_civilisation ? g_player[i]->m_civilisation->GetCivilisation() : -1;
			Log("player %d: %s (civ %d), personality %s, difficulty %d, traits of civ %d (setting %d)", i, name,
			    civ, Diplomat::GetDiplomat(i).GetPersonalityName().c_str(), diffutil_GetPlayerLevel(i),
			    civ >= 0 ? Player::GetTraitsCiv(civ) : -1, g_theGameSettings->GetEmpireTraits());
		}

		if (s_testFile[0])
		{
			s_testResult = fopen(s_testOut, "w");
			if (s_testResult)
			{
				fprintf(s_testResult, "SCENTEST %s\n", s_testFile);
				fflush(s_testResult);
			}
			else
			{
				Log("ERROR: cannot write %s", s_testOut);
			}
		}
		else if (s_turns > 0)
		{
			s_csv = fopen(s_outFile, "w");
			if (s_csv)
			{
				fprintf(s_csv, "turn,rel_turn,player,civ,alive,score,cities,population,advances,"
				               "gold,military,units,units_lost,knowledge,land,turn_ms,"
				               "alliances,pacts,wars,power,fears,best_regard,peace,embassies,wonders\n");
				fflush(s_csv);
			}
			else
			{
				Log("ERROR: cannot write %s", s_outFile);
			}
		}

		memset(s_unitsLost, 0, sizeof(s_unitsLost));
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

		if (s_testFile[0])
		{
			char const * result = "PASS";
			s_exitCode          = 0;
			if (s_testErrors > 0 || (s_testPassed + s_testFailed) == 0)
			{
				result     = "ERROR";
				s_exitCode = 2;
			}
			else if (s_testFailed > 0)
			{
				result     = "FAIL";
				s_exitCode = 1;
			}

			Log("test result %s: %d passed, %d failed, %d errors", result,
			    s_testPassed, s_testFailed, s_testErrors);
			if (s_testResult)
			{
				fprintf(s_testResult, "RESULT %s (%d passed, %d failed, %d errors)\n",
				        result, s_testPassed, s_testFailed, s_testErrors);
				fclose(s_testResult);
				s_testResult = NULL;
			}
		}

		if (s_log)
		{
			fclose(s_log);
			s_log = NULL;
		}

		gDone = TRUE;
	}
}

namespace
{
	void TestLine(char const * kind, char const * text)
	{
		Log("%s round %d: %s", kind, s_testRound, text);
		if (s_testResult)
		{
			fprintf(s_testResult, "%-5s round %d: %s\n", kind, s_testRound, text);
			fflush(s_testResult);
		}
	}

	void TestError(char const * text)
	{
		++s_testErrors;
		TestLine("ERROR", text);
	}

	// Loads the test script on top of the game's scripts. The loaded save
	// brought its own compiled scripts; they are replaced by a fresh
	// compile of the game's scripts, as for saves of older versions.
	bool LoadTestScript()
	{
		if (!SlicEngine::Reload(g_slic_filename))
		{
			TestError("the game's SLIC scripts did not compile");
			return false;
		}

		if (!g_slicEngine->Load(s_testFile, k_NORMAL_FILE))
		{
			TestError("the test script did not compile (see the error above)");
			return false;
		}
		g_slicEngine->Link();

		Log("loaded test script %s", s_testFile);
		return true;
	}

	// Calls the test script's function name, with one integer argument if
	// arg >= 0. Returns false if the script has no such function.
	bool CallTestFunction(char const * name, sint32 arg)
	{
		SlicSegment * segment = g_slicEngine ? g_slicEngine->GetSegment(name) : NULL;
		if (!segment || segment->GetType() != SLIC_OBJECT_FUNCTION)
			return false;

		SlicArgList * args = new SlicArgList;
		if (arg >= 0)
		{
			SlicSymbolData * sym = new SlicSymbolData(SLIC_SYM_IVAR);
			sym->SetIntValue(arg);
			args->AddArg(SA_TYPE_INT_VAR, sym);
		}

		SlicObject * obj = NULL;
		segment->Call(args, obj);

		args->ReleaseSymbols();
		delete args;
		if (obj)
		{
			obj->Release();
		}
		return true;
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

	if (args->GetCity(0, city) && args->GetPlayer(0, newOwner) && newOwner >= 0 && newOwner < k_MAX_PLAYERS)
	{
		++s_captured[newOwner];
	}

	return GEV_HD_Continue;
}

void aibench_CityRazed(sint32 player)
{
	if (g_aiBenchAutoplay && player >= 0 && player < k_MAX_PLAYERS)
	{
		++s_razed[player];
	}
}

// Logs a player leaving the game (Player::StartDeath).
STDEHANDLER(AiBench_KillPlayerEvent)
{
	sint32  player;
	sint32  reason;
	sint32  killer;

	if (!args->GetPlayer(0, player))
		return GEV_HD_Continue;
	if (!args->GetInt(0, reason))
		reason = -1;
	if (!args->GetPlayer(1, killer))
		killer = -1;

	Log("player %d is out of the game (round %d, game over reason %d, by player %d)%s",
	    player, CurrentRound(), reason, killer,
	    (player == g_selected_item->GetVisiblePlayer()) ? ", the player on screen" : "");

	return GEV_HD_Continue;
}

namespace
{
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
		g_gevManager->AddCallback(GEV_KillPlayer, GEV_PRI_Pre, &s_AiBench_KillPlayerEvent);
		g_gevManager->AddCallback(GEV_CaptureCity, GEV_PRI_Pre, &s_AiBench_CaptureCityEvent);
		memset(s_captured, 0, sizeof(s_captured));
		memset(s_razed,    0, sizeof(s_razed));

		// The rule is stored in the save (the start saves have it off).
		if (s_capture >= 0 && g_theGameSettings)
		{
			g_theGameSettings->SetCityCaptureOptions(s_capture != 0);
		}
		Log("city capture options %s", (g_theGameSettings && g_theGameSettings->IsCityCaptureOptions()) ? "on" : "off");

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

		if (g_player[player] && !g_player[player]->IsRobot()
		    && (s_endedPlayer != player || s_endedRound != round))
		{
			// A player a scenario test made human: nothing moves its units,
			// its turn ends once the turn's events are done.
			s_endedPlayer = player;
			s_endedRound  = round;
			Log("ending turn of human player %d, round %d", player, round);
			NewTurnCount::StartNextPlayer(false);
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
	if (GetOption(cmdLine, "cursordump:", value, sizeof(value)) && value[0])
	{
		strncpy(g_cursorDumpFolder, value, sizeof(g_cursorDumpFolder) - 1);
	}

	if (GetOption(cmdLine, "windowsize:", value, sizeof(value)))
	{
		sscanf(value, "%dx%d", &g_windowWidth, &g_windowHeight);
	}

	if (GetOption(cmdLine, "framedump:", value, sizeof(value)) && value[0])
	{
		strncpy(g_frameDumpPrefix, value, sizeof(g_frameDumpPrefix) - 1);
	}

	if (GetOption(cmdLine, "mapshots", value, sizeof(value)))
	{
		g_mapShots = true;
	}
	if (GetOption(cmdLine, "uishots", value, sizeof(value)))
	{
		g_uiShots = true;
	}
	if (GetOption(cmdLine, "menushots", value, sizeof(value)))
	{
		g_menuShots = true;
	}
	if (GetOption(cmdLine, "menubarshots", value, sizeof(value)))
	{
		g_menuBarShots = true;
	}
	if (GetOption(cmdLine, "optionsshots", value, sizeof(value)))
	{
		g_optionsShots = true;
		s_optionsShotsClick = (strstr(value, "click") != NULL);
	}
	if (GetOption(cmdLine, "setupshots", value, sizeof(value)))
	{
		g_setupShots = true;
	}
	if (GetOption(cmdLine, "roundshots:", value, sizeof(value)))
	{
		s_roundShots = atoi(value);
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
	if (GetOption(cmdLine, "aibenchdelay:", value, sizeof(value)))
	{
		// A game to watch: hold each new round this many milliseconds
		// (implies aibenchwatch).
		s_turnDelayMs = static_cast<uint32>(atoi(value));
		s_watch       = true;
	}

	if (GetOption(cmdLine, "scentest:", value, sizeof(value)) && value[0])
	{
		strcpy(s_testFile, value);
		s_enabled = true;
		if (s_turns <= 0)
		{
			s_turns = 10;
		}
	}
	if (GetOption(cmdLine, "scentestout:", value, sizeof(value)) && value[0])
	{
		strcpy(s_testOut, value);
	}

	// Automated runs (benchmarks, scenario tests, frame dumps, map and UI
	// tours, cursor dumps) keep their window hidden: they run next to the
	// player's own work and must not flash windows on the screen. A game
	// meant to be watched (aibenchwatch) or "showwindow" stays visible.
	bool const automated = s_enabled || g_mapShots || g_uiShots
	                    || g_cursorDumpFolder[0] || g_frameDumpPrefix[0]
	                    || strstr(cmdLine, "shots") != NULL
	                    || strstr(cmdLine, "spectatortest:") != NULL;
	g_hiddenWindow = automated && !s_watch && strstr(cmdLine, "showwindow") == NULL;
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

//----------------------------------------------------------------------------
// mapshots (with framedump:<prefix>): a scripted look at the map for testing
// its drawing (doc/HIGHRES.md, HD terrain). Once a game is loaded it centres
// the map on the visible player's first city, steps through every view zoom
// level (a frame dump each, and a check that the centre of every tile in view
// is picked as that tile, through logical pixels as the mouse is), compares
// the units' sprite hit tests with HD sprites and with the original art at
// the default level and one level out (doc/HIGHRES.md, HD sprites), pans the
// map at the default level timing the frames, highlights a tile, and quits.
// Results go to <prefix>log.txt.
//----------------------------------------------------------------------------
namespace
{
	FILE *   s_msLog      = NULL;
	sint32   s_msStep     = 0;
	sint32   s_msWait     = 0;
	sint32   s_msLevel    = 0;
	sint32   s_msDefault  = 0;
	sint32   s_msPanFrame = 0;
	bool     s_msMouseAway = false;   // the mouse as if over the radar window
	uint32   s_msPanStart = 0;
	MapPoint s_msCity;

	void MsLog(char const * format, ...)
	{
		if (!s_msLog) return;
		va_list args;
		va_start(args, format);
		vfprintf(s_msLog, format, args);
		va_end(args);
		fputc('\n', s_msLog);
		fflush(s_msLog);
	}

	void MsDump(char const * what)
	{
		MsLog("frame %s: view zoom %d, tile %d map pixels, display factor %d, art scale %d",
		      what, g_tiledMap->GetViewZoomLevel(), g_tiledMap->GetZoomTilePixelWidth(),
		      g_tiledMap->GetDisplayFactor(), g_tileArtScale);
		if (g_c3ui) g_c3ui->RequestFrameDump();
	}

	// Every tile in view: is its diamond's centre, as a logical mouse
	// position, picked as that tile?
	void MsPickTest()
	{
		RECT const & view = g_tiledMap->GetMapViewRect();
		sint32 tested = 0, right = 0;
		for (sint32 y = 0; y < g_theWorld->GetYHeight(); ++y)
		{
			for (sint32 x = 0; x < g_theWorld->GetXWidth(); ++x)
			{
				MapPoint pos(x, y);
				if (!g_tiledMap->TileIsVisible(x, y)) continue;
				if (!g_tiledMap->TileIsCompletelyVisible(x, y)) continue;

				sint32 px, py;
				maputils_MapXY2PixelXY(x, y, &px, &py);
				POINT centre = { px + g_tiledMap->GetZoomTilePixelWidth() / 2,
				                 py + g_tiledMap->GetZoomTileHeadroom() + g_tiledMap->GetZoomTilePixelHeight() / 2 };
				// through logical pixels, as the mouse is
				POINT point = { g_tiledMap->LogicalToMap(g_tiledMap->MapToLogical(centre.x)),
				                g_tiledMap->LogicalToMap(g_tiledMap->MapToLogical(centre.y)) };
				MapPoint picked;
				++tested;
				if (g_tiledMap->MousePointToTilePos(point, picked) && picked == pos)
				{
					++right;
				}
			}
		}
		MsLog("pick test: %d of %d tiles in view picked right (view %d,%d-%d,%d)",
		      right, tested, view.left, view.top, view.right, view.bottom);
	}

	// Units in view: where does the sprite hit test (which moves a click to
	// a unit whose sprite rises over the tile above) say yes, with HD sprites
	// and with the original art? Points every 2 map pixels around each unit.
	void MsSpritePickTest()
	{
		double const scale = g_tiledMap->GetSpriteScale();
		sint32 units = 0, hd = 0, orig = 0, both = 0;
		for (sint32 y = 0; y < g_theWorld->GetYHeight(); ++y)
		{
			for (sint32 x = 0; x < g_theWorld->GetXWidth(); ++x)
			{
				if (!g_tiledMap->TileIsCompletelyVisible(x, y)) continue;
				Unit top;
				if (!g_theWorld->GetTopVisibleUnit(MapPoint(x, y), top) || !top.GetActor()) continue;
				UnitActor * actor = top.GetActor();
				++units;
				sint32 const x0 = actor->GetX() - (sint32)(48 * scale), x1 = actor->GetX() + (sint32)(144 * scale);
				sint32 const y0 = actor->GetY() - (sint32)(72 * scale), y1 = actor->GetY() + (sint32)(96 * scale);
				for (sint32 py = y0; py < y1; py += 2)
				{
					for (sint32 px = x0; px < x1; px += 2)
					{
						POINT const point = { px, py };
						SpriteGroup::s_hdEnabled = true;
						bool const a = actor->HitTest(point);
						SpriteGroup::s_hdEnabled = false;
						bool const b = actor->HitTest(point);
						SpriteGroup::s_hdEnabled = true;
						hd += a; orig += b; both += (a && b);
					}
				}
			}
		}
		sint32 const either = hd + orig - both;
		MsLog("sprite pick test: %d units, points hit: HD %d, original %d, both %d (%.1f%% of either)",
		      units, hd, orig, both, either ? 100.0 * both / either : 100.0);
	}
}

void mapshots_Frame()
{
	if (!g_mapShots || !g_frameDumpPrefix[0]) return;
	if (!g_civApp || !g_civApp->IsGameLoaded() || !g_tiledMap || !g_radarMap || !g_selected_item) return;

	if (s_msMouseAway)
	{
		// Every frame: the interface's own mouse handling sets it anew.
		aui_Region::SetWhichSeesMouse(g_radarWindow, TRUE);
	}

	if (s_msWait > 0)
	{
		--s_msWait;
		return;
	}

	switch (s_msStep)
	{
	case 0:
	{
		char path[_MAX_PATH];
		snprintf(path, sizeof(path), "%slog.txt", g_frameDumpPrefix);
		s_msLog = fopen(path, "w");
		s_msDefault = g_tiledMap->GetViewZoomLevel();
		MsLog("mapshots: HD tileset %s, default view zoom %d",
		      g_tiledMap->HasHDTileSet() ? "loaded" : "not loaded", s_msDefault);

		Player * player = g_player[g_selected_item->GetVisiblePlayer()];
		if (player && player->m_all_cities && player->m_all_cities->Num() > 0)
		{
			player->m_all_cities->Access(0).GetPos(s_msCity);
		}
		g_radarMap->CenterMap(s_msCity);
		g_tiledMap->Refresh();
		g_tiledMap->InvalidateMap();
		MsLog("centred on %d,%d", s_msCity.x, s_msCity.y);
		while (g_tiledMap->ZoomOut()) {}
		g_radarMap->CenterMap(s_msCity);
		g_tiledMap->Refresh();
		g_tiledMap->InvalidateMap();
		s_msLevel = 0;
		s_msWait  = 40;
		s_msStep  = 1;
		break;
	}
	case 1:
	{
		char name[32];
		snprintf(name, sizeof(name), "zoom%02d", g_tiledMap->GetViewZoomLevel());
		MsDump(name);
		MsPickTest();
		s_msWait = 10;
		s_msStep = 2;
		break;
	}
	case 2:
		if (g_tiledMap->ZoomIn())
		{
			s_msWait = 30;
			s_msStep = 1;
		}
		else
		{
			while (g_tiledMap->GetViewZoomLevel() > s_msDefault && g_tiledMap->ZoomOut()) {}
			g_radarMap->CenterMap(s_msCity);
			g_tiledMap->Refresh();
			g_tiledMap->InvalidateMap();
			s_msWait = 40;
			s_msStep = 10;
		}
		break;
	case 10:
		// The sprite pick test (slow, so after the zoom tour): at the
		// default level and one level out.
		MsLog("sprite pick test at view zoom %d, sprite scale %.2f", g_tiledMap->GetViewZoomLevel(), g_tiledMap->GetSpriteScale());
		MsSpritePickTest();
		g_tiledMap->ZoomOut();
		g_radarMap->CenterMap(s_msCity);
		g_tiledMap->Refresh();
		g_tiledMap->InvalidateMap();
		s_msWait = 40;
		s_msStep = 11;
		break;
	case 11:
		MsLog("sprite pick test at view zoom %d, sprite scale %.2f", g_tiledMap->GetViewZoomLevel(), g_tiledMap->GetSpriteScale());
		MsSpritePickTest();
		while (g_tiledMap->GetViewZoomLevel() < s_msDefault && g_tiledMap->ZoomIn()) {}
		g_radarMap->CenterMap(s_msCity);
		g_tiledMap->Refresh();
		g_tiledMap->InvalidateMap();
		s_msWait = 40;
		s_msStep = 3;
		break;
	case 3:
		// Pan right and down at a steady rate, timing the frames.
		if (s_msPanFrame == 0)
		{
			s_msPanStart = SDL_GetTicks();
		}
		g_tiledMap->PanView(6, 2);
		if (++s_msPanFrame >= 240)
		{
			uint32 const ms = SDL_GetTicks() - s_msPanStart;
			MsLog("pan: %d frames in %u ms, %.1f ms a frame", s_msPanFrame, ms, (double)ms / s_msPanFrame);
			s_msWait = 20;
			s_msStep = 4;
		}
		break;
	case 4:
		MsDump("pan");
		MsPickTest();
		// As the game does after scrolling (ScrollMap draws into the mix).
		g_tiledMap->RetargetTileSurface(NULL);
		g_radarMap->CenterMap(s_msCity);
		g_tiledMap->Refresh();
		g_tiledMap->InvalidateMap();
		{
			MapPoint hilite(s_msCity.x + 1, s_msCity.y + 1);
			g_tiledMap->SetHiliteMouseTile(hilite);
			g_tiledMap->DrawHilite(TRUE);
			MsLog("highlighted %d,%d", hilite.x, hilite.y);
		}
		s_msWait = 40;
		s_msStep = 5;
		break;
	case 5:
		MsDump("hilite");
		// The mouse over another window (the radar map): the outline goes.
		s_msMouseAway = true;
		MsLog("mouse over the radar window");
		s_msWait = 20;
		s_msStep = 51;
		break;
	case 51:
		MsDump("hilite_away");
		s_msMouseAway = false;
		s_msWait = 20;
		s_msStep = 6;
		break;
	case 6:
		MsLog("done");
		if (s_msLog) fclose(s_msLog);
		s_msLog = NULL;
		gDone = TRUE;
		s_msStep = 7;
		break;
	default:
		break;
	}
}

//----------------------------------------------------------------------------
// uishots (with framedump:<prefix>): frame dumps of interface art for testing
// the HD art (doc/HIGHRES.md). Once a game is loaded it founds a city with
// the first unit that can, if the visible player has none (a start position),
// for the map's label icons; selects the player's first unit (control panel
// with its order buttons, the unit on the map with its herald), centres the
// map on it, and dumps the frame; then
// it opens the Great Library on that unit's page, a building (granary), a
// wonder (pyramids) and an advance (bronze working), dumping each, and quits.
// Results go to <prefix>log.txt.
//----------------------------------------------------------------------------
namespace
{
	sint32 s_usStep = 0;
	sint32 s_usWait = 0;

	// Text for the message boxes of uishots and menushots: long enough to
	// wrap, with kerning pairs and mixed case.
	char const * const k_SHOTS_MESSAGE =
		"This version of Call To Power 2 was developed at http://apolyton.net. "
		"AVAILABLE: Tower, Wave, Yearly Total, \"Quoted\" text, 1,234.56 gold; "
		"the quick brown fox jumps over the lazy dog.";

	void UsDump(char const * what)
	{
		MsLog("frame %s", what);
		if (g_c3ui) g_c3ui->RequestFrameDump();
	}

	// Opens the Great Library on the named record of db, by index.
	void UsLibrary(DATABASE db, sint32 index, char const * what)
	{
		if (index < 0)
		{
			MsLog("no %s", what);
			return;
		}
		open_GreatLibrary();
		if (g_greatLibrary) g_greatLibrary->SetLibrary(index, db);
		MsLog("library: %s (%d)", what, index);
	}
}

void uishots_Frame()
{
	if (!g_uiShots || !g_frameDumpPrefix[0]) return;
	if (!g_civApp || !g_civApp->IsGameLoaded() || !g_tiledMap || !g_radarMap || !g_selected_item) return;

	if (s_usWait > 0)
	{
		--s_usWait;
		return;
	}

	sint32 index = -1;
	switch (s_usStep)
	{
	case 0:
	{
		char path[_MAX_PATH];
		snprintf(path, sizeof(path), "%slog.txt", g_frameDumpPrefix);
		s_msLog = fopen(path, "w");
		MsLog("uishots: HD tileset %s", g_tiledMap->HasHDTileSet() ? "loaded" : "not loaded");

		// A start position has no city yet: found one, for its label icons.
		Player * player = g_player[g_selected_item->GetVisiblePlayer()];
		if (player && player->m_all_cities && player->m_all_cities->Num() == 0 && player->m_all_units)
		{
			for (sint32 i = 0; i < player->m_all_units->Num(); ++i)
			{
				Unit unit = player->m_all_units->Access(i);
				if (unit.Settle())
				{
					MsLog("settled unit %d", i);
					break;
				}
			}
		}
		s_usWait = 30;
		s_usStep = 20;
		break;
	}
	case 20:
	{
		Player * player = g_player[g_selected_item->GetVisiblePlayer()];
		if (player && player->m_all_units && player->m_all_units->Num() > 0)
		{
			Unit unit = player->m_all_units->Access(0);
			MapPoint pos;
			unit.GetPos(pos);
			g_selected_item->SetSelectUnit(unit, false, false);
			g_radarMap->CenterMap(pos);
			g_tiledMap->Refresh();
			g_tiledMap->InvalidateMap();
			MsLog("selected unit type %d at %d,%d", unit.GetType(), pos.x, pos.y);
		}
		s_usWait = 60;
		s_usStep = 1;
		break;
	}
	case 1:
		UsDump("panel");
		s_usWait = 10;
		s_usStep = 2;
		break;
	case 2:
	{
		Player * player = g_player[g_selected_item->GetVisiblePlayer()];
		if (player && player->m_all_units && player->m_all_units->Num() > 0)
		{
			index = player->m_all_units->Access(0).GetType();
		}
		UsLibrary(DATABASE_UNITS, index, "unit");
		s_usWait = 60;
		s_usStep = 3;
		break;
	}
	case 3:
		UsDump("library_unit");
		s_usWait = 10;
		s_usStep = 4;
		break;
	case 4:
		if (!g_theBuildingDB->GetNamedItem("IMPROVE_GRANARY", index)) index = -1;
		UsLibrary(DATABASE_BUILDINGS, index, "building IMPROVE_GRANARY");
		s_usWait = 60;
		s_usStep = 5;
		break;
	case 5:
		UsDump("library_building");
		s_usWait = 10;
		s_usStep = 6;
		break;
	case 6:
		if (!g_theWonderDB->GetNamedItem("WONDER_PYRAMIDS", index)) index = -1;
		UsLibrary(DATABASE_WONDERS, index, "wonder WONDER_PYRAMIDS");
		s_usWait = 60;
		s_usStep = 7;
		break;
	case 7:
		UsDump("library_wonder");
		s_usWait = 10;
		s_usStep = 8;
		break;
	case 8:
		if (!g_theAdvanceDB->GetNamedItem("ADVANCE_BRONZE_WORKING", index)) index = -1;
		UsLibrary(DATABASE_ADVANCES, index, "advance ADVANCE_BRONZE_WORKING");
		s_usWait = 60;
		s_usStep = 9;
		break;
	case 9:
		UsDump("library_advance");
		s_usWait = 10;
		s_usStep = 10;
		break;
	case 10:
	{
		close_GreatLibrary();
		Player * player = g_player[g_selected_item->GetVisiblePlayer()];
		if (player && player->m_all_cities && player->m_all_cities->Num() > 0)
		{
			CityWindow::Display(player->m_all_cities->Access(0));
			MsLog("city window");
		}
		else
		{
			MsLog("no city");
		}
		s_usWait = 60;
		s_usStep = 11;
		break;
	}
	case 11:
		UsDump("city");
		s_usWait = 10;
		s_usStep = 12;
		break;
	case 12:
		CityWindow::Hide();
		s_usWait = 10;
		s_usStep = 13;
		break;
	case 13:
		MessageBoxDialog::Query(k_SHOTS_MESSAGE, "UiShotsMessage");
		s_usWait = 30;
		s_usStep = 14;
		break;
	case 14:
		UsDump("message");
		s_usWait = 10;
		s_usStep = 15;
		break;
	case 15:
		MsLog("done");
		if (s_msLog) fclose(s_msLog);
		s_msLog = NULL;
		gDone = TRUE;
		s_usStep = 16;
		break;
	default:
		break;
	}
}

//----------------------------------------------------------------------------
// menushots (with framedump:<prefix>): frame dumps of the start screen, for
// testing interface text (doc/HIGHRES.md). Without a game loaded it waits
// for the main menu to settle, dumps it, opens a message box over it, dumps
// again and quits. Results go to <prefix>log.txt.
//----------------------------------------------------------------------------
namespace
{
	sint32 s_mnStep = 0;
	sint32 s_mnWait = 0;
}

void menushots_Frame()
{
	if (!g_menuShots || !g_frameDumpPrefix[0] || !g_c3ui) return;
	if (g_civApp && g_civApp->IsGameLoaded()) return;

	if (s_mnWait > 0)
	{
		--s_mnWait;
		return;
	}

	switch (s_mnStep)
	{
	case 0:
	{
		char path[_MAX_PATH];
		snprintf(path, sizeof(path), "%slog.txt", g_frameDumpPrefix);
		s_msLog = fopen(path, "w");
		MsLog("menushots");
		s_mnWait = 90;
		s_mnStep = 1;
		break;
	}
	case 1:
		UsDump("menu");
		s_mnWait = 10;
		s_mnStep = 2;
		break;
	case 2:
		MessageBoxDialog::Query(k_SHOTS_MESSAGE, "MenuShotsMessage");
		s_mnWait = 30;
		s_mnStep = 3;
		break;
	case 3:
		UsDump("menu_message");
		s_mnWait = 10;
		s_mnStep = 4;
		break;
	case 4:
		MsLog("done");
		if (s_msLog) fclose(s_msLog);
		s_msLog = NULL;
		gDone = TRUE;
		s_mnStep = 5;
		break;
	default:
		break;
	}
}


//----------------------------------------------------------------------------
// setupshots (with framedump:<prefix>): frame dumps of the single player new
// game screens, for checking their layout without a visible window. From the
// main menu it opens the new game screen and dumps it, then opens each of its
// popups in turn (empire, players, difficulty, map type, map size, world
// shape, map, rules), dumps it and closes it again with its own close action
// (which keeps the profile's values), then quits. Results go to
// <prefix>log.txt.
//----------------------------------------------------------------------------
namespace
{
	sint32 s_ssStep = 0;
	sint32 s_ssWait = 0;

	struct SetupShot
	{
		char const * name;
		void      (* open)();
		sint32    (* close)(uint32 action);
	};

	// Each popup is opened by its own button's action on the new game
	// screen, as a click would.
	uint32 const k_SS_EXECUTE = AUI_BUTTON_ACTION_EXECUTE;
	void SsOpenTribe()        { spnewgamescreen_tribePress(NULL, k_SS_EXECUTE, 0, nullptr); }
	void SsOpenPlayers()      { spnewgamescreen_playersPress(NULL, k_SS_EXECUTE, 0, nullptr); }
	void SsOpenDiff()         { spnewgamescreen_difficultyPress(NULL, k_SS_EXECUTE, 0, nullptr); }
	void SsOpenMapType()      { spnewgamescreen_mapTypePress(NULL, k_SS_EXECUTE, 0, nullptr); }
	void SsOpenMapSize()      { spnewgamescreen_mapSizePress(NULL, k_SS_EXECUTE, 0, nullptr); }
	void SsOpenMapShape()     { spnewgamescreen_worldShapePress(NULL, k_SS_EXECUTE, 0, nullptr); }
	void SsOpenMap()          { spnewgamescreen_mapPress(NULL, k_SS_EXECUTE, 0, nullptr); }
	void SsOpenRules()        { spnewgamescreen_rulesPress(NULL, k_SS_EXECUTE, 0, nullptr); }
	sint32 SsCloseTribe(uint32 action) { return spnewgametribescreen_removeMyWindow(action); }

	// The Players screen with the second row's Empire list open.
	void SsOpenPlayersList()
	{
		SsOpenPlayers();
		aui_DropDown * list = static_cast<aui_DropDown *>(aui_Ldl::GetObject("SPNewGamePlayersScreen.Row2Empire"));
		if (list) list->ShowListBoxWindow(TRUE);
		else MsLog("  no Row2Empire");
	}
	sint32 SsClosePlayersList(uint32 action)
	{
		aui_DropDown * list = static_cast<aui_DropDown *>(aui_Ldl::GetObject("SPNewGamePlayersScreen.Row2Empire"));
		if (list) list->ShowListBoxWindow(FALSE);
		return spnewgameplayersscreen_removeMyWindow(action);
	}
	// The new game screen's World Shape list opened.
	void SsOpenShapeList()
	{
		aui_DropDown * list = static_cast<aui_DropDown *>(aui_Ldl::GetObject("SPNewGameWindow.WorldShapeList"));
		if (list) list->ShowListBoxWindow(TRUE);
		else MsLog("  no WorldShapeList");
	}
	sint32 SsCloseShapeList(uint32 action)
	{
		aui_DropDown * list = static_cast<aui_DropDown *>(aui_Ldl::GetObject("SPNewGameWindow.WorldShapeList"));
		if (list) list->ShowListBoxWindow(FALSE);
		return 1;
	}
	// The Players screen's second page (its > button pressed).
	void SsOpenPlayersPage2()
	{
		SsOpenPlayers();
		aui_Control * next = static_cast<aui_Control *>(aui_Ldl::GetObject("SPNewGamePlayersScreen.NextButton"));
		if (next && next->GetActionFunc())
			next->GetActionFunc()(next, AUI_BUTTON_ACTION_EXECUTE, 0, next->GetCookie());
		else MsLog("  no NextButton");
	}

	SetupShot const s_setupShots[] =
	{
		{ "setup_shape_list", SsOpenShapeList, SsCloseShapeList },
		{ "setup_empire",   SsOpenTribe,    SsCloseTribe },
		{ "setup_players",  SsOpenPlayers,  spnewgameplayersscreen_removeMyWindow },
		{ "setup_players_list",  SsOpenPlayersList,  SsClosePlayersList },
		{ "setup_players_page2", SsOpenPlayersPage2, spnewgameplayersscreen_removeMyWindow },
		{ "setup_diff",     SsOpenDiff,     spnewgamediffscreen_removeMyWindow },
		{ "setup_maptype",  SsOpenMapType,  spnewgamerandomcustomscreen_removeMyWindow },
		{ "setup_mapsize",  SsOpenMapSize,  spnewgamemapsizescreen_removeMyWindow },
		{ "setup_mapshape", SsOpenMapShape, spnewgamemapshapescreen_removeMyWindow },
		{ "setup_map",      SsOpenMap,      custommapscreen_removeMyWindow },
		{ "setup_rules",    SsOpenRules,    spnewgamerulesscreen_removeMyWindow },
	};
	sint32 const s_numSetupShots = sizeof(s_setupShots) / sizeof(s_setupShots[0]);
}

void setupshots_Frame()
{
	if (!g_setupShots || !g_frameDumpPrefix[0] || !g_c3ui) return;
	if (g_civApp && g_civApp->IsGameLoaded()) return;

	if (s_ssWait > 0)
	{
		--s_ssWait;
		return;
	}

	// Step 0: log; 1: open the new game screen; 2: dump it; then three steps
	// per popup (open, dump, close); last: quit.
	if (s_ssStep == 0)
	{
		char path[_MAX_PATH];
		snprintf(path, sizeof(path), "%slog.txt", g_frameDumpPrefix);
		s_msLog = fopen(path, "w");
		MsLog("setupshots");
		s_ssWait = 90;
		s_ssStep = 1;
		return;
	}
	if (s_ssStep == 1)
	{
		initialplayscreen_removeMyWindow(AUI_BUTTON_ACTION_EXECUTE);
		spnewgamescreen_displayMyWindow();
		s_ssWait = 30;
		s_ssStep = 2;
		return;
	}
	if (s_ssStep == 2)
	{
		// The layout: every window and its controls, with their places.
		for (size_t w = 0; w < g_c3ui->NumChildren(); ++w)
		{
			aui_Region * win = g_c3ui->GetChildByIndex(w);
			MsLog("window %u: %s at %d,%d size %dx%d%s", (unsigned) w, typeid(*win).name(),
			      win->X(), win->Y(), win->Width(), win->Height(), win->IsHidden() ? " hidden" : "");
			for (size_t c = 0; c < win->NumChildren(); ++c)
			{
				aui_Region *   ctl  = win->GetChildByIndex(c);
				aui_TextBase * text = dynamic_cast<aui_TextBase *>(ctl);
				MsLog("  %s at %d,%d size %dx%d%s %s", typeid(*ctl).name(),
				      ctl->X(), ctl->Y(), ctl->Width(), ctl->Height(), ctl->IsHidden() ? " hidden" : "",
				      (text && text->GetText()) ? text->GetText() : "");
			}
		}
		UsDump("setup_newgame");
		s_ssWait = 10;
		s_ssStep = 3;
		return;
	}

	sint32 const shot  = (s_ssStep - 3) / 3;
	sint32 const phase = (s_ssStep - 3) % 3;
	if (shot < s_numSetupShots)
	{
		SetupShot const & s = s_setupShots[shot];
		switch (phase)
		{
		case 0:
			MsLog("open %s", s.name);
			s.open();
			s_ssWait = 30;
			break;
		case 1:
			UsDump(s.name);
			s_ssWait = 10;
			break;
		default:
			s.close(AUI_BUTTON_ACTION_EXECUTE);
			s_ssWait = 10;
			break;
		}
		++s_ssStep;
		return;
	}

	if (shot == s_numSetupShots && phase == 0)
	{
		MsLog("done");
		if (s_msLog) fclose(s_msLog);
		s_msLog = NULL;
		gDone = TRUE;
		++s_ssStep;
	}
}

//----------------------------------------------------------------------------
// optionsshots (with framedump:<prefix>): opens the Options screen from the
// main menu as its button would, opens each of its screens with that
// screen's own button and closes it again, closes Options, and does all of
// it k_OS_CYCLES times, logging each step (flushed) to <prefix>log.txt so
// that a crash shows the last step. Frame dumps in the first cycle only.
//----------------------------------------------------------------------------
namespace
{
	sint32 const k_OS_CYCLES = 8;
	sint32 s_osStep  = 0;
	sint32 s_osWait  = 0;
	sint32 s_osCycle = 0;

	// With optionsshots:click a button is clicked through SDL mouse events
	// at its centre (as a player's click goes through the mouse code);
	// else its action is called directly.
	void OsClickAt(sint32 x, sint32 y);

	void OsClick(aui_Region * control)
	{
		sint32 x = control->Width() / 2;
		sint32 y = control->Height() / 2;
		for (aui_Region * r = control; r && r != g_c3ui; r = r->GetParent())
		{
			x += r->X();
			y += r->Y();
		}
		OsClickAt(x, y);
	}

	void OsClickAt(sint32 x, sint32 y)
	{
		MsLog("    click at %d,%d", x, y);

		SDL_Event event;
		memset(&event, 0, sizeof(event));
		event.type = SDL_MOUSEMOTION;
		event.motion.x = x;
		event.motion.y = y;
		SDL_PushEvent(&event);

		memset(&event, 0, sizeof(event));
		event.type = SDL_MOUSEBUTTONDOWN;
		event.button.button = SDL_BUTTON_LEFT;
		event.button.state  = SDL_PRESSED;
		event.button.clicks = 1;
		event.button.x = x;
		event.button.y = y;
		SDL_PushEvent(&event);

		event.type = SDL_MOUSEBUTTONUP;
		event.button.state = SDL_RELEASED;
		SDL_PushEvent(&event);
	}

	void OsPress(char const * button)
	{
		aui_Control * control = static_cast<aui_Control *>(aui_Ldl::GetObject(button));
		if (control && s_optionsShotsClick)
			OsClick(control);
		else if (control && control->GetActionFunc())
			control->GetActionFunc()(control, AUI_BUTTON_ACTION_EXECUTE, 0, control->GetCookie());
		else
			MsLog("  no %s", button);
	}
	void OsCloseKeys()     { close_KeyMappingScreen(); }
	void OsCloseLanguage() { close_LanguageScreen(); }
	void OsCloseGraphics() { graphicsscreen_removeMyWindow(AUI_BUTTON_ACTION_EXECUTE); }
	void OsCloseSound()    { soundscreen_removeMyWindow(AUI_BUTTON_ACTION_EXECUTE); }
	void OsCloseMusic()    { musicscreen_removeMyWindow(AUI_BUTTON_ACTION_EXECUTE); }
	void OsCloseGameplay() { gameplayoptions_removeMyWindow(AUI_BUTTON_ACTION_EXECUTE); }

	struct OptionsShot
	{
		char const * name;
		char const * button;
		void      (* close)();
	};
	OptionsShot const s_optionsShots[] =
	{
		{ "options_graphics", "OptionsWindow.GraphicsButton", OsCloseGraphics },
		{ "options_sound",    "OptionsWindow.SoundButton",    OsCloseSound },
		{ "options_music",    "OptionsWindow.MusicButton",    OsCloseMusic },
		{ "options_gameplay", "OptionsWindow.GamePlayButton", OsCloseGameplay },
		{ "options_keys",     "OptionsWindow.KeyboardButton", OsCloseKeys },
		{ "options_language", "OptionsWindow.LanguageButton", OsCloseLanguage },
	};
	sint32 const s_numOptionsShots = sizeof(s_optionsShots) / sizeof(s_optionsShots[0]);
}

void optionsshots_Frame()
{
	if (!g_optionsShots || !g_frameDumpPrefix[0] || !g_c3ui) return;
	if (g_civApp && g_civApp->IsGameLoaded()) return;

	if (s_osWait > 0)
	{
		--s_osWait;
		return;
	}

	// Step 0: log and wait for the main menu; then per cycle: open Options,
	// three steps per screen (open, dump, close), close Options.
	if (s_osStep == 0)
	{
		char path[_MAX_PATH];
		snprintf(path, sizeof(path), "%slog.txt", g_frameDumpPrefix);
		s_msLog = fopen(path, "w");
		MsLog("optionsshots");
		s_osWait = 90;
		s_osStep = 1;
		return;
	}

	sint32 const perCycle = 2 + 3 * s_numOptionsShots;
	sint32 const inCycle  = s_osStep - 1;
	bool const   dumps    = (s_osCycle == 0);

	if (inCycle == 0)
	{
		MsLog("cycle %d: open options", s_osCycle + 1);
		OsPress("InitPlayWindow.OptionsButton");
		if (!s_optionsShotsClick && (!g_optionsWindow || !g_c3ui->GetWindow(g_optionsWindow->Id())))
		{
			MsLog("  options button did not open it: opening it directly");
			optionsscreen_displayMyWindow(0);
		}
		s_osWait = 20;
	}
	else if (inCycle <= 3 * s_numOptionsShots)
	{
		OptionsShot const & shot = s_optionsShots[(inCycle - 1) / 3];
		switch ((inCycle - 1) % 3)
		{
		case 0:
			if (inCycle == 1)
			{
				bool const open = g_optionsWindow && g_c3ui->GetWindow(g_optionsWindow->Id());
				MsLog("  options %s", open ? "open" : "NOT OPEN");
				if (dumps) UsDump("options");
			}
			MsLog("  open %s", shot.name);
			OsPress(shot.button);
			s_osWait = 20;
			break;
		case 1:
			if (dumps) UsDump(shot.name);
			s_osWait = 5;
			break;
		default:
			MsLog("  close %s", shot.name);
			shot.close();
			s_osWait = 10;
			break;
		}
	}
	else
	{
		MsLog("  close options");
		optionsscreen_removeMyWindow(AUI_BUTTON_ACTION_EXECUTE);
		s_osWait = 20;
		if (++s_osCycle == k_OS_CYCLES)
		{
			MsLog("done");
			if (s_msLog) fclose(s_msLog);
			s_msLog = NULL;
			gDone = TRUE;
			s_osStep = -1000000;
			return;
		}
		s_osStep = 0;  // next cycle (step 1 below)
	}
	++s_osStep;
}

//----------------------------------------------------------------------------
// menubarshots (with framedump:<prefix>, a loaded game): clicks the buttons
// of the top menu bar through SDL mouse events - a button twice, a button
// and then the map, one button and then another - and after each click
// logs which menus are open and which buttons look pressed, against what
// should be open. Frame dumps after each check of the first round; three
// rounds; "result: N of M checks passed" at the end of <prefix>log.txt.
//----------------------------------------------------------------------------
namespace
{
	char const * const s_mbButtons[] =
	{
		"CivActivator", "CityActivator", "UnitsActivator",
		"DiplomacyActivator", "StatsActivator", "OptionsActivator",
	};
	sint32 const s_mbNumButtons = sizeof(s_mbButtons) / sizeof(s_mbButtons[0]);

	struct MenuBarStep
	{
		char const * click;    // a button, or NULL for the middle of the map
		char const * expect;   // the button whose menu should then be open, or NULL
	};
	MenuBarStep const s_mbSteps[] =
	{
		{ "CivActivator",       "CivActivator" },
		{ "CivActivator",       NULL },               // second click closes
		{ "CityActivator",      "CityActivator" },
		{ NULL,                 NULL },               // a click on the map closes
		{ "UnitsActivator",     "UnitsActivator" },
		{ "DiplomacyActivator", "DiplomacyActivator" }, // another button switches
		{ "DiplomacyActivator", NULL },
		{ "StatsActivator",     "StatsActivator" },
		{ NULL,                 NULL },
		{ "OptionsActivator",   "OptionsActivator" },
		{ "OptionsActivator",   NULL },
	};
	sint32 const s_mbNumSteps = sizeof(s_mbSteps) / sizeof(s_mbSteps[0]);
	sint32 const k_MB_ROUNDS  = 3;

	sint32 s_mbStep   = 0;
	sint32 s_mbWait   = 0;
	sint32 s_mbChecks = 0;
	sint32 s_mbPassed = 0;

	ctp2_MenuBar * MbBar() { return static_cast<ctp2_MenuBar *>(aui_Ldl::GetObject("MainMenu")); }

	// Logs the menu bar's state and whether it is what the step expects.
	void MbCheck(sint32 round, MenuBarStep const & step, bool dump)
	{
		ctp2_MenuBar * bar = MbBar();
		char  state[512] = "";
		bool  ok         = (bar != NULL);
		for (sint32 b = 0; bar && b < s_mbNumButtons; ++b)
		{
			ctp2_Menu * menu = bar->GetMenu("MainMenu", s_mbButtons[b]);
			char path[128];
			snprintf(path, sizeof(path), "MainMenu.%s", s_mbButtons[b]);
			aui_Control * button = static_cast<aui_Control *>(aui_Ldl::GetObject(path));
			bool const open    = menu && menu->IsOpen();
			bool const pressed = button && (button->IsDown() || button->IsActive());
			bool const wanted  = step.expect && strcmp(step.expect, s_mbButtons[b]) == 0;
			if (open || pressed)
			{
				size_t const n = strlen(state);
				snprintf(state + n, sizeof(state) - n, " %s%s%s", s_mbButtons[b],
				         open ? " open" : "", pressed ? " pressed" : "");
			}
			// The expected menu open, every other closed; no button pressed
			// whose menu is closed.
			if (open != wanted || (pressed && !open)) ok = false;
		}
		++s_mbChecks;
		if (ok) ++s_mbPassed;
		MsLog("  round %d, after clicking %s: expected %s; state:%s -> %s", round,
		      step.click ? step.click : "the map", step.expect ? step.expect : "no menu",
		      state[0] ? state : " nothing open", ok ? "ok" : "WRONG");
		if (dump)
		{
			char name[64];
			snprintf(name, sizeof(name), "menubar_%02d", (int) (((s_mbStep - 1) / 2) % s_mbNumSteps + 1));
			UsDump(name);
		}
	}
}

void menubarshots_Frame()
{
	if (!g_menuBarShots || !g_frameDumpPrefix[0] || !g_c3ui) return;
	if (!g_civApp || !g_civApp->IsGameLoaded() || !g_tiledMap || !g_selected_item) return;

	if (s_mbWait > 0)
	{
		--s_mbWait;
		return;
	}

	// Step 0: log and let the game settle; then two frames per click (click,
	// check) for each step of each round; then the result and quit.
	if (s_mbStep == 0)
	{
		char path[_MAX_PATH];
		snprintf(path, sizeof(path), "%slog.txt", g_frameDumpPrefix);
		s_msLog = fopen(path, "w");
		MsLog("menubarshots: menu bar %s", MbBar() ? "found" : "NOT FOUND");
		s_mbWait = 90;
		s_mbStep = 1;
		return;
	}

	sint32 const index = (s_mbStep - 1) / 2;
	if (index < s_mbNumSteps * k_MB_ROUNDS)
	{
		MenuBarStep const & step = s_mbSteps[index % s_mbNumSteps];
		sint32 const round = index / s_mbNumSteps + 1;
		if ((s_mbStep - 1) % 2 == 0)
		{
			if (step.click)
			{
				char path[128];
				snprintf(path, sizeof(path), "MainMenu.%s", step.click);
				aui_Region * button = static_cast<aui_Region *>(aui_Ldl::GetObject(path));
				if (button) OsClick(button);
				else MsLog("  no %s", path);
			}
			else
			{
				OsClickAt(g_ScreenWidth / 2, g_ScreenHeight / 2);
			}
			s_mbWait = 15;
		}
		else
		{
			MbCheck(round, step, round == 1);
			s_mbWait = 5;
		}
		++s_mbStep;
		return;
	}

	MsLog("result: %d of %d checks passed", s_mbPassed, s_mbChecks);
	MsLog("done");
	if (s_msLog) fclose(s_msLog);
	s_msLog = NULL;
	gDone = TRUE;
	g_menuBarShots = false;
}

namespace
{
	void RoundShotStep(uint32 now)
	{
		switch (s_rsStep)
		{
		case 1:
			Log("roundshots: round %d (rel %d) frame as drawn", CurrentRound(), s_roundsEnded);
			if (g_c3ui) g_c3ui->RequestFrameDump();
			s_rsStep = 2;
			s_rsAt   = now + 200;
			break;
		case 2:
			g_tiledMap->Refresh();
			g_tiledMap->InvalidateMap();
			s_rsStep = 3;
			s_rsAt   = now + 400;
			break;
		case 3:
			Log("roundshots: round %d (rel %d) frame after Refresh", CurrentRound(), s_roundsEnded);
			if (g_c3ui) g_c3ui->RequestFrameDump();
			s_rsStep    = 0;
			s_holdUntil = now + 200;
			break;
		default:
			s_rsStep = 0;
			break;
		}
	}
}

void aibench_Frame()
{
	mapshots_Frame();
	uishots_Frame();
	menushots_Frame();
	setupshots_Frame();
	optionsshots_Frame();
	menubarshots_Frame();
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

			if (s_testFile[0] && !LoadTestScript())
			{
				Finish("test script not loaded");
				return;
			}

			StartAutoplay();

			if (s_testFile[0])
			{
				Log("running TestSetup");
				if (!CallTestFunction("TestSetup", -1))
				{
					TestError("the test script has no function TestSetup()");
				}
				if (s_testFinished || s_testErrors > 0)
				{
					Finish(s_testFinished ? "test finished" : "test error");
					return;
				}
			}
		}
	}

	if (s_testFinished)
	{
		// TestFinish() was called from an event handler of the script
		Finish("test finished");
		return;
	}

	uint32 const now = GetTickCount();

	// aibenchdelay: the round's events wait until the hold is over; the
	// director keeps animating meanwhile.
	if (s_rsStep != 0 && static_cast<sint32>(now - s_rsAt) >= 0)
	{
		RoundShotStep(now);
	}

	if (s_holding && s_rsStep == 0 && static_cast<sint32>(now - s_holdUntil) >= 0)
	{
		s_holding = false;
		g_gevManager->Resume();
	}

	if (!s_watch && !s_holding)
	{
		// Fast forward: let the game logic run without waiting for the
		// director's animations or the next frame, but keep the window
		// responsive.
		for (int i = 0; i < 10000 && !s_finished && !s_testFinished && GetTickCount() - now < 250; ++i)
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

	if (s_holding)
	{
		// aibenchdelay: the game is held on purpose; not a stall.
		s_lastProgress = now;
		s_idleSince    = 0;
		return;
	}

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
		if (g_player[player] && !g_player[player]->IsRobot()
		    && (s_endedPlayer != player || s_endedRound != round))
		{
			Kick(0);
			s_lastProgress = now;
		}
		else if (s_aiKicks == 0 && s_forcedEnds == 0 && round == s_startRound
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

		if (g_gevManager->NeedUserInput() && g_player[player] && !g_player[player]->IsRobot())
		{
			// A human player of a scenario test: nobody will answer
			++s_inputUnblocks;
			Log("events wait for user input (human player %d, round %d) - continuing", player, round);
			g_gevManager->GotUserInput();
			s_lastProgress = now;
		}
		else if (now - s_lastProgress > k_HARD_STALL_MS)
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

	if (s_turnDelayMs > 0 && !s_holding && g_gevManager)
	{
		s_holding   = true;
		s_holdUntil = now + s_turnDelayMs;
		g_gevManager->Pause();
	}

	if (s_roundShots > 0 && g_frameDumpPrefix[0] && !s_holding && g_gevManager && g_tiledMap && g_radarMap
	    && ((s_roundsEnded + 1) % s_roundShots) == 0)
	{
		// Hold the round while the frames are drawn and dumped.
		s_holding   = true;
		s_holdUntil = now;
		g_gevManager->Pause();
		if (!s_rsCentred)
		{
			// The view stays where it is from now on, so that the game's
			// own redraws (vision changes, units) are what is compared.
			MapPoint centre;
			Player * player = g_player[g_selected_item->GetVisiblePlayer()];
			if (player && player->m_all_cities && player->m_all_cities->Num() > 0)
				player->m_all_cities->Access(0).GetPos(centre);
			else if (player && player->m_all_units && player->m_all_units->Num() > 0)
				player->m_all_units->Access(0).GetPos(centre);
			g_radarMap->CenterMap(centre);
			g_tiledMap->Refresh();
			g_tiledMap->InvalidateMap();
			s_rsCentred = true;
			Log("roundshots: view centred on %d,%d", centre.x, centre.y);
		}
		s_rsStep = 1;
		s_rsAt   = now + 400;
	}

	sint32 const    round   = CurrentRound();
	// Rounds ended since the start: counted, not taken from CurrentRound().
	// In a loaded game the players after the former human one count one
	// round more; when such a player is out of the game, or one dies in
	// its own turn, CurrentRound() stays the same for a round and TestTurn
	// came twice with the same number.
	sint32 const    rel     = ++s_roundsEnded;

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

			if (alive)
			{
				sint32 advances = 0;
				for (sint32 a = 0; a < player->m_advances->GetNum(); ++a)
				{
					if (player->m_advances->HasAdvance(a)) ++advances;
				}

				// Diplomacy: alliances, military pacts and wars with living
				// players, and the power diplomacy sees (GetDiplomaticPower).
				sint32 alliances = 0;
				sint32 pacts     = 0;
				sint32 wars      = 0;
				sint32 bestRegard = 0;   // highest effective regard for a met player
				sint32 peace      = 0;
				sint32 embassies  = 0;   // with living players
				for (sint32 j = 1; j < k_MAX_PLAYERS; ++j)
				{
					if (j == i || !g_player[j] || g_player[j]->IsDead()) continue;
					if (player->HasContactWith(j))
					{
						bestRegard = std::max<sint32>(bestRegard, Diplomat::GetDiplomat(i).GetEffectiveRegard(j));
					}
					if (AgreementMatrix::s_agreements.HasAgreement(i, j, PROPOSAL_TREATY_ALLIANCE))      ++alliances;
					if (AgreementMatrix::s_agreements.HasAgreement(i, j, PROPOSAL_TREATY_MILITARY_PACT)) ++pacts;
					if (AgreementMatrix::s_agreements.HasAgreement(i, j, PROPOSAL_TREATY_DECLARE_WAR))   ++wars;
					if (AgreementMatrix::s_agreements.HasAgreement(i, j, PROPOSAL_TREATY_PEACE))         ++peace;
					if (player->HasEmbassyWith(j))                                                     ++embassies;
				}

				fprintf(s_csv, "%d,%d,%d,%s,1,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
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
				        alliances, pacts, wars,
				        static_cast<sint32>(player->GetDiplomaticPower()),
				        // the runaway leader it fears, 0 if none
				        std::max<sint32>(0, Diplomat::GetDiplomat(i).GetPowerLeader()),
				        bestRegard, peace, embassies,
				        WonderCount(player));
			}
			else
			{
				sint32 const score = (player && player->m_score) ? player->m_score->GetTotalScore() : 0;
				fprintf(s_csv, "%d,%d,%d,%s,0,%d,0,0,0,0,0,0,%d,0,0,%u,0,0,0,0,0,0,0,0,0\n",
				        round, rel, i, name, score, s_unitsLost[i], turnMs);
			}
		}
		fflush(s_csv);
	}

	if (s_testFile[0])
	{
		Log("new round %d (%d played) after player %d's turn", round, rel, s_lastPlayer);
	}

	// Every 25 rounds: each player's best production city - its build list
	// sequence, what it builds, and whether it could build a wonder (to see
	// why the AI builds wonders late).
	if (rel > 0 && rel % 25 == 0)
	{
		for (sint32 i = 1; i < k_MAX_PLAYERS; ++i)
		{
			Player * player = g_player[i];
			if (!player || player->IsDead() || !player->m_all_cities || player->m_all_cities->Num() == 0) continue;

			CityData * best = NULL;
			for (sint32 c = 0; c < player->m_all_cities->Num(); ++c)
			{
				CityData * cd = player->m_all_cities->Access(c).GetData()->GetCityData();
				if (!best || cd->GetNetCityProduction() > best->GetNetCityProduction()) best = cd;
			}
			sint32 wondersPossible = 0;
			for (sint32 w = 0; w < g_theWonderDB->NumRecords(); ++w)
			{
				if (best->CanBuildWonder(w)) ++wondersPossible;
			}
			sint32 const seq = best->GetBuildListSequenceIndex();
			BuildNode const * head = best->GetBuildQueue()->GetHead();
			Log("bestcity p%d %s: size %d, shields %d, sequence %s, building %s %d, wonders it can build %d, cities %d",
			    i, best->GetName(), best->PopCount(), best->GetNetCityProduction(),
			    seq >= 0 ? g_theBuildListSequenceDB->Get(seq)->GetIDText() : "-",
			    head ? (head->m_category == k_GAME_OBJ_TYPE_WONDER ? "wonder" :
			            head->m_category == k_GAME_OBJ_TYPE_UNIT ? "unit" :
			            head->m_category == k_GAME_OBJ_TYPE_IMPROVEMENT ? "building" : "other") : "nothing",
			    head ? head->m_type : -1, wondersPossible, player->m_all_cities->Num());
		}
	}

	// Every 25 rounds: proposals by type so far, considered / sent / agreed.
	if (rel > 0 && rel % 25 == 0)
	{
		for (sint32 t = PROPOSAL_NONE + 1; t < PROPOSAL_MAX; ++t)
		{
			sint32 const * stat = Diplomat::s_proposalStats[t];
			if (stat[Diplomat::STAT_CONSIDERED] || stat[Diplomat::STAT_SENT] || stat[Diplomat::STAT_AGREED])
			{
				Log("proposals %s: considered %d sent %d agreed %d", s_proposalNames[t].c_str(),
				    stat[Diplomat::STAT_CONSIDERED], stat[Diplomat::STAT_SENT], stat[Diplomat::STAT_AGREED]);
			}
		}
	}

	// Every 25 rounds: cities captured and razed so far.
	if (rel > 0 && rel % 25 == 0)
	{
		sint32 captured = 0;
		sint32 razed    = 0;
		for (sint32 i = 0; i < k_MAX_PLAYERS; ++i)
		{
			captured += s_captured[i];
			razed    += s_razed[i];
		}
		Log("cities captured %d, razed %d", captured, razed);
	}

	// Every 25 rounds: how AIs answered peace offers so far.
	if (rel > 0 && rel % 25 == 0)
	{
		sint32 const * a = Diplomat::s_peaceAnswers;
		Log("peace answers: no priority %d, low regard %d, hot attack %d, cold attack %d, low trust %d, "
		    "wants war %d, incursion %d, accept %d, accept outmatched %d",
		    a[Diplomat::PEACE_NO_PRIORITY], a[Diplomat::PEACE_LOW_REGARD], a[Diplomat::PEACE_HOT_ATTACK],
		    a[Diplomat::PEACE_COLD_ATTACK], a[Diplomat::PEACE_LOW_TRUST], a[Diplomat::PEACE_DESIRE_WAR],
		    a[Diplomat::PEACE_INCURSION], a[Diplomat::PEACE_ACCEPT], a[Diplomat::PEACE_ACCEPT_OUTMATCHED]);
	}

	// Every 25 rounds: how each player regards the others it has met, by
	// kind of regard event (aibench log), to see what drives AI diplomacy.
	if (rel > 0 && rel % 25 == 0)
	{
		for (sint32 i = 1; i < k_MAX_PLAYERS; ++i)
		{
			if (!g_player[i] || g_player[i]->IsDead()) continue;
			Diplomat & diplomat = Diplomat::GetDiplomat(i);
			for (sint32 j = 1; j < k_MAX_PLAYERS; ++j)
			{
				if (j == i || !g_player[j] || g_player[j]->IsDead() || !g_player[i]->HasContactWith(j)) continue;
				Log("regard %d->%d: effective %d trust %d base %d | power %d safety %d diplomacy %d gold %d knowledge %d production %d",
				    i, j, diplomat.GetEffectiveRegard(j), diplomat.GetTrust(j), diplomat.GetBaseRegard(j),
				    diplomat.GetPublicRegard(j, REGARD_EVENT_MILITARY_POWER),
				    diplomat.GetPublicRegard(j, REGARD_EVENT_MILITARY_SAFETY),
				    diplomat.GetPublicRegard(j, REGARD_EVENT_DIPLOMACY),
				    diplomat.GetPublicRegard(j, REGARD_EVENT_GOLD),
				    diplomat.GetPublicRegard(j, REGARD_EVENT_KNOWLEDGE),
				    diplomat.GetPublicRegard(j, REGARD_EVENT_PRODUCTION));
			}
		}
	}
	else if (rel % 10 == 0)
	{
		Log("round %d (%d played), last round %u ms", round, rel, turnMs);
	}

	if (s_testFile[0])
	{
		s_testRound = rel;
		CallTestFunction("TestTurn", rel);
		if (s_testFinished)
		{
			Finish("test finished");
			return;
		}
		if (rel >= s_turns)
		{
			char text[128];
			snprintf(text, sizeof(text), "the test did not call TestFinish() within %d rounds", s_turns);
			TestError(text);
		}
	}

	if (rel >= s_turns)
	{
		Finish("turns played");
	}
}

int aibench_ExitCode()
{
	return s_exitCode;
}

bool scentest_IsEnabled()
{
	return s_testFile[0] != '\0';
}

void scentest_Log(char const * text)
{
	if (scentest_IsEnabled())
	{
		TestLine("LOG", text);
	}
}

bool scentest_Check(bool condition, char const * text)
{
	if (scentest_IsEnabled())
	{
		if (condition)
		{
			++s_testPassed;
		}
		else
		{
			++s_testFailed;
		}
		TestLine(condition ? "PASS" : "FAIL", text);
	}
	return condition;
}

void scentest_Finish()
{
	if (!scentest_IsEnabled() || s_testFinished) return;

	s_testFinished = true;
	Log("TestFinish called");
	// Ends the game at the next frame or round, outside the SLIC call
	// (TestSetup and TestTurn are checked right after the call).
}

bool scentest_SlicError(char const * text)
{
	if (!scentest_IsEnabled()) return false;

	TestError(text);
	return true;
}

void scentest_Message(char const * name, sint32 player)
{
	if (scentest_IsEnabled() && name)
	{
		char key[256];
		snprintf(key, sizeof(key), "%d %s", player, name);
		++s_testMessages[key];
	}
}

sint32 scentest_MessageCount(char const * name, sint32 player)
{
	char key[256];
	snprintf(key, sizeof(key), "%d %s", player, name ? name : "");
	std::map<std::string, sint32>::const_iterator i = s_testMessages.find(key);
	return (i == s_testMessages.end()) ? 0 : i->second;
}
