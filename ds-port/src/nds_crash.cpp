/* Nintendo DS(i) port: crash report for CPU exceptions (see nds_crash_s.s).
 *
 * Prints the exception type, pc/lr/sp and the words on the stack that look
 * like code addresses (a rough backtrace), on the bottom screen. Symbolize on
 * the host with:
 *   arm-none-eabi-addr2line -f -C -e build/armagetronad-dsi.elf <addresses>
 */
#include "nds_port.h"

#include <nds.h>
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
        || ( a >= 0x01ff0000 && a < 0x01ff8000 ); // ITCM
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
