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

#ifndef ArmageTron_NDSWALLSTORE_H
#define ArmageTron_NDSWALLSTORE_H

#include "aa_config.h"
#include "defs.h"

#include <vector>

class gNetPlayerWall;

//! straight piece of wall of full height, ready for the GPU
struct gNDSWallPiece
{
    unsigned int   start, end;   //!< vertices: x and y, 16 bits each, in hardware units
    unsigned short startU, endU; //!< texture coordinates in hardware units
    unsigned short color;        //!< RGB15
};

//! Finished walls of a cycle on the DS. A wall is converted once; unlike display
//! lists, this never has to be made again when walls come or go, and every wall
//! can be skipped if the camera can't see it.
class gNDSWallStore
{
public:
    gNDSWallStore(): firstPos_( NOTHING ) { madeFor_[0] = 0; }

    //! adds a wall, between sg_ndsBeginWalls() and sg_ndsEndWalls(). False if it still changes.
    bool Store( gNetPlayerWall * wall );
    void Remove( gNetPlayerWall const * wall );
    void Clear();

    //! position of the oldest wall (or less), NOTHING without walls
    static constexpr REAL NOTHING = 1E+30;
    REAL FirstPos() const { return firstPos_; }
    void SetFirstPos( REAL pos ) { firstPos_ = pos; }

    //! true if it was made for another arena size or texture. Then all walls have to be stored again.
    bool Outdated();

    //! draws what the camera sees. vanished: 0..1 for walls of dead cycles that sink into the ground, or negative
    void Render( REAL vanished ) const;

private:
    std::vector< gNDSWallPiece > pieces_;
    std::vector< gNetPlayerWall const * > owners_; //!< of the pieces; walls with holes and long ones have several
    REAL firstPos_;
    int madeFor_[4];
};

#endif
