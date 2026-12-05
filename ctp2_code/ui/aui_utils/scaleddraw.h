//----------------------------------------------------------------------------
//
// Project      : Call To Power 2
// File type    : C++ header
// Description  : Lets 1x pixel drawing code draw on surfaces with a UI scale
//
//----------------------------------------------------------------------------
//
// On a surface with a scale above 1 (see aui_Surface::Scale), coordinates are
// logical but the pixels are real. Rather than teach every piece of pixel
// drawing code about the scale, ScaledDraw lets it draw at 1x on a stand-in
// surface that starts as a reduced copy of the real one; afterwards every
// pixel it changed is written back as a scale x scale block. Lines, frames
// and bevels therefore keep their original look, while anything they did not
// touch (such as text drawn at full resolution) stays sharp.
//
// Usage, at the top of a function that draws on surf (a pointer variable):
//
//     ScaledDraw scaledDraw(surf, areaTheCodeDrawsIn);
//
// surf then points at the stand-in (locked only if asked, see below) until the end of the
// scope. With a scale of 1 nothing happens.
//
//----------------------------------------------------------------------------

#if defined(HAVE_PRAGMA_ONCE)
#pragma once
#endif

#ifndef SCALEDDRAW_H__
#define SCALEDDRAW_H__

#include <algorithm>
#include <vector>

#include "aui_surface.h"

class ScaledDraw
{
public:
	// surf: replaced by the stand-in while this object lives.
	// footprint: logical area the primitive draws in; generous is fine.
	// lockStandIn: lock the stand-in for its whole life, for code that expects
	// its caller to have locked the surface (the primitives_Clipped* functions).
	// Leave it false for code that locks the surface itself: a second lock of
	// a plain aui_Surface waits forever.
	ScaledDraw(aui_Surface *& surf, RECT footprint, bool lockStandIn = false)
	:	m_real(NULL), m_standIn(NULL), m_standInBuffer(NULL)
	{
		if (!surf || surf->Scale() <= 1 || surf->BytesPerPixel() != 2) return;

		m_area.left   = std::max<sint32>(footprint.left, 0);
		m_area.top    = std::max<sint32>(footprint.top, 0);
		m_area.right  = std::min<sint32>(footprint.right, surf->Width());
		m_area.bottom = std::min<sint32>(footprint.bottom, surf->Height());
		if (m_area.left >= m_area.right || m_area.top >= m_area.bottom)
		{
			// Nothing visible: draw on a stand-in anyway, so nothing
			// lands in the real surface at the wrong scale.
			SetRect(&m_area, 0, 0, 0, 0);
		}

		sint32 const w = surf->Width();
		sint32 const h = surf->Height();
		if (Buffer().size() < size_t(w * h)) Buffer().resize(w * h);

		AUI_ERRCODE errcode;
		m_standIn = new aui_Surface(&errcode, w, h, 16, w * 2, (uint8 *)&Buffer()[0]);
		if (!AUI_SUCCESS(errcode))
		{
			delete m_standIn;
			m_standIn = NULL;
			return;
		}
		m_standIn->SetChromaKey(surf->GetChromaKey());

		m_real = surf;
		if (!Transfer(false))
		{
			delete m_standIn;
			m_standIn = NULL;
			m_real    = NULL;
			return;
		}
		if (lockStandIn)
		{
			m_standIn->Lock(NULL, &m_standInBuffer, 0);
		}
		surf = m_standIn;
	}

	~ScaledDraw()
	{
		if (m_real) Transfer(true);
		if (m_standIn && m_standInBuffer) m_standIn->Unlock(m_standInBuffer);
		delete m_standIn;
	}

private:
	static std::vector<uint16> & Buffer()
	{
		static std::vector<uint16> s_buffer;
		return s_buffer;
	}

	// back == false: reduce the real pixels into the stand-in.
	// back == true:  write the pixels the primitive changed back, enlarged.
	bool Transfer(bool back)
	{
		if (m_area.left >= m_area.right) return true;

		uint16 *   base   = (uint16 *)m_real->Buffer();
		bool const locked = base != NULL;
		if (!locked && m_real->Lock(NULL, (LPVOID *)&base, 0) != AUI_ERRCODE_OK)
			return false;

		sint32 const s      = m_real->Scale();
		sint32 const pitch  = m_real->Pitch() / 2;
		sint32 const w      = m_real->Width();
		uint16 *     reduced  = &Buffer()[0];

		for (sint32 y = m_area.top; y < m_area.bottom; ++y)
		{
			uint16 * realRow  = base + (y * s) * pitch;
			uint16 * smallRow = reduced + y * w;
			for (sint32 x = m_area.left; x < m_area.right; ++x)
			{
				uint16 * block = realRow + x * s;
				if (!back)
				{
					smallRow[x] = *block;
				}
				else if (smallRow[x] != *block)
				{
					uint16 const p = smallRow[x];
					for (sint32 dy = 0; dy < s; ++dy)
					{
						std::fill(block + dy * pitch, block + dy * pitch + s, p);
					}
				}
			}
		}

		if (!locked) m_real->Unlock(base);
		return true;
	}

	aui_Surface * m_real;
	aui_Surface * m_standIn;
	LPVOID        m_standInBuffer;
	RECT          m_area;
};

// The real pixels of a surface with a UI scale, as a surface of scale 1, for
// drawing HD art (made at the surface's scale) pixel for pixel with 1x
// drawing code: coordinates on it are real pixels (logical x Scale()).
// Surface() is NULL when the surface has no scale above 1 or can't be locked.
// lockView: lock the view for its whole life, for code that expects its
// caller to have locked the surface (see ScaledDraw).
class RealPixels
{
public:
	RealPixels(aui_Surface * surf, bool lockView = false)
	:	m_real(NULL), m_base(NULL), m_view(NULL), m_viewBuffer(NULL), m_lockedReal(false)
	{
		if (!surf || surf->Scale() <= 1 || surf->BytesPerPixel() != 2) return;

		m_base = surf->Buffer();
		if (!m_base)
		{
			LPVOID base = NULL;
			if (surf->Lock(NULL, &base, 0) != AUI_ERRCODE_OK || !base) return;
			m_base       = (uint8 *)base;
			m_lockedReal = true;
		}
		m_real = surf;

		AUI_ERRCODE errcode;
		m_view = new aui_Surface(&errcode, surf->RealWidth(), surf->RealHeight(), 16, surf->Pitch(), m_base);
		if (!AUI_SUCCESS(errcode))
		{
			delete m_view;
			m_view = NULL;
			return;
		}
		m_view->SetChromaKey(surf->GetChromaKey());
		if (lockView)
		{
			m_view->Lock(NULL, &m_viewBuffer, 0);
		}
	}

	~RealPixels()
	{
		if (m_view && m_viewBuffer) m_view->Unlock(m_viewBuffer);
		delete m_view;
		if (m_lockedReal) m_real->Unlock(m_base);
	}

	aui_Surface * Surface() const { return m_view; }

private:
	aui_Surface * m_real;
	uint8 *       m_base;
	aui_Surface * m_view;
	LPVOID        m_viewBuffer;
	bool          m_lockedReal;
};

#endif
