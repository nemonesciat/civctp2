//----------------------------------------------------------------------------
//
// Project      : Call To Power 2
// File type    : C++ source
// Description  : Common sprite handling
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
// - None
//
//----------------------------------------------------------------------------
//
// Modifications from the original Activision code:
//
// - Moved common SpriteGroup member handling to SpriteGroup.
// - Fixed memory leaks.
// - Corrected DeallocateStorage (was deleting the wrong member).
//
//----------------------------------------------------------------------------

#include "c3.h"
#include "SpriteGroup.h"

#include <algorithm>    // std::fill
#include <cstring>      // memcmp
#include "Anim.h"
#include "CivPaths.h"   // g_civPaths
#include "FacedSprite.h"
#include "pixelutils.h"
#include "Sprite.h"
#include "SpriteFile.h" // k_SPRITEFILE_TAG, k_SPRITEFILE_VERSION*
#include "Token.h"

SpriteGroup::SpriteGroup(GROUPTYPE type)
:
    m_type              (type),
    m_hd                (NULL),
    m_hdState           (HD_UNKNOWN),
    m_sourceLoadType    (LOADTYPE_NONE),
    m_sourceAction      (ACTION_0),
    m_width             (0),
    m_height            (0),
    m_usageRefCount     (0),
    m_fullLoadRefCount  (0),
    m_loadType          (LOADTYPE_NONE),
    m_hasDeath          (false),
    m_hasDirectional    (false)
{
    m_source[0] = 0;
    std::fill(m_sprites, m_sprites + ACTION_MAX, (Sprite *) NULL);
    std::fill(m_anims, m_anims + ACTION_MAX, (Anim *) NULL);
}

SpriteGroup::~SpriteGroup()
{
    delete m_hd;
    for (int i = 0; i < ACTION_MAX; ++i)
    {
        delete m_anims[i];
        delete m_sprites[i];
    }
}

void SpriteGroup::SetSource(MBCHAR const * filename, LOADTYPE loadType, GAME_ACTION action)
{
    delete m_hd;
    m_hd             = NULL;
    m_hdState        = HD_UNKNOWN;
    m_sourceLoadType = loadType;
    m_sourceAction   = action;
    strncpy(m_source, filename, sizeof(m_source) - 1);
    m_source[sizeof(m_source) - 1] = 0;
}

bool SpriteGroup::s_hdEnabled = true;

SpriteGroup * SpriteGroup::GetHD(double scale)
{
    if (scale <= 1.0 || m_hdState == HD_NONE || !s_hdEnabled) return NULL;
    if (m_hdState == HD_LOADED) return m_hd;

    m_hdState = HD_NONE;
    if (!m_source[0] || !g_civPaths || m_loadType == LOADTYPE_NONE) return NULL;

    MBCHAR root[_MAX_PATH];
    MBCHAR path[_MAX_PATH];
    g_civPaths->GetDataRootPath(root);
    snprintf(path, sizeof(path), "%s%shd2x%ssprites%s%s", root, FILE_SEP, FILE_SEP, FILE_SEP, m_source);

    // Only a sprite file the reader takes without complaint (it shows a
    // dialog for an unknown version); anything else: no HD, silently.
    FILE * file = fopen(path, "rb");
    if (!file) return NULL;
    uint32 header[2] = { 0, 0 };
    size_t const got = fread(header, sizeof(uint32), 2, file);
    fclose(file);
    if (got != 2 || header[0] != k_SPRITEFILE_TAG
        || (header[1] != k_SPRITEFILE_VERSION0 && header[1] != k_SPRITEFILE_VERSION1 && header[1] != k_SPRITEFILE_VERSION2))
    {
        return NULL;
    }

    SpriteGroup * hd = NewEmpty();
    if (!hd) return NULL;

    switch (m_sourceLoadType)
    {
    case LOADTYPE_BASIC:    hd->LoadBasic(path);                   break;
    case LOADTYPE_FULL:     hd->LoadFull(path);                    break;
    case LOADTYPE_INDEXED:  hd->LoadIndexed(path, m_sourceAction); break;
    default:                                                       break;
    }

    if (hd->GetLoadType() == LOADTYPE_NONE || !IsHDOf(*hd))
    {
        delete hd;
        return NULL;
    }

    for (int i = 0; i < ACTION_MAX; ++i)
    {
        if (hd->m_sprites[i]) hd->m_sprites[i]->SetHDArt(true);
    }
    m_hd      = hd;
    m_hdState = HD_LOADED;
    return m_hd;
}

// hd is this group at 2x: the same sprites and frame counts at twice the
// size, and its mini frames (half its size) are this group's frames: the
// first frame of every sprite and facing is compared, so a mod's own
// sprites of the same size are not replaced by the HD version of the
// game's.
bool SpriteGroup::IsHDOf(SpriteGroup const & hd) const
{
    bool any = false;
    for (int i = 0; i < ACTION_MAX; ++i)
    {
        Sprite * s = m_sprites[i];
        Sprite * h = hd.m_sprites[i];
        if (!s && !h) continue;
        if (!s || !h) return false;
        if (s->GetType() != h->GetType()
            || h->GetWidth()  != 2 * s->GetWidth()
            || h->GetHeight() != 2 * s->GetHeight()
            || h->GetNumFrames() != s->GetNumFrames()
            || s->GetNumFrames() == 0)
        {
            return false;
        }

        if (s->GetType() == SPRITETYPE_FACED)
        {
            FacedSprite * fs = static_cast<FacedSprite *>(s);
            FacedSprite * fh = static_cast<FacedSprite *>(h);
            for (uint16 j = 0; j < k_NUM_FACINGS; ++j)
            {
                Pixel16 * a = fs->GetFrameData(j, 0);
                Pixel16 * b = fh->GetMiniFrameData(j, 0);
                size_t const size = fs->GetFrameDataSize(j, 0);
                if (!a || !b || size != fh->GetMiniFrameDataSize(j, 0) || memcmp(a, b, size) != 0) return false;
            }
        }
        else if (s->GetType() == SPRITETYPE_NORMAL)
        {
            Pixel16 * a = s->GetFrameData(0);
            Pixel16 * b = h->GetMiniFrameData(0);
            size_t const size = s->GetFrameDataSize(0);
            if (!a || !b || size != h->GetMiniFrameDataSize(0) || memcmp(a, b, size) != 0) return false;
        }
        else
        {
            return false;
        }
        any = true;
    }
    return any;
}


size_t SpriteGroup::GetNumFrames(GAME_ACTION action) const
{
	if ((action < 0) || (action >= ACTION_MAX))
	    return 0;

    return m_sprites[action] ? m_sprites[action]->GetNumFrames() : 0;
}

void SpriteGroup::DeallocateStorage(void)
{
    for (int i = ACTION_0; i < ACTION_MAX; i++)
    {
        delete m_sprites[i];
        m_sprites[i] = NULL;
    }
}

void SpriteGroup::DeallocateFullLoadAnims(void)
{
    for (int i = ACTION_0; i < ACTION_MAX; i++)
    {
        delete m_anims[i];
        m_anims[i] = NULL;
    }
}

void SpriteGroup::Draw(	 sint32 drawX,
						 sint32 drawY,
						 sint32 facing,
						 double scale,
						 uint16 transparency,
						 Pixel16 outlineColor,
						 uint16 flags)
{

}

void SpriteGroup::DrawText(sint32 x,
						   sint32 y,
						   MBCHAR const * s)
{
}

void SpriteGroup::AddRef(void)
{
	m_usageRefCount++;
}

void SpriteGroup::Release(void)
{
	m_usageRefCount--;
	Assert(m_usageRefCount >= 0);
}

void SpriteGroup::AddFullLoadRef(void)
{
	m_fullLoadRefCount++;
}

void SpriteGroup::ReleaseFullLoad(void)
{
	m_fullLoadRefCount--;
	Assert(m_fullLoadRefCount >= 0);
}

void SpriteGroup::ExportSpriteGroup(FILE *file,GAME_ACTION action,TOKEN_TYPES main_token,TOKEN_TYPES sub_token,BOOL sub_value)
{
	extern TokenData	g_allTokens[];
	fprintf(file,"\t%s", g_allTokens[main_token].keyword);

    Sprite *    sprite  = GetGroupSprite(action);
	if (sprite!=NULL)
	{
		fprintf(file, "\t1\n");

		if((sub_token>=0)&&(sub_token<TOKEN_MAX))
		   fprintf(file, "\t%s\t%d\n", g_allTokens[sub_token].keyword,sub_value);

		sprite->Export(file);

        Anim *  anim    = GetGroupAnim(action);
		if(anim!=NULL)
		   anim->Export(file);
	}
	else
		fprintf(file, "\t0\n\n");
}
