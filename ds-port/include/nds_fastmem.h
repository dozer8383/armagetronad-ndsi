/* Nintendo DS(i) port: memory for small things that are read all the time.
 *
 * What is left of NWRAM behind the code (ds-port/src/nds_nwram.cpp) is a small heap
 * of its own. Reading from it after a cache miss takes half as long as from main RAM.
 * When it is full, the normal heap is used, so it is only ever a matter of speed.
 * For the main thread only. Not for data the ARM7 reads.
 */
#ifndef NDS_FASTMEM_H
#define NDS_FASTMEM_H

#include <stddef.h>

void * nds_FastAlloc( size_t size ); // throws std::bad_alloc like operator new
void nds_FastFree( void * p );
void nds_FastStats( unsigned & used, unsigned & total ); // bytes

// in a class: its objects go there
#define NDS_FAST_OBJECTS                                                   \
public:                                                                    \
    static void * operator new( size_t size ) { return nds_FastAlloc( size ); } \
    static void * operator new( size_t, void * p ) { return p; }           \
    static void operator delete( void * p ) { nds_FastFree( p ); }

// for containers
template< class T > struct ndsFastAllocator
{
    typedef T value_type;
    ndsFastAllocator() {}
    template< class U > ndsFastAllocator( ndsFastAllocator< U > const & ) {}
    T * allocate( size_t n ) { return static_cast< T * >( nds_FastAlloc( n * sizeof( T ) ) ); }
    void deallocate( T * p, size_t ) { nds_FastFree( p ); }
    template< class U > bool operator ==( ndsFastAllocator< U > const & ) const { return true; }
    template< class U > bool operator !=( ndsFastAllocator< U > const & ) const { return false; }
};

#endif
