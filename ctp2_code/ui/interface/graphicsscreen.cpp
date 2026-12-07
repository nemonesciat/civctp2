#include "c3.h"
#include "graphicsresscreen.h"

#include "profileDB.h"      // g_theProfileDB
#include "c3window.h"
#include "c3_popupwindow.h"
#include "ctp2_button.h"
#include "c3_listitem.h"
#include "c3_dropdown.h"
#include "c3_static.h"
#include "c3slider.h"
#include "c3ui.h"
#include "aui_switch.h"
#include "aui_uniqueid.h"
#include "spnewgamewindow.h"
#include "graphicsscreen.h"
#include "keypress.h"
#include "tiledmap.h"       // g_tiledMap;
#include "civapp.h"
#include "SpriteGroupList.h"
#if defined(__AUI_USE_SDL__)
#include "aui_sdlmouse.h"   // aui_SDLMouse::RefreshCursor
#include "radarwindow.h"    // radarwindow_Layout
#if defined(__ANDROID__)
#include <algorithm>
#include <SDL2/SDL.h>
#include "StrDB.h"            // g_theStringDB
#include "aui_stringtable.h"
extern StringDB * g_theStringDB;
#endif
#endif

extern C3UI            * g_c3ui;
extern sint32            g_isGridOn;
extern CivApp          * g_civApp;
extern SpriteGroupList * g_unitSpriteGroupList;
extern SpriteGroupList * g_goodSpriteGroupList;

static ctp2_Button    * s_resScreenButton = NULL;
static c3_PopupWindow * s_graphicsWindow  = NULL;

static c3_Static * s_brightN   = NULL;
static C3Slider  * s_bright    = NULL;
static c3_Static * s_gammaN    = NULL;
static C3Slider  * s_gamma     = NULL;
static c3_Static * s_colorN    = NULL;
static C3Slider  * s_color     = NULL;
static c3_Static * s_contrastN = NULL;
static C3Slider  * s_contrast  = NULL;

static c3_Static * s_unitSpeedN     = NULL;
static C3Slider  * s_unitSpeed      = NULL;
static c3_Static * s_cityNameAlphaN = NULL;
static C3Slider  * s_cityNameAlpha  = NULL;

static aui_Switch	*s_walk						= NULL,

					*s_trade					= NULL,
					*s_wonder					= NULL,

					*s_politicalBorders			= NULL,
					*s_tradeRoutes				= NULL,

					*s_cityInfluence			= NULL,
					*s_grid						= NULL,

					*s_civflags					= NULL,
					*s_smooth					= NULL,
					*s_armyNames				= NULL,
					*s_goodAnims				= NULL,
					*s_runInBackground			= NULL,
					*s_cityProd					= NULL,
					*s_playIntroMovie			= NULL,
#if defined(__AUI_USE_SDL__)
					*s_windowedMode				= NULL,
					*s_sharpScaling				= NULL,
					*s_integerScaling			= NULL,
					*s_uiScale					= NULL,
					*s_cursorScale				= NULL,
#endif
					*s_NULL						= NULL;

#if defined(__AUI_USE_SDL__)
static void graphicsscreen_cursorScalePress(aui_Control *control, uint32 action, uint32 data, Cookie cookie);
static void graphicsscreen_minimapSizePress(aui_Control *control, uint32 action, uint32 data, Cookie cookie);

// The minimap size switch's states (MinimapPercent, percent of the screen
// height): medium (unlit, the old size), small, large.
enum { GS_MINIMAP_SIZES = 3 };
static sint32 const s_minimapSizes[GS_MINIMAP_SIZES] = { 33, 25, 45 };
static aui_Switch * s_minimapSize        = NULL;
static bool         s_minimapSizeSetting = false;

static sint32 graphicsscreen_minimapSizeState(sint32 percent)
{
	for (sint32 i = 0; i < GS_MINIMAP_SIZES; ++i)
	{
		if (s_minimapSizes[i] == percent) return i;
	}
	return 0;
}
#if defined(__ANDROID__)
static void graphicsscreen_interfaceSizePress(aui_Control *control, uint32 action, uint32 data, Cookie cookie);
static void graphicsscreen_interfaceSizeLabel();
#endif

// The cursor size switch's states (CursorScale, percent of the cursor art):
// normal (unlit), smaller, larger. Values the switch doesn't know show normal.
enum { GS_CURSOR_SIZES = 3 };
static sint32 const s_cursorSizes[GS_CURSOR_SIZES] = { 100, 75, 150 };

static sint32 graphicsscreen_cursorSizeState(sint32 cursorScale)
{
	for (sint32 i = 0; i < GS_CURSOR_SIZES; ++i)
	{
		if (s_cursorSizes[i] == cursorScale) return i;
	}
	return 0;
}
#endif

static BOOL			s_gridToggled				= FALSE;
static BOOL			s_cityInfluenceToggled		= FALSE;
static BOOL			s_politicalBordersToggled	= FALSE;
static BOOL			s_armyNamesToggled			= FALSE;
static BOOL			s_civflagsToggled			= FALSE;
static BOOL			s_smoothToggled				= FALSE;
static BOOL			s_unitAnimToggled			= FALSE;
static BOOL			s_goodAnimToggled			= FALSE;

enum
{
	GS_WALK,

	GS_TRADE,
	GS_WONDER,

	GS_POLITICALBORDERS,
	GS_TRADEROUTES,
	GS_WATER,

	GS_CITYINFLUENCE,
	GS_GRID,
	GS_ARMYNAMES,
	GS_CIVFLAGS,
	GS_SMOOTH,
	GS_GOODANIMS,
	GS_CITYPROD,
	GS_WINDOWEDMODE,
	GS_RUNINBACKGROUNT,
	GS_SHARPSCALING,
	GS_INTEGERSCALING,
	GS_UISCALE,
	GS_PLAYINTROMOVIE,

	GS_TOTAL
};

static uint32 check[] =
{
	GS_WALK,

	GS_TRADE,
	GS_WONDER,

	GS_POLITICALBORDERS,
	GS_TRADEROUTES,
	GS_WATER,

	GS_CITYINFLUENCE,
	GS_GRID,

	GS_ARMYNAMES,
	GS_CIVFLAGS,
	GS_SMOOTH,
	GS_GOODANIMS,
	GS_CITYPROD,
	GS_WINDOWEDMODE,
	GS_RUNINBACKGROUNT,
	GS_SHARPSCALING,
	GS_INTEGERSCALING,
	GS_UISCALE,
	GS_PLAYINTROMOVIE,

	GS_TOTAL
};

sint32 TransformCityNameAlphaToSliderValue(sint32 cityNameAlpha)
{
	if (cityNameAlpha == pixelutils_TRANSPARENT) {
		return 0;
	} else if (cityNameAlpha ==127) {
		return 1;
	} else if (cityNameAlpha == 159) {
		return 2;
	} else if (cityNameAlpha == 191) {
		return 3;
	} else {
		return 4;
	}
}

sint32 TransformSliderValueToCityNameAlpha(sint32 sliderValue)
{
	switch (sliderValue) {
		case 0:
			return pixelutils_TRANSPARENT;
		case 1:
			return 127;
		case 2:
			return 159;
		case 3:
			return 191;
	}
	return pixelutils_OPAQUE;
}

void graphicsscreen_cityNameAlphaSlide(aui_Control * control, uint32 action, uint32 data, Cookie cookie)
{
	if (action != AUI_RANGER_ACTION_VALUECHANGE) {
		return;
	}
	g_theProfileDB->SetShowCityNameAlpha(TransformSliderValueToCityNameAlpha(s_cityNameAlpha->GetValueX()));
}

void graphicsscreen_initializeValues()
{
	if(g_theProfileDB) {
		s_unitSpeed->SetValue(g_theProfileDB->GetUnitSpeed(), 0);
	} else {
		s_unitSpeed->SetValue(0,0);
	}

	if (g_theProfileDB) {
		s_cityNameAlpha->SetValue(TransformCityNameAlphaToSliderValue(g_theProfileDB->GetShowCityNameAlpha()), 0);
	} else {
		s_cityNameAlpha->SetValue(0, 0);
	}

	s_walk            ->SetState(g_theProfileDB->IsUnitAnim());
	s_trade           ->SetState(g_theProfileDB->IsTradeAnim());
	s_wonder          ->SetState(g_theProfileDB->IsWonderMovies());
	s_politicalBorders->SetState(g_theProfileDB->GetShowPoliticalBorders());
	s_tradeRoutes     ->SetState(g_theProfileDB->GetShowTradeRoutes());
	s_armyNames       ->SetState(g_theProfileDB->GetShowArmyNames());
	s_civflags        ->SetState(g_theProfileDB->IsCivFlags());
	s_smooth          ->SetState(g_theProfileDB->IsSmoothBorders());
	s_goodAnims       ->SetState(g_theProfileDB->IsGoodAnim());
	s_cityInfluence   ->SetState(g_theProfileDB->IsShowCityInfluence());
	s_runInBackground ->SetState(g_theProfileDB->IsRunInBackground());
	s_grid            ->SetState(g_isGridOn);
	s_cityProd        ->SetState(g_theProfileDB->IsShowCityProduction());
	s_playIntroMovie  ->SetState(g_theProfileDB->IsPlayIntroMovie());
#if defined(__AUI_USE_SDL__)
	s_windowedMode    ->SetState(g_theProfileDB->IsWindowedMode());
	s_sharpScaling    ->SetState(g_theProfileDB->IsSharpScaling());
	s_integerScaling  ->SetState(g_theProfileDB->IsIntegerScaling());
#if defined(__ANDROID__)
	graphicsscreen_interfaceSizeLabel();
#else
	s_uiScale         ->SetState(g_theProfileDB->GetUIScale() > 1);
#endif
	s_cursorScale     ->SetState(graphicsscreen_cursorSizeState(g_theProfileDB->GetCursorScale()));
#endif
	if (s_minimapSize)
	{
		s_minimapSizeSetting = true;
		s_minimapSize->SetState(graphicsscreen_minimapSizeState(g_theProfileDB->GetMinimapPercent()));
		s_minimapSizeSetting = false;
	}
}


sint32	graphicsscreen_displayMyWindow()
{
	sint32 retval=0;
	if (!s_graphicsWindow) {
		retval = graphicsscreen_Initialize();
	} else {
		graphicsscreen_initializeValues();
	}

	AUI_ERRCODE auiErr  = g_c3ui->AddWindow(s_graphicsWindow);
	Assert( auiErr == AUI_ERRCODE_OK );
	keypress_RegisterHandler(s_graphicsWindow);

	s_unitAnimToggled = FALSE;
	s_goodAnimToggled = FALSE;

	return retval;
}

sint32 graphicsscreen_removeMyWindow(uint32 action)
{
	if ( action != (uint32)AUI_BUTTON_ACTION_EXECUTE ) return 0;

	AUI_ERRCODE auiErr = g_c3ui->RemoveWindow( s_graphicsWindow->Id() );
	Assert( auiErr == AUI_ERRCODE_OK );
	keypress_RemoveHandler(s_graphicsWindow);

	return 1;
}


AUI_ERRCODE graphicsscreen_Initialize( void )
{
	s_gridToggled = FALSE;
	s_cityInfluenceToggled = FALSE;
	s_politicalBordersToggled = FALSE;

	if ( s_graphicsWindow ) return AUI_ERRCODE_OK;

	AUI_ERRCODE errcode = AUI_ERRCODE_OK;
	MBCHAR		windowBlock[ k_AUI_LDL_MAXBLOCK + 1 ];

	strcpy(windowBlock, "GraphicsWindow");
	s_graphicsWindow = new c3_PopupWindow(
		&errcode,
		aui_UniqueId(),
		windowBlock,
		16,
		AUI_WINDOW_TYPE_FLOATING,
		false );
	Assert( AUI_NEWOK(s_graphicsWindow, errcode) );
	if ( !AUI_NEWOK(s_graphicsWindow, errcode) ) return errcode;

	s_graphicsWindow->SetStronglyModal(TRUE);

	s_walk             = spNew_aui_Switch  (&errcode, windowBlock, "WalkButton",             graphicsscreen_checkPress, &check[GS_WALK]);
	s_trade            = spNew_aui_Switch  (&errcode, windowBlock, "TradeButton",            graphicsscreen_checkPress, &check[GS_TRADE]);
	s_wonder           = spNew_aui_Switch  (&errcode, windowBlock, "WonderButton",           graphicsscreen_checkPress, &check[GS_WONDER]);
	s_politicalBorders = spNew_aui_Switch  (&errcode, windowBlock, "PoliticalBordersButton", graphicsscreen_checkPress, &check[GS_POLITICALBORDERS]);
	s_tradeRoutes      = spNew_aui_Switch  (&errcode, windowBlock, "TradeRoutesButton",      graphicsscreen_checkPress, &check[GS_TRADEROUTES]);
	s_cityInfluence    = spNew_aui_Switch  (&errcode, windowBlock, "CityInflenceButton",     graphicsscreen_checkPress, &check[GS_CITYINFLUENCE]);
	s_grid             = spNew_aui_Switch  (&errcode, windowBlock, "GridButton",             graphicsscreen_checkPress, &check[GS_GRID]);
	s_armyNames        = spNew_aui_Switch  (&errcode, windowBlock, "ArmyNamesButton",        graphicsscreen_checkPress, &check[GS_ARMYNAMES]);
	s_civflags         = spNew_aui_Switch  (&errcode, windowBlock, "CivFlagButton",          graphicsscreen_checkPress, &check[GS_CIVFLAGS]);

	s_resScreenButton  = spNew_ctp2_Button (&errcode, windowBlock, "ResolutionButton",       graphicsscreen_selectResolution);

	s_smooth           = spNew_aui_Switch  (&errcode, windowBlock, "SmoothButton",           graphicsscreen_checkPress, &check[GS_SMOOTH]);
	s_goodAnims        = spNew_aui_Switch  (&errcode, windowBlock, "GoodsButton",            graphicsscreen_checkPress, &check[GS_GOODANIMS]);
	s_runInBackground  = spNew_aui_Switch  (&errcode, windowBlock, "RunInBackgroundButton",  graphicsscreen_checkPress, &check[GS_RUNINBACKGROUNT]);
	s_cityProd         = spNew_aui_Switch  (&errcode, windowBlock, "ShowCityProdButton",     graphicsscreen_checkPress, &check[GS_CITYPROD]);
	s_playIntroMovie   = spNew_aui_Switch  (&errcode, windowBlock, "PlayIntroMovieButton",   graphicsscreen_checkPress, &check[GS_PLAYINTROMOVIE]);
#if defined(__AUI_USE_SDL__)
	s_windowedMode     = spNew_aui_Switch  (&errcode, windowBlock, "WindowedModeButton",     graphicsscreen_checkPress, &check[GS_WINDOWEDMODE]);
	s_sharpScaling     = spNew_aui_Switch  (&errcode, windowBlock, "SharpScalingButton",     graphicsscreen_checkPress, &check[GS_SHARPSCALING]);
	s_integerScaling   = spNew_aui_Switch  (&errcode, windowBlock, "IntegerScalingButton",   graphicsscreen_checkPress, &check[GS_INTEGERSCALING]);
#if defined(__ANDROID__)
	// Android: the switch is the interface size (InterfacePercent), each tap
	// the next size.
	s_uiScale          = spNew_aui_Switch  (&errcode, windowBlock, "UIScaleButton",          graphicsscreen_interfaceSizePress);
#else
	s_uiScale          = spNew_aui_Switch  (&errcode, windowBlock, "UIScaleButton",          graphicsscreen_checkPress, &check[GS_UISCALE]);
#endif
	s_cursorScale      = spNew_aui_Switch  (&errcode, windowBlock, "CursorScaleButton",      graphicsscreen_cursorScalePress);
#endif
	s_minimapSize      = spNew_aui_Switch  (&errcode, windowBlock, "MinimapSizeButton",      graphicsscreen_minimapSizePress);
	s_unitSpeed        = spNew_C3Slider    (&errcode, windowBlock, "UnitSpeedSlider",        graphicsscreen_unitSpeedSlide);
	s_unitSpeedN       = spNew_c3_Static   (&errcode, windowBlock, "UnitSpeedName");

	s_cityNameAlpha    = spNew_C3Slider    (&errcode, windowBlock, "CityNameAlphaSlider",    graphicsscreen_cityNameAlphaSlide);
	s_cityNameAlphaN   = spNew_c3_Static   (&errcode, windowBlock, "CityNameAlphaName");

	graphicsscreen_initializeValues();

	MBCHAR block[ k_AUI_LDL_MAXBLOCK + 1 ];
	sprintf( block, "%s.%s", windowBlock, "Name" );
	s_graphicsWindow->AddTitle( block );
	s_graphicsWindow->AddClose( graphicsscreen_exitPress );

	errcode = aui_Ldl::SetupHeirarchyFromRoot( windowBlock );
	Assert( AUI_SUCCESS(errcode) );

	return AUI_ERRCODE_OK;
}

void graphicsscreen_Cleanup()
{
	if (g_c3ui && s_graphicsWindow)
	{
		g_c3ui->RemoveWindow(s_graphicsWindow->Id());
		keypress_RemoveHandler(s_graphicsWindow);
	}

#define mycleanup(mypointer) { delete mypointer; mypointer = NULL; };
	mycleanup(s_walk);
	mycleanup(s_trade);
	mycleanup(s_wonder);
	mycleanup(s_cityInfluence);
	mycleanup(s_grid);
	mycleanup(s_politicalBorders);
	mycleanup(s_tradeRoutes);
	mycleanup(s_resScreenButton);
	mycleanup(s_unitSpeed);
	mycleanup(s_unitSpeedN);
	mycleanup(s_cityNameAlpha);
	mycleanup(s_cityNameAlphaN);
	mycleanup(s_graphicsWindow);
	mycleanup(s_armyNames);
	mycleanup(s_civflags);
	mycleanup(s_smooth);
	mycleanup(s_goodAnims);
	mycleanup(s_runInBackground);
	mycleanup(s_cityProd);
	mycleanup(s_playIntroMovie);
#if defined(__AUI_USE_SDL__)
	mycleanup(s_windowedMode);
	mycleanup(s_sharpScaling);
	mycleanup(s_integerScaling);
	mycleanup(s_uiScale);
	mycleanup(s_cursorScale);
	mycleanup(s_minimapSize);
#endif
#undef mycleanup
}

void graphicsscreen_screensizeSelect(aui_Control *control, uint32 action, uint32 data, Cookie cookie )
{
	if ( action != (uint32)AUI_LISTBOX_ACTION_SELECT  ) return;

	if(s_graphicsWindow) callbackSetSelected(control,cookie);
}

void graphicsscreen_exitPress(aui_Control *control, uint32 action, uint32 data, Cookie cookie )
{
	if ( action != (uint32)AUI_BUTTON_ACTION_EXECUTE ) return;

	if (g_civApp->IsGameLoaded()) {
		if (s_gridToggled) {
			if (g_tiledMap) {
				g_tiledMap->Refresh();
				g_tiledMap->InvalidateMap();
			}
		}
		if (s_cityInfluenceToggled || s_politicalBordersToggled) {
			if (g_tiledMap) {
				g_tiledMap->Refresh();
				g_tiledMap->InvalidateMap();
			}
		}
		if (s_unitAnimToggled) {
			if (g_civApp->IsGameLoaded()) {
				g_unitSpriteGroupList->RefreshBasicLoads(GROUPTYPE_UNIT);
			}
		}
		if (s_goodAnimToggled) {
			if (g_civApp->IsGameLoaded()) {
				g_goodSpriteGroupList->RefreshBasicLoads(GROUPTYPE_GOOD);
			}
			if (g_tiledMap) {
				g_tiledMap->ReloadGoodActors(); // reloads goods according to g_theProfileDB->IsGoodAnim()
				g_tiledMap->InvalidateMap();
			}
		}
	}

	g_theProfileDB->Save();

	graphicsscreen_removeMyWindow(action);
}

void graphicsscreen_checkPress(aui_Control *control, uint32 action, uint32 data, Cookie cookie )
{
	if ( action != (uint32)AUI_SWITCH_ACTION_PRESS ) return;

	uint32 checkbox = *((uint32*)cookie.m_voidPtr);
	void (ProfileDB::*func)(BOOL) = 0;
	uint32 state = data;

	switch(checkbox) {
	case GS_WALK:
		func = &ProfileDB::SetUnitAnim;
		s_unitAnimToggled = TRUE;
		break;
	case GS_TRADE:
		func = &ProfileDB::SetTradeAnim;
		break;
	case GS_WONDER:
		func = &ProfileDB::SetWonderMovies;
		break;
	case GS_POLITICALBORDERS:
		func = &ProfileDB::SetShowPoliticalBorders;
		s_politicalBordersToggled = TRUE;
		break;
	case GS_TRADEROUTES:
		func = &ProfileDB::SetShowTradeRoutes;
		break;
	case GS_CITYINFLUENCE:
		func = NULL;
		g_theProfileDB->SetShowCityInfluence(!state);
		s_cityInfluenceToggled = TRUE;
		break;
	case GS_GRID:
		func = NULL;
		g_isGridOn = !state;
		s_gridToggled = TRUE;
		break;
	case GS_ARMYNAMES:
		func = &ProfileDB::SetShowArmyNames;
		break;
	case GS_CIVFLAGS:
		func = &ProfileDB::SetShowCivFlags;
		break;
	case GS_SMOOTH:
		func = &ProfileDB::SetShowSmooth;
		break;
	case GS_GOODANIMS:
		func = &ProfileDB::SetGoodAnim;
		s_goodAnimToggled = TRUE;
		break;
	case GS_RUNINBACKGROUNT:
		func = &ProfileDB::SetRunInBackground;
		break;
	case GS_CITYPROD:
		func = &ProfileDB::SetShowCityProduction;
		break;
	case GS_PLAYINTROMOVIE:
		// Saved when the window closes; read at the next start
		func = &ProfileDB::SetPlayIntroMovie;
		break;
#if defined(__AUI_USE_SDL__)
	case GS_WINDOWEDMODE:
		func = &ProfileDB::SetWindowedMode;
		break;
	case GS_SHARPSCALING:
		g_theProfileDB->SetSharpScaling(state ? FALSE : TRUE);
		g_c3ui->ApplyScalingOptions();
		break;
	case GS_INTEGERSCALING:
		g_theProfileDB->SetIntegerScaling(state ? FALSE : TRUE);
		g_c3ui->ApplyScalingOptions();
		break;
	case GS_UISCALE:
		// Large interface: everything drawn at twice the size, at the full
		// screen resolution (UIScale 2, see doc/HIGHRES.md). The screen is
		// built at start-up, so this takes effect after a restart.
		g_theProfileDB->SetUIScale(state ? 1 : 2);
#endif
	break;
	case GS_TOTAL:  break;
	default:  Assert(0); break;
	};

	if(func)
		(g_theProfileDB->*func)(state ? FALSE : TRUE);
}

#if defined(__AUI_USE_SDL__)
// The cursor size switch has a state per size; it reports its new state when
// clicked. The cursor is made again at once.
#if defined(__ANDROID__)
// Interface sizes in percent: the next tap takes the next one that fits the
// screen (at least 800x600 interface pixels), after the largest back to 100.
static sint32 const s_interfaceSizes[] = { 100, 125, 150, 175, 200 };
static bool         s_interfaceSizeSetting = false;

static sint32 graphicsscreen_maxInterfacePercent()
{
	int width = 0, height = 0;
	SDL_DisplayMode mode;
	if (SDL_GetDesktopDisplayMode(0, &mode) == 0)
	{
		width  = mode.w;
		height = mode.h;
	}
	if (width <= 0 || height <= 0) return 100;
	return std::max<sint32>(100, std::min<sint32>(width * 100 / 800, height * 100 / 600));
}

static void graphicsscreen_interfaceSizeLabel()
{
	sint32 const percent = std::min<sint32>(std::max<sint32>(g_theProfileDB->GetInterfacePercent(), 100),
	                                        graphicsscreen_maxInterfacePercent());
	MBCHAR const * format = g_theStringDB->GetNameStr("str_ldl_Interface_Size");
	MBCHAR label[128];
	snprintf(label, sizeof(label), format ? format : "Interface Size %d%% (after restart)", percent);

	aui_StringTable * table = s_uiScale->m_stringTable;
	for (size_t i = 0; table && i < table->GetNumStrings(); ++i)
	{
		table->SetString(label, i);
	}
	s_interfaceSizeSetting = true;
	s_uiScale->SetState(percent > 100 ? 1 : 0);
	s_interfaceSizeSetting = false;
	s_uiScale->ShouldDraw(TRUE);
}

static void graphicsscreen_interfaceSizePress(aui_Control *control, uint32 action, uint32 data, Cookie cookie)
{
	// The switch calls this from its constructor too (s_uiScale not set yet):
	// that is not a tap.
	if (s_interfaceSizeSetting || !s_uiScale) return;
	if (action != (uint32)AUI_SWITCH_ACTION_ON && action != (uint32)AUI_SWITCH_ACTION_OFF) return;

	sint32 const current = std::max<sint32>(g_theProfileDB->GetInterfacePercent(), 100);
	sint32 const largest = graphicsscreen_maxInterfacePercent();
	sint32 next = 100;
	for (size_t i = 0; i < sizeof(s_interfaceSizes) / sizeof(s_interfaceSizes[0]); ++i)
	{
		if (s_interfaceSizes[i] > current)
		{
			next = s_interfaceSizes[i];
			break;
		}
	}
	// The largest size that fits counts as a step of its own.
	if (next > largest)
	{
		next = (current < largest) ? largest : 100;
	}
	g_theProfileDB->SetInterfacePercent(next);
	graphicsscreen_interfaceSizeLabel();
}
#endif

// The minimap takes its new size at once.
static void graphicsscreen_minimapSizePress(aui_Control *control, uint32 action, uint32 data, Cookie cookie)
{
	if (s_minimapSizeSetting || !s_minimapSize) return;
	if (action != (uint32)AUI_SWITCH_ACTION_ON && action != (uint32)AUI_SWITCH_ACTION_OFF) return;
	if (data >= GS_MINIMAP_SIZES) return;

	g_theProfileDB->SetMinimapPercent(s_minimapSizes[data]);
	radarwindow_Layout();
}

static void graphicsscreen_cursorScalePress(aui_Control *control, uint32 action, uint32 data, Cookie cookie)
{
	if (action != (uint32)AUI_SWITCH_ACTION_ON && action != (uint32)AUI_SWITCH_ACTION_OFF) return;
	if (data >= GS_CURSOR_SIZES) return;

	g_theProfileDB->SetCursorScale(s_cursorSizes[data]);

	aui_SDLMouse *mouse = g_c3ui ? dynamic_cast<aui_SDLMouse *>(g_c3ui->TheMouse()) : NULL;
	if (mouse)
	{
		mouse->RefreshCursor();
	}
}
#endif

void graphicsscreen_selectResolution(aui_Control *control, uint32 action, uint32 data, Cookie cookie)
{
	if ( action != (uint32)AUI_BUTTON_ACTION_EXECUTE ) return;

	if ( graphicsscreen_removeMyWindow(action) ) {
		graphicsresscreen_displayMyWindow();
	}
}

void graphicsscreen_brightSlide(aui_Control *control, uint32 action, uint32 data, Cookie cookie )
{

}
void graphicsscreen_gammaSlide(aui_Control *control, uint32 action, uint32 data, Cookie cookie )
{

}
void graphicsscreen_colorSlide(aui_Control *control, uint32 action, uint32 data, Cookie cookie )
{

}
void graphicsscreen_contrastSlide(aui_Control *control, uint32 action, uint32 data, Cookie cookie )
{

}

void graphicsscreen_unitSpeedSlide(aui_Control *control, uint32 action, uint32 data, Cookie cookie )
{
	if ( action != AUI_RANGER_ACTION_VALUECHANGE ) return;

	g_theProfileDB->SetUnitSpeed(s_unitSpeed->GetValueX());
}

void graphicsscreen_getValues(sint32 &bright, sint32 &gamma, sint32 &color,sint32 &contrast)
{
	bright			= s_bright->GetValueX();
	gamma			= s_gamma->GetValueX();
	color			= s_color->GetValueX();
	contrast		= s_contrast->GetValueX();
}
