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

#ifndef ArmageTron_NDSSDL_H
#define ArmageTron_NDSSDL_H

// Minimal SDL stand-in for the Nintendo DS(i). There is no SDL for BlocksDS;
// this provides just the types and functions the game uses, implemented on
// libnds (rNDSSDL.cpp). It grows as subsystems get ported. So far:
//  - basic types, version macro (behaves like SDL 2)
//  - surfaces: 32 bit RGBA only, used for texture processing (rTexture)

#include <stdint.h>

typedef uint8_t  Uint8;
typedef int8_t   Sint8;
typedef uint16_t Uint16;
typedef int16_t  Sint16;
typedef uint32_t Uint32;
typedef int32_t  Sint32;

#define SDL_MAJOR_VERSION 2
#define SDL_MINOR_VERSION 0
#define SDL_PATCHLEVEL    0
#define SDL_VERSION_ATLEAST( x, y, z ) ( (x) <= 2 )

#define SDL_LIL_ENDIAN 1234
#define SDL_BIG_ENDIAN 4321
#define SDL_BYTEORDER  SDL_LIL_ENDIAN

// ---- surfaces ----

struct SDL_PixelFormat
{
    Uint8  BitsPerPixel;
    Uint8  BytesPerPixel;
    Uint32 Rmask, Gmask, Bmask, Amask;
};

struct SDL_Surface
{
    Uint32            flags;
    SDL_PixelFormat * format;
    int               w, h;
    int               pitch;
    void            * pixels;     // NULL for header-only surfaces (see rTexture)
    SDL_PixelFormat   format_;    // storage for *format
};

#define SDL_SWSURFACE 0

// only depth 32 is supported; pixels are R, G, B, A bytes in memory
SDL_Surface * SDL_CreateRGBSurface( Uint32 flags, int width, int height, int depth,
                                    Uint32 Rmask, Uint32 Gmask, Uint32 Bmask, Uint32 Amask );
void SDL_FreeSurface( SDL_Surface * surface );

#endif
