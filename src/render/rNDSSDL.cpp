/*

*************************************************************************

ArmageTron -- Just another Tron Lightcycle Game in 3D.
Copyright (C) 2026  Armagetron Advanced Development Team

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

#include "aa_config.h"

#if !defined(DEDICATED) && defined(__NDS__)

#include "rNDSSDL.h"
#include "nds_port.h"
#include "nds_bottom.h"
#include "nds_hud.h"
#include "nds_details.h"
#include "nds_keyboard.h"
#include "nds_net.h"
#include "rNDSProfile.h"
#include "rNDSSDL_mixer.h"
#include "tConfiguration.h"
#include "tToDo.h"

ndsProfState nds_prof;
ndsPolyState nds_polys;

void sr_ndsNewFrame(); // rNDSRender.cpp
int sr_ndsPolygonCount();

// status row; the game ROM has the real one (ds-port/src/nds_main.cpp)
extern "C" __attribute__(( weak )) void nds_Status( char const * ) {}

#include <nds.h>

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---------------------------------------------------------------- surfaces

SDL_Surface * SDL_CreateRGBSurface( Uint32 flags, int width, int height, int depth,
                                    Uint32 Rmask, Uint32 Gmask, Uint32 Bmask, Uint32 Amask )
{
    if ( depth != 32 || width <= 0 || height <= 0 )
        return 0;

    SDL_Surface * s = static_cast< SDL_Surface * >( calloc( 1, sizeof( SDL_Surface ) ) );
    if ( !s )
        return 0;
    s->pixels = calloc( width * height, 4 );
    if ( !s->pixels )
    {
        free( s );
        return 0;
    }
    s->flags = flags;
    s->w = width;
    s->h = height;
    s->pitch = width * 4;
    s->format = &s->format_;
    s->format_.BitsPerPixel = 32;
    s->format_.BytesPerPixel = 4;
    s->format_.Rmask = Rmask;
    s->format_.Gmask = Gmask;
    s->format_.Bmask = Bmask;
    s->format_.Amask = Amask;
    return s;
}

void SDL_FreeSurface( SDL_Surface * surface )
{
    if ( surface )
    {
        free( surface->pixels );
        free( surface );
    }
}

// ---------------------------------------------------------------- time
//
// ARM9 timer 2 (timer 3 belongs to DSWiFi, 0/1 to cpuStartTiming) runs at
// BUS_CLOCK/1024 = 32728 Hz; its overflow interrupt (every 2 s) counts the
// high part.

static const int sr_timer = 2;
static volatile Uint32 sr_timerOverflows = 0;
static bool sr_timerRunning = false;

static void sr_TimerOverflow()
{
    sr_timerOverflows = sr_timerOverflows + 1;
}

Uint64 NDS_GetTimerTicks( void )
{
    if ( !sr_timerRunning )
    {
        sr_timerRunning = true;
        timerStart( sr_timer, ClockDivider_1024, 0, sr_TimerOverflow );
    }

    // the overflow may happen between the two reads; retry then
    Uint32 high, low;
    do
    {
        high = sr_timerOverflows;
        low  = TIMER_DATA( sr_timer );
    }
    while ( high != sr_timerOverflows );

    // an overflow whose interrupt hasn't run yet (IRQs disabled)
    if ( ( REG_IF & IRQ_TIMER( sr_timer ) ) && low < 0x8000 )
        high++;

    return ( Uint64( high ) << 16 ) | low;
}

// 1024 / BUS_CLOCK s per tick. The conversions multiply by fixed-point
// factors (computed at compile time) instead of dividing: a 64 bit division
// is a slow library call on the ARM9, and these run many times per frame.
// Exact to ~2e-8; the products overflow after 194 days of uptime.
static const Uint64 sr_usPerTick20 = ( Uint64( 1024 * 1000000ULL ) << 20 ) / BUS_CLOCK;
static const Uint64 sr_msPerTick32 = ( Uint64( 1024 * 1000ULL ) << 32 ) / BUS_CLOCK;

// The clock stands still while the lid is closed, so for the game no time passes.
static Uint64 sr_lidTicks = 0;

Uint64 NDS_GetMicroseconds( void )
{
    return ( ( NDS_GetTimerTicks() - sr_lidTicks ) * sr_usPerTick20 ) >> 20;
}

Uint32 SDL_GetTicks( void )
{
    return Uint32( ( ( NDS_GetTimerTicks() - sr_lidTicks ) * sr_msPerTick32 ) >> 32 );
}

void SDL_Delay( Uint32 ms )
{
    Uint32 end = SDL_GetTicks() + ms;
    while ( Sint32( end - SDL_GetTicks() ) > 0 )
        swiIntrWait( 1, IRQ_VBLANK | IRQ_TIMER( sr_timer ) );
}

// ---------------------------------------------------------------- key names

static char const * sr_ScancodeNameTable( int sc )
{
    static char const * const digits[] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "0" };
    static char const * const letters[] = { "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
                                            "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z" };
    static char const * const fkeys[] = { "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12" };
    static char const * const block40[] = { "Return", "Escape", "Backspace", "Tab", "Space", "-", "=", "[", "]",
                                            "\\", "#", ";", "'", "`", ",", ".", "/", "CapsLock" };
    static char const * const block70[] = { "PrintScreen", "ScrollLock", "Pause", "Insert", "Home", "PageUp",
                                            "Delete", "End", "PageDown", "Right", "Left", "Down", "Up",
                                            "Numlock", "Keypad /", "Keypad *", "Keypad -", "Keypad +",
                                            "Keypad Enter" };
    static char const * const mods[] = { "Left Ctrl", "Left Shift", "Left Alt", "Left GUI",
                                         "Right Ctrl", "Right Shift", "Right Alt", "Right GUI" };
    static char const * const ds[] = { "DS A", "DS B", "DS X", "DS Y", "DS L", "DS R", "DS Start", "DS Select",
                                         "DS Chat", "DS Console" };

    if ( sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z )         return letters[sc - SDL_SCANCODE_A];
    if ( sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_0 )         return digits[sc - SDL_SCANCODE_1];
    if ( sc >= SDL_SCANCODE_RETURN && sc <= SDL_SCANCODE_CAPSLOCK ) return block40[sc - SDL_SCANCODE_RETURN];
    if ( sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12 )      return fkeys[sc - SDL_SCANCODE_F1];
    if ( sc >= SDL_SCANCODE_PRINTSCREEN && sc <= SDL_SCANCODE_KP_ENTER ) return block70[sc - SDL_SCANCODE_PRINTSCREEN];
    if ( sc >= SDL_SCANCODE_LCTRL && sc <= SDL_SCANCODE_RGUI )  return mods[sc - SDL_SCANCODE_LCTRL];
    if ( sc >= SDL_SCANCODE_DS_A && sc <= SDL_SCANCODE_DS_CONSOLE ) return ds[sc - SDL_SCANCODE_DS_A];
    switch ( sc )
    {
    case SDL_SCANCODE_RETURN2:       return "Return";
    case SDL_SCANCODE_KP_LEFTPAREN:  return "Keypad (";
    case SDL_SCANCODE_KP_RIGHTPAREN: return "Keypad )";
    case SDL_SCANCODE_KP_LEFTBRACE:  return "Keypad {";
    case SDL_SCANCODE_KP_RIGHTBRACE: return "Keypad }";
    default:                         return "";
    }
}

char const * SDL_GetScancodeName( SDL_Scancode scancode )
{
    return sr_ScancodeNameTable( scancode );
}

// keycodes of the scancodes in block 40 (RETURN .. SLASH)
static const char sr_block40Keys[] = "\r\033\b\t -=[]\\#;'`,./";

SDL_Keycode SDL_GetKeyFromScancode( SDL_Scancode sc )
{
    if ( sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z )
        return 'a' + ( sc - SDL_SCANCODE_A );
    if ( sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9 )
        return '1' + ( sc - SDL_SCANCODE_1 );
    if ( sc == SDL_SCANCODE_0 )
        return '0';
    if ( sc >= SDL_SCANCODE_RETURN && sc <= SDL_SCANCODE_SLASH )
        return sr_block40Keys[sc - SDL_SCANCODE_RETURN];
    if ( sc == SDL_SCANCODE_DELETE )
        return SDLK_DELETE;
    if ( sc <= SDL_SCANCODE_UNKNOWN || sc >= SDL_NUM_SCANCODES || !*sr_ScancodeNameTable( sc ) )
        return SDLK_UNKNOWN;
    // DS buttons too: their events carry a menu keycode, but for names they
    // are their own keys
    return SDL_SCANCODE_TO_KEYCODE( sc );
}

SDL_Scancode SDL_GetScancodeFromKey( SDL_Keycode key )
{
    if ( key & SDLK_SCANCODE_MASK )
        return SDL_Scancode( key & ~SDLK_SCANCODE_MASK );
    if ( key >= 'a' && key <= 'z' )
        return SDL_Scancode( SDL_SCANCODE_A + key - 'a' );
    if ( key >= '1' && key <= '9' )
        return SDL_Scancode( SDL_SCANCODE_1 + key - '1' );
    if ( key == '0' )
        return SDL_SCANCODE_0;
    if ( key == SDLK_DELETE )
        return SDL_SCANCODE_DELETE;
    if ( key > 0 && key < 128 )
    {
        char const * p = strchr( sr_block40Keys, key );
        if ( p )
            return SDL_Scancode( SDL_SCANCODE_RETURN + ( p - sr_block40Keys ) );
    }
    return SDL_SCANCODE_UNKNOWN;
}

char const * SDL_GetKeyName( SDL_Keycode key )
{
    if ( key & SDLK_SCANCODE_MASK )
    {
        // names shown in menus and hints: the DS buttons as printed on the
        // console. (Bindings are saved under the scancode names, which stay
        // unique: SCANCODE_DS_A vs the keyboard's SCANCODE_A.)
        SDL_Scancode sc = SDL_Scancode( key & ~SDLK_SCANCODE_MASK );
        static char const * const buttons[] = { "A", "B", "X", "Y", "L", "R", "Start", "Select",
                                                "Chat button", "Console button" };
        if ( sc >= SDL_SCANCODE_DS_A && sc <= SDL_SCANCODE_DS_CONSOLE )
            return buttons[sc - SDL_SCANCODE_DS_A];
        switch ( sc )
        {
        case SDL_SCANCODE_UP:    return "D-pad Up";
        case SDL_SCANCODE_DOWN:  return "D-pad Down";
        case SDL_SCANCODE_LEFT:  return "D-pad Left";
        case SDL_SCANCODE_RIGHT: return "D-pad Right";
        default:                 return SDL_GetScancodeName( sc );
        }
    }

    switch ( key )
    {
    case SDLK_RETURN:    return "Return";
    case SDLK_ESCAPE:    return "Escape";
    case SDLK_BACKSPACE: return "Backspace";
    case SDLK_TAB:       return "Tab";
    case SDLK_SPACE:     return "Space";
    case SDLK_DELETE:    return "Delete";
    default:             break;
    }
    if ( key > ' ' && key < 127 )
    {
        // printable ASCII: the upper case character
        static char names[96][2];
        int i = key - ' ';
        names[i][0] = toupper( key );
        names[i][1] = 0;
        return names[i];
    }
    return "";
}

SDL_Keymod SDL_GetModState( void )
{
    return KMOD_NONE;
}

// ---------------------------------------------------------------- events

namespace
{

const int queueSize = 64;
SDL_Event queue[queueSize];
int queueHead = 0, queueCount = 0;

SDL_EventFilter eventFilter = 0;
void * eventFilterData = 0;

bool textInput = false;

// DS button -> scancode for bindings, keycode for menus
struct ButtonMap
{
    Uint32       button;
    SDL_Scancode scancode;
    SDL_Keycode  sym;
};

const ButtonMap buttonMap[] =
{
    { KEY_UP,     SDL_SCANCODE_UP,        SDLK_UP },
    { KEY_DOWN,   SDL_SCANCODE_DOWN,      SDLK_DOWN },
    { KEY_LEFT,   SDL_SCANCODE_LEFT,      SDLK_LEFT },
    { KEY_RIGHT,  SDL_SCANCODE_RIGHT,     SDLK_RIGHT },
    { KEY_A,      SDL_SCANCODE_DS_A,      SDLK_RETURN },
    { KEY_B,      SDL_SCANCODE_DS_B,      SDLK_ESCAPE },
    { KEY_X,      SDL_SCANCODE_DS_X,      SDLK_UNKNOWN },
    { KEY_Y,      SDL_SCANCODE_DS_Y,      SDLK_UNKNOWN },
    { KEY_L,      SDL_SCANCODE_DS_L,      SDLK_UNKNOWN },
    { KEY_R,      SDL_SCANCODE_DS_R,      SDLK_UNKNOWN },
    { KEY_START,  SDL_SCANCODE_DS_START,  SDLK_ESCAPE },
    { KEY_SELECT, SDL_SCANCODE_DS_SELECT, SDLK_TAB },
};

// stylus state
bool stylusDown = false;
int  stylusX = 0, stylusY = 0;

void Queue( SDL_Event & event )
{
    event.common.timestamp = SDL_GetTicks();
    if ( eventFilter && !eventFilter( eventFilterData, &event ) )
        return; // taken by the filter
    if ( queueCount >= queueSize )
        return; // full: drop, like SDL
    queue[( queueHead + queueCount ) % queueSize] = event;
    queueCount++;
}

void QueueKey( ButtonMap const & map, bool down )
{
    SDL_Event e;
    memset( &e, 0, sizeof( e ) );
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.state = down ? SDL_PRESSED : SDL_RELEASED;
    e.key.keysym.scancode = map.scancode;
    e.key.keysym.sym = map.sym;
    Queue( e );
}

// keyboard and buttons on the touch screen; false: the stylus is somewhere else
bool QueueTouch( bool touching, int x, int y )
{
    static ButtonMap const keys[] = // in the order of nds_TouchKey
    {
        { 0, SDL_SCANCODE_BACKSPACE,  SDLK_BACKSPACE },
        { 0, SDL_SCANCODE_RETURN,     SDLK_RETURN },
        { 0, SDL_SCANCODE_ESCAPE,     SDLK_ESCAPE },
        { 0, SDL_SCANCODE_TAB,        SDLK_TAB },
        { 0, SDL_SCANCODE_LEFT,       SDLK_LEFT },
        { 0, SDL_SCANCODE_RIGHT,      SDLK_RIGHT },
        { 0, SDL_SCANCODE_DS_CHAT,    SDLK_UNKNOWN },
        { 0, SDL_SCANCODE_DS_CONSOLE, SDLK_UNKNOWN },
    };
    nds_TouchEvent touch;
    if ( !nds_KeyboardStylus( touching, x, y, &touch ) )
        return false;
    if ( touch.type == NDS_TOUCH_TEXT )
    {
        SDL_Event e;
        memset( &e, 0, sizeof( e ) );
        e.type = SDL_TEXTINPUT;
        strlcpy( e.text.text, touch.text, sizeof( e.text.text ) );
        Queue( e );
    }
    else if ( touch.type != NDS_TOUCH_NONE )
        QueueKey( keys[touch.key], touch.type == NDS_TOUCH_KEYDOWN );
    return true;
}

} // namespace

void SDL_SetEventFilter( SDL_EventFilter filter, void * userdata )
{
    eventFilter = filter;
    eventFilterData = userdata;
}

void SDL_PumpEvents( void )
{
    // The game calls this dozens of times per frame, so check quickly whether there
    // is anything new. The register has all buttons except X, Y and the touch screen;
    // those come from the ARM7 once per screen refresh.
    static unsigned lastScan = 0;
    unsigned const now = unsigned( NDS_GetMicroseconds() );
    if ( ( ( REG_KEYINPUT ^ ~keysHeld() ) & 0x3ff ) == 0 && now - lastScan < 8000 )
        return;
    lastScan = now;

    scanKeys();
    // No repeat events for held buttons: menus repeat by themselves, and the game
    // loop takes a repeated Escape (B, Start) for a new one and opens its menu.
    Uint32 down = keysDown(), up = keysUp();

    for ( unsigned i = 0; i < sizeof( buttonMap ) / sizeof( buttonMap[0] ); ++i )
    {
        ButtonMap const & map = buttonMap[i];
        if ( down & map.button )
            QueueKey( map, true );
        if ( up & map.button )
            QueueKey( map, false );
    }

    bool touching = keysHeld() & KEY_TOUCH;
    touchPosition touch = {};
    if ( touching )
        touchRead( &touch );
    if ( QueueTouch( touching, touch.px, touch.py ) )
        return;

    // stylus -> left mouse button on bottom screen coordinates
    if ( touching )
    {
        int x = touch.px, y = touch.py;

        SDL_Event e;
        memset( &e, 0, sizeof( e ) );
        if ( !stylusDown )
        {
            e.type = SDL_MOUSEBUTTONDOWN;
            e.button.button = SDL_BUTTON_LEFT;
            e.button.state = SDL_PRESSED;
            e.button.clicks = 1;
            e.button.x = x;
            e.button.y = y;
            stylusX = x;
            stylusY = y;
            Queue( e );
        }
        else if ( x != stylusX || y != stylusY )
        {
            e.type = SDL_MOUSEMOTION;
            e.motion.state = 1; // left button held
            e.motion.x = x;
            e.motion.y = y;
            e.motion.xrel = x - stylusX;
            e.motion.yrel = y - stylusY;
            stylusX = x;
            stylusY = y;
            Queue( e );
        }
    }
    else if ( stylusDown )
    {
        SDL_Event e;
        memset( &e, 0, sizeof( e ) );
        e.type = SDL_MOUSEBUTTONUP;
        e.button.button = SDL_BUTTON_LEFT;
        e.button.state = SDL_RELEASED;
        e.button.clicks = 1;
        e.button.x = stylusX;
        e.button.y = stylusY;
        Queue( e );
    }
    stylusDown = touching;
}

int SDL_PollEvent( SDL_Event * event )
{
    if ( queueCount == 0 )
        SDL_PumpEvents();
    if ( queueCount == 0 )
        return 0;
    if ( event )
    {
        *event = queue[queueHead];
        queueHead = ( queueHead + 1 ) % queueSize;
        queueCount--;
    }
    return 1;
}

int SDL_WaitEvent( SDL_Event * event )
{
    while ( !SDL_PollEvent( event ) )
        swiWaitForVBlank();
    return 1;
}

int SDL_PushEvent( SDL_Event * event )
{
    int before = queueCount;
    Queue( *event );
    return queueCount > before ? 1 : 0;
}

void SDL_StartTextInput( void ) { textInput = true; }
void SDL_StopTextInput( void )  { textInput = false; }

int SDL_ShowCursor( int toggle ) { return toggle == SDL_QUERY ? SDL_DISABLE : toggle; }
int SDL_SetRelativeMouseMode( SDL_bool ) { return -1; }

int SDL_SetClipboardText( char const * ) { return -1; }
char * SDL_GetClipboardText( void ) { return static_cast< char * >( calloc( 1, 1 ) ); }
SDL_bool SDL_HasClipboardText( void ) { return SDL_FALSE; }
void SDL_free( void * mem ) { free( mem ); }

int  SDL_NumJoysticks( void ) { return 0; }
SDL_Joystick * SDL_JoystickOpen( int ) { return 0; }
char const * SDL_JoystickName( SDL_Joystick * ) { return ""; }
int  SDL_JoystickNumAxes( SDL_Joystick * ) { return 0; }
int  SDL_JoystickNumButtons( SDL_Joystick * ) { return 0; }
int  SDL_JoystickNumBalls( SDL_Joystick * ) { return 0; }
int  SDL_JoystickNumHats( SDL_Joystick * ) { return 0; }
int  SDL_JoystickEventState( int ) { return 0; }

// ---------------------------------------------------------------- init / errors

static Uint32 sr_initialized = 0;
static char sr_error[128] = "";

int SDL_Init( Uint32 flags ) { return SDL_InitSubSystem( flags ); }

int SDL_InitSubSystem( Uint32 flags )
{
    sr_initialized |= flags;
    return 0;
}

void   SDL_QuitSubSystem( Uint32 flags ) { sr_initialized &= ~flags; }
Uint32 SDL_WasInit( Uint32 flags ) { return sr_initialized & ( flags ? flags : ~0u ); }
void   SDL_Quit( void ) { sr_initialized = 0; }

char const * SDL_GetError( void ) { return sr_error; }

int SDL_SetError( char const * fmt, ... )
{
    va_list args;
    va_start( args, fmt );
    vsnprintf( sr_error, sizeof( sr_error ), fmt, args );
    va_end( args );
    return -1;
}

void SDL_ClearError( void ) { sr_error[0] = 0; }

// ---------------------------------------------------------------- audio

SDL_AudioSpec * SDL_LoadWAV( char const *, SDL_AudioSpec *, Uint8 ** buf, Uint32 * len )
{
    if ( buf ) *buf = 0;
    if ( len ) *len = 0;
    SDL_SetError( "SDL_LoadWAV isn't there on the DS" );
    return 0;
}

void SDL_FreeWAV( Uint8 * buf ) { free( buf ); }

int SDL_BuildAudioCVT( SDL_AudioCVT * cvt, SDL_AudioFormat, Uint8, int, SDL_AudioFormat, Uint8, int )
{
    memset( cvt, 0, sizeof( *cvt ) );
    return -1;
}

int  SDL_ConvertAudio( SDL_AudioCVT * ) { return -1; }
void SDL_PauseAudio( int ) {}

// ---------------------------------------------------------------- video

struct SDL_Window
{
    Uint32 flags;
};

static SDL_Window sr_window = { 0 };
static bool sr_windowExists = false;
static bool sr_glInitialized = false;

static void sr_FillMode( SDL_DisplayMode * mode )
{
    mode->format = SDL_PIXELFORMAT_RGB555;
    mode->w = NDS_SCREEN_WIDTH;
    mode->h = NDS_SCREEN_HEIGHT;
    mode->refresh_rate = 60;
    mode->driverdata = 0;
}

int SDL_GetNumVideoDisplays( void ) { return 1; }
int SDL_GetNumDisplayModes( int ) { return 1; }

int SDL_GetDisplayMode( int display, int modeIndex, SDL_DisplayMode * mode )
{
    if ( display != 0 || modeIndex != 0 )
        return SDL_SetError( "no such display mode" );
    sr_FillMode( mode );
    return 0;
}

int SDL_GetDesktopDisplayMode( int display, SDL_DisplayMode * mode ) { return SDL_GetDisplayMode( display, 0, mode ); }
int SDL_GetCurrentDisplayMode( int display, SDL_DisplayMode * mode ) { return SDL_GetDisplayMode( display, 0, mode ); }

SDL_DisplayMode * SDL_GetClosestDisplayMode( int, SDL_DisplayMode const *, SDL_DisplayMode * closest )
{
    sr_FillMode( closest );
    return closest;
}

int SDL_GetDisplayBounds( int, SDL_Rect * rect )
{
    rect->x = rect->y = 0;
    rect->w = NDS_SCREEN_WIDTH;
    rect->h = NDS_SCREEN_HEIGHT;
    return 0;
}

SDL_Window * SDL_CreateWindow( char const *, int, int, int, int, Uint32 flags )
{
    if ( sr_windowExists )
    {
        SDL_SetError( "the DS has only one window" );
        return 0;
    }
    sr_windowExists = true;
    // always fullscreen and visible, whatever was asked for
    sr_window.flags = ( flags & ( SDL_WINDOW_OPENGL ) ) | SDL_WINDOW_FULLSCREEN
                    | SDL_WINDOW_SHOWN | SDL_WINDOW_INPUT_FOCUS;
    return &sr_window;
}

void SDL_DestroyWindow( SDL_Window * window )
{
    if ( window == &sr_window )
        sr_windowExists = false;
}

Uint32 SDL_GetWindowFlags( SDL_Window * window ) { return window ? window->flags : 0; }
int  SDL_GetWindowDisplayIndex( SDL_Window * ) { return 0; }
int  SDL_GetWindowDisplayMode( SDL_Window *, SDL_DisplayMode * mode ) { sr_FillMode( mode ); return 0; }
int  SDL_SetWindowDisplayMode( SDL_Window *, SDL_DisplayMode const * ) { return 0; }
int  SDL_SetWindowFullscreen( SDL_Window *, Uint32 ) { return 0; }

void SDL_GetWindowSize( SDL_Window *, int * w, int * h )
{
    if ( w ) *w = NDS_SCREEN_WIDTH;
    if ( h ) *h = NDS_SCREEN_HEIGHT;
}

void SDL_SetWindowSize( SDL_Window *, int, int ) {}

void SDL_GetWindowPosition( SDL_Window *, int * x, int * y )
{
    if ( x ) *x = 0;
    if ( y ) *y = 0;
}

void SDL_SetWindowPosition( SDL_Window *, int, int ) {}
void SDL_SetWindowTitle( SDL_Window *, char const * ) {}
void SDL_SetWindowIcon( SDL_Window *, SDL_Surface * ) {}
void SDL_SetWindowResizable( SDL_Window *, SDL_bool ) {}
void SDL_MinimizeWindow( SDL_Window * ) {}
void SDL_MaximizeWindow( SDL_Window * ) {}
void SDL_RestoreWindow( SDL_Window * ) {}
void SDL_WarpMouseInWindow( SDL_Window *, int, int ) {}

int SDL_GL_SetAttribute( SDL_GLattr, int ) { return 0; }

int SDL_GL_GetAttribute( SDL_GLattr attr, int * value )
{
    switch ( attr )
    {
    case SDL_GL_RED_SIZE:
    case SDL_GL_GREEN_SIZE:
    case SDL_GL_BLUE_SIZE:   *value = 5; break;  // 18 bit rendering, 15 bit output
    case SDL_GL_ALPHA_SIZE:  *value = 5; break;
    case SDL_GL_BUFFER_SIZE: *value = 16; break;
    case SDL_GL_DOUBLEBUFFER:*value = 1; break;
    case SDL_GL_DEPTH_SIZE:  *value = 24; break; // 24 bit Z (or W)
    default:                 *value = 0; break;
    }
    return 0;
}

SDL_GLContext SDL_GL_CreateContext( SDL_Window * window )
{
    if ( !window )
    {
        SDL_SetError( "no window" );
        return 0;
    }

    if ( !sr_glInitialized )
    {
        sr_glInitialized = true;

        // 3D on the main engine, top screen. Texture VRAM: banks A, B, D
        // (384 KB); texture palettes: bank E. Bank C stays with the sub
        // screen (console).
        vramSetBankA( VRAM_A_TEXTURE );
        vramSetBankB( VRAM_B_TEXTURE );
        vramSetBankD( VRAM_D_TEXTURE );
        vramSetBankE( VRAM_E_TEX_PALETTE );
        videoSetMode( MODE_0_3D );
        lcdMainOnTop();

        glInit();
        // glInit resets DISP3DCNT; the renderer may already exist (the game
        // creates it before the window), so restore what it relies on:
        // texturing and blending are decided per polygon
        glEnable( GL_TEXTURE_2D );
        glEnable( GL_BLEND );
        glClearColor( 0, 0, 0, 31 );
        glClearPolyID( 63 );
        glClearDepth( GL_MAX_DEPTH );
        glViewport( 0, 0, NDS_SCREEN_WIDTH - 1, NDS_SCREEN_HEIGHT - 1 );
    }
    return &sr_window;
}

void SDL_GL_DeleteContext( SDL_GLContext ) {}

void SDL_GL_GetDrawableSize( SDL_Window * window, int * w, int * h )
{
    SDL_GetWindowSize( window, w, h );
}

int SDL_GL_SetSwapInterval( int interval ) { return interval == 1 ? 0 : -1; }

// 1: on. 2: into the file every second, for benchmarks (the emulator is killed at the end)
static int sr_ndsProfileLog = 0;
static tSettingItem<int> sr_ndsProfileLogConf( "NDS_PROFILE_LOG", sr_ndsProfileLog );

ndsLagState nds_lag;

// Lines of the profile log that aren't in the file yet. Opening, writing and closing it
// takes ~50 ms on the console, and a write to the SD card can hang for good (HANDOFF,
// "Online freezes in detail"), so that isn't done each second.
static char *   sr_ndsLogText = 0;
static size_t   sr_ndsLogSize = 0;
static size_t const sr_ndsLogMax = 128 * 1024; // about two minutes

void sr_ndsFlushProfileLog()
{
    if ( !sr_ndsLogSize )
        return;
    size_t const size = sr_ndsLogSize;
    sr_ndsLogSize = 0;
    char path[64];
    snprintf( path, sizeof( path ), "%s/profile.txt", nds_UserDir() );
    if ( FILE * f = fopen( path, "a" ) )
    {
        fwrite( sr_ndsLogText, 1, size, f );
        fclose( f );
    }
}

static void AddToProfileLog( char const * format, ... ) __attribute__(( format( printf, 1, 2 ) ));
static void AddToProfileLog( char const * format, ... )
{
    va_list args;
    va_start( args, format );
    int const n = vsnprintf( sr_ndsLogText + sr_ndsLogSize, sr_ndsLogMax - sr_ndsLogSize, format, args );
    va_end( args );
    if ( n > 0 && sr_ndsLogSize + n < sr_ndsLogMax )
        sr_ndsLogSize += n;
}

// adds the profile of the last period to the log: totals in
// microseconds (:number of scopes), see rNDSProfile.h for the buckets

static void sr_ndsLogProfile( int frames, unsigned period, unsigned worstFrame, unsigned other, int polygons,
                              int keptPolys, int keptVertices, int overflows )
{
    static char const * const names[] = { "net", "sim", "draw", "wait", "walls", "cycles", "ai", "camera",
                                          "sensor", "move", "findface", "passedge", "sound" };
    static_assert( sizeof( names ) / sizeof( names[0] ) == NDS_PROF_COUNT, "names don't match the buckets" );

    if ( !sr_ndsLogText && !( sr_ndsLogText = static_cast< char * >( malloc( sr_ndsLogMax ) ) ) )
        return;
    // (walks the heap, slow: every 10 seconds)
    static unsigned freeHeap = 0, lines = 0;
    if ( lines++ % 10 == 0 )
        freeHeap = nds_FreeHeap();
    AddToProfileLog( "frames %d period %u worst %u polygons %d heap %u other %u", frames, period, worstFrame, polygons,
             freeHeap, other );
    for ( int i = 0; i < NDS_PROF_COUNT; ++i )
        AddToProfileLog( " %s %u:%u", names[i], nds_prof.total[i], nds_prof.count[i] );
    // parts of the picture: microseconds:polygons
    static char const * const parts[] = { "floor", "rim", "cyclemodels", "trails", "names", "effects", "gpuwait", "hud", "bottom" };
    static_assert( sizeof( parts ) / sizeof( parts[0] ) == NDS_POLY_COUNT, "names don't match the buckets" );
    for ( int i = 0; i < NDS_POLY_COUNT; ++i )
        AddToProfileLog( " %s %u:%u", parts[i], nds_polys.time[i], nds_polys.total[i] );
    // what the hardware kept of the fullest frame, frames where it ran full
    AddToProfileLog( " kept %d keptvertices %d overflows %d", keptPolys, keptVertices, overflows );
    // milliseconds; packets that arrived but found the receive queue full
    AddToProfileLog( " lag %d ping %d rxlost %u\n", nds_lag.count ? int( nds_lag.sum * 1000 / nds_lag.count ) : 0,
             int( nds_lag.ping * 1000 ), nds_NetPacketsLost() );
    nds_lag.sum = 0;
    nds_lag.count = 0;

    // Into the file where it doesn't disturb: after a pause anyway (start of a round,
    // loading), every 10 seconds in the menus. Otherwise when the memory is nearly full.
    static int waiting = 0;
    bool const playing = nds_prof.count[NDS_PROF_SIM_CYCLES] > 0;
    if ( sr_ndsProfileLog > 1 || worstFrame > 250000 || ( !playing && ++waiting >= 10 ) || sr_ndsLogSize > sr_ndsLogMax - 4096 )
    {
        waiting = 0;
        sr_ndsFlushProfileLog();
    }
}

// ---------------------------------------------------------------- lid
//
// libnds' own sleep is switched off (nds_main.cpp): the console flashed between sleep
// and wake until it crashed. Instead: screens and sound off, Wi-Fi disconnected, and
// the main thread waits.

void ( *nds_lidClosed )( void ) = 0;

static void sr_LidScreens( bool on )
{
    if ( on )
        powerOn( PM_BACKLIGHT_TOP | PM_BACKLIGHT_BOTTOM );
    else
        powerOff( PM_BACKLIGHT_TOP | PM_BACKLIGHT_BOTTOM );
}

static bool sr_lidDark = false;

void nds_LidWait( void )
{
    if ( !sr_lidDark )
        return; // open again already

    Uint32 const held = keysHeld();
    nds_NetNote( "lid closed" );
    sr_ndsFlushProfileLog();
    nds_SoundStop();
    for ( int i = 0; i < 15; ++i ) // the logout still has to be sent
        swiWaitForVBlank();
    nds_NetDisconnect();
    ledBlink( PM_LedStates( PM_LED_SLEEP ) );

    Uint64 const start = NDS_GetTimerTicks();
    for ( int open = 0; open < 5; )
    {
        swiWaitForVBlank();
        nds_Alive();
        scanKeys();
        open = keysHeld() & KEY_LID ? 0 : open + 1;
    }
    Uint64 const ticks = NDS_GetTimerTicks() - start;
    sr_lidTicks += ticks;

    ledBlink( PM_LedStates( PM_LED_ON ) );
    sr_LidScreens( true );
    sr_lidDark = false;
    // buttons released in the meantime
    for ( ButtonMap const & map : buttonMap )
        if ( held & ~keysHeld() & map.button )
            QueueKey( map, false );
    nds_NetNote( "lid opened after %u s", unsigned( ticks / ( BUS_CLOCK / 1024 ) ) );
}

void nds_LidPoll( void )
{
    static bool closed = false;
    static Uint32 since = 0;

    SDL_PumpEvents(); // (reads the lid, too)
    Uint32 const now = SDL_GetTicks();
    if ( !( keysHeld() & KEY_LID ) )
    {
        if ( sr_lidDark )
            sr_LidScreens( true );
        closed = sr_lidDark = false;
        return;
    }
    if ( !closed )
    {
        closed = true;
        since = now;
    }
    if ( !sr_lidDark && now - since >= 300 )
    {
        sr_lidDark = true;
        sr_LidScreens( false );
        if ( nds_lidClosed )
            st_ToDoOnce( nds_lidClosed ); // leaves an online game, then calls nds_LidWait
    }
    else if ( sr_lidDark && now - since >= 1500 )
        nds_LidWait(); // in a loop that doesn't get to it (connecting, messages)
}

void SDL_GL_SwapWindow( SDL_Window * )
{
    nds_LidPoll();

    // polygons/vertices of the frame just submitted (counted before the swap)
    // submitted by the renderer vs kept by the hardware (after clipping)
    int sent = sr_ndsPolygonCount();
    static int sentSum = 0; // polygons sent this period
    sentSum += sent;
    // matrix stack overflow/underflow (GXSTAT bit 15, acknowledged by writing 1)
    static int stackErrors = 0;
    if ( GFX_STATUS & ( 1 << 15 ) )
    {
        ++stackErrors;
        GFX_STATUS |= 1 << 15;
    }

    // bottom screen changes of the last frame (HUD, status row)
    {
        NDS_POLYS( NDS_POLY_BOTTOM );
        nds_HudEndFrame();
        nds_DetailsEndFrame();
        nds_KeyboardEndFrame();
        nds_BottomFrame();
    }
    nds_NetPoll();
    nds_Alive();

    // What the geometry engine kept of this frame after clipping. The hardware
    // drops everything beyond 2048 polygons or 6144 vertices.
    static int keptPolys = 0, keptVertices = 0, overflows = 0; // worst this period
    if ( sr_ndsProfileLog )
    {
        NDS_POLYS( NDS_POLY_GPUWAIT );
        while ( GFX_STATUS & ( 1 << 27 ) )
            ;
        if ( GFX_POLYGON_RAM_USAGE > keptPolys )
            keptPolys = GFX_POLYGON_RAM_USAGE;
        if ( GFX_VERTEX_RAM_USAGE > keptVertices )
            keptVertices = GFX_VERTEX_RAM_USAGE;
        if ( GFX_CONTROL & GL_POLY_OVERFLOW )
        {
            ++overflows;
            GFX_CONTROL |= GL_POLY_OVERFLOW; // (writing 1 resets it)
        }
    }

    // Pacing. The swap command below makes the geometry engine hold every
    // command after it until the next vblank, so the CPU doesn't wait here:
    // it goes on with the next frame's simulation, and only blocks if it
    // fills the geometry FIFO before the swap happened. To stay at most one
    // frame ahead (and at most 60 fps), a swap waits for a vblank when there
    // was none since the previous one.
    {
        NDS_PROFILE( NDS_PROF_WAIT );
        // vblank since the last swap: a whole frame passed, or the scanline
        // counter crossed line 192 (the vblank starts there; 263 lines)
        static unsigned lastSwapTime = 0;
        static int lastSwapLine = 0;
        unsigned now = unsigned( NDS_GetMicroseconds() );
        int line = REG_VCOUNT;
        bool vblankSince = now - lastSwapTime >= 16716 ||
                           ( lastSwapLine < 192 && ( line >= 192 || line < lastSwapLine ) );
        if ( !vblankSince )
            swiWaitForVBlank();
        lastSwapTime = unsigned( NDS_GetMicroseconds() );
        lastSwapLine = REG_VCOUNT;
    }

    // translucent polygons are drawn in submission order (GL behaviour)
    // instead of sorted by Y
    glFlush( GL_TRANS_MANUALSORT );
    sr_ndsNewFrame();
    {
        NDS_PROFILE( NDS_PROF_SOUND );
        nds_SoundUpdate();
    }

    // frame rate, geometry load and where the frame time went (ms per frame:
    // net, sim, draw, wait, other) on the status row, once a second
    static int frames = 0;
    static uint32_t last = 0;
    static unsigned lastFrameStart = 0;
    ++frames;
    static unsigned worstFrame = 0, lastFrame = 0;
    {
        unsigned frameNow = unsigned( NDS_GetMicroseconds() );
        if ( frameNow - lastFrame > worstFrame )
            worstFrame = frameNow - lastFrame;
        lastFrame = frameNow;
    }
    uint32_t now = SDL_GetTicks();
    if ( now - last >= 1000 )
    {
        unsigned frameNow = unsigned( NDS_GetMicroseconds() );
        unsigned period = frameNow - lastFrameStart, other = period;
        for ( int i = 0; i < NDS_PROF_COUNT; ++i )
            other -= nds_prof.total[i];
        // (the sim parts are inside NDS_PROF_SIM scopes, but stored apart)
        int perFrame = frames * 1000;
        unsigned * pt = nds_prof.total;
        unsigned simParts = pt[NDS_PROF_SIM_WALLS] + pt[NDS_PROF_SIM_CYCLES] + pt[NDS_PROF_SIM_AI] + pt[NDS_PROF_SIM_CAMERA]
                          + pt[NDS_PROF_SENSOR] + pt[NDS_PROF_MOVE] + pt[NDS_PROF_FINDFACE] + pt[NDS_PROF_PASSEDGE];
        // (for the parts of the simulation time, see NDS_PROFILE_LOG)
        char line[64];
        snprintf( line, sizeof( line ), "%d fps %d p|n%u s%u d%u w%u o%u %s", frames, sent,
                  nds_prof.total[NDS_PROF_NET] / perFrame, ( nds_prof.total[NDS_PROF_SIM] + simParts ) / perFrame,
                  nds_prof.total[NDS_PROF_DRAW] / perFrame, nds_prof.total[NDS_PROF_WAIT] / perFrame,
                  other / perFrame, nds_NetConnected() ? "" : nds_NetTag() );
        nds_NetNotesToFile( sr_ndsProfileLog != 0 );
        if ( sr_ndsProfileLog )
            sr_ndsLogProfile( frames, period, worstFrame, other, sentSum, keptPolys, keptVertices, overflows );
        keptPolys = keptVertices = overflows = 0;
        memset( nds_prof.total, 0, sizeof( nds_prof.total ) );
        memset( nds_prof.count, 0, sizeof( nds_prof.count ) );
        memset( nds_polys.total, 0, sizeof( nds_polys.total ) );
        memset( nds_polys.time, 0, sizeof( nds_polys.time ) );
        sentSum = 0;
        worstFrame = 0;
        // (not counting the time for writing the log)
        lastFrameStart = lastFrame = unsigned( NDS_GetMicroseconds() );
        nds_Status( line );
        frames = 0;
        stackErrors = 0;
        last = now;
    }
}

void * SDL_GL_GetProcAddress( char const * ) { return 0; }

void SDL_GetVersion( SDL_version * ver ) { SDL_VERSION( ver ); }

SDL_bool SDL_PixelFormatEnumToMasks( Uint32 format, int * bpp, Uint32 * Rmask, Uint32 * Gmask,
                                     Uint32 * Bmask, Uint32 * Amask )
{
    if ( format != SDL_PIXELFORMAT_RGB555 )
        return SDL_FALSE;
    *bpp = 15;
    *Rmask = 0x001f;
    *Gmask = 0x03e0;
    *Bmask = 0x7c00;
    *Amask = 0;
    return SDL_TRUE;
}

int SDL_SaveBMP( SDL_Surface *, char const * ) { return SDL_SetError( "no screenshots on the DS" ); }

// ---------------------------------------------------------------- threads

struct SDL_mutex { int dummy; };
static SDL_mutex sr_mutex;

SDL_mutex * SDL_CreateMutex( void ) { return &sr_mutex; }
void SDL_DestroyMutex( SDL_mutex * ) {}
int  SDL_LockMutex( SDL_mutex * ) { return 0; }
int  SDL_UnlockMutex( SDL_mutex * ) { return 0; }
SDL_Thread * SDL_CreateThread( SDL_ThreadFunction, char const *, void * )
{
    SDL_SetError( "no threads on the DS" );
    return 0;
}
void SDL_WaitThread( SDL_Thread *, int * status ) { if ( status ) *status = -1; }

#endif
