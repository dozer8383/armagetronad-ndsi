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

#include "rNDSProfile.h"
#include "rGL.h"
#include "eGameObject.h"
#include "uInputQueue.h"
#include "eTimer.h"
#include "eTess2.h"
#include "eWall.h"
#include "tConsole.h"
#include "rScreen.h"

#include "eSound.h"
#include "eSoundMixer.h"

#include "eAdvWall.h"
#include "eGrid.h"
#include "uInput.h"
#include "tMath.h"
#include "nConfig.h"
#include "eTeam.h"

#include <algorithm>
#include <stdint.h>
#include <string.h>

uActionPlayer eGameObject::se_turnRight("CYCLE_TURN_RIGHT", -10);
static uActionTooltip se_turnRightTooltip( uActionTooltip::Level_Essential, eGameObject::se_turnRight, 2, &ePlayer::VetoActiveTooltip );

uActionPlayer eGameObject::se_turnLeft("CYCLE_TURN_LEFT", -10);
static uActionTooltip se_turnLeftTooltip( uActionTooltip::Level_Essential, eGameObject::se_turnLeft, 2, &ePlayer::VetoActiveTooltip );


// entry and deletion in the list of all gameObjects
void eGameObject::AddToList(){
    eSoundLocker locker;

    if ( id < 0 )
        AddRef();

    grid->gameObjectsInactive.Remove(this,inactiveID);
    grid->gameObjects.Add(this,id);
}
void eGameObject::RemoveFromList(){
    eSoundLocker locker;

    int oldID = id;

    currentFace = 0;

    grid->gameObjects.Remove(this,id);
    grid->gameObjectsInactive.Add(this,inactiveID);

    if ( oldID >= 0 )
        Release();
}

void eGameObject::RemoveFromListsAll(){
    eSoundLocker locker;

    int oldID = id;

    currentFace = 0;

    grid->gameObjects.Remove(this,id);
    grid->gameObjectsInactive.Remove(this,inactiveID);
    grid->gameObjectsInteresting.Remove(this,interestingID);

    if ( oldID >= 0 )
        Release();

}

void eGameObject::RemoveFromGame()
{
    tJUST_CONTROLLED_PTR< eGameObject > keepAlive;
    if ( id >= 0 )
        keepAlive = this;

    OnRemoveFromGame();
    DoRemoveFromGame();
}


// called on RemoveFromGame(). Call base class implementation, too, in your implementation.
void eGameObject::OnRemoveFromGame()
{
    // remove from grid
    currentFace = 0;

    // remove from lists
    RemoveFromListsAll();
}


// called on RemoveFromGame(). Do not call base class implementation of this function, don't expect to get called from subclasses.
void eGameObject::DoRemoveFromGame()
{
    // simply delete
    delete this;
}


eGameObject::eGameObject(eGrid *g,const eCoord &p,const eCoord &d,eFace *currentface,bool autodel)
        :autodelete(autodel),pos(p),dir(d),z(0),grid(g){
    tASSERT(g);
    urgentSimulationRequested_=false;
    currentFace=currentface;
    checkedFace_=NULL;
    lastTime=se_GameTime();
    id=-1;
    interestingID=-1;
    inactiveID=-1;
    if ( lastTime < 0 )
        lastTime=0;
    team = 0;
    _born = 0;
}

eGameObject::~eGameObject(){
    currentFace = 0;
    RemoveFromListsAll();
    tCHECK_DEST;
}

// returns the type of this object (important for interaction of
// two gameObjects)
//gameobject_type gameobject::type(){return ArmageTron_GENERIC;}

// makes two gameObjects interact:
void eGameObject::InteractWith(eGameObject *,REAL,int){}

// what happens if we pass eWall w?
eGameObject::ePassEdgeResult eGameObject::PassEdge(const eWall* w, REAL time, REAL alpha, int recursion)
{
    if (EdgeIsDangerous(w, time, alpha))
    {
        Kill();
        return eAbort;
    }
    else
    {
        return eContinue;
    }
}

static int se_moveTimeout = 100;
static tSettingItem<int> se_moveTimeoutC("GAMEOBJECT_MOVE_TIMEOUT", se_moveTimeout);

// data structures for storing temp wall collisions
struct eTempEdgePassing
{
    eWall *wall; //!< the wall the object collides with
    REAL ratio;  //!< the location of the collision point on the wall
};

// The collisions sorted by the position along the movement, like in a std::multimap,
// but without a memory allocation for each of them. There are rarely more than a few.
class eTempEdgeMap
{
public:
    struct Entry
    {
        REAL first;
        eTempEdgePassing second;
    };
    typedef Entry const * const_iterator;

    eTempEdgeMap(): entries_( few_ ), len_( 0 ), capacity_( FEW ) {}
    ~eTempEdgeMap()
    {
        if ( entries_ != few_ )
            delete[] entries_;
    }

    void insert( REAL ratio, eTempEdgePassing const & passing )
    {
        if ( len_ == capacity_ )
        {
            Entry * more = new Entry[ capacity_ *= 2 ];
            std::copy( entries_, entries_ + len_, more );
            if ( entries_ != few_ )
                delete[] entries_;
            entries_ = more;
        }
        int i = len_++;
        for ( ; i > 0 && st_Order( entries_[i-1].first ) > st_Order( ratio ); --i )
            entries_[i] = entries_[i-1];
        entries_[i].first = ratio;
        entries_[i].second = passing;
    }

    const_iterator begin() const { return entries_; }
    const_iterator end() const { return entries_ + len_; }
private:
    eTempEdgeMap( eTempEdgeMap const & );
    eTempEdgeMap & operator = ( eTempEdgeMap const & );

    enum { FEW = 12 };
    Entry few_[FEW];
    Entry * entries_;
    int len_, capacity_;
};


// Floats compared as integers, cheap without a FPU: the order of the bits is the
// order of the values if at least one of them is positive.
static inline int32_t se_Bits( REAL f )
{
    int32_t bits;
    static_assert( sizeof( bits ) == sizeof( f ), "REAL is not a 32 bit float" );
    memcpy( &bits, &f, sizeof( bits ) );
    return bits;
}
// the same for the absolute value
static inline int32_t se_AbsBits( REAL f )
{
    return se_Bits( f ) & 0x7fffffff;
}
// checks 0 <= f <= max (false for -0)
static inline bool se_InRange( REAL f, REAL max )
{
    return uint32_t( se_Bits( f ) ) <= uint32_t( se_Bits( max ) );
}

// One step of a walk along a straight line through the grid: finds the edge the
// line leaves a face through. Only handles the clear cases, where the line keeps
// its distance from all corners; the edge then follows from the sides the corners
// are on. eGameObject::Move()'s search, which rates all edges with about five
// divisions each, does the rest. In the clear cases, the search would pick the
// same edge, and the crossing is calculated with the same operations here, so it
// makes no difference to the results which of the two was used. Take care to keep
// it that way: clients and servers need to agree on them.
class eStraightExit
{
public:
    eHalfEdge * edge;  // the edge to leave through
    eCoord      cross; // the point where that happens
    REAL        edgeRatio; // its position along the edge

    eStraightExit( eCoord const & start, eCoord const & stop )
    : edge( NULL ), edgeRatio( .5 ), start_( start ), stop_( stop ), line_( stop - start )
    , lineSquared_( eCoord::F( line_, line_ ) ), along_( 0 )
    , parallel_( ( fabsf( line_.x ) + fabsf( line_.y ) ) * REAL( 2.5E-7 ) )
    {
    }

    // position of the crossing along the whole line
    REAL Ratio() const { return along_ / lineSquared_; }

    // face: the face to leave, pos: current position, vec: stop - pos,
    // length: |vec.x| + |vec.y|, in: the edge the face was entered through.
    // Returns false if the case is not clear or if stop may be inside the face.
    bool Find( eFace const & face, eCoord const & pos, eCoord const & vec, REAL length, eHalfEdge const * in )
    {
        eHalfEdge * edges[3];
        edges[0] = face.Edge();
        edges[1] = edges[0]->Next();
        edges[2] = edges[1]->Next();
        if ( edges[2]->Next() != edges[0] )
            return false;

        // The distance to keep from the corners. .01 is also the highest score
        // the search gives an edge; it subtracts the distance between the line
        // and the crossing. That's (almost) 0 for the right edge, and at least
        // this for the others.
        REAL const minDistance = length * REAL( .01 );
        int32_t const minDistanceBits = se_Bits( minDistance );

        // the sides of the line the corners are on
        int left = 0;
        for ( int i = 0; i < 3; ++i )
        {
            REAL side = ( *edges[i]->Point() - pos ) * vec;
            if ( se_AbsBits( side ) < minDistanceBits )
                return false;
            if ( se_Bits( side ) > 0 )
                left |= 1 << i;
        }

        // the line leaves where they change from right to left
        static signed char const exits[8] = { -1, 2, 0, 2, 1, 1, 0, -1 };
        int const exit = exits[left];
        if ( exit < 0 || edges[exit] == in )
            return false;

        eHalfEdge * const e = edges[exit];
        eCoord const & a = *e->Point();
        eCoord const & b = *edges[exit < 2 ? exit + 1 : 0]->Point();
        eCoord const edgeVec = b - a;

        // the end point needs to be clearly beyond that edge (see eFace::IsInside())
        if ( se_Bits( edgeVec * ( stop_ - b ) ) <= se_Bits( EPS ) )
            return false;

        // walls almost parallel to the line get a lower score
        if ( e->GetWall() )
        {
            REAL const across = edgeVec * vec;
            if ( se_Bits( across ) <= se_Bits( REAL( 1E-5 ) ) ||
                 se_Bits( across ) <= se_AbsBits( REAL( .0125 ) * eCoord::F( edgeVec, vec ) ) )
                return false;
        }

        // the crossing, see eHalfEdge::IntersectCareless() (first the condition
        // for almost parallel lines there, simplified to the safe side) ...
        REAL const inv = line_ * edgeVec;
        if ( se_AbsBits( inv ) <= se_Bits( parallel_ * ( fabsf( edgeVec.x ) + fabsf( edgeVec.y ) ) ) )
            return false;
        cross = start_ - line_ * ( ( ( start_ - a ) * edgeVec ) / inv );

        // ... and moved exactly onto the edge
        edgeRatio = eCoord::F( cross - a, edgeVec ) / eCoord::F( edgeVec, edgeVec );
        if ( !se_InRange( edgeRatio, 1 ) )
            return false;
        cross = a + edgeVec * edgeRatio;

        // was pos on the line?
        if ( se_AbsBits( vec * ( cross - pos ) ) > se_Bits( minDistance * REAL( .2 ) ) )
            return false;

        // is the crossing between start and stop?
        along_ = eCoord::F( cross - start_, line_ );
        if ( !se_InRange( along_, lineSquared_ ) )
            return false;

        edge = e;
        return true;
    }

private:
    eCoord const start_, stop_, line_;
    REAL const lineSquared_;
    REAL along_;          // position of the crossing along the line times lineSquared_
    REAL const parallel_; // limit factor for almost parallel edges
};

// Watches whether a movement gets closer to its target. The full calculation
// is put off while it obviously does.
class eApproach
{
public:
    eApproach(): lastDistance_( 1E+30 ), obvious_( 1E+30 ), pending_( 0 ) {}

    // takes the next vector to the target. Returns true if it is obviously closer
    // than the last one; otherwise, call IsCloser().
    bool IsObviouslyCloser( eCoord const & vec )
    {
        REAL const squared = vec.NormSquared();
        if ( se_Bits( squared ) >= se_Bits( obvious_ ) )
            return false;
        if ( pending_ == MAX_PENDING )
            Flush();
        squares_[ pending_++ ] = squared;
        SetObvious( squared );
        return true;
    }

    // the full check
    bool IsCloser( REAL distance )
    {
        Flush();
        if ( distance >= lastDistance_ )
        {
            obvious_ = 0;
            return false;
        }
        Add( distance );
        SetObvious( distance * distance );
        return true;
    }
private:
    // (lastDistance_ never gets lower than the last distance by more than EPS and rounding)
    void SetObvious( REAL squared ) { obvious_ = squared * REAL( 1 - 1.0/65536 ); }

    void Add( REAL distance )
    {
        if ( lastDistance_ > 1E+29 )
            lastDistance_ = distance * 1.1;
        lastDistance_ = .1 * lastDistance_ + distance * (.9 - EPS);
    }

    void Flush()
    {
        for ( int i = 0; i < pending_; ++i )
            Add( sqrtf( squares_[i] ) );
        pending_ = 0;
    }

    enum { MAX_PENDING = 16 };
    REAL lastDistance_;           // the (smoothed) distance of the last step
    REAL obvious_;                // squared distances below this are certainly closer
    REAL squares_[MAX_PENDING];   // squared distances not yet put into lastDistance_
    int pending_;
};


// moves
void eGameObject::Move( const eCoord &dest, REAL startTime, REAL endTime, bool useTempWalls )
{
    NDS_PROFILE( NDS_PROF_MOVE );
    diedWhileMoving_ = false;

#ifdef DEBUG
    grid->Check();
#endif
    if (!st_IsFinite(dest.x) || !st_IsFinite(dest.y))
    {
        st_Breakpoint();
        return;
    }

    eCoord start(pos),stop(dest);

    // clip movement to rim walls
    REAL clip = eWallRim::Clip(start,stop,-10);
    endTime = startTime + ( endTime - startTime ) * clip;

    grid->Range(stop.NormSquared());

#ifdef DEBUG
    if (!std::isfinite(stop.x) || !std::isfinite(stop.y))
    {
        st_Breakpoint();

        stop = dest;
        eWallRim::Bound(stop,-10);

        return;
    }
#endif

    //  se_GridRange(dest.Norm_squared());
    eTempEdgeMap tempCollisions;

    // check all the currently drawn eWalls:

    if ( useTempWalls )
    {
        // bounding box of the movement, with a margin for rounding: walls
        // outside of it can't be crossed, and the full intersection test
        // (divisions, an allocation) is skipped for them
        // (only calculated if it is needed, compared as integers)
        static const REAL boxMargin = .01;
        bool haveBox = false;
        int32_t minX = 0, maxX = 0, minY = 0, maxY = 0;

        // and this keeps us from even looking at most of them
        eWallBoxes::Movement const movement( start, stop );
        eWallBoxes & boxes = grid->wallsNotYetInsertedBoxes;

        for(int i=boxes.Len()-1;i>=0;i--){
            if ( movement.Misses( boxes[i] ) )
                continue;
            const eHalfEdge *other_e=grid->wallsNotYetInserted[i]->Edge();
            if (//!sg_netPlayerWalls(i)->Preliminary() &&
                other_e->Point() && other_e->Other() && other_e->Other()->Point()){
                eCoord const & a = *other_e->Point();
                eCoord const & b = *other_e->Other()->Point();
                if ( !boxes[i].Known() )
                    boxes.Set( i, a, b );
                if ( !haveBox )
                {
                    haveBox = true;
                    minX = st_Order( std::min( start.x, stop.x ) - boxMargin );
                    maxX = st_Order( std::max( start.x, stop.x ) + boxMargin );
                    minY = st_Order( std::min( start.y, stop.y ) - boxMargin );
                    maxY = st_Order( std::max( start.y, stop.y ) + boxMargin );
                }
                int32_t const ax = st_Order( a.x ), ay = st_Order( a.y ), bx = st_Order( b.x ), by = st_Order( b.y );
                if ( ( ax < minX && bx < minX ) || ( ax > maxX && bx > maxX ) ||
                     ( ay < minY && by < minY ) || ( ay > maxY && by > maxY ) )
                {
                    continue;
                }
                eCoord new_cross;
                REAL e_ratio, o_ratio;
                if ( eHalfEdge::Intersect( start, stop, other_e, new_cross, e_ratio, o_ratio ) ){
                    int32_t const e = st_Order( e_ratio ), o = st_Order( o_ratio ), one = st_Order( 1 );
                    if (0<=e && one>=e && 0<=o && one>=o)
                    { // find the fall
                        eWall *w = other_e->GetWall();
                        if (!w)
                        {
                            w = other_e->Other()->GetWall();
                            o_ratio = 1-o_ratio;
                        }
                        if (w)
                        {
                            // insert data into map structure for later processing
                            eTempEdgePassing passing;
                            passing.wall = w;
                            passing.ratio = o_ratio;
                            tempCollisions.insert( e_ratio, passing );
                        }
                    }
                }
            }
        }
    }

    // find a replacement face if required
    FindCurrentFace();

    // where the walk through the grid starts
    eCoord const walkStart = pos;

    // does FindCurrentFace() have nothing to do at the end?
    bool stopChecked = false;

    if (currentFace){
        // start iterator for collisions with temporary walls
        eTempEdgeMap::const_iterator currentTempCollision = tempCollisions.begin();

        int timeout = se_moveTimeout;

        eApproach approach;        // checks we're getting closer to stop
        eHalfEdge *in    = NULL;   // incoming edge to prevent entdless loop

        eStraightExit exit( start, stop );
        // the straight walk's tolerances cover rounding errors for grids up to this size
        bool const straightGrid = grid->maxNormSquared < 5E+7;
        // and distances to stop above this
        REAL straightLength = -1;

        while (currentFace && timeout >0){
            // the vector to our destination:
            eCoord vec=stop - pos;

            REAL const length = fabsf( vec.x ) + fabsf( vec.y );
            if ( se_Bits( straightLength ) < 0 )
                straightLength = std::max( REAL( 1E-4 ), 3 * EPS * length );

            // try the quick way first
            bool const straight = straightGrid && se_Bits( length ) > se_Bits( straightLength ) &&
                                  exit.Find( *currentFace, pos, vec, length, in );
            if ( !straight && currentFace->IsInside(stop, stopChecked) )
                break;
            stopChecked = false;

            // count down timeout if we're moving into the wrong direction
            if ( straight && approach.IsObviouslyCloser( vec ) )
            {
                timeout = se_moveTimeout;
            }
            else
            {
                REAL const distance = vec.Norm();
                if ( !approach.IsCloser( distance ) )
                {
                    timeout--;
                }
                else
                {
                    timeout = se_moveTimeout;

                    // check if the target has been reached within tolerance; it can only make matters
                    // worse then to continue, even if the current face claims we're not part of it.
                    if ( distance <= EPS * ( stop - walkStart ).Norm() )
                    {
                        // st_Breakpoint();
                        break;
                    }
                }
            }
            eHalfEdge *best  = exit.edge;           // the best face to leave
            REAL bestERatio  = .5;
            REAL bestRRatio  = exit.edgeRatio;
            eCoord bestCross = exit.cross;

            if ( !straight )
            {
                eHalfEdge *run   = currentFace->Edge(); // runs through all edges of the face
                eHalfEdge *end   = run;
                REAL bestScore   = -10.0;
                REAL const distance = vec.Norm();
                best             = NULL;
                bestRRatio       = .5;
                bestCross        = eCoord(0,0);

#ifdef DEBUG_X
rerun:
#endif
                // look for the best way out
                do
                {
                    run = run->Next();

                    if (run == in) // never leave through the edge we entered
                        continue;

                    eCoord runVec = run->Vec();

                    REAL score = runVec * vec / ( se_EstimatedRangeOfMult( runVec, vec ) + EPS );
                    static const REAL smallBias = .01;

                    // keep a bit of the score, but not too much. We want to
                    // sort out exactly parallel walls here.
                    if ( score > smallBias || ( score > 0 && !run->GetWall() ) )
                        score = smallBias;

                    eCoord cross = eHalfEdge::IntersectCareless( start, stop, run );

                    // project crossing to face edge without score penalty
                    REAL run_ratio = run->Ratio(cross);
                    if ( !good( run_ratio ) )
                    {
                        // score -= 100;
                        run_ratio = .5;
                    }

                    if (run_ratio < 0)
                    {
                        // score += run_ratio;
                        run_ratio = 0;
                    }
                    else if (run_ratio > 1)
                    {
                        // score += (1-run_ratio);
                        run_ratio = 1;
                    }
                    cross = *run->Point() + run->Vec() * run_ratio;

                    // determine how far off the movement edge the modified intersection lies
                    REAL e_side  = vec * ( cross - pos ) / distance;
                    score -= fabs( e_side );
                    // REAL run_side  = runVec * ( cross - *run->Point() ) / runVec.NormSquared();

                    REAL e_ratio   = eCoord::V( start, cross, stop );

                    // see whether the intersection is beyond the end points of the movement vector
                    if ( !good( e_ratio ) )
                    {
                        score -= 100;
                        e_ratio = .5;
                    }

                    if (e_ratio < 0)
                    {
                        score += e_ratio;
                        e_ratio = 0;
                    }
                    else if (e_ratio > 1)
                    {
                        score += (1-e_ratio);
                        e_ratio = 1;
                    }

                    if (score > bestScore)
                    {
                        best       = run;
                        bestScore  = score;
                        bestERatio = e_ratio;
                        bestRRatio = run_ratio;
                        bestCross  = cross;
                    }

                }
                while (run != end);

#ifdef DEBUG_X
                if ( !good( bestScore ) || bestScore < -50 )
                {
                    st_Breakpoint();
                    goto rerun;
                }
#endif
            }

#define TIME( ratio ) ( startTime+(endTime-startTime)*( ratio ) )

            if (best)
            {
                // the time of the crossing only matters if there is a wall to pass
                bool const passing = currentTempCollision != tempCollisions.end() || best->GetWall() ||
                                     ( best->Other() && best->Other()->GetWall() );
                if ( straight && passing )
                    bestERatio = exit.Ratio();

                // handle stored temp collisions
                while ( currentTempCollision != tempCollisions.end() && (*currentTempCollision).first < bestERatio )
                {
                    eTempEdgePassing const & passing = (*currentTempCollision).second;
                    auto res = [&]{ NDS_PROFILE( NDS_PROF_PASSEDGE ); return PassEdge( passing.wall, TIME( (*currentTempCollision).first ), passing.ratio, 0 ); }();
                    if(res != eContinue)
                    {
                        pos = passing.wall->Point(passing.ratio);
                        return;
                    }
                    ++ currentTempCollision;
                }

                REAL time = passing ? TIME( bestERatio ) : startTime;

                // move to the collision point
                pos = bestCross;

                // leave this face (through a wall)
                eWall*     w     = best->GetWall();
                if (w)
                {
                    auto res = [&]{ NDS_PROFILE( NDS_PROF_PASSEDGE ); return PassEdge(w,time,bestRRatio,0); }();
                    if(res != eContinue)
                    {
                        return;
                    }
                }

                // set next incoming edge
                tASSERT(best->Other());
                in          = best->Other();

                // enter the next face (through a wall)
                if (in)
                {
                    bestRRatio = 1-bestRRatio;
                    w = in->GetWall();

                    if (w)
                    {
                        auto res = [&]{ NDS_PROFILE( NDS_PROF_PASSEDGE ); return PassEdge(w,time,bestRRatio,0); }();
                        if(res != eContinue)
                        {
                            return;
                        }
                    }
                }

                // switch to the next face
                checkedFace_ = NULL;
                if (in)
                    currentFace=in->Face();
                else
                    currentFace=NULL;
            }
            else
            {
                timeout = 0;
            }
        }

        if (timeout <= 0)
            grid->requestCleanup = true;
        else
            pos=stop;

        // handle stored temp collisions
        while ( currentTempCollision != tempCollisions.end() )
        {
            stopChecked = false; // walls may react to this
            eTempEdgePassing const & passing = (*currentTempCollision).second;
            auto res = [&]{ NDS_PROFILE( NDS_PROF_PASSEDGE ); return PassEdge( passing.wall, TIME( (*currentTempCollision).first ), passing.ratio, 0 ); }();
            if(res != eContinue)
            {
                pos = passing.wall->Point(passing.ratio);
                return;
            }

            ++ currentTempCollision;
        }
    }
    else // !currentFace
    {
        // just move.
        pos = dest;
    }

    // not if the movement timed out
    // pos=stop;

    // find a replacement face if required
    if ( stopChecked )
    {
        checkedFace_ = currentFace;
        checkedPos_ = pos;
    }
    FindCurrentFace();

    //#ifdef DEBUG
    //se_CheckGrid();
    //#endif

    //if (id<0)
    //    currentFace = NULL;

    lastTime = endTime;
}

// emulate old bug allowing objects to tunnel through walls
static short se_bugTunnel = false;
static nSettingItem<short> se_bugTunnelConfig("BUG_TUNNEL",
        se_bugTunnel );

class eFaceFindFilter: public tConsoleFilter
{
    virtual void DoFilterLine( tString& line )
    {
        line = tString( "FindCurrentFace() is running, so this message probably means there is a BUG: " ) + line;
    }
};

void eGameObject::FindCurrentFace(){
    // did we already check exactly this?
    if ( checkedFace_ && checkedFace_ == static_cast< eFace * >( currentFace ) &&
         se_Bits( pos.x ) == se_Bits( checkedPos_.x ) && se_Bits( pos.y ) == se_Bits( checkedPos_.y ) &&
         currentFace->IsInGrid() )
        return;

    NDS_PROFILE( NDS_PROF_FINDFACE );
    // find a replacement for a removed face
    if ( currentFace && !currentFace->IsInGrid() )
    {
        if ( !se_bugTunnel )
        {
            currentFace = currentFace->FindReplacement( pos, Direction(), LastDirection() );
            if ( !currentFace && sn_GetNetState() != nCLIENT )
            {
                static bool warn = true;
                if (warn)
                {
                    tERR_WARN("Possible phase bug!\n");
                }

                warn = false;
            }
        }
        else
        {
            // allow tunneling through walls
            currentFace = NULL;
        }
    }

    // don't fetch a new current face if you're out of the game
    if ( !currentFace && GOID() < 0 )
    {
#ifdef DEBUG
        con << "Attempting to get a current face, but object is not in game.\n";
        st_Breakpoint();
#endif        
        return;
    }

    // did that do the trick? If no, use brute force.
    if ( !currentFace )
        currentFace = grid->FindSurroundingFace(pos);

    if ( currentFace )
    {
        // check if the position lies inside the current triangle
        REAL insideness = currentFace->Insideness(pos);
        if ( !( insideness < 0 ) )
        {
            checkedFace_ = currentFace;
            checkedPos_ = pos;
        }
        else
        {
            eFaceFindFilter filter;
            // if ( sn_GetNetState() != nCLIENT )
            //    con << "insideness = " << insideness << "\n";

            // no. Find the center of the current face.
            int i;
            eCoord center;
            eHalfEdge * run = currentFace->Edge();
            for ( i = 2; i >= 0; --i )
            {
                run = run->Next();
                center = center + ( *run->Point() - pos );
            }
            eCoord centerToPos = -center*(1/3.0);
            center = pos - centerToPos;
  
            // find a position that lies just inside the current triange
            REAL centerInsideness = currentFace->Insideness(center);
            eCoord inside;
            
            if( centerInsideness < 0 )
            {
                // this should not happen! but will, if the triangle has wrong orientation.
                inside = center;
            }
            else
            {
                REAL factor = ( -insideness/( centerInsideness - insideness ) );
                if ( factor > 1 )
                {
                    factor = 1;
                }
                inside = pos - centerToPos * factor;
            }

            static bool recurse = true;
            if ( recurse )
            {
                class RecursionGuard
                {
                public:
                    RecursionGuard( bool& recursion )
                            :recursion_( recursion )
                    {
                        recursion = false;
                    }

                    ~RecursionGuard()
                    {
                        recursion_ = true;
                    }

                private:
                    bool& recursion_;
                };

                RecursionGuard guard( recurse );

                // warp to the known good position and move back to where the
                // object should be
                eCoord oldPos = pos;
                pos = inside;
#ifdef DEBUG
                eFace * lastFace = currentFace;
#endif
                Move( oldPos, lastTime, lastTime, false );
                if(diedWhileMoving_) // ignore death exceptions and leave object where it would have died
                {
#ifdef DEBUG
                    // try again (yeah, this looks like a WTF, but it really helps in some cases because the situation has changed since the last try. /me blames floating points)
                    // besides, (now, this was changed) the start position changed.
                    pos = center;
                    currentFace = lastFace;
                    Move( oldPos, lastTime, lastTime, false );
                    diedWhileMoving_ = false;
#endif
                }

                recurse = true;
            }
            else
            {
                // alternative if true movement is not possible:
                // project current position into triangle
                run = currentFace->Edge();
                for ( i = 2; i >= 0; --i )
                {
                    run = run->Next();
                    eCoord centerToPoint = *run->Point() - center;
                    eCoord runVec = run->Vec();
                    REAL prod = centerToPoint * runVec;
                    if (prod < 0)
                    {
                        REAL toClamp = (centerToPos * runVec) / prod;
                        if ( toClamp > 1 )
                        {
                            centerToPos = centerToPos * (1/toClamp);
                        }
                    }
                }
                pos = center + centerToPos;
            }
        }
    }
}

// simulates behaviour up to currentTime:
bool eGameObject::Timestep(REAL t){
    lastTime = t;
    return 0;
}
// return value: shall this object be destroyed?

void eGameObject::OnRoundBegin(){}
void eGameObject::OnRoundEnd(){}
void eGameObject::OnBirth(){}

void eGameObject::EnsureBorn() {
    if (_born)
        return;
    _born = true;
    OnBirth();
}

void eGameObject::Kill(){}

bool eGameObject::diedWhileMoving_ = false;

eGameObject::ePassEdgeResult eGameObject::DieWhileMoving()
{
    diedWhileMoving_ = true;
    return eAbort;
}

bool eGameObject::DiedWhileMoving()
{
    bool ret = diedWhileMoving_;
    diedWhileMoving_ = false;
    return ret;
}

// draws it to the screen using OpenGL
void eGameObject::Render(const eCamera *){}
void eGameObject::Render2D(tCoord scale) const {}

// *******************************************************************************
// *
// *	RendersAlpha
// *
// *******************************************************************************
//!
//!		@return	True if alpha blending is used
//!
// *******************************************************************************
bool eGameObject::RendersAlpha() const{return false;}

// Cockpit
bool eGameObject::RenderCockpitFixedBefore(bool){return true;}
// return value: draw everything else?

// the same purpose, but called after main rendering
void eGameObject::RenderCockpitFixedAfter(bool){}
// virtual perspective
void eGameObject::RenderCockpitVirtual(bool){}


#ifdef POWERPAK_DEB
void eGameObject::PPDisplay(){
    PD_PutPixel(DoubleBuffer,
                se_X_ToScreen(pos.x),
                se_Y_ToScreen(pos.y),
                PD_CreateColor(DoubleBuffer,255,0,100));
    PD_PutPixel(DoubleBuffer,
                se_X_ToScreen(pos.x+1),
                se_Y_ToScreen(pos.y),
                PD_CreateColor(DoubleBuffer,255,0,100));
    PD_PutPixel(DoubleBuffer,
                se_X_ToScreen(pos.x-1),
                se_Y_ToScreen(pos.y),
                PD_CreateColor(DoubleBuffer,255,0,100));
    PD_PutPixel(DoubleBuffer,
                se_X_ToScreen(pos.x),
                se_Y_ToScreen(pos.y+1),
                PD_CreateColor(DoubleBuffer,255,0,100));
    PD_PutPixel(DoubleBuffer,
                se_X_ToScreen(pos.x),
                se_Y_ToScreen(pos.y-1),
                PD_CreateColor(DoubleBuffer,255,0,100));

}
#endif

// Receives control from player; nothing to do here
bool eGameObject::Act(uActionPlayer *,REAL){return false;}


bool eGameObject::TimestepThis(REAL currentTime,eGameObject *c){
#ifdef DEBUG
    c->grid->Check();
#endif

    diedWhileMoving_ = false;

    tJUST_CONTROLLED_PTR< eGameObject > keep( c ); // keep object alive

    c->EnsureBorn();

    REAL maxstep=.2;

    // be more careful when going back
    if (currentTime<c->lastTime)
        maxstep=.1;

    int number_of_steps=int(fabs((currentTime-c->lastTime)/maxstep));
    if (number_of_steps<1)
        number_of_steps=1;
    if ( number_of_steps > 10 )
    {
        number_of_steps = 10;
    }

    REAL lastTime=c->lastTime;

    bool ret=false;

    for(int i=1;i<=number_of_steps;i++)
    {
        // make current face valid
        c->FindCurrentFace();

        if (sn_GetNetState()!=nCLIENT)
            for(int j=c->grid->gameObjectsInteresting.Len()-1;j>=0;j--)
                c->InteractWith(c->grid->gameObjectsInteresting(j),currentTime,0);

        REAL timeThisStep = lastTime+i*(currentTime-lastTime)/number_of_steps;

        c->urgentSimulationRequested_ = false;
        ret = ret || c->Timestep(timeThisStep);
        c->FindCurrentFace();

        // see if the object refused to get simulated, if yes, give up
        if ( 2 * c->lastTime < timeThisStep + lastTime )
            break;
    }
    for(int timeout = 10; timeout >= 0 && c->urgentSimulationRequested_; --timeout )
    {
        // simulate on while events are pending
        c->urgentSimulationRequested_ = false;
        ret = ret || c->Timestep(currentTime);
        c->FindCurrentFace();
    }

#ifdef DEBUG
    c->grid->Check();
#endif

    return ret;
}

#ifdef DEDICATED
static REAL se_maxSimulateAhead = .1f;
static tSettingItem<REAL> se_maxSimulateAheadConf( "MAX_SIMULATE_AHEAD", se_maxSimulateAhead );
#endif

// what is left of this time for the gameobject to use up
static REAL se_maxSimulateAheadLeft = 0.0f;
REAL eGameObject::MaxSimulateAhead()
{
    return se_maxSimulateAheadLeft;
}

static REAL se_lazyLag = 0;
//! @return the maximum extra simulation time difference, on top of regular lag, caused by lazy simulation
REAL eGameObject::GetMaxLazyLag()
{
    return se_lazyLag;
}

//! @param lag the maximum extra simulation time difference, on top of regular lag, caused by lazy simulation
void eGameObject::SetMaxLazyLag( REAL lag )
{
    se_lazyLag = lag;
}

#ifdef __NDS__
void eGameObject::TimestepThisWrapper(eGrid * grid, REAL currentTime, eGameObject *c, REAL minTimestep, bool skipFarFrame )
#else
void eGameObject::TimestepThisWrapper(eGrid * grid, REAL currentTime, eGameObject *c, REAL minTimestep )
#endif
{
    su_FetchAndStoreSDLInput();

    REAL simTime=currentTime;
    // backdate the object a bit
#ifndef DEDICATED
    if (sn_GetNetState()==nCLIENT && !sr_predictObjects)
#endif
        simTime -= c->Lag();

    REAL maxSimTime = simTime;
#ifdef DEDICATED
    se_maxSimulateAheadLeft = se_maxSimulateAhead+se_lazyLag;

    REAL lagThreshold = c->LagThreshold();
    if( !c->urgentSimulationRequested_ )
    {
        // nothing interesting happening. add an extra portion of lag compensation
        simTime -= lagThreshold;

        if ( simTime < c->LastTime() + minTimestep )
        {
            // don't waste your time on too small timesteps
            return;
        }
    }
    else
    {
        maxSimTime += se_maxSimulateAheadLeft;
    }

#elif defined(__NDS__)
    // objects not drawn close to the camera recently are simulated every
    // second frame only; they catch up to currentTime on the next frame, so
    // this costs precision for a frame, not correctness. NDSFarFromCamera()
    // exempts our own cycle and those near the camera.
    if ( skipFarFrame && !c->urgentSimulationRequested_ && c->NDSFarFromCamera() )
    {
        return;
    }
#endif

    // check for teleports out of arena bounds
    if (!eWallRim::IsBound(c->pos,-20))
    {
        se_maxSimulateAheadLeft = 0;

        c->Kill();
        return;
    }

    // only simulate forward here
    if ( maxSimTime > c->lastTime )
    {
        if (TimestepThis(simTime,c))
        {
            if (c->autodelete)
                c->RemoveFromGame();
            else
            {
                c->currentFace=NULL;
                c->RemoveFromList();
            }
        }
    }

    se_maxSimulateAheadLeft = 0.0;
}

// does a timestep and all interactions for every eGameObject
void eGameObject::s_Timestep(eGrid *grid, REAL currentTime, REAL minTimestep)
{
#ifdef DEBUG
    grid->Check();
#endif

#ifdef __NDS__
    // toggles once per frame; flips which half of the frames skip objects
    // far from the camera (see TimestepThisWrapper/NDSFarFromCamera)
    static bool nds_skipFarFrame = false;
    nds_skipFarFrame = !nds_skipFarFrame;
#endif

    // simulate game objects
    for(int i=grid->gameObjects.Len()-1;i>=0;i--)
    {
        eGameObject * c = grid->gameObjects(i);
#ifdef __NDS__
        TimestepThisWrapper( grid, currentTime, c, minTimestep, nds_skipFarFrame );
#else
        TimestepThisWrapper( grid, currentTime, c, minTimestep );
#endif
    }

#ifdef DEBUG
    grid->Check();
#endif
}

#ifdef DEBUG
eGameObject *displayed_gameobject = 0;
#endif

void eGameObject::RenderAll(eGrid *grid, const eCamera *cam){
    //if (!sr_glOut)
    //    return;
    
    // first, we need to render all the non-alpha blended objects.
    // if we encounter non-alpha blended objects after alpha blended objects
    // have already been rendered, we need to re-sort them to the back.
    eGameObject * firstAlpha = NULL;
    for(int i=grid->gameObjects.Len()-1;i>=0;i--){
        su_FetchAndStoreSDLInput();
        if (sr_glOut){
            eGameObject * object = grid->gameObjects(i);
#ifdef DEBUG
            displayed_gameobject = object;
#endif

	    sr_CheckGLError();

	    object->Render(cam);

            bool thisAlpha = object->RendersAlpha();
            if ( !thisAlpha && firstAlpha )
            {
                // resort the object, switch places with the first alpha blended one.
                // This will only have an effect in the next frame,
                // but the small flickering error is to be tolerated, especially
                // since alpha blended game objects tend to gently fade in.
                int firstAlphaID = firstAlpha->id;

                eSoundLocker locker;
	       
                grid->gameObjects.Remove(firstAlpha,firstAlpha->id);
                grid->gameObjects.Add(firstAlpha,firstAlpha->id);
                grid->gameObjects.Remove(object,object->id);
                grid->gameObjects.Add(object,object->id);
                
                // the first alpha blended object no longer is the first. Look for
                // a replacement, only one object is a candidate.
                firstAlpha = 0;
                if ( firstAlphaID > 0 )
                {   
                    firstAlpha = grid->gameObjects(firstAlphaID - 1);
                    tASSERT( firstAlpha->RendersAlpha() );
                }
            }
            if ( thisAlpha && !firstAlpha )
            {
                // store first known alpha blending object
                firstAlpha = object;
            }
            sr_CheckGLError();

#ifdef DEBUG
            displayed_gameobject = 0;
#endif
        }
    }
}

#ifdef POWERPAK_DEB
void eGameObject::PPDisplayAll(){
    for(int i=gameObjects.Len()-1;i>=0;i--){
        if (pp_out) gameObjects(i)->PPDisplay();
    }
}
#endif


void eGameObject::DeleteAll(eGrid *grid){
    int i;
    for(i=grid->gameObjects.Len()-1;i>=0;i--)
    {
        eGameObject* o = grid->gameObjects(i);
        o->RemoveFromGame();
#ifdef POWERPAK_DEB
        if (pp_out) o->PPDisplay();
#endif
    }
}

eReferencableGameObject::eReferencableGameObject(eGrid *grid, const eCoord &p,const eCoord &d, eFace *currentface, bool autodelete)
: eGameObject( grid, p, d, currentface, autodelete )
{
}

// delegate real reference counting
void eReferencableGameObject::AddRef()
{
    tReferencable< eReferencableGameObject >::AddRef();
}

void eReferencableGameObject::Release()
{
    tReferencable< eReferencableGameObject >::Release();
}

void eReferencableGameObject::DoRemoveFromGame()
{
    // nothing needs to be done, the reference counting takes care of the destruction
}

eStackGameObject::eStackGameObject(eGrid *grid, const eCoord &p,const eCoord &d, eFace *currentface)
: eGameObject( grid, p, d, currentface, false )
{
}

void eStackGameObject::AddRef()
{
}

void eStackGameObject::Release()
{
}

void eStackGameObject::DoRemoveFromGame()
{
    // must not get called
    tERR_ERROR("Stack game object removed from game.");
}


