//----------------------------------------------------------------------------
//
// Project      : Call To Power 2
// File type    : C++ header
// Description  : Lets the map draw its labels at the interface's size
//
//----------------------------------------------------------------------------
//
// The map draws in map pixels, which the display factor D enlarges on the
// way to the screen (see TiledMap::MapToLogical). Labels drawn into the map
// (city names and their boxes, population, production, chat, army names)
// should keep the size they have on the interface instead: one logical
// interface pixel is S / D map pixels (S = UIScale), the *label scale*.
//
// MapLabelCanvas gives label code a surface in *label pixels* (logical
// interface pixels), standing for a map surface:
//
// - S == D (label scale 1, among them UIScale 1 at D = 1, the default view):
//   the map surface itself. Nothing changes.
// - S > D (UIScale 2 at D = 1, the full detail zoomed out levels): a view of
//   the map surface's pixels with a UI scale of S / D, like an interface
//   window at UIScale 2. Text is drawn natively from a font at twice the
//   point size; lines, frames and icons go through ScaledDraw (enlarged);
//   PaintRect and ShadowRect work on the map pixels directly, so the map
//   under a label box and the text under a fog shadow stay sharp.
// - D > S (the enlarged closest levels): a stand-in surface D / S times the
//   size of the map surface, started as an enlarged copy of the map; the
//   labels are drawn on it at their normal size, and at the end every map
//   pixel whose block of stand-in pixels changed gets the block's average.
//   The labels come out at their normal size once the map is enlarged,
//   anti-aliased but softer than on the interface.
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
	MapLabelCanvas(aui_Surface * mapSurface, sint32 uiScale, sint32 displayFactor)
	:
		m_map       (mapSurface),
		m_up        (1),
		m_down      (1),
		m_surface   (mapSurface),
		m_mapBase   (NULL),
		m_mapLocked (false),
		m_own       (NULL),
		m_ownBase   (NULL),
		m_begun     (false)
	{
		if (uiScale > displayFactor && displayFactor > 0)
		{
			m_up = uiScale / displayFactor;
		}
		else if (displayFactor > uiScale && uiScale > 0)
		{
			m_down = displayFactor / uiScale;
		}

		// Until Begin, only the map surface itself can be drawn on, at label
		// scale 1.
		if (!IsDirect()) m_surface = NULL;

		SetRect(&m_area, 0, 0, 0, 0);
	}

	~MapLabelCanvas() { End(); }

	// Label pixels are map pixels (label scale 1).
	bool IsDirect() const { return m_up == 1 && m_down == 1; }

	// Map pixels -> label pixels (rounded down).
	sint32 ToLabel(sint32 v) const
	{
		if (m_up > 1)   return FloorDiv(v, m_up);
		if (m_down > 1) return v * m_down;
		return v;
	}

	// Label pixels -> map pixels, rounded down or up.
	sint32 ToMapFloor(sint32 v) const
	{
		if (m_up > 1)   return v * m_up;
		if (m_down > 1) return FloorDiv(v, m_down);
		return v;
	}
	sint32 ToMapCeil(sint32 v) const
	{
		if (m_down > 1) return FloorDiv(v + m_down - 1, m_down);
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
	sint32 Width() const  { return m_map ? ToLabel(m_map->Width())  : 0; }
	sint32 Height() const { return m_map ? ToLabel(m_map->Height()) : 0; }

	// Prepares the label surface. footprint: the label pixels the drawing may
	// touch (generous is fine; NULL for all). Only needed by the reduced
	// (D > S) mode, which copies that area to the stand-in and back.
	// At label scale 1 nothing happens: the map surface is used as it is,
	// locked or not as the caller left it. Otherwise the map surface must
	// not be locked by someone else.
	bool Begin(const RECT * footprint = NULL)
	{
		if (m_begun) return m_surface != NULL;
		m_begun = true;

		if (!m_map) { m_surface = NULL; return false; }
		if (IsDirect()) return true;

		m_surface = NULL;
		// The map's surfaces are in map pixels, without a UI scale.
		if (m_map->BytesPerPixel() != 2 || m_map->Scale() != 1) return false;

		m_mapBase = m_map->Buffer();
		if (!m_mapBase)
		{
			if (m_map->Lock(NULL, (LPVOID *)&m_mapBase, 0) != AUI_ERRCODE_OK || !m_mapBase)
			{
				m_mapBase = NULL;
				return false;
			}
			m_mapLocked = true;
		}

		AUI_ERRCODE errcode = AUI_ERRCODE_OK;
		sint32 const w = m_map->Width();
		sint32 const h = m_map->Height();

		if (m_up > 1)
		{
			// A view of the map's pixels with a UI scale.
			m_own = new aui_Surface(&errcode, w, h, 16, m_map->Pitch(), m_mapBase);
			if (!AUI_SUCCESS(errcode)) { Release(); return false; }
			m_own->SetScale(m_up);
		}
		else
		{
			sint32 const bigW = w * m_down;
			sint32 const bigH = h * m_down;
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

	// Finishes the drawing: in the reduced mode, writes the changed pixels
	// back into the map. Called by the destructor.
	void End()
	{
		if (!m_begun || IsDirect()) return;

		if (m_own && m_down > 1 && m_surface)
		{
			Transfer(true);
		}

		Release();
		m_surface = NULL;
	}

	// The surface to draw the labels on, in label pixels (NULL if Begin failed).
	aui_Surface * Surface() const { return m_surface; }

	// primitives_ClippedPaintRect16 (rect inclusive) and
	// primitives_ClippedPaint16 in label pixels.
	void PaintRect(const RECT & rect, Pixel16 color, uint8 alpha = pixelutils_OPAQUE)
	{
		if (!m_surface) return;

		if (m_up > 1)
		{
			RECT real =
			{
				rect.left * m_up,
				rect.top * m_up,
				rect.right * m_up + m_up - 1,
				rect.bottom * m_up + m_up - 1
			};
			primitives_ClippedPaintRect16(*m_map, real, color, alpha);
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

		if (m_up > 1)
		{
			RECT real = { rect.left * m_up, rect.top * m_up, rect.right * m_up, rect.bottom * m_up };
			primitives_ClippedShadowRect16(*m_map, real);
		}
		else
		{
			primitives_ClippedShadowRect16(*m_surface, rect);
		}
	}

private:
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

		if (m_mapLocked && m_mapBase) m_map->Unlock(m_mapBase);
		m_mapLocked = false;
		m_mapBase   = NULL;
	}

	// Reduced mode. back == false: enlarge the map's area into the stand-in.
	// back == true: give every map pixel whose block changed the block's
	// average.
	void Transfer(bool back)
	{
		if (m_area.left >= m_area.right) return;

		sint32 const    f        = m_down;
		sint32 const    mapPitch = m_map->Pitch() / 2;
		sint32 const    bigPitch = m_map->Width() * f;
		uint16 *        mapBase  = (uint16 *)m_mapBase;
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

	aui_Surface *   m_map;       // the map surface, map pixels, scale 1
	sint32          m_up;        // label scale S / D when above 1
	sint32          m_down;      // D / S when the label scale is below 1
	aui_Surface *   m_surface;   // what labels are drawn on
	uint8 *         m_mapBase;
	bool            m_mapLocked;
	aui_Surface *   m_own;       // the view (m_up) or stand-in (m_down)
	LPVOID          m_ownBase;
	RECT            m_area;      // reduced mode: map pixels copied to the stand-in
	bool            m_begun;
};

#endif
