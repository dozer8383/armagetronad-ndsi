/*

*************************************************************************

ArmageTron -- Just another Tron Lightcycle Game in 3D.
Copyright (C) 2008  Manuel Moos (manuel@moosnet.de) and the AA Development Team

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
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
  
***************************************************************************

*/

#include "rDisplayList.h"

#include "rScreen.h"

#ifdef DEBUG
#ifndef DEDICATED
#define LIST_STATS
#endif
#endif

#include "rRender.h"

#ifndef DEDICATED
#ifdef __NDS__
#include "rNDSRender.h"
// DS: lists hold recorded rRenderer output as packed GPU commands (see
// rNDSRender.cpp). Recording never executes, so they always work like CAC.
static inline GLuint sr_GenList()                  { return sr_ndsGenList(); }
static inline void   sr_NewList( GLuint l, bool )  { sr_ndsNewList( l ); }
static inline void   sr_EndList()                  { sr_ndsEndList(); }
static inline void   sr_CallList( GLuint l )       { sr_ndsCallList( l ); }
static inline void   sr_DeleteList( GLuint l )     { sr_ndsDeleteList( l ); }
static inline bool   sr_ListCompileOnly()          { return true; }
#else
static inline GLuint sr_GenList()                  { return glGenLists( 1 ); }
static inline void   sr_NewList( GLuint l, bool compileOnly )
{
    glNewList( l, compileOnly ? GL_COMPILE : GL_COMPILE_AND_EXECUTE );
}
static inline void   sr_EndList()                  { glEndList(); }
static inline void   sr_CallList( GLuint l )       { glCallList( l ); }
static inline void   sr_DeleteList( GLuint l )     { glDeleteLists( l, 1 ); }
static inline bool   sr_ListCompileOnly()          { return sr_useDisplayLists == rDisplayList_CAC; }
#endif
#endif

#ifdef LIST_STATS
class rListCounter
{
public:
    enum Type
    {
        Use,    // display list used
        Create, // created
        Not,    // not used
        COUNT
    };

    rListCounter(){ count_[Use] = count_[Create] = count_[Not] = 0; }
    void Count( Type type )
    {
        count_[type]++;
    }
    ~rListCounter()
    {
        std::cout << "Display Lists Created: " << count_[Create] << ", used: " << count_[Use]
                  << " and passed: " << count_[Not] << ".\n";
    }
private:
    unsigned int count_[COUNT];
};

static rListCounter sr_counter;
#endif

#ifndef DEDICATED
static rDisplayList * se_displayListAnchor = NULL;
#endif

rDisplayList::rDisplayList()
#ifndef DEDICATED
    : tListItem< rDisplayList >( se_displayListAnchor )
    , list_( 0 )
    , inhibit_( 0 )
    , filling_( false )
#endif
{
}

rDisplayList::~rDisplayList()
{
#ifndef DEDICATED
    tASSERT( !filling_ );

    Clear();

    tASSERT( !list_ );
#endif
}

static rDisplayListFiller * sr_currentFiller = NULL;

//! check whether a displaylist is currently being recorded.
bool rDisplayList::IsRecording()
{
    return sr_currentFiller;
}

// calls the display list, returns true if there was a list to call
bool rDisplayList::OnCall()
{
#ifndef DEDICATED
    tASSERT( !filling_ );

    // abort previous glBegin block
    RenderEnd();

    // no playback while another list is recorded; this
    // gives us a chance to agglomerate primitives.
    if ( IsRecording() )
    {
        return false;
    }

    if ( inhibit_ > 0 )
    {
        if ( list_ )
            Clear( 0 );
        --inhibit_;
        return false;
    }

#ifdef __NDS__
    // recorded with another world scale (3D vs 2D pass, other arena)
    if ( list_ && !sr_ndsListUsable( list_ ) )
        Clear( 0 );
#endif

    if ( list_ )
    {
#ifdef LIST_STATS
        sr_counter.Count( rListCounter::Use );
#endif
        sr_CallList( list_ );
        return true;
    }
#endif

    return false;
}

//! clears the display list and don't regenerate it for the next few calls
void rDisplayList::Clear( int inhibitGeneration )
{
#ifndef DEDICATED
    // clear the list
    if ( !filling_ && list_ )
    {
        // abort previous glBegin block
        if ( renderer )
        {
            RenderEnd();
        }

        sr_DeleteList( list_ );
        list_ = 0;
    }
    else
    {
        // clear it later
        if ( list_ && inhibitGeneration < 1 )
        {
            inhibitGeneration = 1;
        }
    }

    // memorize inhibit counter
    if ( inhibit_ < inhibitGeneration )
    {
        inhibit_ = inhibitGeneration;
    }
#endif
}

// clears all display lists
void rDisplayList::ClearAll()
{
#ifndef DEDICATED
    Cancel();
    tASSERT(!IsRecording());

    rDisplayList *run = se_displayListAnchor;
    while (run)
    {
        tASSERT( !run->filling_ );
        run->Clear();
        tASSERT( !run->list_ );
        run = run->Next();
    }
#endif
}

// cancels recording of current display list
void rDisplayList::Cancel()
{
#ifndef DEDICATED
    if ( sr_currentFiller )
    {
        sr_currentFiller->list_.Clear(0);
        sr_currentFiller->Stop();
    }
#endif
}

rDisplayListAlphaSensitive::rDisplayListAlphaSensitive()
: lastAlpha_( sr_alphaBlend )
{}

bool rDisplayListAlphaSensitive::OnCall()
{
    // check whether crucial settings changed
    if ( sr_alphaBlend != lastAlpha_ )
    {
        lastAlpha_ = sr_alphaBlend;
        return false;
    }

    return rDisplayList::OnCall();
}

//! constructor, automatically starting to fill teh list
rDisplayListFiller::rDisplayListFiller( rDisplayList & list, bool respectBlacklist )
#ifndef DEDICATED
    : list_( list )
#endif
{
    Start( respectBlacklist );
}

// starts filling the display list
void rDisplayListFiller::Start( bool respectBlacklist )
{
#ifndef DEDICATED
#ifdef __NDS__
    // DS: replaying a list only copies packed commands into the geometry
    // FIFO, while drawing directly costs ~40 us of float work per polygon;
    // lists are always on (USE_DISPLAYLISTS defaults to off: only NVIDIA
    // desktop drivers get them)
    bool useList = list_.inhibit_ == 0 && !sr_currentFiller;
#else
    bool useList = sr_useDisplayLists != rDisplayList_Off && list_.inhibit_ == 0 && !sr_currentFiller;
#endif

    // don't ever use display lists if they are blacklisted
#ifndef DEBUG_X
    if ( sr_blacklistDisplayLists && respectBlacklist )
    {
        useList = false;
    }
#endif

    if ( useList )
    {
#ifdef LIST_STATS
        sr_counter.Count( rListCounter::Create );
#endif
        if ( !list_.list_ )
        {
            list_.list_=sr_GenList();
            tASSERT( list_.list_ );
        }
        sr_NewList( list_.list_, sr_ListCompileOnly() );
        list_.filling_ = true;
        sr_currentFiller = this;
    }
    else if ( list_.inhibit_ > 0 )
    {
        --list_.inhibit_;
    }

#ifdef LIST_STATS
    if ( !useList && !sr_currentFiller )
    {
        sr_counter.Count( rListCounter::Not );
    }
#endif
#endif
}

rDisplayListFiller::~rDisplayListFiller()
{
    Stop();
}

//! stops filling the display list (done automatically on destruction)
void rDisplayListFiller::Stop()
{
#ifndef DEDICATED
    if ( list_.filling_ )
    {
        tASSERT( list_.list_ );
        tASSERT( sr_currentFiller == this );

        // close previous glBegin block
        RenderEnd();

        sr_currentFiller = 0;
        list_.filling_ = false;
        sr_EndList();

        if ( sr_ListCompileOnly() )
        {
            // call the list, making sure it really gets executed
            int inhibit = list_.inhibit_;
            list_.inhibit_ = 0;
            list_.Call();
            list_.inhibit_ = inhibit;
        }
    }

    // to debug, clearing every display list may be useful:
    // list_.Clear(0);
#endif
}

static rCallbackBeforeScreenModeChange sr_unload( &rDisplayList::ClearAll );
