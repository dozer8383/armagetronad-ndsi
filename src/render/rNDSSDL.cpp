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

#include "rNDSSDL.h"

#include <stdlib.h>
#include <string.h>

SDL_Surface * SDL_CreateRGBSurface( Uint32 flags, int width, int height, int depth,
                                    Uint32 Rmask, Uint32 Gmask, Uint32 Bmask, Uint32 Amask )
{
    if ( depth != 32 || width <= 0 || height <= 0 )
        return 0;

    SDL_Surface * s = static_cast< SDL_Surface * >( calloc( 1, sizeof( SDL_Surface ) ) );
    if ( !s )
        return 0;
    s->pixels = calloc( width * height, 4 );
    if ( !s->pixels )
    {
        free( s );
        return 0;
    }
    s->flags = flags;
    s->w = width;
    s->h = height;
    s->pitch = width * 4;
    s->format = &s->format_;
    s->format_.BitsPerPixel = 32;
    s->format_.BytesPerPixel = 4;
    s->format_.Rmask = Rmask;
    s->format_.Gmask = Gmask;
    s->format_.Bmask = Bmask;
    s->format_.Amask = Amask;
    return s;
}

void SDL_FreeSurface( SDL_Surface * surface )
{
    if ( surface )
    {
        free( surface->pixels );
        free( surface );
    }
}

#endif
