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
#include "rGL.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace
{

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

bool sr_ndsLoadTexture( char const * ntxPath, bool repeatS, bool repeatT, rNDSTexture & tex )
{
    sr_ndsUnloadTexture( tex );

    FILE * f = fopen( ntxPath, "rb" );
    if ( !f )
        return false;
    fseek( f, 0, SEEK_END );
    long size = ftell( f );
    fseek( f, 0, SEEK_SET );
    u8 * data = static_cast< u8 * >( malloc( size ) );
    bool ok = data && fread( data, 1, size, f ) == size_t( size );
    fclose( f );

    NtxHeader header;
    if ( ok )
    {
        memcpy( &header, data, sizeof( header ) );
        ok = size >= long( sizeof( header ) ) && memcmp( header.magic, "NTX1", 4 ) == 0
          && size >= long( sizeof( header ) + header.colors * 2
                           + TexelBytes( header.format, header.width, header.height ) );
    }

    if ( ok )
    {
        u8 const * palette = data + sizeof( header );
        u8 const * texels  = palette + header.colors * 2;

        int params = TEXGEN_TEXCOORD
                   | ( repeatS ? GL_TEXTURE_WRAP_S : 0 )
                   | ( repeatT ? GL_TEXTURE_WRAP_T : 0 )
                   | ( ( header.flags & 1 ) ? GL_TEXTURE_COLOR0_TRANSPARENT : 0 );

        glGenTextures( 1, &tex.name );
        glBindTexture( 0, tex.name );
        ok = glTexImage2D( 0, 0, static_cast< GL_TEXTURE_TYPE_ENUM >( header.format ),
                           header.width, header.height, 0, params, texels );
        if ( ok && header.colors )
            ok = glColorTableEXT( 0, 0, header.colors, 0, 0, palette );

        if ( ok )
        {
            int pal = 0;
            if ( header.colors )
                glGetColorTableParameterEXT( 0, GL_COLOR_TABLE_FORMAT_EXT, &pal );
            tex.texParam = glGetTexParameter();
            tex.palParam = pal;
            tex.width    = header.width;
            tex.height   = header.height;
        }
        else
            sr_ndsUnloadTexture( tex ); // out of VRAM
    }

    free( data );
    return ok;
}

void sr_ndsUnloadTexture( rNDSTexture & tex )
{
    if ( tex.name )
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
