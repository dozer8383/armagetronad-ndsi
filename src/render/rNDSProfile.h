/* Nintendo DS(i) port: frame-time profiler.
 *
 * NDS_PROFILE( NDS_PROF_xxx ) times the rest of the enclosing scope into a
 * bucket; nested scopes are subtracted from their parents, so buckets don't
 * overlap. The swap (rNDSSDL.cpp) shows the per-frame averages of the last
 * second on the status row. Compiles to nothing off the DS.
 */
#ifndef NDS_PROF_H
#define NDS_PROF_H

enum ndsProfBucket
{
    NDS_PROF_NET,      // network receive/send
    NDS_PROF_SIM,      // game simulation (timesteps)
    NDS_PROF_DRAW,     // building and submitting the 3D scene
    NDS_PROF_WAIT,     // swap: waiting for the vblank / geometry engine
    NDS_PROF_COUNT
};

#ifdef __NDS__

unsigned long long NDS_GetMicroseconds( void ); // rNDSSDL.cpp

struct ndsProfState
{
    unsigned total[NDS_PROF_COUNT]; // microseconds this period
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
        nds_prof.child = parentChild_ + elapsed;
    }
private:
    ndsProfBucket bucket_;
    unsigned start_, parentChild_;
};

#define NDS_PROFILE_CAT2( a, b ) a##b
#define NDS_PROFILE_CAT( a, b ) NDS_PROFILE_CAT2( a, b )
#define NDS_PROFILE( bucket ) ndsProfScope NDS_PROFILE_CAT( ndsProfScope_, __LINE__ )( bucket )

#else

#define NDS_PROFILE( bucket )

#endif

#endif
