/*

*************************************************************************

ArmageTron -- Just another Tron Lightcycle Game in 3D.
Copyright (C) 2026  Armagetron Advanced Development Team

**************************************************************************

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

***************************************************************************

*/

#include "aa_config.h"

#if !defined(DEDICATED) && defined(__NDS__)

#include "rNDSTexture.h"
#include "rNDSRender.h"
#include "rNDSSDL.h"
#include "rDisplayList.h"
#include "rGL.h"

#include <algorithm>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

//! texels in VRAM used by several textures with a palette each
struct rNDSTexels
{
    rNDSImage const * image; // where they are from
    bool repeatS, repeatT;
    rNDSTexture tex;
    int users;
};

//! such a texture: texels with a palette. Textures that look the same share it.
//! It stays in VRAM without users, until the space is needed: cycles come back
//! with the same colors after they died.
struct rNDSRecolored
{
    rNDSTexels * texels;
    u16 palette[256];
    rNDSTexture tex; // a libnds texture without texels, just to hold the palette
    int users;
};

namespace
{

std::vector< rNDSTexels * > sharedTexels;
std::vector< rNDSRecolored * > recolored;

struct NtxHeader
{
    char magic[4];
    u16  width, height;
    u8   format, flags;
    u16  colors;
} __attribute__(( packed ));

int TexelBytes( int format, int w, int h )
{
    switch ( format )
    {
    case GL_RGB4:  return w * h / 4;
    case GL_RGB16: return w * h / 2;
    case GL_RGBA:  return w * h * 2;
    default:       return w * h;      // A3I5, 256 colors, A5I3
    }
}

bool ValidSize( int s )
{
    return s >= 8 && s <= 1024 && ( s & ( s - 1 ) ) == 0;
}

bool Upload( int format, int w, int h, void const * texels,
             unsigned short const * palette, int colors, bool color0Transparent,
             bool repeatS, bool repeatT, rNDSTexture & tex )
{
    sr_ndsUnloadTexture( tex );

    // TEXGEN_OFF: texture coordinates are used as sent; the texture matrix
    // (which the game sets for effects the DS port drops) is ignored
    int params = TEXGEN_OFF
               | ( repeatS ? GL_TEXTURE_WRAP_S : 0 )
               | ( repeatT ? GL_TEXTURE_WRAP_T : 0 )
               | ( color0Transparent ? GL_TEXTURE_COLOR0_TRANSPARENT : 0 );

    glGenTextures( 1, &tex.name );
    glBindTexture( 0, tex.name );
    bool ok = glTexImage2D( 0, 0, static_cast< GL_TEXTURE_TYPE_ENUM >( format ),
                            w, h, 0, params, texels );
    if ( ok && colors )
        ok = glColorTableEXT( 0, 0, colors, 0, 0, palette );

    if ( !ok )
    {
        sr_ndsUnloadTexture( tex ); // out of VRAM
        return false;
    }

    // what glBindTexture would write; sent through the renderer instead
    int pal = 0;
    if ( colors )
        glGetColorTableParameterEXT( 0, GL_COLOR_TABLE_FORMAT_EXT, &pal );
    tex.texParam = glGetTexParameter();
    tex.palParam = pal;
    tex.width    = w;
    tex.height   = h;
    return true;
}

// finds or uploads the texels of an image, read as a 256 color texture
rNDSTexels * GetTexels( rNDSImage const & image, bool repeatS, bool repeatT )
{
    for ( rNDSTexels * t : sharedTexels )
        if ( t->image == &image && t->repeatS == repeatS && t->repeatT == repeatT )
        {
            ++t->users;
            return t;
        }

    rNDSTexels * t = new rNDSTexels;
    t->image = &image;
    t->repeatS = repeatS;
    t->repeatT = repeatT;
    t->users = 1;
    if ( !Upload( GL_RGB256, image.width, image.height, &image.texels[0], 0, 0, false,
                  repeatS, repeatT, t->tex ) )
    {
        delete t;
        return 0;
    }
    sharedTexels.push_back( t );
    return t;
}

void ReleaseTexels( rNDSTexels * t )
{
    if ( --t->users > 0 )
        return;
    sharedTexels.erase( std::find( sharedTexels.begin(), sharedTexels.end(), t ) );
    sr_ndsUnloadTexture( t->tex );
    delete t;
}

void DeleteRecolored( rNDSRecolored * r )
{
    sr_ndsUnloadTexture( r->tex );
    ReleaseTexels( r->texels );
    delete r;
}

// frees the VRAM of recolored textures nobody uses at the moment
bool DeleteUnused()
{
    size_t kept = 0;
    for ( rNDSRecolored * r : recolored )
    {
        if ( r->users > 0 )
            recolored[kept++] = r;
        else
            DeleteRecolored( r );
    }
    bool const any = kept < recolored.size();
    recolored.resize( kept );
    if ( any )
        rDisplayList::ClearAll(); // lists may still select them
    return any;
}

rNDSRecolored * CreateRecolored( rNDSImage const & image, u16 const * palette, bool repeatS, bool repeatT )
{
    rNDSTexels * texels = GetTexels( image, repeatS, repeatT );
    if ( !texels )
        return 0; // out of VRAM

    rNDSTexture tex;
    int pal = 0;
    glGenTextures( 1, &tex.name );
    glBindTexture( 0, tex.name );
    if ( !tex.name || !glColorTableEXT( 0, 0, 256, 0, 0, palette )
         || !glGetColorTableParameterEXT( 0, GL_COLOR_TABLE_FORMAT_EXT, &pal ) )
    {
        sr_ndsUnloadTexture( tex );
        ReleaseTexels( texels );
        return 0;
    }
    tex.texParam = texels->tex.texParam;
    tex.palParam = pal;
    tex.width    = image.width;
    tex.height   = image.height;

    rNDSRecolored * r = new rNDSRecolored;
    r->texels = texels;
    memcpy( r->palette, palette, sizeof( r->palette ) );
    r->tex = tex;
    r->users = 0;
    recolored.push_back( r );
    return r;
}

inline u8 Expand5( int c ) { return static_cast< u8 >( ( c << 3 ) | ( c >> 2 ) ); }

} // namespace

void sr_ndsTexturePath( char const * fileName, char * out, int outSize )
{
    snprintf( out, outSize, "%s", fileName );
    char * dot = strrchr( out, '.' );
    char * slash = strrchr( out, '/' );
    if ( dot && ( !slash || dot > slash ) )
        *dot = 0;
    strncat( out, ".ntx", outSize - strlen( out ) - 1 );
}

bool sr_ndsReadImage( char const * ntxPath, rNDSImage & image )
{
    FILE * f = fopen( ntxPath, "rb" );
    if ( !f )
        return false;

    NtxHeader header;
    bool ok = fread( &header, sizeof( header ), 1, f ) == 1
           && memcmp( header.magic, "NTX1", 4 ) == 0
           && ValidSize( header.width ) && ValidSize( header.height );
    if ( ok )
    {
        image.width = header.width;
        image.height = header.height;
        image.format = header.format;
        image.color0Transparent = header.flags & 1;
        image.palette.resize( header.colors );
        image.texels.resize( TexelBytes( header.format, header.width, header.height ) );
        ok = ( header.colors == 0
               || fread( &image.palette[0], 2, header.colors, f ) == header.colors )
          && fread( &image.texels[0], 1, image.texels.size(), f ) == image.texels.size();
    }
    fclose( f );
    return ok;
}

bool sr_ndsUploadImage( rNDSImage const & image, bool repeatS, bool repeatT, rNDSTexture & tex )
{
    return Upload( image.format, image.width, image.height, &image.texels[0],
                   image.palette.empty() ? 0 : &image.palette[0], image.palette.size(),
                   image.color0Transparent, repeatS, repeatT, tex );
}

SDL_Surface * sr_ndsExpandImage( rNDSImage const & image )
{
    SDL_Surface * s = SDL_CreateRGBSurface( SDL_SWSURFACE, image.width, image.height, 32,
                                            0x000000ff, 0x0000ff00, 0x00ff0000, 0xff000000 );
    if ( !s )
        return 0;

    u8 * out = static_cast< u8 * >( s->pixels );
    u8 const * in = &image.texels[0];
    int n = image.width * image.height;
    for ( int i = 0; i < n; ++i, out += 4 )
    {
        int rgb = 0, alpha = 255, index = -1;
        switch ( image.format )
        {
        case GL_RGB4:   index = ( in[i >> 2] >> ( ( i & 3 ) * 2 ) ) & 3; break;
        case GL_RGB16:  index = ( in[i >> 1] >> ( ( i & 1 ) * 4 ) ) & 15; break;
        case GL_RGB256: index = in[i]; break;
        case GL_RGB32_A3:
            index = in[i] & 31;
            alpha = ( in[i] >> 5 ) * 255 / 7;
            break;
        case GL_RGB8_A5:
            index = in[i] & 7;
            alpha = ( in[i] >> 3 ) * 255 / 31;
            break;
        case GL_RGBA:
            rgb = in[2 * i] | ( in[2 * i + 1] << 8 );
            alpha = ( rgb & 0x8000 ) ? 255 : 0;
            break;
        }
        if ( index >= 0 )
        {
            rgb = index < int( image.palette.size() ) ? image.palette[index] : 0;
            if ( index == 0 && image.color0Transparent )
                alpha = 0;
        }
        out[0] = Expand5( rgb & 31 );
        out[1] = Expand5( ( rgb >> 5 ) & 31 );
        out[2] = Expand5( ( rgb >> 10 ) & 31 );
        out[3] = alpha;
    }
    return s;
}

bool sr_ndsUploadSurface( SDL_Surface const * surface, bool repeatS, bool repeatT, rNDSTexture & tex )
{
    if ( !surface || !surface->pixels || surface->format->BytesPerPixel != 4
         || !ValidSize( surface->w ) || !ValidSize( surface->h ) )
        return false;

    std::vector< u16 > direct( surface->w * surface->h );
    for ( int y = 0; y < surface->h; ++y )
    {
        u8 const * in = static_cast< u8 const * >( surface->pixels ) + y * surface->pitch;
        for ( int x = 0; x < surface->w; ++x, in += 4 )
            direct[y * surface->w + x] = RGB15( in[0] >> 3, in[1] >> 3, in[2] >> 3 )
                                       | ( in[3] >= 128 ? 0x8000 : 0 );
    }
    return Upload( GL_RGBA, surface->w, surface->h, &direct[0], 0, 0, false,
                   repeatS, repeatT, tex );
}

bool sr_ndsColorChart( rNDSImage const & image, rNDSImage & chart )
{
    if ( image.format != GL_RGB8_A5 && image.format != GL_RGB32_A3 && image.format != GL_RGB256 )
        return false;

    chart.width = chart.height = 16;
    chart.format = image.format;
    chart.color0Transparent = image.color0Transparent;
    chart.palette = image.palette;
    chart.texels.resize( 256 );
    for ( int i = 0; i < 256; ++i )
        chart.texels[i] = i;
    return true;
}

bool sr_ndsUploadRecolored( rNDSImage const & image, SDL_Surface const * chart,
                            bool repeatS, bool repeatT, rNDSTexture & tex )
{
    sr_ndsUnloadTexture( tex );

    u16 palette[256];
    u8 const * in = static_cast< u8 const * >( chart->pixels );
    for ( int i = 0; i < 256; ++i, in += 4 )
        palette[i] = RGB15( in[0] >> 3, in[1] >> 3, in[2] >> 3 );

    rNDSRecolored * found = 0;
    for ( rNDSRecolored * r : recolored )
        if ( r->texels->image == &image && r->texels->repeatS == repeatS && r->texels->repeatT == repeatT
             && !memcmp( r->palette, palette, sizeof( palette ) ) )
            found = r;

    // (there is space for about 100 of them)
    if ( !found )
        found = CreateRecolored( image, palette, repeatS, repeatT );
    if ( !found && DeleteUnused() )
        found = CreateRecolored( image, palette, repeatS, repeatT );
    if ( !found )
        return false;

    ++found->users;
    tex = found->tex;
    tex.shared = found;
    return true;
}

bool sr_ndsLoadTexture( char const * ntxPath, bool repeatS, bool repeatT, rNDSTexture & tex )
{
    rNDSImage image;
    return sr_ndsReadImage( ntxPath, image ) && sr_ndsUploadImage( image, repeatS, repeatT, tex );
}

void sr_ndsUnloadTexture( rNDSTexture & tex )
{
    if ( tex.shared )
        --tex.shared->users; // the VRAM is kept, see rNDSRecolored
    else if ( tex.name )
        glDeleteTextures( 1, &tex.name );
    tex = rNDSTexture();
}

void sr_ndsSelectTexture( rNDSTexture const * tex )
{

    if ( tex && tex->name )
    {
        sr_ndsBindTexture( tex->texParam, tex->palParam, tex->width, tex->height );
        sr_ndsEnableTexturing( true );
    }
    else
        sr_ndsEnableTexturing( false );
}

#endif
