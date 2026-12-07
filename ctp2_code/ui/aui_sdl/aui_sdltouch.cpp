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

#include <cmath>

#include "civapp.h"         // g_civApp
#include "tiledmap.h"       // g_tiledMap

extern CivApp *     g_civApp;
extern TiledMap *   g_tiledMap;
extern sint32       g_ScreenWidth;
extern sint32       g_ScreenHeight;

namespace
{
	// How far a finger may wander and still tap (interface pixels), how
	// long it is held for a right click (ms), and how much two fingers must
	// pinch for a zoom step.
	float const     k_TAP_SLOP          = 14.0f;
	Uint32 const    k_LONG_PRESS_MS     = 500;
	float const     k_PINCH_STEP        = 1.25f;

	enum Mode
	{
		MODE_IDLE,      // no finger
		MODE_PENDING,   // one finger down, not yet a tap, drag or long press
		MODE_DRAG,      // one finger dragging, left button held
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
	float       s_pinchBase     = 0.0f;     // finger distance at the last zoom step
	float       s_panX          = 0.0f;     // pan waiting for touch_TakePan
	float       s_panY          = 0.0f;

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

	void Click(float x, float y, Uint8 button)
	{
		PushMotion(x, y, 0);
		PushButton(x, y, button, true);
		PushButton(x, y, button, false);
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
			// The drag ends where the first finger is.
			PushButton(s_fingers[0].x, s_fingers[0].y, SDL_BUTTON_LEFT, false);
		}
		s_mode      = MODE_GESTURE;
		s_gestureX  = 0.5f * (s_fingers[0].x + s_fingers[1].x);
		s_gestureY  = 0.5f * (s_fingers[0].y + s_fingers[1].y);
		s_pinchBase = Distance();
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
		if (s_pinchBase < 1.0f || !g_civApp || !g_civApp->IsGameLoaded() || !g_tiledMap)
		{
			s_pinchBase = d;
			return;
		}
		if (d > s_pinchBase * k_PINCH_STEP)
		{
			g_tiledMap->ZoomIn();
			s_pinchBase = d;
		}
		else if (d < s_pinchBase / k_PINCH_STEP)
		{
			g_tiledMap->ZoomOut();
			s_pinchBase = d;
		}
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
			PushMotion(x, y, 0);
		}
		else if (s_count == 2 && (s_mode == MODE_PENDING || s_mode == MODE_DRAG || s_mode == MODE_LONG))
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
				PushMotion(s_startX, s_startY, 0);
				PushButton(s_startX, s_startY, SDL_BUTTON_LEFT, true);
				PushMotion(x, y, SDL_BUTTON_LMASK);
				s_mode = MODE_DRAG;
			}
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

		if (s_mode == MODE_PENDING)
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
	if (s_mode == MODE_PENDING && SDL_GetTicks() - s_startTime >= k_LONG_PRESS_MS)
	{
		Click(s_startX, s_startY, SDL_BUTTON_RIGHT);
		s_mode = MODE_LONG;
	}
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
