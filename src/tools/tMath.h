/*

*************************************************************************

ArmageTron -- Just another Tron Lightcycle Game in 3D.
Copyright (C) 2000  Manuel Moos (manuel@moosnet.de)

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

#ifndef ArmageTron_MATH_H
#define ArmageTron_MATH_H

//includes math headers
#include <cmath>
#include <stdint.h>
#include <string.h>
#include "defs.h"
#include "tError.h"

#ifdef SOLARIS
#include <ieeefp.h>
#endif

// force us to use the std:: versions
#define finite() error

//! The bits of a float as an integer. Comparing these is a lot cheaper than comparing
//! the floats on machines without a FPU.
static inline int32_t st_Bits( REAL f )
{
    int32_t bits;
    static_assert( sizeof( bits ) == sizeof( f ), "REAL is not a 32 bit float" );
    memcpy( &bits, &f, sizeof( bits ) );
    return bits;
}

//! An integer for each float so that they compare like the floats do (0 and -0 are equal, too).
//! Not for NaNs.
static inline int32_t st_Order( REAL f )
{
    int32_t const bits = st_Bits( f );
    return bits >= 0 ? bits : static_cast< int32_t >( 0x80000000u - static_cast< uint32_t >( bits ) );
}

//! std::isfinite() without floating point operations
static inline bool st_IsFinite( REAL f )
{
    return ( st_Bits( f ) & 0x7f800000 ) != 0x7f800000;
}

inline bool good( REAL f )
{
    return st_IsFinite( f );
}

static inline bool clamp(REAL &c, REAL min, REAL max){
    tASSERT(min <= max);

    if (!st_IsFinite(c))
    {
        c = 0;
        return true;
    }

    if (st_Order(c)<st_Order(min))
    {
        c = min;
        return true;
    }

    if (st_Order(c)>st_Order(max))
    {
        c = max;
        return true;
    }

    return false;
}

#endif
