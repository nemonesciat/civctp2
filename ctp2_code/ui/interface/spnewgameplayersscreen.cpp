//----------------------------------------------------------------------------
//
// Project      : Call To Power 2
// File type    : C++ source
// Description  : Handling single player game start options.
// Id           : $Id$
//
//----------------------------------------------------------------------------
//
// Disclaimer
//
// THIS FILE IS NOT GENERATED OR SUPPORTED BY ACTIVISION.
//
// This material has been developed at apolyton.net by the Apolyton CtP2
// Source Code Project. Contact the authors at ctp2source@apolyton.net.
//
//----------------------------------------------------------------------------
//
// Compiler flags
//
// - None
//
//----------------------------------------------------------------------------
//
// Modifications from the original Activision code:
//
// - Redisign of the single player new game players screen by Martin Gühmann.
//   Instead of buttons to determine the number of players in a new game
//   this screen now allows the player to specify the player index he wants
//   to use determines the player color, he can also specify how many civs
//   should be in the game at the start and how many civs in the game should
//   be maximal in the game. The maximum number of players in one game is
//   currently 32 and is hard encoded somewhere else.
// - Initialized local variables. (Sep 9th 2005 Martin Gühmann)
// - One row per empire: the empire, the AI personality and the difficulty
//   of every AI player can be chosen (stored in the profile as AIEmpires,
//   AIPersonalities and AIDifficulties, used by gameinit.cpp). The maximum
//   number of empires is shown as the number of empires (0: as many as at
//   the start) instead
//   of the profile value minus one, which turned an untouched 0 into 1 (no
//   new empires from civil wars) when the screen was closed. (Dec 2026)
//
//----------------------------------------------------------------------------

#include "c3.h"
#include "spnewgameplayersscreen.h"

#include <algorithm>                    // std::sort
#include <vector>

#include "aui_ldl.h"
#include "aui_uniqueid.h"
#include "c3_popupwindow.h"
#include "c3_static.h"
#include "c3ui.h"
#include "CivilisationRecord.h"         // g_theCivilisationDB
#include "DifficultyRecord.h"          // g_theDifficultyDB
#include "GameSettings.h"              // EMPIRE_TRAITS_...
#include "colorset.h"                   // g_colorSet
#include "ctp2_button.h"
#include "ctp2_dropdown.h"
#include "ctp2_listitem.h"
#include "ctp2_spinner.h"
#include "ctp2_Static.h"
#include "keypress.h"
#include "PersonalityRecord.h"          // g_thePersonalityDB
#include "profileDB.h"                  // g_theProfileDB
#include "spnewgamewindow.h"
#include "StrDB.h"                      // g_theStringDB

extern C3UI         *g_c3ui;

namespace
{

sint32 const        k_ROWS                = 10;   // rows on one page

c3_PopupWindow *    s_spNewGamePlayersScreen = NULL;

ctp2_Spinner *      s_num_player_spinner  = NULL; // empires (without barbarians)
ctp2_Spinner *      s_max_player_spinner  = NULL; // most at once, 0: as at start
ctp2_Spinner *      s_player_spinner      = NULL; // the human's slot
c3_Static *         s_num_player          = NULL;
c3_Static *         s_max_player          = NULL;
c3_Static *         s_player              = NULL;

sint32 const        k_HEADERS             = 4;
c3_Static *         s_headers[k_HEADERS]  = { NULL, NULL, NULL, NULL };

struct PlayerRow
{
	c3_Static *     label;          // "Player 3", in the slot's colour
	c3_Static *     fixed;          // the human's row: the chosen empire
	c3_Static *     fixedDifficulty; // the human's row: the game's difficulty
	ctp2_DropDown * empire;
	ctp2_DropDown * personality;
	ctp2_DropDown * difficulty;
};
PlayerRow           s_rows[k_ROWS];

ctp2_Button *       s_prev                = NULL;
ctp2_Button *       s_next                = NULL;
ctp2_Button *       s_allRandom           = NULL;
c3_Static *         s_page                = NULL;
c3_Static *         s_traits              = NULL; // the traits of the last empire chosen
sint32              s_traitsSlot          = 0;    // its slot (0: the human's)

sint32              s_maxPlayers          = 0;
sint32              s_firstSlot           = 1;    // the slot of the first row
bool                s_showRows            = true; // not for scenarios
bool                s_updating            = false;

// The lists' lines: what each line of the Empire list and of the
// Personality list stands for.
std::vector<sint32> s_civOfItem;
std::vector<sint32> s_personalityOfItem;
std::vector<sint32> s_difficultyOfItem;

template <typename T>
void CleanupControl(T * & a_Control)
{
	if (a_Control)
	{
		s_spNewGamePlayersScreen->RemoveControl(a_Control->Id());
		delete a_Control;
		a_Control = NULL;
	}
}

MBCHAR const * Text(MBCHAR const * id)
{
	return g_theStringDB->GetNameStr(id);
}

ctp2_ListItem * NewItem(MBCHAR const * block, MBCHAR const * text)
{
	ctp2_ListItem * item = (ctp2_ListItem *) aui_Ldl::BuildHierarchyFromRoot(block);
	Assert(item);
	if (item)
	{
		// The line's label is in a box (the list moves the box to the left).
		aui_Region * box   = item->GetChildByIndex(0);
		ctp2_Static * label = box ? (ctp2_Static *) box->GetChildByIndex(0) : NULL;
		if (label) label->SetText(text);
	}
	return item;
}

bool CompareCivNames(sint32 a, sint32 b)
{
	MBCHAR const * nameA = g_theStringDB->GetNameStr(g_theCivilisationDB->Get(a)->GetPluralCivName());
	MBCHAR const * nameB = g_theStringDB->GetNameStr(g_theCivilisationDB->Get(b)->GetPluralCivName());
	return _stricoll(nameA, nameB) < 0;
}

// Empire list: Random, then every empire but the barbarians, by name.
void FillEmpireList(ctp2_DropDown * list)
{
	if (s_civOfItem.empty())
	{
		s_civOfItem.push_back(k_SLOT_CIV_RANDOM);
		std::vector<sint32> civs;
		for (sint32 civ = 1; civ < g_theCivilisationDB->NumRecords(); ++civ)
		{
			civs.push_back(civ);
		}
		std::sort(civs.begin(), civs.end(), CompareCivNames);
		s_civOfItem.insert(s_civOfItem.end(), civs.begin(), civs.end());
	}

	for (size_t i = 0; i < s_civOfItem.size(); ++i)
	{
		sint32 const civ = s_civOfItem[i];
		list->AddItem(NewItem("SPPlayersEmpireItem", civ == k_SLOT_CIV_RANDOM
		                      ? Text("str_ldl_SPNGPS_Random")
		                      : g_theStringDB->GetNameStr(g_theCivilisationDB->Get(civ)->GetPluralCivName())));
	}
}

// Personality list: the leader's own, Random, then every personality by its
// description. Personality 0 is the barbarians' (Diplomat::InitStrategicState
// gives it the barbarian strategy): not offered.
void FillPersonalityList(ctp2_DropDown * list)
{
	if (s_personalityOfItem.empty())
	{
		s_personalityOfItem.push_back(k_SLOT_PERSONALITY_DEFAULT);
		s_personalityOfItem.push_back(k_SLOT_PERSONALITY_RANDOM);
		for (sint32 i = 1; i < g_thePersonalityDB->NumRecords(); ++i)
		{
			s_personalityOfItem.push_back(i);
		}
	}

	for (size_t i = 0; i < s_personalityOfItem.size(); ++i)
	{
		sint32 const personality = s_personalityOfItem[i];
		MBCHAR const * text = NULL;
		if (personality == k_SLOT_PERSONALITY_DEFAULT)
		{
			text = Text("str_ldl_SPNGPS_LeaderOwn");
		}
		else if (personality == k_SLOT_PERSONALITY_RANDOM)
		{
			text = Text("str_ldl_SPNGPS_Random");
		}
		else
		{
			PersonalityRecord const * rec = g_thePersonalityDB->Get(personality);
			text = rec->GetDescription() >= 0 ? g_theStringDB->GetNameStr(rec->GetDescription())
			                                  : rec->GetIDText();
		}
		list->AddItem(NewItem("SPPlayersPersonalityItem", text));
	}
}

// Difficulty list: the game's (named), then every level.
void FillDifficultyList(ctp2_DropDown * list)
{
	if (s_difficultyOfItem.empty())
	{
		s_difficultyOfItem.push_back(k_SLOT_DIFFICULTY_GAME);
		for (sint32 i = 0; i < g_theDifficultyDB->NumRecords(); ++i)
		{
			s_difficultyOfItem.push_back(i);
		}
	}

	for (size_t i = 0; i < s_difficultyOfItem.size(); ++i)
	{
		sint32 const level = s_difficultyOfItem[i];
		MBCHAR text[k_MAX_NAME_LEN];
		if (level == k_SLOT_DIFFICULTY_GAME)
		{
			snprintf(text, sizeof(text), Text("str_ldl_SPNGPS_GameDifficulty"),
			         g_theDifficultyDB->Get(g_theProfileDB->GetDifficulty())->GetNameText());
		}
		else
		{
			snprintf(text, sizeof(text), "%s", g_theDifficultyDB->Get(level)->GetNameText());
		}
		list->AddItem(NewItem("SPPlayersDifficultyItem", text));
	}
}

sint32 ItemOf(std::vector<sint32> const & items, sint32 value)
{
	for (size_t i = 0; i < items.size(); ++i)
	{
		if (items[i] == value) return static_cast<sint32>(i);
	}
	return 0;
}

// Number of empire slots (1 .. this), without the barbarians.
sint32 SlotCount()
{
	return s_num_player_spinner ? s_num_player_spinner->GetValueX()
	                            : g_theProfileDB->GetNPlayers() - 1;
}

sint32 HumanSlot()
{
	return s_player_spinner ? s_player_spinner->GetValueX()
	                        : g_theProfileDB->GetPlayerIndex();
}

template <typename T>
void SetShown(T * control, bool show)
{
	if (!control) return;
	if (show) control->Show(); else control->Hide();
}

// One trait for the traits line: its name and value.
void AddTrait(MBCHAR * text, size_t size, MBCHAR const * id, double value, bool percent)
{
	if (value == 0.0) return;
	size_t const used = strlen(text);
	snprintf(text + used, size - used, percent ? "%s%s %+d%%" : "%s%s",
	         used ? ", " : "", Text(id), static_cast<int>(value * 100.0 + (value > 0 ? 0.5 : -0.5)));
}

// The traits line: the traits of the empire chosen in the last row changed
// (doc/EMPIRE_TRAITS.md), or what the Rules screen setting does to them.
void UpdateTraits()
{
	if (!s_traits) return;

	sint32 const mode = g_theProfileDB->GetEmpireTraits();
	sint32 const civ  = (s_traitsSlot <= 0 || s_traitsSlot == HumanSlot())
	                    ? g_theProfileDB->GetCivIndex() : g_theProfileDB->GetSlotCiv(s_traitsSlot);

	MBCHAR text[512];
	text[0] = 0;
	if (mode == EMPIRE_TRAITS_OFF)
	{
		snprintf(text, sizeof(text), "%s", Text("str_ldl_SPNGPS_TraitsOff"));
	}
	else if (mode == EMPIRE_TRAITS_SHUFFLED || mode == EMPIRE_TRAITS_WILD)
	{
		snprintf(text, sizeof(text), "%s", Text("str_ldl_SPNGPS_TraitsShuffled"));
	}
	else if (civ <= 0 || civ >= g_theCivilisationDB->NumRecords())
	{
		snprintf(text, sizeof(text), "%s", Text("str_ldl_SPNGPS_TraitsRandom"));
	}
	else
	{
		CivilisationRecord const * rec = g_theCivilisationDB->Get(civ);
		MBCHAR list[400];
		list[0] = 0;
		double v = 0.0;
		AddTrait(list, sizeof(list), "str_ldl_SPNGPS_TraitProduction", rec->GetProductionPercent(), true);
		AddTrait(list, sizeof(list), "str_ldl_SPNGPS_TraitFood",       rec->GetFoodPercent(), true);
		AddTrait(list, sizeof(list), "str_ldl_SPNGPS_TraitTrade",      rec->GetCommercePercent(), true);
		AddTrait(list, sizeof(list), "str_ldl_SPNGPS_TraitScience",    rec->GetSciencePercent(), true);
		AddTrait(list, sizeof(list), "str_ldl_SPNGPS_TraitWonders",    rec->GetWonderPercent(), true);
		if (rec->GetOffenseBonusLand(v))  AddTrait(list, sizeof(list), "str_ldl_SPNGPS_TraitLand", v, true);
		if (rec->GetOffenseBonusWater(v)) AddTrait(list, sizeof(list), "str_ldl_SPNGPS_TraitNaval", v, true);
		if (rec->GetOffenseBonusAir(v))   AddTrait(list, sizeof(list), "str_ldl_SPNGPS_TraitAir", v, true);
		AddTrait(list, sizeof(list), "str_ldl_SPNGPS_TraitUpkeep",     -rec->GetMilitaryUpkeepReduction(), true);
		if (rec->GetHappyInc() > 0)            AddTrait(list, sizeof(list), "str_ldl_SPNGPS_TraitContent", 1.0, false);
		if (rec->GetIncreaseHp() > 0)          AddTrait(list, sizeof(list), "str_ldl_SPNGPS_TraitHardy", 1.0, false);
		if (rec->GetIncreaseBoatMovement() > 0) AddTrait(list, sizeof(list), "str_ldl_SPNGPS_TraitSeafarers", 1.0, false);

		snprintf(text, sizeof(text), Text("str_ldl_SPNGPS_Traits"),
		         g_theStringDB->GetNameStr(rec->GetPluralCivName()), list[0] ? list : "-");
	}
	s_traits->SetText(text);
	s_traits->ShouldDraw();
}

// Shows the rows of the current page from the profile's choices.
void UpdateRows()
{
	if (!s_rows[0].label) return;

	s_updating = true;

	sint32 const slots    = SlotCount();
	sint32 const human    = HumanSlot();
	sint32 const humanCiv = g_theProfileDB->GetCivIndex();

	if (s_firstSlot > slots) s_firstSlot = std::max<sint32>(1, ((slots - 1) / k_ROWS) * k_ROWS + 1);
	if (s_firstSlot < 1)     s_firstSlot = 1;

	for (sint32 r = 0; r < k_ROWS; ++r)
	{
		PlayerRow & row  = s_rows[r];
		sint32 const slot = s_firstSlot + r;
		bool const shown  = s_showRows && slot <= slots;

		if (!row.label || !row.fixed || !row.fixedDifficulty
		 || !row.empire || !row.personality || !row.difficulty) continue;

		SetShown(row.label, shown);
		if (!shown)
		{
			SetShown(row.fixed, false);
			SetShown(row.fixedDifficulty, false);
			SetShown(row.empire, false);
			SetShown(row.personality, false);
			SetShown(row.difficulty, false);
			continue;
		}

		MBCHAR text[k_MAX_NAME_LEN];
		snprintf(text, sizeof(text),
		         Text(slot == human ? "str_ldl_SPNGPS_PlayerYou" : "str_ldl_SPNGPS_PlayerN"), slot);
		row.label->SetText(text);
		// The slot's colour, with a dark shadow: light colours (yellow,
		// pink) are hard to read on the light background alone.
		row.label->SetTextColor(g_colorSet->GetColorRef(g_colorSet->ComputePlayerColor(slot)));
		row.label->SetTextShadow(TRUE);
		row.label->SetTextShadowColor(RGB(40, 30, 20));
		row.label->ShouldDraw();

		if (slot == human)
		{
			SetShown(row.empire, false);
			SetShown(row.personality, false);
			SetShown(row.difficulty, false);
			row.fixedDifficulty->SetText(g_theDifficultyDB->Get(g_theProfileDB->GetDifficulty())->GetNameText());
			SetShown(row.fixedDifficulty, true);
			row.fixedDifficulty->ShouldDraw();
			if (humanCiv > 0 && humanCiv < g_theCivilisationDB->NumRecords())
			{
				row.fixed->SetText(g_theStringDB->GetNameStr(g_theCivilisationDB->Get(humanCiv)->GetPluralCivName()));
			}
			SetShown(row.fixed, true);
			row.fixed->ShouldDraw();
			continue;
		}

		// The human's empire cannot be an AI's as well.
		sint32 civ = g_theProfileDB->GetSlotCiv(slot);
		if (civ == humanCiv)
		{
			civ = k_SLOT_CIV_RANDOM;
			g_theProfileDB->SetSlotCiv(slot, civ);
		}

		SetShown(row.fixed, false);
		SetShown(row.fixedDifficulty, false);
		SetShown(row.empire, true);
		SetShown(row.personality, true);
		SetShown(row.difficulty, true);
		row.empire->SetSelectedItem(ItemOf(s_civOfItem, civ));
		row.personality->SetSelectedItem(ItemOf(s_personalityOfItem, g_theProfileDB->GetSlotPersonality(slot)));
		row.difficulty->SetSelectedItem(ItemOf(s_difficultyOfItem, g_theProfileDB->GetSlotDifficulty(slot)));
		row.empire->ShouldDraw();
		row.personality->ShouldDraw();
		row.difficulty->ShouldDraw();
	}

	bool const paged = s_showRows && slots > k_ROWS && s_prev && s_next && s_page;
	SetShown(s_prev, paged);
	SetShown(s_next, paged);
	SetShown(s_page, paged);
	if (paged)
	{
		MBCHAR text[k_MAX_NAME_LEN];
		snprintf(text, sizeof(text), Text("str_ldl_SPNGPS_Page"),
		         s_firstSlot, std::min<sint32>(s_firstSlot + k_ROWS - 1, slots), slots);
		s_page->SetText(text);
		s_page->ShouldDraw();
		s_prev->Enable(s_firstSlot > 1);
		s_next->Enable(s_firstSlot + k_ROWS <= slots);
	}
	SetShown(s_allRandom, s_showRows);
	for (int h = 0; h < k_HEADERS; ++h) SetShown(s_headers[h], s_showRows);
	SetShown(s_traits, s_showRows);
	UpdateTraits();

	s_updating = false;
}

void EmpireSelect(aui_Control * control, uint32 action, uint32 data, Cookie cookie)
{
	if (action != (uint32) AUI_DROPDOWN_ACTION_SELECT || s_updating) return;

	sint32 const r    = cookie.m_sin32Type;
	sint32 const slot = s_firstSlot + r;
	sint32 const item = s_rows[r].empire->GetSelectedItem();
	if (item < 0 || item >= static_cast<sint32>(s_civOfItem.size())) return;

	sint32 const civ = s_civOfItem[item];
	if (civ != k_SLOT_CIV_RANDOM)
	{
		// An empire plays once: another slot with it gets a random one.
		for (sint32 other = 1; other < k_MAX_PLAYERS; ++other)
		{
			if (other != slot && g_theProfileDB->GetSlotCiv(other) == civ)
			{
				g_theProfileDB->SetSlotCiv(other, k_SLOT_CIV_RANDOM);
			}
		}
	}
	g_theProfileDB->SetSlotCiv(slot, civ);
	s_traitsSlot = slot;
	UpdateRows();
}

void PersonalitySelect(aui_Control * control, uint32 action, uint32 data, Cookie cookie)
{
	if (action != (uint32) AUI_DROPDOWN_ACTION_SELECT || s_updating) return;

	sint32 const r    = cookie.m_sin32Type;
	sint32 const item = s_rows[r].personality->GetSelectedItem();
	if (item < 0 || item >= static_cast<sint32>(s_personalityOfItem.size())) return;

	g_theProfileDB->SetSlotPersonality(s_firstSlot + r, s_personalityOfItem[item]);
}

void DifficultySelect(aui_Control * control, uint32 action, uint32 data, Cookie cookie)
{
	if (action != (uint32) AUI_DROPDOWN_ACTION_SELECT || s_updating) return;

	sint32 const r    = cookie.m_sin32Type;
	sint32 const item = s_rows[r].difficulty->GetSelectedItem();
	if (item < 0 || item >= static_cast<sint32>(s_difficultyOfItem.size())) return;

	g_theProfileDB->SetSlotDifficulty(s_firstSlot + r, s_difficultyOfItem[item]);
}

void PrevPress(aui_Control * control, uint32 action, uint32 data, Cookie cookie)
{
	if (action != (uint32) AUI_BUTTON_ACTION_EXECUTE) return;
	s_firstSlot -= k_ROWS;
	UpdateRows();
}

void NextPress(aui_Control * control, uint32 action, uint32 data, Cookie cookie)
{
	if (action != (uint32) AUI_BUTTON_ACTION_EXECUTE) return;
	s_firstSlot += k_ROWS;
	UpdateRows();
}

void AllRandomPress(aui_Control * control, uint32 action, uint32 data, Cookie cookie)
{
	if (action != (uint32) AUI_BUTTON_ACTION_EXECUTE) return;
	for (sint32 slot = 1; slot < k_MAX_PLAYERS; ++slot)
	{
		g_theProfileDB->SetSlotCiv(slot, k_SLOT_CIV_RANDOM);
		g_theProfileDB->SetSlotPersonality(slot, k_SLOT_PERSONALITY_DEFAULT);
		g_theProfileDB->SetSlotDifficulty(slot, k_SLOT_DIFFICULTY_GAME);
	}
	UpdateRows();
}

c3_Static * NewStatic(MBCHAR const * windowBlock, MBCHAR const * name)
{
	MBCHAR controlBlock[k_AUI_LDL_MAXBLOCK + 1];
	sprintf(controlBlock, "%s.%s", windowBlock, name);
	if (!aui_Ldl::IsValid(controlBlock)) return NULL;

	AUI_ERRCODE errcode = AUI_ERRCODE_OK;
	return new c3_Static(&errcode, aui_UniqueId(), controlBlock);
}

} // namespace

//----------------------------------------------------------------------------
//
// Name       : spnewgameplayersscreen_displayMyWindow
//
// Description: Displays and initialzes (if necessary) the single player new
//              game player screen.
//
//----------------------------------------------------------------------------
sint32 spnewgameplayersscreen_displayMyWindow()
{
	sint32 retval=0;
	if(!s_spNewGamePlayersScreen) { retval = spnewgameplayersscreen_Initialize(); }

	UpdateRows();

	AUI_ERRCODE auiErr = g_c3ui->AddWindow(s_spNewGamePlayersScreen);
	Assert(auiErr == AUI_ERRCODE_OK);

	keypress_RegisterHandler(s_spNewGamePlayersScreen);

	return retval;
}

//----------------------------------------------------------------------------
//
// Name       : spnewgameplayersscreen_removeMyWindow
//
// Description: Stores the spinners' values in the profile and hides the
//              screen. The rows' choices are stored when they are made.
//
//----------------------------------------------------------------------------
sint32 spnewgameplayersscreen_removeMyWindow(uint32 action)
{
	if ( action != (uint32)AUI_BUTTON_ACTION_EXECUTE ) return 0;

	if (!s_spNewGamePlayersScreen) return 1;

	if(s_num_player_spinner){
		g_theProfileDB->SetNPlayers(s_num_player_spinner->GetValueX()+1);
	}
	if(s_max_player_spinner){
		// Shown without the barbarians; 0 keeps 0 (as many as at the start).
		sint32 const most = s_max_player_spinner->GetValueX();
		g_theProfileDB->SetMaxPlayers(most > 0 ? most + 1 : 0);
	}
	if(s_player_spinner){
		g_theProfileDB->SetPlayerIndex(s_player_spinner->GetValueX());
	}
	AUI_ERRCODE auiErr;

	auiErr = g_c3ui->RemoveWindow( s_spNewGamePlayersScreen->Id() );
	keypress_RemoveHandler(s_spNewGamePlayersScreen);

	Assert( auiErr == AUI_ERRCODE_OK );

	spnewgamescreen_update();

	return 1;
}

//----------------------------------------------------------------------------
//
// Name       : spnewgameplayersscreen_Initialize
//
// Description: Initializes the single player new game player screen.
//
// Parameters : callback : the close button's action; given for a scenario
//                         (loadsavescreen.cpp), whose empires are its own:
//                         then only the spinners are shown, no rows.
//
//----------------------------------------------------------------------------
AUI_ERRCODE spnewgameplayersscreen_Initialize( aui_Control::ControlActionCallback *callback )
{
	AUI_ERRCODE errcode = AUI_ERRCODE_OK;
	MBCHAR		windowBlock[ k_AUI_LDL_MAXBLOCK + 1 ];
	MBCHAR		controlBlock[ k_AUI_LDL_MAXBLOCK + 1 ];

	s_maxPlayers = k_MAX_PLAYERS;

	if ( s_spNewGamePlayersScreen )
	{
		return AUI_ERRCODE_OK;
	}

	s_showRows  = (callback == NULL);
	s_firstSlot = 1;

	// Filling the lists selects their first lines, which calls the lists'
	// actions: they must not store those as choices.
	s_updating  = true;

	strcpy(windowBlock, "SPNewGamePlayersScreen");

	{
		s_spNewGamePlayersScreen = new c3_PopupWindow( &errcode, aui_UniqueId(), windowBlock, 16, AUI_WINDOW_TYPE_FLOATING, false);
		Assert( AUI_NEWOK(s_spNewGamePlayersScreen, errcode) );
		if ( !AUI_NEWOK(s_spNewGamePlayersScreen, errcode) ) return errcode;

		s_spNewGamePlayersScreen->Resize(s_spNewGamePlayersScreen->Width(),s_spNewGamePlayersScreen->Height());
		s_spNewGamePlayersScreen->GrabRegion()->Resize(s_spNewGamePlayersScreen->Width(),s_spNewGamePlayersScreen->Height());
		s_spNewGamePlayersScreen->SetStronglyModal(TRUE);
	}

	sprintf( controlBlock, "%s.%s", windowBlock, "Name" );
	s_spNewGamePlayersScreen->AddTitle( controlBlock );

	if (!callback) callback = spnewgameplayersscreen_backPress;

	s_spNewGamePlayersScreen->AddClose( callback );

	// May not exist for mods
	sprintf( controlBlock, "%s.%s", windowBlock, "NumPlayerSpinner");
	if (aui_Ldl::IsValid(controlBlock))
	{
		s_num_player_spinner = new ctp2_Spinner(&errcode, aui_UniqueId(), controlBlock, spnewgameplayersscreen_NumPlayerSpinner, nullptr);
		s_num_player_spinner->SetSpinnerCallback(spnewgameplayersscreen_NumPlayerSpinner, nullptr);
		s_num_player_spinner->SetValue(g_theProfileDB->GetNPlayers() - 1, 0);
		if(s_num_player_spinner->GetMaximumX() >= k_MAX_PLAYERS){
			s_num_player_spinner->SetMaximum(k_MAX_PLAYERS-1, 0);
		}
		s_spNewGamePlayersScreen->AddControl(s_num_player_spinner);
		s_num_player = NewStatic(windowBlock, "NumPlayerText");
		if (s_num_player) s_spNewGamePlayersScreen->AddControl(s_num_player);
	}

	sprintf( controlBlock, "%s.%s", windowBlock, "MaxPlayerSpinner");
	if (aui_Ldl::IsValid(controlBlock))
	{
		s_max_player_spinner = new ctp2_Spinner(&errcode, aui_UniqueId(), controlBlock, spnewgameplayersscreen_MaxPlayerSpinner, nullptr);
		s_max_player_spinner->SetSpinnerCallback(spnewgameplayersscreen_MaxPlayerSpinner, nullptr);
		sint32 const most = g_theProfileDB->GetMaxPlayers();
		s_max_player_spinner->SetValue(most > 1 ? most - 1 : 0, 0);
		if(s_max_player_spinner->GetMaximumX() >= k_MAX_PLAYERS){
			s_max_player_spinner->SetMaximum(k_MAX_PLAYERS-1, 0);
		}
		s_spNewGamePlayersScreen->AddControl(s_max_player_spinner);
		s_max_player = NewStatic(windowBlock, "MaxPlayerText");
		if (s_max_player) s_spNewGamePlayersScreen->AddControl(s_max_player);
	}

	sprintf( controlBlock, "%s.%s", windowBlock, "PlayerSpinner");
	if (aui_Ldl::IsValid(controlBlock))
	{
		s_player_spinner = new ctp2_Spinner(&errcode, aui_UniqueId(), controlBlock);
		s_player_spinner->SetSpinnerCallback(spnewgameplayersscreen_PlayerSpinner, nullptr);
		s_player_spinner->SetValue(g_theProfileDB->GetPlayerIndex(), 0);
		s_player_spinner->SetMaximum(g_theProfileDB->GetNPlayers() - 1, 0);
		s_spNewGamePlayersScreen->AddControl(s_player_spinner);
		s_player = NewStatic(windowBlock, "PlayerText");
		if (s_player) s_spNewGamePlayersScreen->AddControl(s_player);
	}

	// The rows (not in mods whose layout has none).
	sprintf(controlBlock, "%s.%s", windowBlock, "Row0Empire");
	if (aui_Ldl::IsValid(controlBlock))
	{
		MBCHAR const * headers[k_HEADERS] =
		    { "HeaderPlayer", "HeaderEmpire", "HeaderPersonality", "HeaderDifficulty" };
		for (int h = 0; h < k_HEADERS; ++h)
		{
			s_headers[h] = NewStatic(windowBlock, headers[h]);
			if (s_headers[h]) s_spNewGamePlayersScreen->AddControl(s_headers[h]);
		}

		for (sint32 r = 0; r < k_ROWS; ++r)
		{
			PlayerRow & row = s_rows[r];
			Cookie const cookie = Cookie(r);
			MBCHAR name[k_AUI_LDL_MAXBLOCK + 1];

			sprintf(name, "Row%dLabel", r);
			row.label = NewStatic(windowBlock, name);
			sprintf(name, "Row%dFixed", r);
			row.fixed = NewStatic(windowBlock, name);
			sprintf(name, "Row%dFixedDifficulty", r);
			row.fixedDifficulty = NewStatic(windowBlock, name);

			sprintf(controlBlock, "%s.Row%dEmpire", windowBlock, r);
			row.empire = new ctp2_DropDown(&errcode, aui_UniqueId(), controlBlock, EmpireSelect, cookie);
			row.empire->DoneInstantiating();
			FillEmpireList(row.empire);

			sprintf(controlBlock, "%s.Row%dPersonality", windowBlock, r);
			row.personality = new ctp2_DropDown(&errcode, aui_UniqueId(), controlBlock, PersonalitySelect, cookie);
			row.personality->DoneInstantiating();
			FillPersonalityList(row.personality);

			sprintf(controlBlock, "%s.Row%dDifficulty", windowBlock, r);
			row.difficulty = new ctp2_DropDown(&errcode, aui_UniqueId(), controlBlock, DifficultySelect, cookie);
			row.difficulty->DoneInstantiating();
			FillDifficultyList(row.difficulty);

			if (row.label)       s_spNewGamePlayersScreen->AddControl(row.label);
			if (row.fixed)       s_spNewGamePlayersScreen->AddControl(row.fixed);
			if (row.empire)      s_spNewGamePlayersScreen->AddControl(row.empire);
			if (row.personality) s_spNewGamePlayersScreen->AddControl(row.personality);
			if (row.fixedDifficulty) s_spNewGamePlayersScreen->AddControl(row.fixedDifficulty);
			if (row.difficulty)  s_spNewGamePlayersScreen->AddControl(row.difficulty);
		}

		sprintf(controlBlock, "%s.%s", windowBlock, "PrevButton");
		s_prev = new ctp2_Button(&errcode, aui_UniqueId(), controlBlock, PrevPress);
		sprintf(controlBlock, "%s.%s", windowBlock, "NextButton");
		s_next = new ctp2_Button(&errcode, aui_UniqueId(), controlBlock, NextPress);
		sprintf(controlBlock, "%s.%s", windowBlock, "AllRandomButton");
		s_allRandom = new ctp2_Button(&errcode, aui_UniqueId(), controlBlock, AllRandomPress);
		// Set here: "<" and ">" in the layout file stop it from being read.
		if (s_prev) s_prev->SetText("<");
		if (s_next) s_next->SetText(">");
		s_page = NewStatic(windowBlock, "PageText");
		s_traits = NewStatic(windowBlock, "TraitsText");
		if (s_traits) s_spNewGamePlayersScreen->AddControl(s_traits);
		s_traitsSlot = 0;
		s_spNewGamePlayersScreen->AddControl(s_prev);
		s_spNewGamePlayersScreen->AddControl(s_next);
		s_spNewGamePlayersScreen->AddControl(s_allRandom);
		if (s_page) s_spNewGamePlayersScreen->AddControl(s_page);
	}

	// Links the controls' own parts to them, as the layout file nests them:
	// the lists' buttons (ctp2_DropDown::CreateComponents builds them but
	// does not add them to the list). Controls added above are kept.
	errcode = aui_Ldl::SetupHeirarchyFromRoot(windowBlock);
	Assert(AUI_SUCCESS(errcode));

	s_updating = false;

	return AUI_ERRCODE_OK;
}

//----------------------------------------------------------------------------
//
// Name       : spnewgameplayersscreen_Cleanup
//
// Description: Release the data of the single player new game player screen.
//
//----------------------------------------------------------------------------
void spnewgameplayersscreen_Cleanup()
{
	if (s_spNewGamePlayersScreen)
	{
		CleanupControl(s_num_player_spinner);
		CleanupControl(s_max_player_spinner);
		CleanupControl(s_player_spinner);
		CleanupControl(s_num_player);
		CleanupControl(s_max_player);
		CleanupControl(s_player);
		for (int h = 0; h < k_HEADERS; ++h) CleanupControl(s_headers[h]);
		for (sint32 r = 0; r < k_ROWS; ++r)
		{
			CleanupControl(s_rows[r].label);
			CleanupControl(s_rows[r].fixed);
			CleanupControl(s_rows[r].fixedDifficulty);
			if (s_rows[r].difficulty)  s_rows[r].difficulty->Clear();
			CleanupControl(s_rows[r].difficulty);
			if (s_rows[r].empire)      s_rows[r].empire->Clear();
			if (s_rows[r].personality) s_rows[r].personality->Clear();
			CleanupControl(s_rows[r].empire);
			CleanupControl(s_rows[r].personality);
		}
		CleanupControl(s_prev);
		CleanupControl(s_next);
		CleanupControl(s_allRandom);
		CleanupControl(s_page);
		CleanupControl(s_traits);

		if (g_c3ui)
		{
			g_c3ui->RemoveWindow(s_spNewGamePlayersScreen->Id());
		}
		keypress_RemoveHandler(s_spNewGamePlayersScreen);

		delete s_spNewGamePlayersScreen;
		s_spNewGamePlayersScreen = NULL;
	}

	// The databases may change (another mod) before the screen is next made.
	s_civOfItem.clear();
	s_personalityOfItem.clear();
	s_difficultyOfItem.clear();
}

//----------------------------------------------------------------------------
//
// Name       : spnewgameplayersscreen_backPress
//
// Description: Hides the screen when the close button is pressed.
//
//----------------------------------------------------------------------------
void spnewgameplayersscreen_backPress(aui_Control *control, uint32 action, uint32 data, Cookie cookie )
{
	spnewgameplayersscreen_removeMyWindow(action);
}

//----------------------------------------------------------------------------
//
// Name       : spnewgameplayersscreen_SetMaxPlayers
//
// Description: Sets the max number of players if it is over the limit.
//
//----------------------------------------------------------------------------
void spnewgameplayersscreen_SetMaxPlayers(sint32 maxPlayers)
{
	if (maxPlayers > k_MAX_PLAYERS) maxPlayers = k_MAX_PLAYERS;

	s_maxPlayers = maxPlayers;
}

//----------------------------------------------------------------------------
//
// Name       : spnewgameplayersscreen_NumPlayerSpinner
//
// Description: The number of empires changed: the human's slot can be at
//              most that, and the rows follow.
//
//----------------------------------------------------------------------------
void spnewgameplayersscreen_NumPlayerSpinner(aui_Control *control, uint32 action, uint32 data, Cookie cookie)
{
	if(action != AUI_RANGER_ACTION_VALUECHANGE) return;

	if(!s_num_player_spinner) return;
	sint32 value = s_num_player_spinner->GetValueX();

	if(s_player_spinner) s_player_spinner->SetMaximum(value, 0);
	UpdateRows();
}

//----------------------------------------------------------------------------
//
// Name       : spnewgameplayersscreen_MaxPlayerSpinner
//
// Description: Handles changes of the most empires at once (stored when the
//              screen is closed).
//
//----------------------------------------------------------------------------
void spnewgameplayersscreen_MaxPlayerSpinner(aui_Control *control, uint32 action, uint32 data, Cookie cookie)
{
	if(action != AUI_RANGER_ACTION_VALUECHANGE) return;

	if(!s_max_player_spinner) return;
}

//----------------------------------------------------------------------------
//
// Name       : spnewgameplayersscreen_PlayerSpinner
//
// Description: The human's slot changed: its row moves.
//
//----------------------------------------------------------------------------
void spnewgameplayersscreen_PlayerSpinner(aui_Control *control, uint32 action, uint32 data, Cookie cookie)
{
	if(action != AUI_RANGER_ACTION_VALUECHANGE) return;

	if(!s_player_spinner) return;
	UpdateRows();
}
