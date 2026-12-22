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
    // +-8 (4.12 fixed point). Emit pixels / 128 (32 hardware units) and scale
    // the matrix back up. (These are hardware units already, so the world scale
    // has no part in it.)
    int const unit = 4096 / 128;
    glPushMatrix();
    glScalef( 128, 128, 1 );

    int const w = glyphW * scale_ * unit;
    int const batch = 16;
    rNDSVertex vertices[batch * 4];
    unsigned short color;
    unsigned char alpha;
    sr_ndsGetColor( color, alpha );
    for ( int i = 0; i < batch * 4; ++i )
    {
        // bottom left, bottom right, top right, top left
        vertices[i].y = ( ( i & 2 ) ? baseline : baseline - glyphH ) * scale_ * unit;
        vertices[i].z = 0;
        vertices[i].color = color;
        vertices[i].alpha = alpha;
    }

    unsigned char const * s = reinterpret_cast< unsigned char const * >( utf8 );
    int n = 0;
    // (what's further right than the vertex format reaches is off the screen)
    for ( int x = 0; x + w <= 32767; x += w )
    {
        int const c = NextChar( s );
        if ( !c )
            break;
        if ( c <= ' ' )
            continue;

        int const u = ( ( c - 32 ) % perRow ) * glyphW << 4;
        int const v = ( ( c - 32 ) / perRow ) * glyphH << 4;
        rNDSVertex * q = vertices + n * 4;
        q[0].x = q[3].x = x;
        q[1].x = q[2].x = x + w;
        q[0].u = q[3].u = u;
        q[1].u = q[2].u = u + ( glyphW << 4 );
        q[0].v = q[1].v = v + ( glyphH << 4 );
        q[2].v = q[3].v = v;
        if ( ++n == batch )
        {
            sr_ndsDrawQuads( vertices, n );
            n = 0;
        }
    }
    if ( n )
        sr_ndsDrawQuads( vertices, n );
    glPopMatrix();
}

#endif
