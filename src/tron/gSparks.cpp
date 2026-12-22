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

#include "gSparks.h"
#include "rNDSProfile.h"
#include "eTimer.h"
#include "rRender.h"
#include "tRandom.h"

#ifdef __NDS__
#include "eCamera.h"
#include "rNDSRender.h"

static inline int sg_toFixed( REAL f ){ return static_cast< int >( f * 65536.0f ); }
static inline int sg_mulFixed( int a, int b ){ return static_cast< int >( ( static_cast< long long >( a ) * b ) >> 16 ); }
#endif

#ifdef USEPARTICLES
#include "papi.h"
#endif

bool white_sparks=false;

gSpark::gSpark(eGrid *grid, const eCoord &pos,const eCoord &dir,REAL time,REAL ocolor_r,REAL ocolor_g,REAL ocolor_b,REAL ecolor_r,REAL ecolor_g,REAL ecolor_b)
        :eReferencableGameObject(grid, pos, dir , NULL, true),
        //   sound(scrap),
createTime(time){
    lastTime=createTime;

#ifndef USEPARTICLES
    sparkowncolor_r=ocolor_r;
    sparkowncolor_g=ocolor_g;
    sparkowncolor_b=ocolor_b;

    sparkenemycolor_r=ecolor_r;
    sparkenemycolor_g=ecolor_g;
    sparkenemycolor_b=ecolor_b;

    for (int i=SPARKS-1;i>=0;i--){
#ifdef __NDS__
        Vec3 xDot[SPARKS];
        REAL heat[SPARKS];
#else
        lastX[i]=preLastX[i]=x[i]=Vec3(pos.x,pos.y,.5);
#endif

        static const REAL fak=4;

        tRandomizer & randomizer = tRandomizer::GetInstance();
        REAL a=fak*( randomizer.Get() - .5f );
        REAL b=fak*( randomizer.Get() - .5f );
        //      REAL a=fak*(rand()/static_cast<REAL>(RAND_MAX)-.5f);
        //      REAL b=fak*(rand()/static_cast<REAL>(RAND_MAX)-.5f);
        REAL c=1;

        eCoord xy(eCoord(c,b).Turn(dir));

        xDot[i]=Vec3(xy.x,xy.y,a);
        xDot[i]=xDot[i]*(1/xDot[i].Norm());
        xDot[i].x[2]+=1;

        heat[i]=2+randomizer.Get();
        //      heat[i]=2+rand()/REAL(RAND_MAX);
#ifdef __NDS__
        Particle & p = particles[i];
        p.x[0] = sg_toFixed( pos.x );
        p.x[1] = sg_toFixed( pos.y );
        p.x[2] = sg_toFixed( .5f );
        for ( int k = 0; k < 3; ++k )
            p.v[k] = sg_toFixed( xDot[i].x[k] );
        p.heat = sg_toFixed( heat[i] );
        p.sinceBreak = 0;
#else
        lastBreak[i]=createTime;
#endif
    }
#else
#ifndef DEDICATED
    particle_handle = pGenParticleGroups(1, SPARKS);

    pCurrentGroup(particle_handle);
    // Generate particles along a very small line in the nozzle.
    pSource(SPARKS, PDLine(pVec(Position().x, Position().y, 0.3), pVec(Position().x, Position().y, 0.8)));
#endif
#endif
    // add to game grid
    this->AddToList();
}

gSpark::~gSpark(){  }

// virtual eGameObject_type type();

bool gSpark::Timestep(REAL currentTime){
#ifndef USEPARTICLES
    REAL ts=currentTime-lastTime;
    lastTime=currentTime;

#ifdef __NDS__
    int const step = sg_toFixed( ts );
    for ( int i = SPARKS-1; i >= 0; --i )
    {
        Particle & p = particles[i];
        for ( int k = 0; k < 3; ++k )
            p.x[k] += sg_mulFixed( p.v[k], step );
        p.v[2] -= 5 * step;
        p.heat -= step;
        p.sinceBreak += step;

        if ( p.x[2] < 0 )
        {
            p.x[2] = -p.x[2];
            p.v[2] /= -2;
            p.sinceBreak = 0;
        }
    }
#else
    for (int i=SPARKS-1;i>=0;i--){
        x[i]+=xDot[i]*ts;
        xDot[i].x[2]-=5*ts;
        heat[i]-=ts;

        if (x[i].x[2]<0){
            x[i].x[2]*=-1;
            xDot[i].x[2]*=-.5;
            lastBreak[i]=currentTime;
        }
    }
#endif

    if (currentTime>createTime+4)
        return true;
    else
        return false;
#else
#ifndef DEDICATED
    pCurrentGroup(particle_handle);
    // Set up the state.
    pVelocityD(PDCylinder(pVec(0.0, 0.0, 0.0), pVec(0.0, 0.0, 0.01), 0.01, 0.007));
    pColorD(PDLine(pVec(1.0, 1.0, 1.0), pVec(1.0, 1.0, 1.0)));
    pSize(40.0);
    //pStartingAge(0);

    //pRandomAccel(PDSphere(pVec(Position().x, Position().y, 0.0), 100.0));

    // Gravity.
    pGravity(pVec(0.0, 0.0, -0.001));

    // Bounce particles off a disc of radius 5.
    pBounce(-0.05, 1.0, 0.1, PDDisc(pVec(0, 0, 0), pVec(0, 0, 1), 5000000));

    // Kill particles below Z=0.
    pSink(false, PDPlane(pVec(0,0,0), pVec(0,0,1)));

    pKillOld(40);

    // Move particles to their new positions.
    pMove();

    // Finished when there are less than 1/10 of the original particles
    if (pGetGroupCount() < SPARKS/10) {
        pDeleteParticleGroups(particle_handle, particle_handle);
        return true;
    }
#endif // dedicated
#endif // particles

    lastTime=currentTime;

    return false;
}

void gSpark::InteractWith(eGameObject *,REAL ,int){}
eGameObject::ePassEdgeResult gSpark::PassEdge(const eWall *,REAL ,REAL ,int){return eContinue;}

void gSpark::Kill(){createTime=lastTime-100000;}


#ifndef DEDICATED
void gSpark::Render(const eCamera *cam){
    NDS_POLYS( NDS_POLY_EFFECTS );
#ifdef __NDS__
    // skip sparks behind the camera, like gCycle::Render. They fly up to 4
    // units away from where they started.
    if ( cam )
    {
        REAL ahead = eCoord::F( pos - cam->CameraPos(), cam->CameraDir() );
        if ( ahead < -( 8 + fabs( cam->CameraZ() ) ) * sqrt( cam->CameraDir().NormSquared() ) )
            return;
    }

    glDisable(GL_TEXTURE_2D);

    int const sinceTimestep = sg_toFixed( se_GameTime() - lastTime );
    int const agoMax = 65536 / 5;    // .2 seconds
    int const fade = 65536 * 3 / 2;  // 1.5: invisible at heat -1.5, solid from -.5

    // all sparks of one color, then all of the other: fewer color changes
    BeginLines();
    for ( int odd = 1; odd >= 0; --odd )
    {
        int lastAlpha = -1;
        for ( int i = odd; i < SPARKS; i += 2 )
        {
            Particle const & p = particles[i];

            int alpha = ( ( p.heat + fade ) * 31 + 32768 ) >> 16;
            if ( alpha > 31 ) alpha = 31;
            if ( alpha <= 0 ) continue;
            if ( alpha != lastAlpha )
            {
                lastAlpha = alpha;
                REAL a = alpha / 31.0f;
                if ( odd )
                    glColor4f( sparkowncolor_r, sparkowncolor_g, sparkowncolor_b, a );
                else
                    glColor4f( sparkenemycolor_r, sparkenemycolor_g, sparkenemycolor_b, a );
            }

            int ago = p.sinceBreak + sinceTimestep;
            if ( ago > agoMax ) ago = agoMax;
            int const back = ago * 4 / 5;

            int tail[3];
            for ( int k = 0; k < 3; ++k )
                tail[k] = p.x[k] - sg_mulFixed( p.v[k], back );
            sr_ndsLineFixed( p.x, tail );
        }
    }
    RenderEnd();
#elif !defined( USEPARTICLES )
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);

    //glMatrixMode(GL_MODELVIEW);
    //glPushMatrix();
    //glLoadIdentity();

    //glDisable(GL_TEXTURE);
    glDisable(GL_TEXTURE_2D);

    BeginLines();
    for (int i=SPARKS-1;i>=0;i--){
    #define rmax 1.2
    #define gmax 1.1
        REAL ago=.2;
        if (ago>se_GameTime()-lastBreak[i])
            ago=se_GameTime()-  lastBreak[i];

        REAL a=heat[i]+1.5;
        if (a>1) a=1;
        if (a<0) a=0;

        if(!white_sparks) {
            if(i%2)
                glColor4f(sparkowncolor_r,sparkowncolor_g,sparkowncolor_b,a);
            else
                glColor4f(sparkenemycolor_r,sparkenemycolor_g,sparkenemycolor_b,a);
        }
        else {
            REAL r=heat[i]+1;
            if (r>rmax) r=rmax;
            if (r>1) r=2-r;
            if (r<0) r=0;
            REAL g=heat[i]+.5;
            if (g>gmax) g=gmax;
            if (g>1) g=2-g;
            if (g<0) g=0;
            REAL b=heat[i];
            if (b>1) b=1;
            if (b<0) b=0;

            glColor4f(r,g,b,a);
        }

        x[i].RenderVertex();
        preLastX[i]=x[i];
        preLastX[i]+=xDot[i]*(-ago*.8);

        preLastX[i].RenderVertex();
        preLastX[i]=lastX[i];
        lastX[i]=x[i];
    }
    RenderEnd();
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    //glPopMatrix();
#else
    pCurrentGroup(particle_handle);
    int cnt = (int)pGetGroupCount();
    if(cnt < 1) return;

    float *ptr;
    size_t flstride, pos3Ofs, posB3Ofs, size3Ofs, vel3Ofs, velB3Ofs, color3Ofs, alpha1Ofs, age1Ofs;

    cnt = (int)pGetParticlePointer(ptr, flstride, pos3Ofs, posB3Ofs,
                                   size3Ofs, vel3Ofs, velB3Ofs, color3Ofs, alpha1Ofs, age1Ofs);
    if(cnt < 1) return;

    glEnableClientState(GL_COLOR_ARRAY);
    glColorPointer(4, GL_FLOAT, int(flstride) * sizeof(float), ptr + color3Ofs);

    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(3, GL_FLOAT, int(flstride) * sizeof(float), ptr + pos3Ofs);

    glDrawArrays(GL_POINTS, 0, cnt);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
#endif
}

/*
void gSpark::SoundMix(Sint16 *dest,unsigned int len,
                      int viewer,REAL rvol,REAL lvol, REAL dopplerPitch){
    //  sound.Mix(dest,len,viewer,rvol*.5,lvol*.5,4);
}*/
#endif
