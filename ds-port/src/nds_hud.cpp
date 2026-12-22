/* Nintendo DS(i) port: HUD on the bottom screen (see nds_hud.h).
 *
 * Mirrors the standard cockpit (Anonymous/standard aacockpit): Rubber bar,
 * Speed needle gauge, Brakes bar, same ranges, captions and colour
 * gradients. Bars change colour by value through their palette entry, so
 * only the parts whose pixels move get redrawn.
 */
#include "nds_hud.h"
#include "nds_bottom.h"

#include <nds.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace
{

// palette (bottom screen, 16.. are free)
enum
{
    PAL_FRAME = NDS_COLOR_FIRST_FREE,
    PAL_BAR_EMPTY,
    PAL_RUBBER,
    PAL_BRAKES,
    PAL_NEEDLE,
    PAL_TICK,
};

// layout (pixels; the HUD area is y 0 .. NDS_LOG_TOP - 12)
const int BAR_W = 72, BAR_H = 10, BAR_Y = 40;
const int RUBBER_X = 6, BRAKES_X = 256 - 6 - BAR_W;
const int DIAL_CX = 128, DIAL_CY = 56, DIAL_R = 42;

bool  s_shown = false;     // meters drawn
bool  s_updated = false;   // nds_HudMeters called since the last frame
int   s_rubberPx = -1, s_brakesPx = -1, s_needleAngle = -1000;
int   s_speed, s_rubber, s_brakes, s_maxSpeed, s_maxRubber; // numbers shown, in their last decimal
char  s_enemiesText[24], s_friendsText[24], s_fastestText[64];
const int INFO_TOP_Y = 2, INFO_BOTTOM_Y = 80;

struct Stop { float at, r, g, b; };

uint16_t Gradient( Stop const * stops, int n, float v )
{
    if ( v <= stops[0].at )
        return RGB15( int( stops[0].r * 31 ), int( stops[0].g * 31 ), int( stops[0].b * 31 ) );
    for ( int i = 1; i < n; ++i )
        if ( v <= stops[i].at )
        {
            float f = ( v - stops[i - 1].at ) / ( stops[i].at - stops[i - 1].at );
            float r = stops[i - 1].r + ( stops[i].r - stops[i - 1].r ) * f;
            float g = stops[i - 1].g + ( stops[i].g - stops[i - 1].g ) * f;
            float b = stops[i - 1].b + ( stops[i].b - stops[i - 1].b ) * f;
            return RGB15( int( r * 31 ), int( g * 31 ), int( b * 31 ) );
        }
    Stop const & s = stops[n - 1];
    return RGB15( int( s.r * 31 ), int( s.g * 31 ), int( s.b * 31 ) );
}

// standard cockpit gradients (orientation "value")
const Stop RUBBER_STOPS[] = { { 0, 0, 1, 0 }, { .3f, 0, 1, 0 }, { .6f, 1, 1, 0 }, { .8f, 1, 0, 0 }, { 1, 1, 0, 0 } };
const Stop BRAKES_STOPS[] = { { 0, 1, 0, 0 }, { .5f, 1, 1, 0 }, { 1, 0, 1, 0 } };

void Line( int x0, int y0, int x1, int y1, uint8_t c )
{
    int dx = abs( x1 - x0 ), sx = x0 < x1 ? 1 : -1;
    int dy = -abs( y1 - y0 ), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while ( true )
    {
        nds_BottomFill( x0, y0, 1, 1, c );
        if ( x0 == x1 && y0 == y1 )
            break;
        int e2 = 2 * err;
        if ( e2 >= dy ) { err += dy; x0 += sx; }
        if ( e2 <= dx ) { err += dx; y0 += sy; }
    }
}

void TextCentered( int cx, int y, uint8_t c, char const * text )
{
    nds_BottomText( cx - nds_BottomTextWidth( text ) / 2, y, c, text );
}

// a value printed into a fixed box, redrawn only when the text changes
void Value( char * last, char const * text, int cx, int y, int boxW, uint8_t c )
{
    if ( !strcmp( last, text ) )
        return;
    strcpy( last, text );
    nds_BottomFill( cx - boxW / 2, y, boxW, NDS_FONT_HEIGHT, NDS_COLOR_BACKGROUND );
    TextCentered( cx, y, c, text );
}

// the same for a number with a fixed number of decimals (value in units of the
// last one). No printf: with floats that takes a quarter of a millisecond.
char * Decimal( char * text, int value, int decimals )
{
    char digits[12];
    int n = 0;
    unsigned v = value < 0 ? -value : value;
    do
    {
        if ( n == decimals && n )
            digits[n++] = '.', decimals = -1;
        digits[n++] = '0' + v % 10;
        v /= 10;
    }
    while ( v || ( decimals > 0 && n <= decimals ) );
    char * out = text;
    if ( value < 0 )
        *out++ = '-';
    while ( n )
        *out++ = digits[--n];
    *out = 0;
    return text;
}

bool Changed( int & last, int value )
{
    if ( last == value )
        return false;
    last = value;
    return true;
}

void Number( int & last, int value, int decimals, int cx, int y, int boxW, uint8_t c )
{
    if ( !Changed( last, value ) )
        return;
    char text[16];
    nds_BottomFill( cx - boxW / 2, y, boxW, NDS_FONT_HEIGHT, NDS_COLOR_BACKGROUND );
    TextCentered( cx, y, c, Decimal( text, value, decimals ) );
}

void Bar( int x, int & lastPx, float fraction, uint8_t pal, Stop const * stops, int nStops )
{
    if ( fraction < 0 ) fraction = 0;
    if ( fraction > 1 ) fraction = 1;
    int px = int( fraction * ( BAR_W - 2 ) + .5f );
    if ( px == lastPx )
        return;
    lastPx = px;
    nds_BottomSetColor( pal, Gradient( stops, nStops, fraction ) );
    nds_BottomFill( x + 1, BAR_Y + 1, px, BAR_H - 2, pal );
    nds_BottomFill( x + 1 + px, BAR_Y + 1, BAR_W - 2 - px, BAR_H - 2, PAL_BAR_EMPTY );
}

// dial angle: min at the left (180 degrees), max at the right (0)
void DialPoint( float fraction, float r, int & x, int & y )
{
    float a = float( M_PI ) * ( 1 - fraction );
    x = DIAL_CX + int( cosf( a ) * r + ( cosf( a ) >= 0 ? .5f : -.5f ) );
    y = DIAL_CY - int( sinf( a ) * r + .5f );
}

void DrawDialFace()
{
    // half circle and ticks every 10%
    int px = -1, py = -1;
    for ( int i = 0; i <= 64; ++i )
    {
        int x, y;
        DialPoint( i / 64.f, DIAL_R, x, y );
        if ( i )
            Line( px, py, x, y, PAL_FRAME );
        px = x;
        py = y;
    }
    for ( int i = 0; i <= 10; ++i )
    {
        int x0, y0, x1, y1;
        DialPoint( i / 10.f, DIAL_R, x0, y0 );
        DialPoint( i / 10.f, DIAL_R - ( i % 5 ? 3 : 6 ), x1, y1 );
        Line( x0, y0, x1, y1, PAL_TICK );
    }
}

// the needle's end for whole degrees; the sine takes long
void NeedlePoint( int angle, int & x, int & y )
{
    static uint8_t known[181][2];
    if ( !known[angle][0] )
    {
        DialPoint( angle / 180.f, DIAL_R - 8, x, y );
        known[angle][0] = x;
        known[angle][1] = y;
    }
    x = known[angle][0];
    y = known[angle][1];
}

void Needle( float fraction )
{
    if ( fraction < 0 ) fraction = 0;
    if ( fraction > 1 ) fraction = 1;
    int angle = int( fraction * 180 + .5f ); // whole degrees
    if ( angle == s_needleAngle )
        return;
    int x, y;
    if ( s_needleAngle > -1000 )
    {
        NeedlePoint( s_needleAngle, x, y );
        Line( DIAL_CX, DIAL_CY, x, y, NDS_COLOR_BACKGROUND );
    }
    s_needleAngle = angle;
    NeedlePoint( angle, x, y );
    Line( DIAL_CX, DIAL_CY, x, y, PAL_NEEDLE );
    nds_BottomFill( DIAL_CX - 1, DIAL_CY - 1, 3, 2, PAL_NEEDLE );
}

void DrawStatic()
{
    nds_BottomFill( 0, 0, 256, NDS_LOG_TOP - 12, NDS_COLOR_BACKGROUND );

    nds_BottomSetColor( PAL_FRAME, RGB15( 20, 20, 22 ) );
    nds_BottomSetColor( PAL_BAR_EMPTY, RGB15( 7, 7, 8 ) );   // white at alpha .5, dimmed
    nds_BottomSetColor( PAL_NEEDLE, RGB15( 31, 0, 0 ) );      // standard: red
    nds_BottomSetColor( PAL_TICK, RGB15( 26, 26, 28 ) );

    // bars: frame, caption below, min/max under the ends
    int const xs[2] = { RUBBER_X, BRAKES_X };
    char const * const captions[2] = { "Rubber", "Brakes" };
    for ( int i = 0; i < 2; ++i )
    {
        nds_BottomFill( xs[i], BAR_Y, BAR_W, 1, PAL_FRAME );
        nds_BottomFill( xs[i], BAR_Y + BAR_H - 1, BAR_W, 1, PAL_FRAME );
        nds_BottomFill( xs[i], BAR_Y, 1, BAR_H, PAL_FRAME );
        nds_BottomFill( xs[i] + BAR_W - 1, BAR_Y, 1, BAR_H, PAL_FRAME );
        TextCentered( xs[i] + BAR_W / 2, BAR_Y + BAR_H + 12, NDS_COLOR_TEXT, captions[i] );
        nds_BottomText( xs[i], BAR_Y + BAR_H + 2, NDS_COLOR_DIM, "0" );
    }
    nds_BottomText( BRAKES_X + BAR_W - NDS_FONT_WIDTH, BAR_Y + BAR_H + 2, NDS_COLOR_DIM, "1" );

    DrawDialFace();
    TextCentered( DIAL_CX, DIAL_CY + 14, NDS_COLOR_TEXT, "Speed" );
    nds_BottomText( DIAL_CX - DIAL_R - 2, DIAL_CY + 3, NDS_COLOR_DIM, "0" );

    s_rubberPx = s_brakesPx = -1;
    s_needleAngle = -1000;
    s_speed = s_rubber = s_brakes = s_maxSpeed = s_maxRubber = -1000000;
    s_enemiesText[0] = s_friendsText[0] = s_fastestText[0] = 0;
}

} // namespace

extern "C" {

void nds_HudMeters( float speed, float maxSpeed, float rubber, float maxRubber, float brakes )
{
    s_updated = true;
    if ( !s_shown )
    {
        DrawStatic();
        s_shown = true;
    }

    char text[16];

    // rubber: used amount, 0 .. CYCLE_RUBBER
    Bar( RUBBER_X, s_rubberPx, maxRubber > 0 ? rubber / maxRubber : 0, PAL_RUBBER, RUBBER_STOPS, 5 );
    Number( s_rubber, int( rubber * 100 + .5f ), 2, RUBBER_X + BAR_W / 2, BAR_Y - 11, BAR_W, NDS_COLOR_TEXT );
    if ( Changed( s_maxRubber, int( maxRubber * 100 + .5f ) ) )
    {
        snprintf( text, sizeof( text ), "%g", maxRubber );
        nds_BottomFill( RUBBER_X + BAR_W - 24, BAR_Y + BAR_H + 2, 24, NDS_FONT_HEIGHT, NDS_COLOR_BACKGROUND );
        nds_BottomText( RUBBER_X + BAR_W - nds_BottomTextWidth( text ), BAR_Y + BAR_H + 2, NDS_COLOR_DIM, text );
    }

    // brakes: reservoir, 1 = full
    Bar( BRAKES_X, s_brakesPx, brakes, PAL_BRAKES, BRAKES_STOPS, 3 );
    Number( s_brakes, int( brakes * 100 + .5f ), 2, BRAKES_X + BAR_W / 2, BAR_Y - 11, BAR_W, NDS_COLOR_TEXT );

    // speed: 0 .. max speed rounded up to 10s (the cockpit's max_speed)
    Needle( maxSpeed > 0 ? speed / maxSpeed : 0 );
    Number( s_speed, int( speed * 10 + .5f ), 1, DIAL_CX, DIAL_CY + 3, 40, NDS_COLOR_TEXT );
    if ( Changed( s_maxSpeed, int( maxSpeed ) ) )
    {
        Decimal( text, s_maxSpeed, 0 );
        nds_BottomFill( DIAL_CX + DIAL_R - 10, DIAL_CY + 3, 24, NDS_FONT_HEIGHT, NDS_COLOR_BACKGROUND );
        nds_BottomText( DIAL_CX + DIAL_R + 2 - nds_BottomTextWidth( text ), DIAL_CY + 3, NDS_COLOR_DIM, text );
    }
}

void nds_HudInfo( int enemies, int friends, char const * fastest )
{
    if ( !s_shown )
        return;
    char text[24];
    snprintf( text, sizeof( text ), "Enemies: %d", enemies );
    Value( s_enemiesText, text, RUBBER_X + BAR_W / 2, INFO_TOP_Y, BAR_W + 8, NDS_COLOR_RED );
    snprintf( text, sizeof( text ), "Friends: %d", friends );
    Value( s_friendsText, text, BRAKES_X + BAR_W / 2, INFO_TOP_Y, BAR_W + 8, NDS_COLOR_GREEN );
    if ( strcmp( fastest, s_fastestText ) )
    {
        snprintf( s_fastestText, sizeof( s_fastestText ), "%s", fastest );
        nds_BottomFill( 0, INFO_BOTTOM_Y, 256, NDS_FONT_HEIGHT, NDS_COLOR_BACKGROUND );
        TextCentered( 128, INFO_BOTTOM_Y, NDS_COLOR_YELLOW, s_fastestText );
    }
}

void nds_HudEndFrame( void )
{
    // no meters this frame (menus, no cycle): clear them once
    if ( !s_updated && s_shown )
    {
        nds_BottomFill( 0, 0, 256, NDS_LOG_TOP - 12, NDS_COLOR_BACKGROUND );
        s_shown = false;
    }
    s_updated = false;
}

} // extern "C"
