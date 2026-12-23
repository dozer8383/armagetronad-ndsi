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

#ifndef ArmageTron_NDSTEXTURE_H
#define ArmageTron_NDSTEXTURE_H

// DS textures. Images are converted on the host by ds-port/tools/ntxconv.py
// into .ntx files (DS texel format + palette, power-of-two size), so the
// console never decodes PNGs. Uploading puts them into texture VRAM;
// selecting goes through the renderer's command sink (rNDSRender.h), so it
// is recorded into display lists.

#include <vector>

struct SDL_Surface;

//! an .ntx image in main RAM
struct rNDSImage
{
    int width, height;
    int format;                    // libnds GL_TEXTURE_TYPE_ENUM
    bool color0Transparent;
    std::vector< unsigned short > palette;
    std::vector< unsigned char > texels;

    rNDSImage(): width( 0 ), height( 0 ), format( 0 ), color0Transparent( false ) {}
};

struct rNDSRecolored;

//! a texture in VRAM
struct rNDSTexture
{
    int          name;      // libnds texture name, 0 = not loaded
    rNDSRecolored * shared; // shared with other textures of the same look (see
                            // sr_ndsUploadRecolored), 0 = has its own VRAM
    unsigned int texParam;  // TEXIMAGE_PARAM word
    unsigned int palParam;  // PLTT_BASE word
    int          width, height;

    rNDSTexture(): name( 0 ), shared( 0 ), texParam( 0 ), palParam( 0 ), width( 0 ), height( 0 ) {}
};

// path of the .ntx file for a texture file name (extension replaced)
void sr_ndsTexturePath( char const * fileName, char * out, int outSize );

// reads an .ntx file into RAM
bool sr_ndsReadImage( char const * ntxPath, rNDSImage & image );

// uploads an image as it is (native format). repeatS/T: wrap instead of clamp.
bool sr_ndsUploadImage( rNDSImage const & image, bool repeatS, bool repeatT, rNDSTexture & tex );

// expands an image to a 32 bit RGBA surface (free with SDL_FreeSurface), for
// code that processes pixels before uploading
SDL_Surface * sr_ndsExpandImage( rNDSImage const & image );

// uploads a 32 bit RGBA surface as direct color (RGB15 + 1 bit alpha);
// the size must be a power of two between 8 and 1024
bool sr_ndsUploadSurface( SDL_Surface const * surface, bool repeatS, bool repeatT, rNDSTexture & tex );

// Recolored textures: for images with one byte per texel (256 colors, or a
// palette index and alpha), changing all colors only takes a new palette.
// The chart is an image with one texel of each byte value, in the format and
// with the palette of the original; expand it and process the pixels like those
// of the whole image. False if the image has another format.
bool sr_ndsColorChart( rNDSImage const & image, rNDSImage & chart );

// uploads the image with the colors from the processed chart (opaque). All
// textures made from the same image share its texels in VRAM, those with the same
// colors also the palette (512 bytes). It stays there for the next one when they
// are gone, so the image must never be deleted.
bool sr_ndsUploadRecolored( rNDSImage const & image, SDL_Surface const * chart,
                            bool repeatS, bool repeatT, rNDSTexture & tex );

// read + upload
bool sr_ndsLoadTexture( char const * ntxPath, bool repeatS, bool repeatT, rNDSTexture & tex );

// frees the VRAM again
void sr_ndsUnloadTexture( rNDSTexture & tex );

// binds the texture for following polygons (0: none) and enables texturing
void sr_ndsSelectTexture( rNDSTexture const * tex );

#endif
