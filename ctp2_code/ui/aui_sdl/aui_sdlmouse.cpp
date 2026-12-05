#include "ctp2_config.h"
#include "c3.h"

#ifdef __AUI_USE_SDL__

#include "aui_ui.h"
#include "aui_sdlmouse.h"

#include "ctp2_listbox.h"
#include "c3_listbox.h"
#include "aui_ranger.h"

#include "civapp.h"
#include "aui_sdlsurface.h"

#include "profileDB.h"
#include "aibench.h"                    // g_cursorDumpFolder

#include <algorithm>
#include <vector>

// Cursor sizes (CursorScale), in percent of the original art.
#define k_CURSOR_SMALLER  75
#define k_CURSOR_NORMAL  100
#define k_CURSOR_LARGER  150

extern CivApp*           g_civApp;
sint32                   aui_Mouse::m_mouseRefCount = 0;
SDL_mutex*               aui_SDLMouse::s_cs          = NULL;
extern sint32            g_uiScale;

int SDLMouseMessageHandler(void* userdata, SDL_Event* event);

// Runs on SDL's timer thread. It only counts the frame: changing the cursor
// here raced with the main thread changing it (for example the busy cursor
// shown during AI turns), and both could free the same SDL cursor, crashing
// in USER32. ProcessAnimation plays the frame on the main thread.
uint32 HandleMouseAnimation(uint32 interval, void *param)
{
	aui_SDLMouse *mouse = (aui_SDLMouse*) param;
	mouse->AnimationFrameDue();

	return interval;
}

aui_SDLMouse::aui_SDLMouse(
    AUI_ERRCODE *retval,
    const MBCHAR *ldlBlock,
    BOOL useExclusiveMode)
    :
    aui_Input            (),
    aui_Mouse            (retval, ldlBlock),
    aui_SDLInput         (retval, useExclusiveMode),
    m_currentCursor      (NULL),
    m_animationTimer     (0),
    m_lastFrameTick      (0)
{
	SDL_AtomicSet(&m_animFramesDue, 0);

	Assert(AUI_SUCCESS(*retval));
	if (!AUI_SUCCESS(*retval)) return;

	int x = 0, y = 0;
	SDL_GetMouseState(&x, &y);
	m_data.position.x = x;
	m_data.position.y = y;

	if (!m_mouseRefCount++)
	{
		s_cs = SDL_CreateMutex();
	}

	SDL_AddEventWatch(SDLMouseMessageHandler, this);
}

aui_SDLMouse::~aui_SDLMouse()
{
	SDL_DelEventWatch(SDLMouseMessageHandler, this);

	if (m_animationTimer)
	{
		SDL_RemoveTimer(m_animationTimer);
		m_animationTimer = 0;
	}

	if (!--m_mouseRefCount)
	{
		SDL_DestroyMutex(s_cs);
		s_cs = NULL;
	}

	End();
}

AUI_ERRCODE aui_SDLMouse::HandleAnim()
{
	Assert(m_lastIndex > m_firstIndex);
	Assert(m_curCursor >= m_cursors + m_firstIndex);

	if (m_curCursor++ >= m_cursors + m_lastIndex)
	{
		m_curCursor = m_cursors + m_firstIndex;
	}

	ActivateCursor(*m_curCursor);
	return AUI_ERRCODE_HANDLED;
}

int SDLMouseMessageHandler(void* userdata, SDL_Event* event)
{
	aui_SDLMouse* mouse = static_cast<aui_SDLMouse*>(userdata);
	switch (event->type)
	{
		case SDL_MOUSEMOTION:
		case SDL_MOUSEBUTTONDOWN:
		case SDL_MOUSEBUTTONUP:
			mouse->GetInput(event);
			mouse->ManipulateInputs(mouse->GetLatestMouseEvent(), TRUE);
			break;
		default:
			break;
	}
	return 0;
}

void aui_SDLMouse::GetInput(SDL_Event* event)
{
	switch (event->type)
	{
		case SDL_MOUSEMOTION:
		{
			m_data.time = event->motion.timestamp;
			m_data.position.x = event->motion.x;
			m_data.position.y = event->motion.y;
			m_data.lbutton = ((event->motion.state & SDL_BUTTON_LMASK) != 0);
			m_data.rbutton = ((event->motion.state & SDL_BUTTON_RMASK) != 0);
			m_data.mbutton = ((event->motion.state & SDL_BUTTON_MMASK) != 0);
			m_data.tbutton = ((event->motion.state & SDL_BUTTON_X1MASK) != 0);
			m_data.ubutton = ((event->motion.state & SDL_BUTTON_X2MASK) != 0);

			break;
		}
		case SDL_MOUSEBUTTONDOWN:
		case SDL_MOUSEBUTTONUP:
		{
			m_data.time = event->button.timestamp;
			m_data.position.x = event->button.x;
			m_data.position.y = event->button.y;

			switch(event->button.button)
			{
				case SDL_BUTTON_LEFT:
					if (g_theProfileDB && g_theProfileDB->GetLeftHandedMouse())
					{
						// Left handed mouse so reverse the button
						m_data.rbutton = (event->button.state == SDL_PRESSED);
					}
					else
					{
						m_data.lbutton = (event->button.state == SDL_PRESSED);
					}
					break;
				case SDL_BUTTON_RIGHT:
					if (g_theProfileDB && g_theProfileDB->GetLeftHandedMouse())
					{
						// Left handed mouse so reverse the button
						m_data.lbutton = (event->button.state == SDL_PRESSED);
					}
					else
					{
						m_data.rbutton = (event->button.state == SDL_PRESSED);
					}
					break;
				case SDL_BUTTON_MIDDLE:
					m_data.mbutton = (event->button.state == SDL_PRESSED);
				case SDL_BUTTON_X1:
					m_data.tbutton = (event->button.state == SDL_PRESSED);
				case SDL_BUTTON_X2:
					m_data.ubutton = (event->button.state == SDL_PRESSED);
				default:
					break;
			}

			break;
		}
		default:
			break;
	}

	m_data.flags = m_flags;
}

sint32 aui_SDLMouse::ManipulateInputs(aui_MouseEvent *data, BOOL add)
{
	sint32 numManipulated = 0;

	static sint32 index = 0;
	// We have to pump event, otherwise we get into endless mouse scroll
	SDL_PumpEvents();

	SDL_mutexP(s_cs);

	if (add)
	{
		if (index <= k_MOUSE_MAXINPUT)
		{
			if (index > 1)
			{
				aui_MouseEvent *event = m_inputs + index - 2;
				if (event->position.x == data->position.x
					&&   event->position.y == data->position.y
					&&   event->lbutton == data->lbutton
					&&   event->rbutton == data->rbutton)
				{
					event++;
					if (event->position.x == data->position.x
						&&   event->position.y == data->position.y
						&&   event->lbutton == data->lbutton
						&&   event->rbutton == data->rbutton)
						index--;
				}
			}

			if (index < k_MOUSE_MAXINPUT)
			{
				memcpy(m_inputs + index, data, sizeof(aui_MouseEvent));
				numManipulated = 1;
				index++;
			}
		}
	}
	else
	{
		if (index)
			memcpy(data, m_inputs, index * sizeof(aui_MouseEvent));

		numManipulated = index;
		index = 0;
	}

	uint32 currentFrameTick = SDL_GetTicks();
	if (numManipulated > 0)
	{
		m_lastFrameTick = currentFrameTick;
	}
	else
	{
		// generate at least a single event every x ticks to force a redraw
		const int FRAMES_PER_SECOND = 60;
		const int TICKS_PER_FRAME = 1000 / FRAMES_PER_SECOND;

		if (currentFrameTick > m_lastFrameTick + TICKS_PER_FRAME)
		{
			m_lastFrameTick = currentFrameTick;
			data[0] = m_data;
			data[0].time = currentFrameTick;
			numManipulated = 1;
		}
	}

	SDL_mutexV(s_cs);

	return numManipulated;
}

void aui_SDLMouse::SetAnimIndexes(sint32 firstIndex, sint32 lastIndex)
{
	if (firstIndex == m_firstIndex && lastIndex == m_lastIndex)
		return;

	if (m_animationTimer)
	{
		SDL_RemoveTimer(m_animationTimer);
		m_animationTimer = 0;
	}
	SDL_AtomicSet(&m_animFramesDue, 0);
	aui_Mouse::SetAnimIndexes(firstIndex, lastIndex);
	if (firstIndex != lastIndex)
	{
		m_animationTimer = SDL_AddTimer(m_animDelay, HandleMouseAnimation, this);
	}
}

void aui_SDLMouse::ProcessAnimation()
{
	// Several frames may be due after a long frame; one step is enough.
	if (SDL_AtomicSet(&m_animFramesDue, 0) > 0 && m_animationTimer)
	{
		HandleAnim();
	}
}

// A keyed copy of a cursor's HD art (aui_Surface::HiRes), in the original's
// pixel format, so the cursor does not depend on the HD surface's memory.
static SDL_Surface *CopyHiRes(aui_Surface *hiRes, SDL_Surface *source)
{
	SDL_Surface *copy   = NULL;
	LPVOID       pixels = NULL;
	if (hiRes->Lock(NULL, &pixels, 0) == AUI_ERRCODE_OK)
	{
		SDL_Surface *view = SDL_CreateRGBSurfaceWithFormatFrom(pixels,
			hiRes->RealWidth(), hiRes->RealHeight(),
			source->format->BitsPerPixel, hiRes->Pitch(), source->format->format);
		if (view)
		{
			copy = SDL_ConvertSurface(view, source->format, 0);
			SDL_FreeSurface(view);
		}
		hiRes->Unlock(pixels);
	}
	if (copy)
	{
		Uint32 key = 0;
		if (SDL_GetColorKey(source, &key) == 0)
		{
			SDL_SetColorKey(copy, SDL_TRUE, key);
		}
	}
	return copy;
}

// Resizes a 32-bit ARGB surface by area averaging: each new pixel is the mean
// of the part of the old image it covers, weighted by opacity so transparent
// pixels do not darken the edges. Smooth and crisp at sizes the art does not
// divide evenly (75 % and 150 %). NULL if it can't be made.
static SDL_Surface *ResampleArea(SDL_Surface *src, int dw, int dh)
{
	if (!src || src->format->format != SDL_PIXELFORMAT_ARGB8888 || dw <= 0 || dh <= 0) return NULL;

	SDL_Surface *dst = SDL_CreateRGBSurfaceWithFormat(0, dw, dh, 32, SDL_PIXELFORMAT_ARGB8888);
	if (!dst) return NULL;

	int const    sw = src->w;
	int const    sh = src->h;
	double const fx = double(sw) / dw;
	double const fy = double(sh) / dh;

	for (int y = 0; y < dh; ++y)
	{
		double const y0 = y * fy;
		double const y1 = (y + 1) * fy;
		Uint32 *     row = (Uint32 *)((Uint8 *)dst->pixels + y * dst->pitch);
		for (int x = 0; x < dw; ++x)
		{
			double const x0 = x * fx;
			double const x1 = (x + 1) * fx;
			double a = 0.0, r = 0.0, g = 0.0, b = 0.0;
			for (int sy = int(y0); sy < sh && sy < y1; ++sy)
			{
				double const wy = std::min(y1, sy + 1.0) - std::max(y0, double(sy));
				if (wy <= 0.0) continue;
				Uint32 const * srow = (Uint32 const *)((Uint8 const *)src->pixels + sy * src->pitch);
				for (int sx = int(x0); sx < sw && sx < x1; ++sx)
				{
					double const wx = std::min(x1, sx + 1.0) - std::max(x0, double(sx));
					if (wx <= 0.0) continue;
					Uint32 const p  = srow[sx];
					double const pa = ((p >> 24) & 0xFF) * wx * wy;
					a += pa;
					r += pa * ((p >> 16) & 0xFF);
					g += pa * ((p >>  8) & 0xFF);
					b += pa * ( p        & 0xFF);
				}
			}
			if (a <= 0.0)
			{
				row[x] = 0;
				continue;
			}
			Uint32 const oa = (Uint32)std::min(255.0, a / (fx * fy) + 0.5);
			Uint32 const or_ = (Uint32)std::min(255.0, r / a + 0.5);
			Uint32 const og = (Uint32)std::min(255.0, g / a + 0.5);
			Uint32 const ob = (Uint32)std::min(255.0, b / a + 0.5);
			row[x] = (oa << 24) | (or_ << 16) | (og << 8) | ob;
		}
	}

	SDL_SetSurfaceBlendMode(dst, SDL_BLENDMODE_BLEND);
	return dst;
}

// The cursor size in percent of the original art (CursorScale): 75 smaller,
// 100 normal, 150 larger. Any other value (0 to 4 from an earlier build
// included) is normal.
static sint32 WantedCursorScale()
{
	sint32 const scale = g_theProfileDB ? g_theProfileDB->GetCursorScale() : 100;
	return (scale == k_CURSOR_SMALLER || scale == k_CURSOR_LARGER) ? scale : k_CURSOR_NORMAL;
}

// A 32-bit ARGB copy of a keyed surface: key pixels transparent, the others
// opaque. NULL if it can't be made.
static SDL_Surface *KeyedToARGB(SDL_Surface *keyed)
{
	Uint32 key = 0;
	bool const hasKey = SDL_GetColorKey(keyed, &key) == 0;
	if (hasKey) SDL_SetColorKey(keyed, SDL_FALSE, 0);
	SDL_Surface *argb = SDL_ConvertSurfaceFormat(keyed, SDL_PIXELFORMAT_ARGB8888, 0);
	if (hasKey) SDL_SetColorKey(keyed, SDL_TRUE, key);
	if (!argb) return NULL;

	Uint32 k = 0xFFFFFFFF;    // no pixel matches when there is no key
	if (hasKey)
	{
		Uint8 kr, kg, kb;
		SDL_GetRGB(key, keyed->format, &kr, &kg, &kb);
		k = (Uint32(kr) << 16) | (Uint32(kg) << 8) | kb;
	}
	for (int y = 0; y < argb->h; ++y)
	{
		Uint32 *row = (Uint32 *)((Uint8 *)argb->pixels + y * argb->pitch);
		for (int x = 0; x < argb->w; ++x)
		{
			row[x] = ((row[x] & 0xFFFFFF) == k) ? 0 : (row[x] | 0xFF000000);
		}
	}
	SDL_SetSurfaceBlendMode(argb, SDL_BLENDMODE_BLEND);
	return argb;
}

// The image for a cursor at the given size (percent of the original art) and
// its hotspot. NULL means the original surface as it is (normal size).
// Other sizes are resampled smoothly (ResampleArea) from the HD art when it
// is installed (aui_Surface::HiRes, see doc/HIGHRES.md), otherwise from the
// original: smaller (75 %) and, from the 2x HD art, larger (150 %) are both
// reductions, so the edges come out anti-aliased and no pixel is wider than
// its neighbours.
static SDL_Surface *MakeCursorImage(aui_Cursor *cursor, sint32 percent, POINT &hotspot)
{
	aui_Surface *    cursorSurface = cursor->TheSurface();
	aui_SDLSurface * sdl           = dynamic_cast<aui_SDLSurface *>(cursorSurface);
	SDL_Surface *    source        = sdl ? sdl->GetSDLSurface() : NULL;

	cursor->GetHotspot(hotspot);
	if (!source || percent == k_CURSOR_NORMAL) return NULL;

	SDL_Surface * art   = NULL;
	aui_Surface * hiRes = cursorSurface->HiRes();
	if (hiRes && hiRes->Scale() > 1)
	{
		SDL_Surface *hd = CopyHiRes(hiRes, source);
		if (hd)
		{
			art = KeyedToARGB(hd);
			SDL_FreeSurface(hd);
		}
	}
	if (!art)
	{
		art = KeyedToARGB(source);
	}
	if (!art) return NULL;

	int const w = std::max(1, (source->w * percent + 50) / 100);
	int const h = std::max(1, (source->h * percent + 50) / 100);
	SDL_Surface *image = ResampleArea(art, w, h);
	SDL_FreeSurface(art);
	if (!image) return NULL;

	// The pixel under the centre of the original hotspot pixel.
	hotspot.x = std::min<long>(w - 1, long((hotspot.x + 0.5) * percent / 100.0));
	hotspot.y = std::min<long>(h - 1, long((hotspot.y + 0.5) * percent / 100.0));
	return image;
}

// cursordump:<folder> on the command line saves every cursor at every size
// as a BMP (with alpha) to <folder>, for checking the art. Each file is named
// <art>_p<percent>_ui<UIScale>_hs<hotspot x>-<hotspot y>.bmp.
static void DumpCursors(aui_Cursor * const *cursors, size_t count)
{
	static bool dumped = false;
	if (dumped || !g_cursorDumpFolder[0]) return;

	sint32 const sizes[] = { k_CURSOR_SMALLER, k_CURSOR_NORMAL, k_CURSOR_LARGER };

	std::vector<aui_Cursor *> done;
	for (size_t i = 0; i < count; ++i)
	{
		aui_Cursor *cursor = cursors[i];
		if (!cursor || std::find(done.begin(), done.end(), cursor) != done.end()) continue;
		done.push_back(cursor);

		char const *name = cursor->GetFilename();
		char const *sep  = std::max(strrchr(name, '\\'), strrchr(name, '/'));
		char        base[_MAX_PATH];
		strncpy(base, sep ? sep + 1 : name, sizeof(base) - 1);
		base[sizeof(base) - 1] = 0;
		if (char *dot = strrchr(base, '.')) *dot = 0;

		for (sint32 percent : sizes)
		{
			POINT        hotspot;
			SDL_Surface *image = MakeCursorImage(cursor, percent, hotspot);
			if (!image)
			{
				aui_SDLSurface *sdl = dynamic_cast<aui_SDLSurface *>(cursor->TheSurface());
				image = (sdl && sdl->GetSDLSurface()) ? KeyedToARGB(sdl->GetSDLSurface()) : NULL;
			}
			if (image)
			{
				char path[_MAX_PATH];
				snprintf(path, sizeof(path), "%s%s%s_p%03d_ui%d_hs%ld-%ld.bmp", g_cursorDumpFolder, FILE_SEP,
					base, (int)percent, (int)g_uiScale, (long)hotspot.x, (long)hotspot.y);
				SDL_SaveBMP(image, path);
				SDL_FreeSurface(image);
			}
		}
	}
	dumped = !done.empty();     // once the cursors are loaded
}

void aui_SDLMouse::RefreshCursor()
{
	m_currentCursor = NULL;
	if (m_curCursor && *m_curCursor)
	{
		ActivateCursor(*m_curCursor);
	}
}

void aui_SDLMouse::ActivateCursor(aui_Cursor *cursor)
{
	DumpCursors(m_cursors, k_MOUSE_MAXNUMCURSORS);

	if (cursor && cursor != m_currentCursor)
	{
		aui_SDLSurface *sdlCursorSurface = dynamic_cast<aui_SDLSurface *>(cursor->TheSurface());
		if (sdlCursorSurface != NULL)
		{
			POINT        hotspot;
			SDL_Surface *image     = MakeCursorImage(cursor, WantedCursorScale(), hotspot);
			SDL_Cursor * sdlCursor = SDL_CreateColorCursor(image ? image : sdlCursorSurface->GetSDLSurface(),
			                                               hotspot.x, hotspot.y);
			if (image)
			{
				SDL_FreeSurface(image);
			}
			if (sdlCursor != NULL)
			{
				SDL_Cursor *currentSDLCursor = SDL_GetCursor();
				SDL_SetCursor(sdlCursor);
				if (currentSDLCursor)
				{
					SDL_FreeCursor(currentSDLCursor);
				}

				m_currentCursor = cursor;
			}
		}
	}
}

AUI_ERRCODE	aui_SDLMouse::BltWindowToPrimary(aui_Window *window)
{
	AUI_ERRCODE retcode = AUI_ERRCODE_OK;

	sint32 windowX = window->X();
	sint32 windowY = window->Y();
	aui_Surface *windowSurface = window->TheSurface();
	aui_DirtyList *windowDirtyList = window->GetDirtyList();

	ListPos position = windowDirtyList->GetHeadPosition();
	for (size_t j = windowDirtyList->L(); j; j--)
	{
		RECT *windowDirtyRect = windowDirtyList->GetNext(position);

		RECT screenDirtyRect = *windowDirtyRect;
		OffsetRect(&screenDirtyRect, windowX, windowY);

		AUI_ERRCODE errcode = g_ui->BltToSecondary(
				screenDirtyRect.left,
				screenDirtyRect.top,
				windowSurface,
				windowDirtyRect,
				k_AUI_BLITTER_FLAG_COPY );
		Assert( errcode == AUI_ERRCODE_OK );
		if ( errcode != AUI_ERRCODE_OK )
		{
			retcode = AUI_ERRCODE_BLTFAILED;
			break;
		}
	}

	return retcode;
}

AUI_ERRCODE	aui_SDLMouse::BltDirtyRectInfoToPrimary()
{
	AUI_ERRCODE retcode = AUI_ERRCODE_OK;
	AUI_ERRCODE errcode;

	if (g_civApp->IsInBackground()) return AUI_ERRCODE_OK;

	tech_WLList<aui_UI::DirtyRectInfo *> *driList = g_ui->GetDirtyRectInfoList();

	uint32 blitFlags;
	LPVOID primaryBuf = NULL;

	if (g_theProfileDB && g_theProfileDB->IsUseDirectXBlitter())
	{
		blitFlags = k_AUI_BLITTER_FLAG_COPY;
	}
	else
	{
		blitFlags = k_AUI_BLITTER_FLAG_COPY | k_AUI_BLITTER_FLAG_FAST;
		errcode = g_ui->Secondary()->Lock(NULL, &primaryBuf, 0);
		Assert( errcode == AUI_ERRCODE_OK );
	}

	ListPos position = driList->GetHeadPosition();
	for (size_t j = driList->L(); j; j--)
	{
		aui_UI::DirtyRectInfo *dri = driList->GetNext(position);

		aui_Window *window = dri->window;

		sint32 windowX = window->X();
		sint32 windowY = window->Y();
		aui_Surface *windowSurface = window->TheSurface();

		if (!windowSurface) continue;

		if (g_civApp->IsInBackground()) continue;

		RECT *windowDirtyRect = &dri->rect;

		RECT screenDirtyRect = *windowDirtyRect;
		OffsetRect(&screenDirtyRect, windowX, windowY);

		if (!g_civApp->IsInBackground()) // Actual Drawing
		{
			errcode = g_ui->BltToSecondary(
					screenDirtyRect.left,
					screenDirtyRect.top,
					windowSurface,
					windowDirtyRect,
					blitFlags);
			Assert(errcode == AUI_ERRCODE_OK);
			if (errcode != AUI_ERRCODE_OK)
			{
				retcode = AUI_ERRCODE_BLTFAILED;
				break;
			}
		}
	}

	errcode = g_ui->BltSecondaryToPrimary(blitFlags);
	Assert(errcode == AUI_ERRCODE_OK);
	if (errcode != AUI_ERRCODE_OK)
	{
		retcode = AUI_ERRCODE_BLTFAILED;
	}

	if (!g_theProfileDB || !g_theProfileDB->IsUseDirectXBlitter())
	{
		errcode = g_ui->Secondary()->Unlock( primaryBuf );
		Assert( errcode == AUI_ERRCODE_OK );
	}

	return retcode;
}

AUI_ERRCODE	aui_SDLMouse::BltBackgroundColorToPrimary(COLORREF color, aui_DirtyList *colorAreas)
{
	if (g_civApp->IsInBackground()) return AUI_ERRCODE_OK;

	ListPos position = colorAreas->GetHeadPosition();
	for (size_t j = colorAreas->L(); j; j--)
	{
		RECT *screenDirtyRect = colorAreas->GetNext(position);
		AUI_ERRCODE errcode = g_ui->ColorBltToSecondary(screenDirtyRect, color,0);
		Assert(errcode == AUI_ERRCODE_OK);
		if (errcode != AUI_ERRCODE_OK)
		{
			return AUI_ERRCODE_BLTFAILED;
		}
	}

	return AUI_ERRCODE_OK;
}

AUI_ERRCODE	aui_SDLMouse::BltBackgroundImageToPrimary(aui_Image *image, RECT *imageRect, aui_DirtyList *imageAreas)
{
	if (g_civApp->IsInBackground()) return AUI_ERRCODE_OK;

	ListPos position = imageAreas->GetHeadPosition();
	for ( size_t j = imageAreas->L(); j; j-- )
	{
		RECT*         rectPtr = imageAreas->GetNext(position);
		RECT  screenDirtyRect = *rectPtr;
		OffsetRect(&screenDirtyRect, -imageRect->left, -imageRect->top);

		AUI_ERRCODE errcode = g_ui->BltToSecondary(
			rectPtr->left,
			rectPtr->top,
			image->TheSurface(),
			&screenDirtyRect,
			k_AUI_BLITTER_FLAG_COPY);

		Assert(errcode == AUI_ERRCODE_OK);
		if (errcode != AUI_ERRCODE_OK)
		{
			return AUI_ERRCODE_BLTFAILED;
		}
	}

	return AUI_ERRCODE_OK;
}

#endif
