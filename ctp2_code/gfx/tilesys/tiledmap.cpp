//----------------------------------------------------------------------------
//
// Project      : Call To Power 2
// File type    : C++ source
// Description  : Tile map handling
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
// _DEBUG
// - Set when generating the debug version
//
// _SMALL_MAPPOINTS
// - Use 2D world when set, add 3rd dimension (CTP1 space layer) when not set.
//
// __BIG_DIRTY_BLITS__
// __USING_SPANS__
//
//----------------------------------------------------------------------------
//
// Modifications from the original Activision code:
//
// - Make sure that cities created by the scenario editor keep their style and
//   their size. The last created city by the scenario editor is now selected.
//	 By Martin Gühmann.
// - Map wrapping corrected.
// - Possible leaks/invalid accesses corrected.
// - Current terrain improvements are displayed instead of those from the
//   last visit if the fog of war is toggled off. - Dec 24th 2004 - Martin Gühmann
// - With fog of war off the current city sprites and unit sprites at the
//   right position are displayed. - Dec. 25th 2004 - Martin Gühmann
// - Improved destructor (useless code removed, corrected delete [])
// - Removed .NET compiler warnings. - April 23rd 2005 Martin Gühmann
// - Prevented crashes on game startup and exit.
// - The good sprite index is now retrieved from the resource database
//   instaed of good sprite state database. (Aug 29th 2005 Martin Gühmann)
// - Initialized local variables. (Sep 9th 2005 Martin Gühmann)
// - Made government modified for units work here. (July 29th 2006 Martin Gühmann)
// - added debugai profile switch - E 4-3-2007
// - When yes the debugai switch causes a crash
// - Full city radius is now drawn around settlers. (30-Jan-2008 Martin Gühmann)
// - Changed colour of maximum zoom grid from white to black. (12-Mar-2009 Maq)
//
//----------------------------------------------------------------------------

#include "c3.h"
#include "tiledmap.h"

#include "AICause.h"
#include <vector>
#include <algorithm>                    // std::fill
#include "ArmyData.h"
#include "aui.h"
#include "aui_blitter.h"
#include "aui_surface.h"
#include "aui_Factory.h"
#include "aui_dirtylist.h"
#include "aui_stringtable.h"
#include "background.h"
#include "BaseTile.h"
#include "c3errors.h"
#include "c3_popupwindow.h"
#include "c3ui.h"
#include "c3window.h"
#include "Cell.h"
#include "cellunitlist.h"
#include "citydata.h"
#include "CityInfluenceIterator.h"
#include "CityRadius.h"
#include "civarchive.h"
#include "CivPaths.h"                   // g_civPaths
#include "colorset.h"                   // g_colorSet
#include "ctp2_button.h"
#include "ctp2_Window.h"
#include "director.h"                   // g_director
#include "EffectActor.h"
#include "gamefile.h"
#include "gfx_options.h"
#include "GoodActor.h"
#include "GoodyHuts.h"
#include "grabitem.h"
#include "MapPoint.h"
#include "maputils.h"
#include "MoveFlags.h"
#include "network.h"
#include "pixelutils.h"
#include "player.h"                     // g_player
#include "pointerlist.h"
#include "primitives.h"
#include "profileDB.h"                  // g_theProfileDB
#include "radarmap.h"                   // g_radarMap
#include "radarwindow.h"
#include "ResourceRecord.h"
#include "scenarioeditor.h"
#include "screenmanager.h"
#include "SelItem.h"                    // g_selected_item
#include "SlicEngine.h"
#include "Sprite.h"
#include "spriteeditor.h"
#include "StrDB.h"                      // g_theStringDB
#include "TerrainImprovementRecord.h"
#include "TerrainRecord.h"
#include "terrainutil.h"
#include "TerrImprove.h"
#include "TerrImproveData.h"
#include "TerrImprovePool.h"
#include "tiffutils.h"
#include "TileDrawRoad.h"
#include "TileInfo.h"
#include "tileset.h"
#include "maplabelcanvas.h"
#include "tileutils.h"
#include "TradePool.h"
#include "TradeRoute.h"
#include "TradeRouteData.h"
#include "TurnCnt.h"                    // g_turn
#include "UnitActor.h"
#include "UnitData.h"
#include "UnitRecord.h"
#include "UnitSpriteGroup.h"
#include "UnseenCell.h"
#include "World.h"                      // g_theWorld

extern C3UI             *g_c3ui;
extern sint32           g_is565Format;
extern Background       *g_background;
extern RECT             g_backgroundViewport;
extern sint32           g_uiScale;  // civ3_main.cpp; also the background window's surface scale (Background::CreateSurface)
extern ScreenManager    *g_screenManager;
extern SpriteEditWindow *g_spriteEditWindow;
extern GrabItem         *g_grabbedItem;
extern sint32           g_tradeSelectedState;
extern sint32           g_fog_toggle;
extern sint32           g_god;
extern sint32           g_isCheatModeOn;
extern TiledMap         *g_tiledMap;
extern BOOL             g_show_ai_dbg;
extern sint32           g_modalWindow;

sint32      g_unitNum               = -1;
sint32      g_cityNum               = -1;
BOOL        g_killMode              = FALSE;
sint32      g_tileImprovementMode   = 0;
BOOL        g_isTransportOn         = FALSE;
sint32      g_isFastCpu             = 1;
sint32      g_isGridOn              = 0;
sint32      g_placeGoodsMode        = FALSE;
BOOL	    g_drawArmyClumps;

sint32 s_zoomTilePixelWidth[k_MAX_ZOOM_LEVELS]  = {48, 56, 64, 72, 80, 88, 96, 24, 32, 40};
sint32 s_zoomTilePixelHeight[k_MAX_ZOOM_LEVELS] = {24, 28, 32, 36, 40, 44, 48, 12, 16, 20};
sint32 s_zoomTileGridHeight[k_MAX_ZOOM_LEVELS]  = {36, 42, 48, 54, 60, 66, 72, 18, 24, 30};
sint32 s_zoomTileHeadroom[k_MAX_ZOOM_LEVELS]    = {12, 14, 16, 18, 20, 22, 24,  6,  8, 10};
double s_zoomTileScale[k_MAX_ZOOM_LEVELS]       = {0.5, 0.58333, 0.66667, 0.75, 0.83333, 0.91667, 1.0, 0.25, 0.33333, 0.41667};

namespace
{
    RECT const          RECT_INVISIBLE      = {0, 0, 0, 0};
}

TiledMap::TiledMap(MapPoint &size)
:
#if defined(_DEBUG)
	num_loops               (1.0f),
	num_rects               (0.0f),
#endif
    m_zoomLevel             (k_ZOOM_NORMAL),
	m_zoomCallback          (NULL),
	m_numViewZooms          (0),
	m_viewZoomLevel         (0),
	m_displayFactor         (1),
	m_uiScale               (g_uiScale > 1 ? g_uiScale : 1),
	m_viewLogicalWidth      (0),
	m_viewLogicalHeight     (0),
	m_mixSurface            (NULL),
	m_presentList           (new aui_DirtyList),
	m_isScrolling           (false),
	m_surface               (NULL),
	m_mapSurface            (NULL),
	m_lockedSurface         (NULL),
	m_surfBase              (NULL),
	m_surfWidth             (0),
	m_surfHeight            (0),
	m_surfPitch             (0),
	m_surfIsLocked          (false),
    m_displayRect           (RECT_INVISIBLE),
    m_surfaceRect           (RECT_INVISIBLE),
	m_mapBounds             (RECT_INVISIBLE),
	m_mapViewRect           (RECT_INVISIBLE),
    m_scale                 (1.0),
	m_smoothOffsetX         (0),
    m_smoothOffsetY         (0),
	m_smoothLastX           (0),
    m_smoothLastY           (0),
	m_panX                  (0),
	m_panY                  (0),
	m_mapScrolled           (false),
	m_gliding               (false),
	m_glideTotalX           (0),
	m_glideTotalY           (0),
	m_glideDoneX            (0),
	m_glideDoneY            (0),
	m_glideStart            (0),
	m_overlayActive         (false),
	m_overlayRec            (NULL),
	m_overlayPos            (),
	m_overlayColor          (0),
	m_tileSet               (NULL),
	m_baseTileSet           (NULL),
	m_hdTileSet             (NULL),
    m_hiliteMouseTile       (),
	m_drawHilite            (false),
#ifdef __USING_SPANS__
    m_mapDirtyList          (NULL),
	m_mixDirtyList          (NULL),
	m_oldMixDirtyList       (NULL),
#else
    m_mapDirtyList          (new aui_DirtyList),
	m_mixDirtyList          (new aui_DirtyList),
	m_oldMixDirtyList       (new aui_DirtyList),
#endif
	m_localVision           (NULL),
	m_nextPlayer            (false),
	m_oldPlayer             (PLAYER_INDEX_INVALID),
	m_font                  (NULL),
	m_gridWidth             (0),
	m_gridHeight            (0),
	m_one_over_gridWidth    (1.0f),
	m_one_over_gridHeight   (1.0f),
	m_gridRects             (NULL),
	m_chatRect              (RECT_INVISIBLE),
	m_bannerUntil           (0),
	m_postTexts             (),
	m_recordPostTexts       (false),
	m_lastLabelRects        (),
	m_boxSelecting          (false),
	m_boxStart              ()
{
	// Draws from the game's tileset until LoadTileset finds an HD one.
	g_tileArtScale = 1;

    std::fill(m_fortifyString, m_fortifyString + 4, 0);
    std::copy(s_zoomTilePixelWidth, s_zoomTilePixelWidth + k_MAX_ZOOM_LEVELS,
              m_zoomTilePixelWidth
             );
    std::copy(s_zoomTilePixelHeight, s_zoomTilePixelHeight + k_MAX_ZOOM_LEVELS,
              m_zoomTilePixelHeight
             );
    std::copy(s_zoomTilePixelWidth, s_zoomTilePixelWidth + k_MAX_ZOOM_LEVELS,
              m_zoomTilePixelWidth
             );
    std::copy(s_zoomTileGridHeight, s_zoomTileGridHeight + k_MAX_ZOOM_LEVELS,
              m_zoomTileGridHeight
             );
    std::copy(s_zoomTileHeadroom, s_zoomTileHeadroom + k_MAX_ZOOM_LEVELS,
              m_zoomTileHeadroom
             );
    std::copy(s_zoomTileScale, s_zoomTileScale + k_MAX_ZOOM_LEVELS,
              m_zoomTileScale
             );

	SetRect(&m_mapBounds, 0, 0, size.x, size.y);
	BuildViewZoomTable();
	m_displayFactor = m_viewZoom[m_viewZoomLevel].displayFactor;
	SetZoomLevel(m_viewZoom[m_viewZoomLevel].renderLevel);
	GenerateHitMask();  // fills m_tileHitMask[]

	AUI_ERRCODE         errcode     = AUI_ERRCODE_OK;
	aui_StringTable	*   stringTable =
	    new aui_StringTable(&errcode, "TiledMapFontStringTable");

	if (AUI_NEWOK(stringTable, errcode))
	{
		const MBCHAR *    fontNameString  = stringTable->GetString(0);
		const MBCHAR *    fontSizeString  = stringTable->GetString(1);

		m_font = g_c3ui->LoadBitmapFont(fontNameString);
		Assert(m_font);
		m_font->SetPointSize(atoi(fontSizeString));

		const MBCHAR *    fString         = stringTable->GetString(2);
		strncpy(m_fortifyString, fString, 3);
	}

	delete stringTable;
}

TiledMap::~TiledMap()
{
	DeleteGrid();

	if (g_c3ui && m_font)
	{
		g_c3ui->UnloadBitmapFont(m_font);
	}
	delete m_mapSurface;
	delete m_mixSurface;
	delete m_presentList;
	delete m_mixDirtyList;
	delete m_oldMixDirtyList;
	delete m_mapDirtyList;
	if (m_tileSet != m_baseTileSet && m_tileSet != m_hdTileSet)
	{
		delete m_tileSet;
	}
	delete m_baseTileSet;
	delete m_hdTileSet;
	g_tileArtScale = 1;
	// m_localVision    not deleted: reference only
	// m_surface        not deleted: reference only
	// m_surfBase       not deleted: reference only
	// m_overlayRec     not deleted: reference only
	// m_lockedSurface  not deleted: reference only
}

sint32 TiledMap::Initialize(RECT *viewRect)
{
	// viewRect is the background window: the screen plus margins (see
	// backgroundWin_Initialize), in logical pixels. The map's surfaces are
	// sized from it for the display factor (MapSurfaceWidth); at display
	// factor 1 and UIScale 1 they are the window's size, as they always were.
	// The window also has the smooth scrolling room, k_MAP_PAN_MARGIN_*.
	// The window's margins are in logical pixels, sized for the original
	// tiles whatever tileset the map draws from.
	m_viewLogicalWidth  = (viewRect->right - viewRect->left) - 5 * k_TILE_GRID_WIDTH_1X / 2 - k_MAP_PAN_MARGIN_WIDTH;
	m_viewLogicalHeight = (viewRect->bottom - viewRect->top) - 2 * k_TILE_GRID_HEIGHT_1X - k_MAP_PAN_MARGIN_HEIGHT;

	AUI_ERRCODE errcode = AllocateMapSurfaces();
	if (errcode != AUI_ERRCODE_OK) return errcode;

	PlaceBackground();

	CalculateMetrics();

	m_localVision = g_player[g_selected_item->GetVisiblePlayer()]->m_vision;

	Assert(m_localVision);

	m_localVision->SetAmOnScreen(true);

	return AUI_ERRCODE_OK;
}

//----------------------------------------------------------------------------
// The map at a display factor (see tiledmap.h, MapToLogical)
//----------------------------------------------------------------------------

// The view zoom levels, as tile widths in logical pixels. 48 to 96 are the
// original levels; 144 and 192 show the art enlarged. 24 to 44 only exist at
// UIScale 2, where they are drawn at the real resolution (48 to 88 pixels);
// BuildViewZoomTable leaves out widths the art cannot be drawn at.
static sint32 const s_viewZoomTileWidth[] = {24, 28, 32, 36, 40, 44, 48, 56, 64, 72, 80, 88, 96, 144, 192};
static sint32 const s_viewZoomDefaultTileWidth = 96;

void TiledMap::BuildViewZoomTable()
{
	m_numViewZooms  = 0;
	m_viewZoomLevel = 0;

	for (size_t i = 0; i < sizeof(s_viewZoomTileWidth) / sizeof(s_viewZoomTileWidth[0]); ++i)
	{
		sint32 const realWidth = s_viewZoomTileWidth[i] * m_uiScale;

		// The HD tileset where the screen shows tiles larger than the
		// original art: there its map pixel grid is twice as fine, so the
		// levels that enlarged the original art draw HD art instead.
		sint32 const artScale =
			(m_hdTileSet && realWidth > s_zoomTilePixelWidth[k_ZOOM_LARGEST]) ? 2 : 1;

		// The smallest display factor whose map tile is one the art can be
		// drawn at: the most detail the screen can show.
		for (sint32 factor = 1; factor <= 4; factor *= 2)
		{
			if (realWidth % factor != 0) continue;

			sint32 const mapWidth = realWidth / factor;
			sint32 level = -1;
			for (sint32 r = 0; r < k_MAX_ZOOM_LEVELS; ++r)
			{
#if !defined(__ANDROID__)
				if (r >= k_ZOOM_EXTRA_FIRST) continue;
#endif
				if (s_zoomTilePixelWidth[r] * artScale == mapWidth) level = r;
			}
			if (level < 0) continue;

			if (m_numViewZooms < k_MAX_VIEW_ZOOM_LEVELS)
			{
				if (s_viewZoomTileWidth[i] == s_viewZoomDefaultTileWidth)
				{
					m_viewZoomLevel = m_numViewZooms;
				}
				m_viewZoom[m_numViewZooms].renderLevel   = level;
				m_viewZoom[m_numViewZooms].displayFactor = factor;
				m_viewZoom[m_numViewZooms].artScale      = artScale;
				++m_numViewZooms;
			}
			break;
		}
	}

	Assert(m_numViewZooms > 0);
	if (m_numViewZooms == 0)
	{
		m_viewZoom[0].renderLevel   = k_ZOOM_NORMAL;
		m_viewZoom[0].displayFactor = 1;
		m_viewZoom[0].artScale      = 1;
		m_numViewZooms = 1;
	}
}

void TiledMap::ApplyViewZoom()
{
	ViewZoom const & zoom = m_viewZoom[m_viewZoomLevel];
	m_displayFactor = zoom.displayFactor;
	SetArtScale(zoom.artScale);
	SetZoomLevel(zoom.renderLevel);
	ZoomHitMask();
}

void TiledMap::SetArtScale(sint32 artScale)
{
	if (artScale != 2 || !m_hdTileSet)
	{
		artScale = 1;
	}

	g_tileArtScale = artScale;
	if (m_baseTileSet)
	{
		m_tileSet = (artScale == 2) ? m_hdTileSet : m_baseTileSet;
	}

	for (sint32 i = 0; i < k_MAX_ZOOM_LEVELS; ++i)
	{
		m_zoomTilePixelWidth[i]  = s_zoomTilePixelWidth[i]  * artScale;
		m_zoomTilePixelHeight[i] = s_zoomTilePixelHeight[i] * artScale;
		m_zoomTileGridHeight[i]  = s_zoomTileGridHeight[i]  * artScale;
		m_zoomTileHeadroom[i]    = s_zoomTileHeadroom[i]    * artScale;
	}

	GenerateHitMask();
	ZoomHitMask();
}

TiledMap::OriginalTileArt::OriginalTileArt()
:
	m_previous(g_tileArtScale)
{
	if (m_previous != 1 && g_tiledMap)
	{
		g_tiledMap->SetArtScale(1);
	}
}

TiledMap::OriginalTileArt::~OriginalTileArt()
{
	if (m_previous != 1 && g_tiledMap)
	{
		g_tiledMap->SetArtScale(m_previous);
	}
}

// The part of the screen the map covers, in map pixels at a display factor.
sint32 TiledMap::ScreenMapWidth(sint32 displayFactor) const
{
	return (m_viewLogicalWidth * m_uiScale + displayFactor - 1) / displayFactor;
}

sint32 TiledMap::ScreenMapHeight(sint32 displayFactor) const
{
	return (m_viewLogicalHeight * m_uiScale + displayFactor - 1) / displayFactor;
}

// The map's surfaces: the screen plus the same margins the background window
// has (backgroundWin_Initialize), in map pixels. The margins stay in map
// pixels because they are there for the largest map tile, which is 96 map
// pixels at every display factor. Even sizes, as ScrollPixels and PresentMix
// work on pixel pairs.
sint32 TiledMap::MapSurfaceWidth(sint32 displayFactor) const
{
	sint32 const width = ScreenMapWidth(displayFactor) + 5 * k_TILE_GRID_WIDTH / 2;
	return width + (width & 1);
}

sint32 TiledMap::MapSurfaceHeight(sint32 displayFactor) const
{
	sint32 const height = ScreenMapHeight(displayFactor) + 2 * k_TILE_GRID_HEIGHT;
	return height + (height & 1);
}

AUI_ERRCODE TiledMap::AllocateMapSurfaces()
{
	// Plus the smooth scrolling room (PanView), which is kept out of
	// MapSurfaceWidth/Height: the view zoom and the city maps size their
	// views from those as before.
	sint32 const w = MapSurfaceWidth(m_displayFactor) + k_MAP_PAN_MARGIN_WIDTH;
	sint32 const h = MapSurfaceHeight(m_displayFactor) + k_MAP_PAN_MARGIN_HEIGHT;
	AUI_ERRCODE  errcode = AUI_ERRCODE_OK;

	if (!m_mapSurface || m_mapSurface->Width() != w || m_mapSurface->Height() != h)
	{
		delete m_mapSurface;
		m_mapSurface = aui_Factory::new_Surface(errcode, w, h);
		Assert(m_mapSurface);
		if (!m_mapSurface) return AUI_ERRCODE_MEMALLOCFAILED;
	}

	// At UIScale 1 and display factor 1 map pixels are the background
	// window's pixels: mix straight into its surface, as the game always did.
	// Otherwise mix into a surface of our own and enlarge it in PresentMix.
	if (m_uiScale == 1 && m_displayFactor == 1)
	{
		delete m_mixSurface;
		m_mixSurface = NULL;
	}
	else if (!m_mixSurface || m_mixSurface->Width() != w || m_mixSurface->Height() != h)
	{
		delete m_mixSurface;
		m_mixSurface = aui_Factory::new_Surface(errcode, w, h);
		Assert(m_mixSurface);
		if (!m_mixSurface) return AUI_ERRCODE_MEMALLOCFAILED;
	}

	m_surface = m_mapSurface;

	SetRect(&m_surfaceRect, 0, 0, w, h);
	m_displayRect = m_surfaceRect;
	OffsetRect(&m_displayRect, -m_zoomTilePixelWidth[k_ZOOM_LARGEST], -k_TILE_GRID_HEIGHT);

	// Rectangles from before are in the old map pixels.
	m_mapDirtyList->Flush();
	m_mixDirtyList->Flush();
	m_oldMixDirtyList->Flush();

	DeleteGrid();
	InitGrid(128, 128);

	return AUI_ERRCODE_OK;
}

// Moves the background window so that the map's surface starts one tile left
// of the screen and a tile less the headroom above it (the original layout,
// in map pixels), and sets g_backgroundViewport, the visible part of the
// surface. Replaces the relative window offsets the zoom used to make.
// A pending smooth scroll offset (PanView) moves the window further left and
// up, by less than a column and a half row; the viewport includes that room,
// so that the mix is kept up to date wherever the window is.
void TiledMap::PlaceBackground()
{
	if (!g_background) return;

	sint32 const tileWidth = GetZoomTilePixelWidth();
	sint32 const left      = -tileWidth;
	sint32 const top       = k_TILE_PIXEL_HEADROOM - tileWidth;

	g_background->Move(MapToLogical(left) - m_panX, MapToLogical(top) - m_panY);

	SetRect(&g_backgroundViewport,
	        -left,
	        -top,
	        -left + ScreenMapWidth(m_displayFactor) + tileWidth,
	        -top + ScreenMapHeight(m_displayFactor) + GetZoomTilePixelHeight() / 2);
}

// How long a glide takes, in milliseconds.
static const uint32 k_GLIDE_MS = 260;

bool TiledMap::GlideTo(const MapPoint & pos)
{
	m_gliding = false;
	if (!g_radarMap || !g_theWorld || !g_background) return false;

	// Where CenterMap would put the view, with the same edge limits as
	// UpdateAndClipMapViewRect.
	RECT target = m_mapViewRect;
	g_radarMap->ComputeCenteredMap(pos, &target);
	sint32 const width  = target.right - target.left;
	sint32 const height = target.bottom - target.top;
	if (!g_theWorld->IsXwrap())
	{
		if (target.left < GetMinMapLeft())           target.left = GetMinMapLeft();
		if (target.left + width > GetMaxMapRight())  target.left = GetMaxMapRight() - width;
	}
	if (!g_theWorld->IsYwrap())
	{
		if (target.top < GetMinMapTop())             target.top = GetMinMapTop();
		if (target.top + height > GetMaxMapBottom()) target.top = GetMaxMapBottom() - height;
	}

	// Whole columns and half rows to go, the short way round a wrapping map.
	sint32 columns = target.left - m_mapViewRect.left;
	sint32 rows    = target.top  - m_mapViewRect.top;
	if (g_theWorld->IsXwrap())
	{
		sint32 const w = g_theWorld->GetXWidth();
		if (w > 0)
		{
			columns = ((columns % w) + w) % w;
			if (columns > w / 2) columns -= w;
		}
	}
	if (g_theWorld->IsYwrap())
	{
		sint32 const h = g_theWorld->GetYHeight();
		if (h > 0)
		{
			rows = ((rows % h) + h) % h;
			if (rows > h / 2) rows -= h;
		}
	}

	sint32 const columnWidth = MapToLogical(GetZoomTilePixelWidth());
	sint32 const rowHeight   = MapToLogical(GetZoomTilePixelHeight() / 2);
	if (columnWidth <= 0 || rowHeight <= 0) return false;

	sint32 const dx = columns * columnWidth - m_panX;
	sint32 const dy = rows    * rowHeight   - m_panY;

	// Far away: a long glide would only blur past the map; jump.
	if (abs(columns) > 2 * width || abs(rows) > 2 * height) return false;

	if (dx == 0 && dy == 0) return true;

	m_glideTotalX = dx;
	m_glideTotalY = dy;
	m_glideDoneX  = 0;
	m_glideDoneY  = 0;
	m_glideStart  = GetTickCount();
	m_gliding     = true;
	return true;
}

bool TiledMap::StepGlide()
{
	if (!m_gliding) return false;

	uint32 const elapsed = GetTickCount() - m_glideStart;
	double const t       = (elapsed >= k_GLIDE_MS) ? 1.0 : double(elapsed) / k_GLIDE_MS;
	// Fast at first, slowing into place.
	double const eased   = 1.0 - (1.0 - t) * (1.0 - t) * (1.0 - t);

	sint32 const wantX = sint32(m_glideTotalX * eased + (m_glideTotalX >= 0 ? 0.5 : -0.5));
	sint32 const wantY = sint32(m_glideTotalY * eased + (m_glideTotalY >= 0 ? 0.5 : -0.5));
	sint32 const stepX = wantX - m_glideDoneX;
	sint32 const stepY = wantY - m_glideDoneY;
	m_glideDoneX = wantX;
	m_glideDoneY = wantY;

	if (stepX || stepY)
	{
		PanView(stepX, stepY);
	}

	if (t >= 1.0)
	{
		m_gliding = false;
	}
	return true;
}

void TiledMap::ResetPan()
{
	if (m_panX == 0 && m_panY == 0) return;

	m_panX = 0;
	m_panY = 0;
	PlaceBackground();
}

// Whole steps for PanView: one column or half row at a time for small moves,
// as ScrollMap repaints the uncovered edge best then; larger jumps (a fast
// drag) in chunks smaller than the view, so that ScrollPixels always has
// something to keep.
void TiledMap::ScrollMapSteps(sint32 columns, sint32 rows)
{
	sint32 const maxColumns = std::max<sint32>(1, (m_mapViewRect.right - m_mapViewRect.left) - 1);
	sint32 const maxRows    = std::max<sint32>(1, (m_mapViewRect.bottom - m_mapViewRect.top) - 1);

	while (columns != 0)
	{
		sint32 step = columns;
		if (abs(columns) <= 3)            step = (columns > 0) ? 1 : -1;
		else if (step >  maxColumns)      step =  maxColumns;
		else if (step < -maxColumns)      step = -maxColumns;

		ScrollMap(step, 0);
		columns -= step;
	}

	while (rows != 0)
	{
		sint32 step = rows;
		if (abs(rows) <= 3)               step = (rows > 0) ? 1 : -1;
		else if (step >  maxRows)         step =  maxRows;
		else if (step < -maxRows)         step = -maxRows;

		ScrollMap(0, step);
		rows -= step;
	}
}

namespace
{
	// Splits a pan offset into whole steps and a rest 0 <= rest < size.
	void SplitPan(sint32 offset, sint32 size, sint32 & steps, sint32 & rest)
	{
		steps = offset / size;
		rest  = offset - steps * size;
		if (rest < 0)
		{
			--steps;
			rest += size;
		}
	}

	// Keeps steps within lowest..highest, the steps ScrollMap allows from
	// the current view on a map that does not wrap. A rest needs one more
	// step of room (it shows part of the next column or row), so at a limit
	// the rest is dropped.
	void ClampPan(sint32 lowest, sint32 highest, sint32 & steps, sint32 & rest)
	{
		if (steps > highest || (steps == highest && rest > 0))
		{
			steps = std::max<sint32>(highest, std::min<sint32>(steps, 0));
			rest  = 0;
		}
		if (steps < lowest)
		{
			steps = std::min<sint32>(lowest, std::max<sint32>(steps, 0));
			rest  = 0;
		}
	}
}

bool TiledMap::PanView(sint32 deltaX, sint32 deltaY)
{
	if (g_modalWindow || !g_background) return false;
	if (deltaX == 0 && deltaY == 0) return false;

	// A tile column and a half row, the ScrollMap steps, in logical pixels.
	// Whole numbers at every display factor and UIScale: map tiles are 48 to
	// 96 pixels wide and 24 to 48 high, and D / S is 1/2, 1 or 2.
	sint32 const columnWidth = MapToLogical(GetZoomTilePixelWidth());
	sint32 const rowHeight   = MapToLogical(GetZoomTilePixelHeight() / 2);
	if (columnWidth <= 0 || rowHeight <= 0) return false;

	sint32 columns, restX, rows, restY;
	SplitPan(m_panX + deltaX, columnWidth, columns, restX);
	SplitPan(m_panY + deltaY, rowHeight,   rows,    restY);

	// The same limits as ScrollMap's.
	if (!g_theWorld->IsXwrap())
	{
		ClampPan(GetMinMapLeft() - m_mapViewRect.left, GetMaxMapRight() - m_mapViewRect.right, columns, restX);
	}
	if (!g_theWorld->IsYwrap())
	{
		ClampPan(GetMinMapTop() - m_mapViewRect.top, GetMaxMapBottom() - m_mapViewRect.bottom, rows, restY);
	}

	if (columns == 0 && rows == 0 && restX == m_panX && restY == m_panY)
	{
		return false;
	}

	ScrollMapSteps(columns, rows);

	m_panX = restX;
	m_panY = restY;
	PlaceBackground();

	return true;
}

aui_Surface * TiledMap::GetMixSurface() const
{
	if (m_mixSurface) return m_mixSurface;

	return g_background ? g_background->TheSurface() : NULL;
}

namespace
{
	// Copies a block of 16-bit pixels, enlarging each pixel to factor x factor.
	void EnlargeBlock16
	(
		uint8 *         dest,
		sint32          destPitch,
		uint8 const *   src,
		sint32          srcPitch,
		sint32          width,
		sint32          height,
		sint32          factor
	)
	{
		size_t const destRowBytes = width * factor * sizeof(Pixel16);

		for (sint32 y = 0; y < height; ++y)
		{
			Pixel16 const * s = reinterpret_cast<Pixel16 const *>(src);
			Pixel16 *       d = reinterpret_cast<Pixel16 *>(dest);

			switch (factor)
			{
			case 1:
				memcpy(d, s, destRowBytes);
				break;
			case 2:
				for (sint32 x = 0; x < width; ++x)
				{
					Pixel16 const p = *s++;
					d[0] = p;
					d[1] = p;
					d += 2;
				}
				break;
			default:
				for (sint32 x = 0; x < width; ++x)
				{
					Pixel16 const p = *s++;
					for (sint32 k = 0; k < factor; ++k) *d++ = p;
				}
				break;
			}

			for (sint32 k = 1; k < factor; ++k)
			{
				memcpy(dest + k * destPitch, dest, destRowBytes);
			}

			dest += destPitch * factor;
			src  += srcPitch;
		}
	}
}

void TiledMap::PresentMix(aui_Window *window)
{
	Assert(window);
	if (!window) return;

	aui_Surface * windowSurface = window->TheSurface();
	if (!m_mixSurface || !windowSurface)
	{
		// The mix is the window's surface.
		CopyMixDirtyRects(window->GetDirtyList());
		return;
	}

	Assert(windowSurface->Scale() == m_uiScale);

	CopyMixDirtyRects(m_presentList);

	// The labels drawn on the window last time (LabelsAfterPresent) go:
	// the mix under them is presented again, and they are drawn anew below.
	for (size_t i = 0; i < m_lastLabelRects.size(); ++i)
	{
		m_presentList->AddRect(&m_lastLabelRects[i]);
	}
	m_lastLabelRects.clear();

	aui_DirtyList * dest = window->GetDirtyList();
	dest->Flush();

	// Logical pixels per map pixel when the map is enlarged (D > S): window
	// rectangles are kept on whole map pixels.
	sint32 const step = (m_displayFactor > m_uiScale) ? m_displayFactor / m_uiScale : 1;

	// The part of the window the mix covers, logical pixels.
	sint32 maxRight  = std::min<sint32>(window->Width(),  MapToLogical(m_mixSurface->Width()));
	sint32 maxBottom = std::min<sint32>(window->Height(), MapToLogical(m_mixSurface->Height()));
	maxRight  -= maxRight % step;
	maxBottom -= maxBottom % step;

	uint8 * srcBuf  = NULL;
	uint8 * destBuf = NULL;
	if (m_mixSurface->Lock(NULL, (LPVOID *)&srcBuf, 0) != AUI_ERRCODE_OK)
	{
		m_presentList->Flush();
		return;
	}
	if (windowSurface->Lock(NULL, (LPVOID *)&destBuf, 0) != AUI_ERRCODE_OK)
	{
		m_mixSurface->Unlock(srcBuf);
		m_presentList->Flush();
		return;
	}

	sint32 const srcPitch  = m_mixSurface->Pitch();
	sint32 const destPitch = windowSurface->Pitch();

	ListPos position = m_presentList->GetHeadPosition();
	for (size_t i = m_presentList->L(); i > 0; --i)
	{
		RECT const * mapRect = m_presentList->GetNext(position);

		// To logical pixels, rounding outwards.
		RECT rect =
		{
			std::max<sint32>(0, mapRect->left) * m_displayFactor / m_uiScale,
			std::max<sint32>(0, mapRect->top)  * m_displayFactor / m_uiScale,
			(std::max<sint32>(0, mapRect->right)  * m_displayFactor + m_uiScale - 1) / m_uiScale,
			(std::max<sint32>(0, mapRect->bottom) * m_displayFactor + m_uiScale - 1) / m_uiScale
		};
		rect.left   -= rect.left % step;
		rect.top    -= rect.top % step;
		rect.right  += (step - rect.right % step) % step;
		rect.bottom += (step - rect.bottom % step) % step;
		if (rect.right  > maxRight)  rect.right  = maxRight;
		if (rect.bottom > maxBottom) rect.bottom = maxBottom;
		if (rect.left >= rect.right || rect.top >= rect.bottom) continue;

		// Map pixels and real window pixels of that rectangle.
		sint32 const srcX   = rect.left * m_uiScale / m_displayFactor;
		sint32 const srcY   = rect.top  * m_uiScale / m_displayFactor;
		sint32 const width  = (rect.right  - rect.left) * m_uiScale / m_displayFactor;
		sint32 const height = (rect.bottom - rect.top)  * m_uiScale / m_displayFactor;

		EnlargeBlock16(destBuf + rect.top * m_uiScale * destPitch + rect.left * m_uiScale * sizeof(Pixel16),
		               destPitch,
		               srcBuf + srcY * srcPitch + srcX * sizeof(Pixel16),
		               srcPitch,
		               width,
		               height,
		               m_displayFactor);

		dest->AddRect(&rect);
	}

	windowSurface->Unlock(destBuf);
	m_mixSurface->Unlock(srcBuf);

	m_presentList->Flush();

	if (LabelsAfterPresent())
	{
		DrawLabelsOnWindow(windowSurface, dest, maxRight, maxBottom);
	}
}

// Draws the map labels on the background window's surface, after the map has
// been enlarged into it (display factor above 1): in logical pixels at the
// real resolution, so they are as crisp as the interface. The window under
// the labels is the enlarged mix, as everything presented since is (the mix
// never holds labels then), and the rectangles drawn on are presented again
// next time (m_lastLabelRects), which clears them before they are drawn anew.
void TiledMap::DrawLabelsOnWindow(aui_Surface * windowSurface, aui_DirtyList * windowDirty,
                                  sint32 width, sint32 height)
{
	if (!m_font || !ReadyToDraw() || width <= 0 || height <= 0) return;

	MapLabelCanvas canvas(windowSurface, m_uiScale, m_displayFactor, width, height);
	if (!canvas.Begin()) return;

	if (g_theProfileDB->GetShowCityNameAlpha() != pixelutils_TRANSPARENT)
	{
		DrawCityLabels(canvas);
	}

	for (size_t i = 0; i < m_postTexts.size(); ++i)
	{
		PostText const & postText = m_postTexts[i];
		canvas.Drawn(DrawSomeTextOn(canvas, postText.text.c_str(), postText.tx, postText.ty,
		                            postText.bgColorRef, postText.fgColorRef));
	}

	RECT chatRect;
	if (DrawChatLines(canvas, chatRect) > 0)
	{
		canvas.Drawn(chatRect);
	}

	RECT const bannerRect = DrawBanner(canvas);
	if (bannerRect.right > bannerRect.left)
	{
		canvas.Drawn(bannerRect);
	}

	canvas.End();

	std::vector<RECT> const & drawn = canvas.DrawnRects();
	for (size_t i = 0; i < drawn.size(); ++i)
	{
		// A little extra for anything drawn just outside the rectangles.
		RECT rect = drawn[i];
		InflateRect(&rect, 2, 2);
		rect.left   = std::max<sint32>(rect.left, 0);
		rect.top    = std::max<sint32>(rect.top, 0);
		rect.right  = std::min<sint32>(rect.right, width);
		rect.bottom = std::min<sint32>(rect.bottom, height);
		if (rect.left >= rect.right || rect.top >= rect.bottom) continue;

		windowDirty->AddRect(&rect);
		m_lastLabelRects.push_back(canvas.ToMap(rect));
	}
}

void TiledMap::InitGrid(sint32 maxPixelsPerGridRectX, sint32 maxPixelsPerGridRectY)
{
	RECT		tempRect;

	maxPixelsPerGridRectX &= ~0x01;

	m_gridWidth  = (m_surfaceRect.right /maxPixelsPerGridRectX)+1;
	m_gridHeight = (m_surfaceRect.bottom/maxPixelsPerGridRectY)+1;





	m_one_over_gridWidth  = 1.0f/(float)maxPixelsPerGridRectX;
	m_one_over_gridHeight = 1.0f/(float)maxPixelsPerGridRectY;

	m_gridRects = new GridRect*[m_gridHeight];

	for (sint32 i=0; i<m_gridHeight; i++)
	{
		m_gridRects[i] = new GridRect[m_gridWidth];

		for(sint32 j=0; j<m_gridWidth; j++)
		{

			tempRect.left  = j * maxPixelsPerGridRectX;
		    tempRect.right = tempRect.left + maxPixelsPerGridRectX;

			tempRect.top    = i * maxPixelsPerGridRectY;
			tempRect.bottom = tempRect.top + maxPixelsPerGridRectY;

			if(tempRect.right > m_surfaceRect.right)
			   tempRect.right = m_surfaceRect.right;


			if(tempRect.bottom > m_surfaceRect.bottom)
			   tempRect.bottom = m_surfaceRect.bottom;

			m_gridRects[i][j].rect = tempRect;
			m_gridRects[i][j].dirty = FALSE;
		}
	}
}

void TiledMap::DeleteGrid(void)
{
	for (sint32 i=0; i<m_gridHeight; i++) {
		delete m_gridRects[i];
	}

	delete [] m_gridRects;
	m_gridRects = NULL;
}

void TiledMap::UpdateAndClipMapViewRect(const RECT & rect)
{
	RECT * mapViewRect = const_cast<RECT *> (&m_mapViewRect);
	*mapViewRect = rect;

	sint32 width  = rect.right - rect.left;
	sint32 height = rect.bottom - rect.top;

	mapViewRect->left = rect.left;
	if (!g_theWorld->IsXwrap() && mapViewRect->left < GetMinMapLeft()) {
		mapViewRect->left = GetMinMapLeft();
	}

	mapViewRect->right = mapViewRect->left + width;
	if (!g_theWorld->IsXwrap() && mapViewRect->right > GetMaxMapRight()) {
		mapViewRect->right = GetMaxMapRight();
		mapViewRect->left = mapViewRect->right - width;
	}

	mapViewRect->top = rect.top;
	if (!g_theWorld->IsYwrap() && mapViewRect->top < GetMinMapTop()) {
		mapViewRect->top = GetMinMapTop();
	}

	mapViewRect->bottom = mapViewRect->top + height;
	if (!g_theWorld->IsYwrap() && mapViewRect->bottom > GetMaxMapBottom()) {
		mapViewRect->bottom = GetMaxMapBottom();
		mapViewRect->top = mapViewRect->bottom - height;
	}

	primitives_SetPatternOffset(m_mapViewRect.left * m_zoomTilePixelWidth[m_zoomLevel],
			m_mapViewRect.top * (m_zoomTilePixelHeight[m_zoomLevel] / 2));
}

void TiledMap::CheckRectAgainstGrid
(
    RECT &          rect,
    aui_DirtyList * a_List
)
{
	sint32 x_start = (sint32)((float)rect.left   * m_one_over_gridWidth )-1;
	sint32 x_end   = (sint32)((float)rect.right  * m_one_over_gridWidth )+1;
	sint32 y_start = (sint32)((float)rect.top    * m_one_over_gridHeight)-1;
	sint32 y_end   = (sint32)((float)rect.bottom * m_one_over_gridHeight)+1;

	if(x_start<0)
	   x_start = 0;
	else
	   if(x_start>=m_gridWidth)
		  return;

	if(x_end>=m_gridWidth)
	   x_end =m_gridWidth-1;
	else
	   if(x_end<0)
		  return;

	if(y_start<0)
	   y_start = 0;
	else
	   if(y_start>=m_gridHeight)
		  return;

	if(y_end>=m_gridHeight)
	   y_end =m_gridHeight-1;
	else
	   if(y_end<0)
		  return;

	for (sint32 i=y_start; i<y_end; i++)
	{
		for (sint32 j=x_start; j<x_end; j++)
		{
			GridRect * gr = &m_gridRects[i][j];

			if(gr->dirty)
		       continue;

			if(rect.left>=gr->rect.right)
			   continue;

			if(rect.right<=gr->rect.left)
			   continue;

		    if(rect.top>=gr->rect.bottom)
			   continue;

		    if(rect.bottom<=gr->rect.top)
			   continue;

			gr->dirty = TRUE;
			a_List->AddRect(&gr->rect);

#ifdef _DEBUG
		    IncRectMetric();
#endif

		}
	}
}

void TiledMap::ClearGrid(void)
{
	for (sint32 i=0; i<m_gridHeight; i++) {
		for (sint32 j=0; j<m_gridWidth; j++) {
			m_gridRects[i][j].dirty = FALSE;
		}
	}
}

void TiledMap::LockSurface(void)
{
	LockThisSurface(m_surface);
}

void TiledMap::LockThisSurface(aui_Surface *surface)
{

	m_lockedSurface = surface;

	AUI_ERRCODE	errcode = surface->Lock(NULL, (LPVOID *)&m_surfBase, 0);
	Assert(errcode == AUI_ERRCODE_OK);
	if ( errcode != AUI_ERRCODE_OK ) return;

	m_surfWidth = surface->Width();
	m_surfHeight = surface->Height();
	m_surfPitch = surface->Pitch();
	m_surfIsLocked = TRUE;
}

void TiledMap::UnlockSurface(void)
{
	AUI_ERRCODE	errcode = m_lockedSurface->Unlock((LPVOID)m_surfBase);
	Assert(errcode == AUI_ERRCODE_OK);
	if ( errcode != AUI_ERRCODE_OK ) return;

	m_surfBase = NULL;
	m_surfWidth = 0;
	m_surfHeight = 0;
	m_surfPitch = 0;
	m_surfIsLocked = FALSE;
}

void TiledMap::AddDirty(sint32 left, sint32 top, sint32 width, sint32 height, aui_DirtyList * a_List)
{
	RECT		rect;

	rect.left = left;
	rect.top = top;
	rect.right = left + width;
	rect.bottom = top + height;

	AddDirtyRect(rect, a_List);
}

#define __GRIDDED_BLITS__

void TiledMap::AddDirtyRect(const RECT & rect, aui_DirtyList * a_List)
{
	if (a_List) {
		RECT tempRect = rect;

#ifdef __GRIDDED_BLITS__
	if (a_List == m_mixDirtyList) {
		CheckRectAgainstGrid(tempRect, a_List);
	} else {

		tempRect.left = tempRect.left & 0xFFFFFFFC;
		tempRect.right = (tempRect.right & 0xFFFFFFFC)+4;

		tempRect.top = tempRect.top & 0xFFFFFFFE;
		tempRect.bottom = (tempRect.bottom & 0xFFFFFFFE) + 2;

		a_List->AddRect(&tempRect);
	}
#else
	#ifdef __BIG_DIRTY_BLITS__

		tempRect.left = tempRect.left & 0xFFFFFF00;
		tempRect.right = (tempRect.right & 0xFFFFFF00)+256;

		tempRect.top = tempRect.top & 0xFFFFFFF0;
		tempRect.bottom = (tempRect.bottom & 0xFFFFFFF0) + 16;

		a_List->AddRect(&tempRect);
	#else

		tempRect.left = tempRect.left & 0xFFFFFFFC;
		tempRect.right = (tempRect.right & 0xFFFFFFFC)+4;

		tempRect.top = tempRect.top & 0xFFFFFFFE;
		tempRect.bottom = (tempRect.bottom & 0xFFFFFFFE) + 2;

		a_List->AddRect(&tempRect);
	#endif
#endif

	}
}

void TiledMap::AddDirtyTile(MapPoint &pos, aui_DirtyList * a_List)
{
	sint32		x, y;

	maputils_MapXY2PixelXY(pos.x, pos.y, &x, &y);

	RECT		rect;

	rect.left = x;
	rect.top = y;
	rect.right = x + k_TILE_GRID_WIDTH;
	rect.bottom = y + k_TILE_GRID_HEIGHT;

	AddDirtyRect(rect, a_List);
}

void TiledMap::AddDirtyToMap(sint32 left, sint32 top, sint32 width, sint32 height)
{
	AddDirty(left, top, width, height, m_mapDirtyList);
}

void TiledMap::AddDirtyRectToMap(RECT &rect)
{
	AddDirtyRect(rect, m_mapDirtyList);
}

void TiledMap::AddDirtyTileToMap(MapPoint &pos)
{
	AddDirtyTile(pos, m_mapDirtyList);
}

void TiledMap::AddDirtyToMix(sint32 left, sint32 top, sint32 width, sint32 height)
{
	AddDirty(left, top, width, height, m_mixDirtyList);
}

void TiledMap::AddDirtyRectToMix(const RECT & rect)
{
	AddDirtyRect(rect, m_mixDirtyList);
}

void TiledMap::AddDirtyTileToMix(MapPoint &pos)
{
	AddDirtyTile(pos, m_mixDirtyList);
}


void TiledMap::ClearMixDirtyRects(void)
{
	Assert (m_mixDirtyList);

	if (m_mixDirtyList)
		m_mixDirtyList->Flush();

	ClearGrid();
}

void TiledMap::CopyMixDirtyRects(aui_DirtyList *dest)
{
	dest->Flush();

	ListPos	position = m_oldMixDirtyList->GetHeadPosition();;
	size_t	i;
	for (i = m_oldMixDirtyList->L(); i > 0; --i)
	{
		dest->AddRect(m_oldMixDirtyList->GetNext(position));
	}

	m_oldMixDirtyList->Flush();

#ifdef __USING_SPANS__
	m_oldMixDirtyList->SetSpans(m_mixDirtyList);
#endif

	position = m_mixDirtyList->GetHeadPosition();
	for (i = m_mixDirtyList->L(); i > 0; --i)
	{
		RECT *rect = m_mixDirtyList->GetNext(position);
		dest->AddRect(rect);
		m_oldMixDirtyList->AddRect(rect);
	}
}






void TiledMap::RestoreMixFromMap(aui_Surface *destSurf)
{
#ifdef __USING_SPANS__
	g_c3ui->TheBlitter()->SpanBlt(
		destSurf,
		0,
		0,
		m_surface,
		m_oldMixDirtyList,
		k_AUI_BLITTER_FLAG_COPY );
#else
	m_oldMixDirtyList->Minimize();

	ListPos position = m_oldMixDirtyList->GetHeadPosition();

	for (size_t i = m_oldMixDirtyList->L(); i > 0; --i)
	{
		RECT * rect = m_oldMixDirtyList->GetNext(position);
		g_c3ui->TheBlitter()->Blt(destSurf, rect->left, rect->top, m_surface, rect, k_AUI_BLITTER_FLAG_COPY);
	}
#endif
}

void TiledMap::OffsetMixDirtyRects(sint32 deltaX, sint32 deltaY)
{
#ifdef __USING_SPANS__

	deltaX = -deltaX, deltaY = -deltaY;

	aui_SpanList *curSpanList = m_oldMixDirtyList->GetSpans();

	sint32 height = m_oldMixDirtyList->GetHeight();
	if ( deltaY >= height || deltaY <= -height )
		memset( curSpanList, 0, height * sizeof( aui_SpanList ) );
	else
	{
		if ( deltaY > 0 )
		{
			memmove(
				curSpanList + deltaY,
				curSpanList,
				height - deltaY );
			memset(
				curSpanList,
				0,
				deltaY * sizeof( aui_SpanList ) );
		}
		else if ( deltaY < 0 )
		{
			memmove(
				curSpanList,
				curSpanList - deltaY,
				height + deltaY );
			memset(
				curSpanList + height + deltaY,
				0,
				-deltaY * sizeof( aui_SpanList ) );
		}
	}

	sint32 width = m_oldMixDirtyList->GetWidth();
	if ( deltaX >= width || deltaX <= -width )
		memset( curSpanList, 0, height * sizeof( aui_SpanList ) );
	else
	{
		if ( deltaX > 0 )
		{
			for ( sint32 i = height; i; i-- )
			{
				if ( curSpanList->num > 0 )
				{
					aui_Span *curSpan = curSpanList->spans;
					curSpan->run += (sint16)deltaX;

					sint32 right = 0;
					for ( sint32 num = curSpanList->num; num; num-- )
					{
						right += curSpan->run + curSpan->length;
						curSpan++;
					}

					curSpan = curSpanList->spans;

					if ( right > width )
					{

						curSpanList->num = 1;

						curSpan->run = 0;
						curSpan->length = (sint16)width;
					}
				}

				curSpanList++;
			}
		}
		else if ( deltaX < 0 )
		{
			for ( sint32 i = height; i; i-- )
			{
				if ( curSpanList->num > 0 )
				{
					aui_Span *curSpan = curSpanList->spans;
					if ( ( curSpan->run += (sint16)deltaX ) < 0 )
					{

						curSpanList->num = 1;

						curSpan->run = 0;
						curSpan->length = (sint16)width;
					}
				}

				curSpanList++;
			}
		}
	}
#else
	ListPos position = m_oldMixDirtyList->GetHeadPosition();

	for (size_t i = m_oldMixDirtyList->L(); i > 0; --i)
	{
		RECT * rect = m_oldMixDirtyList->GetNext(position);

		OffsetRect(rect, -deltaX, -deltaY);
		if (rect->left < m_displayRect.left) rect->left = m_displayRect.left;
		if (rect->top < m_displayRect.top) rect->top = m_displayRect.top;
		if (rect->right > m_displayRect.right) rect->right = m_displayRect.right;
		if (rect->bottom > m_displayRect.bottom) rect->bottom = m_displayRect.bottom;
	}
#endif
}

void TiledMap::InvalidateMap(void)
{

	RECT tempRect = m_surfaceRect;

	m_mapDirtyList->Flush();

	AddDirtyRect(tempRect, m_mapDirtyList);
}

void TiledMap::ValidateMap(void)
{
	m_mapDirtyList->Flush();
}

void TiledMap::InvalidateMix(void)
{
	RECT tempRect = g_backgroundViewport;

	m_mixDirtyList->Flush();

	AddDirtyRect(tempRect, m_mixDirtyList);

	for (sint32 i=0; i<m_gridHeight; i++) {
		for (sint32 j=0; j<m_gridWidth; j++) {
			m_gridRects[i][j].dirty = TRUE;
		}
	}


m_oldMixDirtyList->Flush();
AddDirtyRect(g_backgroundViewport, m_oldMixDirtyList);
}

void TiledMap::ValidateMix(void)
{
	m_mixDirtyList->Flush();

	for (sint32 i=0; i<m_gridHeight; i++) {
		for (sint32 j=0; j<m_gridWidth; j++) {
			m_gridRects[i][j].dirty = FALSE;
		}
	}
	m_oldMixDirtyList->Flush();
}





void TiledMap::UpdateMixFromMap(aui_Surface *mixSurf)
{
#ifdef __USING_SPANS__

	ListPos position = m_mapDirtyList->GetHeadPosition();

	for (sint32 i = m_mapDirtyList->L(); i > 0; --i)
	{
		RECT * rect = m_mapDirtyList->GetNext(position);
		m_mixDirtyList->AddRect(rect);
	}

	g_c3ui->TheBlitter()->SpanBlt(
		mixSurf,
		0,
		0,
		m_surface,
		m_mapDirtyList,
		k_AUI_BLITTER_FLAG_COPY );

#else

	if (m_mapDirtyList->L() > 500) {

		InvalidateMap();
	} else {
		m_mapDirtyList->Minimize();
	}

	ListPos position = m_mapDirtyList->GetHeadPosition();

	for (size_t i = m_mapDirtyList->L(); i > 0; --i)
	{
		RECT * rect = m_mapDirtyList->GetNext(position);
		g_c3ui->TheBlitter()->Blt(mixSurf, rect->left, rect->top, m_surface, rect, k_AUI_BLITTER_FLAG_COPY);
		m_mixDirtyList->AddRect(rect);
	}

#endif

	m_mapDirtyList->Flush();
}





void TiledMap::LoadTileset(void)
{
	bool const hadHD = (m_hdTileSet != NULL);
	if (hadHD) SetArtScale(1);

	TileSet *tileSet = new TileSet;
	tileSet->QuickLoadMapped();
	if (m_tileSet != m_baseTileSet && m_tileSet != m_hdTileSet)
	{
		delete m_tileSet;
	}
	delete m_baseTileSet;
	delete m_hdTileSet;
	m_hdTileSet   = NULL;
	m_baseTileSet = tileSet;
	m_tileSet     = tileSet;

	// The HD tileset (tools/hdui/terrain.py, doc/HIGHRES.md): the same tiles
	// at twice the size, for the zoom levels that show tiles larger than the
	// original art at UIScale 2. Only if it is this tileset's HD version.
	if (m_uiScale >= 2 && g_civPaths)
	{
		MBCHAR root[_MAX_PATH];
		MBCHAR path[_MAX_PATH];
		g_civPaths->GetDataRootPath(root);
		snprintf(path, sizeof(path), "%s%shd2x%s%s", root, FILE_SEP, FILE_SEP,
		         g_is565Format ? "gtset565.til" : "gtset555.til");

		TileSet * hd = new TileSet;
		if (hd->QuickLoadMappedFile(path, 2, false) && hd->Matches(*tileSet))
		{
			m_hdTileSet = hd;
		}
		else
		{
			delete hd;
		}
	}

	// The view zoom levels depend on it.
	if (m_hdTileSet || hadHD)
	{
		BuildViewZoomTable();
		ApplyViewZoom();
	}
}

sint16 TiledMap::TryRiver(BOOL bc, BOOL bn, BOOL bne, BOOL be, BOOL bse, BOOL bs, BOOL bsw, BOOL bw, BOOL bnw, BOOL cwater)
{
	if (!bc) return -1;

	for (uint16 i = 0; i < m_tileSet->GetNumRiverTransforms(); i++)
	{
//		sint16 tn  = m_tileSet->GetRiverTransform(i, 2);
		sint16 tne = m_tileSet->GetRiverTransform(i, 5);
//		sint16 te  = m_tileSet->GetRiverTransform(i, 6);
		sint16 tse = m_tileSet->GetRiverTransform(i, 7);
		sint16 tc  = m_tileSet->GetRiverTransform(i, 4);
//		sint16 ts  = m_tileSet->GetRiverTransform(i, 6);
		sint16 tsw = m_tileSet->GetRiverTransform(i, 3);
//		sint16 tw  = m_tileSet->GetRiverTransform(i, 0);
		sint16 tnw = m_tileSet->GetRiverTransform(i, 1);

		if (	((cwater && (tc == 2)) || (bc && (tc==1)))
			&&	((bne && tne)	|| (!bne && !tne))
			&&	((bse && tse)	|| (!bse && !tse))
			&&	((bsw && tsw)	|| (!bsw && !tsw))
			&&	((bnw && tnw)	|| (!bnw && !tnw))
			) {

			return (sint16)i;
		}
	}

	return -1;
}

#define WILDCARD_ALL			-1
#define WILDCARD_LAND			-2
#define WILDCARD_WATER			-3
#define WILDCARD_DEEP			-4
#define WILDCARD_SHALLOW		-5
#define WILDCARD_TRENCHSHELF	-6
#define WILDCARD_ALL_BUT_SELF   -7
#define WILDCARD_LAND_NOT_SELF  -8
#define WILDCARD_WATER_NOT_SELF -9

#define IS_WATER(x) ((g_theTerrainDB->Get(x)->GetMovementTypeSea()) || (g_theTerrainDB->Get(x)->GetMovementTypeShallowWater()))

#define IS_LAND(x)          ((g_theTerrainDB->Get(x)->GetMovementTypeLand()) || (g_theTerrainDB->Get(x)->GetMovementTypeMountain()))

#define IS_DEEP(x)		((x == TERRAIN_WATER_DEEP) || (x == TERRAIN_WATER_VOLCANO) || (x == TERRAIN_WATER_SHELF) || (x == TERRAIN_WATER_TRENCH))
#define IS_SHALLOW(x)	((g_theTerrainDB->Get(x)->GetMovementTypeShallowWater()))
#define IS_TRENCHSHELF(x) ((x == TERRAIN_WATER_SHELF) || (x == TERRAIN_WATER_TRENCH))

#define MATCH_ALL(transform)				(transform == WILDCARD_ALL)
#define MATCH_WATER(transform, map)			((transform == WILDCARD_WATER) && IS_WATER(map))
#define MATCH_LAND(transform, map)			((transform == WILDCARD_LAND) && IS_LAND(map))
#define MATCH_DEEP(transform, map)			((transform == WILDCARD_DEEP) && IS_DEEP(map))
#define MATCH_SHALLOW(transform, map)		((transform == WILDCARD_SHALLOW) && IS_SHALLOW(map))
#define MATCH_TRENCHSHELF(transform, map)	((transform == WILDCARD_TRENCHSHELF) && IS_TRENCHSHELF(map))
#define MATCH_ALL_BUT_SELF(transform, map)  ((transform == WILDCARD_ALL_BUT_SELF) && ((c) != (map)))
#define MATCH_LAND_NOT_SELF(transform, map) ((transform == WILDCARD_LAND_NOT_SELF) && ((c) != (map)) && IS_LAND(map))
#define MATCH_WATER_NOT_SELF(transform, map) ((transform == WILDCARD_WATER_NOT_SELF) && ((c) != (map)) && IS_WATER(map))

#define MATCH_GLOB(t, m) (MATCH_ALL(t) || (t == g_theTerrainDB->Get(m)->GetTilesetIndex()) || MATCH_LAND(t, m) || MATCH_WATER(t, m) || MATCH_DEEP(t,m) || MATCH_SHALLOW(t,m) || MATCH_TRENCHSHELF(t,m) || MATCH_ALL_BUT_SELF(t,m) || MATCH_LAND_NOT_SELF(t,m) || MATCH_WATER_NOT_SELF(t,m))

bool TiledMap::TryTransforms(MapPoint &pos, uint16 c, uint16 n, uint16 ne, uint16 e, uint16 se,
							 uint16 s, uint16 sw, uint16 w, uint16 nw, uint16 *newIndex)
{
	for (uint16 i = 0; i < m_tileSet->GetNumTransforms(); i++)
    {
		sint16  tn      = m_tileSet->GetTransform(i,2);
		sint16  tne     = m_tileSet->GetTransform(i,5);
		sint16  te      = m_tileSet->GetTransform(i,8);
		sint16  tse     = m_tileSet->GetTransform(i,7);
		sint16  tc      = m_tileSet->GetTransform(i,4);
		sint16  ts      = m_tileSet->GetTransform(i,6);
		sint16  tsw     = m_tileSet->GetTransform(i,3);
		sint16  tw      = m_tileSet->GetTransform(i,0);
		sint16  tnw     = m_tileSet->GetTransform(i,1);
		sint16  tNew    = m_tileSet->GetTransform(i,9);

		if (MATCH_GLOB(tc,c) &&
			MATCH_GLOB(tn, n) &&
			MATCH_GLOB(tne, ne) &&
			MATCH_GLOB(te, e) &&
			MATCH_GLOB(tse, se) &&
			MATCH_GLOB(ts, s) &&
			MATCH_GLOB(tsw, sw) &&
			MATCH_GLOB(tw, w) &&
			MATCH_GLOB(tnw, nw)
           )
		{
			if (tNew == k_TRANSFORM_TO_LIST_ID) {

				sint16		xform;
				bool		legal = false;

                for (uint16 j = 0; j < k_MAX_TRANSFORM_TO_LIST; j++)
                {
					xform = m_tileSet->GetTransform(i, k_TRANSFORM_TO_LIST_FIRST + j);
					if (xform != k_TRANSFORM_TO_LIST_ID) legal = true;
				}

				if (!legal) return false;

				TileInfo *  ti      = GetTileInfo(pos);
				sint32      which   = ti->GetTransform() % k_MAX_TRANSFORM_TO_LIST;

				do {
					xform = (sint16)m_tileSet->GetTransform((uint16)i, (uint16)(k_TRANSFORM_TO_LIST_FIRST + which));
					which--;
					if(which < 0) {
						which = k_MAX_TRANSFORM_TO_LIST;
					}
					if(which == ti->GetTransform() % k_MAX_TRANSFORM_TO_LIST) {
						return false;
					}
				} while (xform == k_TRANSFORM_TO_LIST_ID || m_tileSet->GetBaseTile(xform) == NULL);

				*newIndex = xform;
			} else {

				*newIndex = tNew;
			}
			return true;
		}

	}

	return false;
}

void TiledMap::TryMegaTiles(MapPoint &pos, BOOL regenTilenum)
{
	if (m_tileSet->GetNumMegaTiles() < 1)
		return;

	MapPoint	newPos = pos;

    MapPoint	goodPath[k_MAX_MEGATILE_STEPS];
	uint16		goodPathTiles[k_MAX_MEGATILE_STEPS];
	uint8		goodPathLastDirs[k_MAX_MEGATILE_STEPS];
	uint8		goodPathNextDirs[k_MAX_MEGATILE_STEPS];

	MegaTileStep	step;

	sint32 i = rand() % m_tileSet->GetNumMegaTiles();

	for
    (
        sint32 tilesTried = 0;
        tilesTried < m_tileSet->GetNumMegaTiles();
        ++tilesTried
    )
    {
        std::fill(goodPath, goodPath + k_MAX_MEGATILE_STEPS, MapPoint());
        std::fill(goodPathTiles, goodPathTiles + k_MAX_MEGATILE_STEPS, 0);
        std::fill(goodPathLastDirs, goodPathLastDirs + k_MAX_MEGATILE_STEPS, 0);
        std::fill(goodPathNextDirs, goodPathNextDirs + k_MAX_MEGATILE_STEPS, 0);

		uint16  pathLen = m_tileSet->GetMegaTileLength(i);
		uint16  pathPos = 0;
		step = m_tileSet->GetMegaTileStep(i, pathPos);

		while (pathPos < pathLen)
        {
			TileInfo *  tileInfo    = GetTileInfo(newPos);
			if (tileInfo->GetTileNum() >= k_FIRST_VARIATION) break;

			sint32      terrainType = tileInfo->GetTerrainType();
			if (terrainType != (sint32)step.terrainType || tileInfo->IsMega())
				break;

			goodPath[pathPos] = newPos;
			goodPathTiles[pathPos] = (uint16)step.tileNum;

			pathPos++;

			if (pathPos < pathLen) {
				step = m_tileSet->GetMegaTileStep(i, pathPos);

				goodPathNextDirs[pathPos-1] = (uint8)step.direction;

				switch(step.direction) {
				case k_MEGATILE_DIRECTION_N :
					newPos.GetNeighborPosition(NORTHWEST, newPos);
					break;
				case k_MEGATILE_DIRECTION_E :
					newPos.GetNeighborPosition(NORTHEAST, newPos);
					break;
				case k_MEGATILE_DIRECTION_S :
					newPos.GetNeighborPosition(SOUTHEAST, newPos);
					break;
				case k_MEGATILE_DIRECTION_W :
					newPos.GetNeighborPosition(SOUTHWEST, newPos);
					break;
				}

				goodPathLastDirs[pathPos] = m_tileSet->ReverseDirection((sint32)step.direction);
			}
		}

		if ((pathPos == pathLen) && regenTilenum)
        {
			for (uint16 j = 0; j < pathLen; j++)
            {
				TileInfo *	theTileInfo = g_theWorld->GetTileInfo(goodPath[j]);

				theTileInfo->SetTileNum(goodPathTiles[j]);
				theTileInfo->SetLastMega(goodPathLastDirs[j]);
				theTileInfo->SetNextMega(goodPathNextDirs[j]);
			}
		}

		if (++i >= m_tileSet->GetNumMegaTiles()) i = 0;
	}
}

void TiledMap::PostProcessTile(MapPoint &pos, TileInfo *theTileInfo,
							   BOOL regenTilenum)
{
	if (theTileInfo->HasGoodActor())
		theTileInfo->DeleteGoodActor();

	sint32			goodIndex;
	if(g_theWorld->GetGood(pos, goodIndex)) {
		theTileInfo->SetGoodActor(g_theResourceDB->Get(goodIndex)->GetSpriteID(), pos);
	}

	uint8 index = static_cast<uint8>(g_theWorld->GetTerrain(pos.x, pos.y));
	if(regenTilenum)
		theTileInfo->SetTileNum(static_cast<TILEINDEX>(g_theTerrainDB->Get(index)->GetTilesetIndex()));

	theTileInfo->SetTerrainType(index);




	uint16	n, ne, e, se, s, sw, w, nw;
	BOOL		rn, rne, re, rse, rs, rsw, rw, rnw;

	uint16 c = static_cast<uint16>(g_theTerrainDB->Get(index)->GetTilesetIndex());
	BOOL	rc = g_theWorld->IsRiver(pos.x, pos.y);

	MapPoint	newPos;
	if(pos.GetNeighborPosition(NORTH, newPos)) {

		n = static_cast<uint16>(g_theWorld->GetTerrain(newPos.x, newPos.y));
		rn = g_theWorld->IsRiver(newPos.x, newPos.y);
	} else {
		n = index;
		rn = FALSE;
	}

	if(pos.GetNeighborPosition(SOUTH, newPos)) {

		s = static_cast<uint16>(g_theWorld->GetTerrain(newPos.x, newPos.y));
		rs = g_theWorld->IsRiver(newPos.x, newPos.y);
	} else {
		s = index;
		rs = FALSE;
	}

	if(pos.GetNeighborPosition(EAST, newPos)) {

		e = static_cast<uint16>(g_theWorld->GetTerrain(newPos.x, newPos.y));
		re = g_theWorld->IsRiver(newPos.x, newPos.y);
	} else {
		e = index;
		re = FALSE;
	}

	if(pos.GetNeighborPosition(WEST, newPos)) {

		w = static_cast<uint16>(g_theWorld->GetTerrain(newPos.x, newPos.y));
		rw = g_theWorld->IsRiver(newPos.x, newPos.y);
	} else {
		w = index;
		rw = FALSE;
	}

	if(pos.GetNeighborPosition(SOUTHWEST, newPos)) {

		sw = static_cast<uint16>(g_theWorld->GetTerrain(newPos.x, newPos.y));
		rsw = g_theWorld->IsRiver(newPos.x, newPos.y);
	} else {
		sw = index;
		rsw = FALSE;
	}

	if(pos.GetNeighborPosition(NORTHWEST, newPos)) {

		nw = static_cast<uint16>(g_theWorld->GetTerrain(newPos.x, newPos.y));
		rnw = g_theWorld->IsRiver(newPos.x, newPos.y);
	} else {
		nw = index;
		rnw = FALSE;
	}

	if(pos.GetNeighborPosition(NORTHEAST, newPos)) {

		ne = static_cast<uint16>(g_theWorld->GetTerrain(newPos.x, newPos.y));
		rne = g_theWorld->IsRiver(newPos.x, newPos.y);
	} else {
		ne = index;
		rne = FALSE;
	}

	if(pos.GetNeighborPosition(SOUTHEAST, newPos)) {

		se = static_cast<uint16>(g_theWorld->GetTerrain(newPos.x, newPos.y));
		rse = g_theWorld->IsRiver(newPos.x, newPos.y);
	} else {
		se = index;
		rse = FALSE;
	}

	theTileInfo->SetTransition(0, static_cast<uint16>(g_theTerrainDB->Get(sw)->GetTilesetIndex()));
	theTileInfo->SetTransition(1, static_cast<uint16>(g_theTerrainDB->Get(nw)->GetTilesetIndex()));
	theTileInfo->SetTransition(2, static_cast<uint16>(g_theTerrainDB->Get(ne)->GetTilesetIndex()));
	theTileInfo->SetTransition(3, static_cast<uint16>(g_theTerrainDB->Get(se)->GetTilesetIndex()));






	uint16 newIndex;

	if (TryTransforms(pos, index, n, ne, e, se, s, sw, w, nw, &newIndex)) {
		if(regenTilenum)
			theTileInfo->SetTileNum(newIndex);
	}

	if (rc) {
		BOOL	cwater = FALSE;
		if (c == TERRAIN_WATER_BEACH) {
			if (n == TERRAIN_WATER_BEACH) rn = FALSE;
			if (ne == TERRAIN_WATER_BEACH) rne = FALSE;
			if (e == TERRAIN_WATER_BEACH) re = FALSE;
			if (se == TERRAIN_WATER_BEACH) rse = FALSE;
			if (s == TERRAIN_WATER_BEACH) rs = FALSE;
			if (sw == TERRAIN_WATER_BEACH) rsw = FALSE;
			if (w == TERRAIN_WATER_BEACH) rw = FALSE;
			if (nw == TERRAIN_WATER_BEACH) rnw = FALSE;

			cwater = TRUE;
		}

		sint16	river = TryRiver(rc, rn, rne, re, rse, rs, rsw, rw, rnw, cwater);

		theTileInfo->SetRiverPiece(river);
	} else {

		theTileInfo->SetRiverPiece(-1);
	}

}




void TiledMap::PostProcessMap(BOOL regenTilenums)
{
	MapPoint		pos;
	sint16			i,j;
	TILEINDEX       origTilenum = 0;
	uint8           origMega = 0;

	Assert (g_theWorld != NULL);
	if (g_theWorld == NULL) return;

//	MapPoint * size = g_theWorld->GetSize();

	TileInfo		*theTileInfo = NULL;

	for (i=0; i<m_mapBounds.bottom; i++) {
		for (j=0; j<m_mapBounds.right; j++) {

			pos.x = j;
			pos.y = i;

			theTileInfo = g_theWorld->GetTileInfoStoragePtr(pos);

			if(!regenTilenums) {
				origTilenum = theTileInfo->GetTileNum();
				origMega = theTileInfo->GetMega();
			}

			PostProcessTile(pos, theTileInfo, regenTilenums);

			if(!regenTilenums) {
				theTileInfo->SetTileNum(origTilenum);
				theTileInfo->SetMega(origMega);
			}










		}
	}

	for (i=0; i<m_mapBounds.bottom; i++) {
		for (j=0; j<m_mapBounds.right; j++) {

			pos.x = j;
			pos.y = i;

			if(!regenTilenums) {
				theTileInfo = g_theWorld->GetTileInfoStoragePtr(pos);
				origTilenum = theTileInfo->GetTileNum();
				origMega = theTileInfo->GetMega();
			}
			TryMegaTiles(pos, regenTilenums);
			if(!regenTilenums) {
				theTileInfo->SetTileNum(origTilenum);
				theTileInfo->SetMega(origMega);
			}
		}
	}
}

void TiledMap::BreakMegaTile(MapPoint &pos)
{
	TileInfo * tileInfo = GetTileInfo(pos);
	Assert(tileInfo);
	if (tileInfo == NULL) return;

	tileInfo->SetTileNum((TILEINDEX)g_theTerrainDB->Get(tileInfo->GetTerrainType())->GetTilesetIndex());
	PostProcessTile(pos, tileInfo);
	RedrawTile(&pos);

	MapPoint	curPos = pos;
	bool isAtMap = true;
	while (sint32 next = tileInfo->GetNextMega())
	{
		switch (next)
		{
		case k_MEGATILE_DIRECTION_N :
			isAtMap = curPos.GetNeighborPosition(NORTHWEST, curPos);
			break;
		case k_MEGATILE_DIRECTION_E :
			isAtMap = curPos.GetNeighborPosition(NORTHEAST, curPos);
			break;
		case k_MEGATILE_DIRECTION_S :
			isAtMap = curPos.GetNeighborPosition(SOUTHEAST, curPos);
			break;
		case k_MEGATILE_DIRECTION_W :
			isAtMap = curPos.GetNeighborPosition(SOUTHWEST, curPos);
			break;
		default:
			Assert(FALSE);
		}

		if(!isAtMap)
		{
			break;
		}

		tileInfo = GetTileInfo(curPos);
		tileInfo->SetTileNum((TILEINDEX)g_theTerrainDB->Get(tileInfo->GetTerrainType())->GetTilesetIndex());
		PostProcessTile(curPos, tileInfo);
		RedrawTile(&curPos);
	}

	curPos = pos;
	while (sint32 last = tileInfo->GetLastMega())
	{
		switch (last)
		{
		case k_MEGATILE_DIRECTION_N :
			isAtMap = curPos.GetNeighborPosition(NORTHWEST, curPos);
			break;
		case k_MEGATILE_DIRECTION_E :
			isAtMap = curPos.GetNeighborPosition(NORTHEAST, curPos);
			break;
		case k_MEGATILE_DIRECTION_S :
			isAtMap = curPos.GetNeighborPosition(SOUTHEAST, curPos);
			break;
		case k_MEGATILE_DIRECTION_W :
			isAtMap = curPos.GetNeighborPosition(SOUTHWEST, curPos);
			break;
		default:
			Assert(FALSE);
		}

		if(!isAtMap)
		{
			break;
		}

		tileInfo = GetTileInfo(curPos);
		tileInfo->SetTileNum((TILEINDEX)g_theTerrainDB->Get(tileInfo->GetTerrainType())->GetTilesetIndex());
		PostProcessTile(curPos, tileInfo);
		RedrawTile(&curPos);
	}
}

void TiledMap::TileChanged(MapPoint &pos)
{
	TileInfo * tileInfo = GetTileInfo(pos);

	if (tileInfo && tileInfo->IsMega())
	{
		BreakMegaTile(pos);
	}
}


void TiledMap::ReloadGoodActors(void)
{
	Assert (g_theWorld);
	if (g_theWorld == NULL) return;

	LOADTYPE const	loadType = (g_theProfileDB->IsGoodAnim()) ? LOADTYPE_FULL : LOADTYPE_BASIC;

	for (sint16 i = 0; i < m_mapBounds.bottom; ++i)
	{
		for (sint16 j = 0; j < m_mapBounds.right; ++j)
		{
			TileInfo * theTileInfo = g_theWorld->GetTileInfoStoragePtr(MapPoint(j, i));

			if (theTileInfo)
			{
				GoodActor * goodActor = theTileInfo->GetGoodActor();
				if (goodActor) {
					goodActor->Reload(loadType);
				}
			}
		}
	}
}

void TiledMap::GenerateHitMask(void)
{
 	sint32 const    startLine = k_TILE_PIXEL_HEADROOM;
	sint32 const    midLine = k_TILE_PIXEL_HEADROOM + (k_TILE_GRID_HEIGHT - k_TILE_PIXEL_HEADROOM) / 2;
	sint32 const    endLine = k_TILE_GRID_HEIGHT;

	sint32		i;
	for (i = 0; i < k_TILE_PIXEL_HEADROOM; ++i)
	{
		m_tileHitMask[i].start = 1;
		m_tileHitMask[i].end = 0;
		m_tileHitMask[i].d_start = 1.0;
		m_tileHitMask[i].d_end   = 0.0;
	}

	uint16	startPos = k_TILE_GRID_WIDTH/2 - 1;
	uint16 	endPos = k_TILE_GRID_WIDTH/2;

	for (i = startLine; i < midLine; ++i)
	{
		m_tileHitMask[i].start = startPos;
		m_tileHitMask[i].end = endPos;
		m_tileHitMask[i].d_start = (double)startPos;
		m_tileHitMask[i].d_end   = (double)endPos;

		startPos -= 2;
		endPos += 2;
	}

	startPos = 0;
	endPos = k_TILE_GRID_WIDTH - 1;

	for (i = midLine; i < endLine; ++i)
	{
		m_tileHitMask[i].start = startPos;
		m_tileHitMask[i].end = endPos;
		m_tileHitMask[i].d_start = (double)startPos;
		m_tileHitMask[i].d_end   = (double)endPos;

		startPos += 2;
		endPos -= 2;
	}
}

void TiledMap::SetHiliteMouseTile(MapPoint &pos)
{
	m_hiliteMouseTile = pos;
}

void TiledMap::DrawHiliteMouseTile(aui_Surface *destSurf)
{
	if ( !m_drawHilite ) return;

	if (ScenarioEditor::DrawRegion())
	{
		MapPoint ul = ScenarioEditor::GetRegionUpperLeft();
		sint32 w = ScenarioEditor::GetRegionWidth();
		sint32 h = ScenarioEditor::GetRegionHeight();

		// x and y are orthogonal coordinates now
		for (sint16 y = 0; y < h; ++y)
		{
			for (sint16 x = (y & 1); x < (2 * w); x += 2)
			{
				OrthogonalPoint	cur(ul);
				cur.Move(MapPointData(x, y));
				if (cur.IsValid())
				{
					DrawHitMask(destSurf, cur.GetRC());
				}
			}
		}
	}

	DrawHitMask(destSurf, m_hiliteMouseTile);
}

sint32 TiledMap::RecalculateViewRect(RECT &myRect)
{

	// For the city and resource maps, which set a render level for a moment
	// and draw into surfaces of their own: the view as it is at display
	// factor S, where map pixels are logical pixels, whatever the view zoom.
	CalculateViewRectangle(GetZoomLevel(), MapSurfaceWidth(m_uiScale), MapSurfaceHeight(m_uiScale), myRect);

	return(0);
}

sint32 TiledMap::CalculateMetrics(void)
{
	sint32 displayWidth = GetZoomDisplayWidth();
	sint32 displayHeight = GetZoomDisplayHeight();
	// One more column and half row than the screen used to need: a pending
	// smooth scroll offset (PanView) shows up to that much more on the right
	// and at the bottom.
	RECT mapViewRect = { 0, 0, (sint32)((displayWidth-(GetZoomTilePixelWidth()/2))/(GetZoomTilePixelWidth())) + 1,
					(sint32)((displayHeight-GetZoomTileHeadroom())/(GetZoomTilePixelHeight()/2)-1) + 1 };
	UpdateAndClipMapViewRect(mapViewRect);

	return 0;
}

#if defined(_PLAYTEST)
extern sint32 g_is_debug_map_color;
#endif
extern uint16 myRGB(sint32 r,  sint32 g, sint32 b);

sint32 TiledMap::CalculateWrap
(
    aui_Surface *   surface,
    sint32          i,
    sint32          j
)
{
	Assert(m_localVision != NULL);

	maputils_WrapPoint(j, i, &j, &i);
	MapPoint tempPos    = MapPoint(maputils_TileX2MapX(j, i), i);

	if (!ReadyToDraw() || !m_localVision->IsExplored(tempPos))
	{
		BlackTile(surface, &tempPos);
		return 0;
	}

	MapPoint	pos = tempPos;
	sint32		x;
	sint32      y;
	maputils_MapXY2PixelXY(pos.x,pos.y,&x,&y);

	if (    (x < m_surfaceRect.left)
	     || (x > (m_surfaceRect.right - GetZoomTilePixelWidth()))
	     || (y < m_surfaceRect.top)
	     || (y > (m_surfaceRect.bottom - (GetZoomTilePixelHeight() + GetZoomTileHeadroom())))
	   )
	{
		// Outside displayed surface
		return 0;
	}

	TileInfo * tileInfo = GetTileInfo(pos);
	if (tileInfo == NULL) return -1;

	BaseTile * baseTile = m_tileSet->GetBaseTile(tileInfo->GetTileNum());
	if (baseTile == NULL) return -1;

	bool      fog = !m_localVision->IsVisible(tempPos);
	sint16  river = tileInfo->GetRiverPiece();

	if (m_zoomLevel == k_ZOOM_LARGEST)
	{
		if (!fog)
		{
			DrawTransitionTile(surface, pos, x, y);

			if (river != -1)
				DrawOverlay(surface, m_tileSet->GetRiverData(river), x, y);
		}
		else
		{
			if (g_isFastCpu) {

				DrawBlendedTile(surface, pos,x,y,k_FOW_COLOR,k_FOW_BLEND_VALUE);
				if (river != -1)
					DrawBlendedOverlay(surface, m_tileSet->GetRiverData(river),x,y,k_FOW_COLOR,k_FOW_BLEND_VALUE);
			} else {

				DrawDitheredTile(surface, x,y,k_FOW_COLOR);

				if (river != -1)
					DrawDitheredOverlay(surface, m_tileSet->GetRiverData(river),x,y,k_FOW_COLOR);
			}
		}

		if (g_isGridOn)
			DrawTileBorder(surface, x,y,(g_colorSet->GetColor(COLOR_BLACK)));


		AddDirtyToMap(x, y, k_TILE_PIXEL_WIDTH, k_TILE_GRID_HEIGHT);

	} else {

		if (!fog) {

			DrawTransitionTileScaled(surface, pos, x, y, GetZoomTilePixelWidth(),
														GetZoomTilePixelHeight());

			if (river != -1)
				DrawScaledOverlay(surface, m_tileSet->GetRiverData(river),
									x, y, GetZoomTilePixelWidth(), GetZoomTileGridHeight());
		} else {

			if (g_isFastCpu) {

				DrawBlendedTileScaled(surface, pos, x, y, GetZoomTilePixelWidth(), GetZoomTilePixelHeight(),
										k_FOW_COLOR,k_FOW_BLEND_VALUE);

				if (river != -1)
					DrawBlendedOverlayScaled(surface, m_tileSet->GetRiverData(river),
								x, y, GetZoomTilePixelWidth(), GetZoomTileGridHeight(),
								k_FOW_COLOR, k_FOW_BLEND_VALUE);
			} else {

				DrawDitheredTileScaled(surface, pos, x, y, GetZoomTilePixelWidth(),
										GetZoomTilePixelHeight(),k_FOW_COLOR);

				if (river != -1)
					DrawDitheredOverlayScaled(surface, m_tileSet->GetRiverData(river),
								x, y, GetZoomTilePixelWidth(), GetZoomTileGridHeight(),
								k_FOW_COLOR);
			}
		}

		if (g_isGridOn)
			DrawTileBorderScaled(surface, pos, x, y, GetZoomTilePixelWidth(), GetZoomTilePixelHeight(), g_colorSet->GetColor(COLOR_BLACK));




		AddDirtyToMap(x, y, GetZoomTilePixelWidth(), GetZoomTileGridHeight());
	}

	// Cell text (e.g. /showconts) is drawn later, in RepaintCellText, so
	// it paints on top of tile improvements/tunnels/city sprites instead
	// of being covered by them.

#if defined(_DEBUG) && defined(CELL_COLOR)

	if (g_is_debug_map_color)
	{
		sint32 color = g_theWorld->GetColor(pos);
		if (0 < color)
		{
			sint32 r=0,g=0, b;
			b = color * 2;
			if (127 < b) {
				g = b - 127;
				b = 0;
			}
			if (127 < g) {
				r = g - 127;
				g = 0;
			}

			uint16 c = myRGB(r, g, b);
			DrawNumber(surface,
			           color,
			           c,
			           (sint32)(x+(k_TILE_PIXEL_WIDTH*m_scale)/2),
			           (sint32)(y+(k_TILE_PIXEL_HEIGHT*m_scale))
			          );
		}
	}
#endif

	return 0;
}

sint32 TiledMap::CalculateWrapClipped(
			aui_Surface *surface,
			sint32 i,
			sint32 j
			)
{
	Assert(m_localVision != NULL);

	sint32 drawx = j;
	maputils_WrapPoint(j,i,&j,&i);

	sint32 drawy = i;
	maputils_TileX2MapXAbs(drawx,drawy,&drawx);

	MapPoint tempPos = MapPoint(maputils_TileX2MapX(j, i), i);

	if (!m_localVision->IsExplored(tempPos) || !ReadyToDraw())
	{
		return 0;
	}

	bool    fog = !m_localVision->IsVisible(tempPos);

	MapPoint    pos = tempPos;

	maputils_MapXY2PixelXY(drawx,drawy,&drawx,&drawy);

	sint32      baseX,baseY;
	maputils_TileX2MapXAbs(m_mapViewRect.left,m_mapViewRect.top,&baseX);

	maputils_MapXY2PixelXY(baseX,m_mapViewRect.top,&baseX,&baseY);

	TileInfo *tileInfo = GetTileInfo(pos);

	if (tileInfo == NULL)
		return -1;

	BaseTile *baseTile = m_tileSet->GetBaseTile(tileInfo->GetTileNum());

	if (baseTile == NULL)
		return -1;

	if (m_zoomLevel == k_ZOOM_LARGEST)
	{
		if (!fog)
		{
		   	DrawTransitionTileClipped(surface, pos, drawx, drawy);
		}

		AddDirtyToMap(drawx, drawy, k_TILE_PIXEL_WIDTH, k_TILE_GRID_HEIGHT);
	}
	else
	{
		sint16		river = tileInfo->GetRiverPiece();

		if (!fog)
		{
			if (river != -1)
				DrawScaledOverlay(surface, m_tileSet->GetRiverData(river),
									drawx, drawy, GetZoomTilePixelWidth(), GetZoomTileGridHeight());
		}
		else
		{
			if (g_isFastCpu)
			{

				DrawBlendedTileScaled(surface, pos, drawx, drawy, GetZoomTilePixelWidth(), GetZoomTilePixelHeight(),
										k_FOW_COLOR,k_FOW_BLEND_VALUE);

				if (river != -1)
					DrawBlendedOverlayScaled(surface, m_tileSet->GetRiverData(river),
								drawx, drawy, GetZoomTilePixelWidth(), GetZoomTileGridHeight(),
								k_FOW_COLOR, k_FOW_BLEND_VALUE);
			}
			else
			{

				DrawDitheredTileScaled(surface, pos, drawx, drawy, GetZoomTilePixelWidth(),
										GetZoomTilePixelHeight(),k_FOW_COLOR);

				if (river != -1)
					DrawDitheredOverlayScaled(surface, m_tileSet->GetRiverData(river),
								drawx, drawy, GetZoomTilePixelWidth(), GetZoomTileGridHeight(),
								k_FOW_COLOR);
			}
		}

		if (g_isGridOn)
			DrawTileBorderScaled(surface, pos, drawx, drawy, GetZoomTilePixelWidth(), GetZoomTilePixelHeight(), g_colorSet->GetColor(COLOR_BLACK));

		AddDirtyToMap(drawx, drawy, GetZoomTilePixelWidth(), GetZoomTileGridHeight());
	}

	return 0;
}

sint32 TiledMap::DrawImprovements(aui_Surface *surface,
			sint32 i,
			sint32 j,
			bool clip
			)
{
	maputils_WrapPoint(j,i,&j,&i);

	MapPoint            tempPos = MapPoint(maputils_TileX2MapX(j, i), i);
	MapPoint            pos     = tempPos;
	UnseenCellCarton	ucell;
	Cell *              cell;
	uint32				env;
	sint32				numImprovements;
    sint32              numDBImprovements;
	bool				hasGoody = false;

	bool visiblePlayerOwnsThis = g_selected_item->GetVisiblePlayer() == g_theWorld->GetOwner(pos);

// Added by Martin Gühmann
	if(!g_fog_toggle // The sense of toogling off the fog is to see something
	&& !visiblePlayerOwnsThis
	&& m_localVision->GetLastSeen(pos, ucell)
//	&& ucell.m_unseenCell->GetImprovements()->GetCount() > 0
	){
		env = ucell.m_unseenCell->GetEnv();
		numDBImprovements = 0; // Maybe has to be reconsidered
		numImprovements = ucell.m_unseenCell->GetImprovements()->GetCount();
		hasGoody = ucell.m_unseenCell->HasHut();
	}
	else
	{
		cell = g_theWorld->GetCell(pos);

		if (cell==NULL)
		   return 0;

		env = cell->GetEnv();

		numDBImprovements	= cell->GetNumBuiltImprovementTypes();
		numImprovements		= cell->GetNumUnfinishedImprovements();

		hasGoody = (g_theWorld->GetGoodyHut(pos) != NULL);
	}

	uint32 mask = (k_MASK_ENV_INSTALLATION |
					k_MASK_ENV_MINE |
					k_MASK_ENV_IRRIGATION |
					k_MASK_ENV_ROAD |
					k_MASK_ENV_CANAL_TUNNEL);

	if (!(env & mask) &&
		(numImprovements==0) &&
		(numDBImprovements==0) &&
		!hasGoody)
		return 0;

	sint32		x, y;
	maputils_MapXY2PixelXY(pos.x,pos.y,&x,&y);

	if(x < m_surfaceRect.left || x > (m_surfaceRect.right - GetZoomTilePixelWidth()) ||
		y < m_surfaceRect.top || y > (m_surfaceRect.bottom - GetZoomTileGridHeight())) {
		return 0;
	}

	if (DrawImprovementsLayer(surface, pos, x, y,clip))
	{
		if (m_zoomLevel == k_ZOOM_LARGEST)
		{
			AddDirtyToMap(x, y, k_TILE_PIXEL_WIDTH, k_TILE_GRID_HEIGHT);
		}
		else
		{
			AddDirtyToMap(x, y, GetZoomTilePixelWidth(), GetZoomTileGridHeight());
		}
	}

	return 0;
}

void TiledMap::RetargetTileSurface(aui_Surface *surf)
{
	m_surface = (surf) ? surf : m_mapSurface;
}

void TiledMap::RepaintTiles(const RECT & repaintRect)
{
	sint32		mapWidth, mapHeight;
	GetMapMetrics(&mapWidth,&mapHeight);

	for (sint32 i = repaintRect.top; i < repaintRect.bottom; i++){
		if (g_theWorld->IsYwrap() || (i >= 0 && i < mapHeight)) {
			for (sint32 j = repaintRect.left; j < repaintRect.right; j++) {
				if (g_theWorld->IsXwrap() || (j >= 0 && j < mapWidth)) {
					CalculateWrap(NULL,i,j);
				}
			}
		}
	}
}

void TiledMap::RepaintTilesClipped(const RECT & repaintRect)
{
	for (sint32 i = repaintRect.top; i <= repaintRect.bottom; i++)
	{
		for (sint32 j = repaintRect.left; j <= repaintRect.right; j++)
			CalculateWrapClipped(NULL,i,j);
	}
}

void TiledMap::RepaintImprovements(const RECT & repaintRect, bool clip)
{
	sint32		mapWidth, mapHeight;
	sint32		i;

	GetMapMetrics(&mapWidth,&mapHeight);

	for (i = repaintRect.top; i < repaintRect.bottom; i++){
		if (g_theWorld->IsYwrap() || (i >= 0 && i < mapHeight)) {
			for (sint32 j = repaintRect.left; j < repaintRect.right; j++) {
				if (g_theWorld->IsXwrap() || (j >= 0 && j < mapWidth)) {
					DrawImprovements(NULL,i,j,0);
				}
			}
		}
	}
}

// Draws debug cell text (e.g. /showconts) on top of whatever RepaintTiles
// and RepaintImprovements already painted for this rect, instead of being
// covered by tile improvements/tunnels/city sprites drawn afterward.
void TiledMap::RepaintCellText(const RECT & repaintRect)
{
	if (!g_graphicsOptions || !g_graphicsOptions->IsCellTextOn())
		return;

	sint32		mapWidth, mapHeight;
	GetMapMetrics(&mapWidth,&mapHeight);

	for (sint32 i = repaintRect.top; i < repaintRect.bottom; i++){
		if (!g_theWorld->IsYwrap() && (i < 0 || i >= mapHeight))
			continue;

		for (sint32 j = repaintRect.left; j < repaintRect.right; j++) {
			if (!g_theWorld->IsXwrap() && (j < 0 || j >= mapWidth))
				continue;

			sint32 wrapJ = j, wrapI = i;
			maputils_WrapPoint(wrapJ, wrapI, &wrapJ, &wrapI);
			MapPoint pos(maputils_TileX2MapX(wrapJ, wrapI), wrapI);

			if (!ReadyToDraw() || !m_localVision->IsExplored(pos))
				continue;

			sint32 x, y;
			maputils_MapXY2PixelXY(pos.x, pos.y, &x, &y);

			if (    (x < m_surfaceRect.left)
			     || (x > (m_surfaceRect.right - GetZoomTilePixelWidth()))
			     || (y < m_surfaceRect.top)
			     || (y > (m_surfaceRect.bottom - (GetZoomTilePixelHeight() + GetZoomTileHeadroom())))
			   )
				continue;

			CellText *cellText = g_graphicsOptions->GetCellText(pos);
			if (cellText == NULL)
				continue;

			sint32 r,g,b;
			ColorMagnitudeToRGB(cellText->m_color, &r, &g, &b);

			COLORREF fgColor = RGB(r, g, b);
			COLORREF bgColor = RGB(0, 0, 0);

			DrawSomeText(false,
						 cellText->m_text,
						 x + GetZoomTilePixelWidth()/2,
						 y + GetZoomTilePixelHeight(),
						 bgColor,
						 fgColor
						);
		}
	}
}

sint32 TiledMap::CalculateHatWrap(
			aui_Surface *surface,
			sint32 i,
			sint32 j
			)
{
	maputils_WrapPoint(i,j,&i,&j);

	sint32 mapX = maputils_TileX2MapX(i,j);

	MapPoint pos(mapX, j);

	TileInfo *tileInfo;

	bool    fog = !m_localVision->IsVisible(pos);
	if (fog)
	{
		UnseenCellCarton ucell;
		if(m_localVision->GetLastSeen(pos, ucell)) {
			tileInfo = ucell.m_unseenCell->GetTileInfo();
		} else {
			tileInfo = GetTileInfo(pos);
		}
	} else {
		tileInfo = GetTileInfo(pos);
	}

	sint32		x, y;
	maputils_MapXY2PixelXY(pos.x,pos.y,&x,&y);

	if (tileInfo == NULL) return -1;

	BaseTile *baseTile = m_tileSet->GetBaseTile(tileInfo->GetTileNum());
	if (baseTile == NULL) return -1;

	if (m_zoomLevel == k_ZOOM_LARGEST) {

		if (!fog) {
			DrawOverlay(surface, baseTile->GetHatData(), x, y);
		} else {
			if (g_isFastCpu)
				DrawBlendedOverlay(surface, baseTile->GetHatData(),x,y,k_FOW_COLOR,k_FOW_BLEND_VALUE);
			else
				DrawDitheredOverlay(surface, baseTile->GetHatData(),x,y,k_FOW_COLOR);
		}

		AddDirtyToMap(x, y, k_TILE_PIXEL_WIDTH, k_TILE_GRID_HEIGHT);
	} else {

		if (!fog) {
			DrawScaledOverlay(surface, baseTile->GetHatData(), x, y, GetZoomTilePixelWidth(), GetZoomTileGridHeight());
		} else {
			if (g_isFastCpu) {
				DrawBlendedOverlayScaled(surface, baseTile->GetHatData(), x, y, GetZoomTilePixelWidth(), GetZoomTileGridHeight(),k_FOW_COLOR,k_FOW_BLEND_VALUE);
			} else {
				DrawDitheredOverlayScaled(surface, baseTile->GetHatData(), x, y, GetZoomTilePixelWidth(), GetZoomTileGridHeight(),k_FOW_COLOR);
			}
		}

		AddDirtyToMap(x, y, GetZoomTilePixelWidth(), GetZoomTileGridHeight());

	}
	return 0;
}


void TiledMap::RepaintHats(const RECT & repaintRect, bool clip)
{
	sint32 mapWidth, mapHeight;
	GetMapMetrics(&mapWidth, &mapHeight);

	for (sint32 j = repaintRect.top; j < repaintRect.bottom;j++)
	{
		if (g_theWorld->IsYwrap() || ((j >= 0) && (j <= mapHeight)) || clip)
		{
			for (sint32 i = repaintRect.left; i <= repaintRect.right;i++)
			{
				if (g_theWorld->IsXwrap() || (i >= 0 && i < mapWidth)||clip)
					RedrawHat(NULL, j,i,clip);
			}
		}
	}
}

void TiledMap::RepaintBorders(const RECT & repaintRect, bool clip)
{
	sint32 mapWidth, mapHeight;
	GetMapMetrics(&mapWidth, &mapHeight);

	for (sint32 j = repaintRect.top; j < repaintRect.bottom; j++)
	{
		if (g_theWorld->IsYwrap() || ((j >= 0) && (j <= mapHeight)) || clip)
		{
			for (sint32 i = repaintRect.left; i<= repaintRect.right; i++)
			{
				if (g_theWorld->IsXwrap() || (i >= 0 && i < mapWidth)||clip)
					RedrawBorders(NULL, j, i, clip);
			}
		}
	}
}

void TiledMap::RepaintEdgeX(const RECT & repaintRect)
{
	sint32 mapWidth, mapHeight;
	GetMapMetrics(&mapWidth,&mapHeight);

	if (repaintRect.left < 0) {

		RECT erase = {0,0,(sint32)((k_TILE_PIXEL_WIDTH+k_TILE_PIXEL_WIDTH/2)*m_scale),m_surface->Height()};
		primitives_PaintRect16(m_surface,&erase,0x0000);

		for (sint32 i = m_mapViewRect.top; i < m_mapViewRect.bottom; i++){
			if (g_theWorld->IsYwrap() || (i>=0 && i < mapHeight)) {
				for (sint32 j=0; j<1; j++) {
					if (g_theWorld->IsXwrap() || (j >= 0 && j < mapWidth)) {
						CalculateWrap(NULL,i,j);
					}
				}
			}
		}
	}

	if (repaintRect.right > m_mapBounds.right-1) {

		RECT erase = {m_surface->Width() - (sint32)((repaintRect.right-(m_mapBounds.right-2))*k_TILE_PIXEL_WIDTH*m_scale),0,m_surface->Width(),m_surface->Height()};
		primitives_PaintRect16(m_surface,&erase,0x0000);

		for (sint32 i = m_mapViewRect.top; i < m_mapViewRect.bottom; i++){
			if (g_theWorld->IsYwrap() || (i>=0 && i < mapHeight)) {
				for (sint32 j = m_mapBounds.right-2; j < m_mapBounds.right; j++) {
					if (g_theWorld->IsXwrap() || (j >=0 && j < mapWidth)) {
						CalculateWrap(NULL,i,j);
					}
				}
			}
		}
	}
}

void TiledMap::RepaintEdgeY(const RECT & repaintRect)
{
	sint32 mapWidth, mapHeight;
	GetMapMetrics(&mapWidth,&mapHeight);

	if (repaintRect.top < 0) {

		RECT erase = {0,0,m_surface->Width(),(sint32)(k_TILE_PIXEL_HEIGHT*2*m_scale)};
		primitives_PaintRect16(m_surface,&erase,0x0000);

		for (sint32 i = 0; i < 1; i++) {
			if (g_theWorld->IsYwrap() || (i >= 0 && i < mapHeight)) {
				for (sint32 j = m_mapViewRect.left; j < m_mapViewRect.right; j++) {
					if (g_theWorld->IsXwrap() || (j >= 0 && j < mapWidth)) {
						CalculateWrap(NULL,i,j);
					}
				}
			}
		}
	}

	if (repaintRect.bottom > m_mapBounds.bottom) {

		RECT erase = {0,
						m_surface->Height()-(sint32)((k_TILE_PIXEL_HEIGHT*2)*m_scale),
						m_surface->Width(),
						m_surface->Height()};
		primitives_PaintRect16(m_surface,&erase,0x0000);

		for (sint32 i = m_mapBounds.bottom-3; i < m_mapBounds.bottom; i++) {
			if (g_theWorld->IsYwrap() || (i >= 0 && i < mapHeight)) {
				for (sint32 j = m_mapViewRect.left; j < m_mapViewRect.right; j++) {
					if (g_theWorld->IsXwrap() || (j >= 0 && j < mapWidth)) {
						CalculateWrap(NULL,i,j);
					}
				}
			}
		}
	}
}

void TiledMap::ColorMagnitudeToRGB(uint8 col, sint32 *r, sint32 *g, sint32 *b)
{
	if (col < 128)
	{
		*r = 255 - (col * 2);
		*g = (col * 2);
		*b = 0;
	}
    else
    {
        // col >= 128
		*r = 0;
		*g = 255 - ((col-128) * 2);
		*b = (col - 128) * 2;
	}
}

void TiledMap::DrawSomeText
(
    bool            mixingPort,
	MBCHAR const *  text,
	sint32          tx,
    sint32          ty,
	COLORREF        bgColorRef,
	COLORREF        fgColorRef
)
{
	if (text == NULL) return;
	if (strlen(text) < 1) return;
	if (m_font == NULL) return;

	// When the map is enlarged, text over the mix is drawn on the window
	// after the enlargement instead (PresentMix): remembered for it.
	if (mixingPort && LabelsAfterPresent()) {
		if (m_recordPostTexts) {
			PostText postText;
			postText.text       = text;
			postText.tx         = tx;
			postText.ty         = ty;
			postText.bgColorRef = bgColorRef;
			postText.fgColorRef = fgColorRef;
			m_postTexts.push_back(postText);
		}
		return;
	}

	aui_Surface		*surface;
	if (mixingPort) {
		if (!g_screenManager) return;

		surface = g_screenManager->GetSurface();
		if (!surface) return;
	} else {
		surface = m_mapSurface;
	}

	if (mixingPort) {
		g_screenManager->UnlockSurface();
	}

	RECT		dirtyRect;
	{
		MapLabelCanvas canvas(surface, m_uiScale, m_displayFactor);
		dirtyRect = canvas.ToMap(DrawSomeTextOn(canvas, text, tx, ty, bgColorRef, fgColorRef));
	}

	if (mixingPort) {
		g_screenManager->LockSurface(surface);
		AddDirtyRectToMix(dirtyRect);
	} else {
		AddDirtyRectToMap(dirtyRect);
	}
}

// The text keeps its interface size, centred on (tx, ty) in map pixels: see
// MapLabelCanvas. Returns the label pixels drawn on.
RECT TiledMap::DrawSomeTextOn
(
	MapLabelCanvas &    canvas,
	MBCHAR const *      text,
	sint32              tx,
	sint32              ty,
	COLORREF            bgColorRef,
	COLORREF            fgColorRef
)
{
	sint32  width = m_font->GetStringWidth(text);
	sint32  height = m_font->GetMaxHeight();

	tx = canvas.ToLabel(tx) - (width / 2);
	ty = canvas.ToLabel(ty) - (height / 2);

	RECT		tempRect = {0, 0, width, height};
	OffsetRect(&tempRect, tx, ty);

	RECT footprint = tempRect;
	InflateRect(&footprint, 2, 2);
	if (canvas.Begin(&footprint))
	{
		aui_Surface * labelSurface = canvas.Surface();
		m_font->DrawString(labelSurface, &tempRect, &tempRect, text, 0, bgColorRef, 0);
		OffsetRect(&tempRect, -1, -1);
		m_font->DrawString(labelSurface, &tempRect, &tempRect, text, 0, fgColorRef, 0);
	}
	else
	{
		OffsetRect(&tempRect, -1, -1);
	}

	tempRect.right++;
	tempRect.bottom++;
	return tempRect;
}

#define k_UNIT_1_OFFSET_X		10
#define k_UNIT_1_OFFSET_Y		-10
#define k_UNIT_2_OFFSET_X		-10
#define k_UNIT_2_OFFSET_Y		-10
#define k_UNIT_3_OFFSET_X		0
#define k_UNIT_3_OFFSET_Y		0

void TiledMap::PaintArmyActors(MapPoint &pos)
{
#if 0

	Unit		topUnit;
	UnitActor	*unitActor1 = NULL,
				*unitActor2 = NULL,
				*unitActor3 = NULL;

	if (!g_theWorld->GetTopVisibleUnit(pos, topUnit)) return;

	unitActor1 = topUnit.GetActor();

	Army		theArmy = topUnit.GetArmy();

	for (sint32 i=0; i<theArmy.Num(); i++) {
		Unit	unit = theArmy.Get(i);
		if (unit == topUnit)
			continue;

		if (unitActor2 == NULL) {
			unitActor2 = unit.GetActor();
		} else if (unitActor3 == NULL) {
			unitActor3 = unit.GetActor();
		}
	}

	sint32	x, y;
	double	scale = g_tiledMap->GetZoomScale(k_ZOOM_SMALLEST);

	maputils_MapXY2PixelXY(pos.x, pos.y, &x, &y);

	Pixel16 *icon = m_tileSet->GetMapIconData(MAPICON_DAIS);

	if (icon) {
		DrawColorizedOverlayIntoMix(icon, x, y+24,
						g_colorSet->GetPlayerColor(theArmy.GetOwner()));
	}

	x += (k_ACTOR_CENTER_OFFSET_X * scale);
	y += (k_ACTOR_CENTER_OFFSET_Y * scale);

	if (unitActor2) {
		unitActor2->DrawDirect(NULL,
								x + k_UNIT_2_OFFSET_X,
								y + k_UNIT_2_OFFSET_Y,
								scale);
	}
	if (unitActor3) {
		unitActor3->DrawDirect(NULL,
								x + k_UNIT_3_OFFSET_X,
								y + k_UNIT_3_OFFSET_Y,
								scale);
	}
	if (unitActor1) {
		unitActor1->DrawDirect(NULL,
								x + k_UNIT_1_OFFSET_X,
								y + k_UNIT_1_OFFSET_Y,
								scale);
	}
#endif

}

#ifndef _PLAYTEST
BOOL g_show_ai_dbg = 0;
#endif

namespace
{
	// The number of other armies of the army's owner on its tile, for the
	// army name label: only the top army of a stack is drawn.
	sint32 CountOtherArmiesOnTile(const Army & army)
	{
		if (!army.IsValid()) return 0;

		MapPoint pos;
		army.GetPos(pos);
		Cell * cell = g_theWorld->GetCell(pos);
		CellUnitList * units = cell ? cell->UnitArmy() : NULL;
		if (!units) return 0;

		PLAYER_INDEX const owner = army.GetOwner();
		uint32  armyIds[k_MAX_ARMY_SIZE * 2];
		sint32  numArmies = 0;
		for (sint32 i = 0; i < units->Num(); ++i)
		{
			Unit u = units->Access(i);
			if (!u.IsValid() || u.GetOwner() != owner) continue;

			uint32 const id = u.GetArmy().m_id;
			if (id == 0 || id == army.m_id) continue;

			bool known = false;
			for (sint32 j = 0; j < numArmies && !known; ++j)
			{
				known = (armyIds[j] == id);
			}
			if (!known && numArmies < k_MAX_ARMY_SIZE * 2)
			{
				armyIds[numArmies++] = id;
			}
		}
		return numArmies;
	}

	// A localised format is used only when it holds exactly one %d (and
	// perhaps %%), so a mistranslated string cannot break the formatting.
	bool IsSingleIntFormat(MBCHAR const * format)
	{
		if (!format) return false;

		sint32 count = 0;
		for (MBCHAR const * c = format; *c; ++c)
		{
			if (*c != '%') continue;
			++c;
			if (*c == '%') continue;
			if (*c != 'd') return false;
			++count;
		}
		return count == 1;
	}
}

void TiledMap::PaintUnitActor(UnitActor *actor, bool fog)
{
	Assert(actor != NULL);
	if (actor == NULL) return;

	if (actor->GetUnitVisibility() & (1 << g_selected_item->GetVisiblePlayer()))
	{

		if (actor->Draw(fog)) {

			RECT rect;

			actor->GetBoundingRect(&rect);
			AddDirtyRectToMix(rect);
		} else {





		}

		if (
		   (g_graphicsOptions && g_graphicsOptions->IsArmyTextOn())
		|| (g_theProfileDB->GetDebugAI()) //emod
		){
				Unit	u = actor->GetUnitID();

				if (u.IsValid() && u.GetArmy().m_id != 0) {

				Army		a = u.GetArmy();

				sint32		tx = actor->GetX() + GetZoomTilePixelWidth()/2;
				sint32 		ty = actor->GetY() + GetZoomTileHeadroom();

				uint8		col = a.GetData()->GetDebugStringColor();
				sint32		r,g,b;
				ColorMagnitudeToRGB(col, &r, &g, &b);

				COLORREF	fgColor = RGB(r, g, b);
				COLORREF    bgColor = RGB(0,0,0);

				DrawSomeText(true, a.GetData()->GetDebugString(), tx, ty, fgColor, bgColor);

			}
		}

		//EMOD to allow option for army names
		if (g_theProfileDB->GetShowArmyNames())
		{
			Unit	u = actor->GetUnitID();

			// Shouldn't this be the visible player?
			if(u.IsValid()
			&& u.GetArmy().m_id != 0
			&& g_player[u.GetOwner()]->IsHuman()
			){
				Army		a = u.GetArmy();

				const MBCHAR		*s = a.GetData()->GetName();

				// Only the top army of a stack is drawn: say how many more
				// of the owner's armies share its tile, "Army #5 (+1)".
				MBCHAR		stackName[256];
				sint32 const others = CountOtherArmiesOnTile(a);
				if (s && others > 0)
				{
					MBCHAR const * suffix = g_theStringDB->GetNameStr("ARMY_NAME_STACK_SUFFIX");
					if (!IsSingleIntFormat(suffix))
					{
						suffix = " (+%d)";
					}
					MBCHAR         count[64];
					snprintf(count, sizeof(count), suffix, others);
					snprintf(stackName, sizeof(stackName), "%s%s", s, count);
					s = stackName;
				}

				sint32		tx = (sint32)(actor->GetX()+GetZoomTilePixelWidth()/2),
							ty = (sint32)(actor->GetY()+GetZoomTileHeadroom());

/*				sint32		r,g,b;
				uint8		col = a.GetData()->GetDebugStringColor();

				ColorMagnitudeToRGB(col, &r, &g, &b);

				COLORREF	fgColor = RGB(r, g, b),
							bgColor = RGB(0,0,0);*/

				DrawSomeText(true, s, tx, ty+40, g_colorSet->GetColorRef(COLOR_BLACK), g_colorSet->GetColorRef(COLOR_WHITE));
			}
		}
		//end emod

		if (g_show_ai_dbg || (g_isScenario && g_showUnitLabels) )
		{
			char text[80];
			text[0] = '\0';

			sint32	tx = (sint32)(actor->GetX()+(k_TILE_PIXEL_WIDTH*m_scale)/2),
					ty = (sint32)(actor->GetY()+(k_TILE_PIXEL_HEIGHT*m_scale));

			Cell *c = g_theWorld->GetCell(actor->GetMapPos());
			Unit city = c->GetCity();

			if ((city != Unit()) && g_show_ai_dbg)
			{
				strcpy(text, city.GetName());

				DrawSomeText(TRUE, text, tx, ty+10,
								g_colorSet->GetColorRef(COLOR_YELLOW),
								g_colorSet->GetColorRef(COLOR_PURPLE));
			}

			CellUnitList *al = c->UnitArmy();
			if (al) {
				strcpy(text, al->Access(0).GetName());

				DrawSomeText(TRUE, text, tx, ty,
					g_colorSet->GetColorRef(COLOR_BLACK),
					g_colorSet->GetColorRef(COLOR_WHITE));
			}

		}

	}
}

void TiledMap::PaintGoodActor(GoodActor *actor, bool fog)
{
	Assert(actor != NULL);
	if (actor == NULL) return;

	(void) actor->Draw(fog);

	RECT rect;
	actor->GetBoundingRect(&rect);
	AddDirtyRectToMix(rect);
}
















sint32 TiledMap::RepaintLayerSprites(const RECT & paintRect, sint32 layer)
{
	if(!ReadyToDraw())
		return 0;

#ifdef _DEBUG
	g_tiledMap->DrawRectMetrics();
	g_tiledMap->RectMetricNewLoop();
#endif

	for (sint32 i=paintRect.top; i<paintRect.bottom; i++) {
		for (sint32 j=paintRect.left; j<paintRect.right; j++) {

			if(!g_theWorld->IsXwrap() && (j < 0 || j >= g_theWorld->GetXWidth()))
				continue;

			sint32 tileX,tileY;
			maputils_WrapPoint(j,i,&tileX,&tileY);

			sint32      mapY    = tileY;
			sint32      mapX    = maputils_TileX2MapX(tileX,tileY);
			MapPoint    pos     = MapPoint(mapX, mapY);

#if 0
			if(g_theWorld->IsCity(pos))
			{
				Unit city=g_theWorld->GetCity(pos);

				sint32 pop;

				city.GetPop(pop);
				DrawCityRadius(pos, COLOR_WHITE ,pop);
			}
#endif

			if (g_theWorld->IsGood(pos) && m_localVision->IsExplored(pos))
			{
				TileInfo *curTileInfo = GetTileInfo(pos);
				Assert(curTileInfo);
				if (curTileInfo)
				{
                    GoodActor * curGoodActor = curTileInfo->GetGoodActor();
                    if (curGoodActor)
                    {
					    curGoodActor->PositionActor(pos);
					    PaintGoodActor
                            (curGoodActor, !m_localVision->IsVisible(pos));
                    }
				}
			}

			Unit		top;

			if (m_localVision && !m_localVision->IsExplored(pos)
				&& !g_theWorld->GetTopVisibleUnit(pos, top))
				continue;

			bool fog =
                (m_localVision && m_localVision->IsExplored(pos) &&
                 !m_localVision->IsVisible(pos)
                );

			UnseenCellCarton		ucell;

			// For visibility god mode and fog of war should be handled equally
			if(!g_fog_toggle
			&&  m_localVision
			&&  m_localVision->GetLastSeen(pos, ucell))
			{

				UnitActor	*actor = ucell.m_unseenCell->GetActor();

				if (actor)
				{
					PaintUnitActor(actor, fog);
				}
			}
			else
			{


				if (!g_theWorld->GetTopVisibleUnit(pos, top)) continue;

				if (g_drawArmyClumps)
                {
                    Army    a   = top.GetArmy();
					if (a.IsValid() && (a.Num() > 1))
                    {
						PaintArmyActors(pos);
						return 0;
					}
				}

				UnitActor *actor = top.GetActor();


				if (g_player[top.GetOwner()] && !Player::IsThisPlayerARobot(top.GetOwner())) {
                    actor->SetIsFortifying(top.IsEntrenching());
                }
				actor->SetIsFortified(top.IsEntrenched());

				actor->SetHiddenUnderStack(false);
				actor->SetUnitVisibility(top.GetVisibility());

				if (top.IsCity())
				{
					CityData *cityData = top.GetData()->GetCityData();

					actor->SetHasCityWalls(cityData->HasCityWalls());
					actor->SetHasForceField(cityData->HasForceField());
				}





				// For visibility god mode and fog of war should be handled equally
				if(!( actor->GetUnitVisibility() & (1 << g_selected_item->GetVisiblePlayer()))
				&& !g_fog_toggle
				&& !g_god
				&& (g_player[g_selected_item->GetVisiblePlayer()]
				&& !g_player[g_selected_item->GetVisiblePlayer()]->m_hasGlobalRadar))
					continue;

				if (top.GetOwner() == g_selected_item->GetVisiblePlayer()
					&& top.CanSettle(top.RetPos()))
				{
					SELECT_TYPE		selectType;
					ID				selectedID;
					PLAYER_INDEX	selectedPlayer;

					g_selected_item->GetTopCurItem(selectedPlayer, selectedID, selectType);

					Unit		selectedUnit;
					COLOR		color = COLOR_BLACK;

					if(selectType == SELECT_TYPE_LOCAL_CITY)
					{
						selectedUnit = selectedID;
						color = COLOR_WHITE;
					}
					else
						if(selectType == SELECT_TYPE_LOCAL_ARMY)
						{
							color = COLOR_GREEN;
							selectedUnit = ((Army)selectedID).GetTopVisibleUnit(selectedPlayer);
						}

					if (selectedUnit.m_id == top.m_id)
						DrawCityRadius(top.RetPos(), color);
				}

			   	if (actor->IsActive())
			   	{
					Unit	second;
					if (g_theWorld->GetSecondUnit(pos, second))
					{
						top = second;
						actor = top.GetActor();
					}
			   	}

				const MapPoint & actorCurPos = actor->GetMapPos();
				if (actor->IsActive())
                {
				    // No action: already busy
                }
                else
                {
					PaintUnitActor
                        (actor, !m_localVision->IsVisible(actorCurPos));
				}

				if (top.IsCity()) {

					Unit hypotheticalUnit;

					if (!g_theWorld->GetTopVisibleUnitNotCity(pos, hypotheticalUnit)) {


						PLAYER_INDEX	s_player;
						ID				s_item;
                        SELECT_TYPE		s_state;

						g_selected_item->GetTopCurItem(s_player, s_item, s_state);

						if (s_player != top.GetOwner())
							continue;

						if (s_state != SELECT_TYPE_LOCAL_ARMY &&
							s_state != SELECT_TYPE_LOCAL_ARMY_UNLOADING)
							continue;

						Army		army(s_item);
						if (!army.IsValid())
							continue;

						MapPoint	armyPos;
						army.GetPos(armyPos);

						if (armyPos != top.RetPos())
							continue;

						top = army.Access(0);
					} else {
						top = hypotheticalUnit;
					}

					// For visibility god mode and fog of war should be handled equally
					if (top.GetOwner() != g_selected_item->GetVisiblePlayer()
					&& !g_fog_toggle
					&& !g_god)
						continue;

					actor = top.GetActor();
					if(!actor) continue;




					if (!(actor->GetUnitVisibility() & (1 << g_selected_item->GetVisiblePlayer())))
						continue;

					if (!actor->IsActive() && TileIsVisible(actorCurPos.x, actorCurPos.y))
                    {
						actor->SetHiddenUnderStack(false);
						PaintUnitActor
                            (actor, !m_localVision->IsVisible(actorCurPos));
					}
				}
			}
		}
	}
	return 0;
}

void
TiledMap::ProcessUnit(Unit unit)
{
    if (unit.IsValid())
    {
        UnitActor * actor = unit.GetActor();
        if (actor && !actor->IsActive())
        {
            actor->Process();
        }
    }
}

void
TiledMap::ProcessUnit(CellUnitList * a_List)
{
	if (a_List)
    {
    	for (sint32 index = 0; index < a_List->Num(); index++)
	    	ProcessUnit(a_List->Get(index));
    }
}

void TiledMap::ProcessLayerSprites(const RECT & paintRect, sint32 layer)
{
	if(!ReadyToDraw())
		return;

	UnseenCellCarton	ucell;
	sint32				tileX,tileY;
	sint32				i,j;
	sint32				mapX, mapY;
	MapPoint			pos;
	TileInfo			*curTileInfo;
	GoodActor			*curGoodActor;
	UnitActor			*curUnitActor;
	Unit				unit;
	Cell				*CurrentCell=NULL;

	for (i=paintRect.top; i<paintRect.bottom; i++)
	{
		for (j=paintRect.left; j<paintRect.right; j++)
		{
			maputils_WrapPoint(j,i,&tileX,&tileY);

			mapY = tileY;
			mapX = maputils_TileX2MapX(tileX,tileY);

			pos.x = (sint16)mapX;
			pos.y = (sint16)mapY;

			curTileInfo = GetTileInfo(pos);

			Assert(curTileInfo != NULL);

			CurrentCell = g_theWorld->GetCell(pos);

			if(g_theWorld->IsGood(pos) && m_localVision->IsExplored(pos))
			{
				if(curTileInfo && curTileInfo->HasGoodActor())
				{
					curGoodActor = curTileInfo->GetGoodActor();


					if (g_theWorld->GetCity(pos).m_id == 0)
						curGoodActor->Process();
				}
			}




// Added by Martin Gühmann
			// We want to something when we lift the fog of war
			if(!g_fog_toggle
			&&  m_localVision
			&&  m_localVision->GetLastSeen(pos, ucell))
			{

				curUnitActor = ucell.m_unseenCell->GetActor();

				if (curUnitActor)
					curUnitActor->Process();
			}
			else
			{
				ProcessUnit(CurrentCell->GetCity());
				ProcessUnit(CurrentCell->UnitArmy());
#if 0

				unit = g_theWorld->GetCell(pos)->GetCity();

				if (unit.IsValid())
				{
					curUnitActor = unit.GetActor();

					if (curUnitActor)
						curUnitActor->Process();
				}

				CellUnitList * unitList = g_theWorld->GetCell(pos)->UnitArmy();

				if (unitList)
				{
					for (index=0; index < unitList->Num(); index++)
					{
						unit= unitList->Get(index);

						if (unit.IsValid())
						{
							curUnitActor = unit.GetActor();

							if (curUnitActor)
							{
								if (!curUnitActor->IsActive())
									curUnitActor->Process();
							}
						}
					}
				}
#endif
			}
		}
	}
}

sint32 TiledMap::OffsetLayerSprites(const RECT & paintRect, sint32 deltaX, sint32 deltaY, sint32 layer)
{
	if(!ReadyToDraw())
		return 0;

	for (sint32 i=paintRect.top; i<paintRect.bottom; i++) {
		for (sint32 j=paintRect.left; j<paintRect.right; j++) {

			sint32 tileX,tileY;
			maputils_WrapPoint(j,i,&tileX,&tileY);

			sint32 mapX, mapY = tileY;
			mapX = maputils_TileX2MapX(tileX,tileY);

			MapPoint pos;

			pos.x = (sint16)mapX; pos.y = (sint16)mapY;

			sint32 pixelX, pixelY;

			maputils_MapXY2PixelXY(mapX, mapY, &pixelX, &pixelY);

			TileInfo *curTileInfo = GetTileInfo(pos);
			Assert(curTileInfo != NULL);

			if(g_theWorld->IsGood(pos) && m_localVision->IsExplored(pos)) {
				GoodActor *curGoodActor;
				if(curTileInfo && curTileInfo->HasGoodActor()) {
					curGoodActor = curTileInfo->GetGoodActor();

					curGoodActor->SetX(pixelX);
					curGoodActor->SetY(pixelY);
				}
			}

			if (m_localVision && !m_localVision->IsExplored(pos))
				continue;

			UnseenCellCarton		ucell;
			if (m_localVision && m_localVision->GetLastSeen(pos, ucell)) {

				UnitActor	*actor = ucell.m_unseenCell->GetActor();

				if (actor) {
					actor->SetX(pixelX);
					actor->SetY(pixelY);
				}
			} else {
				Unit		top;

				if (!g_theWorld->GetTopVisibleUnit(pos, top)) continue;

				UnitActor *actor = top.GetActor();

				if (actor->IsActive()) {
					Unit	second;
					if (g_theWorld->GetSecondUnit(pos, second)) {
						top = second;
						actor = top.GetActor();
					}
				}

				if (actor && !actor->IsActive()) {
					actor->SetX(pixelX);
					actor->SetY(pixelY);
				}

				if (top.IsCity()) {

					if (!g_theWorld->GetTopVisibleUnitNotCity(pos, top)) continue;

					actor = top.GetActor();

					if (actor && !actor->IsActive()) {
						actor->SetX(pixelX);
						actor->SetY(pixelY);
					}
				}
			}
		}
	}
	return 0;
}

sint32 TiledMap::OffsetSprites(const RECT & paintRect, sint32 deltaX, sint32 deltaY)
{
	OffsetLayerSprites(paintRect, deltaX, deltaY, 0);

	g_director->OffsetActors(-deltaX, -deltaY);

	// Text remembered for the window moves with its actors.
	for (size_t i = 0; i < m_postTexts.size(); ++i)
	{
		m_postTexts[i].tx -= deltaX;
		m_postTexts[i].ty -= deltaY;
	}

	return 0;
}

sint32 TiledMap::RepaintSprites(aui_Surface *surf, const RECT & paintRect, bool scrolling)
{
	if(!ReadyToDraw())
		return 0;

	sint32	mapWidth, mapHeight;
	GetMapMetrics(&mapWidth, &mapHeight);

	Assert(m_localVision);

	if (m_nextPlayer)
	{
		m_nextPlayer = FALSE;
	}

	g_screenManager->LockSurface(surf);

	// Text over the sprites (army names and such) goes on the window after
	// the enlargement when the map is enlarged (see PresentMix): collected
	// afresh in each frame, not in the partial repaints of ScrollMap.
	if (!scrolling)
	{
		m_postTexts.clear();
	}
	m_recordPostTexts = !scrolling && LabelsAfterPresent();

	RepaintLayerSprites(paintRect, 0);
	g_director->Draw(paintRect, 0);

	m_recordPostTexts = false;

	if (g_spriteEditWindow)
		g_spriteEditWindow->DrawSprite();

	g_tiledMap->DrawTerrainOverlay(surf);

	if (!scrolling)
	{
		DrawChatText();
	}

	g_screenManager->UnlockSurface();

	if (g_theProfileDB->GetShowCityNameAlpha() != pixelutils_TRANSPARENT)
	{
		g_tiledMap->DrawCityNames(surf, 0);
	}

	if (ScenarioEditor::ShowStartFlags())
	{
		g_tiledMap->DrawStartingLocations(surf, 0);
	}

	return 0;
}

void TiledMap::DrawStartingLocations(aui_Surface *surf, sint32 layer)
{
	if (ScenarioEditor::GetStartLocMode() == SCEN_START_LOC_MODE_NONE)
		return;

	Pixel16		*icon = GetTileSet()->GetMapIconData(MAPICON_FLAG);
	POINT		iconDim = GetTileSet()->GetMapIconDimensions(MAPICON_FLAG);

	MBCHAR		labelString[MAX_PATH];

	SCEN_START_LOC_MODE mode = ScenarioEditor::GetStartLocMode();

	for (sint32 i=0; i<g_theWorld->GetNumStartingPositions(); i++) {
		MapPoint		pos;
		sint32			playerOrCiv;

		pos = g_theWorld->GetStartingPoint(i);


		if (mode == SCEN_START_LOC_MODE_CIV) {
			playerOrCiv = g_theWorld->GetStartingPointCiv(i);
		} else {

			playerOrCiv = i+1;
		}

		if (TileIsVisible(pos.x, pos.y)) {

			sint32		x, y;

			maputils_MapXY2PixelXY(pos.x,pos.y,&x,&y);

			Pixel16		pixelColor;
			COLORREF	colorRef;

			if (mode == SCEN_START_LOC_MODE_PLAYER ||
				mode == SCEN_START_LOC_MODE_PLAYER_WITH_CIV) {

				pixelColor = g_colorSet->GetPlayerColor(playerOrCiv);
				colorRef = g_colorSet->GetColorRef(g_colorSet->ComputePlayerColor(playerOrCiv));
			} else
			if (mode == SCEN_START_LOC_MODE_CIV) {

				pixelColor = g_colorSet->GetColor(COLOR_WHITE);
				colorRef = g_colorSet->GetColorRef(COLOR_WHITE);
			} else {
				Assert(FALSE);
				return;
			}

			sint32 destX, destY;

			destX = x + (GetZoomTilePixelWidth()/2) - (iconDim.x / 2);
			destY = y + (GetZoomTileGridHeight()/2) - (iconDim.y / 2);

			DrawColorizedOverlay(icon, surf, destX, destY, pixelColor);

			AddDirtyToMix(destX, destY, iconDim.x, iconDim.y);

			ScenarioEditor::GetLabel(labelString, playerOrCiv);

			if (m_font) {
				// The label keeps its interface size, see MapLabelCanvas.
				MapLabelCanvas canvas(surf, m_uiScale, m_displayFactor);
				RECT		rect, clipRect, boxRect;

				sint32 width = m_font->GetStringWidth(labelString);
				sint32 height = m_font->GetMaxHeight();

				rect.left = canvas.ToLabel(x);
				rect.top = canvas.ToLabel(y);
				rect.right = rect.left+width;
				rect.bottom = rect.top+height;

				RECT footprint = rect;
				InflateRect(&footprint, 4, 3);
				if (!canvas.Begin(&footprint)) continue;
				aui_Surface * labelSurf = canvas.Surface();

				boxRect = rect;

				InflateRect(&boxRect, 2, 1);

				clipRect = boxRect;

				if (clipRect.left < 0) clipRect.left = 0;
				if (clipRect.top < 0) clipRect.top = 0;
				if (clipRect.right >= labelSurf->Width()) clipRect.right = labelSurf->Width() - 1;
				if (clipRect.bottom >= labelSurf->Height()) clipRect.bottom = labelSurf->Height() - 1;

				primitives_PaintRect16(labelSurf, &clipRect, g_colorSet->GetColor(COLOR_BLACK));

				InflateRect(&boxRect, 1, 1);

				clipRect = boxRect;

				if (clipRect.left < 0) clipRect.left = 0;
				if (clipRect.top < 0) clipRect.top = 0;
				if (clipRect.right >= labelSurf->Width()) clipRect.right = labelSurf->Width() - 1;
				if (clipRect.bottom >= labelSurf->Height()) clipRect.bottom = labelSurf->Height() - 1;

				primitives_FrameRect16(labelSurf, &clipRect, g_colorSet->GetColor(COLOR_GREEN));

				clipRect = rect;

				if (clipRect.left < 0) clipRect.left = 0;
				if (clipRect.top < 0) clipRect.top = 0;
				if (clipRect.right >= labelSurf->Width()) clipRect.right = labelSurf->Width() - 1;
				if (clipRect.bottom >= labelSurf->Height()) clipRect.bottom = labelSurf->Height() - 1;

				m_font->DrawString(labelSurf, &rect, &clipRect, labelString, 0,	colorRef,	0);

				AddDirtyRectToMix(canvas.ToMap(clipRect));
			}
		}
	}
}

sint32 TiledMap::DrawCityRadius(const MapPoint &cpos, COLOR color, sint32 pop)
{
	if (g_theWorld->GetCell(cpos)->HasCity())
	{
		return 0; // Following code not used
#if 0
	    Pixel16 pixelColor = g_colorSet->GetColor(color);
		CityInfluenceIterator it(cpos, g_theWorld->GetCity(cpos).CD()->GetSizeIndex());

		for(it.Start(); !it.End(); it.Next()) {
			MapPoint neighbor;
			Cell *cell = g_theWorld->GetCell(it.Pos());

			if(it.Pos().GetNeighborPosition(NORTHWEST, neighbor)) {
				if(g_theWorld->GetCell(neighbor)->GetCityOwner().m_id !=
				   cell->GetCityOwner().m_id) {
					DrawColoredHitMaskEdge(g_screenManager->GetSurface(), it.Pos(), pixelColor, NORTHWEST);
				}
			}

			if(it.Pos().GetNeighborPosition(SOUTHWEST, neighbor)) {
				if(g_theWorld->GetCell(neighbor)->GetCityOwner().m_id !=
				   cell->GetCityOwner().m_id) {
					DrawColoredHitMaskEdge(g_screenManager->GetSurface(), it.Pos(), pixelColor, SOUTHWEST);
				}
			}

			if(it.Pos().GetNeighborPosition(NORTHEAST, neighbor)) {
				if(g_theWorld->GetCell(neighbor)->GetCityOwner().m_id !=
				   cell->GetCityOwner().m_id) {
					DrawColoredHitMaskEdge(g_screenManager->GetSurface(), it.Pos(), pixelColor, NORTHEAST);
				}
			}

			if(it.Pos().GetNeighborPosition(SOUTHEAST, neighbor)) {
				if(g_theWorld->GetCell(neighbor)->GetCityOwner().m_id !=
				   cell->GetCityOwner().m_id) {
					DrawColoredHitMaskEdge(g_screenManager->GetSurface(), it.Pos(), pixelColor, SOUTHEAST);
				}
			}

		}
#endif
	}
	else
	{
		DrawCityRadius1(cpos, color);
	}

	return 0;
}

//----------------------------------------------------------------------------
//
// Name       : TiledMap::DrawCityRadius1
//
// Description: Draw a "colored hit mask" in a radius of 1 around a city.
//
// Parameters : cpos    : city location on the map
//              color   : color to use when drawing
//
// Globals    : g_screenManager
//
// Returns    : sint32  : useless value, always 0
//
// Remark(s)  : The tile NORTH of the city is not drawn.
//              The tile of the city itself is drawn.
//              TODO: check whether this is intentional, or the original code
//                    was just wrong.
//
//----------------------------------------------------------------------------
sint32 TiledMap::DrawCityRadius1(const MapPoint &cpos, COLOR color)
{
	for (int dir = NORTH; dir <= NOWHERE; ++dir)
	{
		OrthogonalPoint	neighbour(cpos);
		neighbour.Move(WORLD_DIRECTION(dir));
		if (neighbour.IsValid())
		{
			DrawColoredHitMask
				(g_screenManager->GetSurface(), neighbour.GetRC(), color);
		}
	}

	return 0;
}


sint32 TiledMap::PaintColoredTile(sint32 x, sint32 y, COLOR color)
{
	uint8			*surfBase;
	sint32			surfPitch;
	aui_Surface		*surface;

	surface = g_screenManager->GetSurface();

	surfBase = g_screenManager->GetSurfBase();
	surfPitch = g_screenManager->GetSurfPitch();

	unsigned short	*destPixel;

	y+=k_TILE_PIXEL_HEADROOM;

if (x < 0) return 0;
if (x >= surface->Width() - k_TILE_PIXEL_WIDTH) return 0;
if (y < 0) return 0;
if (y >= surface->Height() - k_TILE_PIXEL_HEIGHT) return 0;

	sint32 startX, endX;

	uint32  blendRgbMask = pixelutils_GetBlend16RGBMask();
	Pixel16 pixelColor   = g_colorSet->GetColor(color);

	for(sint32 j=0; j<k_TILE_PIXEL_HEIGHT; j++) {
		if (j < k_TILE_PIXEL_HEADROOM) {
			startX = (k_TILE_PIXEL_HEADROOM-1-j)*2;
		} else {
			startX = (j-k_TILE_PIXEL_HEADROOM)*2;
		}
		endX = k_TILE_PIXEL_WIDTH - startX;

		destPixel = (unsigned short *)(surfBase + ((y + j) * surfPitch) + ((x+startX) * 2));

		for (sint32 i=startX; i<endX; i++) {
			if (*destPixel == 352)  {
				*destPixel = 352;
			}
			*destPixel = pixelutils_Blend16(pixelColor, *destPixel, 160, blendRgbMask);
			destPixel++;
		}
	}

	AddDirtyToMix(x, y, k_TILE_PIXEL_WIDTH, k_TILE_PIXEL_HEIGHT);

	return 0;
}


sint32 TiledMap::Refresh(void)
{
	LPVOID      buffer;
	AUI_ERRCODE errcode = m_surface->Lock(NULL, &buffer, 0);
	Assert(errcode == AUI_ERRCODE_OK);
	if ( errcode == AUI_ERRCODE_OK )
	{
		memset( buffer, 0x00, m_surface->Size() );
		m_surface->Unlock( buffer );
	} else {
		return AUI_ERRCODE_SURFACELOCKFAILED;
	}

	LockSurface();

	if (SmoothScrollAligned())
	{
		RepaintTiles(m_mapViewRect);
		RepaintHats (m_mapViewRect);
		RepaintBorders(m_mapViewRect);
	}
	else
	{
		RECT   altrect=m_mapViewRect;

		altrect.left   -= 1;
		altrect.top    -= 1;
		altrect.right  += 1;
		altrect.bottom -= 1;
		RepaintTilesClipped(altrect);
		RepaintHats(altrect, true);
		RepaintBorders(altrect, true);
	}

	RepaintImprovements(m_mapViewRect);
	RepaintCellText(m_mapViewRect);

	UnlockSurface();

	return 0;
}

void TiledMap::ScrollPixels(sint32 deltaX, sint32 deltaY, aui_Surface *surf)
{
	char *      buffer;
	AUI_ERRCODE errcode = surf->Lock(NULL, (LPVOID *)&buffer, 0);
	Assert(errcode == AUI_ERRCODE_OK);
	if (errcode != AUI_ERRCODE_OK)
		return;

	sint32	h = surf->Height(),
			w = surf->Width(),
			copyWidth = (w - abs(deltaX))>>1,
			copyHeight = h - abs(deltaY);

	sint32		pitch = surf->Pitch();

	uint32		*srcPtr, *destPtr;
	sint32		dx = abs(deltaX),
				dy = abs(deltaY);
	sint32		i,j;

	sint32		slop;

	if (deltaX)
	{

		if (deltaX<0)
		{

			srcPtr =	(uint32 *)(buffer + (w - dx) * 2 - 4);
			destPtr =	(uint32 *)(buffer + w * 2 - 4);

			Assert((size_t)srcPtr >=(size_t)buffer);
			Assert((size_t)destPtr>=(size_t)buffer);

			slop = (pitch>>2) + copyWidth;

			for (i=0; i<h; i++)
			{
				for (j=0; j<copyWidth; j++)
					*destPtr-- = *srcPtr--;

				for (j=0; j<(dx>>1); j++)
					*destPtr-- = 0x00000000;

				srcPtr += slop;
				destPtr += (slop + (dx>>1));
			}
		}
		else
		{
			srcPtr =	(uint32 *)(buffer + dx * 2);
			destPtr =	(uint32 *)buffer;
			slop = (pitch / 4) - copyWidth;
			for (i=0; i<h; i++)
			{
				for (j=0; j<copyWidth; j++)
					*destPtr++ = *srcPtr++;
				for (j=0; j<dx/2; j++)
					*destPtr++ = 0x00000000;

				srcPtr += slop;
				destPtr += (slop - dx/2);
			}
		}

	}
	else
	{
		if (deltaY)
		{
			if (deltaY < 0)
			{
				srcPtr =	(uint32 *)(buffer + (pitch * (h - dy- 1)));
				destPtr =	(uint32 *)(buffer + (pitch * (h - 1)));
				slop = (pitch / 4) + (w >> 1);
				for (i=0; i<copyHeight; i++)
				{
					for (j=0; j<w>>1; j++)
						*destPtr++ = *srcPtr++;
					srcPtr -= slop;
					destPtr -= slop;
				}
				for (i=0; i<dy; i++)
				{
					for (j=0; j<w>>1; j++)
						*destPtr++ = 0x00000000;
					destPtr -= slop;
				}
			}
			else
			{
				srcPtr =	(uint32 *)(buffer + (pitch * dy));
				destPtr =	(uint32 *)(buffer);
				slop = (pitch / 4) - (w >> 1);
				for (i=0; i<copyHeight; i++)
				{
					for (j=0; j<w>>1; j++)
						*destPtr++ = *srcPtr++;

					srcPtr += slop;
					destPtr += slop;
				}
				for (i=0; i<dy; i++)
				{
					for (j=0; j<w>>1; j++)
						*destPtr++ = 0x00000000;

					destPtr += slop;
				}
			}
		}
	}

	errcode = surf->Unlock(buffer);
	Assert(errcode == AUI_ERRCODE_OK);
	if (errcode != AUI_ERRCODE_OK) return;
}

RECT TiledMap::EnsureRectOverlapMap(const RECT & rect) const
{
	sint32 mapWidth  = GetMapWidth();
	sint32 mapHeight = GetMapHeight();

	RECT result = rect;
	if (result.right <= 0)
	{
		result.left += mapWidth;
		result.right += mapWidth;
		Assert(result.right > 0);
	}
	if (result.left >= mapWidth)
	{
		result.left -= mapWidth;
		result.right -= mapWidth;
		Assert(result.left < mapWidth);
	}
	if (result.bottom <= 0)
	{
		result.top += mapHeight;
		result.bottom += mapHeight;
		Assert(result.bottom > 0);
	}
	if (result.top >= mapHeight)
	{
		result.top -= mapHeight;
		result.bottom -= mapHeight;
		Assert(result.top < mapHeight);
	}
	return result;
}

bool TiledMap::ScrollMap(sint32 deltaX, sint32 deltaY)
{
	if (g_modalWindow) {
		return false;
	}

	m_mapScrolled = true;

	RetargetTileSurface(GetMixSurface());

	if (!g_theWorld->IsXwrap())
	{
		if ((deltaX < 0) && (m_mapViewRect.left + deltaX < GetMinMapLeft()))
		{
			deltaX = 0;
		}
		if ((deltaX > 0) && (m_mapViewRect.right + deltaX > GetMaxMapRight()))
		{
			deltaX = 0;
		}
	}

	if (!g_theWorld->IsYwrap())
	{
		if ((deltaY < 0) && (m_mapViewRect.top + deltaY < GetMinMapTop()))
		{
			deltaY = 0;
		}

		if ((deltaY > 0) && (m_mapViewRect.bottom + deltaY > GetMaxMapBottom()))
		{
			deltaY = 0;
		}
	}

	RECT mapViewRect = m_mapViewRect;
	OffsetRect(&mapViewRect, deltaX, deltaY);
	UpdateAndClipMapViewRect(EnsureRectOverlapMap(mapViewRect));

	OffsetMixDirtyRects(deltaX, deltaY);

	sint32 hscroll = GetZoomTilePixelWidth();
	sint32 vscroll = GetZoomTilePixelHeight() / 2;
	OffsetSprites(mapViewRect, deltaX * hscroll, deltaY * vscroll);
	ScrollPixels(deltaX * hscroll, deltaY * vscroll, m_surface);

	LockSurface();

	RECT repaintRect = m_mapViewRect;
	if (deltaY == 0)
	{
		if (deltaX > 0) {
			if (m_mapViewRect.right > m_mapBounds.right && !g_theWorld->IsXwrap()) {
				repaintRect = RECT_INVISIBLE;
			} else {
				repaintRect.left = m_mapViewRect.right - deltaX;
			}
		} else {
			if (m_mapViewRect.left < m_mapBounds.left && !g_theWorld->IsXwrap()) {
				repaintRect = RECT_INVISIBLE;
			} else {
				repaintRect.right = m_mapViewRect.left - deltaX;
			}
		}
	} else if (deltaX == 0) {
		if (deltaY > 0) {
			if (m_mapViewRect.bottom > m_mapBounds.bottom && !g_theWorld->IsYwrap()) {
				repaintRect = RECT_INVISIBLE;
			} else {
				repaintRect.top = m_mapViewRect.bottom - deltaY;
			}
		} else {
			if (m_mapViewRect.top < m_mapBounds.top && !g_theWorld->IsYwrap()) {
				repaintRect = RECT_INVISIBLE;
			} else {
				repaintRect.bottom = m_mapViewRect.top - deltaY;
			}
		}
	}
	repaintRect = EnsureRectOverlapMap(repaintRect);

	RepaintTiles(repaintRect);

	RECT inflatedRepaintRect = repaintRect;

	if (deltaX == 1) {
		inflatedRepaintRect.left -= 1;
		inflatedRepaintRect.top += 1;
		inflatedRepaintRect.bottom += 1;
	}
	else if (deltaX == -1) {
		inflatedRepaintRect.right += 1;
		inflatedRepaintRect.top += 1;
		inflatedRepaintRect.bottom += 1;
	}
	if (deltaY == 1) {
		inflatedRepaintRect.right += 1;
		inflatedRepaintRect.top -= 2;
	}
	else if (deltaY == -1) {
		inflatedRepaintRect.right += 1;
		inflatedRepaintRect.bottom += 2;
	}

	RepaintHats(inflatedRepaintRect);
	RepaintBorders(inflatedRepaintRect);
	RepaintImprovements(inflatedRepaintRect);
	RepaintCellText(inflatedRepaintRect);

	UnlockSurface();

	m_mapDirtyList->Flush();

	InvalidateMix();

	g_theTradePool->Draw(m_surface, inflatedRepaintRect);
	RepaintSprites(m_surface, inflatedRepaintRect, true);

	return true;
}

bool TiledMap::SmoothScrollAligned() const
{
	return ((!m_smoothOffsetX) && (!m_smoothOffsetY));
}

bool TiledMap::ScrollMapSmooth(sint32 pdeltaX, sint32 pdeltaY)
{
	m_mapScrolled = true;

	RetargetTileSurface(GetMixSurface());

	sint32 signX  = (!pdeltaX ? 0 : (pdeltaX < 0 ? -1 : 1));
	sint32 signY  = (!pdeltaY ? 0 : (pdeltaY < 0 ? -1 : 1));

	if (!g_theWorld->IsXwrap())
	{
		if ((signX < 0) && (m_mapViewRect.left + signX < GetMinMapLeft()))
		{
			signX = 0;
		}
		if ((signX > 0) && (m_mapViewRect.right + signX > GetMaxMapRight()))
		{
			signX = 0;
		}
	}

	if (!g_theWorld->IsYwrap())
	{
		if ((signY < 0) && (m_mapViewRect.top + signY < GetMinMapTop()))
		{
			signY = 0;
		}

		if ((signY > 0) && (m_mapViewRect.bottom + signY > GetMaxMapBottom()))
		{
			signY = 0;
		}
	}

	sint32	hscroll		= GetZoomTilePixelWidth();
	sint32	vscroll		= GetZoomTilePixelHeight() >> 1;
	sint32  deltaX      = m_smoothOffsetX / hscroll;
	sint32  deltaY      = m_smoothOffsetY / vscroll;

	if (deltaX != 0) {
		m_smoothOffsetX -= deltaX * hscroll;
	}
	if (deltaY != 0) {
		m_smoothOffsetY -= deltaY * vscroll;
	}

	m_smoothLastX =	pdeltaX;
	m_smoothLastY =	pdeltaY;

	RECT mapViewRect = m_mapViewRect;
	OffsetRect(&mapViewRect, deltaX, deltaY);
	UpdateAndClipMapViewRect(EnsureRectOverlapMap(m_mapViewRect));

	OffsetMixDirtyRects(deltaX, deltaY);

	OffsetSprites(mapViewRect, pdeltaX, pdeltaY);
	ScrollPixels(pdeltaX, pdeltaY, m_surface);

	LockSurface();

	RECT repaintRect = m_mapViewRect;
	if (deltaY == 0)
	{
		if (deltaX > 0) {
			if (m_mapViewRect.right > m_mapBounds.right && !g_theWorld->IsXwrap()) {
				repaintRect = RECT_INVISIBLE;
			} else {
				repaintRect.left = m_mapViewRect.right - deltaX;
			}
		} else {
			if (m_mapViewRect.left < m_mapBounds.left && !g_theWorld->IsXwrap()) {
				repaintRect = RECT_INVISIBLE;
			} else {
				repaintRect.right = m_mapViewRect.left - deltaX;
			}
		}
	} else if (deltaX == 0) {
		if (deltaY > 0) {
			if (m_mapViewRect.bottom > m_mapBounds.bottom && !g_theWorld->IsYwrap()) {
				repaintRect = RECT_INVISIBLE;
			} else {
				repaintRect.top = m_mapViewRect.bottom - deltaY;
			}
		} else {
			if (m_mapViewRect.top < m_mapBounds.top && !g_theWorld->IsYwrap()) {
				repaintRect = RECT_INVISIBLE;
			} else {
				repaintRect.bottom = m_mapViewRect.top - deltaY;
			}
		}
	}
	repaintRect = EnsureRectOverlapMap(repaintRect);

	RepaintTiles(repaintRect);

	RECT inflatedRepaintRect = repaintRect;

	if (deltaX == 1) {
		inflatedRepaintRect.left -= 1;
		inflatedRepaintRect.top += 1;
		inflatedRepaintRect.bottom += 1;
	}
	else if (deltaX == -1) {
		inflatedRepaintRect.right += 1;
		inflatedRepaintRect.top += 1;
		inflatedRepaintRect.bottom += 1;
	}
	if (deltaY == 1) {
		inflatedRepaintRect.right += 1;
		inflatedRepaintRect.top -= 2;
	}
	else if (deltaY == -1) {
		inflatedRepaintRect.right += 1;
		inflatedRepaintRect.bottom += 2;
	}

	RepaintHats(inflatedRepaintRect);
	RepaintBorders(inflatedRepaintRect);
	RepaintImprovements(inflatedRepaintRect);
	RepaintCellText(inflatedRepaintRect);

	UnlockSurface();

	m_mapDirtyList->Flush();

	InvalidateMix();

	g_theTradePool->Draw(m_surface, inflatedRepaintRect);
	RepaintSprites(m_surface, inflatedRepaintRect, true);

	return true;
}

sint32 TiledMap::RedrawHat(
			aui_Surface *surface,
			sint32 i,
			sint32 j,
			bool clip
			)
{
	sint32		drawx = j;

	maputils_WrapPoint(j,i,&j,&i);

	sint32      drawy = i;

	maputils_TileX2MapXAbs(drawx,drawy,&drawx);

	sint32 k = maputils_TileX2MapX(j,i);

	if (!TileIsVisible(k,i))
		return 0;

	MapPoint tempPos (k, i);


	if (!ReadyToDraw())
		return 0;

	if (!m_localVision->IsExplored(tempPos))
    {
		return 0;
	}

	TileInfo		*tileInfo;

	bool		fog = !m_localVision->IsVisible(tempPos);
	if (fog)
    {
		UnseenCellCarton ucell;
		if(m_localVision->GetLastSeen(tempPos, ucell))
		{
			tileInfo = ucell.m_unseenCell->GetTileInfo();
		}
		else
		{
			tileInfo = GetTileInfo(tempPos);
		}
	}
	else
	{
		tileInfo = GetTileInfo(tempPos);
	}

	maputils_MapXY2PixelXY(drawx,drawy,&drawx,&drawy);

	if (tileInfo == NULL)
		return -1;

	BaseTile *baseTile = m_tileSet->GetBaseTile(tileInfo->GetTileNum());

	if (baseTile == NULL)
		return -1;

	if (m_zoomLevel == k_ZOOM_LARGEST)
	{

		if (!fog)
			DrawOverlayClipped(surface, baseTile->GetHatData(), drawx, drawy);
		else
		{
			if (g_isFastCpu)
				DrawBlendedOverlay(surface, baseTile->GetHatData() ,drawx,drawy,k_FOW_COLOR,k_FOW_BLEND_VALUE);
			else
				DrawDitheredOverlay(surface, baseTile->GetHatData(),drawx,drawy,k_FOW_COLOR);
		}

		if (m_surface == m_mapSurface)
			AddDirtyToMap(drawx,drawy, k_TILE_PIXEL_WIDTH, k_TILE_PIXEL_HEIGHT);
	}
	else
	{


		if (!fog)
		{

			DrawScaledOverlay(surface, baseTile->GetHatData(),drawx,drawy,
									GetZoomTilePixelWidth(),
									GetZoomTileGridHeight());
		}
		else
		{
			if (g_isFastCpu)
			{
				DrawBlendedOverlayScaled(surface, baseTile->GetHatData(),drawx,drawy,
									GetZoomTilePixelWidth(),
									GetZoomTileGridHeight(),
									k_FOW_COLOR,
									k_FOW_BLEND_VALUE);
			}
			else
			{
				DrawDitheredOverlayScaled(surface, baseTile->GetHatData(),drawx,drawy,
									GetZoomTilePixelWidth(),
									GetZoomTileGridHeight(),
									k_FOW_COLOR);
			}
		}

		if (m_surface == m_mapSurface)
			AddDirtyToMap(drawx,drawy, GetZoomTilePixelWidth(), GetZoomTileGridHeight());

	}




	static MapPoint nw, ne;
	if(tempPos.GetNeighborPosition(NORTHWEST, nw)) {
		if (m_localVision->IsExplored(nw))
        {

			DrawNationalBorders(surface ? *surface : *m_surface, nw);
		}
	}

	if(tempPos.GetNeighborPosition(NORTHEAST, ne)) {
		if (m_localVision->IsExplored(ne))
        {
			DrawNationalBorders(surface ? *surface : *m_surface, ne);
		}
	}

	return 0;
}







sint32 TiledMap::RedrawBorders(
			aui_Surface *surface,
			sint32 i,
			sint32 j,
			bool clip
			)
{
	maputils_WrapPoint(j,i,&j,&i);

	sint32 k = maputils_TileX2MapX(j,i);

	if (!TileIsVisible(k,i))
		return 0;

	MapPoint tempPos (k, i);

	if(!ReadyToDraw())
		return 0;

	if(!m_localVision->IsExplored(tempPos))
    {
		return 0;
	}
	//DrawBorderIcon(surface, tempPos);  //emod?
	DrawNationalBorders(surface ? *surface : *m_surface, tempPos);

	return 0;
}






//----------------------------------------------------------------------------
//
// Name       : TiledMap::RedrawTile
//
// Description: Redraws a tile in the map surface after its state changed
//              (seen or fogged, terrain, improvements, owner).
//
// Remark(s)  : Tiles overlap: a hat (forest, hills, mountains) rises out of
//              its tile's diamond into the tiles above it, so drawing a base
//              tile cuts the hats of the tiles below it, and a hat drawn a
//              second time darkens its shadow again. So this redraws, in the
//              order Refresh draws the whole map (bases, hats, borders,
//              improvements), every tile that reaches into the tile's
//              rectangle (headroom and diamond: the tile, its hat and the
//              borders of its neighbours along its edges), and puts back what
//              that drew outside the rectangle. The result is what Refresh
//              would draw there.
//
//----------------------------------------------------------------------------
void TiledMap::RedrawTile
(
	const MapPoint *    point
)
{
	if (TileIsVisible(point->x, point->y) && ReadyToDraw())
	{
		sint32 const width   = GetZoomTilePixelWidth();
		sint32 const height  = GetZoomTilePixelHeight();
		sint32 const grid    = GetZoomTileGridHeight();

		sint32 px, py;
		maputils_MapXY2PixelXY(point->x, point->y, &px, &py);

		// The tile's rectangle, a pixel or two wider for the lines drawn
		// on its edges and corners.
		RECT const target = { px - 2, py - 1, px + width + 3, py + grid + 2 };

		// Tiles that reach into it: rows up to a grid height above and
		// below, a tile width to each side.
		sint32 tileX;
		maputils_MapX2TileX(point->x, point->y, &tileX);
		sint32 const rowReach = (grid + height / 2 - 1) / (height / 2);

		sint32 mapWidth, mapHeight;
		GetMapMetrics(&mapWidth, &mapHeight);

		struct Tile { sint32 row, column; };
		Tile   tiles[64];
		size_t count = 0;
		RECT   outer = target;

		for (sint32 row = point->y - rowReach; row <= point->y + rowReach; ++row)
		{
			if (!g_theWorld->IsYwrap() && (row < 0 || row >= mapHeight)) continue;

			for (sint32 column = tileX - 2; column <= tileX + 2; ++column)
			{
				if (!g_theWorld->IsXwrap() && (column < 0 || column >= mapWidth)) continue;

				sint32 j = column, i = row;
				maputils_WrapPoint(j, i, &j, &i);
				sint32 const mapX = maputils_TileX2MapX(j, i);

				sint32 x, y;
				maputils_MapXY2PixelXY(mapX, i, &x, &y);

				// Its own rectangle, a little wider for hats and lines
				RECT const own = { x - 2, y - 2, x + width + 4, y + grid + 2 };
				if (own.right <= target.left || own.left >= target.right
				 || own.bottom <= target.top || own.top >= target.bottom)
				{
					continue;
				}

				if (count < sizeof(tiles) / sizeof(tiles[0]))
				{
					tiles[count].row    = row;
					tiles[count].column = column;
					++count;
				}

				outer.left   = std::min(outer.left,   own.left);
				outer.top    = std::min(outer.top,    own.top);
				outer.right  = std::max(outer.right,  own.right);
				outer.bottom = std::max(outer.bottom, own.bottom);
			}
		}

		LockSurface();

		// What is there now, around the tile
		RECT const saved =
		{
			std::max<sint32>(outer.left, 0),           std::max<sint32>(outer.top, 0),
			std::min<sint32>(outer.right, m_surfWidth), std::min<sint32>(outer.bottom, m_surfHeight)
		};
		bool const canSave = m_surfBase && saved.left < saved.right && saved.top < saved.bottom;
		sint32 const savedWidth = canSave ? saved.right - saved.left : 0;
		std::vector<Pixel16> backup;
		if (canSave)
		{
			backup.resize(static_cast<size_t>(savedWidth) * (saved.bottom - saved.top));
			for (sint32 y = saved.top; y < saved.bottom; ++y)
			{
				memcpy(&backup[static_cast<size_t>(y - saved.top) * savedWidth],
				       m_surfBase + y * m_surfPitch + saved.left * sizeof(Pixel16),
				       savedWidth * sizeof(Pixel16));
			}
		}

		for (size_t k = 0; k < count; ++k)
			CalculateWrap(NULL, tiles[k].row, tiles[k].column);
		for (size_t k = 0; k < count; ++k)
			RedrawHat(NULL, tiles[k].row, tiles[k].column);
		for (size_t k = 0; k < count; ++k)
			RedrawBorders(NULL, tiles[k].row, tiles[k].column);
		for (size_t k = 0; k < count; ++k)
			DrawImprovements(NULL, tiles[k].row, tiles[k].column, 0);

		// Put back what was drawn outside the tile's rectangle
		if (canSave)
		{
			for (sint32 y = saved.top; y < saved.bottom; ++y)
			{
				Pixel16 *       dest = reinterpret_cast<Pixel16 *>(m_surfBase + y * m_surfPitch);
				Pixel16 const * src  = &backup[static_cast<size_t>(y - saved.top) * savedWidth] - saved.left;

				sint32 keepLeft  = saved.right;
				sint32 keepRight = saved.right;
				if (y >= target.top && y < target.bottom)
				{
					keepLeft  = std::max(target.left,  saved.left);
					keepRight = std::min(target.right, saved.right);
					if (keepLeft > keepRight) keepLeft = keepRight = saved.right;
				}

				if (keepLeft > saved.left)
					memcpy(dest + saved.left, src + saved.left, (keepLeft - saved.left) * sizeof(Pixel16));
				if (keepRight < saved.right && keepRight >= keepLeft)
					memcpy(dest + keepRight, src + keepRight, (saved.right - keepRight) * sizeof(Pixel16));
			}
		}

		AddDirtyToMap(target.left, target.top, target.right - target.left, target.bottom - target.top);

		UnlockSurface();
	}

	g_radarMap->RedrawTile(*point);
}

void TiledMap::BlackTile(aui_Surface *surface, const MapPoint *point)
{
	if (!TileIsVisible(point->x, point->y)) return;

	sint32 x,y;
	maputils_MapXY2PixelXY(point->x,point->y,&x,&y);

	if (m_zoomLevel == k_ZOOM_LARGEST)
		DrawBlackTile(surface, x, y);
	else {

		DrawBlackScaledLow(surface, *point, x, y, GetZoomTilePixelWidth(), GetZoomTilePixelHeight());
	}
}

void TiledMap::Blt(aui_Surface *surf)
{
	RECT			rect = {0, 0, surf->Width(), surf->Height()};
	extern C3UI		*g_c3ui;

	g_c3ui->TheBlitter()->Blt(surf, 0, 0, m_surface, &rect, 0);
}

bool TiledMap::TileIsCompletelyVisible(sint32 mapX, sint32 mapY, RECT *viewRect)
{
    RECT	shrunkMapViewRect   = viewRect ? *viewRect : m_mapViewRect;

	sint32  shrinkX             =
        (sint32)ceil((double)k_TILE_PIXEL_WIDTH / (double)GetZoomTilePixelWidth());
	sint32  shrinkY             =
        (sint32)ceil((double)k_TILE_GRID_HEIGHT / (double)GetZoomTileGridHeight());

	shrinkX *= 2;
	shrinkY *= 2;

	InflateRect(&shrunkMapViewRect, -shrinkX, -shrinkY);

	if(g_radarWindow->Height()) {
		shrunkMapViewRect.bottom -= (g_radarWindow->Height() / (GetZoomTilePixelHeight())) * 2;
	}
	RECT ul = shrunkMapViewRect;
	RECT ll = shrunkMapViewRect;
	RECT ur = shrunkMapViewRect;
	RECT lr = shrunkMapViewRect;

	sint32 mapWidth, mapHeight;
	GetMapMetrics(&mapWidth,&mapHeight);
	sint32 tileX, tileY = mapY;
	maputils_MapX2TileX(mapX,mapY,&tileX);

	if (shrunkMapViewRect.left < 0) {
		ul.left = ll.left = 0;
		ul.right = ll.right = shrunkMapViewRect.right;
		ur.left = lr.left = shrunkMapViewRect.left + mapWidth;
		ur.right = lr.right = mapWidth;
	}
	if (shrunkMapViewRect.right >= mapWidth) {
		ul.left = ll.left = 0;
		ul.right = ll.right = shrunkMapViewRect.right - mapWidth;
		ur.left = lr.left = shrunkMapViewRect.left;
		ur.right = lr.right = mapWidth;
	}
	if (shrunkMapViewRect.top < 0) {
		ul.top = ur.top = 0;
		ul.bottom = ur.bottom = shrunkMapViewRect.bottom;
		ll.top = lr.top = shrunkMapViewRect.top + mapHeight;
		ll.bottom = lr.bottom = mapHeight;
	}
	if (shrunkMapViewRect.bottom >= mapHeight) {
		ll.top = lr.top = shrunkMapViewRect.top;
		ll.bottom = lr.bottom = mapHeight;
		ul.top = ur.top = 0;
		ul.bottom = ur.bottom = shrunkMapViewRect.bottom - mapHeight;
	}

	POINT point = {tileX,tileY};

	return (PtInRect(&ul,point) ||
			PtInRect(&ll,point) ||
			PtInRect(&ur,point) ||
			PtInRect(&lr,point)
           );
}

/// Determine whether a tile is visible
/// \param mapX X coordinate of tile
/// \param mapY Y coordinate of tile
/// \remarks The mapZ coordinate parameter is not used
#if defined(_SMALL_MAPPOINTS)
bool TiledMap::TileIsVisible(sint32 mapX, sint32 mapY)
#else
bool TiledMap::TileIsVisible(sint32 mapX, sint32 mapY, sint32 /* mapZ */)
#endif
{
	RECT ul = m_mapViewRect;
	RECT ll = m_mapViewRect;
	RECT ur = m_mapViewRect;
	RECT lr = m_mapViewRect;

	sint32 mapWidth, mapHeight;
	GetMapMetrics(&mapWidth,&mapHeight);
	sint32 tileX, tileY = mapY;
	maputils_MapX2TileX(mapX,mapY,&tileX);

	if (m_mapViewRect.left < 0) {
		ul.left = ll.left = 0;
		ul.right = ll.right = m_mapViewRect.right;
		ur.left = lr.left = m_mapViewRect.left + mapWidth;
		ur.right = lr.right = mapWidth;
	}
	if (m_mapViewRect.right >= mapWidth) {
		ul.left = ll.left = 0;
		ul.right = ll.right = m_mapViewRect.right - mapWidth;
		ur.left = lr.left = m_mapViewRect.left;
		ur.right = lr.right = mapWidth;
	}
	if (m_mapViewRect.top < 0) {
		ul.top = ur.top = 0;
		ul.bottom = ur.bottom = m_mapViewRect.bottom;
		ll.top = lr.top = m_mapViewRect.top + mapHeight;
		ll.bottom = lr.bottom = mapHeight;
	}
	if (m_mapViewRect.bottom >= mapHeight) {
		ll.top = lr.top = m_mapViewRect.top;
		ll.bottom = lr.bottom = mapHeight;
		ul.top = ur.top = 0;
		ul.bottom = ur.bottom = m_mapViewRect.bottom - mapHeight;
	}

	POINT point = {tileX,tileY};

	if(!g_theWorld->IsXwrap()) {
		if(m_mapViewRect.left < 0) {
			return PtInRect(&ul, point) || PtInRect(&ll, point);
		}

		if(m_mapViewRect.right >= mapWidth) {
			return PtInRect(&ur, point) || PtInRect(&lr, point);
		}
	}

	if(!g_theWorld->IsYwrap()) {
		if(m_mapViewRect.top < 0) {
			return PtInRect(&ul, point) || PtInRect(&ur, point);
		}

		if(m_mapViewRect.bottom >= mapHeight) {
			return PtInRect(&ll, point) || PtInRect(&lr, point);
		}
	}

	return (PtInRect(&ul,point) || PtInRect(&ll,point) ||
			PtInRect(&ur,point) || PtInRect(&lr,point));
}

Pixel16 TiledMap::average(Pixel16 pixel1, Pixel16 pixel2, Pixel16 pixel3, Pixel16 pixel4)
{
	short		r1, g1, b1,
				r2, g2, b2,
				r3, g3, b3,
				r4, g4, b4;
	short		r0, g0, b0;

	if (g_is565Format) {
		r1 = (pixel1 & 0xF800) >> 11;
		g1 = (pixel1 & 0x07E0) >> 5;
		b1 = (pixel1 & 0x001F);

		r2 = (pixel2 & 0xF800) >> 11;
		g2 = (pixel2 & 0x07E0) >> 5;
		b2 = (pixel2 & 0x001F);

		r3 = (pixel3 & 0xF800) >> 11;
		g3 = (pixel3 & 0x07E0) >> 5;
		b3 = (pixel3 & 0x001F);

		r4 = (pixel4 & 0xF800) >> 11;
		g4 = (pixel4 & 0x07E0) >> 5;
		b4 = (pixel4 & 0x001F);

		r0 = (r1 + r2 + r3 + r4) >> 2;
		g0 = (g1 + g2 + g3 + g4) >> 2;
		b0 = (b1 + b2 + b3 + b4) >> 2;

		return (r0 << 11) | (g0 << 5) | b0;
	} else {
		r1 = (pixel1 & 0x7C00) >> 10;
		g1 = (pixel1 & 0x03E0) >> 5;
		b1 = (pixel1 & 0x001F);

		r2 = (pixel2 & 0x7C00) >> 10;
		g2 = (pixel2 & 0x03E0) >> 5;
		b2 = (pixel2 & 0x001F);

		r3 = (pixel3 & 0x7C00) >> 10;
		g3 = (pixel3 & 0x03E0) >> 5;
		b3 = (pixel3 & 0x001F);

		r4 = (pixel4 & 0x7C00) >> 10;
		g4 = (pixel4 & 0x03E0) >> 5;
		b4 = (pixel4 & 0x001F);

		r0 = (r1 + r2 + r3 + r4) >> 2;
		g0 = (g1 + g2 + g3 + g4) >> 2;
		b0 = (b1 + b2 + b3 + b4) >> 2;

		return (r0 << 10) | (g0 << 5) | b0;
	}

}

void TiledMap::ProcessRun(Pixel16 **rowData1, Pixel16 **rowData2, Pixel16 *pix1, Pixel16 *pix2,
					sint32 pos, Pixel16 destPixel, short transparency, Pixel16 outlineColor,
					sint32 flags)
{
	static sint32		mode1;
	static sint32		mode2;
	static sint32		pos1;
	static sint32		pos2;
	static sint32		end1, end2;
	static sint32		alpha1, alpha2;
	static sint32		oldend1, oldend2;

	Pixel16				pixel1 = 0;
	Pixel16				pixel2 = 0;

	if (pos == -1) {
		end1 = ReadTag(&mode1, rowData1, &alpha1);
		end2 = ReadTag(&mode2, rowData2, &alpha2);

		pos1 = 0;
		pos2 = 0;

		oldend1 = 0;
		oldend2 = 0;

		*pix1 = k_MEDIUM_KEY;
		*pix2 = k_MEDIUM_KEY;

		return;
	}

	uint32 shadowRgbMask = pixelutils_GetShadow16RGBMask();
	while (pos1 <= pos) {
		switch (mode1) {
			case k_TILE_SKIP_RUN_ID	:
					pixel1 = k_MEDIUM_KEY;
				break;
			case k_TILE_COPY_RUN_ID			: {
					if (!(flags & k_OVERLAY_FLAG_SHADOWSONLY)) {
						pixel1 = **rowData1;
					} else {
						pixel1 = k_MEDIUM_KEY;
					}
					(*rowData1)++;
				}
				break;
			case k_TILE_SHADOW_RUN_ID : {
					if (!(flags & k_OVERLAY_FLAG_NOSHADOWS)) {
						pixel1 = pixelutils_Shadow16(**rowData1, shadowRgbMask);
					} else {
						pixel1 = k_MEDIUM_KEY;
					}
				}
				break;

			default :
				Assert(mode1 == k_TILE_SKIP_RUN_ID || mode1 == k_TILE_COPY_RUN_ID || mode1 == k_TILE_SHADOW_RUN_ID);
		}

		pos1++;

		if (pos1 >= end1) {
			oldend1 = end1;
			end1 = oldend1 + ReadTag(&mode1, rowData1, &alpha1);
		}
	}

	while (pos2 <= pos) {

		switch (mode2) {
			case k_TILE_SKIP_RUN_ID	:
					pixel2 = k_MEDIUM_KEY;
				break;
			case k_TILE_COPY_RUN_ID			:
				{
					if (!(flags & k_OVERLAY_FLAG_SHADOWSONLY)) {
						pixel2 = **rowData2;
					} else {
						pixel2 = k_MEDIUM_KEY;
					}
					(*rowData2)++;
				}
				break;
			case k_TILE_SHADOW_RUN_ID		:
				{
					if (!(flags & k_OVERLAY_FLAG_SHADOWSONLY)) {
						pixel2 = pixelutils_Shadow16(**rowData2, shadowRgbMask);
					} else {
						pixel2 = k_MEDIUM_KEY;
					}
				}
				break;

			default :
				Assert(mode2 == k_TILE_SKIP_RUN_ID || mode2 == k_TILE_COPY_RUN_ID || mode2 == k_TILE_SHADOW_RUN_ID);
		}

		pos2++;

		if (pos2 >= end2) {
			oldend2 = end2;
			end2 = oldend2 + ReadTag(&mode2, rowData2, &alpha2);
		}
	}

	*pix1 = pixel1;
	*pix2 = pixel2;
}

sint32 TiledMap::ReadTag(sint32 *mode, Pixel16 **rowData, sint32 *alpha)
{
	sint32			len;
	Pixel16		tag = **rowData;

	*mode = (tag & 0x0F00) >> 8;
	(*rowData)++;

	switch (*mode) {
		case k_TILE_SKIP_RUN_ID	:
			len = tag & 0x00FF;
			break;
		case k_TILE_COPY_RUN_ID :
			len = tag & 0x00FF;
		break;
		case k_TILE_SHADOW_RUN_ID :
			len = tag & 0x00FF;
			break;
		default :
			len = 1;
	}
	return len;
}

bool TiledMap::PointInMask(POINT hitPt) const
{
	sint32 x = (sint32)((double)hitPt.x / GetZoomScale(GetZoomLevel()));
	sint32 y = (sint32)(((double)hitPt.y / GetZoomScale(GetZoomLevel())) + k_TILE_PIXEL_HEADROOM);

	return (x >= m_tileHitMask[y].start) && (x <= m_tileHitMask[y].end);
}

bool TiledMap::MousePointToTilePos(POINT point, MapPoint &tilePos) const
{
	sint32      width   = GetZoomTilePixelWidth();
	sint32      height  = GetZoomTilePixelHeight();

    sint32  xoff,yoff;
	GetSmoothScrollOffsets(xoff,yoff);
  	sint32  x = point.x + xoff;
	sint32  y = point.y + yoff;


	if (!(m_mapViewRect.top & 1)) y -= GetZoomTileHeadroom();

	MapPoint		pos ((x / width) + m_mapViewRect.left,
                         (y / height) + m_mapViewRect.top/2
                        );

	POINT			hitPt;
 	hitPt.x = x % width;
	hitPt.y = y % height;

	sint16			maxX = static_cast<sint16>(m_mapBounds.right);

	if (!PointInMask(hitPt)) {

		pos.x = (sint16)((x + (width/2)) / width - 1 + m_mapViewRect.left);
		pos.y = (sint16)(((y + (height)/2) / height - 1) + m_mapViewRect.top/2);

		hitPt.x = (x + (width/2)) % width;
		hitPt.y = (y + (height)/2) % height;

		if (!PointInMask(hitPt))
			return false;
		else {
			if (pos.x >= pos.y) {
				tilePos.x = pos.x - pos.y;
			} else {
				tilePos.x = maxX + pos.x - pos.y;
			}
			tilePos.y = pos.y * 2 + 1;
		}
	} else {
		if (pos.x >= pos.y) {
			tilePos.x = pos.x - pos.y;
		} else {
			tilePos.x = maxX + pos.x - pos.y;
		}
		tilePos.y = pos.y * 2;
	}

	if(!g_theWorld->IsXwrap()) {
		if(pos.x < 0)
			return false;
		if(pos.x >= g_theWorld->GetXWidth())
			return false;
	}


	if((m_mapViewRect.top) & 1 && (m_mapViewRect.top < 0)) {
		tilePos.y -= 2;
    	tilePos.x++;
	}





	if (tilePos.x <0) tilePos.x = static_cast<sint16>(g_theWorld->GetWidth()) + tilePos.x;
	else if (g_theWorld->GetWidth() <= tilePos.x) tilePos.x = tilePos.x - static_cast<sint16>(g_theWorld->GetWidth());

	if (g_theWorld->IsYwrap()) {
		sint16 sx, sy;

		if (tilePos.y < 0) {
			sx = (sint16)g_theWorld->GetWidth();
			sy = (sint16)g_theWorld->GetHeight();
			tilePos.y = sy + tilePos.y;
			tilePos.x = (tilePos.x + (sx - (sy/2))) % sx;
		} else if (g_theWorld->GetHeight() <= tilePos.y) {
			sx = (sint16)g_theWorld->GetWidth();
			sy = (sint16)g_theWorld->GetHeight();
			tilePos.y = tilePos.y - sy;
			tilePos.x = (tilePos.x - (sx - (sy/2))) % sx;
		}
	} else {

		if (tilePos.y <0) {
			tilePos.y = 0;
			return false;
		} else if (g_theWorld->GetHeight() <= tilePos.y) {
			tilePos.y = static_cast<sint16>(g_theWorld->GetHeight() -1);
			return false;
		}
	}


    Assert (m_mapBounds.left <= tilePos.x);
    Assert (tilePos.x < m_mapBounds.right);
    Assert (m_mapBounds.top <= tilePos.y);
    Assert (tilePos.y < m_mapBounds.bottom);

	return true;
}

void TiledMap::HandleCheat(MapPoint &pos)
{
	if (ScenarioEditor::PlaceStartFlags())
    {
		ScenarioEditor::PlaceFlag(pos);
		return;
	}

	bool needPostProcess = false;
	if(ScenarioEditor::PaintHutMode()) {
		if(g_theWorld->GetCell(pos)->GetGoodyHut()) {
			g_theWorld->GetCell(pos)->DeleteGoodyHut();
		} else {
			g_theWorld->GetCell(pos)->CreateGoodyHut();
		}
		needPostProcess = true;
	}

	if(ScenarioEditor::PaintRiverMode()) {
		if (g_theWorld->IsRiver(pos)) {
			g_theWorld->UnsetRiver(pos.x, pos.y);
		} else {
			g_theWorld->SetRiver( pos );
		}

		needPostProcess = true;
	}

	if(ScenarioEditor::PaintGoodsMode()) {
		sint32 curGood;
		if(g_theWorld->GetGood(pos, curGood)) {
			g_theWorld->ClearGoods(pos.x, pos.y);
		} else {
			g_theWorld->SetGood(pos.x, pos.y, ScenarioEditor::PaintGood() + 1);
		}
		needPostProcess = true;
	}

	if(needPostProcess) {
		RadiusIterator it(pos, 1, 2.0);
		MapPoint mpos;
		for(it.Start(); !it.End(); it.Next()) {
			mpos = it.Pos();
			PostProcessTile(mpos, GetTileInfo(mpos));
			RedrawTile(&mpos);
		}
		return;
	}

	if ( ScenarioEditor::PaintTerrainImprovementMode() )
	{
		Player * p = g_player[g_selected_item->GetVisiblePlayer()];
		if (!p) return;
		TerrainImprovement theImprovement =
            g_theUnfinishedImprovementPool->Create
                (p->m_owner,
				 pos,
				 ScenarioEditor::PaintTerrainImprovement(),
				 0
                );

		if (g_theUnfinishedImprovementPool->IsValid(theImprovement.m_id))
        {
			p->m_terrainImprovements->Insert(theImprovement);
			theImprovement.Complete();
		}
	}

	if (g_placeGoodsMode || ScenarioEditor::PaintTerrainMode())
    {
		sint32      tileNum     = ScenarioEditor::PaintTerrainMode()
                                  ? ScenarioEditor::PaintTerrain()
                                  : 0;
        bool        river       = false;

		if (g_placeGoodsMode)
        {
			sint32 curGood;
			if(g_theWorld->GetGood(pos, curGood))
            {
				g_theWorld->ClearGoods(pos.x, pos.y);
			}
            else
            {
				g_theWorld->SetGood(pos.x, pos.y, g_placeGoodsMode);
			}
		}
        else
        {
			switch (tileNum)
            {
			case TILEPAD_TYPE_GOODY:
				if (g_theWorld->IsLand(pos))
                {
                    GoodyHut * hut = g_theWorld->GetGoodyHut(pos);
					if (hut)
                    {
						g_theWorld->GetCell(pos)->DeleteGoodyHut();
					}
                    else
                    {
						g_theWorld->GetCell(pos)->CreateGoodyHut();
					}
					river = true;
				}
				else
                {
					return;
				}
				break;

			case TILEPAD_TYPE_RIVER:
				if (g_theWorld->IsRiver(pos))
                {
					g_theWorld->UnsetRiver(pos.x, pos.y);
				}
                else
                {
					g_theWorld->SetRiver( pos );
				}
				river = true;
				break;

			default:
				// No action
				break;
			}
		}

		g_theWorld->CutImprovements(pos);

		if (!river && !g_placeGoodsMode)
        {
			sint32 radius = 1;
			switch(ScenarioEditor::BrushSize())
            {
			default:
            // case 2:
				break;
			case 1:
				radius = 0;
				break;
			case 4:
				radius = 2;
				break;
			}

			g_theWorld->SmartSetTerrain(pos, tileNum, radius);
		}

#if 0

		g_theWorld->GetCell(pos)->CalcTerrainMoveCost();

		if (g_theWorld->GetCell(pos)->IsAnyUnitInCell()) {
			if (!g_theWorld->GetCell(pos)->UnitArmy()->CanEnter(pos)) {
				g_theWorld->GetCell(pos)->UnitArmy()->KillList(CAUSE_REMOVE_ARMY_CHEAT, -1);
			}
		}

		if (g_theWorld->HasCity(pos)) {
			if (!g_theWorld->CanEnter(pos, g_theWorld->GetCell(pos)->GetCity().GetMovementType())) {
				g_theWorld->GetCell(pos)->GetCity().KillUnit(CAUSE_REMOVE_ARMY_CHEAT, -1);
			}
		}
#endif





	}

	if ( ScenarioEditor::PlaceUnitsMode() || ScenarioEditor::PlaceCityMode()) {

		sint32 unitNum = ScenarioEditor::PlaceUnitsMode() ? ScenarioEditor::UnitIndex() : g_unitNum;

		Player *p = g_player[g_selected_item->GetVisiblePlayer()];
		if (!p) return;
		sint32 govType = p->GetGovernmentType();

		if(ScenarioEditor::PlaceCityMode()) {
			sint32 ui;
			for(ui = 0; ui < g_theUnitDB->NumRecords(); ui++) {
				if(g_theUnitDB->Get(ui, govType)->GetHasPopAndCanBuild() &&
				   g_theUnitDB->Get(ui, govType)->GetMovementTypeLand()) {
					unitNum = ui;
					break;
				}
			}
			Assert(ui < g_theUnitDB->NumRecords());
		}

		if (g_killMode) {

			Cell *cell = g_theWorld->GetCell(pos);
			if(cell->UnitArmy()) {
				cell->UnitArmy()->KillList(CAUSE_REMOVE_ARMY_TOE, -1);
				g_selected_item->Deselect(g_selected_item->GetVisiblePlayer());
			}

			if (0 != cell->GetCity().m_id) {
				cell->GetCity().KillUnit(CAUSE_REMOVE_ARMY_TOE, -1);
			}
		} else
		if (unitNum != -1) {
			if (g_theWorld->CanEnter(pos, g_theUnitDB->Get(unitNum, govType)->GetMovementType()) ||
				g_theUnitDB->Get(unitNum, govType)->GetHasPopAndCanBuild() ||
				g_theUnitDB->Get(unitNum, govType)->GetIsTrader()) {

				if(g_theUnitDB->Get(unitNum, govType)->GetHasPopAndCanBuild()) {
					if(g_theWorld->IsWater(pos) || g_theWorld->IsShallowWater(pos)) {
						sint32 i;
						for(i = 0; i < g_theUnitDB->NumRecords(); i++) {
							if(g_theUnitDB->Get(i, govType)->GetHasPopAndCanBuild() &&
								g_theUnitDB->Get(i, govType)->GetMovementTypeSea()) {
								unitNum = i;
								break;
							}
						}
					}
					Unit id1 = p->CreateCity(unitNum, pos, CAUSE_NEW_CITY_CHEAT, NULL, -1);
					//Added by Martin Gühmann to make the created city selected.
					g_selected_item->SetSelectCity(id1);
					//End Add
				} else {

					if (g_theWorld->HasCity(pos)) {
						if (g_theWorld->GetCell(pos)->GetCity().GetOwner() == g_selected_item->GetVisiblePlayer()) {
							p->CreateUnit(unitNum, pos, Unit(), FALSE, CAUSE_NEW_ARMY_CHEAT);
						}
					} else {

						p->CreateUnit(unitNum, pos, Unit(), FALSE, CAUSE_NEW_ARMY_CHEAT);
					}
				}
			}
		}
	}
}







void TiledMap::AdjustForOverlappingSprite(POINT mousePt, MapPoint &pos)
{
	MapPoint		newPos;
	Unit			top;

	pos.GetNeighborPosition(SOUTH, newPos);
	if (g_theWorld->GetTopVisibleUnit(newPos, top)) {
		if (top.GetActor()) {
			if (top.GetActor()->HitTest(mousePt)) {
				pos = newPos;
				return;
			}
		}
	}

	pos.GetNeighborPosition(SOUTHWEST, newPos);
	if (g_theWorld->GetTopVisibleUnit(newPos, top)) {
		if (top.GetActor()) {
			if (top.GetActor()->HitTest(mousePt)) {
				pos = newPos;
				return;
			}
		}
	}

	pos.GetNeighborPosition(SOUTHEAST, newPos);
	if (g_theWorld->GetTopVisibleUnit(newPos, top)) {
		if (top.GetActor()) {
			if (top.GetActor()->HitTest(mousePt)) {
				pos = newPos;
				return;
			}
		}
	}

}

void TiledMap::MouseDrag(aui_MouseEvent *data)
{
	MapPoint		pos;

    if (GetMouseTilePos(pos)) {




		if (data->lbutton && !data->rbutton) {

			if (g_isCheatModeOn || ScenarioEditor::HandleClicks()) {

				if(ScenarioEditor::SelectRegion()) {
					ScenarioEditor::ExpandRegion(pos);
				} else {
					HandleCheat(pos);
				}
			} else {
				g_selected_item->RegisterClick(pos, data, FALSE,
											   true, false);
			}
		}
	}
}

void TiledMap::Click(aui_MouseEvent *data, bool doubleClick)
{
	MapPoint		pos;
	POINT			point = data->position;   // relative to the background window, logical
	point.x = LogicalToMap(point.x);
	point.y = LogicalToMap(point.y);

	if (MousePointToTilePos(point, pos))
	{
		if (data->lbutton && !data->rbutton)
		{
			if (g_isCheatModeOn || ScenarioEditor::HandleClicks())
			{
				if(ScenarioEditor::SelectRegion())
				{
					ScenarioEditor::StartRegion(pos);
				}
				else if(ScenarioEditor::PasteMode())
				{
					ScenarioEditor::Paste(pos);
				}
				else
				{
					HandleCheat(pos);
				}
			}
			else if ( g_isTransportOn )
			{
				g_isTransportOn = FALSE;
				g_selected_item->Deselect( g_selected_item->GetVisiblePlayer() );
			}
			else if (g_tileImprovementMode)
			{
				// Nothing
			}
			else
			{
				g_selected_item->RegisterClick(pos, data, doubleClick,
											   false, false);
			}
		}
		else
		{
			if (data->rbutton && !data->lbutton)
			{
				if ( g_tileImprovementMode )
				{
					g_selected_item->Deselect( g_selected_item->GetVisiblePlayer() );
				}
				else
				{
					g_selected_item->RegisterClick(pos, data, doubleClick, false, false);
				}
			}
			else
			{
				// Nothing
			}
		}
	}
}

void TiledMap::Drop(aui_MouseEvent *data)
{
	MapPoint		pos;
	POINT           point = data->position;   // relative to the background window, logical
	point.x = LogicalToMap(point.x);
	point.y = LogicalToMap(point.y);

	if (MousePointToTilePos(point, pos)) {

		if (g_isCheatModeOn) {

		}
		else if(ScenarioEditor::SelectRegion()) {
			ScenarioEditor::EndRegion(pos);
		}
		else if (g_tradeSelectedState)
		{

			g_tradeSelectedState = FALSE;
	        TradeRoute * route;
			g_grabbedItem->GetGrabbedItem(&route);

			route->SetPathSelectionState(k_TRADEROUTE_NO_PATH);

			if (!route->IsSelectedPathSame())
			{

				route->UpdateSelectedCellData(*route);
			}
			else route->ClearSelectedPath();
		}
		else {
			g_selected_item->RegisterClick(pos, data, FALSE,
										   false, true);
		}
	}
}

void TiledMap::Idle(void)
{
	MapPoint point;
	if (!GetMouseTilePos(point)) return;

	if (g_tradeSelectedState)
	{
	    TradeRoute * route;
		g_grabbedItem->GetGrabbedItem(&route);

		route->SetPathSelectionState(k_TRADEROUTE_SELECTED_PATH);
		route->GenerateSelectedPath(point);
	}
}

bool TiledMap::GetMousePos(POINT &pos) const
{
	Assert(g_c3ui && g_background);
	if (!g_c3ui || !g_background) return false;

	aui_Mouse * mouse = g_c3ui->TheMouse();
	if (mouse == NULL) return false;

	pos.x = LogicalToMap(mouse->X() - g_background->X());
	pos.y = LogicalToMap(mouse->Y() - g_background->Y());
	return true;
}

bool TiledMap::GetMouseTilePos(MapPoint &pt) const
{
	POINT   pos;
	return GetMousePos(pos) && MousePointToTilePos(pos, pt);
}

// A box this small (logical pixels each way) is a Shift click.
static const sint32 k_BOX_SELECT_CLICK_SIZE = 4;

bool TiledMap::CanBoxSelect() const
{
	if (!g_selected_item || !g_theWorld) return false;
	if (g_isCheatModeOn || ScenarioEditor::HandleClicks()) return false;
	if (g_tileImprovementMode || g_isTransportOn || g_tradeSelectedState) return false;

	return g_selected_item->CanBoxSelect();
}

void TiledMap::BeginBoxSelect(POINT logicalPoint)
{
	m_boxSelecting = true;
	m_boxStart     = logicalPoint;
}

void TiledMap::CancelBoxSelect()
{
	m_boxSelecting = false;
}

void TiledMap::EndBoxSelectAtMouse()
{
	if (!m_boxSelecting) return;

	if (g_c3ui && g_c3ui->TheMouse() && g_background)
	{
		POINT point;
		point.x = g_c3ui->TheMouse()->X() - g_background->X();
		point.y = g_c3ui->TheMouse()->Y() - g_background->Y();
		EndBoxSelect(point);
	}
	else
	{
		CancelBoxSelect();
	}
}

void TiledMap::EndBoxSelect(POINT logicalPoint)
{
	if (!m_boxSelecting) return;
	m_boxSelecting = false;

	if (!CanBoxSelect()) return;

	PLAYER_INDEX const player = g_selected_item->GetVisiblePlayer();
	Player * const     owner  = g_player[player];
	if (!owner || !owner->m_all_armies) return;

	DynamicArray<Army> found;

	bool const isClick =
	       std::abs(logicalPoint.x - m_boxStart.x) <= k_BOX_SELECT_CLICK_SIZE
	    && std::abs(logicalPoint.y - m_boxStart.y) <= k_BOX_SELECT_CLICK_SIZE;

	if (isClick)
	{
		// Every army of the player on the clicked tile.
		POINT point = { LogicalToMap(logicalPoint.x), LogicalToMap(logicalPoint.y) };
		MapPoint tile;
		if (MousePointToTilePos(point, tile))
		{
			CellUnitList * units = g_theWorld->GetCell(tile)->UnitArmy();
			for (sint32 i = 0; units && i < units->Num(); ++i)
			{
				Unit u = units->Access(i);
				if (u.IsValid() && u.GetOwner() == player && u.GetArmy().IsValid()
				&& !found.IsPresent(u.GetArmy()))
				{
					found.Insert(u.GetArmy());
				}
			}
		}
	}
	else
	{
		// The box in map pixels, the frame tile positions are in (see
		// MousePointToTilePos and maputils_MapXY2PixelXY).
		RECT box;
		box.left   = LogicalToMap(std::min(m_boxStart.x, logicalPoint.x));
		box.right  = LogicalToMap(std::max(m_boxStart.x, logicalPoint.x));
		box.top    = LogicalToMap(std::min(m_boxStart.y, logicalPoint.y));
		box.bottom = LogicalToMap(std::max(m_boxStart.y, logicalPoint.y));

		sint32 const halfWidth  = GetZoomTilePixelWidth() / 2;
		sint32 const halfHeight = GetZoomTilePixelHeight() / 2;
		sint32 const headroom   = GetZoomTileHeadroom();

		for (sint32 i = 0; i < owner->m_all_armies->Num(); ++i)
		{
			Army army = owner->m_all_armies->Access(i);
			if (!army.IsValid() || army.Num() < 1) continue;
			if (army.HasLeftMap()) continue;
			if (army[0].IsBeingTransported()) continue;

			MapPoint pos;
			army.GetPos(pos);
			if (!TileIsVisible(pos.x, pos.y)) continue;

			sint32 x, y;
			maputils_MapXY2PixelXY(pos.x, pos.y, &x, &y);
			sint32 const centreX = x + halfWidth;
			sint32 const centreY = y + headroom + halfHeight;

			if (centreX >= box.left && centreX <= box.right
			&&  centreY >= box.top  && centreY <= box.bottom
			){
				found.Insert(army);
			}
		}
	}

	g_selected_item->SelectArmies(found);
}

void TiledMap::DrawSelectionBox(aui_Surface *surface)
{
	if (!m_boxSelecting || !surface) return;

	if (!g_c3ui || !g_c3ui->TheMouse() || !g_background) return;

	sint32 const mouseX = g_c3ui->TheMouse()->X() - g_background->X();
	sint32 const mouseY = g_c3ui->TheMouse()->Y() - g_background->Y();

	// In map pixels, inside the surface.
	sint32 left   = LogicalToMap(std::min<sint32>(m_boxStart.x, mouseX));
	sint32 right  = LogicalToMap(std::max<sint32>(m_boxStart.x, mouseX));
	sint32 top    = LogicalToMap(std::min<sint32>(m_boxStart.y, mouseY));
	sint32 bottom = LogicalToMap(std::max<sint32>(m_boxStart.y, mouseY));

	left   = std::max<sint32>(left, 0);
	top    = std::max<sint32>(top, 0);
	right  = std::min<sint32>(right,  surface->Width()  - 1);
	bottom = std::min<sint32>(bottom, surface->Height() - 1);
	if (right <= left || bottom <= top) return;

	Pixel16 const color = g_colorSet->GetColor(COLOR_WHITE);
	primitives_ClippedLine16(*surface, left,  top,    right, top,    color);
	primitives_ClippedLine16(*surface, left,  bottom, right, bottom, color);
	primitives_ClippedLine16(*surface, left,  top,    left,  bottom, color);
	primitives_ClippedLine16(*surface, right, top,    right, bottom, color);

	// Only the edges are dirty: the next frame restores them from the map.
	AddDirtyToMix(left,  top,    right - left + 1, 1);
	AddDirtyToMix(left,  bottom, right - left + 1, 1);
	AddDirtyToMix(left,  top,    1, bottom - top + 1);
	AddDirtyToMix(right, top,    1, bottom - top + 1);
}

TileInfo *TiledMap::GetTileInfo(const MapPoint &pos)
{

	if (m_localVision != NULL) {
		if(!m_localVision->IsVisible(pos)) {
			UnseenCellCarton ucell;
			if(m_localVision->GetLastSeen(pos, ucell))
				return ucell.m_unseenCell->GetTileInfo();
		}
	}
	return g_theWorld->GetTileInfo(pos);
}

void TiledMap::NextPlayer(void)
{
	m_nextPlayer = TRUE;
}

void TiledMap::CopyVision()
{
	sint32  newPlayer   = g_selected_item->GetVisiblePlayer();
	if (g_player[newPlayer])
	{
		m_localVision->SetAmOnScreen(false);
		m_localVision = g_player[newPlayer]->m_vision;
		m_oldPlayer   = newPlayer;
		m_localVision->SetAmOnScreen(true);
	}

	Refresh();
	InvalidateMap();
}

//----------------------------------------------------------------------------
//
// Name       : TiledMap::ReadyToDraw
//
// Description: Determine whether the display should contain visible tiles.
//
// Parameters : -
//
// Globals    : g_network       : multiplayer information
//              g_slicEngine    : general game engine
//              g_selected_item : selected item on screen
//              g_turn          : turn information
//
// Returns    : bool            : tiles may be drawn
//
// Remark(s)  : The tiles may not be drawn in the following cases:
//              - For multiplayer games, when the network is not ready.
//              - When the game engine says so (e.g. between turns in hotseat).
//              - When there is no selected item (yet).
//              - Before the actual start of the game.
//
//----------------------------------------------------------------------------
bool TiledMap::ReadyToDraw() const
{
	if ((g_network.IsActive() || g_network.IsNetworkLaunch()) &&
	    !g_network.ReadyToStart()
       )
    {
		return false;
    }

    return g_slicEngine     && !g_slicEngine->ShouldScreenBeBlank() &&
           g_selected_item  &&
           g_turn           &&
                ((g_turn->GetRound() > 0) || (m_localVision->GetOwner() > 0));
}

sint32
TiledMap::DrawOverlayClipped(aui_Surface *surface, Pixel16 *data, sint32 x, sint32 y, sint32 flags)
{
	uint8			*surfBase;
	sint32			surfHeight;
	sint32			surfPitch;
	sint32			errcode;

	if (data == NULL)
		return 0;

	if (surface)
	{
		errcode = surface->Lock(NULL, (LPVOID *)&surfBase, 0);
		Assert(errcode == AUI_ERRCODE_OK);

		if ( errcode != AUI_ERRCODE_OK )
			return AUI_ERRCODE_SURFACELOCKFAILED;

		surfHeight	= surface->Height();
		surfPitch	= surface->Pitch();
	}
	else
	{
		surfBase	= m_surfBase;
		surfHeight	= m_surfHeight;
		surfPitch	= m_surfPitch;
	}

	if ((x>=surfPitch)||(y>=surfHeight))
	   return 0 ;

	if ((x < 0) || (y < 0))
		return 0;

	unsigned short	*destPixel;

	uint32    shadowRgbMask = pixelutils_GetShadow16RGBMask();
	uint16    start         = (uint16)*data++;
	uint16    end           = (uint16)*data++;
	Pixel16 * table         = data;
	Pixel16 * dataStart     = table + (end - start + 1);

	sint32 len,looplen;

	sint32 xoff=x;
	sint32 i;

	Pixel16		*rowData;
	Pixel16		tag;

	for (sint32 j = start; j <= end; j++)
	{
		destPixel = (unsigned short *)(surfBase + ((y + j) * surfPitch) + (x * 2));

		if ((y+j) >= surfHeight)
			return 0;

		if ((sint16)table[j-start] == -1)
			continue;

		rowData = dataStart + table[j-start];

		do
		{
			tag = *rowData++;
			len = (tag & 0x00FF);

			switch ((tag & 0x0F00) >> 8)
			{
				case	k_TILE_SKIP_RUN_ID	:
						destPixel	+= len;
						xoff		+= len;
						break;

				case	k_TILE_COPY_RUN_ID			:

						looplen = len;

						if (xoff<0)
						{
							looplen   += xoff;
							destPixel -= xoff;
							rowData	  -= xoff;
						}
						else
							if (xoff>surfPitch)
								looplen -= (xoff-surfPitch);

						for (i=0; i<looplen; i++)
						{
							if (!(flags & k_OVERLAY_FLAG_SHADOWSONLY))

				destPixel[i] = rowData[i];
						}

						destPixel += len;
						rowData   += len;
						break;

				case	k_TILE_SHADOW_RUN_ID		:

						looplen = len;

						if (xoff<0)
						{
							looplen += xoff;
							destPixel -= xoff;
						}
						else
							if (xoff>surfPitch)
								looplen -= (xoff-surfPitch);

						for (i=0; i<looplen; i++)
						{
							if (!(flags & k_OVERLAY_FLAG_NOSHADOWS))
								destPixel[i] = pixelutils_Shadow16(destPixel[i], shadowRgbMask);
						}

						destPixel += len;
						break;
			}

		} while ((tag & 0xF000) == 0);
	}

	if (surface)
	{
		errcode = surface->Unlock((LPVOID *)surfBase);
		Assert(errcode == AUI_ERRCODE_OK);
		if ( errcode != AUI_ERRCODE_OK ) return AUI_ERRCODE_SURFACEUNLOCKFAILED;
	}

	return 0;
}

void
TiledMap::DrawTransitionTileClipped(aui_Surface *surface, MapPoint &pos, sint32 xpos, sint32 ypos)
{
	if (!surface)
		surface = m_surface;

	uint8 * pSurfBase			= m_surfBase;
	sint32 surfWidth	= m_surfWidth;
	sint32 surfHeight	= m_surfHeight;
	sint32 surfPitch	= m_surfPitch;

	ypos+=k_TILE_PIXEL_HEADROOM;

	if (xpos > (surfWidth-k_TILE_PIXEL_WIDTH))
		return;
	if (ypos > (surfPitch-k_TILE_PIXEL_HEIGHT))
		return;

	TileInfo * tileInfo = GetTileInfo(pos);
	Assert(tileInfo);
	if (tileInfo == NULL)
		return;

	uint16 index = tileInfo->GetTileNum();

	BaseTile * baseTile = m_tileSet->GetBaseTile(index);
	if (baseTile == NULL)
		return;

	Pixel16 *data = baseTile->GetTileData();

	Pixel16	*t[4];
	Pixel16  defaults[4];

	t[0] = m_tileSet->GetTransitionData(tileInfo->GetTerrainType(), tileInfo->GetTransition(0), 0);
	t[1] = m_tileSet->GetTransitionData(tileInfo->GetTerrainType(), tileInfo->GetTransition(1), 1);
	t[2] = m_tileSet->GetTransitionData(tileInfo->GetTerrainType(), tileInfo->GetTransition(2), 2);
	t[3] = m_tileSet->GetTransitionData(tileInfo->GetTerrainType(), tileInfo->GetTransition(3), 3);

	defaults[0] = 0xF800;
	defaults[1] = 0x07E0;
	defaults[2] = 0x001F;
	defaults[3] = 0xF81F;

	Pixel16 * dataPtr = data;

	for (sint32 y = 0; y < k_TILE_PIXEL_HEIGHT; ++y)
	{
		sint32 const startX  = (y < k_TILE_PIXEL_HEADROOM) ? (k_TILE_PIXEL_HEADROOM-1-y)*2 : (y-k_TILE_PIXEL_HEADROOM)*2;
		sint32 const endX    = k_TILE_PIXEL_WIDTH - startX;

		for (sint32 x = startX; x < endX; ++x)
		{
			Pixel16 srcPixel    = *dataPtr++;
			Pixel16 tindex      = srcPixel;

			if (tindex<4)
			{
				if (t[tindex])
				{
					srcPixel = *(t[tindex]);
					t[tindex] ++;
				}
				else
					srcPixel = defaults[tindex];
			}

			int ysrc = (y+ypos);

			if (ysrc<0)
				continue;

			if (ysrc>=surfHeight)
				return;

			int xsrc = (x+xpos);

			if (xsrc<0)
				continue;

			xsrc<<=1;

		  	if (xsrc>=surfPitch)
				continue;

			Pixel16 * pDestPixel = (Pixel16 *)(pSurfBase + (ysrc*surfPitch+xsrc));

			*pDestPixel = srcPixel;
		}
	}
}






void TiledMap::SetZoomLevel(sint32 level)
{

	Assert(level >= 0 && level < k_MAX_ZOOM_LEVELS);

	// The background window used to be moved here, relative to the previous
	// level; the city and resource maps' temporary switches then left it
	// shifted. It is now placed by the view zoom, PlaceBackground.

	m_zoomLevel = level;

	m_scale = m_zoomTileScale[m_zoomLevel];

	if(m_zoomCallback)
		m_zoomCallback();
}

bool TiledMap::CanZoomIn() const
{
	return m_viewZoomLevel + 1 < m_numViewZooms;
}

bool TiledMap::ZoomIn(void)
{
	if (CanZoomIn())
	{
		ZoomUpdate(m_viewZoomLevel + 1);
		return true;
	}

	return false;
}

bool TiledMap::CanZoomOut() const
{

	if (m_viewZoomLevel <= 0)
	{
		return false;
	}

	// The map zooms out until all of it is in view. On a wrapping axis the
	// view may not be larger than the map (the land would show twice); on
	// the other it may (empty space beyond the edge, as when the view is
	// scrolled to an edge). Before, both axes had to fit, so on a small map
	// with a large screen the map could not be zoomed out very far.
	RECT current;
	RECT next;
	CalculateZoomViewRectangle(m_viewZoomLevel, current);
	CalculateZoomViewRectangle(m_viewZoomLevel - 1, next);

	sint32 width, height;
	GetMapMetrics(&width, &height);

	bool const wrapX = g_theWorld->IsXwrap();
	bool const wrapY = g_theWorld->IsYwrap();
	if (wrapX && next.right > width)   return false;
	if (wrapY && next.bottom > height) return false;

	// Some of the map is still out of view.
	return (current.right < width) || (current.bottom < height);
}

bool TiledMap::ZoomOut(void)
{

	if (CanZoomOut())
	{
		ZoomUpdate(m_viewZoomLevel - 1);
		return true;
	}

	return false;
}

// The tiles a view zoom level shows, counted from 0.
void TiledMap::CalculateZoomViewRectangle(sint32 viewZoomLevel, RECT &rectangle) const
{
	ViewZoom const & zoom = m_viewZoom[viewZoomLevel];
	CalculateViewRectangle(zoom.renderLevel,
	                       MapSurfaceWidth(zoom.displayFactor),
	                       MapSurfaceHeight(zoom.displayFactor),
	                       rectangle);

	// The column and half row CalculateMetrics adds for smooth scrolling.
	rectangle.right  += 1;
	rectangle.bottom += 1;
}

void TiledMap::CalculateViewRectangle(sint32 renderLevel, sint32 width, sint32 height, RECT &rectangle) const
{
	rectangle.left = rectangle.top = 0;

	rectangle.right = (width - (m_zoomTilePixelWidth[renderLevel] / 2)) /
		m_zoomTilePixelWidth[renderLevel];
	rectangle.bottom = (height - m_zoomTileHeadroom[renderLevel]) /
		(m_zoomTilePixelHeight[renderLevel] / 2) - 1;
}

sint32 TiledMap::GetZoomDisplayWidth() const
{
	// Total width = screen-width + 5/2 * max-tile-width, so zoomed width need to be adjusted 5/2 delta tile-width
	// The smooth scrolling room is not part of it (CalculateMetrics adds a
	// column for that).
	sint32 deltaTileWidth = m_zoomTilePixelWidth[k_ZOOM_LARGEST] - GetZoomTilePixelWidth();
	return m_displayRect.right - m_displayRect.left - k_MAP_PAN_MARGIN_WIDTH - (deltaTileWidth / 2) * 5;
}

sint32 TiledMap::GetZoomDisplayHeight() const
{
	// Total height = screen-height + 2 * max-tile-height, so zoomed height need to be adjusted 4 delta tile-height
	sint32 deltaTileHeight = m_zoomTilePixelHeight[k_ZOOM_LARGEST] - GetZoomTilePixelHeight();
	return m_displayRect.bottom - m_displayRect.top - k_MAP_PAN_MARGIN_HEIGHT - deltaTileHeight * 4;
}

void TiledMap::ZoomHitMask()
{
	for (int i=0; i<k_TILE_GRID_HEIGHT;i++) {
   		m_tileHitMask[i].start = (sint16)(m_tileHitMask[i].d_start * m_scale);
		m_tileHitMask[i].end   = (sint16)(m_tileHitMask[i].d_end * m_scale);
	}
}

void TiledMap::ZoomUpdate(sint32 viewZoomLevel)
{
	Assert(viewZoomLevel >= 0 && viewZoomLevel < m_numViewZooms);
	if (viewZoomLevel < 0 || viewZoomLevel >= m_numViewZooms) return;

	sint32 mapViewCenterX = (m_mapViewRect.left + m_mapViewRect.right) / 2;
	sint32 mapViewCenterY = (m_mapViewRect.top + m_mapViewRect.bottom) / 2;
	sint32 mapViewCenterXWrap = 0, mapViewCenterYWrap = 0;
	maputils_WrapPoint(mapViewCenterX, mapViewCenterY,
		&mapViewCenterXWrap, &mapViewCenterYWrap);

	sint32 mapViewCenterXTile = maputils_TileX2MapX(mapViewCenterXWrap, mapViewCenterYWrap);

	ViewZoom const & zoom = m_viewZoom[viewZoomLevel];
	m_viewZoomLevel = viewZoomLevel;

	// Text remembered for the window is in the old level's map pixels.
	m_postTexts.clear();

	if (zoom.displayFactor != m_displayFactor || zoom.artScale != g_tileArtScale)
	{
		// The map surfaces are sized in map pixels, which depend on both.
		m_displayFactor = zoom.displayFactor;
		if (zoom.artScale != g_tileArtScale)
		{
			SetArtScale(zoom.artScale);
		}
		AllocateMapSurfaces();
	}

	SetZoomLevel(zoom.renderLevel);

	// A pending smooth scroll offset is in the old level's columns: drop it
	// (the view is centred again below anyway).
	m_panX = 0;
	m_panY = 0;
	PlaceBackground();

	CalculateMetrics();

	g_radarMap->CenterMap(MapPoint(mapViewCenterXTile, mapViewCenterYWrap));

	Refresh();

	InvalidateMap();

	ZoomHitMask();
}
