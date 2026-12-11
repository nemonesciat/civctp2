//----------------------------------------------------------------------------
//
// Project      : Call To Power 2
// File type    : C++ source
// Description  : SDL user interface handling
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
// __AUI_USE_SDL__
//
//----------------------------------------------------------------------------
//
// Modifications from the original Activision code:
//
// - Prevented crashes
//
//----------------------------------------------------------------------------

#include <iostream>

#include "c3.h"

#ifdef __AUI_USE_SDL__

#include "aui_sdlui.h"

#include "civ3_main.h"

#include "aui_mouse.h"
#include "aui_keyboard.h"
#include "aui_joystick.h"
#include "aui_sdlsurface.h"
#include "aui_sdlmouse.h"
#include "aui_sdlmoviemanager.h"
#include "aibench.h"                   // g_windowDisplay, aibench_IsEnabled
#include "civapp.h"
#include "profileDB.h"                  // g_theProfileDB

extern BOOL                 g_exclusiveMode;
extern CivApp*              g_civApp;
extern ProfileDB*           g_theProfileDB;

extern BOOL                 g_createDirectDrawOnSecondary;
extern sint32               g_ScreenWidth;
extern sint32               g_ScreenHeight;
extern sint32               g_uiScale;

extern sint32               g_is565Format;

aui_SDLUI::aui_SDLUI
(
	AUI_ERRCODE *retval,
	HINSTANCE hinst,
	HWND hwnd,
	sint32 width,
	sint32 height,
	sint32 bpp,
	const MBCHAR *ldlFilename,
	BOOL useExclusiveMode
)
:   aui_UI              (),
    aui_SDL             (),
    m_SDLWindow         (0),
    m_SDLRenderer       (0),
    m_SDLTexture        (0)
{
	*retval = aui_Region::InitCommon( 0, 0, 0, width, height );
	Assert( AUI_SUCCESS(*retval) );
	if ( !AUI_SUCCESS(*retval) ) return;

	Assert( aui_Base::GetBaseRefCount() == 2 );
	g_ui = aui_Base::GetBaseRefCount() == 2 ? this : NULL;

	*retval = aui_UI::InitCommon( hinst, hwnd, bpp, ldlFilename );
	Assert( AUI_SUCCESS(*retval) );
	if ( !AUI_SUCCESS(*retval) ) return;

	*retval = InitCommon();
	Assert( AUI_SUCCESS(*retval) );
	if ( !AUI_SUCCESS(*retval) ) return;

	*retval = CreateNativeScreen( useExclusiveMode );
	Assert( AUI_SUCCESS(*retval) );
	if ( !AUI_SUCCESS(*retval) ) return;
}

AUI_ERRCODE aui_SDLUI::InitCommon()
{
	m_savedMouseAnimFirstIndex = 0;
	m_savedMouseAnimLastIndex = 0;
	m_savedMouseAnimCurIndex = 0;

	return AUI_ERRCODE_OK;
}

AUI_ERRCODE aui_SDLUI::DestroyNativeScreen(void)
{
	if (m_primary)
	{
		delete m_primary;
		m_primary   = NULL;
	}

	return AUI_ERRCODE_OK;
}

AUI_ERRCODE aui_SDLUI::CreateNativeScreen( BOOL useExclusiveMode )
{
	AUI_ERRCODE errcode = aui_SDL::InitCommon( useExclusiveMode );
	Assert( AUI_SUCCESS(errcode) );
	if ( !AUI_SUCCESS(errcode) ) return errcode;

	m_pixelFormat = aui_Surface::TransformBppToSurfacePixelFormat(m_bpp);

	// Windows are right now not resizable, the content is also be shrunken, which should not happen.
	uint32 sdl_flags = g_theProfileDB->IsWindowedMode() ? SDL_WINDOW_ALLOW_HIGHDPI /*| SDL_WINDOW_RESIZABLE*/ : SDL_WINDOW_FULLSCREEN_DESKTOP;
#if defined(__ANDROID__)
	// Always full screen: SDL then hides Android's status and navigation
	// bars (immersive mode); a swipe from the edge shows them for a moment.
	sdl_flags = SDL_WINDOW_FULLSCREEN_DESKTOP;
#endif

	// m_width and m_height are the interface's logical size; the screen surfaces
	// and the window are UIScale times larger (see doc/HIGHRES.md).
	sint32 const scale      = g_uiScale > 1 ? g_uiScale : 1;
	sint32 const realWidth  = m_width * scale;
	sint32 const realHeight = m_height * scale;

	// windowdisplay:<n> on the command line puts the window on another display.
	int windowPos = SDL_WINDOWPOS_CENTERED;
	if (g_windowDisplay >= 0 && g_windowDisplay < SDL_GetNumVideoDisplays())
	{
		windowPos = SDL_WINDOWPOS_CENTERED_DISPLAY(g_windowDisplay);
	}

	// A benchmark game (or a map tour or cursor check) runs next to other
	// work: do not take the keyboard focus.
	if (aibench_IsEnabled() || g_mapShots || g_cursorDumpFolder[0])
	{
		SDL_SetHint(SDL_HINT_WINDOW_NO_ACTIVATION_WHEN_SHOWN, "1");
	}

	// windowsize:<w>x<h> (testing): a window smaller than the real resolution,
	// e.g. a 4K game on a smaller display; the frame is scaled into it.
	bool const ownSize = g_theProfileDB->IsWindowedMode() && g_windowWidth > 0 && g_windowHeight > 0;

	// Automated runs draw into a hidden window, so nothing appears on the
	// player's screen (frame dumps read the game's own surfaces).
	if (g_hiddenWindow)
	{
		sdl_flags = (sdl_flags & ~SDL_WINDOW_FULLSCREEN_DESKTOP) | SDL_WINDOW_HIDDEN;
	}
	m_SDLWindow = SDL_CreateWindow("Call To Power 2", windowPos, windowPos,
	                               ownSize ? g_windowWidth : realWidth,
	                               ownSize ? g_windowHeight : realHeight, sdl_flags);

	if (!m_SDLWindow)
	{
		c3errors_FatalDialog("aui_SDLUI", "SDL window creation failed:\n%s\n", SDL_GetError());
	}

	if (g_theProfileDB->IsWindowedMode() && !ownSize)
		SDL_SetWindowMinimumSize(m_SDLWindow, 800 * scale, 600 * scale); // These numbers should be constants.

	m_SDLRenderer = SDL_CreateRenderer(m_SDLWindow, -1, 0);
	if (!m_SDLRenderer)
	{
		c3errors_FatalDialog("aui_SDLUI", "SDL renderer creation failed:\n%s\n", SDL_GetError());
	}

	// The game draws into a fixed-size image that SDL scales to the window.
	// Sharp scaling keeps pixels crisp (best at exact multiples, e.g. a
	// 1920x1080 game on a 3840x2160 screen); integer scaling only uses
	// whole-number factors, with a border if the screen is not a multiple.
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, g_theProfileDB->IsSharpScaling() ? "nearest" : "linear");
	// The logical size is the interface's, so SDL reports mouse positions in
	// interface pixels; the texture is the real size and is drawn 1:1 on a
	// screen of that size.
	SDL_RenderSetLogicalSize(m_SDLRenderer, m_width, m_height);
	SDL_RenderSetIntegerScale(m_SDLRenderer, g_theProfileDB->IsIntegerScaling() ? SDL_TRUE : SDL_FALSE);
	m_SDLTexture = SDL_CreateTexture(m_SDLRenderer, aui_SDLSurface::TransformSurfacePixelFormatToSDL(m_pixelFormat),
		SDL_TEXTUREACCESS_STREAMING, realWidth, realHeight);

	if (!m_SDLTexture)
	{
		c3errors_FatalDialog("aui_SDLUI", "SDL texture creation failed:\n%s\n", SDL_GetError());
	}
	ApplyScalingOptions();

	m_primary = new aui_SDLSurface(&errcode, realWidth, realHeight, m_bpp, NULL, TRUE);
	Assert( AUI_NEWOK(m_primary,errcode) );
	if ( !AUI_NEWOK(m_primary,errcode) ) return AUI_ERRCODE_MEMALLOCFAILED;
	m_primary->SetScale(scale);

	if(!m_secondary)
	{
		m_secondary = new aui_SDLSurface(&errcode, realWidth, realHeight, m_bpp, NULL, FALSE);
		Assert( AUI_NEWOK(m_secondary,errcode) );
		if ( !AUI_NEWOK(m_secondary,errcode) ) return AUI_ERRCODE_MEMALLOCFAILED;
		m_secondary->SetScale(scale);
	}

	m_pixelFormat = m_primary->PixelFormat();

	return AUI_ERRCODE_OK;
}

aui_SDLUI::~aui_SDLUI( void )
{
	if (m_SDLTexture) {
		SDL_DestroyTexture(m_SDLTexture);
		m_SDLTexture = NULL;
	}
	if (m_SDLRenderer) {
		SDL_DestroyRenderer(m_SDLRenderer);
		m_SDLRenderer = NULL;
	}
	if (m_SDLWindow) {
		SDL_DestroyWindow(m_SDLWindow);
		m_SDLWindow = NULL;
	}
}

AUI_ERRCODE aui_SDLUI::TearDownMouse(void)
{
	if (m_mouse) {
		m_mouse->GetAnimIndexes(&m_savedMouseAnimFirstIndex, &m_savedMouseAnimLastIndex);
		m_savedMouseAnimCurIndex = m_mouse->GetCurrentCursorIndex();
		m_savedMouseAnimDelay = (sint32)m_mouse->GetAnimDelay();

		if ( m_minimize || m_exclusiveMode )
		{
#if 0
			SetCursorPos( m_mouse->X(), m_mouse->Y() );
#endif
		}

		m_mouse->End();
		delete m_mouse;
		m_mouse = NULL;
	}

	return AUI_ERRCODE_OK;
}

AUI_ERRCODE aui_SDLUI::RestoreMouse(void)
{
	AUI_ERRCODE		auiErr;
	BOOL			exclusive = TRUE;

	aui_SDLMouse *mouse = new aui_SDLMouse( &auiErr, "CivMouse", exclusive );
	Assert(mouse != NULL);
	if ( !mouse ) return AUI_ERRCODE_MEMALLOCFAILED;

	delete m_mouse;
	m_mouse = mouse;

	m_mouse->SetAnimIndexes(m_savedMouseAnimFirstIndex, m_savedMouseAnimLastIndex);
	m_mouse->SetCurrentCursor(m_savedMouseAnimCurIndex);
	m_mouse->SetAnimDelay((uint32)m_savedMouseAnimDelay);

	auiErr = m_mouse->Start();
	Assert(auiErr == AUI_ERRCODE_OK);
	if ( auiErr != AUI_ERRCODE_OK ) return auiErr;

	if ( m_minimize || m_exclusiveMode )
	{
		POINT point;
		//GetCursorPos( &point );
		m_mouse->SetPosition( &point );
	}

	return AUI_ERRCODE_OK;
}

AUI_ERRCODE aui_SDLUI::AltTabOut( void )
{
	Assert(0);

	if(m_keyboard) m_keyboard->Unacquire();
	if ( m_joystick ) m_joystick->Unacquire();

	if (m_mouse)
	{
		if (g_exclusiveMode)
		{
			TearDownMouse();
		}
		else
		{
			main_RestoreTaskBar();

			if (!m_mouse->IsSuspended())
			{
				m_mouse->Suspend(FALSE);
				m_mouse->Unacquire();
			}
		}
	}

	if ( m_minimize || m_exclusiveMode )
	{
		DestroyNativeScreen();
	}

#if 0
	while ( ShowCursor( TRUE ) < 0 )
		;

	if ( m_minimize || m_exclusiveMode )
	{
		while ( !IsIconic( m_hwnd ) )
			::ShowWindow( m_hwnd, SW_MINIMIZE );
	}
#endif
	if (g_civApp)
	{
		g_civApp->SetInBackground(TRUE);
	}

	return AUI_ERRCODE_OK;
}

AUI_ERRCODE aui_SDLUI::AltTabIn( void )
{
	Assert(0);

	if ( !m_primary ) CreateNativeScreen( m_exclusiveMode );

#if 0
	if ( m_minimize || m_exclusiveMode )
		while ( GetForegroundWindow() != m_hwnd )
			::ShowWindow( m_hwnd, SW_RESTORE );
	::ShowWindow(m_hwnd, SW_SHOWMAXIMIZED);

	while ( ShowCursor( FALSE ) >= 0 )
		;

	if (g_exclusiveMode)
	{
		RestoreMouse();
	}
	else
	{
		if ( m_minimize || m_exclusiveMode )
		{
			POINT point;
			GetCursorPos( &point );
			m_mouse->SetPosition( &point );
		}

		if (m_mouse) {
			m_mouse->Acquire();
			m_mouse->Resume();
		}

		main_HideTaskBar();

		RECT clipRect = { 0, 0, m_width, m_height };
		ClipCursor(&clipRect);
	}
#endif
	if ( m_joystick ) m_joystick->Acquire();
	if (m_keyboard) m_keyboard->Acquire();

	if (g_civApp)
	{
		g_civApp->SetInBackground(FALSE);
	}

	return FlushDirtyList();
}

void aui_SDLUI::ApplyScalingOptions(void)
{
	if (m_SDLRenderer)
	{
		SDL_RenderSetIntegerScale(m_SDLRenderer,
			g_theProfileDB->IsIntegerScaling() ? SDL_TRUE : SDL_FALSE);
	}
	if (m_SDLTexture)
	{
		SDL_SetTextureScaleMode(m_SDLTexture,
			g_theProfileDB->IsSharpScaling() ? SDL_ScaleModeNearest : SDL_ScaleModeLinear);
	}
}

aui_MovieManager* aui_SDLUI::CreateMovieManager( void )
{
	Assert(m_SDLWindow);
	Assert(m_SDLRenderer);
	Assert(m_SDLTexture);
	int windowWidth;
	int windowHeight;
	SDL_GetWindowSize(m_SDLWindow, &windowWidth, &windowHeight);
	return new aui_SDLMovieManager(m_SDLRenderer, m_SDLTexture, windowWidth, windowHeight);
}

// framedump:<prefix> (testing): the frame at its real resolution, as a BMP.
void aui_SDLUI::DumpFrame()
{
	if (!g_frameDumpPrefix[0] || !m_primary) return;

	static int count = 0;
	char path[_MAX_PATH];
	snprintf(path, sizeof(path), "%s%03d.bmp", g_frameDumpPrefix, count++);

	SDL_Surface * frame = SDL_CreateRGBSurfaceWithFormatFrom(m_primary->Buffer(),
		m_primary->RealWidth(), m_primary->RealHeight(), 16, m_primary->Pitch(),
		g_is565Format ? SDL_PIXELFORMAT_RGB565 : SDL_PIXELFORMAT_RGB555);
	if (frame)
	{
		SDL_SaveBMP(frame, path);
		SDL_FreeSurface(frame);
	}
}

#if defined(__ANDROID__)
#include "aui_sdltouch.h"     // touch_GetPinch
#include "background.h"       // g_background: the map
extern Background * g_background;

static Uint32 s_frameShowStart = 0;   // frame rate log

// The map alone (the background window's surface) for a pinch: stretching
// the whole frame also stretched copies of the menus over the map.
static SDL_Texture *  s_pinchTexture  = NULL;
static SDL_Renderer * s_pinchRenderer = NULL;
static int            s_pinchWidth    = 0;
static int            s_pinchHeight   = 0;

// The game draws its screen several times in each pass of its main loop,
// and each time the whole frame went to the graphics chip: on a tablet
// about 130 times a second at 6 ms each, most of the game's time, for a
// screen that shows 60. A frame within k_MIN_SHOW_MS of the last is kept
// for the main loop to show (aui_sdlui_ShowPending).
static Uint32 const k_MIN_SHOW_MS   = 16;
static Uint32       s_lastShow      = 0;
static bool         s_showPending   = false;

void aui_sdlui_ShowPending()
{
	if (s_showPending && g_ui && SDL_GetTicks() - s_lastShow >= k_MIN_SHOW_MS)
	{
		g_ui->SDLDrawScreen();
	}
}
#endif

AUI_ERRCODE aui_SDLUI::SDLDrawScreen( void )
{
#if defined(__ANDROID__)
	{
		Uint32 const now = SDL_GetTicks();
		if (now - s_lastShow < k_MIN_SHOW_MS && !m_frameDumpRequested)
		{
			s_showPending = true;
			return AUI_ERRCODE_OK;
		}
		s_lastShow    = now;
		s_showPending = false;
	}
#endif
	Assert(m_primary);
	Assert(m_SDLTexture);
	Assert(m_SDLRenderer);
	int errcode;
#if defined(__ANDROID__)
	s_frameShowStart = SDL_GetTicks();
#endif
	errcode= SDL_UpdateTexture(m_SDLTexture, NULL, m_primary->Buffer(), m_primary->Pitch());
	if (m_frameDumpRequested)
	{
		m_frameDumpRequested = false;
		DumpFrame();
	}
#if !defined(WIN32)
	// VS claims std::cerr is not there even so the right file is included
	if (errcode < 0) std::cerr << "SDL error: " << SDL_GetError() << std::endl;
#endif
	errcode= SDL_RenderClear(m_SDLRenderer);
#if !defined(WIN32)
	if (errcode < 0) std::cerr << "SDL error: " << SDL_GetError() << std::endl;
#endif
#if defined(__ANDROID__)
	float pinchScale, pinchX, pinchY;
	if (touch_GetPinch(pinchScale, pinchX, pinchY))
	{
		// Two fingers pinching: the frame stretched around the point between
		// them, then the interface windows over it at their own size, so only
		// the map follows the fingers (the zoom level changes on release).
		// Draw positions are in interface pixels (the renderer's logical
		// size); the texture is UIScale times larger.
		sint32 const scale = g_uiScale > 1 ? g_uiScale : 1;
		float const fx = pinchX;
		float const fy = pinchY;

		aui_Surface * mapSurface = g_background ? g_background->TheSurface() : NULL;
		if (mapSurface && mapSurface->Buffer())
		{
			// The map's own picture, stretched with its window around the
			// point between the fingers.
			int const textureWidth  = int(mapSurface->Width());
			int const textureHeight = int(mapSurface->Height());
			if (!s_pinchTexture || s_pinchRenderer != m_SDLRenderer ||
			    s_pinchWidth != textureWidth || s_pinchHeight != textureHeight)
			{
				if (s_pinchTexture && s_pinchRenderer == m_SDLRenderer) SDL_DestroyTexture(s_pinchTexture);
				s_pinchTexture  = SDL_CreateTexture(m_SDLRenderer,
					aui_SDLSurface::TransformSurfacePixelFormatToSDL(m_pixelFormat),
					SDL_TEXTUREACCESS_STREAMING, textureWidth, textureHeight);
				s_pinchRenderer = m_SDLRenderer;
				s_pinchWidth    = textureWidth;
				s_pinchHeight   = textureHeight;
			}
		}

		if (mapSurface && mapSurface->Buffer() && s_pinchTexture)
		{
			SDL_UpdateTexture(s_pinchTexture, NULL, mapSurface->Buffer(), mapSurface->Pitch());
			float const bx = float(g_background->X());
			float const by = float(g_background->Y());
			SDL_Rect stretched;
			stretched.x = int(fx + (bx - fx) * pinchScale);
			stretched.y = int(fy + (by - fy) * pinchScale);
			stretched.w = int(g_background->Width()  * pinchScale);
			stretched.h = int(g_background->Height() * pinchScale);
			errcode = SDL_RenderCopy(m_SDLRenderer, s_pinchTexture, NULL, &stretched);
		}
		else
		{
			SDL_Rect stretched;
			stretched.x = int(fx - fx * pinchScale);
			stretched.y = int(fy - fy * pinchScale);
			stretched.w = int(m_width  * pinchScale);
			stretched.h = int(m_height * pinchScale);
			errcode = SDL_RenderCopy(m_SDLRenderer, m_SDLTexture, NULL, &stretched);
		}

		for (size_t i = 0; i < NumChildren(); ++i)
		{
			aui_Region * window = GetChildByIndex(i);
			if (!window || window->IsHidden() || window == static_cast<aui_Region *>(g_background)) continue;

			SDL_Rect const target = { int(window->X()), int(window->Y()), int(window->Width()), int(window->Height()) };
			SDL_Rect const source = { target.x * scale, target.y * scale, target.w * scale, target.h * scale };
			SDL_RenderCopy(m_SDLRenderer, m_SDLTexture, &source, &target);
		}
	}
	else
#endif
	errcode= SDL_RenderCopy(m_SDLRenderer, m_SDLTexture, NULL, NULL);
#if !defined(WIN32)
	if (errcode < 0) std::cerr << "SDL error: " << SDL_GetError() << std::endl;
#endif
	SDL_RenderPresent(m_SDLRenderer);

#if defined(__ANDROID__)
	// Frame rate log (stdout.txt): every two seconds the frames shown, the
	// time between them and the part of it spent here (upload and show).
	{
		static Uint32 s_periodStart = 0;
		static Uint32 s_lastFrame   = 0;
		static Uint32 s_frames      = 0;
		static Uint32 s_showMs      = 0;
		static Uint32 s_longestMs   = 0;
		Uint32 const now = SDL_GetTicks();
		if (s_lastFrame)
		{
			Uint32 const gap = now - s_lastFrame;
			if (gap > s_longestMs) s_longestMs = gap;
		}
		s_lastFrame = now;
		++s_frames;
		s_showMs += now - s_frameShowStart;
		if (!s_periodStart) s_periodStart = now;
		if (now - s_periodStart >= 2000)
		{
			printf("frames: %.1f per second, %.1f ms apart (longest %u ms), %.1f ms of each showing it\n",
			       s_frames * 1000.0 / (now - s_periodStart),
			       (now - s_periodStart) / double(s_frames), s_longestMs,
			       s_showMs / double(s_frames));
			s_periodStart = now;
			s_frames      = 0;
			s_showMs      = 0;
			s_longestMs   = 0;
		}
	}
#endif

	if (errcode < 0)
		return AUI_ERRCODE_SURFACEFAILURE;
	else
		return AUI_ERRCODE_OK;
}

AUI_ERRCODE aui_SDLUI::ChangeSize(sint32 width, sint32 height)
{
	AUI_ERRCODE errcode = AUI_ERRCODE_OK;

	// Something needs to be done here so that the screen content is not shrunken.
/*
	m_width  = width;
	m_height = height;

	g_ScreenWidth  = width;
	g_ScreenHeight = height;

	delete m_primary;
	m_primary = new aui_SDLSurface(&errcode, m_width, m_height, m_bpp, NULL, TRUE);
	Assert(AUI_NEWOK(m_primary, errcode));
	if (!AUI_NEWOK(m_primary, errcode)) return AUI_ERRCODE_MEMALLOCFAILED;

	delete m_secondary;
	m_secondary = new aui_SDLSurface(&errcode, m_width, m_height, m_bpp, NULL, FALSE);
		Assert(AUI_NEWOK(m_secondary, errcode));
		if (!AUI_NEWOK(m_secondary, errcode)) return AUI_ERRCODE_MEMALLOCFAILED;

	m_pixelFormat = m_primary->PixelFormat();
*/
	Invalidate(NULL);

	return AUI_ERRCODE_OK;
}
#endif  // __AUI_USE_SDL__

