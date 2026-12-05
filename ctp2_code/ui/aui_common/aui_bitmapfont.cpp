//----------------------------------------------------------------------------
//
// Project      : Call To Power 2
// File type    : C++ source
// Description  : Activision User Interface bitmap font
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
// _JAPANESE
// - Add provisions for handling SJIS characters.
//
// _MBCS
// _UNICODE
//
// _DEBUG
// - Generate debug version when set.
//
//----------------------------------------------------------------------------
//
// Modifications from the original Activision code:
//
//  fixed for japanese by t.s. 2003.12
//
//  fix
//      AUI_ERRCODE aui_BitmapFont::RenderLine
//      aui_BitmapFont::GlyphInfo *aui_BitmapFont::GetGlyphInfo( MBCHAR c )
//      AUI_ERRCODE aui_BitmapFont::DrawString
//      BOOL aui_BitmapFont::TruncateString( MBCHAR *name, sint32 width )
//
//  add
//      aui_BitmapFont::GlyphInfo *aui_BitmapFont::GetGlyphInfo2( MBCHAR *c )
//
// - Initialized local variables. (Sep 9th 2005 Martin Gühmann)
// - Standardized code (May 21th 2006 Martin Gühmann)
// - At UIScale > 1, lines laid out in real pixels with the advances of the
//   font drawn; scaled fonts at exactly scale x the pixels per em; kerning;
//   glyphs rendered oversampled for 65 levels of anti-aliasing (overhaul,
//   2026, see doc/HIGHRES.md, Text).
//
//----------------------------------------------------------------------------

#include "c3.h"
#include "aui_bitmapfont.h"

#include <algorithm>
#include "aui_blitter.h"
#include "aui_surface.h"
#include "aui_pixel.h"
#include "aui_rectangle.h"
#include "aui_ui.h"
#include <locale.h>

#if defined(_JAPANESE)
#include "japanese.h"
#endif

extern sint32 g_uiScale;   // civ3_main.cpp: real pixels per interface pixel

namespace
{
    bool    SUPPORT_MBCS      = false;
    bool    SUPPORT_UNICODE   = false;

    // Glyphs are rendered at k_OVERSAMPLE times their size (FreeType 1 adds
    // its own 2 x 2 for gray levels, so 8 x 8 samples per pixel) and averaged
    // down: 65 levels of coverage instead of FreeType 1's 5.
    const sint32 k_OVERSAMPLE = 4;

    // Divisions rounding down and up, for negative values too.
    inline sint32 FloorDiv( sint32 a, sint32 b )
    {
        return ( a >= 0 ) ? a / b : -( ( -a + b - 1 ) / b );
    }
    inline sint32 CeilDiv( sint32 a, sint32 b )
    {
        return -FloorDiv( -a, b );
    }

    inline uint16 ReadU16( const uint8 *p )
    {
        return uint16( ( p[0] << 8 ) | p[1] );
    }
}

sint32      aui_BitmapFont::s_bitmapFontRefCount    = 0;
TT_Engine   aui_BitmapFont::s_ttEngine              = { NULL };

aui_BitmapFont::aui_BitmapFont(
	AUI_ERRCODE *retval,
	const MBCHAR *descriptor )
	:
	aui_Base()
{
	*retval = InitCommon( descriptor );
	Assert( AUI_SUCCESS(*retval) );
}


void aui_BitmapFont::AttributesToDescriptor(
	MBCHAR out[ k_AUI_BITMAPFONT_MAXDESCLEN + 1 ],
	const MBCHAR * ttffile,
	sint32 pointSize,
	sint32 bold,
	sint32 italic )
{
	sprintf(
		out,
		"%s|%d|%d|%d",
		ttffile,
		pointSize,
		bold,
		italic );
}


void aui_BitmapFont::DescriptorToAttributes(
	const MBCHAR * in,
	MBCHAR ttffile[ MAX_PATH + 1 ],
	sint32 *pointSize,
	sint32 *bold,
	sint32 *italic )
{
	sscanf(
		in,
		"%[^\t\n|]|%d|%d|%d",
		ttffile,
		pointSize,
		bold,
		italic );
}


AUI_ERRCODE aui_BitmapFont::InitCommon( const MBCHAR *descriptor )
{
	AUI_ERRCODE errcode = SetFilename( descriptor );
	Assert( AUI_SUCCESS(errcode) );
	if ( !AUI_SUCCESS(errcode) ) return errcode;

	memset( m_ttffile, '\0', sizeof( m_ttffile ) );
	m_pointSize = 0;
	m_bold = 0;
	m_italic = 0;

	DescriptorToAttributes(
		m_descriptor,
		m_ttffile,
		&m_pointSize,
		&m_bold,
		&m_italic );

#if defined(_MBCS)
    Assert(SUPPORT_MBCS);
#endif
#if defined(_UNICODE)
    Assert(SUPPORT_UNICODE);
#endif

	memset( m_glyphs, 0, sizeof( m_glyphs ) );
	memset( m_scaledFonts, 0, sizeof( m_scaledFonts ) );
	memset( m_kernLeft, 0, sizeof( m_kernLeft ) );
	m_curOffset = 0;
	m_cellPad = 0;
	m_ppem = 0;
	m_maxHeight = 0;
	m_baseLine = 0;
	m_lineSkip = 0;
	m_tabSkip = -1;

	m_ttFace.z = NULL;
	m_ttInstance.z = NULL;
	m_ttCharMap.z = NULL;

	memset( &m_ttFaceProperties, 0, sizeof( m_ttFaceProperties ) );
	memset( &m_ttInstanceMetrics, 0, sizeof( m_ttInstanceMetrics ) );

	m_surfaceList = new tech_WLList<aui_Surface *>;
	Assert( m_surfaceList != NULL );
	if ( !m_surfaceList ) return AUI_ERRCODE_MEMALLOCFAILED;

	if ( !s_bitmapFontRefCount++ )
	{
		sint32 error = TT_Init_FreeType(&s_ttEngine);
		Assert( error == 0 );
		if ( error ) return AUI_ERRCODE_HACK;

		// Linear: the levels are averaged again (RasterizeGlyph).
		static uint8 palette[ 5 ]=
		{
			0,
			64,
			128,
			191,
			255
		};

		error = TT_Set_Raster_Gray_Palette(s_ttEngine, palette );
		Assert( error == 0 );
		if ( error ) return AUI_ERRCODE_HACK;

#ifdef WIN32
		static MBCHAR fontdir[ MAX_PATH + 1 ];
		sint32 last = GetWindowsDirectory( fontdir, MAX_PATH ) - 1;
		if (last > 1)
		{
			if ( fontdir[ last ] == FILE_SEPC )
				fontdir[ last ] = '\0';

			strcat( fontdir, FILE_SEP "fonts" );

			g_ui->GetBitmapFontResource()->AddSearchPath( fontdir );
		}
#endif // WIN32
	}
	return AUI_ERRCODE_OK;
}


aui_BitmapFont::~aui_BitmapFont()
{
	Unload();

	delete m_surfaceList;

	if ( !--s_bitmapFontRefCount )
	{
		if (s_ttEngine.z)
		{
			TT_Done_FreeType(s_ttEngine);
			s_ttEngine.z = NULL;
		}
	}
}


AUI_ERRCODE aui_BitmapFont::SetFilename( const MBCHAR * descriptor )
{
	memset( m_descriptor, '\0', sizeof( m_descriptor ) );

	if ( !descriptor ) return AUI_ERRCODE_INVALIDPARAM;

	strncpy( m_descriptor, descriptor, MAX_PATH );

	return AUI_ERRCODE_OK;
}


AUI_ERRCODE aui_BitmapFont::Load( void )
{

	Unload();

	static MBCHAR fullPath[ MAX_PATH + 1 ];
	if ( g_ui->GetBitmapFontResource()->FindFile( fullPath, m_ttffile ) )
		strncpy( m_ttffile, fullPath, MAX_PATH );
	else if (g_civPaths->FindFile(C3DIR_FONTS, m_ttffile, fullPath, TRUE)) // try C3DIR_FONTS if GetBitmapFontResource fails (e.g. is not yet available)
		strncpy( m_ttffile, fullPath, MAX_PATH );

#ifdef __linux__
	sint32 error = TT_Open_Face(s_ttEngine, CI_FixName(m_ttffile), &m_ttFace);
#else
	sint32 error = TT_Open_Face(s_ttEngine, m_ttffile, &m_ttFace);
#endif
	Assert( error == 0 );
	if ( error ) { fprintf(stderr, "Font %s (%s) failled\n", m_ttffile, fullPath); return AUI_ERRCODE_HACK;}

	error = TT_Get_Face_Properties( m_ttFace, &m_ttFaceProperties );
	Assert( error == 0 );
	if ( error ) return AUI_ERRCODE_HACK;

	error = TT_New_Instance( m_ttFace, &m_ttInstance );
	Assert( error == 0 );
	if ( error ) return AUI_ERRCODE_HACK;

	uint16 dpi = 96;
	error = TT_Set_Instance_Resolutions( m_ttInstance, dpi, dpi );
	Assert( error == 0 );
	if ( error ) return AUI_ERRCODE_HACK;


	uint16 n = m_ttFaceProperties.num_CharMaps;
	Assert( n != 0 );
	if ( !n ) return AUI_ERRCODE_HACK;

	uint16 i;
	for (i = 0; i < n; i++ )
	{
		uint16 platform, encoding;
		TT_Get_CharMap_ID( m_ttFace, i, &platform, &encoding );
		if ( ( platform == 3 && encoding == 1 )
		||   ( platform == 0 && encoding == 0 ) )
		{
			error = TT_Get_CharMap( m_ttFace, i, &m_ttCharMap );
			Assert( error == 0 );
			if ( error )
				return AUI_ERRCODE_HACK;
			else
				break;
		}
	}

	Assert( i != n );
	if ( i == n ) return AUI_ERRCODE_HACK;

	SetPointSize( m_pointSize );

	return AUI_ERRCODE_OK;
}


AUI_ERRCODE aui_BitmapFont::Unload( void )
{
	for (size_t i = 0; i < k_MAX_SCALED_FONTS; ++i)
	{
		delete m_scaledFonts[i];
		m_scaledFonts[i] = NULL;
	}

	for ( size_t i = m_surfaceList->L(); i; i-- )
		delete m_surfaceList->RemoveHead();

	memset( m_glyphs, 0, sizeof( m_glyphs ) );
	m_curOffset = 0;
	m_kerning.clear();
	memset( m_kernLeft, 0, sizeof( m_kernLeft ) );

	if ( m_ttFace.z )
	{
		TT_Close_Face( m_ttFace );
		m_ttFace.z = NULL;
		m_ttInstance.z = NULL;
		m_ttCharMap.z = NULL;
	}

	return AUI_ERRCODE_OK;
}


AUI_ERRCODE aui_BitmapFont::SetTTFFile( const MBCHAR * ttffile )
{

	Assert( !IsLoaded() );
	if ( IsLoaded() ) return AUI_ERRCODE_HACK;

	memset( m_ttffile, '\0', sizeof( m_ttffile ) );

	if ( !ttffile ) return AUI_ERRCODE_INVALIDPARAM;

	strncpy( m_ttffile, ttffile, MAX_PATH );

	return AUI_ERRCODE_OK;
}


AUI_ERRCODE aui_BitmapFont::SetPointSize( sint32 pointSize )
{

// diabled because SetPointSize needed in linux debug version before m_surfaceList is populated	Assert( !HasCached() );
	if ( HasCached() ) return AUI_ERRCODE_HACK;

	// A scaled font (ScaledFont) has exactly scale x the pixels per em of its
	// original: the point size alone would round the two sizes separately
	// (10 points at 96 dpi: 13 pixels; 20 points: 27, not 26).
	sint32 error = ( m_ppem > 0 )
		? TT_Set_Instance_PixelSizes( m_ttInstance, uint16(m_ppem), uint16(m_ppem), pointSize * 64 )
		: TT_Set_Instance_CharSize( m_ttInstance, pointSize * 64 );
	Assert( error == 0 );
	if ( error ) return AUI_ERRCODE_HACK;

	m_pointSize = pointSize;

	error = TT_Get_Instance_Metrics( m_ttInstance, &m_ttInstanceMetrics );
	Assert( error == 0 );
	if ( error ) return AUI_ERRCODE_HACK;

	sint32 maxAscend = 0;
	sint32 maxDescend = 0;


	for ( uint16 i = 0; i < 256; i++ )
	{
		TT_Glyph ttGlyph;
		error = TT_New_Glyph( m_ttFace, &ttGlyph );
		Assert( error == 0 );
		if ( error ) return AUI_ERRCODE_MEMALLOCFAILED;

		// load glyph of code i to ttGlyph
		error = TT_Load_Glyph(
			m_ttInstance,
			ttGlyph,
			TT_Char_Index( m_ttCharMap, i ),
			TTLOAD_DEFAULT );
		Assert( error == 0 );
		if ( error ) return AUI_ERRCODE_HACK;

		static TT_Glyph_Metrics ttMetrics;
		// extracts the ttGlyph's metrics and copy them to the ttMetrics.
		error = TT_Get_Glyph_Metrics( ttGlyph, &ttMetrics );
		Assert( error == 0 );
		if ( error ) return AUI_ERRCODE_HACK;

		// maxAscend = max ttMetrics.bearingY
		sint32 units = ttMetrics.bearingY;
		if ( units > maxAscend ) maxAscend = units;

		// maxDescend = max ttMetrics.bbox.yMax
		//		- ttMetrics.bbox.yMin - ttMetrics.bearingY
		units = ttMetrics.bbox.yMax - ttMetrics.bbox.yMin - units;
		if ( units > maxDescend ) maxDescend = units;

		TT_Done_Glyph( ttGlyph );
	}

	SetBaseLine( maxAscend / 64 );
	SetMaxHeight( m_baseLine + maxDescend / 64 );
	SetLineSkip( m_maxHeight );

	// The glyph cache has a few rows more than the line above and below, so
	// that the anti-aliased edges of glyphs reaching past the line's
	// (truncated) ascent and descent are kept.
	m_cellPad = 2 + m_maxHeight / 16;

	LoadKerning();

	return AUI_ERRCODE_OK;
}


// Reads the font's kerning ('kern' table, format 0 subtables for horizontal
// text) for the 256 characters, in pixels at the current size.
void aui_BitmapFont::LoadKerning( void )
{
	m_kerning.clear();
	memset( m_kernLeft, 0, sizeof( m_kernLeft ) );

	TT_ULong const tag = MAKE_TT_TAG( 'k', 'e', 'r', 'n' );
	TT_Long length = 0;
	if ( TT_Get_Font_Data( m_ttFace, tag, 0, NULL, &length ) || length < 4 )
		return;

	std::vector<uint8> table( length );
	if ( TT_Get_Font_Data( m_ttFace, tag, 0, &table[0], &length ) )
		return;

	// Glyph index -> characters, for the characters of this font.
	std::vector< std::pair<uint16, uint8> > glyphChars;
	for ( sint32 c = 32; c < 256; c++ )
	{
		uint16 const index = TT_Char_Index( m_ttCharMap, uint16(c) );
		if ( index ) glyphChars.push_back( std::make_pair( index, uint8(c) ) );
	}
	std::sort( glyphChars.begin(), glyphChars.end() );
	if ( glyphChars.empty() ) return;

	if ( ReadU16( &table[0] ) != 0 ) return;   // not the Microsoft format
	uint16 const nTables = ReadU16( &table[2] );
	size_t offset = 4;

	for ( uint16 t = 0; t < nTables && offset + 6 <= table.size(); t++ )
	{
		uint16 const subLength = ReadU16( &table[offset + 2] );
		uint16 const coverage  = ReadU16( &table[offset + 4] );

		// Format 0, horizontal, kerning values (not minimums), not
		// cross-stream.
		if ( ( coverage >> 8 ) == 0 && ( coverage & 0x07 ) == 0x01
		&&   offset + 14 <= table.size() )
		{
			uint16 const nPairs = ReadU16( &table[offset + 6] );
			size_t pos = offset + 14;
			for ( uint16 i = 0; i < nPairs && pos + 6 <= table.size(); i++, pos += 6 )
			{
				uint16 const left  = ReadU16( &table[pos] );
				uint16 const right = ReadU16( &table[pos + 2] );
				sint16 const value = sint16( ReadU16( &table[pos + 4] ) );

				sint32 const pixels = FloorDiv( TT_MulFix( value, m_ttInstanceMetrics.x_scale ) + 32, 64 );
				if ( !pixels ) continue;

				std::vector< std::pair<uint16, uint8> >::const_iterator l =
					std::lower_bound( glyphChars.begin(), glyphChars.end(), std::make_pair( left, uint8(0) ) );
				for ( ; l != glyphChars.end() && l->first == left; ++l )
				{
					std::vector< std::pair<uint16, uint8> >::const_iterator r =
						std::lower_bound( glyphChars.begin(), glyphChars.end(), std::make_pair( right, uint8(0) ) );
					for ( ; r != glyphChars.end() && r->first == right; ++r )
					{
						KernPair kp;
						kp.pair   = uint16( ( l->second << 8 ) | r->second );
						kp.pixels = sint16( pixels );
						m_kerning.push_back( kp );
						m_kernLeft[ l->second >> 3 ] |= uint8( 1 << ( l->second & 7 ) );
					}
				}
			}
		}

		if ( subLength < 6 ) break;
		offset += subLength;
	}

	std::sort( m_kerning.begin(), m_kerning.end() );
}


sint32 aui_BitmapFont::Kerning( MBCHAR left, MBCHAR right ) const
{
	uint8 const l = uint8(left);
	if ( !( m_kernLeft[ l >> 3 ] & ( 1 << ( l & 7 ) ) ) ) return 0;

	KernPair key;
	key.pair   = uint16( ( l << 8 ) | uint8(right) );
	key.pixels = 0;
	std::vector<KernPair>::const_iterator i =
		std::lower_bound( m_kerning.begin(), m_kerning.end(), key );
	return ( i != m_kerning.end() && i->pair == key.pair ) ? i->pixels : 0;
}


sint32 aui_BitmapFont::SetBold( sint32 bold )
{

	Assert( !HasCached() );
	if ( HasCached() ) return AUI_ERRCODE_HACK;

	sint32 prevBold = m_bold;
	m_bold = bold;
	return prevBold;
}


sint32 aui_BitmapFont::SetItalic( sint32 italic )
{

	Assert( !HasCached() );
	if ( HasCached() ) return AUI_ERRCODE_HACK;

	sint32 prevItalic = m_italic;
	m_italic = italic;
	return prevItalic;
}


sint32 aui_BitmapFont::SetLineSkip( sint32 lineSkip )
{
	sint32 prevLineSkip = m_lineSkip;
	m_lineSkip = lineSkip;
	return prevLineSkip;
}


sint32 aui_BitmapFont::SetTabSkip( sint32 tabSkip )
{
	sint32 prevTabSkip = m_tabSkip;
	m_tabSkip = tabSkip;
	return prevTabSkip;
}


sint32 aui_BitmapFont::SetMaxHeight( sint32 maxHeight )
{

	Assert( !HasCached() );
	if ( HasCached() ) return AUI_ERRCODE_HACK;

	sint32 prevMaxHeight = m_maxHeight;
	m_maxHeight = maxHeight;
	return prevMaxHeight;
}


sint32 aui_BitmapFont::SetBaseLine( sint32 baseLine )
{

	Assert( !HasCached() );
	if ( HasCached() ) return AUI_ERRCODE_HACK;

	sint32 prevBaseLine = m_baseLine;
	m_baseLine = baseLine;
	return prevBaseLine;
}

aui_BitmapFont::GlyphInfo *aui_BitmapFont::GetGlyphInfo( MBCHAR c )
{
	if ( !IsCached( c ) )
	{
		GlyphInfo *gi = m_glyphs + (sint32)uint8(c);

		if ( c == '\t' )
		{
			GlyphInfo *space = GetGlyphInfo( ' ' );
			Assert( space != NULL );
			if ( !space ) return NULL;

			*gi = *space;
			gi->c = '\t';

			if ( m_tabSkip < 0 ) m_tabSkip = ( gi->advance *= 4 );
			return gi;
		}

		gi->c = c;

		TT_Glyph ttGlyph;
		ttGlyph.z = NULL;
		sint32 error = TT_New_Glyph( m_ttFace, &ttGlyph );
		Assert( error == 0 );
		if ( error ) goto Error;

#if defined(_JAPANESE)
	    // to encode japanese katakana
		// assume uni-code ttf
		// only work on ms-windows
		uint16 c16;
		if ( IS_KATAKANA(c) ) {
			setlocale (LC_ALL,"Japanese");
			wchar_t wc;
			int i = mbtowc( &wc, &c, MB_CUR_MAX );
			c16 = (uint16) wc;
			if ( i < 1 ) {
				c16 = (uint16)uint8(c);
			}
		} else {
			c16 = (uint16)uint8(c);
		}
#endif

		error = TT_Load_Glyph(
			m_ttInstance,
			ttGlyph,
			TT_Char_Index( m_ttCharMap, (uint16)uint8(c) ),
			TTLOAD_DEFAULT );
		Assert( error == 0 );
		if ( error ) goto Error;

		TT_Glyph_Metrics ttMetrics;
		error = TT_Get_Glyph_Metrics( ttGlyph, &ttMetrics );
		Assert( error == 0 );
		if ( error ) goto Error;

		gi->advance = (sint16)floor( (double)ttMetrics.advance / 64.0 + 0.5 );

		if ( !RasterizeGlyph( ttGlyph, gi ) ) goto Error;

		TT_Done_Glyph( ttGlyph );

		return gi;

	Error:
		if ( ttGlyph.z ) TT_Done_Glyph( ttGlyph );
		return NULL;
	}
	else
		return m_glyphs + (sint32)uint8(c);
}


// Puts the loaded (scaled and hinted) glyph into the glyph cache and sets
// gi's bbox (its place in the cache) and bearings. The cache's rows are the
// line (m_maxHeight, baseline at m_baseLine) with m_cellPad rows above and
// below. The outline is rendered at k_OVERSAMPLE times the size into a work
// pixmap and averaged down, for smooth edges; hinted stems and edges stay on
// whole pixels, so they stay sharp.
bool aui_BitmapFont::RasterizeGlyph( TT_Glyph ttGlyph, GlyphInfo *gi )
{
	TT_Glyph_Metrics ttMetrics;
	if ( TT_Get_Glyph_Metrics( ttGlyph, &ttMetrics ) ) return false;

	sint32 const cellHeight   = m_maxHeight + 2 * m_cellPad;
	sint32 const cellBaseLine = m_baseLine + m_cellPad;

	// The glyph's pixels, rounded outwards (hinted glyphs are on whole
	// pixels already).
	sint32 const xMin = FloorDiv( ttMetrics.bbox.xMin, 64 );
	sint32 const xMax = CeilDiv( ttMetrics.bbox.xMax, 64 );
	sint32 const yMin = FloorDiv( ttMetrics.bbox.yMin, 64 );
	sint32 const yMax = CeilDiv( ttMetrics.bbox.yMax, 64 );

	sint32 const width  = std::min<sint32>( std::max<sint32>( 0, xMax - xMin ), k_AUI_BITMAPFONT_SURFACEWIDTH - 1 );
	sint32 const top    = std::min<sint32>( std::max<sint32>( 0, cellBaseLine - yMax ), cellHeight );
	sint32 const bottom = std::min<sint32>( std::max<sint32>( top, cellBaseLine - yMin ), cellHeight );
	sint32 const height = bottom - top;

	if ( !m_surfaceList->L()
	||   m_curOffset + width + 1 > k_AUI_BITMAPFONT_SURFACEWIDTH )
	{
		AUI_ERRCODE errcode = AUI_ERRCODE_OK;
		aui_Surface *cache = new aui_Surface(
			&errcode,
			k_AUI_BITMAPFONT_SURFACEWIDTH,
			cellHeight,
			8 );
		Assert( AUI_NEWOK(cache,errcode) );
		if ( !AUI_NEWOK(cache,errcode) )
		{
			delete cache;
			return false;
		}

		m_surfaceList->AddTail( cache );
		m_curOffset = 0;
	}

	gi->surface  = m_surfaceList->GetTail();
	gi->bearingX = static_cast<sint16>( xMin );
	gi->bearingY = static_cast<sint16>( top - cellBaseLine );
	SetRect( &gi->bbox, m_curOffset, top, m_curOffset + width, bottom );

	// One blank column between glyphs.
	m_curOffset += width + 1;

	if ( width <= 0 || height <= 0 ) return true;

	TT_Outline ttOutline;
	if ( TT_Get_Glyph_Outline( ttGlyph, &ttOutline ) ) return false;

	// Work pixmap: the glyph's pixels, k_OVERSAMPLE times larger. The
	// outline's origin goes to the pixmap's bottom left (pixel xMin and the
	// bottom of the glyph's rows).
	sint32 const workWidth  = width * k_OVERSAMPLE;
	sint32 const workHeight = height * k_OVERSAMPLE;
	sint32 const workPitch  = ( workWidth + 3 ) & ~3;
	std::vector<uint8> work( workPitch * workHeight, 0 );

	TT_Translate_Outline(
		&ttOutline,
		-xMin * 64,
		-( cellBaseLine - bottom ) * 64 );

	TT_Matrix enlarge;
	enlarge.xx = k_OVERSAMPLE << 16;
	enlarge.xy = 0;
	enlarge.yx = 0;
	enlarge.yy = k_OVERSAMPLE << 16;
	TT_Transform_Outline( &ttOutline, &enlarge );

	TT_Raster_Map pixmap;
	pixmap.rows   = workHeight;
	pixmap.cols   = workPitch;
	pixmap.width  = workPitch;
	pixmap.flow   = TT_Flow_Down;
	pixmap.bitmap = &work[0];
	pixmap.size   = workPitch * workHeight;

	sint32 error = TT_Get_Outline_Pixmap( s_ttEngine, &ttOutline, &pixmap );
	Assert( error == 0 );
	if ( error ) return false;

	uint8 *dest = NULL;
	AUI_ERRCODE errcode = gi->surface->Lock( &gi->bbox, (LPVOID *)&dest, 0 );
	Assert( AUI_SUCCESS(errcode) );
	if ( !AUI_SUCCESS(errcode) ) return false;

	sint32 const destPitch = gi->surface->Pitch();
	sint32 const samples   = k_OVERSAMPLE * k_OVERSAMPLE;

	for ( sint32 y = 0; y < height; y++ )
	{
		uint8 *destRow = dest + y * destPitch;
		for ( sint32 x = 0; x < width; x++ )
		{
			uint32 sum = 0;
			const uint8 *src = &work[ y * k_OVERSAMPLE * workPitch + x * k_OVERSAMPLE ];
			for ( sint32 j = 0; j < k_OVERSAMPLE; j++, src += workPitch )
			{
				for ( sint32 i = 0; i < k_OVERSAMPLE; i++ )
					sum += src[i];
			}
			destRow[x] = uint8( ( sum + samples / 2 ) / samples );
		}
	}

	errcode = gi->surface->Unlock( dest );
	Assert( AUI_SUCCESS(errcode) );

	return AUI_SUCCESS(errcode);
}

#if defined(_JAPANESE)
// alternative method for multi-byte c
aui_BitmapFont::GlyphInfo *aui_BitmapFont::GetGlyphInfo( const MBCHAR *pc )
{
	// assume uni-code ttf
	// only work on ms-windows
    setlocale (LC_ALL,"Japanese");
	wchar_t wc;
    int i = mbtowc( &wc, pc, MB_CUR_MAX );
	uint16 c = (uint16) wc;

	if ( !IsCached( c ) )
	{
		AUI_ERRCODE errcode;

		GlyphInfo *gi = m_glyphs + (sint32) c;

		gi->c = *pc;
		gi->c2 = c;

		TT_Glyph ttGlyph;
		ttGlyph.z = NULL;
		sint32 error = TT_New_Glyph( m_ttFace, &ttGlyph );
		Assert( error == 0 );
		if ( error ) goto Error;

		// gliph(c) >> ttGlyph
		error = TT_Load_Glyph(
			m_ttInstance,
			ttGlyph,

			TT_Char_Index( m_ttCharMap, c ),
			TTLOAD_DEFAULT );
		Assert( error == 0 );
		if ( error ) goto Error;

		// metrix of gliph(c) >> ttMetrics
		TT_Glyph_Metrics ttMetrics;
		error = TT_Get_Glyph_Metrics( ttGlyph, &ttMetrics );
		Assert( error == 0 );
		if ( error ) goto Error;

		SetRect(
			&gi->bbox,
			(sint32)floor( (double)ttMetrics.bbox.xMin / 64.0 + 0.5 ),
			ttMetrics.bbox.yMin / 64,
			(sint32)floor( (double)ttMetrics.bbox.xMax / 64.0 + 0.5 ),
			ttMetrics.bbox.yMax / 64 );

		gi->bearingX = (sint16)floor( (double)ttMetrics.bearingX / 64.0 + 0.5 );
		gi->bearingY = -ttMetrics.bearingY / 64;
		gi->advance = (sint16)floor( (double)ttMetrics.advance / 64.0 + 0.5 );

		uint32 nextOffset;
		nextOffset = m_curOffset + gi->bbox.right - gi->bbox.left;

		if ( !m_surfaceList->L()
		||   nextOffset > k_AUI_BITMAPFONT_SURFACEWIDTH )
		{
			aui_Surface *cache;

			cache = new aui_Surface(
				&errcode,
				k_AUI_BITMAPFONT_SURFACEWIDTH,
				m_maxHeight,
				8 );
			Assert( AUI_NEWOK(cache,errcode) );
			if ( !AUI_NEWOK(cache,errcode) ) goto Error;

			m_surfaceList->AddTail( cache );

			nextOffset -= m_curOffset;
			m_curOffset = 0;
		}

		gi->surface = m_surfaceList->GetTail();

		OffsetRect(
			&gi->bbox,
			m_curOffset - gi->bbox.left,
			m_baseLine - gi->bbox.top - gi->bbox.bottom );

		TT_Raster_Map bitmap;
		memset( &bitmap, 0, sizeof( bitmap ) );
		bitmap.rows = gi->surface->Height();
		bitmap.cols = gi->surface->Pitch();
		bitmap.width = gi->surface->Width() - gi->bbox.left;
		bitmap.flow = TT_Flow_Down;

		bitmap.size = bitmap.rows * bitmap.cols;

		RECT rect;
		SetRect(
			&rect,
			gi->bbox.left,
			0,
			gi->surface->Width(),
			bitmap.rows );

		//	rect of gi->surface is "rocked".
		//	bitmap.bitmap = ( top-left of rect in gi->surface.m_saveBuffer )
		errcode = gi->surface->Lock( &rect, &bitmap.bitmap, 0 );
		Assert( AUI_SUCCESS(errcode) );
		if ( AUI_SUCCESS(errcode) )
		{
			TT_Outline ttOutline;
			error = TT_Get_Glyph_Outline( ttGlyph, &ttOutline );
			Assert( error == 0 );
			if ( !error )
			{

				TT_Translate_Outline(
					&ttOutline,
					-ttMetrics.bbox.xMin,
					( bitmap.rows - m_baseLine ) * 64 );

				// copy pixcel map of font to gi->surface.m_saveBuffer
				error = TT_Get_Outline_Pixmap(
					m_ttEngine,
					&ttOutline,
					&bitmap );
				Assert( error == 0 );
			}

			//	rect of gi->surface is "unrocked".
			errcode = gi->surface->Unlock( bitmap.bitmap );
			Assert( AUI_SUCCESS(errcode) );
			   if ( !AUI_SUCCESS(errcode) ) goto Error;
		}

		TT_Done_Glyph( ttGlyph );

		m_curOffset = nextOffset;

		return gi;

	Error:
		if ( ttGlyph.z ) TT_Done_Glyph( ttGlyph );
		return NULL;
	}
	else
		return m_glyphs + (sint32) c;
}
#endif	// _JAPANESE


AUI_ERRCODE aui_BitmapFont::DrawString(
	aui_Surface *surface,
	RECT *bound,
	RECT *clip,
	const MBCHAR *string,
	uint32 flags,
	COLORREF color,
	sint32 underline,
	size_t selStart,
	size_t selEnd,
	COLORREF highLightColorFG,
	COLORREF highLightColorBG )
{
	AUI_ERRCODE errcode;

	if ( !string ) return AUI_ERRCODE_OK;

	if ( !surface ) surface = g_ui->Secondary();

	RECT localRect = { 0, 0, surface->Width(), surface->Height() };
	if ( !bound )
		bound = &localRect;
	else
	{
		if ( !Rectangle_Clip( bound, &localRect ) )
			return AUI_ERRCODE_OK;
	}

	if ( !clip )
		clip = &localRect;
	else
	{
		if ( !Rectangle_Clip( clip, &localRect ) )
			return AUI_ERRCODE_OK;
	}

	if ( !Rectangle_Intersect( bound, clip ) ) return AUI_ERRCODE_OK;

	const MBCHAR *  ptr     = string;
	const MBCHAR *  start   = ptr;
	size_t          len     =
		std::min<size_t>(strlen(string), k_AUI_BITMAPFONT_MAXSTRLEN);
	const MBCHAR *  stop    = ptr + len;

	const MBCHAR *  selStartPtr = start + (selStart <= selEnd ? selStart : selEnd);
	const MBCHAR *    selEndPtr = start + (selStart <= selEnd ? selEnd   : selStart);

	POINT penPos = { bound->left, bound->top + m_baseLine };

	sint32 numLines = 1;

	if ( flags & k_AUI_BITMAPFONT_DRAWFLAG_WORDWRAP )
	{

		// copy string to wrapped
		static MBCHAR wrapped[ k_AUI_BITMAPFONT_MAXSTRLEN + 1 ];
		strncpy( wrapped, string, len );

		MBCHAR *staticPtr = wrapped;
		MBCHAR *staticStop = staticPtr + len;

		// cut and wrap into lines and count them.
		while ( staticPtr != staticStop )
		{
			penPos.x = bound->left;

			errcode = GetLineInfo(
				bound,
				&penPos,
				NULL,
				NULL,
				(const MBCHAR **)&staticPtr,
				(const MBCHAR *)staticStop );
			Assert( AUI_SUCCESS(errcode) );
			if ( !AUI_SUCCESS(errcode) ) return errcode;

			if ( staticPtr != staticStop )
			{
#if !defined(_JAPANESE)
				*(staticPtr - 1) = '\n';
#endif
				numLines++;
			}

			penPos.y += m_lineSkip;
		}

		stop = ( ptr = start = wrapped ) + len;
	}

	if ( flags & k_AUI_BITMAPFONT_DRAWFLAG_VERTCENTER )
	{

		if ( !(flags & k_AUI_BITMAPFONT_DRAWFLAG_WORDWRAP) )
		{
			while ( ptr != stop )
				if ( *ptr++ == '\n' )
					numLines++;

			ptr = start;
		}

		penPos.y = m_baseLine +
			( bound->bottom + bound->top - numLines * m_lineSkip ) / 2;
	}
	else
		penPos.y = bound->top + m_baseLine;

	uint32 horizFlags = flags & (k_AUI_BITMAPFONT_DRAWFLAG_JUSTLEFT | k_AUI_BITMAPFONT_DRAWFLAG_JUSTRIGHT | k_AUI_BITMAPFONT_DRAWFLAG_JUSTCENTER);


	if ( !horizFlags || (horizFlags & k_AUI_BITMAPFONT_DRAWFLAG_JUSTLEFT) )
	{
		while ( ptr != stop )
		{
			penPos.x = bound->left;

			errcode = RenderLine
			(
			    surface,
			    bound,
			    clip,
			    &penPos,
			    &ptr,
			    stop,
			    color,
			    underline,
			    selStartPtr,
			    selEndPtr,
			    highLightColorFG,
			    highLightColorBG
#if defined(_JAPANESE)
			  , NULL,
			    NULL,
			    (flags & k_AUI_BITMAPFONT_DRAWFLAG_WORDWRAP)
#endif
			);

			Assert( AUI_SUCCESS(errcode) );
			if ( !AUI_SUCCESS(errcode) ) return errcode;

			penPos.y += m_lineSkip;
			if(penPos.y > bound->bottom)
				break;
		}
	}
	else if ( horizFlags & k_AUI_BITMAPFONT_DRAWFLAG_JUSTRIGHT )
	{
		while ( ptr != stop )
		{
			penPos.x = 0;

			start = ptr;

			errcode = GetLineInfo(
				NULL,
				&penPos,
				NULL,
				NULL,
				&ptr,
				stop );
			Assert( AUI_SUCCESS(errcode) );
			if ( !AUI_SUCCESS(errcode) ) return errcode;

			penPos.x = bound->right - penPos.x;
			ptr = start;

			errcode = RenderLine
			(
			    surface,
			    bound,
			    clip,
			    &penPos,
			    &ptr,
			    stop,
			    color,
			    underline,
			    selStartPtr,
			    selEndPtr,
			    highLightColorFG,
			    highLightColorBG
#if defined(_JAPANESE)
			  , NULL,
			    NULL,
			   (flags & k_AUI_BITMAPFONT_DRAWFLAG_WORDWRAP)
#endif
			);

			Assert( AUI_SUCCESS(errcode) );
			if ( !AUI_SUCCESS(errcode) ) return errcode;

			penPos.y += m_lineSkip;
			if(penPos.y > bound->bottom)
				break;
		}
	}
	else if ( horizFlags & k_AUI_BITMAPFONT_DRAWFLAG_JUSTCENTER )
	{
		while ( ptr != stop )
		{
			penPos.x = 0;

			const MBCHAR *start = ptr;

			errcode = GetLineInfo(
				NULL,
				&penPos,
				NULL,
				NULL,
				&ptr,
				stop );
			Assert( AUI_SUCCESS(errcode) );
			if ( !AUI_SUCCESS(errcode) ) return errcode;

			penPos.x = ( bound->right + bound->left - penPos.x ) / 2;
			ptr = start;

			errcode = RenderLine(
				surface,
				bound,
				clip,
				&penPos,
				&ptr,
				stop,
				color,
				underline,
				selStartPtr,
				selEndPtr,
				highLightColorFG,
				highLightColorBG
#if defined(_JAPANESE)
				NULL,
				NULL,
				(flags & k_AUI_BITMAPFONT_DRAWFLAG_WORDWRAP)
#endif
			);

			Assert( AUI_SUCCESS(errcode) );
			if ( !AUI_SUCCESS(errcode) ) return errcode;

			penPos.y += m_lineSkip;
			if(penPos.y > bound->bottom)
				break;
		}
	}

	return AUI_ERRCODE_OK;
}


// Draw each single line on the screen from (**start) to (*stop)
//
// The line is laid out in layout pixels (see LayoutFont): logical pixels at
// UIScale 1, real pixels at UIScale S > 1, with the advances and kerning of
// the font that is drawn there, accumulated and converted to logical pixels
// only for penPos (rounded up, so that a measured width covers the drawing).
// Measuring (surface NULL) goes through the same steps as drawing.
AUI_ERRCODE aui_BitmapFont::RenderLine(
	aui_Surface *surface,
	RECT *bound,
	RECT *clip,
	POINT *penPos,
	const MBCHAR **start,
	const MBCHAR *stop,
	COLORREF color,
	sint32 underline,
	const MBCHAR *selStartPtr,
	const MBCHAR *selEndPtr,
	COLORREF highLightColorFG,
	COLORREF highLightColorBG,
	sint32 *ascend,
	sint32 *descend,
	bool wrap,
	bool midWordBreaks,
	bool midWordBreaksOnly )
{
	if ( wrap && !midWordBreaksOnly )
	{
		Assert( bound != NULL );
		if ( !bound ) return AUI_ERRCODE_INVALIDPARAM;
	}

	sint32 layoutScale = 1;
	aui_BitmapFont *layoutFont = LayoutFont( &layoutScale );

	// The pen in layout pixels.
	sint32 pen = penPos->x * layoutScale;
	sint32 tabBase = pen;
	const MBCHAR *lastBreakPtr = NULL;
	sint32 lastBreakPen = 0;
	MBCHAR previous = 0;   // for kerning; 0 after tabs and backspaces

#if !defined(_JAPANESE)
	sint32 const wrapRight = bound ? bound->right * layoutScale : 0;
#else
	sint32 const wrapRight = bound ? ( bound->right - 12 ) * layoutScale : 0;
#endif

	if ( ascend ) *ascend = 0;
	if ( descend ) *descend = 0;

	const MBCHAR *ptr = *start;
	while ( ptr != stop )
	{
		GlyphInfo *gi = NULL;
		GlyphInfo *lgi = NULL;
		sint32 advance = 0;
		bool fixedAdvance = false;

		sint32 prevPen = pen;

		switch ( *ptr )
		{
		case '\n':
			*start = ptr + 1;
			penPos->x = CeilDiv( pen, layoutScale );
			return AUI_ERRCODE_OK;

		case '\b':
			lgi = layoutFont->GetGlyphInfo(' ');
			if (lgi)
			{
				pen -= lgi->advance;
			}
			previous = 0;
			break;

		case '\t':

			if ( m_tabSkip > 0 )
			{
				gi = GetGlyphInfo( '\t' );
				Assert( gi != NULL );
				if ( !gi ) return AUI_ERRCODE_HACK;

				sint32 tab = tabBase;
				while ( (tab += m_tabSkip * layoutScale) <= pen )
					;

				tabBase = tab;
				advance = tab - pen;
				fixedAdvance = true;
			}
			previous = 0;

		case ' ':
			if ( wrap && !midWordBreaksOnly )
			{
				lastBreakPtr = ptr;
				lastBreakPen = pen;
			}

		default:
			if ( !gi )
			{
#if !defined(_JAPANESE)
				gi = GetGlyphInfo( *ptr );
#else
				 // japanese sjis-code
				if ( ptr < stop
					&& IS_SJIS_1ST( *ptr )
					&& IS_SJIS_2ND( *(ptr+1) ) ) {
					gi = GetGlyphInfo( ptr );
					ptr++;
					lastBreakPtr = ptr;
					lastBreakPen = pen;
				} else {
					gi = GetGlyphInfo( *ptr );
				}
#endif

				Assert( gi != NULL );
				if ( !gi ) return AUI_ERRCODE_HACK;
			}

#if !defined(_JAPANESE)
			lgi = ( layoutFont == this ) ? gi : layoutFont->GetGlyphInfo( *ptr );
#else
			lgi = ( layoutFont == this ) ? gi : NULL;
#endif

			if ( !fixedAdvance )
			{
				advance = lgi ? lgi->advance : gi->advance * layoutScale;

				if ( previous )
				{
					pen += layoutFont->Kerning( previous, *ptr );
				}
				previous = *ptr;
			}

			if ( surface )
			{
				bool isSelected = selStartPtr != selEndPtr && selStartPtr <= ptr && ptr < selEndPtr;
				COLORREF actualColor = (isSelected ? highLightColorFG : color);

				if(g_ui->TheBlitter() && isSelected)
				{
					RECT bgRect = *bound;
					bgRect.left = FloorDiv( pen, layoutScale );
					bgRect.right = CeilDiv( pen + advance, layoutScale );

					g_ui->TheBlitter()->ColorBlt(
						surface,
						&bgRect,
						highLightColorBG,
						0);
				}

				AUI_ERRCODE errcode = DrawGlyph(
					surface,
					clip,
					pen,
					layoutScale,
					penPos->y,
					*ptr,
					gi,
					lgi,
					layoutFont,
					advance,
					actualColor,
					underline);
				Assert( AUI_SUCCESS(errcode) );
				if ( !AUI_SUCCESS(errcode) ) return errcode;
			}

			if ( ascend )
			{
				*ascend = std::min<sint32>(*ascend, gi->bbox.top - m_cellPad - m_baseLine);
			}

			if ( descend )
			{
				*descend = std::max<sint32>(*descend, gi->bbox.bottom - m_cellPad - m_baseLine);
			}

			pen += advance;
			break;
		}

		if ( wrap && pen > wrapRight )
		{
			if ( lastBreakPtr )
			{
				*start = lastBreakPtr + 1;
				penPos->x = CeilDiv( lastBreakPen, layoutScale );
				return AUI_ERRCODE_OK;
			}
			else if ( midWordBreaks || midWordBreaksOnly )
			{
				*start = ptr;
				penPos->x = CeilDiv( prevPen, layoutScale );
				return AUI_ERRCODE_OK;
			}
		}

		ptr++;
	}

	*start = stop;
	penPos->x = CeilDiv( pen, layoutScale );

	return AUI_ERRCODE_OK;
}




AUI_ERRCODE aui_BitmapFont::GetLineInfo(
	RECT *wrap,
	POINT *penPos,
	sint32 *ascend,
	sint32 *descend,
	const MBCHAR **start,
	const MBCHAR *stop,
	bool midWordBreaks,
	bool midWordBreaksOnly )
{
	return RenderLine(
		NULL,
		wrap,
		wrap,
		penPos,
		start,
		stop,
		0,
		0,
		NULL,
		NULL,
		0,
		0,
		ascend,
		descend,
		wrap != NULL,
		midWordBreaks,
		midWordBreaksOnly );
}




sint32 aui_BitmapFont::GetStringWidth( const MBCHAR * a_String )
{
	Assert(a_String);
	if (!a_String ) return 0;

	POINT penPos = { 0, 0 };

	(void) RenderLine(NULL, NULL, NULL,
	                  &penPos,
	                  &a_String,
	                  a_String + strlen(a_String)
	                 );

	return penPos.x;
}




aui_BitmapFont *aui_BitmapFont::ScaledFont( sint32 scale )
{
	if ( scale < 2 || scale >= k_MAX_SCALED_FONTS ) return NULL;

	if ( !m_scaledFonts[ scale ] )
	{
		MBCHAR descriptor[ k_AUI_BITMAPFONT_MAXDESCLEN + 1 ];
		AttributesToDescriptor( descriptor, m_ttffile, m_pointSize * scale, m_bold, m_italic );

		AUI_ERRCODE errcode;
		aui_BitmapFont *font = new aui_BitmapFont( &errcode, descriptor );
		font->m_ppem = m_ttInstanceMetrics.x_ppem * scale;
		if ( !AUI_SUCCESS(errcode) || !AUI_SUCCESS(font->Load()) )
		{
			delete font;
			return NULL;
		}
		m_scaledFonts[ scale ] = font;
	}

	return m_scaledFonts[ scale ];
}

aui_BitmapFont *aui_BitmapFont::LayoutFont( sint32 *scale )
{
	sint32 const uiScale = std::min<sint32>( std::max<sint32>( g_uiScale, 1 ), k_MAX_SCALED_FONTS - 1 );
	if ( uiScale > 1 )
	{
		aui_BitmapFont *font = ScaledFont( uiScale );
		if ( font )
		{
			*scale = uiScale;
			return font;
		}
	}

	*scale = 1;
	return this;
}

AUI_ERRCODE aui_BitmapFont::DrawGlyph(
	aui_Surface *destSurf,
	RECT *clipRect,
	sint32 layoutX,
	sint32 layoutScale,
	sint32 penY,
	MBCHAR c,
	GlyphInfo *gi,
	GlyphInfo *lgi,
	aui_BitmapFont *layoutFont,
	sint32 advance,
	COLORREF color,
	sint32 underline )
{
	if ( underline )
	{
		RECT underlineRect;
		underlineRect.left   = FloorDiv( layoutX, layoutScale );
		underlineRect.right  = CeilDiv( layoutX + advance, layoutScale );
		underlineRect.top    = penY + underline;
		underlineRect.bottom = underlineRect.top + underline;

		if ( Rectangle_Clip( &underlineRect, clipRect ) )
		{
			AUI_ERRCODE errcode = g_ui->TheBlitter()->ColorBlt(
				destSurf,
				&underlineRect,
				color,
				0 );
			Assert( AUI_SUCCESS(errcode) );
			if ( !AUI_SUCCESS(errcode) ) return errcode;
		}
	}

	// The glyph from the font for the surface's scale: this font on 1x
	// surfaces, the layout font on surfaces at the UI scale.
	sint32 const scale = destSurf->Scale();
	GlyphInfo *dgi = NULL;
	if ( scale == layoutScale )
	{
		dgi = ( layoutFont == this ) ? gi : lgi;
	}
	else if ( scale == 1 )
	{
		dgi = gi;
	}
	else
	{
		aui_BitmapFont *font = ScaledFont( scale );
#if !defined(_JAPANESE)
		dgi = font ? font->GetGlyphInfo( c ) : NULL;
#endif
	}
	if ( !dgi || !dgi->surface ) return AUI_ERRCODE_OK;

	// The pen in the surface's real pixels, rounded to the nearest.
	sint32 const realX = FloorDiv( 2 * layoutX * scale + layoutScale, 2 * layoutScale );
	sint32 const realY = penY * scale;

	RECT srcRect  = dgi->bbox;
	RECT destRect = srcRect;
	OffsetRect(
		&destRect,
		realX + dgi->bearingX - destRect.left,
		realY + dgi->bearingY - destRect.top );

	RECT realClip = *clipRect;
	destSurf->ToReal( &realClip );

	sint32  leftClip    = std::min<sint32>(0, destRect.left - realClip.left);
	sint32  topClip     = std::min<sint32>(0, destRect.top - realClip.top);
	sint32  rightClip   = std::max<sint32>(0, destRect.right - realClip.right);
	sint32  bottomClip  = std::max<sint32>(0, destRect.bottom - realClip.bottom);

	destRect.left   -= leftClip;
	destRect.top    -= topClip;
	destRect.right  -= rightClip;
	destRect.bottom -= bottomClip;

	if ( destRect.left >= destRect.right || destRect.top >= destRect.bottom )
		return AUI_ERRCODE_OK;

	srcRect.left   -= leftClip;
	srcRect.top    -= topClip;
	srcRect.right  -= rightClip;
	srcRect.bottom -= bottomClip;

	Assert(16 == destSurf->BitsPerPixel());
	if ( 16 != destSurf->BitsPerPixel() ) return AUI_ERRCODE_INVALIDPARAM;

	return RenderGlyph16( destSurf, &destRect, dgi->surface, &srcRect, color );
}

AUI_ERRCODE aui_BitmapFont::RenderGlyph16(
	aui_Surface *destSurf,
	RECT *destRect,
	aui_Surface *srcSurf,
	RECT *srcRect,
	COLORREF color )
{
	AUI_ERRCODE		retval    = AUI_ERRCODE_OK;
	bool			wasLocked = (NULL != destSurf->Buffer());

	uint16			*destBuf;
	AUI_ERRCODE		errcode;

    if (wasLocked)
    {
		destBuf = (uint16 *)(destSurf->Buffer() +
								destRect->left * 2 +
								destRect->top * destSurf->Pitch());
    }
    else
    {
		errcode = destSurf->Lock( destRect, (LPVOID *)&destBuf, 0 );
		Assert( AUI_SUCCESS(errcode) );
		if ( !AUI_SUCCESS(errcode) ) {
			retval = AUI_ERRCODE_SURFACELOCKFAILED;
			return retval;
		}
    }

	uint16 *origDestBuf = destBuf;

	uint8 *srcBuf;
	errcode = srcSurf->Lock( srcRect, (LPVOID *)&srcBuf, 0 );
	Assert( AUI_SUCCESS(errcode) );
	if ( !AUI_SUCCESS(errcode) )
		retval = AUI_ERRCODE_SURFACELOCKFAILED;
	else
	{
		uint8 *origSrcBuf = srcBuf;

		const sint32 srcPitch = srcSurf->Pitch();
		const sint32 scanWidth = srcRect->right - srcRect->left;
		const sint32 srcDiff = srcPitch - scanWidth;
		const sint32 destDiff = ( destSurf->Pitch() / 2 ) - scanWidth;

		uint8 *stopHorizontal = srcBuf + scanWidth;
		const uint8 *stopVertical = srcBuf +
			srcPitch * ( srcRect->bottom - srcRect->top );

		const uint16 pixelColor = aui_Pixel::Get16BitRGB(
			GetRValue(color),
			GetGValue(color),
			GetBValue(color) );

		// The glyph's coverage (0-255) mixes the colour into the surface,
		// channel by channel, rounded.
		const bool is555 = ( destSurf->PixelFormat() == AUI_SURFACE_PIXELFORMAT_555 );
		const uint32 greenMask  = is555 ? 0x1F : 0x3F;
		const uint32 redShift   = is555 ? 10 : 11;
		const uint32 fgRed      = ( pixelColor >> redShift ) & 0x1F;
		const uint32 fgGreen    = ( pixelColor >> 5 ) & greenMask;
		const uint32 fgBlue     = pixelColor & 0x1F;

		do
		{
			do
			{
				const uint32 alpha = *srcBuf;
				if ( alpha )
				{
					if ( alpha == 255 )
						*destBuf = pixelColor;
					else
					{
						const uint32 bg       = *destBuf;
						const uint32 inverse  = 255 - alpha;
						const uint32 red   = ( fgRed   * alpha + ( ( bg >> redShift ) & 0x1F ) * inverse + 127 ) / 255;
						const uint32 green = ( fgGreen * alpha + ( ( bg >> 5 ) & greenMask )   * inverse + 127 ) / 255;
						const uint32 blue  = ( fgBlue  * alpha + ( bg & 0x1F )                 * inverse + 127 ) / 255;
						*destBuf = uint16( ( red << redShift ) | ( green << 5 ) | blue );
					}
				}
				destBuf++;
			}
			while ( ++srcBuf != stopHorizontal );

			stopHorizontal += srcPitch;

			destBuf += destDiff;
		} while ( (srcBuf += srcDiff) != stopVertical );


		errcode = srcSurf->Unlock( (LPVOID)origSrcBuf );
		Assert( AUI_SUCCESS(errcode) );
		if ( !AUI_SUCCESS(errcode) )
			retval = AUI_ERRCODE_SURFACEUNLOCKFAILED;
	}

	if (!wasLocked) {
		destSurf->Unlock( (LPVOID)origDestBuf );
		Assert( AUI_SUCCESS(errcode) );
		if ( !AUI_SUCCESS(errcode) )
			retval = AUI_ERRCODE_SURFACEUNLOCKFAILED;
	}

	return retval;
}

bool aui_BitmapFont::TruncateString( MBCHAR *name, sint32 width )
{
	const MBCHAR *string = name;
	POINT penPos = { 0, 0 };
	RECT wrap = { 0, 0, width, 0 };
	const MBCHAR *stop = string + strlen( string );
	GetLineInfo(
		&wrap,
		&penPos,
		NULL,
		NULL,
		&string,
		stop,
		true,
		true );

	if ( string != stop )
	{
		size_t end = (string - name - 3) > 0 ? string - name - 3 : 0;
		Assert( end > 0 );
		if ( end > 0 )
		{
#if defined(_JAPANESE)
			if( IS_SJIS_2ND( *(name+end) ) ){
				strcpy( name + end + 1, ".." );
			} else {
				strcpy( name + end, "..." );
			}
# else
			strcpy( name + end, "..." );
# endif
		}

		return true;
	}

	return false;
}






#ifdef _DEBUG

void aui_BitmapFont::DumpCachedSurfaces( aui_Surface *destSurf )
{

	if ( !destSurf ) destSurf = g_ui->Secondary();

	Assert( destSurf->BitsPerPixel() == 16 );
	if ( destSurf->BitsPerPixel() != 16 ) return;

	uint16 *destBuf;
	AUI_ERRCODE errcode = destSurf->Lock( NULL, (LPVOID *)&destBuf, 0 );
	Assert( AUI_SUCCESS(errcode) );
	if ( !AUI_SUCCESS(errcode) ) return;

	uint16 *origDestBuf = destBuf;

	ListPos position = m_surfaceList->GetHeadPosition();
	for ( size_t i = m_surfaceList->L(); i; i-- )
	{
		aui_Surface *srcSurf = m_surfaceList->GetNext( position );

		uint8 *srcBuf;
		errcode = srcSurf->Lock( NULL, (LPVOID *)&srcBuf, 0 );
		Assert( AUI_SUCCESS(errcode) );
		if ( !AUI_SUCCESS(errcode) ) break;

		uint8 *origSrcBuf = srcBuf;

		sint32 srcDiff = srcSurf->Pitch() - srcSurf->Width();
		sint32 destDiff = ( destSurf->Pitch() / 2 ) -
			k_AUI_BITMAPFONT_SURFACEWIDTH;

		for ( sint32 y = srcSurf->Height(); y; y-- )
		{
			for ( sint32 x = k_AUI_BITMAPFONT_SURFACEWIDTH; x; x-- )
			{
				*destBuf =
					aui_Pixel::Get16BitRGB( *srcBuf, *srcBuf, *srcBuf );
				destBuf++;
				srcBuf++;
			}

			srcBuf += srcDiff;
			destBuf += destDiff;
		}

		errcode = srcSurf->Unlock( (LPVOID)origSrcBuf );
		Assert( AUI_SUCCESS(errcode) );
		if ( !AUI_SUCCESS(errcode) ) break;
	}

	destSurf->Unlock( (LPVOID)origDestBuf );
}
#endif
