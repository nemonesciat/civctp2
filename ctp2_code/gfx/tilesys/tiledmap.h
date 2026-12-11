//----------------------------------------------------------------------------
//
// Project      : Call To Power 2
// File type    : C++ header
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
// - Debug version when set.
//
// _SMALL_MAPPOINTS
// - Use 2D world when set, add 3rd dimension (CTP1 space layer) when not set.
//
// __SPRITETEST__
// - ?
//
//----------------------------------------------------------------------------
//
// Modifications from the original Activision code:
//
// - pragma commented out
// - unused function commmented out
// - Repaired funny combination of protected data with non-virtual destructor.
//
//----------------------------------------------------------------------------

#ifdef HAVE_PRAGMA_ONCE
#pragma once
#endif

#ifndef TILEDMAP_H__
#define TILEDMAP_H__

//----------------------------------------------------------------------------
// Library dependencies
//----------------------------------------------------------------------------

// BOOL, MBCHAR, RECT, etc.

//----------------------------------------------------------------------------
// Export overview
//----------------------------------------------------------------------------

class   TiledMap;
struct  TILEHITMASK;

#define k_BORDER_SOLID              0
#define k_BORDER_DASHED             1
#define k_BORDER_SMOOTH             2

#define k_FOW_COLOR                 0x0000
#define k_FOW_BLEND_VALUE           16

#define k_MEDIUM_KEY                0x4208

#define k_OVERLAY_FLAG_NORMAL       0x00000000
#define k_OVERLAY_FLAG_SHADOWSONLY  0x00000001
#define k_OVERLAY_FLAG_NOSHADOWS    0x00000002

// Render zoom levels: the scales the drawing code can draw the terrain and
// sprite art at, from 0.5 (48-pixel tiles) to 1.0 (96-pixel tiles, the art's
// own size). The drawing code only shrinks art; k_ZOOM_LARGEST is its
// unscaled fast path. These are not the zoom levels the player steps through:
// see the view zoom levels below.
//
// Levels k_ZOOM_EXTRA_FIRST and up are smaller still (24 to 40-pixel tiles,
// 0.25 to 0.42), after the others so that the levels above keep their
// numbers (k_ZOOM_SMALLEST is the half-size level sprites keep frames for);
// only the Android build offers them as view levels, so far: with a larger
// interface (InterfacePercent) the map could not zoom out far enough.
#define k_MAX_ZOOM_LEVELS           10
#define k_ZOOM_NORMAL               6
#define k_ZOOM_SMALLEST             0
#define k_ZOOM_LARGEST              6
#define k_ZOOM_EXTRA_FIRST          7

// View zoom levels (what the zoom buttons, keys and mouse wheel step through):
// a render zoom level plus a map display factor, see TiledMap::MapToLogical.
#define k_MAX_VIEW_ZOOM_LEVELS      16

// Room for smooth scrolling (TiledMap::PanView): the background window and
// the map's surfaces are this much larger than they used to be, to the right
// and below, so that the window can be moved up to one tile column left and
// one half row up and still cover the screen. In logical pixels for the
// window and map pixels for the surfaces (equal at UIScale 1 and display
// factor 1, where the window's surface is the mix). A column is at most 192
// logical pixels (96 map pixels at D/S = 2), a half row at most 48.
#define k_MAP_PAN_MARGIN_WIDTH      192
#define k_MAP_PAN_MARGIN_HEIGHT     72

extern TiledMap *   g_tiledMap;

//----------------------------------------------------------------------------
// Project dependencies
//----------------------------------------------------------------------------

#include <string>
#include <vector>

#ifndef __SPRITETEST__
#include "aui.h"
#include "aui_mouse.h"
#else
#include "mouse.h"
#endif
#include "colorset.h"
#include "controlpanelwindow.h" // g_controlPanel
#include "MapPoint.h"           // MapPoint
#include "pixelutils.h"         // Pixel types
#include "SelItem.h"
#include "tileset.h"            // TileSet
#include "tileutils.h"
#include "Vision.h"
#include "World.h"

class Army;
class aui_BitmapFont;
class MapLabelCanvas;
class aui_DirtyList;
class aui_Surface;
class aui_Window;
class BaseTile;
class CellUnitList;
class CivArchive;
class CityData;
class EffectActor;
class GoodActor;
class Path;
class TerrainImprovementRecord;
class TileInfo;
class Unit;
class UnitActor;

//----------------------------------------------------------------------------
// Declarations
//----------------------------------------------------------------------------

//----------------------------------------------------------------------------
// Class declarations
//----------------------------------------------------------------------------

struct TILEHITMASK
{
	uint16      start;
	uint16      end;
	double      d_start;
	double      d_end;
};

class TiledMap
{
public:
	TiledMap(MapPoint &size);
	virtual ~TiledMap();

	void			AllocateTileInfoStorage(MapPoint *size);
	void			DisposeTileInfoStorage(void);
	TileInfo		*GetTileInfoStoragePtr(MapPoint &pos);
	sint32			Initialize(RECT *rect);

	void			InitGrid(sint32 maxPixelsPerGridRectX,sint32 maxPixelsPerGridRectY);
	void			DeleteGrid(void);
	void			CheckRectAgainstGrid(RECT &rect, aui_DirtyList *list);
	void			ClearGrid(void);

	void			AddDirty(sint32 left, sint32 top, sint32 width, sint32 height, aui_DirtyList *list);
	void			AddDirtyRect(const RECT & rect, aui_DirtyList *a_List);
	void			AddDirtyTile(MapPoint &pos, aui_DirtyList *list);

	void			AddDirtyToMap(sint32 left, sint32 top, sint32 width, sint32 height);
	void			AddDirtyRectToMap(RECT &rect);
	void			AddDirtyTileToMap(MapPoint &pos);

	void			AddDirtyToMix(sint32 left, sint32 top, sint32 width, sint32 height);
	void			AddDirtyRectToMix(const RECT & rect);
	void			AddDirtyTileToMix(MapPoint &pos);

	void			ClearMixDirtyRects(void);
	void			CopyMixDirtyRects(aui_DirtyList *dest);
	void			InvalidateMap(void);
	void			ValidateMap(void);
	void			InvalidateMix(void);
	void			ValidateMix(void);
	void			RestoreMixFromMap(aui_Surface *destSurf);
	void			UpdateMixFromMap(aui_Surface *mixSurf);
	void			OffsetMixDirtyRects(sint32 deltaX, sint32 deltaY);

	void			LoadTileset(void);

	sint16			TryRiver(BOOL c, BOOL n, BOOL ne, BOOL e, BOOL se, BOOL s, BOOL sw, BOOL w, BOOL nw, BOOL cwater);
	bool			TryTransforms(MapPoint &pos, uint16 c, uint16 n, uint16 ne, uint16 e, uint16 se, uint16 s,
									uint16 sw, uint16 w, uint16 nw, uint16 *newIndex);
	void			TryMegaTiles(MapPoint &pos, BOOL regenTilenum);
	void			PostProcessTile(MapPoint &pos, TileInfo *theTileInfo,
									BOOL regenTilenum = TRUE);
	void			PostProcessMap(BOOL regenTilenums = TRUE);

	void			BreakMegaTile(MapPoint &pos);
	void			TileChanged(MapPoint &pos);

	void			ReloadGoodActors(void);

	void			GenerateHitMask(void);
	void			DrawHitMask(aui_Surface *surf, const MapPoint &pos);
	void			DrawColoredHitMask(aui_Surface *surf, const MapPoint &pos, COLOR color);
	void			DrawColoredHitMaskEdge(aui_Surface *surf, const MapPoint &pos, Pixel16 color, WORLD_DIRECTION d);
	void			DrawHitMask(aui_Surface *surf, const MapPoint &pos, RECT *mapViewRect, RECT *destRect);
	void			SetHiliteMouseTile(MapPoint &pos);
	void			DrawHiliteMouseTile(aui_Surface *destSurf);

	void			SetTerrainOverlay(TerrainImprovementRecord *rec,MapPoint &pos,Pixel16 color);
	void			DrawTerrainOverlay(aui_Surface *destSurf);

	sint32			RecalculateViewRect(RECT &myRect);
	sint32			CalculateMetrics(void);
	void			DrawBorderIcon(aui_Surface *surf, const MapPoint &pos);  //test

	void            GetMapMetrics(sint32 *width,sint32 *height) const
	{
		*width = g_theWorld->GetWidth();
		*height = g_theWorld->GetHeight();
	}

	sint32          GetMapWidth() const
	{
		return g_theWorld->GetWidth();
	}
	sint32          GetMapHeight() const
	{
		return g_theWorld->GetHeight();
	}

	sint32			CalculateWrap(aui_Surface *surface, sint32 i, sint32 j);
	sint32			CalculateWrapClipped(aui_Surface *surface, sint32 i, sint32 j);
	sint32			CalculateHatWrap(aui_Surface *surface, sint32 i, sint32 j);

	sint32			DrawImprovements(aui_Surface *surface, sint32 i, sint32 j, bool clip=false);

	void			RepaintTiles(const RECT & repaintRect);
	void			RepaintTilesClipped(const RECT & repaintRect);

	void			RepaintImprovements(const RECT & repaintRect, bool clip=false);
	void			RepaintCellText(const RECT & repaintRect);
	void			RepaintHats(const RECT & repaintRect, bool clip=false);
	void			RepaintBorders(const RECT & repaintRect, bool clip=false);
	void			RepaintEdgeX(const RECT & repaintRect);
	void			RepaintEdgeY(const RECT & repaintRect);
	sint32			Refresh(void);

	sint32			DrawCityRadius(const MapPoint &cpos, COLOR color,sint32 size=1);
	sint32			DrawCityRadius1(const MapPoint &cpos, COLOR color);
	sint32			PaintColoredTile(sint32 x, sint32 y, COLOR color);

	void			ProcessLayerSprites(const RECT & processRect, sint32 layer);
	void			PaintGoodActor(GoodActor *actor, bool fog = false);

	void			ProcessUnit(Unit unit);
	void			ProcessUnit(CellUnitList *list);

	void			ColorMagnitudeToRGB(uint8 col, sint32 *r, sint32 *g, sint32 *b);
	void			DrawSomeText
    (
        bool            mixingPort,
        MBCHAR const *  text,
        sint32          tx,
        sint32          ty,
        COLORREF        bgColorRef,
        COLORREF        fgColorRef
    );

	void            DrawChatText();
	void            AddChatDirtyRectToMap();

	// Map labels at the interface's size, see MapLabelCanvas. When the map
	// is enlarged (display factor above 1) the labels are not drawn into the
	// map but onto the background window after the enlargement, in
	// PresentMix, so they are crisp at the real resolution.
	bool            LabelsAfterPresent() const { return m_displayFactor > 1; }
	void            DrawCityLabels(MapLabelCanvas & canvas);
	RECT            DrawSomeTextOn(MapLabelCanvas & canvas, MBCHAR const * text, sint32 tx, sint32 ty,
	                               COLORREF bgColorRef, COLORREF fgColorRef);
	sint32          DrawChatLines(MapLabelCanvas & canvas, RECT & chatRect);
	// A line of text in the middle of the map's top for a while (the turn
	// that begins, all units moved), drawn with the chat (DrawChatLines).
	void            ShowBanner(MBCHAR const * text, uint32 milliseconds);
	// Draws the banner; returns the label pixels drawn on (empty: none).
	RECT            DrawBanner(MapLabelCanvas & canvas);
	void            AddLabelDirty(MapLabelCanvas & canvas, const RECT & rect);
	void            DrawLabelsOnWindow(aui_Surface * windowSurface, aui_DirtyList * windowDirty,
	                                   sint32 width, sint32 height);

#ifdef _DEBUG
	void            DrawRectMetrics();
	void            ClearRectMetrics();
	void            IncRectMetric();
	void            RectMetricNewLoop();

	float           num_loops;
	float           num_rects;

#endif

	void			PaintArmyActors(MapPoint &pos);

	void			PaintUnitActor(UnitActor *actor, bool fog = false);

	sint32			RepaintLayerSprites(const RECT & paintRect, sint32 layer);
	sint32			RepaintSprites(aui_Surface *surf, const RECT & paintRect, bool scrolling);

	sint32			OffsetLayerSprites(const RECT & paintRect, sint32 deltaX, sint32 deltaY, sint32 layer);
	sint32			OffsetSprites(const RECT & paintRect, sint32 deltaX, sint32 deltaY);

	void			DrawStartingLocations(aui_Surface *surf, sint32 layer);

	bool			IsScrolling() const { return m_isScrolling;};
	void			SetScrolling(bool scroll){ m_isScrolling=scroll;};
	void			ScrollPixels(sint32 deltaX, sint32 deltaY, aui_Surface *surf);
	bool			ScrollMap(sint32 deltaX, sint32 deltaY);
	// Smooth scrolling: moves the view by logical pixels (positive: the
	// view moves right or down, the map left or up). What is less than a
	// tile column or half row is shown by moving the background window
	// (m_panX/Y); each whole column or half row is a ScrollMap step.
	// Returns whether anything moved.
	bool			PanView(sint32 deltaX, sint32 deltaY);
	// Back to no pending offset (zoom, centring). Moves the window only:
	// the caller redraws the map.
	void			ResetPan();
	// A glide: the view moves to centre pos over a short time instead of
	// jumping (PanView, stepped by StepGlide from the scroll loop). False:
	// too far for a glide (more than two views), or no map: centre at once.
	bool			GlideTo(const MapPoint & pos);
	// One step of a glide; true while one runs (the caller keeps drawing).
	bool			StepGlide();
	void			CancelGlide() { m_gliding = false; }
	bool			IsGliding() const { return m_gliding; }
	sint32			GetPanX() const { return m_panX; }
	sint32			GetPanY() const { return m_panY; }
	// Whether ScrollMap ran since the last call: the map surface then needs
	// the Refresh that ends scrolling; a pan within a tile does not.
	bool			TakeMapScrolled()
					{
						bool const scrolled = m_mapScrolled;
						m_mapScrolled = false;
						return scrolled;
					}
	bool			ScrollMapSmooth(sint32 deltaX, sint32 deltaY);
	bool			SmoothScrollAligned() const;
	void			GetSmoothScrollOffsets(sint32 &xoff,sint32 &yoff) const
					{
						xoff = m_smoothOffsetX;
						yoff = m_smoothOffsetY;
					};
	void			SetSmoothScrollOffsets(sint32 xoff,sint32 yoff)
					{
						m_smoothOffsetX = xoff;
						m_smoothOffsetY = yoff;
					};




	sint32			RedrawHat(aui_Surface *surface, sint32 i, sint32 j,bool clip=false);
	sint32          RedrawBorders(aui_Surface *surface, sint32 i, sint32 j, bool clip = false);
	void			RedrawTile(const MapPoint *point);
	void			RedrawTileClipped(const MapPoint *point);
	void			BlackTile(aui_Surface *surface, const MapPoint *point);

	bool			DrawImprovementsLayer(aui_Surface *surface, MapPoint &pos, sint32 x, sint32 y,bool clip=false);
	void			DrawPartiallyConstructedImprovement(aui_Surface *surface, uint32 env,
													sint32 type, sint32 x, sint32 y,
													uint16 index, bool fog, sint32 percentComplete);
													//Added by Martin Gühmann sint32 percentComplete by Martin Gühmann

	void            DrawAnImprovement(aui_Surface *surface, Pixel16 *data, sint32 x, sint32 y,bool fog,bool clip=false);

	void	DrawTransitionTileClipped(aui_Surface *surface, MapPoint &pos, sint32 x, sint32 y);
	sint32	DrawOverlayClipped(aui_Surface *surface, Pixel16 *data, sint32 x, sint32 y,sint32 flags = k_OVERLAY_FLAG_NORMAL);
	sint32	DrawBlendedTileClipped(aui_Surface *surface, const MapPoint &pos,sint32 x, sint32 y, Pixel16 color, sint32 blend);
	sint32	DrawBlendedOverlayClipped(aui_Surface *surface, Pixel16 *data, sint32 x, sint32 y,Pixel16 color, sint32 blend, sint32 flags = k_OVERLAY_FLAG_NORMAL);
	sint32	DrawDitheredTileClipped(aui_Surface *surface, sint32 x, sint32 y, Pixel16 color);
	sint32	DrawDitheredOverlayClipped(aui_Surface *surface, Pixel16 *data, sint32 x, sint32 y, Pixel16 color);

	sint32			DrawOverlay(aui_Surface *surface, Pixel16 *data, sint32 x, sint32 y,
									sint32 flags = k_OVERLAY_FLAG_NORMAL);
	sint32			DrawOverlayIntoSurface(aui_Surface *surface, Pixel16 *data, sint32 x, sint32 y);
	sint32			DrawColorBlendedOverlay(aui_Surface *surface, Pixel16 *data, sint32 x, sint32 y,
												Pixel16 color);
	void			DrawColorBlendedOverlayScaled(aui_Surface *surface, Pixel16 *data, sint32 x, sint32 y,
													sint32 destWidth, sint32 destHeight, Pixel16 color);
	sint32			DrawColorBlendedOverlay(aui_Surface *surface, Pixel16 *data, sint32 x, sint32 y, Pixel16 color, sint32 blendValue);
	void			DrawColorBlendedOverlayScaled(aui_Surface *surface, Pixel16 *data, sint32 x, sint32 y,
								 sint32 destWidth, sint32 destHeight, Pixel16 color, sint32 blendValue);
	sint32			DrawColorizedOverlay(Pixel16 *data, aui_Surface *surf, sint32 x, sint32 y, Pixel16 color=0x0000);
	sint32			DrawColorizedOverlayIntoMix(Pixel16 *data, sint32 x, sint32 y, Pixel16 color=0x0000);
	sint32			DrawColorizedOverlayIntoSurface(Pixel16 *data, aui_Surface *surf, sint32 x, sint32 y, Pixel16 color);
	sint32			DrawDitheredOverlay(aui_Surface *surface, Pixel16 *data, sint32 x, sint32 y, Pixel16 color);
	void			DrawDitheredOverlayScaled(aui_Surface *surface, Pixel16 *data, sint32 x, sint32 y, sint32 destWidth, sint32 destHeight, Pixel16 color);
	sint32			DrawBlendedOverlay(aui_Surface *surface, Pixel16 *data, sint32 x, sint32 y,
										Pixel16 color, sint32 blend, sint32 flags = k_OVERLAY_FLAG_NORMAL);
	void			DrawBlendedOverlayScaled(aui_Surface *surface, Pixel16 *data, sint32 x, sint32 y, sint32 destWidth, sint32 destHeight,
												Pixel16 color, sint32 blend, sint32 flags = k_OVERLAY_FLAG_NORMAL);
	void			DrawScaledOverlay(aui_Surface *surface, Pixel16 *data, sint32 x, sint32 y,
											sint32 destWidth, sint32 destHeight,
											sint32 flags = k_OVERLAY_FLAG_NORMAL);
	void			DrawScaledOverlayIntoMix(Pixel16 *data, sint32 x, sint32 y, sint32 destWidth, sint32 destHeight);

	sint32			DrawBlendedOverlayIntoMix(Pixel16 *data, sint32 x, sint32 y, Pixel16 color, sint32 blend);
	void			DrawBlendedOverlayScaledIntoMix(Pixel16 *data, sint32 x, sint32 y, sint32 destWidth, sint32 destHeight, Pixel16 color, sint32 blend);

	sint32			DrawDitheredOverlayIntoMix(Pixel16 *data, sint32 x, sint32 y, BOOL fogged);
	void			DrawDitheredOverlayScaledIntoMix(Pixel16 *data, sint32 x, sint32 y,
												sint32 destWidth, sint32 destHeight,
												BOOL fogged);

	sint32			DrawBlackTile(aui_Surface *surface, sint32 x, sint32 y);
	sint32			QuickBlackBackGround(aui_Surface *surface);
	sint32			DrawDitheredTile(aui_Surface *surface, sint32 x, sint32 y, Pixel16 color);
	void			DrawDitheredTileScaled(aui_Surface *surface, const MapPoint &pos, sint32 x, sint32 y, sint32 destWidth, sint32 destHeight,Pixel16 color);

	sint32			DrawBlendedTile(aui_Surface *surface, const MapPoint &pos,sint32 x, sint32 y, Pixel16 color, sint32 blend);
	void			DrawBlendedTileScaled(aui_Surface *surface, const MapPoint &pos, sint32 x, sint32 y, sint32 destWidth, sint32 destHeight,Pixel16 color,sint32 blend);

	sint32			DrawTileBorder(aui_Surface *surface, sint32 x, sint32 y, Pixel16 color);
	void			DrawTileBorderScaled(aui_Surface *surface, const MapPoint &pos, sint32 x, sint32 y, sint32 destWidth, sint32 destHeight,Pixel16 color);
	// Darkens what is already drawn in a tile's diamond by percent (0..100),
	// at the current zoom, on the surface locked with LockThisSurface.
	void			DarkenTileScaled(sint32 x, sint32 y, sint32 destWidth, sint32 destHeight, sint32 percent);

	Pixel16			average(Pixel16 pixel1, Pixel16 pixel2, Pixel16 pixel3, Pixel16 pixel4);

	void			DrawBlackScaledLow(aui_Surface *surface, const MapPoint &pos, sint32 x, sint32 y, sint32 destWidth, sint32 destHeight);

	void			ProcessRun(Pixel16 **rowData1, Pixel16 **rowData2, Pixel16 *pix1, Pixel16 *pix2,
							sint32 pos, Pixel16 destPixel, short transparency, Pixel16 outlineColor,
							sint32 flags = k_OVERLAY_FLAG_NORMAL);
	sint32			ReadTag(sint32 *mode, Pixel16 **rowData, sint32 *alpha);

	void		Blt(aui_Surface *surf);

#if defined(_SMALL_MAPPOINTS)
	bool		TileIsVisible(sint32 mapX, sint32 mapY);
#else
	bool        TileIsVisible(sint32 mapX, sint32 mapY, sint32 mapZ = 0);
#endif
	bool		TileIsCompletelyVisible(sint32 mapX, sint32 mapY, RECT *viewRect = NULL);

	double		GetScale(void) { return m_scale; }
	void		SetScale(double s) { m_scale = s; }

	TileInfo   *GetTileInfo(const MapPoint &pos);
	const RECT & GetMapViewRect(void) { return m_mapViewRect; }

	// The tileset the map draws from: the HD tileset at the zoom levels that
	// use it (g_tileArtScale 2), else the game's. Map icons in it are at its
	// scale, for drawing into the map; interface code (labels, icons in
	// windows) uses GetBaseTileSet.
	TileSet		*GetTileSet(void) { return m_tileSet; }
	TileSet		*GetBaseTileSet(void) { return m_baseTileSet ? m_baseTileSet : m_tileSet; }
	bool		HasHDTileSet(void) const { return m_hdTileSet != NULL; }

	// The scale of sprites (units, cities, goods, effects) and other art of
	// the original size drawn into the map: map pixels per art pixel. The
	// render zoom's scale (GetScale) times the tileset's art scale: 1.0 to 2.0
	// when the map draws from the HD tileset.
	double		GetSpriteScale(void) const { return m_scale * g_tileArtScale; }

	// Switches the map to the tileset at artScale (1: the game's, 2: HD, if
	// loaded): the tile constants (g_tileArtScale), the render zoom levels'
	// tile sizes and the hit mask follow. See doc/HIGHRES.md, HD terrain.
	void		SetArtScale(sint32 artScale);

	// Draws with the game's own tileset at its original size while it
	// exists, whatever the map draws from: for the city work map, the
	// resource map and tile controls, which draw tiles into their own
	// surfaces.
	class OriginalTileArt
	{
	public:
		OriginalTileArt();
		~OriginalTileArt();
	private:
		sint32 m_previous;
	};

	void		DrawLabel(aui_Surface *surface, sint32 color, sint32 x, sint32 y);

	void        SlowDrawText(aui_Surface *surface, char *buf, sint32 color, sint32 x, sint32 y);
	void        DrawNumber(aui_Surface *surface, sint32 num, sint32 color,
	                sint32 x, sint32 y);

	void		HandleCheat(MapPoint &pos);

	bool		PointInMask(POINT hitPt) const;
	bool		MousePointToTilePos(POINT point, MapPoint &tilePos) const;
	void		AdjustForOverlappingSprite(POINT point, MapPoint &pos);

	void		MouseDrag(aui_MouseEvent *data);
	void		Click(aui_MouseEvent *data, bool doubleClick);
	void		Drop(aui_MouseEvent *data);
	void		Idle(void);

	bool		GetMousePos(POINT &pos) const;
	bool		GetMouseTilePos(MapPoint &pt) const;

	// Box selection of armies: Shift + left drag on the map (Background).
	// The points are the mouse in logical pixels relative to the background
	// window, as in Click. The box is drawn into the mix while dragging
	// (DrawSelectionBox); at the end the visible player's armies whose tile
	// centre lies in it go to SelectedItem::SelectArmies. A box no larger
	// than a few pixels (a Shift click) takes the armies on that tile.
	bool		CanBoxSelect() const;
	void		BeginBoxSelect(POINT logicalPoint);
	void		EndBoxSelect(POINT logicalPoint);
	void		EndBoxSelectAtMouse();
	void		CancelBoxSelect();
	bool		IsBoxSelecting() const { return m_boxSelecting; }
	void		DrawSelectionBox(aui_Surface *surface);

	void		DrawTransitionTile(aui_Surface *surface, const MapPoint &pos, sint32 x, sint32 y);
	void		DrawTransitionTileScaled(aui_Surface *surface, const MapPoint &pos, sint32 x, sint32 y, sint32 destWidth, sint32 destHeight);

	void		DrawWater(void);

	bool        CanDrawSpecialMove(SELECT_TYPE sType, Army &sel_army, const MapPoint &dest_pos);
	void		DrawLegalMove(aui_Surface *pSurface);
	void		DrawUnfinishedMove(aui_Surface *surface);

	void		DrawPath(Path *path);

	void		DrawARoadPiece(aui_Surface *surface,
				               Pixel16     *data,
				               sint32       x,
				               sint32       y,
				               bool         fog,
				               sint32       flags = k_OVERLAY_FLAG_NORMAL
				              );

	void		DrawRoads(aui_Surface    *surface,
				          const MapPoint &pos,
				          sint32          x,
				          sint32          y,
				          uint16          roadOffset,
				          bool            fog,
				          sint32          flags = k_OVERLAY_FLAG_NORMAL
				         );

	void		DrawCityNames(aui_Surface *surf, sint32 layer);

	void		NextPlayer(void);
	void		CopyVision();
	const Vision		*GetLocalVision(void) const { return m_localVision; }
	void		AddVisible(MapPoint& pos, double& radius) { m_localVision->AddVisible(pos, radius); };
	void		RemoveVisible(MapPoint& pos, double& radius) { m_localVision->RemoveVisible(pos, radius); };

	aui_Surface *GetSurface(void) { return m_surface; }

	TILEHITMASK	*GetTileHitMask( void ) { return m_tileHitMask; }
	void		GetMapBounds( RECT &rect ) { rect = m_mapBounds; }

	void		RetargetTileSurface(aui_Surface *surface);

	void		LockSurface(void);
	void		LockThisSurface(aui_Surface *surface);
	void		UnlockSurface(void);
	BOOL		IsLocked(void) const { return m_surfIsLocked; }

	void		DrawHilite( BOOL drawHilite ) { m_drawHilite = drawHilite; }

	bool        ReadyToDraw() const;

	aui_BitmapFont		*GetFont(void) { return m_font; }
	MBCHAR				*GetFortifyString(void) { return m_fortifyString; }

	sint32 GetVisibleCellOwner  (const MapPoint &pos) const;
	uint32 GetVisibleCityOwner  (const MapPoint &pos) const;
	uint32 GetVisibleTerrainType(const MapPoint &pos) const;
	bool   HasVisibleCity       (const MapPoint &pos) const;

	// Sets the render zoom level only (the scale of the art, see k_ZOOM_*).
	// The city and resource maps use it to draw at a fixed scale for a
	// moment; the view zoom (ZoomIn, ZoomOut) is left alone.
	void SetZoomLevel(sint32 level);

	void SetZoomCallback(void (*callback)()) { m_zoomCallback = callback; }

	bool CanZoomIn() const;
	bool ZoomIn();
	bool CanZoomOut() const;
	bool ZoomOut();

	sint32 GetZoomLevel() const { return m_zoomLevel; }
	sint32 GetZoomTilePixelWidth() const { return m_zoomTilePixelWidth[m_zoomLevel];}
	sint32 GetZoomTilePixelHeight() const { return m_zoomTilePixelHeight[m_zoomLevel];}
	sint32 GetZoomTileGridHeight() const { return m_zoomTileGridHeight[m_zoomLevel]; }
	sint32 GetZoomTileHeadroom() const { return m_zoomTileHeadroom[m_zoomLevel]; }
	double GetZoomScale(sint32 level) const { return m_zoomTileScale[level]; }

	// The map at a display factor
	//
	// The map draws into its own surfaces (map surface and mix surface) in
	// "map pixels": the art at one of the render zoom levels (scale 0.5 to
	// 1.0), which is all the drawing code supports. On its way into the
	// background window the mix is enlarged by the display factor D (1, 2 or
	// 4): one map pixel covers D real screen pixels. With the interface scale
	// S (UIScale) one logical interface pixel is S real pixels, so
	//     map pixels = logical pixels * S / D.
	// A view zoom level is a render level plus D: the closest levels draw 72-
	// or 96-pixel tiles enlarged by 2 (or 4), and at UIScale 2 the zoomed out
	// levels draw at the real resolution (D = 1).
	//
	// Everything inside the map (tile positions, sprites, dirty rectangles,
	// g_backgroundViewport, the surfaces) is in map pixels. Conversions to
	// logical pixels happen at the edge: PresentMix (mix to window),
	// PlaceBackground (the window's position), mouse positions (GetMousePos,
	// Click, Drop) and MapToLogical for interface code that puts a window
	// next to a tile.
	sint32 GetDisplayFactor() const { return m_displayFactor; }
	sint32 GetViewZoomLevel() const { return m_viewZoomLevel; }
	// Map pixels <-> logical interface pixels, both relative to the
	// background window's origin.
	sint32 MapToLogical(sint32 v) const { return v * m_displayFactor / m_uiScale; }
	sint32 LogicalToMap(sint32 v) const { return v * m_uiScale / m_displayFactor; }

	// The surface sprites and overlays are mixed into, in map pixels: the
	// background window's own surface when nothing needs enlarging (UIScale 1
	// at display factor 1, as the game always did), else a surface of its own.
	aui_Surface *GetMixSurface() const;
	// Hands the mix's dirty rectangles to the window (the background window),
	// first enlarging those parts of the mix into the window's surface when
	// they are different surfaces. Takes the place of
	// CopyMixDirtyRects(window->GetDirtyList()).
	void PresentMix(aui_Window *window);

	void UpdateAndClipMapViewRect(const RECT & rect);

protected:
    struct GridRect
    {
	    RECT		rect;
	    BOOL		dirty;
    };

	RECT   EnsureRectOverlapMap(const RECT & rect) const;
	void   CalculateZoomViewRectangle(sint32 zoomLevel, RECT &rectangle) const;
	sint32 GetZoomDisplayWidth() const;
	sint32 GetZoomDisplayHeight() const;

	void ZoomHitMask();

	void     ZoomUpdate(sint32 viewZoomLevel);

	struct ViewZoom
	{
		sint32  renderLevel;    // k_ZOOM_SMALLEST .. k_ZOOM_LARGEST
		sint32  displayFactor;  // real pixels per map pixel
		sint32  artScale;       // 2: drawn from the HD tileset, see SetArtScale
	};
	void     BuildViewZoomTable();
	void     ApplyViewZoom();     // m_viewZoomLevel's display factor, art scale and render level
	void     CalculateViewRectangle(sint32 renderLevel, sint32 width, sint32 height, RECT &rectangle) const;
	sint32   MapSurfaceWidth(sint32 displayFactor) const;
	sint32   MapSurfaceHeight(sint32 displayFactor) const;
	sint32   ScreenMapWidth(sint32 displayFactor) const;
	sint32   ScreenMapHeight(sint32 displayFactor) const;
	AUI_ERRCODE AllocateMapSurfaces();
	void     PlaceBackground();
	void     ScrollMapSteps(sint32 columns, sint32 rows);
	COLORREF GetCityNameColorRef(bool fog, bool isRioting, bool drawQueueEmpty);
	RECT     DrawCityName(MapLabelCanvas & canvas, const MBCHAR * const name, const POINT & position, COLORREF colorRef,
				uint8 alpha);
	RECT     DrawCityIsCapitol(MapLabelCanvas & canvas, const POINT & position, Pixel16 color, uint8 alpha);
	RECT     DrawCitySleepingUnits(MapLabelCanvas & canvas, const POINT & position, Pixel16 color, uint8 alpha);
	RECT     DrawCityIsWatchful(MapLabelCanvas & canvas, const POINT & position, Pixel16 color, uint8 alpha);
	RECT     DrawCityPopulation(MapLabelCanvas & canvas, sint32 population, const RECT & rect, Pixel16 color, uint8 alpha);
	RECT     DrawCityUnitCount(MapLabelCanvas & canvas, sint32 units, const RECT & rect, Pixel16 color, uint8 alpha);
	RECT     DrawCityNextPopulation(MapLabelCanvas & canvas, sint32 nextPopulation, const RECT & rect, Pixel16 color,
				uint8 alpha);
	RECT     DrawCityProductionIcon(MapLabelCanvas & canvas, sint32 population, const POINT & position, Pixel16 color,
				uint8 alpha);
	RECT     DrawCityBuildItemName(MapLabelCanvas & canvas, const MBCHAR * const name, const POINT & position,
				COLORREF colorRef, uint8 alpha);
	RECT     DrawCityBuildItemTime(MapLabelCanvas & canvas, sint32 nextPopulation, const RECT & rect, Pixel16 color,
				uint8 alpha);
	RECT     DrawCityIcons(MapLabelCanvas & canvas, sint32 owner, bool fog, const RECT & outerCityRect, bool isBioInfected,
				bool isNanoInfected, bool isConverted, bool isFranchised, bool isInjoined, bool wasHappinessAttacked,
				sint32 bioInfectedOnwer, sint32 nanoInfectedOwner, sint32 convertedOwner, sint32 convertedLoss,
				sint32 franchiseOwner, sint32 franchiseLoss, sint32 injoinedOwner, sint32 happinessAttackOwner,
				bool hasAirport, bool isPollutionRisk, uint8 alpha);
	RECT     DrawCityEnslaved(MapLabelCanvas & canvas, const RECT & outerCityRect, sint32 owner, uint32 slaveBits,
				uint8 alpha);
	//EMOD to add Civ4 Style Icons
	RECT     DrawCityReligionIcons(MapLabelCanvas & canvas, const MapPoint & pos, sint32 owner, const RECT & rect,
				bool hasReligionIcon, uint8 alpha);
	RECT     DrawCitySpecialIcons (MapLabelCanvas & canvas, const MapPoint & pos, sint32 owner, const RECT & rect,
				bool hasSpecialIcon, uint8 alpha);

	void     DrawClippedColorizedOverlay(Pixel16 * data, aui_Surface & surface, sint32 x, sint32 y, Pixel16 color,
				uint8 alpha);
	// A map icon in a label: DrawClippedColorizedOverlay at the label scale.
	void     DrawLabelIcon(MapLabelCanvas & canvas, Pixel16 * data, const POINT & dimensions, sint32 x, sint32 y,
				Pixel16 color, uint8 alpha);

	void     DrawNationalBorders(aui_Surface & surf, const MapPoint & pos);
	void     DrawColoredBorderEdge(aui_Surface & surf, const MapPoint & pos, Pixel16 color, uint32 borders,
				sint32 dashMode, sint32 indent);

	sint32	m_zoomLevel;
	sint32	m_zoomTilePixelWidth[k_MAX_ZOOM_LEVELS];
	sint32	m_zoomTilePixelHeight[k_MAX_ZOOM_LEVELS];
	sint32	m_zoomTileGridHeight[k_MAX_ZOOM_LEVELS];
	sint32	m_zoomTileHeadroom[k_MAX_ZOOM_LEVELS];
	double	m_zoomTileScale[k_MAX_ZOOM_LEVELS];
	void	(*m_zoomCallback)();

	ViewZoom        m_viewZoom[k_MAX_VIEW_ZOOM_LEVELS];
	sint32          m_numViewZooms;
	sint32          m_viewZoomLevel;
	sint32          m_displayFactor;     // D
	sint32          m_uiScale;           // S: real pixels per logical pixel of the background window
	sint32          m_viewLogicalWidth;  // screen area the map covers, logical pixels
	sint32          m_viewLogicalHeight;
	aui_Surface *   m_mixSurface;        // own mix surface; NULL when the window's surface is the mix
	aui_DirtyList * m_presentList;

	bool				 m_isScrolling;

	aui_Surface		*m_surface;
	aui_Surface		*m_mapSurface;

	aui_Surface		*m_lockedSurface;
	uint8			*m_surfBase;
	sint32			m_surfWidth;
	sint32			m_surfHeight;
	sint32			m_surfPitch;
	BOOL			m_surfIsLocked;

	RECT			m_displayRect;
	RECT			m_surfaceRect;

	RECT			m_mapBounds;

private:
	// m_mapViewRect is const so that it can only be updated by UpdateAndClipMapViewRect
	const RECT		m_mapViewRect;

protected:
	double			m_scale;
	sint32			m_smoothOffsetX,m_smoothOffsetY;
	sint32			m_smoothLastX,m_smoothLastY;
	// Pending smooth scroll offset in logical pixels, see PanView:
	// 0 <= m_panX < one tile column, 0 <= m_panY < one half row.
	sint32			m_panX, m_panY;
	bool			m_mapScrolled;
	// The glide in progress (GlideTo): its whole move and what is done, in
	// logical pixels, and when it began.
	bool			m_gliding;
	sint32			m_glideTotalX, m_glideTotalY;
	sint32			m_glideDoneX, m_glideDoneY;
	uint32			m_glideStart;

	bool						m_overlayActive;
	TerrainImprovementRecord	*m_overlayRec;
	MapPoint					m_overlayPos;
	Pixel16						m_overlayColor;

	TILEHITMASK		m_tileHitMask[k_TILE_GRID_HEIGHT_MAX];

	TileSet			*m_tileSet;          // the tileset drawn from: one of these two
	TileSet			*m_baseTileSet;      // the game's tileset
	TileSet			*m_hdTileSet;        // its HD version (hd2x/), or NULL

	MapPoint		m_hiliteMouseTile;
	BOOL			m_drawHilite;

	aui_DirtyList	*m_mapDirtyList;
	aui_DirtyList	*m_mixDirtyList;
	aui_DirtyList	*m_oldMixDirtyList;
	Vision			*m_localVision;
	BOOL			m_nextPlayer;

	PLAYER_INDEX    m_oldPlayer;
	aui_BitmapFont	*m_font;
	MBCHAR			m_fortifyString[4];

	sint32			m_gridWidth;
	sint32			m_gridHeight;

	float			m_one_over_gridWidth;
	float			m_one_over_gridHeight;

	GridRect		**m_gridRects;

	RECT m_chatRect;
	MBCHAR m_bannerText[256];
	uint32 m_bannerUntil;

	// Labels drawn on the background window (LabelsAfterPresent).
	struct PostText
	{
		std::string text;
		sint32      tx, ty;     // map pixels
		COLORREF    bgColorRef;
		COLORREF    fgColorRef;
	};
	std::vector<PostText> m_postTexts;        // DrawSomeText of the last frame
	bool                  m_recordPostTexts;  // collecting them (RepaintSprites)
	std::vector<RECT>     m_lastLabelRects;   // drawn on the window, map pixels

	// Box selection in progress (BeginBoxSelect): its start in logical
	// pixels relative to the background window.
	bool                  m_boxSelecting;
	POINT                 m_boxStart;

private:
	void DrawUnfinishedPath(aui_Surface & surface, const Army & army);
	void DrawUnfinishedTurnCount(aui_Surface & surface, const Army & army);

	sint32 GetMinMapLeft()   const { return m_mapBounds.left   - (m_mapViewRect.right  - m_mapViewRect.left) / 2; }
	sint32 GetMaxMapRight()  const { return m_mapBounds.right  + (m_mapViewRect.right  - m_mapViewRect.left) / 2; }
	sint32 GetMinMapTop()    const { return m_mapBounds.top    - (m_mapViewRect.bottom - m_mapViewRect.top)  / 2; }
	sint32 GetMaxMapBottom() const { return m_mapBounds.bottom + (m_mapViewRect.bottom - m_mapViewRect.top)  / 2; }
};

#endif
