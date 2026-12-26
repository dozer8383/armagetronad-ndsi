/* Nintendo DS(i) port: startup (see nds_port.h). */
#include "nds_port.h"
#include "nds_bottom.h"
#include "nds_net.h"

#include <nds.h>
#include <fat.h>
#include <filesystem.h>

#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>

#include <exception>
#include <new>

// SDL stand-in clock (render/rNDSSDL.cpp, C++ linkage)
uint64_t NDS_GetMicroseconds( void );

namespace
{

size_t FreeHeap()
{
    // never-used heap above the break, plus free blocks inside it
    struct mallinfo mi = mallinfo();
    uint8_t * limit = (uint8_t *)getHeapLimit();
    uint8_t * end = (uint8_t *)sbrk( 0 );
    return ( limit > end ? (size_t)( limit - end ) : 0 ) + mi.fordblks;
}

// uncaught exceptions (and abort through std::terminate): say what, then halt
void Terminate()
{
    char const * what = "unknown exception";
    try
    {
        std::exception_ptr e = std::current_exception();
        if ( e )
            std::rethrow_exception( e );
        what = "terminate without exception";
    }
    catch ( std::bad_alloc const & )
    {
        what = "OUT OF MEMORY (bad_alloc)";
    }
    catch ( std::exception const & e )
    {
        what = e.what();
    }
    catch ( ... )
    {
    }
    nds_ShowLog();
    printf( "\nterminate: %s\n", what );
    nds_Checkpoint( "TERMINATE" );
    while ( true )
        swiWaitForVBlank();
}

} // namespace

// libnds calls this for every exit with an error, abort() included, right before it
// resets the console into the DSi menu. Keep the last messages on screen instead.
// (Not with atexit: its 32 slots are full of static destructors before main starts.)
extern "C" void systemErrorExit( int rc )
{
    nds_ShowLog();
    printf( "\n\x1b[31m*** EXIT, code %d ***\x1b[39m\n", rc );
    nds_Checkpoint( "EXIT" );
    while ( true )
        swiWaitForVBlank();
}

void nds_Exit( void )
{
    nds_ShowLog();
    // (should the reset hang, this is what stays on the screen)
    printf( "\nSettings saved. You can turn the console off.\n" );
    nds_NetDisconnect();
    for ( int i = 0; i < 30; ++i ) // for the ARM7 and the text
        swiWaitForVBlank();
    _exit( 0 );
}

extern "C" char const nds_Build[] =
#include "../gen/nds_build.inc"
    ;

bool nds_noSound = false, nds_noWifi = false;

void nds_Startup( void )
{
    // the ARM9 stack starts in DTCM (16 KB) and may grow down into the top of
    // main RAM; keep malloc out of that range
    reduceHeapSize( 128 * 1024 );

    // bottom screen: HUD above, log below (nds_bottom.h)
    nds_BottomInit();

    nds_InstallCrashHandler(); // libnds' handler can't run in DSi mode
    nds_StartWatchdog();
    disableSleep(); // closing the lid is handled in rNDSSDL.cpp
    NDS_GetMicroseconds(); // starts the clock
    std::set_terminate( Terminate );

    bool nitro = nitroFSInit( NULL );
    bool fat = fatInitDefault();
    printf( "Armagetron Advanced, %s; nitrofs %s, sd %s\n",
            isDSiMode() ? "DSi mode" : "DS mode", nitro ? "ok" : "FAILED", fat ? "ok" : "none" );
    printf( "%s\n", nds_Build );
    if ( fat )
    {
        // user data and config (USER_DATA_DIR in aa_config.h)
        mkdir( isDSiMode() ? "sd:/data" : "fat:/data", 0777 );
        mkdir( nds_UserDir(), 0777 );
    }

    // To find out what a hang at startup has to do with (784768e on the console):
    printf( "\x1b[33mhold L now: no sound, R: no wifi\x1b[39m\n" );
    for ( int i = 0; i < 120; ++i )
    {
        swiWaitForVBlank();
        nds_noSound = nds_noSound || !( REG_KEYINPUT & KEY_L );
        nds_noWifi = nds_noWifi || !( REG_KEYINPUT & KEY_R );
    }
    if ( nds_noSound )
        printf( "L: no sound\n" );
    if ( nds_noWifi )
        printf( "R: no wifi\n" );
    printf( "user dir %s\n", nds_UserDir() );


    nds_Checkpoint( "startup" );
}

extern "C" const char * nds_UserName( void )
{
    // console settings: UTF-16, up to 10 characters -> UTF-8
    static char name[32];
    char * out = name;
    int len = PersonalData->nameLen;
    if ( len > 10 )
        len = 10;
    for ( int i = 0; i < len; ++i )
    {
        unsigned c = static_cast< u16 >( PersonalData->name[i] );
        if ( c < 0x80 )
            *out++ = char( c );
        else if ( c < 0x800 )
        {
            *out++ = char( 0xc0 | ( c >> 6 ) );
            *out++ = char( 0x80 | ( c & 0x3f ) );
        }
        else
        {
            *out++ = char( 0xe0 | ( c >> 12 ) );
            *out++ = char( 0x80 | ( ( c >> 6 ) & 0x3f ) );
            *out++ = char( 0x80 | ( c & 0x3f ) );
        }
    }
    *out = 0;
    return name;
}

extern "C" const char * nds_UserDir( void )
{
    // DSi: the console's SD slot; DS: the flash card (DLDI) is "fat:"
    return isDSiMode() ? "sd:/data/armagetronad" : "fat:/data/armagetronad";
}

void nds_ShowLog( void )
{
    // for the last words of a crash: they go into the log like everything else
    // (the lines just before usually explain it), but no frame will show them
    nds_BottomNoMoreFrames();
}

void nds_Status( char const * text )
{
    // the row just above the log, overwritten in place
    int y = NDS_LOG_TOP - 2 - NDS_FONT_HEIGHT;
    nds_BottomFill( 0, y, 256, NDS_FONT_HEIGHT, NDS_COLOR_BACKGROUND );
    nds_BottomText( 0, y, NDS_COLOR_DIM, text );
}

unsigned nds_FreeHeap( void )
{
    return (unsigned)FreeHeap();
}

void nds_Checkpoint( char const * what )
{
    // A slow start is no hang: the watchdog would print into the middle of the line
    // below, and then everything froze (blank card, build without DEBUG=1).
    nds_Alive();
    unsigned ms = (unsigned)( NDS_GetMicroseconds() / 1000 );
    printf( "\x1b[90m%3u.%03u %5uK %s\x1b[39m\n", ms / 1000, ms % 1000,
            (unsigned)( FreeHeap() / 1024 ), what );
}
