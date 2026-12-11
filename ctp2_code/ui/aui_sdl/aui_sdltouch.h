//----------------------------------------------------------------------------
//
// Touch screen input (Android build): fingers become the mouse and map
// gestures.
//
// - One finger: a tap is a left click; holding it still for half a second
//   is a right click; moving it drags with the left button held.
// - Two fingers: moving them scrolls the main map; pinching stretches the
//   map picture with the fingers (touch_GetPinch, drawn by aui_SDLUI) and on
//   release the map takes the zoom level nearest that stretch, around the
//   point between the fingers. The second finger cancels what the first
//   one was doing.
//
// SDL's own mouse events from touches are switched off (touch_Init), so
// that a gesture does not also click.
//
//----------------------------------------------------------------------------

#ifndef AUI_SDLTOUCH_H__
#define AUI_SDLTOUCH_H__

#include <SDL2/SDL.h>
#include "ctp2_inttypes.h"

// Before SDL_Init.
void touch_Init();

// A finger event from the main loop.
void touch_HandleEvent(SDL_Event const & event);

// Once a frame: the long press.
void touch_Frame();

// The map scroll the fingers asked for since the last call, in interface
// pixels (the map follows the fingers); false if none.
bool touch_TakePan(sint32 & dx, sint32 & dy);

// While two fingers pinch: how much the map picture is stretched and around
// which point (interface pixels); false when not pinching.
bool touch_GetPinch(float & scale, float & focusX, float & focusY);

// Interface pixels per millimetre of screen: for sizing things to fingers.
float touch_InterfacePixelsPerMm();

#endif
