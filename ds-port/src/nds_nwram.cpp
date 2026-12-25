/* Nintendo DS(i) port: code in NWRAM.
 *
 * The DSi has 768 KB of extra RAM on a 32 bit bus ("New Shared WRAM"). Filling a
 * cache line takes 11 bus cycles there, 23 from main RAM, and the game spends more
 * than half of its time waiting for the cache. Bank A belongs to the ARM7 (libnds'
 * convention); B and C, 512 KB, are ours, one after the other at 0x03700000.
 *
 * ds-port/game/nwram.txt lists what runs from there; ds-port/tools/nwram.py makes
 * the linker script. The code is part of the ARM9 binary, loaded to where the heap
 * will be, and copied here before anything else runs: cothread_start() is the last
 * thing the crt0 calls. Everything below has to work without any other function,
 * because the C library is part of what is copied.
 *
 * The rest of the 512 KB is a small heap, see nds_fastmem.h.
 */
#include "nds_fastmem.h"
#include "nds_font5x9.h"
#include "nds_port.h"

#include <nds.h>
#include <malloc.h>
#include <new>

extern "C"
{
extern uint32_t __nwram_lma[], __nwram_start[], __nwram_end[];
int __real_cothread_start( int argc, char ** argv );
int __wrap_cothread_start( int argc, char ** argv );
// libnds' allocator with a memory area of its own
void * libnds_create_mspace_with_base( void * base, size_t capacity, int locked );
void * libnds_mspace_malloc( void * space, size_t size );
void libnds_mspace_free( void * space, void * p );
size_t libnds_mspace_set_footprint_limit( void * space, size_t bytes );
struct mallinfo libnds_mspace_mallinfo( void * space );
}

namespace
{

const uint32_t NWRAM = 0x03700000, SLOT = 0x8000;
const int SLOTS = 16;

// Banks C and B to the ARM9. The ROM header asks the loader for the same, but not
// every loader does it. False if it has taken the access away.
inline bool Map()
{
    if ( !( REG_SCFG_EXT & SCFG_EXT_MBK_RAM ) )
        return false;
    for ( int i = 0; i < 8; ++i )
    {
        uint8_t slot = 0x80 | ( i << 2 ); // on, ARM9, offset i
        if ( !( REG_MBK9 & BIT( 8 + i ) ) )
            REG_MBK2[i] = slot;
        if ( !( REG_MBK9 & BIT( 16 + i ) ) )
            REG_MBK4[i] = slot;
    }
    // start, image size (3: 256 KB) and end, in units of 32 KB from 0x03000000
    REG_MBK8 = ( 0xe0 << 3 ) | ( 3 << 12 ) | ( 0xe8 << 19 );
    REG_MBK7 = ( 0xe8 << 3 ) | ( 3 << 12 ) | ( 0xf0 << 19 );

    // each slot has to be there, and only once
    for ( int i = 0; i < SLOTS; ++i )
        *(vu32 *)( NWRAM + i * SLOT ) = 0x4e570000 + i;
    for ( int i = 0; i < SLOTS; ++i )
        if ( *(vu32 *)( NWRAM + i * SLOT ) != 0x4e570000u + i )
            return false;
    return true;
}

// Region 3 of libnds' MPU setup covers 0x03000000-0x037fffff, without cache
// (mpu_setup.s). Switch on both caches and the write buffer for it.
__attribute__(( target( "arm" ), noinline )) void Cache()
{
    uint32_t v;
    asm volatile( "mcr p15, 0, %0, c7, c10, 4\n" // drain the write buffer
                  "mcr p15, 0, %0, c7, c5, 0\n"  // empty the code cache
                  "mrc p15, 0, %0, c2, c0, 0\n orr %0, %0, #8\n mcr p15, 0, %0, c2, c0, 0\n"
                  "mrc p15, 0, %0, c2, c0, 1\n orr %0, %0, #8\n mcr p15, 0, %0, c2, c0, 1\n"
                  "mrc p15, 0, %0, c3, c0, 0\n orr %0, %0, #8\n mcr p15, 0, %0, c3, c0, 0\n"
                  : "=&r"( v ) : "0"( 0 ) : "memory" );
}

void Text( int x, int y, char const * s )
{
    vu16 * vram = (vu16 *)0x06200000; // 8 bpp, no byte writes
    for ( ; *s; ++s, x += NDS_FONT_W )
        for ( int r = 0; r < NDS_FONT_H; ++r )
            for ( int b = 0; b < NDS_FONT_W; ++b )
                if ( nds_font5x9[*s - NDS_FONT_FIRST][r] & ( 1 << ( NDS_FONT_W - 1 - b ) ) )
                {
                    vu16 & p = vram[( ( y + r ) * 256 + x + b ) >> 1];
                    p = p | ( ( x + b ) & 1 ? 0x100 : 1 );
                }
}

void Missing()
{
    REG_POWERCNT = ( POWER_LCD | POWER_2D_A | POWER_2D_B ) & 0xffff;
    VRAM_C_CR = VRAM_ENABLE | VRAM_C_SUB_BG;
    for ( int i = 0; i < 256 * 192 / 2; ++i )
        ( (vu16 *)0x06200000 )[i] = 0;
    REG_DISPCNT_SUB = MODE_5_2D | DISPLAY_BG2_ACTIVE;
    REG_BG2CNT_SUB = BG_BMP8_256x256;
    REG_BG2PA_SUB = REG_BG2PD_SUB = 256;
    REG_BG2PB_SUB = REG_BG2PC_SUB = 0;
    REG_BG2X_SUB = REG_BG2Y_SUB = 0;
    REG_MASTER_BRIGHT_SUB = 0;
    BG_PALETTE_SUB[0] = RGB15( 8, 0, 0 );
    BG_PALETTE_SUB[1] = RGB15( 31, 31, 31 );
    Text( 8, 60, "This build needs the DSi's extra RAM (NWRAM)," );
    Text( 8, 72, "and the program that started it has locked it." );
    Text( 8, 90, "Start it another way, or use the build without." );
    while ( true )
        ;
}

} // namespace

extern "C" __attribute__(( optimize( "no-tree-loop-distribute-patterns" ) )) int __wrap_cothread_start( int argc, char ** argv )
{
    if ( !isDSiMode() || !Map() )
        Missing();
    uint32_t const * from = __nwram_lma;
    for ( vu32 * to = __nwram_start; to < __nwram_end; )
        *to++ = *from++;
    Cache();
    return __real_cothread_start( argc, argv );
}

// ---- the heap behind the code ----

namespace
{

const uint32_t NWRAM_END = NWRAM + SLOTS * SLOT;
void * s_space = 0;

} // namespace

void * nds_FastAlloc( size_t size )
{
    if ( !s_space )
    {
        size_t const total = NWRAM_END - uint32_t( __nwram_end );
        s_space = libnds_create_mspace_with_base( __nwram_end, total, 0 );
        // or it would grow into main RAM with sbrk()
        libnds_mspace_set_footprint_limit( s_space, total );
    }
    void * p = s_space ? libnds_mspace_malloc( s_space, size ) : 0;
    return p ? p : ::operator new( size );
}

void nds_FastFree( void * p )
{
    if ( uint32_t( p ) >= NWRAM && uint32_t( p ) < NWRAM_END )
        libnds_mspace_free( s_space, p );
    else
        ::operator delete( p );
}

void nds_FastStats( unsigned & used, unsigned & total )
{
    total = NWRAM_END - uint32_t( __nwram_end );
    used = s_space ? libnds_mspace_mallinfo( s_space ).uordblks : 0;
}
