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

#ifndef ArmageTron_NDSFONT_H
#define ArmageTron_NDSFONT_H

// Bitmap font for the Nintendo DS(i), standing in for FTGL (TrueType) behind
// the small part of FTGL's interface rFont.cpp uses.
//
// Glyphs come from the font_s atlas (textures/font.png converts to it, see
// ds-port/tools/ntxconv.py): Latin-1 from 32, 16 glyphs per row, 5x9 pixel
// cells, baseline 7 pixels below the cell top. Glyphs are drawn at whole
// multiples of that size so they stay crisp on the 256x192 screen. Strings
// are UTF-8 (rFont.h defines FTGL_HAS_UTF8 on the DS); characters above
// 255 become '?'.

// selects the font atlas texture (rNDSFont.cpp; test programs built with
// NDS_FONT_STANDALONE provide their own)
void sr_ndsSelectFontAtlas();

enum FT_Encoding { ft_encoding_none = 0, ft_encoding_unicode, ft_encoding_latin_1 };

class FTFont
{
public:
    explicit FTFont( char const * fontFilePath );   // the path is ignored
    virtual ~FTFont() {}

    int  Error() const { return 0; }
    bool CharMap( FT_Encoding ) { return true; }
    bool FaceSize( unsigned int size );            //!< requested pixel size
    float LineHeight() const;

    float Advance( char const * utf8 ) const;       //!< width in pixels
    void  BBox( char const * utf8, float & llx, float & lly, float & llz,
                float & urx, float & ury, float & urz ) const;
    void  Render( char const * utf8 );               //!< baseline at y = 0, in pixels

private:
    unsigned int size_;   //!< requested size
    int scale_;           //!< glyph magnification
};

// all FTGL font types are the same bitmap font here
class FTGLTextureFont: public FTFont { public: explicit FTGLTextureFont( char const * p ): FTFont( p ) {} };
class FTGLPixmapFont:  public FTFont { public: explicit FTGLPixmapFont( char const * p ): FTFont( p ) {} };
class FTGLBitmapFont:  public FTFont { public: explicit FTGLBitmapFont( char const * p ): FTFont( p ) {} };
class FTGLPolygonFont: public FTFont { public: explicit FTGLPolygonFont( char const * p ): FTFont( p ) {} };
class FTGLOutlineFont: public FTFont { public: explicit FTGLOutlineFont( char const * p ): FTFont( p ) {} };
class FTGLExtrdFont:   public FTFont
{
public:
    explicit FTGLExtrdFont( char const * p ): FTFont( p ) {}
    void Depth( float ) {}
};

#endif
