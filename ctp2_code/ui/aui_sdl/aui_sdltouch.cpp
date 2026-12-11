//----------------------------------------------------------------------------
//
// Touch screen input (Android build), see aui_sdltouch.h.
//
// All of it runs on the game's main thread: finger events come through the
// main loop's event queue, and the mouse events made here go to the mouse
// code like real ones (SDL_PushEvent, SDLMouseMessageHandler).
//
//----------------------------------------------------------------------------

#include "c3.h"
#include "aui_sdltouch.h"

#include <algorithm>
#include <cmath>

#include "civapp.h"         // g_civApp
#include "tiledmap.h"       // g_tiledMap
#include "aui_ui.h"         // g_ui: the windows, for finger snapping
#include "aui_window.h"
#include "aui_button.h"
#include "aui_switch.h"
#include "aui_textfield.h"
#include "aui_dropdown.h"
#include "aui_listbox.h"
#include "background.h"     // g_background: the map's window
#include "SelItem.h"        // g_selected_item: a drag from the selected unit
#include "Army.h"
#include "World.h"          // g_theWorld: a wrapping map, for the zoom anchor

extern CivApp *     g_civApp;
extern TiledMap *   g_tiledMap;
extern sint32       g_ScreenWidth;
extern sint32       g_ScreenHeight;
extern sint32       g_modalWindow;
extern Background * g_background;
extern World *      g_theWorld;

namespace
{
	// How far a finger may wander and still tap (interface pixels), how
	// long it is held for a right click (ms), and how much two fingers must
	// pinch for a zoom step.
	float const     k_TAP_SLOP          = 14.0f;
	Uint32 const    k_LONG_PRESS_MS     = 500;
	float const     k_PINCH_MIN         = 0.25f;   // the picture's stretch limits
	float const     k_PINCH_MAX         = 4.0f;
	// Two fingers only zoom when their spread changes this much (a swipe
	// with two fingers always changes it a little), and not at all once
	// they have moved this far together first: then the touch is a pan.
	float const     k_PINCH_START       = 1.25f;
	float const     k_PAN_LOCK          = 40.0f;

	enum Mode
	{
		MODE_IDLE,      // no finger
		MODE_PENDING,   // one finger down, not yet a tap, drag or long press
		MODE_DRAG,      // one finger dragging, left button held
		MODE_PAN,       // one finger moving the map
		MODE_LONG,      // one finger held: the right click is done
		MODE_GESTURE,   // two fingers: scroll and zoom
		MODE_DONE       // a gesture ended: wait until every finger is up
	};

	struct Finger
	{
		SDL_FingerID    id;
		float           x;      // interface pixels
		float           y;
	};

	Mode        s_mode          = MODE_IDLE;
	Finger      s_fingers[2];
	int         s_count         = 0;
	float       s_startX        = 0.0f;
	float       s_startY        = 0.0f;
	Uint32      s_startTime     = 0;
	float       s_gestureX      = 0.0f;     // centroid at the last pan
	float       s_gestureY      = 0.0f;
	float       s_pinchStart    = 0.0f;     // finger distance when the pinch began
	float       s_pinchScale    = 1.0f;     // stretch of the map picture
	float       s_panX          = 0.0f;     // pan waiting for touch_TakePan
	float       s_panY          = 0.0f;
	bool        s_pinching      = false;    // the spread passed k_PINCH_START
	bool        s_panOnly       = false;    // moved k_PAN_LOCK first: no zoom
	float       s_gestureStartX = 0.0f;     // centroid when two fingers began
	float       s_gestureStartY = 0.0f;
	bool        s_heldOnMap     = false;    // held with a unit selected: no click
	float       s_lastX         = 0.0f;     // the finger at the last one-finger pan
	float       s_lastY         = 0.0f;

	void ToInterface(SDL_TouchFingerEvent const & f, float & x, float & y)
	{
		x = f.x * g_ScreenWidth;
		y = f.y * g_ScreenHeight;
	}

	void PushMotion(float x, float y, Uint32 buttons)
	{
		SDL_Event e;
		SDL_zero(e);
		e.type          = SDL_MOUSEMOTION;
		e.motion.x      = sint32(x);
		e.motion.y      = sint32(y);
		e.motion.state  = buttons;
		e.motion.timestamp = SDL_GetTicks();
		SDL_PushEvent(&e);
	}

	void PushButton(float x, float y, Uint8 button, bool down)
	{
		SDL_Event e;
		SDL_zero(e);
		e.type              = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
		e.button.button     = button;
		e.button.state      = down ? SDL_PRESSED : SDL_RELEASED;
		e.button.clicks     = 1;
		e.button.x          = sint32(x);
		e.button.y          = sint32(y);
		e.button.timestamp  = SDL_GetTicks();
		SDL_PushEvent(&e);
	}

	// Finger snapping: a fingertip is far larger than the game's buttons
	// on a phone (the top menu bar is a few millimetres high), so a tap
	// that lands on no control goes to the nearest one within a fingertip's
	// reach, k_SNAP_MM. A tap on a control is never moved; with a modal
	// window open only its controls count.
	float const k_SNAP_MM = 4.5f;

	bool IsTouchTarget(aui_Region * region)
	{
		return dynamic_cast<aui_Button *>(region) || dynamic_cast<aui_Switch *>(region)
		    || dynamic_cast<aui_TextField *>(region) || dynamic_cast<aui_DropDown *>(region);
	}

	// The control's rectangle in interface pixels.
	void ScreenRect(aui_Region * region, float & left, float & top, float & right, float & bottom)
	{
		float x = 0.0f, y = 0.0f;
		for (aui_Region * r = region; r && r != g_ui; r = r->GetParent())
		{
			x += r->X();
			y += r->Y();
		}
		left   = x;
		top    = y;
		right  = x + region->Width();
		bottom = y + region->Height();
	}

	// Walks a window's controls: whether (x, y) is on one, and the nearest.
	void FindTarget(aui_Region * region, float x, float y, bool & onOne, float & bestDistance,
	                float & bestX, float & bestY)
	{
		for (size_t i = 0; i < region->NumChildren(); ++i)
		{
			aui_Region * child = region->GetChildByIndex(i);
			if (!child || child->IsHidden()) continue;

			// A tap in a list picks the row under the finger: it is never
			// moved to a nearby button.
			if (dynamic_cast<aui_ListBox *>(child))
			{
				float left, top, right, bottom;
				ScreenRect(child, left, top, right, bottom);
				if (left <= x && x < right && top <= y && y < bottom)
				{
					onOne = true;
					return;
				}
			}

			if (IsTouchTarget(child) && !static_cast<aui_Control *>(child)->IsDisabled())
			{
				float left, top, right, bottom;
				ScreenRect(child, left, top, right, bottom);
				if (right <= left || bottom <= top) continue;
				float const dx = (x < left) ? left - x : (x > right ? x - right : 0.0f);
				float const dy = (y < top) ? top - y : (y > bottom ? y - bottom : 0.0f);
				float const distance = std::sqrt(dx * dx + dy * dy);
				if (distance == 0.0f)
				{
					onOne = true;
					return;
				}
				if (distance < bestDistance)
				{
					bestDistance = distance;
					bestX = 0.5f * (left + right);
					bestY = 0.5f * (top + bottom);
				}
			}
			else
			{
				FindTarget(child, x, y, onOne, bestDistance, bestX, bestY);
				if (onOne) return;
			}
		}
	}

	void SnapToControl(float & x, float & y)
	{
		if (!g_ui) return;

		float const reach = k_SNAP_MM * touch_InterfacePixelsPerMm();

		bool  onOne        = false;
		float bestDistance = reach;
		float bestX = x, bestY = y;
		if (g_modalWindow > 0 && g_ui->TopWindow())
		{
			FindTarget(g_ui->TopWindow(), x, y, onOne, bestDistance, bestX, bestY);
		}
		else
		{
			for (size_t i = g_ui->NumChildren(); i-- > 0 && !onOne; )
			{
				aui_Region * window = g_ui->GetChildByIndex(i);
				if (window && !window->IsHidden())
				{
					FindTarget(window, x, y, onOne, bestDistance, bestX, bestY);
				}
			}
		}
		if (!onOne && bestDistance < reach)
		{
			x = bestX;
			y = bestY;
		}
	}

	void Click(float x, float y, Uint8 button)
	{
		SnapToControl(x, y);
		PushMotion(x, y, 0);
		PushButton(x, y, button, true);
		PushButton(x, y, button, false);
	}

	// A one-finger drag that starts on the map moves the map, unless it
	// starts on the selected unit (dragging it out gives it a path, as with
	// a mouse) or a game is not loaded. One on a window drags as a mouse.
	bool DragMovesMap(float x, float y)
	{
		if (!g_civApp || !g_civApp->IsGameLoaded() || !g_tiledMap || !g_background || !g_ui) return false;
		if (g_modalWindow > 0) return false;

		// The top window under the finger must be the map's.
		for (size_t i = g_ui->NumChildren(); i-- > 0; )
		{
			aui_Region * window = g_ui->GetChildByIndex(i);
			if (!window || window->IsHidden()) continue;
			if (x >= window->X() && x < window->X() + window->Width() &&
			    y >= window->Y() && y < window->Y() + window->Height())
			{
				if (window != static_cast<aui_Region *>(g_background)) return false;
				break;
			}
		}

		Army army;
		if (g_selected_item && g_selected_item->GetSelectedArmy(army) && army.IsValid())
		{
			POINT point;
			point.x = g_tiledMap->LogicalToMap(sint32(x) - g_background->X());
			point.y = g_tiledMap->LogicalToMap(sint32(y) - g_background->Y());
			MapPoint tile;
			MapPoint armyPos;
			army.GetPos(armyPos);
			if (g_tiledMap->MousePointToTilePos(point, tile) && tile == armyPos)
			{
				return false;
			}
		}
		return true;
	}

	// A long press is a right click, which with a unit selected means "move
	// here": a finger resting before a pan sent the unit away. On the map
	// with a unit selected it does nothing instead.
	bool LongPressWouldMove(float x, float y)
	{
		if (!g_civApp || !g_civApp->IsGameLoaded() || !g_background || !g_ui || g_modalWindow > 0) return false;
		Army army;
		if (!g_selected_item || !g_selected_item->GetSelectedArmy(army) || !army.IsValid()) return false;

		for (size_t i = g_ui->NumChildren(); i-- > 0; )
		{
			aui_Region * window = g_ui->GetChildByIndex(i);
			if (!window || window->IsHidden()) continue;
			if (x >= window->X() && x < window->X() + window->Width() &&
			    y >= window->Y() && y < window->Y() + window->Height())
			{
				return window == static_cast<aui_Region *>(g_background);
			}
		}
		return false;
	}

	int Find(SDL_FingerID id)
	{
		for (int i = 0; i < s_count; ++i)
		{
			if (s_fingers[i].id == id) return i;
		}
		return -1;
	}

	float Distance()
	{
		float const dx = s_fingers[0].x - s_fingers[1].x;
		float const dy = s_fingers[0].y - s_fingers[1].y;
		return std::sqrt(dx * dx + dy * dy);
	}

	void StartGesture()
	{
		if (s_mode == MODE_DRAG)
		{
			// The drag ends where it began: ending it under the first finger
			// gave a dragged unit a move order the player did not mean.
			PushMotion(s_startX, s_startY, SDL_BUTTON_LMASK);
			PushButton(s_startX, s_startY, SDL_BUTTON_LEFT, false);
		}
		s_mode      = MODE_GESTURE;
		s_gestureX  = 0.5f * (s_fingers[0].x + s_fingers[1].x);
		s_gestureY  = 0.5f * (s_fingers[0].y + s_fingers[1].y);
		s_pinchStart = Distance();
		s_pinchScale = 1.0f;
		s_pinching   = false;
		s_panOnly    = false;
		s_gestureStartX = s_gestureX;
		s_gestureStartY = s_gestureY;
	}

	// Where a screen point is on the map, in tile columns and half rows
	// (fractions included): the view's first column and row are at the
	// screen's left and top, less the smooth-scroll offset (PlaceBackground).
	void MapPosition(float sx, float sy, double & column, double & row)
	{
		RECT const & view = g_tiledMap->GetMapViewRect();
		double const columnWidth = g_tiledMap->MapToLogical(g_tiledMap->GetZoomTilePixelWidth());
		double const rowHeight   = g_tiledMap->MapToLogical(g_tiledMap->GetZoomTilePixelHeight() / 2);
		column = view.left + (sx + g_tiledMap->GetPanX()) / columnWidth;
		row    = view.top  + (sy + g_tiledMap->GetPanY()) / rowHeight;
	}

	// The tile width the map shows, in interface pixels.
	float TileWidth()
	{
		return float(g_tiledMap->MapToLogical(g_tiledMap->GetZoomTilePixelWidth()));
	}

	// The fingers let go: the zoom level nearest the stretch, then a pan so
	// the point between the fingers stays where it was (a zoom keeps the
	// middle of the screen).
	void EndPinch()
	{
		float const scale = s_pinchScale;
		s_pinchScale = 1.0f;
		if (!g_civApp || !g_civApp->IsGameLoaded() || !g_tiledMap) return;

		float const before = TileWidth();
		float const target = before * scale;
		if (before <= 0.0f) return;

		// The map position under the fingers, to put back under them.
		double anchorColumn, anchorRow;
		MapPosition(s_gestureX, s_gestureY, anchorColumn, anchorRow);

		float best = before;
		if (scale > 1.0f)
		{
			while (g_tiledMap->CanZoomIn())
			{
				g_tiledMap->ZoomIn();
				float const width = TileWidth();
				if (std::fabs(width - target) >= std::fabs(best - target))
				{
					g_tiledMap->ZoomOut();
					break;
				}
				best = width;
			}
		}
		else if (scale < 1.0f)
		{
			while (g_tiledMap->CanZoomOut())
			{
				g_tiledMap->ZoomOut();
				float const width = TileWidth();
				if (std::fabs(width - target) >= std::fabs(best - target))
				{
					g_tiledMap->ZoomIn();
					break;
				}
				best = width;
			}
		}

		if (best != before)
		{
			// The zoom recentres on a whole tile; pan so that the map
			// position that was under the fingers is under them again
			// (touch_TakePan's caller pans by minus).
			double column, row;
			MapPosition(s_gestureX, s_gestureY, column, row);
			double columns = anchorColumn - column;
			double rows    = anchorRow - row;
			if (g_theWorld && g_theWorld->IsXwrap())
			{
				double const w = g_theWorld->GetXWidth();
				while (columns >  w / 2) columns -= w;
				while (columns < -w / 2) columns += w;
			}
			if (g_theWorld && g_theWorld->IsYwrap())
			{
				double const h = g_theWorld->GetYHeight();
				while (rows >  h / 2) rows -= h;
				while (rows < -h / 2) rows += h;
			}
			double const columnWidth = g_tiledMap->MapToLogical(g_tiledMap->GetZoomTilePixelWidth());
			double const rowHeight   = g_tiledMap->MapToLogical(g_tiledMap->GetZoomTilePixelHeight() / 2);
			s_panX -= float(columns * columnWidth);
			s_panY -= float(rows    * rowHeight);
		}
	}

	void MoveGesture()
	{
		float const cx = 0.5f * (s_fingers[0].x + s_fingers[1].x);
		float const cy = 0.5f * (s_fingers[0].y + s_fingers[1].y);
		s_panX     += cx - s_gestureX;
		s_panY     += cy - s_gestureY;
		s_gestureX  = cx;
		s_gestureY  = cy;

		float const d = Distance();
		if (s_pinchStart < 1.0f || !g_civApp || !g_civApp->IsGameLoaded() || !g_tiledMap)
		{
			s_pinchStart = d;
			return;
		}

		if (!s_pinching)
		{
			// A pan until the spread clearly changes; once the fingers have
			// moved together far enough first, a pan to the end.
			if (!s_panOnly &&
			    (std::fabs(cx - s_gestureStartX) > k_PAN_LOCK || std::fabs(cy - s_gestureStartY) > k_PAN_LOCK))
			{
				s_panOnly = true;
			}
			float const ratio = d / s_pinchStart;
			if (s_panOnly || (ratio < k_PINCH_START && ratio > 1.0f / k_PINCH_START))
			{
				return;
			}
			// The zoom starts from here, without a jump.
			s_pinching   = true;
			s_pinchStart = d;
		}
		s_pinchScale = std::min(k_PINCH_MAX, std::max(k_PINCH_MIN, d / s_pinchStart));
	}
}

void touch_Init()
{
	// The fingers are turned into mouse events here, not by SDL.
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
	// Android's Back gesture comes as a key (SDLK_AC_BACK) instead of
	// closing the app; the main loop makes it Escape.
	SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
}

void touch_HandleEvent(SDL_Event const & event)
{
	SDL_TouchFingerEvent const & f = event.tfinger;
	float x, y;
	ToInterface(f, x, y);

	switch (event.type)
	{
	case SDL_FINGERDOWN:
		if (s_count < 2 && Find(f.fingerId) < 0)
		{
			s_fingers[s_count].id = f.fingerId;
			s_fingers[s_count].x  = x;
			s_fingers[s_count].y  = y;
			++s_count;
		}
		if (s_count == 1 && s_mode == MODE_IDLE)
		{
			s_mode      = MODE_PENDING;
			s_startX    = x;
			s_startY    = y;
			s_startTime = SDL_GetTicks();
			s_heldOnMap = false;
			PushMotion(x, y, 0);
		}
		else if (s_count == 2 && (s_mode == MODE_PENDING || s_mode == MODE_DRAG || s_mode == MODE_LONG || s_mode == MODE_PAN))
		{
			StartGesture();
		}
		break;

	case SDL_FINGERMOTION:
	{
		int const i = Find(f.fingerId);
		if (i < 0) break;
		s_fingers[i].x = x;
		s_fingers[i].y = y;

		if (s_mode == MODE_PENDING)
		{
			if (std::fabs(x - s_startX) > k_TAP_SLOP || std::fabs(y - s_startY) > k_TAP_SLOP)
			{
				if (DragMovesMap(s_startX, s_startY))
				{
					// The map follows the finger from where it is now.
					s_mode   = MODE_PAN;
					s_panX  += x - s_startX;
					s_panY  += y - s_startY;
					s_lastX  = x;
					s_lastY  = y;
				}
				else
				{
					PushMotion(s_startX, s_startY, 0);
					PushButton(s_startX, s_startY, SDL_BUTTON_LEFT, true);
					PushMotion(x, y, SDL_BUTTON_LMASK);
					s_mode = MODE_DRAG;
				}
			}
		}
		else if (s_mode == MODE_PAN)
		{
			s_panX += x - s_lastX;
			s_panY += y - s_lastY;
			s_lastX = x;
			s_lastY = y;
		}
		else if (s_mode == MODE_DRAG)
		{
			PushMotion(x, y, SDL_BUTTON_LMASK);
		}
		else if (s_mode == MODE_GESTURE && s_count == 2)
		{
			MoveGesture();
		}
		break;
	}

	case SDL_FINGERUP:
	{
		int const i = Find(f.fingerId);
		if (i >= 0)
		{
			s_fingers[i] = s_fingers[s_count - 1];
			--s_count;
		}

		if (s_mode == MODE_GESTURE)
		{
			EndPinch();
		}
		else if (s_mode == MODE_PENDING && !s_heldOnMap)
		{
			Click(s_startX, s_startY, SDL_BUTTON_LEFT);
		}
		else if (s_mode == MODE_DRAG)
		{
			PushButton(x, y, SDL_BUTTON_LEFT, false);
		}

		if (s_count == 0)
		{
			s_mode = MODE_IDLE;
		}
		else if (s_mode != MODE_IDLE)
		{
			s_mode = MODE_DONE;
		}
		break;
	}

	default:
		break;
	}
}

void touch_Frame()
{
	if (s_mode == MODE_PENDING && !s_heldOnMap && SDL_GetTicks() - s_startTime >= k_LONG_PRESS_MS)
	{
		if (LongPressWouldMove(s_startX, s_startY))
		{
			// Still pending: moving the finger pans; lifting it does nothing.
			s_heldOnMap = true;
			return;
		}
		Click(s_startX, s_startY, SDL_BUTTON_RIGHT);
		s_mode = MODE_LONG;
	}
}

bool touch_GetPinch(float & scale, float & focusX, float & focusY)
{
	if (s_mode != MODE_GESTURE || s_pinchScale == 1.0f)
	{
		return false;
	}
	scale  = s_pinchScale;
	focusX = s_gestureX;
	focusY = s_gestureY;
	return true;
}

// Millimetres to screen pixels (the display's dpi), screen pixels to
// interface pixels.
float touch_InterfacePixelsPerMm()
{
	float dpi = 0.0f;
	if (SDL_GetDisplayDPI(0, &dpi, NULL, NULL) != 0 || dpi <= 0.0f) dpi = 400.0f;
	SDL_DisplayMode mode;
	float screenPerInterface = 1.0f;
	if (SDL_GetDesktopDisplayMode(0, &mode) == 0 && g_ScreenWidth > 0)
	{
		screenPerInterface = float(std::max(mode.w, mode.h)) / float(std::max(g_ScreenWidth, g_ScreenHeight));
	}
	return dpi / 25.4f / screenPerInterface;
}

bool touch_TakePan(sint32 & dx, sint32 & dy)
{
	dx = sint32(s_panX);
	dy = sint32(s_panY);
	if (dx == 0 && dy == 0)
	{
		return false;
	}
	s_panX -= dx;
	s_panY -= dy;
	return true;
}
