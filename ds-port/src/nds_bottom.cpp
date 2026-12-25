/* Nintendo DS(i) port: bottom screen (see nds_bottom.h).
 *
 * The sub engine shows one 8 bpp bitmap background. Everything is drawn in
 * software into a copy in main RAM (VRAM takes no byte writes) and changed
 * rows are copied over by nds_BottomFlush().
 */
#include "nds_bottom.h"
#include "nds_font5x9.h"

#include <nds.h>
#include <string.h>

unsigned long long NDS_GetMicroseconds( void ); // src/render/rNDSSDL.cpp

namespace
{

const int SW = 256, SH = 192;

uint8_t s_fb[SH][SW] __attribute__(( aligned( 4 ) ));
bool    s_dirty[SH];
bool    s_ready = false;
unsigned long long s_lastFrameUs = 0; // last nds_BottomFrame call
bool    s_noMoreFrames = false; // see nds_BottomNoMoreFrames
u16 *   s_vram = 0;

// log: the lower part of the screen
const int LOG_COLS = SW / NDS_FONT_W;                  // 51
const int LOG_ROWS = ( SH - NDS_LOG_TOP ) / NDS_FONT_H; // 10

char    s_logText[LOG_ROWS][LOG_COLS];
uint8_t s_logColor[LOG_ROWS][LOG_COLS];
int     s_logCol = 0;
uint8_t s_logPen = NDS_COLOR_TEXT;
bool    s_logDirty = false;
int     s_reserved = 0; // rows of pixels taken from its lower edge

// escape sequences in log output: only colours (ESC [ n m) are honoured
enum { ESC_NONE, ESC_START, ESC_PARAMS } s_esc = ESC_NONE;
int s_escNumber = 0;

void MarkDirty( int y, int h )
{
    for ( int i = y < 0 ? 0 : y; i < y + h && i < SH; ++i )
        s_dirty[i] = true;
}

void DrawGlyph( int x, int y, uint8_t c, unsigned ch )
{
    if ( ch < NDS_FONT_FIRST || ch >= NDS_FONT_FIRST + NDS_FONT_COUNT )
        ch = '?';
    uint8_t const * rows = nds_font5x9[ch - NDS_FONT_FIRST];
    for ( int r = 0; r < NDS_FONT_H; ++r )
    {
        int py = y + r;
        if ( py < 0 || py >= SH || !rows[r] )
            continue;
        for ( int b = 0; b < NDS_FONT_W; ++b )
        {
            int px = x + b;
            if ( px >= 0 && px < SW && ( rows[r] & ( 1 << ( NDS_FONT_W - 1 - b ) ) ) )
                s_fb[py][px] = c;
        }
    }
}

void RedrawLog()
{
    int const height = SH - NDS_LOG_TOP - s_reserved;
    int const first = LOG_ROWS - height / NDS_FONT_H; // the newest lines
    memset( &s_fb[NDS_LOG_TOP][0], NDS_COLOR_BACKGROUND, height * SW );
    for ( int r = first; r < LOG_ROWS; ++r )
        for ( int col = 0; col < LOG_COLS; ++col )
            if ( s_logText[r][col] != ' ' )
                DrawGlyph( col * NDS_FONT_W, NDS_LOG_TOP + ( r - first ) * NDS_FONT_H,
                           s_logColor[r][col], (uint8_t)s_logText[r][col] );
    MarkDirty( NDS_LOG_TOP, height );
    s_logDirty = false;
}

void LogNewLine()
{
    memmove( s_logText[0], s_logText[1], sizeof( s_logText[0] ) * ( LOG_ROWS - 1 ) );
    memmove( s_logColor[0], s_logColor[1], sizeof( s_logColor[0] ) * ( LOG_ROWS - 1 ) );
    memset( s_logText[LOG_ROWS - 1], ' ', LOG_COLS );
    s_logCol = 0;
    s_logDirty = true;
}

uint8_t AnsiColor( int n )
{
    switch ( n )
    {
    case 31: return NDS_COLOR_RED;
    case 32: return NDS_COLOR_GREEN;
    case 33: return NDS_COLOR_YELLOW;
    case 36: return NDS_COLOR_CYAN;
    case 90: return NDS_COLOR_DIM;
    default: return NDS_COLOR_TEXT; // 0, 39, ...
    }
}

void LogChar( char c )
{
    switch ( s_esc )
    {
    case ESC_START:
        s_esc = c == '[' ? ESC_PARAMS : ESC_NONE;
        s_escNumber = 0;
        return;
    case ESC_PARAMS:
        if ( c >= '0' && c <= '9' )
            s_escNumber = s_escNumber * 10 + ( c - '0' );
        else if ( c == ';' )
            s_escNumber = 0;
        else
        {
            if ( c == 'm' )
                s_logPen = AnsiColor( s_escNumber );
            s_esc = ESC_NONE; // other sequences (cursor moves) are ignored
        }
        return;
    case ESC_NONE:
        break;
    }

    if ( c == '\x1b' )
        s_esc = ESC_START;
    else if ( c == '\n' )
        LogNewLine();
    else if ( c == '\r' )
        s_logCol = 0;
    else if ( (uint8_t)c >= ' ' )
    {
        if ( s_logCol >= LOG_COLS )
            LogNewLine();
        s_logText[LOG_ROWS - 1][s_logCol] = c;
        s_logColor[LOG_ROWS - 1][s_logCol] = s_logPen;
        ++s_logCol;
        s_logDirty = true;
    }
}

ssize_t LogOut( char const * text, size_t len )
{
    nds_LogWrite( text, len );
    return len;
}

} // namespace

extern "C" {

void nds_BottomInit( void )
{
    videoSetModeSub( MODE_5_2D );
    vramSetBankC( VRAM_C_SUB_BG );
    int bg = bgInitSub( 3, BgType_Bmp8, BgSize_B8_256x256, 0, 0 );
    s_vram = bgGetGfxPtr( bg );

    BG_PALETTE_SUB[NDS_COLOR_BACKGROUND] = RGB15( 0, 0, 0 );
    BG_PALETTE_SUB[NDS_COLOR_TEXT]       = RGB15( 28, 28, 28 );
    BG_PALETTE_SUB[NDS_COLOR_DIM]        = RGB15( 14, 14, 16 );
    BG_PALETTE_SUB[NDS_COLOR_RED]        = RGB15( 31, 8, 8 );
    BG_PALETTE_SUB[NDS_COLOR_GREEN]      = RGB15( 8, 28, 8 );
    BG_PALETTE_SUB[NDS_COLOR_YELLOW]     = RGB15( 31, 28, 6 );
    BG_PALETTE_SUB[NDS_COLOR_CYAN]       = RGB15( 8, 28, 31 );
    BG_PALETTE_SUB[NDS_COLOR_SEPARATOR]  = RGB15( 6, 6, 10 );

    memset( s_fb, NDS_COLOR_BACKGROUND, sizeof( s_fb ) );
    memset( s_logText, ' ', sizeof( s_logText ) );
    memset( s_logColor, NDS_COLOR_TEXT, sizeof( s_logColor ) );
    nds_BottomFill( 0, NDS_LOG_TOP - 2, SW, 1, NDS_COLOR_SEPARATOR );
    MarkDirty( 0, SH );
    s_ready = true;

    consoleSetCustomStdout( LogOut );
    consoleSetCustomStderr( LogOut );
    nds_BottomFlush();
}

void nds_BottomFill( int x, int y, int w, int h, uint8_t color )
{
    if ( x < 0 ) { w += x; x = 0; }
    if ( y < 0 ) { h += y; y = 0; }
    if ( x + w > SW ) w = SW - x;
    if ( y + h > SH ) h = SH - y;
    if ( w <= 0 || h <= 0 )
        return;
    for ( int i = y; i < y + h; ++i )
        memset( &s_fb[i][x], color, w );
    MarkDirty( y, h );
}

int nds_BottomText( int x, int y, uint8_t color, char const * text )
{
    // UTF-8 in, Latin-1 glyphs out (others as '?')
    unsigned char const * s = (unsigned char const *)text;
    while ( *s )
    {
        unsigned ch = *s++;
        if ( ch >= 0x80 )
        {
            if ( ( ch & 0xe0 ) == 0xc0 && ( *s & 0xc0 ) == 0x80 )
                ch = ( ( ch & 0x1f ) << 6 ) | ( *s++ & 0x3f );
            else
            {
                while ( ( *s & 0xc0 ) == 0x80 )
                    ++s;
                ch = '?';
            }
            if ( ch > 0xff )
                ch = '?';
        }
        if ( ch != ' ' )
            DrawGlyph( x, y, color, ch );
        x += NDS_FONT_W;
    }
    MarkDirty( y, NDS_FONT_H );
    return x;
}

int nds_BottomTextWidth( char const * text )
{
    int n = 0;
    for ( unsigned char const * s = (unsigned char const *)text; *s; ++s )
        if ( ( *s & 0xc0 ) != 0x80 )
            ++n;
    return n * NDS_FONT_W;
}

void nds_BottomSetColor( uint8_t index, uint16_t rgb15 )
{
    BG_PALETTE_SUB[index] = rgb15;
}

void nds_BottomFlush( void )
{
    if ( !s_ready )
        return;
    if ( s_logDirty )
        RedrawLog();
    for ( int y = 0; y < SH; ++y )
    {
        if ( !s_dirty[y] )
            continue;
        // copy runs of dirty rows (16 bit writes)
        int y2 = y;
        while ( y2 < SH && s_dirty[y2] )
            s_dirty[y2++] = false;
        memcpy( s_vram + y * ( SW / 2 ), &s_fb[y][0], ( y2 - y ) * SW );
        y = y2 - 1;
    }
}

void nds_LogWrite( char const * text, size_t len )
{
    if ( !s_ready )
        return;
    for ( size_t i = 0; i < len; ++i )
        LogChar( text[i] );
    // While the game swaps frames, the swap flushes (once per frame; the log
    // is redrawn as a whole, and printf hands text over in pieces). Without
    // frames (startup, loading, the crash report) show it right away.
    if ( s_noMoreFrames || NDS_GetMicroseconds() - s_lastFrameUs > 200000 )
        nds_BottomFlush();
}

void nds_BottomReserve( int rows )
{
    nds_BottomFill( 0, SH - rows, SW, rows, NDS_COLOR_BACKGROUND );
    s_reserved = rows;
    s_logDirty = true;
}

void nds_BottomNoMoreFrames( void )
{
    nds_BottomReserve( 0 );
    s_noMoreFrames = true;
    nds_BottomFlush();
}

void nds_BottomFrame( void )
{
    nds_BottomFlush();
    s_lastFrameUs = NDS_GetMicroseconds();
}

} // extern "C"
