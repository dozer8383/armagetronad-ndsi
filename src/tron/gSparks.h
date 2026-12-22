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

#ifndef ArmageTron_gSparks_H
#define ArmageTron_gSparks_H

#include "aa_config.h"

#include "eSoundMixer.h"
#include "eGameObject.h"
#include "rModel.h"

class gSpark: public eReferencableGameObject{ // When the player nearly hits a eWall
    REAL createTime;

#ifndef USEPARTICLES
#define SPARKS 10

#ifdef __NDS__
    // sparks are only for the eye, so the DS moves and draws them without
    // float math: everything here is 16.16 fixed point
    struct Particle
    {
        int x[3];       // position
        int v[3];       // velocity
        int heat;
        int sinceBreak; // time since the last bounce
    };
    Particle particles[SPARKS];
#else
    Vec3 x         [SPARKS];
    Vec3 lastX     [SPARKS];
    Vec3 preLastX  [SPARKS];
    Vec3 xDot      [SPARKS];
    REAL heat      [SPARKS];
    REAL lastBreak [SPARKS];
#endif
    REAL sparkowncolor_r;
    REAL sparkowncolor_g;
    REAL sparkowncolor_b;
    REAL sparkenemycolor_r;
    REAL sparkenemycolor_g;
    REAL sparkenemycolor_b;
#endif

private:
#ifdef USEPARTICLES
    int particle_handle;
#define SPARKS 100
#endif

public:
    gSpark(eGrid *grid, const eCoord &pos,const eCoord &dir,REAL time,REAL ocolor_r,REAL ocolor_g,REAL ocolor_b,REAL ecolor_r,REAL ecolor_g,REAL ecolor_b);
    virtual ~gSpark();

    bool Timestep(REAL currentTime) override;

    void InteractWith(eGameObject *target,REAL time,int recursion=1) override;

    ePassEdgeResult PassEdge(const eWall *e,REAL time,REAL a,int recursion=1) override;

    void Kill() override;

#ifndef DEDICATED
    void Render(const eCamera *cam) override;

    //virtual void SoundMix(Sint16 *dest,unsigned int len,
    //                      int viewer,REAL rvol,REAL lvol);
#endif
};

#endif
