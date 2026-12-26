/* Nintendo DS(i) port: details of the selected menu item (see nds_details.h). */
#include "nds_details.h"
#include "nds_bottom.h"

#include <nds.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

namespace
{

const int COLS = 51;
const int BOTTOM = NDS_LOG_TOP - 12; // the status row begins here
const int HINT_Y = BOTTOM - NDS_FONT_HEIGHT;
const int LINES = HINT_Y / NDS_FONT_HEIGHT;

// palette entries for the colours in the texts, given out anew for each drawing
enum { PAL_FIRST = 64, PAL_COUNT = 64 };
uint16_t s_colors[PAL_COUNT];
int      s_colorCount = 0;

struct Part { std::string text; int maxLines; };
std::vector< Part > s_parts;
std::string         s_hint;
bool s_asked = false, s_changed = false, s_shown = false;

bool Continues( char c ) { return ( c & 0xc0 ) == 0x80; } // UTF-8

bool IsColor( char const * s )
{
    if ( s[0] != '0' || s[1] != 'x' )
        return false;
    if ( !strncmp( s + 2, "RESETT", 6 ) )
        return true;
    for ( int i = 2; i < 8; ++i )
        if ( !isxdigit( (unsigned char)s[i] ) )
            return false;
    return true;
}

uint8_t PaletteEntry( char const * code )
{
    if ( code[2] == 'R' )
        return NDS_COLOR_TEXT;
    int const rgb = strtol( std::string( code + 2, 6 ).c_str(), 0, 16 );
    int r = rgb >> 19 & 31, g = rgb >> 11 & 31, b = rgb >> 3 & 31;
    if ( r < 13 && g < 13 && b < 13 ) // too dark to read on black
        r += 12, g += 12, b += 12;
    uint16_t const color = RGB15( r, g, b );
    for ( int i = 0; i < s_colorCount; ++i )
        if ( s_colors[i] == color )
            return PAL_FIRST + i;
    if ( s_colorCount == PAL_COUNT )
        return NDS_COLOR_TEXT;
    s_colors[s_colorCount] = color;
    nds_BottomSetColor( PAL_FIRST + s_colorCount, color );
    return PAL_FIRST + s_colorCount++;
}

// where the line starting at s ends: at a line break, after the last word that
// fits, or in the middle of a word that is too long for any line
char const * LineEnd( char const * s )
{
    char const * space = 0;
    for ( int n = 0; *s && *s != '\n'; )
    {
        if ( IsColor( s ) )
        {
            s += 8;
            continue;
        }
        if ( *s == ' ' )
            space = s;
        if ( n++ == COLS )
            return space ? space : s;
        do
            ++s;
        while ( Continues( *s ) );
    }
    return s;
}

// one line, from s to end; the colour goes on in the next one
void DrawLine( int y, char const * s, char const * end, uint8_t & color, bool cut )
{
    int x = 0;
    std::string run;
    auto flush = [&]()
    {
        if ( !run.empty() )
            x = nds_BottomText( x, y, color, run.c_str() );
        run.clear();
    };
    while ( s < end )
    {
        if ( IsColor( s ) )
        {
            flush();
            color = PaletteEntry( s );
            s += 8;
        }
        else
            run += *s++;
    }
    flush();
    if ( cut )
    {
        int const dots = 3 * NDS_FONT_WIDTH;
        if ( x > COLS * NDS_FONT_WIDTH - dots )
            x = COLS * NDS_FONT_WIDTH - dots;
        nds_BottomFill( x, y, dots, NDS_FONT_HEIGHT, NDS_COLOR_BACKGROUND );
        nds_BottomText( x, y, NDS_COLOR_DIM, "..." );
    }
}

void Draw()
{
    nds_BottomFill( 0, 0, 256, BOTTOM, NDS_COLOR_BACKGROUND );
    s_colorCount = 0;
    int line = 0;
    for ( Part const & part : s_parts )
    {
        uint8_t color = NDS_COLOR_TEXT;
        char const * s = part.text.c_str();
        for ( int n = 1; *s && line < LINES; ++n, ++line )
        {
            char const * end = LineEnd( s );
            char const * next = end;
            if ( *next == ' ' || *next == '\n' )
                ++next;
            bool const last = n == part.maxLines || line == LINES - 1;
            DrawLine( line * NDS_FONT_HEIGHT, s, end, color, last && *next );
            s = last ? "" : next;
        }
    }
    nds_BottomText( 0, HINT_Y, NDS_COLOR_DIM, s_hint.c_str() );
}

} // namespace

extern "C" {

void nds_Details( nds_DetailsPart const * parts, int count, char const * hint )
{
    s_asked = true;
    bool same = int( s_parts.size() ) == count && s_hint == hint;
    for ( int i = 0; same && i < count; ++i )
        same = s_parts[i].maxLines == parts[i].maxLines && s_parts[i].text == parts[i].text;
    if ( same )
        return;
    s_parts.clear();
    for ( int i = 0; i < count; ++i )
        s_parts.push_back( { parts[i].text, parts[i].maxLines } );
    s_hint = hint;
    s_changed = true;
}

void nds_DetailsKeep( void )
{
    s_asked = true;
}

void nds_DetailsEndFrame( void )
{
    if ( s_asked && ( s_changed || !s_shown ) )
        Draw();
    else if ( !s_asked && s_shown )
        nds_BottomFill( 0, 0, 256, BOTTOM, NDS_COLOR_BACKGROUND );
    s_shown = s_asked;
    s_asked = s_changed = false;
}

} // extern "C"
