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

Uint64 NDS_GetMicroseconds( void )
{
    // 1024 / BUS_CLOCK s per tick
    return NDS_GetTimerTicks() * 1024 * 1000000 / BUS_CLOCK;
}

Uint32 SDL_GetTicks( void )
{
    return Uint32( NDS_GetTimerTicks() * 1024 * 1000 / BUS_CLOCK );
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
    static char const * const ds[] = { "DS A", "DS B", "DS X", "DS Y", "DS L", "DS R", "DS Start", "DS Select" };

    if ( sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z )         return letters[sc - SDL_SCANCODE_A];
    if ( sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_0 )         return digits[sc - SDL_SCANCODE_1];
    if ( sc >= SDL_SCANCODE_RETURN && sc <= SDL_SCANCODE_CAPSLOCK ) return block40[sc - SDL_SCANCODE_RETURN];
    if ( sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12 )      return fkeys[sc - SDL_SCANCODE_F1];
    if ( sc >= SDL_SCANCODE_PRINTSCREEN && sc <= SDL_SCANCODE_KP_ENTER ) return block70[sc - SDL_SCANCODE_PRINTSCREEN];
    if ( sc >= SDL_SCANCODE_LCTRL && sc <= SDL_SCANCODE_RGUI )  return mods[sc - SDL_SCANCODE_LCTRL];
    if ( sc >= SDL_SCANCODE_DS_A && sc <= SDL_SCANCODE_DS_SELECT ) return ds[sc - SDL_SCANCODE_DS_A];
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
        return SDL_GetScancodeName( SDL_Scancode( key & ~SDLK_SCANCODE_MASK ) );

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

void QueueKey( ButtonMap const & map, bool down, bool repeat )
{
    SDL_Event e;
    memset( &e, 0, sizeof( e ) );
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.state = down ? SDL_PRESSED : SDL_RELEASED;
    e.key.repeat = repeat;
    e.key.keysym.scancode = map.scancode;
    e.key.keysym.sym = map.sym;
    Queue( e );
}

bool initialized = false;

void Initialize()
{
    initialized = true;
    // repeat for menu scrolling: start after 400 ms, then every 100 ms;
    // the game's bindings ignore repeats
    keysSetRepeat( 24, 6 );
}

} // namespace

void SDL_SetEventFilter( SDL_EventFilter filter, void * userdata )
{
    eventFilter = filter;
    eventFilterData = userdata;
}

void SDL_PumpEvents( void )
{
    if ( !initialized )
        Initialize();

    scanKeys();
    Uint32 down = keysDown(), up = keysUp(), repeat = keysDownRepeat() & ~down;

    for ( unsigned i = 0; i < sizeof( buttonMap ) / sizeof( buttonMap[0] ); ++i )
    {
        ButtonMap const & map = buttonMap[i];
        if ( down & map.button )
            QueueKey( map, true, false );
        else if ( repeat & map.button )
            QueueKey( map, true, true );
        if ( up & map.button )
            QueueKey( map, false, false );
    }

    // stylus -> left mouse button on bottom screen coordinates
    bool touching = keysHeld() & KEY_TOUCH;
    if ( touching )
    {
        touchPosition touch;
        touchRead( &touch );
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
    if ( flags & SDL_INIT_AUDIO )
    {
        SDL_SetError( "no audio on the DS yet" );
        return -1;
    }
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
    SDL_SetError( "no audio on the DS yet" );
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

#endif
