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

#ifndef ArmageTron_NDSSDL_H
#define ArmageTron_NDSSDL_H

// Minimal SDL stand-in for the Nintendo DS(i). There is no SDL for BlocksDS;
// this provides just the types and functions the game uses, implemented on
// libnds (rNDSSDL.cpp). It grows as subsystems get ported. So far:
//  - basic types, version macro (behaves like SDL 2)
//  - surfaces: 32 bit RGBA only, used for texture processing (rTexture)

#include <stdint.h>

typedef uint8_t  Uint8;
typedef int8_t   Sint8;
typedef uint16_t Uint16;
typedef int16_t  Sint16;
typedef uint32_t Uint32;
typedef int32_t  Sint32;
typedef int64_t  Sint64;
typedef uint64_t Uint64;

#define SDL_MAJOR_VERSION 2
#define SDL_MINOR_VERSION 0
#define SDL_PATCHLEVEL    0
#define SDL_VERSION_ATLEAST( x, y, z ) ( (x) <= 2 )

#define SDL_LIL_ENDIAN 1234
#define SDL_BIG_ENDIAN 4321
#define SDL_BYTEORDER  SDL_LIL_ENDIAN

// ---- surfaces ----

struct SDL_PixelFormat
{
    Uint8  BitsPerPixel;
    Uint8  BytesPerPixel;
    Uint32 Rmask, Gmask, Bmask, Amask;
};

struct SDL_Surface
{
    Uint32            flags;
    SDL_PixelFormat * format;
    int               w, h;
    int               pitch;
    void            * pixels;     // NULL for header-only surfaces (see rTexture)
    SDL_PixelFormat   format_;    // storage for *format
};

#define SDL_SWSURFACE 0

// only depth 32 is supported; pixels are R, G, B, A bytes in memory
SDL_Surface * SDL_CreateRGBSurface( Uint32 flags, int width, int height, int depth,
                                    Uint32 Rmask, Uint32 Gmask, Uint32 Bmask, Uint32 Amask );
void SDL_FreeSurface( SDL_Surface * surface );

// ---- time ----

Uint32 SDL_GetTicks( void );          // ms since the first call
void   SDL_Delay( Uint32 ms );

// DS extensions: high resolution time since the first call (ARM9 timer 2,
// 32728 Hz), for the game clock
Uint64 NDS_GetTimerTicks( void );
Uint64 NDS_GetMicroseconds( void );

// ---- keys (SDL 2 values) ----
//
// DS buttons arrive as keyboard events. The D-pad sends the arrow keys; the
// other buttons have their own scancodes (SDL_SCANCODE_DS_*, in a range SDL 2
// leaves unused) for in-game bindings, and a keycode that drives the menus:
//   A -> RETURN, B -> ESCAPE, START -> ESCAPE, SELECT -> TAB, X/Y/L/R -> none

enum SDL_Scancode
{
    SDL_SCANCODE_UNKNOWN = 0,
    SDL_SCANCODE_A = 4, SDL_SCANCODE_B, SDL_SCANCODE_C, SDL_SCANCODE_D, SDL_SCANCODE_E,
    SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H, SDL_SCANCODE_I, SDL_SCANCODE_J,
    SDL_SCANCODE_K, SDL_SCANCODE_L, SDL_SCANCODE_M, SDL_SCANCODE_N, SDL_SCANCODE_O,
    SDL_SCANCODE_P, SDL_SCANCODE_Q, SDL_SCANCODE_R, SDL_SCANCODE_S, SDL_SCANCODE_T,
    SDL_SCANCODE_U, SDL_SCANCODE_V, SDL_SCANCODE_W, SDL_SCANCODE_X, SDL_SCANCODE_Y,
    SDL_SCANCODE_Z,
    SDL_SCANCODE_1 = 30, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5,
    SDL_SCANCODE_6, SDL_SCANCODE_7, SDL_SCANCODE_8, SDL_SCANCODE_9, SDL_SCANCODE_0,
    SDL_SCANCODE_RETURN = 40, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_TAB,
    SDL_SCANCODE_SPACE, SDL_SCANCODE_MINUS, SDL_SCANCODE_EQUALS, SDL_SCANCODE_LEFTBRACKET,
    SDL_SCANCODE_RIGHTBRACKET, SDL_SCANCODE_BACKSLASH, SDL_SCANCODE_NONUSHASH,
    SDL_SCANCODE_SEMICOLON, SDL_SCANCODE_APOSTROPHE, SDL_SCANCODE_GRAVE, SDL_SCANCODE_COMMA,
    SDL_SCANCODE_PERIOD, SDL_SCANCODE_SLASH, SDL_SCANCODE_CAPSLOCK,
    SDL_SCANCODE_F1 = 58, SDL_SCANCODE_F2, SDL_SCANCODE_F3, SDL_SCANCODE_F4, SDL_SCANCODE_F5,
    SDL_SCANCODE_F6, SDL_SCANCODE_F7, SDL_SCANCODE_F8, SDL_SCANCODE_F9, SDL_SCANCODE_F10,
    SDL_SCANCODE_F11, SDL_SCANCODE_F12,
    SDL_SCANCODE_PRINTSCREEN = 70, SDL_SCANCODE_SCROLLLOCK, SDL_SCANCODE_PAUSE,
    SDL_SCANCODE_INSERT, SDL_SCANCODE_HOME, SDL_SCANCODE_PAGEUP, SDL_SCANCODE_DELETE,
    SDL_SCANCODE_END, SDL_SCANCODE_PAGEDOWN, SDL_SCANCODE_RIGHT, SDL_SCANCODE_LEFT,
    SDL_SCANCODE_DOWN, SDL_SCANCODE_UP, SDL_SCANCODE_NUMLOCKCLEAR, SDL_SCANCODE_KP_DIVIDE,
    SDL_SCANCODE_KP_MULTIPLY, SDL_SCANCODE_KP_MINUS, SDL_SCANCODE_KP_PLUS,
    SDL_SCANCODE_KP_ENTER,
    SDL_SCANCODE_RETURN2 = 158,
    SDL_SCANCODE_KP_LEFTPAREN = 182, SDL_SCANCODE_KP_RIGHTPAREN,
    SDL_SCANCODE_KP_LEFTBRACE, SDL_SCANCODE_KP_RIGHTBRACE,
    SDL_SCANCODE_LCTRL = 224, SDL_SCANCODE_LSHIFT, SDL_SCANCODE_LALT, SDL_SCANCODE_LGUI,
    SDL_SCANCODE_RCTRL, SDL_SCANCODE_RSHIFT, SDL_SCANCODE_RALT, SDL_SCANCODE_RGUI,

    // DS buttons without a keyboard equivalent
    SDL_SCANCODE_DS_A = 240, SDL_SCANCODE_DS_B, SDL_SCANCODE_DS_X, SDL_SCANCODE_DS_Y,
    SDL_SCANCODE_DS_L, SDL_SCANCODE_DS_R, SDL_SCANCODE_DS_START, SDL_SCANCODE_DS_SELECT,
    // buttons on the touch screen (ds-port/src/nds_keyboard.cpp)
    SDL_SCANCODE_DS_CHAT, SDL_SCANCODE_DS_CONSOLE,

    SDL_NUM_SCANCODES = 256
};

#define SDLK_SCANCODE_MASK ( 1 << 30 )
#define SDL_SCANCODE_TO_KEYCODE( x ) ( ( x ) | SDLK_SCANCODE_MASK )

typedef Sint32 SDL_Keycode;
enum
{
    SDLK_UNKNOWN = 0,
    SDLK_RETURN = '\r', SDLK_ESCAPE = '\033', SDLK_BACKSPACE = '\b', SDLK_TAB = '\t',
    SDLK_SPACE = ' ', SDLK_PLUS = '+', SDLK_MINUS = '-', SDLK_DELETE = '\177',
    SDLK_0 = '0', SDLK_1, SDLK_2, SDLK_3, SDLK_4, SDLK_5, SDLK_6, SDLK_7, SDLK_8, SDLK_9,
    SDLK_a = 'a', SDLK_b, SDLK_c, SDLK_d, SDLK_e, SDLK_f, SDLK_g, SDLK_h, SDLK_i, SDLK_j,
    SDLK_k, SDLK_l, SDLK_m, SDLK_n, SDLK_o, SDLK_p, SDLK_q, SDLK_r, SDLK_s, SDLK_t,
    SDLK_u, SDLK_v, SDLK_w, SDLK_x, SDLK_y, SDLK_z,
    SDLK_F1 = SDL_SCANCODE_TO_KEYCODE( SDL_SCANCODE_F1 ),
    SDLK_PAUSE    = SDL_SCANCODE_TO_KEYCODE( SDL_SCANCODE_PAUSE ),
    SDLK_INSERT   = SDL_SCANCODE_TO_KEYCODE( SDL_SCANCODE_INSERT ),
    SDLK_HOME     = SDL_SCANCODE_TO_KEYCODE( SDL_SCANCODE_HOME ),
    SDLK_PAGEUP   = SDL_SCANCODE_TO_KEYCODE( SDL_SCANCODE_PAGEUP ),
    SDLK_END      = SDL_SCANCODE_TO_KEYCODE( SDL_SCANCODE_END ),
    SDLK_PAGEDOWN = SDL_SCANCODE_TO_KEYCODE( SDL_SCANCODE_PAGEDOWN ),
    SDLK_RIGHT    = SDL_SCANCODE_TO_KEYCODE( SDL_SCANCODE_RIGHT ),
    SDLK_LEFT     = SDL_SCANCODE_TO_KEYCODE( SDL_SCANCODE_LEFT ),
    SDLK_DOWN     = SDL_SCANCODE_TO_KEYCODE( SDL_SCANCODE_DOWN ),
    SDLK_UP       = SDL_SCANCODE_TO_KEYCODE( SDL_SCANCODE_UP ),
    SDLK_NUMLOCKCLEAR = SDL_SCANCODE_TO_KEYCODE( SDL_SCANCODE_NUMLOCKCLEAR ),
    SDLK_KP_MINUS = SDL_SCANCODE_TO_KEYCODE( SDL_SCANCODE_KP_MINUS ),
    SDLK_KP_PLUS  = SDL_SCANCODE_TO_KEYCODE( SDL_SCANCODE_KP_PLUS ),
    SDLK_KP_ENTER = SDL_SCANCODE_TO_KEYCODE( SDL_SCANCODE_KP_ENTER )
};

enum SDL_Keymod
{
    KMOD_NONE = 0, KMOD_LSHIFT = 0x1, KMOD_RSHIFT = 0x2, KMOD_LCTRL = 0x40, KMOD_RCTRL = 0x80,
    KMOD_LALT = 0x100, KMOD_RALT = 0x200, KMOD_LGUI = 0x400, KMOD_RGUI = 0x800,
    KMOD_CTRL = KMOD_LCTRL | KMOD_RCTRL, KMOD_SHIFT = KMOD_LSHIFT | KMOD_RSHIFT,
    KMOD_ALT = KMOD_LALT | KMOD_RALT, KMOD_GUI = KMOD_LGUI | KMOD_RGUI
};

struct SDL_Keysym
{
    SDL_Scancode scancode;
    SDL_Keycode  sym;
    Uint16       mod;
    Uint32       unused;
};

char const * SDL_GetScancodeName( SDL_Scancode scancode ); // "" if unknown
char const * SDL_GetKeyName( SDL_Keycode key );
SDL_Keycode  SDL_GetKeyFromScancode( SDL_Scancode scancode );
SDL_Scancode SDL_GetScancodeFromKey( SDL_Keycode key );
SDL_Keymod   SDL_GetModState( void );

// ---- events (SDL 2 layout, only what the game reads) ----

enum SDL_EventType
{
    SDL_FIRSTEVENT = 0,
    SDL_QUIT = 0x100,
    SDL_WINDOWEVENT = 0x200, SDL_SYSWMEVENT,
    SDL_KEYDOWN = 0x300, SDL_KEYUP, SDL_TEXTEDITING, SDL_TEXTINPUT,
    SDL_MOUSEMOTION = 0x400, SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP, SDL_MOUSEWHEEL,
    SDL_JOYAXISMOTION = 0x600, SDL_JOYBALLMOTION, SDL_JOYHATMOTION,
    SDL_JOYBUTTONDOWN, SDL_JOYBUTTONUP,
    SDL_FINGERDOWN = 0x700, SDL_FINGERUP, SDL_FINGERMOTION
};

enum SDL_WindowEventID
{
    SDL_WINDOWEVENT_NONE, SDL_WINDOWEVENT_SHOWN, SDL_WINDOWEVENT_HIDDEN,
    SDL_WINDOWEVENT_EXPOSED, SDL_WINDOWEVENT_MOVED, SDL_WINDOWEVENT_RESIZED,
    SDL_WINDOWEVENT_SIZE_CHANGED, SDL_WINDOWEVENT_MINIMIZED, SDL_WINDOWEVENT_MAXIMIZED,
    SDL_WINDOWEVENT_RESTORED, SDL_WINDOWEVENT_ENTER, SDL_WINDOWEVENT_LEAVE,
    SDL_WINDOWEVENT_FOCUS_GAINED, SDL_WINDOWEVENT_FOCUS_LOST, SDL_WINDOWEVENT_CLOSE
};

#define SDL_RELEASED 0
#define SDL_PRESSED  1

#define SDL_BUTTON_LEFT   1
#define SDL_BUTTON_MIDDLE 2
#define SDL_BUTTON_RIGHT  3

#define SDL_HAT_CENTERED 0x00
#define SDL_HAT_UP       0x01
#define SDL_HAT_RIGHT    0x02
#define SDL_HAT_DOWN     0x04
#define SDL_HAT_LEFT     0x08

typedef Sint64 SDL_TouchID;
typedef Sint64 SDL_FingerID;
typedef Sint32 SDL_JoystickID;

struct SDL_CommonEvent      { Uint32 type, timestamp; };
struct SDL_WindowEvent      { Uint32 type, timestamp, windowID; Uint8 event, padding1, padding2, padding3; Sint32 data1, data2; };
struct SDL_KeyboardEvent    { Uint32 type, timestamp, windowID; Uint8 state, repeat, padding2, padding3; SDL_Keysym keysym; };
struct SDL_TextInputEvent   { Uint32 type, timestamp, windowID; char text[32]; };
struct SDL_MouseMotionEvent { Uint32 type, timestamp, windowID, which, state; Sint32 x, y, xrel, yrel; };
struct SDL_MouseButtonEvent { Uint32 type, timestamp, windowID, which; Uint8 button, state, clicks, padding1; Sint32 x, y; };
struct SDL_JoyAxisEvent     { Uint32 type, timestamp; SDL_JoystickID which; Uint8 axis, padding1, padding2, padding3; Sint16 value; Uint16 padding4; };
struct SDL_JoyBallEvent     { Uint32 type, timestamp; SDL_JoystickID which; Uint8 ball, padding1, padding2, padding3; Sint16 xrel, yrel; };
struct SDL_JoyHatEvent      { Uint32 type, timestamp; SDL_JoystickID which; Uint8 hat, value, padding1, padding2; };
struct SDL_JoyButtonEvent   { Uint32 type, timestamp; SDL_JoystickID which; Uint8 button, state, padding1, padding2; };
struct SDL_TouchFingerEvent { Uint32 type, timestamp; SDL_TouchID touchId; SDL_FingerID fingerId; float x, y, dx, dy, pressure; };
struct SDL_QuitEvent        { Uint32 type, timestamp; };

union SDL_Event
{
    Uint32               type;
    SDL_CommonEvent      common;
    SDL_WindowEvent      window;
    SDL_KeyboardEvent    key;
    SDL_TextInputEvent   text;
    SDL_MouseMotionEvent motion;
    SDL_MouseButtonEvent button;
    SDL_JoyAxisEvent     jaxis;
    SDL_JoyBallEvent     jball;
    SDL_JoyHatEvent      jhat;
    SDL_JoyButtonEvent   jbutton;
    SDL_TouchFingerEvent tfinger;
    SDL_QuitEvent        quit;
    Uint8                padding[56];
};

// SDL_PumpEvents reads buttons and touch screen (libnds scanKeys/touchRead)
// and queues keyboard events for button changes and mouse events for the
// stylus (bottom screen coordinates, 256x192) where there's no touch keyboard or button.
void SDL_PumpEvents( void );
int  SDL_PollEvent( SDL_Event * event );   // pumps if the queue is empty
int  SDL_WaitEvent( SDL_Event * event );   // waits for vblank between pumps
int  SDL_PushEvent( SDL_Event * event );

// called for every event as it is queued; returning 0 drops it
typedef int ( *SDL_EventFilter )( void * userdata, SDL_Event * event );
void SDL_SetEventFilter( SDL_EventFilter filter, void * userdata );

// text input: these only track the state. The touch keyboard (nds_keyboard.h) shows up
// when a text field is drawn as selected, and queues SDL_TEXTINPUT and key events.
void SDL_StartTextInput( void );
void SDL_StopTextInput( void );

// mouse: the stylus has no pointer
#define SDL_DISABLE 0
#define SDL_ENABLE  1
#define SDL_QUERY  -1
typedef enum { SDL_FALSE = 0, SDL_TRUE = 1 } SDL_bool;
int  SDL_ShowCursor( int toggle );
int  SDL_SetRelativeMouseMode( SDL_bool enabled );

// clipboard: none
int    SDL_SetClipboardText( char const * text );
char * SDL_GetClipboardText( void );       // returns "" (free with SDL_free)
SDL_bool SDL_HasClipboardText( void );
void   SDL_free( void * mem );

// joysticks: none (the DS buttons are keys)
struct SDL_Joystick;
int  SDL_NumJoysticks( void );
SDL_Joystick * SDL_JoystickOpen( int index );
char const * SDL_JoystickName( SDL_Joystick * joystick );
int  SDL_JoystickNumAxes( SDL_Joystick * joystick );
int  SDL_JoystickNumButtons( SDL_Joystick * joystick );
int  SDL_JoystickNumBalls( SDL_Joystick * joystick );
int  SDL_JoystickNumHats( SDL_Joystick * joystick );
int  SDL_JoystickEventState( int state );

// ---- init / errors ----

#define SDL_INIT_TIMER       0x0001
#define SDL_INIT_AUDIO       0x0010
#define SDL_INIT_VIDEO       0x0020
#define SDL_INIT_JOYSTICK    0x0200
#define SDL_INIT_NOPARACHUTE 0x100000

int    SDL_Init( Uint32 flags );            // succeeds for video/timer/joystick, fails for audio
int    SDL_InitSubSystem( Uint32 flags );
void   SDL_QuitSubSystem( Uint32 flags );
Uint32 SDL_WasInit( Uint32 flags );
void   SDL_Quit( void );
char const * SDL_GetError( void );
int    SDL_SetError( char const * fmt, ... );
void   SDL_ClearError( void );

// ---- audio: none yet (see rNDSSDL_mixer.h); loading always fails ----

typedef Uint16 SDL_AudioFormat;
#define AUDIO_U8     0x0008
#define AUDIO_S16LSB 0x8010
#define AUDIO_S16SYS AUDIO_S16LSB

struct SDL_AudioSpec
{
    int freq;
    SDL_AudioFormat format;
    Uint8  channels, silence;
    Uint16 samples, padding;
    Uint32 size;
    void ( *callback )( void * userdata, Uint8 * stream, int len );
    void * userdata;
};

struct SDL_AudioCVT
{
    int needed;
    Uint8 * buf;
    int len, len_cvt, len_mult;
    double len_ratio;
};

SDL_AudioSpec * SDL_LoadWAV( char const * file, SDL_AudioSpec * spec, Uint8 ** buf, Uint32 * len );
void SDL_FreeWAV( Uint8 * buf );
int  SDL_BuildAudioCVT( SDL_AudioCVT * cvt, SDL_AudioFormat srcFormat, Uint8 srcChannels, int srcRate,
                        SDL_AudioFormat dstFormat, Uint8 dstChannels, int dstRate );
int  SDL_ConvertAudio( SDL_AudioCVT * cvt );
void SDL_PauseAudio( int pause );

// ---- video: one fixed 256x192 "window" = the top screen ----
//
// SDL_GL_CreateContext sets up the 3D hardware (VRAM banks, glInit);
// SDL_GL_SwapWindow flushes the geometry and waits for vblank.

#define NDS_SCREEN_WIDTH  256
#define NDS_SCREEN_HEIGHT 192

struct SDL_Window;
typedef void * SDL_GLContext;

struct SDL_Rect { int x, y, w, h; };

struct SDL_DisplayMode
{
    Uint32 format;
    int w, h, refresh_rate;
    void * driverdata;
};

enum SDL_WindowFlags
{
    SDL_WINDOW_FULLSCREEN = 0x1, SDL_WINDOW_OPENGL = 0x2, SDL_WINDOW_SHOWN = 0x4,
    SDL_WINDOW_HIDDEN = 0x8, SDL_WINDOW_BORDERLESS = 0x10, SDL_WINDOW_RESIZABLE = 0x20,
    SDL_WINDOW_MINIMIZED = 0x40, SDL_WINDOW_MAXIMIZED = 0x80, SDL_WINDOW_INPUT_FOCUS = 0x200,
    SDL_WINDOW_FULLSCREEN_DESKTOP = SDL_WINDOW_FULLSCREEN | 0x1000,
    SDL_WINDOW_ALLOW_HIGHDPI = 0x2000
};

#define SDL_WINDOWPOS_UNDEFINED 0x1FFF0000
#define SDL_WINDOWPOS_CENTERED  0x2FFF0000
#define SDL_WINDOWPOS_CENTERED_DISPLAY( X ) ( SDL_WINDOWPOS_CENTERED | ( X ) )

enum SDL_GLattr
{
    SDL_GL_RED_SIZE, SDL_GL_GREEN_SIZE, SDL_GL_BLUE_SIZE, SDL_GL_ALPHA_SIZE,
    SDL_GL_BUFFER_SIZE, SDL_GL_DOUBLEBUFFER, SDL_GL_DEPTH_SIZE, SDL_GL_STENCIL_SIZE
};

int  SDL_GetNumVideoDisplays( void );
int  SDL_GetNumDisplayModes( int displayIndex );
int  SDL_GetDisplayMode( int displayIndex, int modeIndex, SDL_DisplayMode * mode );
int  SDL_GetDesktopDisplayMode( int displayIndex, SDL_DisplayMode * mode );
int  SDL_GetCurrentDisplayMode( int displayIndex, SDL_DisplayMode * mode );
SDL_DisplayMode * SDL_GetClosestDisplayMode( int displayIndex, SDL_DisplayMode const * mode,
                                             SDL_DisplayMode * closest );
int  SDL_GetDisplayBounds( int displayIndex, SDL_Rect * rect );

SDL_Window * SDL_CreateWindow( char const * title, int x, int y, int w, int h, Uint32 flags );
void   SDL_DestroyWindow( SDL_Window * window );
Uint32 SDL_GetWindowFlags( SDL_Window * window );
int  SDL_GetWindowDisplayIndex( SDL_Window * window );
int  SDL_GetWindowDisplayMode( SDL_Window * window, SDL_DisplayMode * mode );
int  SDL_SetWindowDisplayMode( SDL_Window * window, SDL_DisplayMode const * mode );
int  SDL_SetWindowFullscreen( SDL_Window * window, Uint32 flags );
void SDL_GetWindowSize( SDL_Window * window, int * w, int * h );
void SDL_SetWindowSize( SDL_Window * window, int w, int h );
void SDL_GetWindowPosition( SDL_Window * window, int * x, int * y );
void SDL_SetWindowPosition( SDL_Window * window, int x, int y );
void SDL_SetWindowTitle( SDL_Window * window, char const * title );
void SDL_SetWindowIcon( SDL_Window * window, SDL_Surface * icon );
void SDL_SetWindowResizable( SDL_Window * window, SDL_bool resizable );
void SDL_MinimizeWindow( SDL_Window * window );
void SDL_MaximizeWindow( SDL_Window * window );
void SDL_RestoreWindow( SDL_Window * window );
void SDL_WarpMouseInWindow( SDL_Window * window, int x, int y );

int  SDL_GL_SetAttribute( SDL_GLattr attr, int value );
int  SDL_GL_GetAttribute( SDL_GLattr attr, int * value );
SDL_GLContext SDL_GL_CreateContext( SDL_Window * window );
void SDL_GL_DeleteContext( SDL_GLContext context );
void SDL_GL_GetDrawableSize( SDL_Window * window, int * w, int * h );
int  SDL_GL_SetSwapInterval( int interval );
void SDL_GL_SwapWindow( SDL_Window * window );
void * SDL_GL_GetProcAddress( char const * proc );   // always NULL

// ---- version ----

struct SDL_version { Uint8 major, minor, patch; };
#define SDL_VERSION( x ) { ( x )->major = SDL_MAJOR_VERSION; ( x )->minor = SDL_MINOR_VERSION; ( x )->patch = SDL_PATCHLEVEL; }
void SDL_GetVersion( SDL_version * ver );

// ---- pixel formats / images ----

#define SDL_PIXELFORMAT_RGB555 0x15130F02u   // what the DS displays
SDL_bool SDL_PixelFormatEnumToMasks( Uint32 format, int * bpp, Uint32 * Rmask, Uint32 * Gmask,
                                     Uint32 * Bmask, Uint32 * Amask );
int SDL_SaveBMP( SDL_Surface * surface, char const * file );   // fails: -1

// ---- threads: none (single threaded; mutexes are no-ops) ----

struct SDL_mutex;
struct SDL_Thread;
typedef int ( *SDL_ThreadFunction )( void * data );
SDL_mutex * SDL_CreateMutex( void );     // a dummy, never NULL
void SDL_DestroyMutex( SDL_mutex * mutex );
int  SDL_LockMutex( SDL_mutex * mutex );
int  SDL_UnlockMutex( SDL_mutex * mutex );
#define SDL_mutexP( m ) SDL_LockMutex( m )
#define SDL_mutexV( m ) SDL_UnlockMutex( m )
SDL_Thread * SDL_CreateThread( SDL_ThreadFunction fn, char const * name, void * data ); // fails: NULL
void SDL_WaitThread( SDL_Thread * thread, int * status );

#endif
