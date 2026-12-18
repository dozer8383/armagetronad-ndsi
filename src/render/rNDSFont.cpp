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

#include "rNDSFont.h"
#ifndef NDS_FONT_STANDALONE
#include "rTexture.h"
#endif
#include "rGL.h"
#include "rNDSRender.h"

namespace
{

// atlas layout (font_s.png, 128x128)
const int   glyphW = 5, glyphH = 9;   // cell size in pixels
const int   baseline = 7;             // pixels from the cell top
const int   perRow = 16;
const float atlasSize = 128.0f;

// next Latin-1 code from a UTF-8 string; 0 at the end
int NextChar( unsigned char const * & s )
{
    int c = *s;
    if ( !c )
        return 0;
    ++s;
    if ( c < 0x80 )
        return c;

    // multi-byte sequence: decode, then map to Latin-1
    int extra = ( c >= 0xF0 ) ? 3 : ( c >= 0xE0 ) ? 2 : ( c >= 0xC0 ) ? 1 : 0;
    if ( !extra )
        return '?'; // stray continuation byte
    int code = c & ( 0x3F >> extra );
    for ( int i = 0; i < extra; ++i )
    {
        if ( ( *s & 0xC0 ) != 0x80 )
            return '?';
        code = ( code << 6 ) | ( *s++ & 0x3F );
    }
    return code <= 0xFF ? code : '?';
}

int Length( char const * utf8 )
{
    unsigned char const * s = reinterpret_cast< unsigned char const * >( utf8 );
    int n = 0;
    while ( NextChar( s ) )
        ++n;
    return n;
}

} // namespace

#ifndef NDS_FONT_STANDALONE
void sr_ndsSelectFontAtlas()
{
    // textures/font.png is converted to the small font_s atlas on the DS
    static rFileTexture atlas( rTextureGroups::TEX_FONT, "textures/font.png", 0, 0 );
    atlas.Select( true );
}
#endif

FTFont::FTFont( char const * )
    : size_( glyphH ), scale_( 1 )
{
}

bool FTFont::FaceSize( unsigned int size )
{
    size_ = size;
    // whole multiples of the native size; at least 1:1
    scale_ = ( size + glyphH / 2 ) / glyphH;
    if ( scale_ < 1 )
        scale_ = 1;
    return true;
}

float FTFont::LineHeight() const
{
    // report the requested size, so rFont's size feedback stays stable
    // (the glyphs themselves are snapped to whole pixel multiples)
    return size_ > 0 ? float( size_ ) : float( glyphH );
}

float FTFont::Advance( char const * utf8 ) const
{
    return float( Length( utf8 ) * glyphW * scale_ );
}

void FTFont::BBox( char const * utf8, float & llx, float & lly, float & llz,
                   float & urx, float & ury, float & urz ) const
{
    llx = 0;
    lly = -( glyphH - baseline ) * scale_;
    llz = 0;
    urx = Advance( utf8 );
    ury = baseline * scale_;
    urz = 0;
}

void FTFont::Render( char const * utf8 )
{
    sr_ndsSelectFontAtlas();

    // rFont works in pixels under a 2/width scale, but DS vertices only reach
    // +-8 (4.12 fixed point). Emit pixels / 128 and scale the matrix back up;
    // the backend divides vertices (not scale matrices) by the world scale,
    // so that goes into the matrix too.
    float const k = 1.0f / 128;
    float const back = 128 * sr_ndsGetWorldScale();
    glPushMatrix();
    glScalef( back, back, 1 );

    float const du = glyphW / atlasSize, dv = glyphH / atlasSize;
    float const w = glyphW * scale_ * k;
    float const top = baseline * scale_ * k, bottom = -( glyphH - baseline ) * scale_ * k;

    unsigned char const * s = reinterpret_cast< unsigned char const * >( utf8 );
    float x = 0;
    glBegin( GL_QUADS );
    for ( int c = NextChar( s ); c; c = NextChar( s ) )
    {
        if ( c > ' ' )
        {
            float u = ( ( c - 32 ) % perRow ) * du;
            float v = ( ( c - 32 ) / perRow ) * dv;
            glTexCoord2f( u,      v + dv ); glVertex2f( x,     bottom );
            glTexCoord2f( u + du, v + dv ); glVertex2f( x + w, bottom );
            glTexCoord2f( u + du, v );      glVertex2f( x + w, top );
            glTexCoord2f( u,      v );      glVertex2f( x,     top );
        }
        x += w;
    }
    glEnd();
    glPopMatrix();
}

#endif
