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

struct rNDSTexture
{
    int          name;      // libnds texture name, 0 = not loaded
    unsigned int texParam;  // TEXIMAGE_PARAM word
    unsigned int palParam;  // PLTT_BASE word
    int          width, height;

    rNDSTexture(): name( 0 ), texParam( 0 ), palParam( 0 ), width( 0 ), height( 0 ) {}
};

// path of the .ntx file for a texture file name (extension replaced)
void sr_ndsTexturePath( char const * fileName, char * out, int outSize );

// loads an .ntx file into texture VRAM. repeatS/T: wrap instead of clamp.
bool sr_ndsLoadTexture( char const * ntxPath, bool repeatS, bool repeatT, rNDSTexture & tex );

// frees the VRAM again
void sr_ndsUnloadTexture( rNDSTexture & tex );

// binds the texture for following polygons (0: none) and enables texturing
void sr_ndsSelectTexture( rNDSTexture const * tex );

#endif
