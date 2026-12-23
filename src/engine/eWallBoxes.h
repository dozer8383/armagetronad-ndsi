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

#ifndef ArmageTron_WALLBOXES_H
#define ArmageTron_WALLBOXES_H

#include "eCoord.h"
#include "tMath.h"

#include <math.h>
#include <stdlib.h>
#include <vector>

//! Rough bounding boxes of the walls in eGrid::wallsNotYetInserted, by index.
//! Every eGameObject::Move() has to look at all of these walls, which can be more
//! than a hundred on a client. This rules out the ones that are nowhere near the
//! movement without touching the walls in memory, and without floating point
//! math. It is only a filter: boxes are a bit too large, and what passes gets the
//! exact test. So it has no influence on the results.
class eWallBoxes
{
public:
    //! limits in units of 1/SCALE
    struct Box
    {
        short minX, minY, maxX, maxY;

        bool Known() const { return minX != LOWEST || maxX != HIGHEST; }
    };

    enum { SCALE = 32, LOWEST = -32768, HIGHEST = 32767 };

    //! to be called with the changes of the list (which moves its last wall into the gap on removal)
    void Added() { boxes_.push_back( Everything() ); }
    void Removed( int id )
    {
        boxes_[id] = boxes_.back();
        boxes_.pop_back();
    }
    //! the wall was moved
    void Changed( int id ) { boxes_[id] = Everything(); }

    int Len() const { return boxes_.size(); }
    Box const & operator[]( int id ) const { return boxes_[id]; }

    //! sets the box of a wall between two points
    void Set( int id, eCoord const & a, eCoord const & b )
    {
        int ax, ay, bx, by;
        if ( !Convert( a, ax, ay ) || !Convert( b, bx, by ) )
            return; // far out: always gets the exact test

        // 1: rounding of a and b, 1: rounding of the movement's ends, see
        // eMovement, and 1 (3 cm) to be on the safe side with the exact test
        Box box;
        box.minX = ( ax < bx ? ax : bx ) - 2;
        box.minY = ( ay < by ? ay : by ) - 2;
        box.maxX = ( ax < bx ? bx : ax ) + 3;
        box.maxY = ( ay < by ? by : ay ) + 3;
        boxes_[id] = box;
    }

    //! a straight movement to test boxes against
    class Movement
    {
    public:
        Movement( eCoord const & start, eCoord const & stop )
        {
            int stopX, stopY;
            valid_ = Convert( start, startX_, startY_ ) && Convert( stop, stopX, stopY );
            if ( !valid_ )
                return;
            minX_ = startX_ < stopX ? startX_ : stopX;
            minY_ = startY_ < stopY ? startY_ : stopY;
            maxX_ = startX_ < stopX ? stopX : startX_;
            maxY_ = startY_ < stopY ? stopY : startY_;
            dirX_ = stopX - startX_;
            dirY_ = stopY - startY_;
        }

        //! true if the movement certainly doesn't touch what is in the box
        bool Misses( Box const & box ) const
        {
            if ( !valid_ )
                return false;
            if ( box.maxX < minX_ || box.minX > maxX_ || box.maxY < minY_ || box.minY > maxY_ )
                return true;

            // are all corners of the box on the same side of the line?
            // (center and size of the box times two)
            int const x = box.minX + box.maxX - 2 * startX_, y = box.minY + box.maxY - 2 * startY_;
            int const sizeX = box.maxX - box.minX, sizeY = box.maxY - box.minY;
            long long const side = static_cast< long long >( dirX_ ) * y - static_cast< long long >( dirY_ ) * x;
            long long const reach = static_cast< long long >( abs( dirX_ ) ) * sizeY + static_cast< long long >( abs( dirY_ ) ) * sizeX;
            return side > reach || side < -reach;
        }
    private:
        int startX_, startY_, minX_, minY_, maxX_, maxY_, dirX_, dirY_;
        bool valid_;
    };
private:
    static Box Everything()
    {
        Box const box = { LOWEST, LOWEST, HIGHEST, HIGHEST };
        return box;
    }

    //! rounds down; false if it is out of range or not a number
    static bool Convert( eCoord const & c, int & x, int & y )
    {
        return Convert( c.x, x ) && Convert( c.y, y );
    }
    static bool Convert( REAL f, int & x )
    {
        // taken apart by hand, that's faster without a FPU
        int32_t const bits = st_Bits( f ), magnitude = bits & 0x7fffffff;
        if ( magnitude >= st_Bits( 32000 / SCALE ) )
            return false;
        // the value is mantissa / 2^shift units (at least 2^9)
        static_assert( SCALE == 1 << 5, "adapt the shift" );
        int32_t const mantissa = ( magnitude & 0x7fffff ) | 0x800000;
        int const shift = 150 - 5 - ( magnitude >> 23 );
        if ( shift >= 24 )
            x = ( bits < 0 && magnitude ) ? -1 : 0;
        else
            x = bits < 0 ? -( ( mantissa + ( 1 << shift ) - 1 ) >> shift ) : mantissa >> shift;
        return true;
    }

    std::vector< Box > boxes_;
};

#endif
