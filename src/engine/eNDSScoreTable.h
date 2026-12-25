/* Nintendo DS(i) port: layout helpers for the score tables (player list
 * from ePlayerNetID::RankingGraph, team list from eTeam::RankingGraph).
 *
 * The desktop tables use fixed screen fractions and .06 high rows; on the
 * 256x192 screen with the 5x9 bitmap font the columns run into each other
 * and the rows overlap. These place the columns in pixels, use 11 pixel
 * rows and can draw a dark box behind the table.
 */
#ifndef ArmageTron_eNDSScoreTable_H
#define ArmageTron_eNDSScoreTable_H

#ifdef __NDS__

#include "rGL.h"
#include "rRender.h"
#include "rScreen.h"
#include "tString.h"
#include "tSysTime.h"
#include "rDisplayList.h"

#include <memory>

void sr_ndsSelectFontAtlas(); // rFont.cpp

// screen x of a pixel column
inline float se_ndsTableX( int px )
{
    return px * 2.f / sr_screenWidth - 1.f;
}

// row step and text height in screen units
inline float se_ndsTableRow()
{
    return 11 * 2.f / sr_screenHeight;
}
inline float se_ndsTableText()
{
    return 9 * 2.f / sr_screenHeight;
}

// first row (vertical centre): below the 5 console lines at the top
inline float se_ndsTableTop()
{
    return 1.f - 66 * 2.f / sr_screenHeight;
}

// at most that many visible characters (colour codes are kept)
inline tString se_ndsClip( tString const & text, int chars )
{
    tString out;
    char const * s = text.c_str();
    int len = text.Len() - 1, n = 0;
    for ( int i = 0; i < len; )
    {
        if ( s[i] == '0' && i + 8 <= len && ( s[i + 1] == 'x' || s[i + 1] == 'X' ) )
        {
            for ( int k = 0; k < 8; ++k )
                out << s[i + k];
            i += 8;
            continue;
        }
        if ( ( (unsigned char)s[i] & 0xc0 ) != 0x80 && n++ == chars )
            break;
        out << s[i++];
    }
    return out;
}

// opacity of the dark box behind the tables, 0 (none) to 1 (NDS_SCORETABLE_BACKGROUND)
extern float se_ndsTableBackground;

// dark box behind `rows` rows, the first centred at y
inline void se_ndsTableBox( float y, int rows )
{
    if ( se_ndsTableBackground <= 0 )
        return;
    float const pad = 2 * 2.f / sr_screenHeight;
    float const top = y + se_ndsTableRow() * .5f + pad;
    float const bottom = y - ( rows - .5f ) * se_ndsTableRow() - pad;
    glDisable( GL_TEXTURE_2D );
    Color( 0, 0, .05, se_ndsTableBackground );
    BeginQuads();
    Vertex( -1, bottom );
    Vertex( 1, bottom );
    Vertex( 1, top );
    Vertex( -1, top );
    RenderEnd();
    glEnable( GL_TEXTURE_2D );
}

// A finished row of a table, kept as a display list. Laying out all the texts of a
// table takes ~16 ms, far too much for each frame, and they are too many for the cache
// in rFont.cpp. While a table is open, usually nothing or a single ping has changed.
//
//     eNDSTableRow row( slot, y, key, slowKey );
//     if ( !row.Drawn() )
//         (draw it; it is recorded until row is destroyed)
//
// key: hash of what has to be up to date at once. slowKey: what may be late; at most
// one row per frame is drawn again for it, or because it is 2 seconds old (which
// covers names and languages).
class eNDSTableRow
{
public:
    enum { TEAMS = 12, SLOTS = 22 }; // first slot of the team table; number of slots

    eNDSTableRow( int slot, float y, unsigned int key, int slowKey = 0 ): drawn_( false )
    {
        if ( slot >= SLOTS )
            return;
        static Row rows[SLOTS];
        Row & row = rows[slot];
        float const now = tSysTimeFloat(), age = now - row.time;
        bool update = row.key != key || row.y != y || row.alphaBlend != sr_alphaBlend;
        if ( !update && !Busy() && ( age > 2 || ( row.slowKey != slowKey && age > .25f ) ) )
        {
            update = true;
            Busy() = true;
        }
        if ( !update )
        {
            // (the list selects the font itself, but the renderer has to know)
            sr_ndsSelectFontAtlas();
            glEnable( GL_TEXTURE_2D );
            glEnable( GL_BLEND );
            drawn_ = row.list.Call();
            if ( drawn_ )
                return;
        }
        row.key = key;
        row.slowKey = slowKey;
        row.y = y;
        row.alphaBlend = sr_alphaBlend;
        row.time = now;
        row.list.Clear( 0 );
        filler_.reset( new rDisplayListFiller( row.list, false ) );
    }

    bool Drawn() const { return drawn_; }

    static void NewFrame() { Busy() = false; }

    static unsigned int Hash( unsigned int hash, unsigned int value ) { return ( hash ^ value ) * 16777619u; }
    static unsigned int Hash( unsigned int hash, void const * value )
    {
        return Hash( hash, static_cast< unsigned int >( reinterpret_cast< uintptr_t >( value ) ) );
    }

private:
    struct Row
    {
        unsigned int key = 0;
        int          slowKey = 0;
        float        y = 0, time = 0;
        bool         alphaBlend = false;
        rDisplayList list;
    };

    // was a row drawn again in this frame, although that could have waited?
    static bool & Busy() { static bool busy = false; return busy; }

    bool drawn_;
    std::unique_ptr< rDisplayListFiller > filler_;
};

#endif

#endif
