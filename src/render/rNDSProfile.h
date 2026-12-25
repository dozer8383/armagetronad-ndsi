/* Nintendo DS(i) port: frame-time profiler.
 *
 * NDS_PROFILE( NDS_PROF_xxx ) times the rest of the enclosing scope into a
 * bucket; nested scopes are subtracted from their parents, so buckets don't
 * overlap. The swap (rNDSSDL.cpp) shows the per-frame averages of the last
 * second on the status row; NDS_PROFILE_LOG 1 also appends all buckets to
 * profile.txt in the user directory (read it with ds-port/tools/profstat.py).
 * Compiles to nothing off the DS.
 */
#ifndef NDS_PROF_H
#define NDS_PROF_H

enum ndsProfBucket
{
    NDS_PROF_NET,      // network receive/send
    NDS_PROF_SIM,      // game simulation (timesteps)
    NDS_PROF_DRAW,     // building and submitting the 3D scene
    NDS_PROF_WAIT,     // swap: waiting for the vblank / geometry engine
    // parts of the simulation (shown together as "s" on the status row)
    NDS_PROF_SIM_WALLS,   // gNetPlayerWall::s_CopyIntoGrid
    NDS_PROF_SIM_CYCLES,  // gCycle::Timestep
    NDS_PROF_SIM_AI,      // gAIPlayer::Timestep
    NDS_PROF_SIM_CAMERA,  // eCamera::s_Timestep
    NDS_PROF_SENSOR,      // eSensor::detect (ray casts: rubber, AI, camera)
    NDS_PROF_MOVE,        // eGameObject::Move (walking the grid, wall collisions)
    NDS_PROF_FINDFACE,    // eGameObject::FindCurrentFace
    NDS_PROF_PASSEDGE,    // PassEdge callbacks from Move
    NDS_PROF_SOUND,       // nds_SoundUpdate: volume and pitch of the engines
    NDS_PROF_COUNT
};

#ifdef __NDS__

unsigned long long NDS_GetMicroseconds( void ); // rNDSSDL.cpp

struct ndsProfState
{
    unsigned total[NDS_PROF_COUNT]; // microseconds this period
    unsigned count[NDS_PROF_COUNT]; // number of scopes this period
    unsigned child;                 // time of nested scopes of the current one
};
extern ndsProfState nds_prof;

class ndsProfScope
{
public:
    explicit ndsProfScope( ndsProfBucket bucket )
    : bucket_( bucket ), start_( unsigned( NDS_GetMicroseconds() ) ), parentChild_( nds_prof.child )
    {
        nds_prof.child = 0;
    }
    ~ndsProfScope()
    {
        unsigned elapsed = unsigned( NDS_GetMicroseconds() ) - start_;
        nds_prof.total[bucket_] += elapsed - nds_prof.child;
        ++nds_prof.count[bucket_];
        nds_prof.child = parentChild_ + elapsed;
    }
private:
    ndsProfBucket bucket_;
    unsigned start_, parentChild_;
};

#define NDS_PROFILE_CAT2( a, b ) a##b
#define NDS_PROFILE_CAT( a, b ) NDS_PROFILE_CAT2( a, b )
#define NDS_PROFILE( bucket ) ndsProfScope NDS_PROFILE_CAT( ndsProfScope_, __LINE__ )( bucket )

// Lag of the other players as drawn (the lag-o-meter), for the profile log.
struct ndsLagState
{
    float sum;      // seconds, added up per cycle and frame
    unsigned count;
    float ping;     // seconds, to the server
};
extern ndsLagState nds_lag;

// polygons and time per part of the picture (same nesting rule). Independent
// of the buckets above: most of it is in NDS_PROF_DRAW, the last three are not.
enum ndsPolyBucket
{
    NDS_POLY_FLOOR,
    NDS_POLY_RIM,
    NDS_POLY_CYCLES,
    NDS_POLY_TRAILS,
    NDS_POLY_NAMES,
    NDS_POLY_EFFECTS, // explosions, sparks
    NDS_POLY_GPUWAIT, // waiting for the geometry engine to read a matrix back
    NDS_POLY_HUD,     // per frame tasks: cockpit, console, scores
    NDS_POLY_BOTTOM,  // bottom screen
    NDS_POLY_COUNT
};
int sr_ndsPolygonCount(); // rNDSRender.cpp
struct ndsPolyState
{
    unsigned total[NDS_POLY_COUNT]; // polygons this period
    unsigned time[NDS_POLY_COUNT];  // microseconds this period
    int child;
    unsigned childTime;
};
extern ndsPolyState nds_polys;

class ndsPolyScope
{
public:
    explicit ndsPolyScope( ndsPolyBucket bucket )
    : bucket_( bucket ), start_( sr_ndsPolygonCount() ), parentChild_( nds_polys.child )
    , startTime_( unsigned( NDS_GetMicroseconds() ) ), parentChildTime_( nds_polys.childTime )
    {
        nds_polys.child = 0;
        nds_polys.childTime = 0;
    }
    ~ndsPolyScope()
    {
        int n = sr_ndsPolygonCount() - start_;
        nds_polys.total[bucket_] += n - nds_polys.child;
        nds_polys.child = parentChild_ + n;
        unsigned elapsed = unsigned( NDS_GetMicroseconds() ) - startTime_;
        nds_polys.time[bucket_] += elapsed - nds_polys.childTime;
        nds_polys.childTime = parentChildTime_ + elapsed;
    }
private:
    ndsPolyBucket bucket_;
    int start_, parentChild_;
    unsigned startTime_, parentChildTime_;
};
#define NDS_POLYS( bucket ) ndsPolyScope NDS_PROFILE_CAT( ndsPolyScope_, __LINE__ )( bucket )

#else

#define NDS_PROFILE( bucket )
#define NDS_POLYS( bucket )

#endif

#endif
