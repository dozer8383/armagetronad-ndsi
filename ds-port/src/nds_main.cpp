/* Nintendo DS(i) port: startup (see nds_port.h). */
#include "nds_port.h"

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

// bottom screen: progress pane (rows 0-8, BG1) above the scrolling log
// (rows 10-23, BG0, stdout/stderr)
PrintConsole s_progress, s_log;

size_t FreeHeap()
{
    // never-used heap above the break, plus free blocks inside it
    struct mallinfo mi = mallinfo();
    uint8_t * limit = (uint8_t *)getHeapLimit();
    uint8_t * end = (uint8_t *)sbrk( 0 );
    return ( limit > end ? (size_t)( limit - end ) : 0 ) + mi.fordblks;
}

// keep the last messages on screen instead of returning to the loader
void HaltOnExit()
{
    nds_Checkpoint( "EXIT" );
    while ( true )
        swiWaitForVBlank();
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
    printf( "\nterminate: %s\n", what );
    nds_Checkpoint( "TERMINATE" );
    while ( true )
        swiWaitForVBlank();
}

} // namespace

void nds_Startup( void )
{
    // the ARM9 stack starts in DTCM (16 KB) and may grow down into the top of
    // main RAM; keep malloc out of that range
    reduceHeapSize( 128 * 1024 );

    videoSetModeSub( MODE_0_2D );
    vramSetBankC( VRAM_C_SUB_BG );
    consoleInit( &s_log, 0, BgType_Text4bpp, BgSize_T_256x256, 22, 3, false, true );
    consoleInit( &s_progress, 1, BgType_Text4bpp, BgSize_T_256x256, 23, 3, false, true );
    consoleSetWindow( &s_progress, 0, 0, 32, 9 );
    consoleSetWindow( &s_log, 0, 10, 32, 14 );
    consoleSelect( &s_log );

    nds_InstallCrashHandler(); // libnds' handler can't run in DSi mode
    NDS_GetMicroseconds(); // starts the clock
    atexit( HaltOnExit );
    std::set_terminate( Terminate );

    bool nitro = nitroFSInit( NULL );
    bool fat = fatInitDefault();
    consoleSelect( &s_progress );
    printf( "Armagetron Advanced %s\n", isDSiMode() ? "DSi mode" : "DS mode" );
    printf( "nitrofs %s, sd/fat %s\n", nitro ? "ok" : "FAILED", fat ? "ok" : "none" );
    consoleSelect( &s_log );
    if ( fat )
    {
        // user data and config (USER_DATA_DIR in aa_config.h)
        mkdir( isDSiMode() ? "sd:/data" : "fat:/data", 0777 );
        mkdir( nds_UserDir(), 0777 );
    }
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
    // crash report: append to the log (the lines just before the crash
    // usually explain it)
    consoleSelect( &s_log );
}

void nds_Status( char const * text )
{
    // last row of the progress pane, overwritten in place
    consoleSelect( &s_progress );
    printf( "\x1b[8;0H%-31.31s", text );
    consoleSelect( &s_log );
}

void nds_Checkpoint( char const * what )
{
    unsigned ms = (unsigned)( NDS_GetMicroseconds() / 1000 );
    consoleSelect( &s_progress );
    printf( "%3u.%03u %4uK %.17s\n", ms / 1000, ms % 1000,
            (unsigned)( FreeHeap() / 1024 ), what );
    consoleSelect( &s_log );
}
