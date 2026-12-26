/* Nintendo DS(i) port: crash report for CPU exceptions (see nds_crash_s.s).
 *
 * Prints the exception type, pc/lr/sp and the words on the stack that look
 * like code addresses (a rough backtrace), on the bottom screen. Symbolize on
 * the host with:
 *   arm-none-eabi-addr2line -f -C -e build/armagetronad-dsi.elf <addresses>
 */
#include "nds_bottom.h"
#include "nds_net.h"
#include "nds_port.h"

#include <nds.h>
#include <nds/fifocommon.h>
#include <time.h>
#include <stdint.h>
#include <stdio.h>

extern "C"
{
uint32_t nds_crashRegs[18];
void nds_ExcDataAbort( void );
void nds_ExcPrefetchAbort( void );
void nds_ExcUndefined( void );
void nds_CrashReport( void );
extern const char * exceptionMsg; // libndsCrash() (asserts) sets it
extern char __text_start[], __text_end[];
}

namespace
{

bool IsCode( uint32_t a )
{
    a &= ~1u;
    return ( a >= (uint32_t)__text_start && a < (uint32_t)__text_end )
        || ( a >= 0x01ff0000 && a < 0x01ff8000 )  // ITCM
        || ( a >= 0x03700000 && a < 0x03780000 ); // NWRAM
}

} // namespace

extern "C" void nds_CrashReport( void )
{
    static char const * const types[] = { "DATA ABORT", "PREFETCH ABORT", "UNDEFINED" };
    uint32_t const * r = nds_crashRegs;
    uint32_t type = r[17];

    nds_ShowLog();
    printf( "\n\x1b[31m*** %s ***\x1b[39m\n", type < 3 ? types[type] : "EXCEPTION" );
    if ( type == 2 && exceptionMsg )
        printf( "%s\n", exceptionMsg );
    printf( "pc %08lx %s\n", (unsigned long)r[15], ( r[16] & 0x20 ) ? "thumb" : "arm" );
    printf( "lr %08lx sp %08lx\n", (unsigned long)r[14], (unsigned long)r[13] );
    for ( int i = 0; i < 13; i += 4 )
    {
        for ( int j = i; j < i + 4 && j < 13; ++j )
            printf( "%08lx ", (unsigned long)r[j] );
        printf( "\n" );
    }

    // code addresses on the stack, nearest first
    printf( "stack:" );
    uint32_t const * sp = (uint32_t const *)( r[13] & ~3u );
    int found = 0;
    for ( int i = 0; i < 512 && found < 12; ++i )
    {
        uint32_t a = (uint32_t)( sp + i );
        if ( a < 0x02000000 || a >= 0x03000000 )
            break;
        if ( IsCode( sp[i] ) )
        {
            printf( " %07lx", (unsigned long)sp[i] );
            ++found;
        }
    }
    printf( "\n" );

    while ( true )
        swiWaitForVBlank();
}

void nds_InstallCrashHandler( void )
{
    int old = enterCriticalSection();
    SystemVectors.data_abort = nds_ExcDataAbort;
    SystemVectors.prefetch_abort = nds_ExcPrefetchAbort;
    SystemVectors.undefined = nds_ExcUndefined;
    setVectorBase( 0 );
    leaveCriticalSection( old );
}

// ---- the game stands still, but nothing crashed ----

void sr_ndsFlushProfileLog(); // src/render/rNDSSDL.cpp

namespace
{

const int WATCHDOG_FRAMES = 20 * 60;
volatile int s_stillFrames = 0;
cothread_info_t const * s_mainThread = 0;

int WatchdogThread( void * )
{
    while ( true )
    {
        cothread_yield_irq( IRQ_VBLANK );
        static time_t before = 0;
        if ( s_stillFrames == WATCHDOG_FRAMES - 180 )
            before = time( 0 );
        if ( ++s_stillFrames != WATCHDOG_FRAMES )
            continue;

        // This thread has the higher priority, so the main thread isn't running now and
        // its registers are in its thread information.
        uint32_t const sp = s_mainThread->cpu.sp;
        char text[128];
        int n = snprintf( text, sizeof( text ), "%lx %lx", (unsigned long)s_mainThread->cpu.pc,
                          (unsigned long)s_mainThread->cpu.lr );
        int found = 0;
        for ( uint32_t a = sp & ~3u; a < 0x03000000 && a < sp + 4096 && found < 10; a += 4 )
        {
            uint32_t const v = *reinterpret_cast< uint32_t const * >( a );
            if ( IsCode( v ) && v != s_mainThread->cpu.lr && n < int( sizeof( text ) ) - 10 )
            {
                n += snprintf( text + n, sizeof( text ) - n, " %lx", (unsigned long)v );
                ++found;
            }
        }
        nds_BottomReserve( 0 ); // (the keyboard may be in front of the log)
        printf( "\n\x1b[31mno frame for 20 s\x1b[39m, 3D %s, waiting for irq %lx signal %lx, at:\n%s\n",
                GFX_STATUS & ( 1 << 27 ) ? "busy" : "idle", (unsigned long)s_mainThread->wait_irq_mask,
                (unsigned long)s_mainThread->wait_signal_id, text );
        // the ARM7 counts the seconds in an interrupt; the SD card's
        // answer is missing if the ARM7 got stuck while reading
        printf( "arm7 clock %s, sd answer %s\n", time( 0 ) != before ? "runs" : "STOPPED",
                fifoCheckValue32( FIFO_STORAGE ) ? "THERE" : "missing" );
        nds_NetNotesToFile( true ); // (startup hangs, too: normally on after the first second)
        nds_NetNote( "%s: no frame for 20 s: 3D %d irq %lx signal %lx: %s", nds_Build, int( ( GFX_STATUS >> 27 ) & 1 ),
                     (unsigned long)s_mainThread->wait_irq_mask, (unsigned long)s_mainThread->wait_signal_id, text );
        sr_ndsFlushProfileLog();
    }
    return 0;
}

} // namespace

void nds_StartWatchdog( void )
{
    s_mainThread = reinterpret_cast< cothread_info_t const * >( cothread_get_current() );
    cothread_create_priority( WatchdogThread, 0, 8 * 1024, 16, COTHREAD_DETACHED );
}

void nds_Alive( void )
{
    s_stillFrames = 0;
}
