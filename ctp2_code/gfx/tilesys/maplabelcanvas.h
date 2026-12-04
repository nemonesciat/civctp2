//----------------------------------------------------------------------------
//
// Project      : Call To Power 2
// File type    : C++ header
// Description  : Lets the map draw its labels at the interface's size
//
//----------------------------------------------------------------------------
//
// The map draws in map pixels, which the display factor D enlarges on the
// way to the screen (see TiledMap::MapToLogical). Labels on the map (city
// names and their boxes, population, production, chat, army names) should
// keep the size they have on the interface instead. They are laid out in
// *label pixels*, logical interface pixels: label = map pixels x D / S
// (S = UIScale).
//
// MapLabelCanvas gives label code a surface in label pixels. On a map
// surface (map pixels, scale 1):
//
// - S == D: the map surface itself. Nothing changes (UIScale 1 at D = 1).
// - S > D (UIScale 2 at D = 1, the full detail zoomed out levels): a view of
//   the map surface's pixels with a UI scale of S / D, like an interface
//   window at UIScale 2. Text is drawn natively from a font at twice the
//   point size; lines, frames and icons go through ScaledDraw (enlarged);
//   PaintRect and ShadowRect work on the real pixels directly, so the map
//   under a label box and the text under a fog shadow stay sharp.
// - D > S: a stand-in surface D / S times the size of the map surface,
//   started as an enlarged copy of the map; the labels are drawn on it at
//   their normal size, and at the end every map pixel whose block of
//   stand-in pixels changed gets the block's average (right size after
//   enlargement, but soft). The map labels themselves do not use this any
//   more when D > 1 (see the window below); only the cell text and the
//   scenario editor's start location labels do.
//
// On the background window (Window constructor), when D > 1: the window's
// surface is at the real resolution (scale S) and is drawn on after the map
// has been enlarged into it (TiledMap::PresentMix), in logical pixels, like
// an interface window: the labels come out crisp at every display factor.
// Drawn() collects what was drawn, for the window's dirty list and for
// clearing it again on the next present.
//
// Positions on the map convert with ToLabel (map -> label pixels), dirty
// rectangles back with ToMap (rounding outwards).
//
// Usage:
//     MapLabelCanvas canvas(mapSurface, uiScale, displayFactor);
//     if (canvas.Begin(&labelFootprint)) { draw on canvas.Surface() }
//     // the destructor (or End) finishes the drawing
//
//----------------------------------------------------------------------------

#if defined(HAVE_PRAGMA_ONCE)
#pragma once
#endif

#ifndef MAPLABELCANVAS_H__
#define MAPLABELCANVAS_H__

#include <algorithm>
#include <vector>

#include "aui_surface.h"
#include "pixelutils.h"
#include "primitives.h"

class MapLabelCanvas
{
public:
	// A canvas standing for a map surface (map pixels, scale 1).
	MapLabelCanvas(aui_Surface * mapSurface, sint32 uiScale, sint32 displayFactor)
	:
		m_target    (mapSurface),
		m_onWindow  (false),
		m_mode      (MODE_DIRECT),
		m_k         (1),
		m_cUp       (1),
		m_cDown     (1),
		m_surface   (NULL),
		m_real      (NULL),
		m_base      (NULL),
		m_locked    (false),
		m_own       (NULL),
		m_ownBase   (NULL),
		m_realView  (NULL),
		m_realBase  (NULL),
		m_width     (0),
		m_height    (0),
		m_begun     (false)
	{
		SetConversion(uiScale, displayFactor);

		if (m_cUp > 1)
		{
			m_mode = MODE_VIEW;
			m_k    = m_cUp;
		}
		else if (m_cDown > 1)
		{
			m_mode = MODE_STANDIN;
		}
		else
		{
			// Until Begin, and after, the map surface itself.
			m_surface = mapSurface;
		}

		SetRect(&m_area, 0, 0, 0, 0);

		if (mapSurface)
		{
			m_width  = ToLabel(mapSurface->Width());
			m_height = ToLabel(mapSurface->Height());
		}
	}

	// A canvas on the background window's surface (logical pixels, scale
	// uiScale), drawn on after the map's enlargement. width and height: the
	// logical part of the window the map covers.
	MapLabelCanvas(aui_Surface * windowSurface, sint32 uiScale, sint32 displayFactor, sint32 width, sint32 height)
	:
		m_target    (windowSurface),
		m_onWindow  (true),
		m_mode      (MODE_VIEW),
		m_k         (uiScale > 0 ? uiScale : 1),
		m_cUp       (1),
		m_cDown     (1),
		m_surface   (NULL),
		m_real      (NULL),
		m_base      (NULL),
		m_locked    (false),
		m_own       (NULL),
		m_ownBase   (NULL),
		m_realView  (NULL),
		m_realBase  (NULL),
		m_width     (width),
		m_height    (height),
		m_begun     (false)
	{
		SetConversion(uiScale, displayFactor);
		SetRect(&m_area, 0, 0, 0, 0);
	}

	~MapLabelCanvas() { End(); }

	// Label pixels are the map surface's pixels (label scale 1 on a map
	// surface).
	bool IsDirect() const { return m_mode == MODE_DIRECT; }
	bool OnWindow() const { return m_onWindow; }

	// Map pixels -> label pixels (rounded down).
	sint32 ToLabel(sint32 v) const
	{
		if (m_cUp > 1)   return FloorDiv(v, m_cUp);
		if (m_cDown > 1) return v * m_cDown;
		return v;
	}

	// Label pixels -> map pixels, rounded down or up.
	sint32 ToMapFloor(sint32 v) const
	{
		if (m_cUp > 1)   return v * m_cUp;
		if (m_cDown > 1) return FloorDiv(v, m_cDown);
		return v;
	}
	sint32 ToMapCeil(sint32 v) const
	{
		if (m_cDown > 1) return FloorDiv(v + m_cDown - 1, m_cDown);
		return ToMapFloor(v);
	}

	// A rectangle (right and bottom exclusive) in label pixels -> the map
	// pixels it touches, for dirty rectangles.
	RECT ToMap(const RECT & rect) const
	{
		RECT result =
		{
			ToMapFloor(rect.left),
			ToMapFloor(rect.top),
			ToMapCeil(rect.right),
			ToMapCeil(rect.bottom)
		};
		return result;
	}

	// The size of the label surface, valid before Begin.
	sint32 Width() const  { return m_width; }
	sint32 Height() const { return m_height; }

	// Prepares the label surface. footprint: the label pixels the drawing may
	// touch (generous is fine; NULL for all). Only the stand-in (D > S on a
	// map surface) uses it, copying that area to the stand-in and back.
	// Directly on a map surface nothing happens: it is used as it is, locked
	// or not as the caller left it. Otherwise the target must not be locked
	// by someone else.
	bool Begin(const RECT * footprint = NULL)
	{
		if (m_begun) return m_surface != NULL;
		m_begun = true;

		if (!m_target) { m_surface = NULL; return false; }
		if (IsDirect()) return true;

		m_surface = NULL;

		// Map surfaces are in map pixels without a UI scale; the window's
		// scale is the UI scale.
		sint32 const expectedScale = m_onWindow ? m_k : 1;
		if (m_target->BytesPerPixel() != 2 || m_target->Scale() != expectedScale) return false;

		m_base = m_target->Buffer();
		if (!m_base)
		{
			if (m_target->Lock(NULL, (LPVOID *)&m_base, 0) != AUI_ERRCODE_OK || !m_base)
			{
				m_base = NULL;
				return false;
			}
			m_locked = true;
		}

		AUI_ERRCODE errcode = AUI_ERRCODE_OK;
		sint32 w = m_target->RealWidth();
		sint32 h = m_target->RealHeight();
		if (m_onWindow)
		{
			// Only the part of the window the map covers: the labels are
			// clipped to it, as only that is presented again to clear them.
			w = std::min<sint32>(w, m_width * m_k);
			h = std::min<sint32>(h, m_height * m_k);
			if (w <= 0 || h <= 0) { Release(); return false; }
		}

		if (m_mode == MODE_VIEW)
		{
			// A view of the target's real pixels with the label's UI scale.
			m_own = new aui_Surface(&errcode, w, h, 16, m_target->Pitch(), m_base);
			if (!AUI_SUCCESS(errcode)) { Release(); return false; }
			m_own->SetScale(m_k);

			if (m_k > 1)
			{
				if (m_onWindow)
				{
					// The real pixels at scale 1, for PaintRect and ShadowRect.
					m_realView = new aui_Surface(&errcode, w, h, 16, m_target->Pitch(), m_base);
					if (!AUI_SUCCESS(errcode)) { Release(); return false; }
					if (m_realView->Lock(NULL, &m_realBase, 0) != AUI_ERRCODE_OK)
					{
						m_realBase = NULL;
						Release();
						return false;
					}
					m_real = m_realView;
				}
				else
				{
					m_real = m_target;
				}
			}
		}
		else
		{
			sint32 const f    = m_cDown;
			sint32 const bigW = w * f;
			sint32 const bigH = h * f;
			if (Buffer().size() < size_t(bigW) * size_t(bigH))
			{
				Buffer().resize(size_t(bigW) * size_t(bigH));
			}

			m_own = new aui_Surface(&errcode, bigW, bigH, 16, bigW * 2, (uint8 *)&Buffer()[0]);
			if (!AUI_SUCCESS(errcode)) { Release(); return false; }

			// The map pixels the labels may change.
			RECT area = { 0, 0, w, h };
			if (footprint)
			{
				RECT mapFootprint = ToMap(*footprint);
				InflateRect(&mapFootprint, 1, 1);
				area.left   = std::max<sint32>(area.left,   mapFootprint.left);
				area.top    = std::max<sint32>(area.top,    mapFootprint.top);
				area.right  = std::min<sint32>(area.right,  mapFootprint.right);
				area.bottom = std::min<sint32>(area.bottom, mapFootprint.bottom);
			}
			if (area.left >= area.right || area.top >= area.bottom)
			{
				SetRect(&area, 0, 0, 0, 0);
			}
			m_area = area;

			Transfer(false);
		}

		if (m_own->Lock(NULL, &m_ownBase, 0) != AUI_ERRCODE_OK)
		{
			m_ownBase = NULL;
			Release();
			return false;
		}

		m_surface = m_own;
		return true;
	}

	// Finishes the drawing: for the stand-in, writes the changed pixels back
	// into the map. Called by the destructor.
	void End()
	{
		if (!m_begun || IsDirect()) return;

		if (m_own && m_mode == MODE_STANDIN && m_surface)
		{
			Transfer(true);
		}

		Release();
		m_surface = NULL;
	}

	// The surface to draw the labels on, in label pixels (NULL if Begin failed).
	aui_Surface * Surface() const { return m_surface; }

	// On the window: records a rectangle (label pixels, right and bottom
	// exclusive) that was drawn on.
	void Drawn(const RECT & rect) { m_drawn.push_back(rect); }
	std::vector<RECT> const & DrawnRects() const { return m_drawn; }

	// primitives_ClippedPaintRect16 (rect inclusive) and
	// primitives_ClippedPaint16 in label pixels.
	void PaintRect(const RECT & rect, Pixel16 color, uint8 alpha = pixelutils_OPAQUE)
	{
		if (!m_surface) return;

		if (m_real)
		{
			RECT real =
			{
				rect.left * m_k,
				rect.top * m_k,
				rect.right * m_k + m_k - 1,
				rect.bottom * m_k + m_k - 1
			};
			primitives_ClippedPaintRect16(*m_real, real, color, alpha);
		}
		else
		{
			primitives_ClippedPaintRect16(*m_surface, rect, color, alpha);
		}
	}

	void Paint(sint32 x, sint32 y, sint32 width, sint32 height, Pixel16 color, uint8 alpha = pixelutils_OPAQUE)
	{
		RECT paintRect = { x, y, x + width - 1, y + height - 1 };
		PaintRect(paintRect, color, alpha);
	}

	// primitives_ClippedShadowRect16 (rect exclusive) in label pixels.
	void ShadowRect(const RECT & rect)
	{
		if (!m_surface) return;

		if (m_real)
		{
			RECT real = { rect.left * m_k, rect.top * m_k, rect.right * m_k, rect.bottom * m_k };
			primitives_ClippedShadowRect16(*m_real, real);
		}
		else
		{
			primitives_ClippedShadowRect16(*m_surface, rect);
		}
	}

private:
	enum Mode { MODE_DIRECT, MODE_VIEW, MODE_STANDIN };

	void SetConversion(sint32 uiScale, sint32 displayFactor)
	{
		if (uiScale > displayFactor && displayFactor > 0)
		{
			m_cUp = uiScale / displayFactor;
		}
		else if (displayFactor > uiScale && uiScale > 0)
		{
			m_cDown = displayFactor / uiScale;
		}
	}

	static sint32 FloorDiv(sint32 v, sint32 d)
	{
		return (v >= 0) ? (v / d) : -((-v + d - 1) / d);
	}

	static std::vector<uint16> & Buffer()
	{
		static std::vector<uint16> s_buffer;
		return s_buffer;
	}

	void Release()
	{
		if (m_own)
		{
			if (m_ownBase) m_own->Unlock(m_ownBase);
			delete m_own;
		}
		m_own     = NULL;
		m_ownBase = NULL;

		if (m_realView)
		{
			if (m_realBase) m_realView->Unlock(m_realBase);
			delete m_realView;
		}
		m_realView = NULL;
		m_realBase = NULL;
		m_real     = NULL;

		if (m_locked && m_base) m_target->Unlock(m_base);
		m_locked = false;
		m_base   = NULL;
	}

	// Stand-in. back == false: enlarge the map's area into the stand-in.
	// back == true: give every map pixel whose block changed the block's
	// average.
	void Transfer(bool back)
	{
		if (m_area.left >= m_area.right) return;

		sint32 const    f        = m_cDown;
		sint32 const    mapPitch = m_target->Pitch() / 2;
		sint32 const    bigPitch = m_target->RealWidth() * f;
		uint16 *        mapBase  = (uint16 *)m_base;
		uint16 *        bigBase  = &Buffer()[0];
		bool const      is565    = g_is565Format != 0;
		sint32 const    n        = f * f;

		for (sint32 y = m_area.top; y < m_area.bottom; ++y)
		{
			uint16 * mapRow = mapBase + y * mapPitch;
			uint16 * bigRow = bigBase + (y * f) * bigPitch;

			for (sint32 x = m_area.left; x < m_area.right; ++x)
			{
				uint16 * block = bigRow + x * f;

				if (!back)
				{
					uint16 const p = mapRow[x];
					for (sint32 dy = 0; dy < f; ++dy)
					{
						std::fill(block + dy * bigPitch, block + dy * bigPitch + f, p);
					}
					continue;
				}

				uint16 const p       = mapRow[x];
				bool         changed = false;
				for (sint32 dy = 0; dy < f && !changed; ++dy)
				{
					uint16 const * s = block + dy * bigPitch;
					for (sint32 dx = 0; dx < f; ++dx)
					{
						if (s[dx] != p) { changed = true; break; }
					}
				}
				if (!changed) continue;

				uint32 r = 0, g = 0, b = 0;
				for (sint32 dy = 0; dy < f; ++dy)
				{
					uint16 const * s = block + dy * bigPitch;
					for (sint32 dx = 0; dx < f; ++dx)
					{
						uint16 const q = s[dx];
						if (is565)
						{
							r += (q >> 11) & 0x1f;
							g += (q >> 5) & 0x3f;
						}
						else
						{
							r += (q >> 10) & 0x1f;
							g += (q >> 5) & 0x1f;
						}
						b += q & 0x1f;
					}
				}
				r = (r + n / 2) / n;
				g = (g + n / 2) / n;
				b = (b + n / 2) / n;

				mapRow[x] = is565 ? (uint16)((r << 11) | (g << 5) | b)
				                  : (uint16)((r << 10) | (g << 5) | b);
			}
		}
	}

	aui_Surface *       m_target;    // map surface (scale 1) or window surface (scale S)
	bool                m_onWindow;
	Mode                m_mode;
	sint32              m_k;         // view: real pixels per label pixel
	sint32              m_cUp;       // map -> label: divide by this (S > D)
	sint32              m_cDown;     // map -> label: multiply by this (D > S)
	aui_Surface *       m_surface;   // what labels are drawn on
	aui_Surface *       m_real;      // view with m_k > 1: the real pixels at scale 1
	uint8 *             m_base;      // the target's pixels
	bool                m_locked;
	aui_Surface *       m_own;       // the view or the stand-in
	LPVOID              m_ownBase;
	aui_Surface *       m_realView;  // on the window: m_real
	LPVOID              m_realBase;
	RECT                m_area;      // stand-in: map pixels copied to it
	sint32              m_width;     // label surface size
	sint32              m_height;
	bool                m_begun;
	std::vector<RECT>   m_drawn;     // on the window: rectangles drawn on
};

#endif
