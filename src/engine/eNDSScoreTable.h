/* Nintendo DS(i) port: layout helpers for the score tables (player list
 * from ePlayerNetID::RankingGraph, team list from eTeam::RankingGraph).
 *
 * The desktop tables use fixed screen fractions and .06 high rows; on the
 * 256x192 screen with the 5x9 bitmap font the columns run into each other
 * and the rows overlap. These place the columns in pixels, use 11 pixel
 * rows and draw a dark box behind the table so console/chat text under it
 * doesn't mix with the table.
 */
#ifndef ArmageTron_eNDSScoreTable_H
#define ArmageTron_eNDSScoreTable_H

#ifdef __NDS__

#include "rGL.h"
#include "rRender.h"
#include "rScreen.h"
#include "tString.h"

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

// dark box behind `rows` rows, the first centred at y
inline void se_ndsTableBox( float y, int rows )
{
    float const pad = 2 * 2.f / sr_screenHeight;
    float const top = y + se_ndsTableRow() * .5f + pad;
    float const bottom = y - ( rows - .5f ) * se_ndsTableRow() - pad;
    glDisable( GL_TEXTURE_2D );
    Color( 0, 0, .05, .7 );
    BeginQuads();
    Vertex( -1, bottom );
    Vertex( 1, bottom );
    Vertex( 1, top );
    Vertex( -1, top );
    RenderEnd();
    glEnable( GL_TEXTURE_2D );
}

#endif

#endif
