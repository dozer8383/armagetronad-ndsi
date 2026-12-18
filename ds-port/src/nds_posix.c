/* Nintendo DS(i): POSIX bits and atomics BlocksDS' libc doesn't provide.
 *
 * The game only needs these in passing: usleep for short waits, umask when
 * creating directories, dup/dup2 to redirect stdout/stderr into log files
 * (not available: the console keeps them). The ARMv5 core has no atomic
 * instructions, so 4-byte compare-and-swap disables interrupts instead. */
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/types.h>

#include <nds.h>

int usleep( useconds_t usec )
{
    /* swiDelay counts 4 cycles at 33.5 MHz: about 8.4 per microsecond */
    while ( usec > 100000 )
    {
        swiDelay( 100000 * 8 );
        usec -= 100000;
    }
    swiDelay( usec * 8 + 1 );
    return 0;
}

mode_t umask( mode_t mask )
{
    (void)mask;
    return 022;
}

int dup( int fd )
{
    (void)fd;
    errno = ENOSYS;
    return -1;
}

int dup2( int fd, int fd2 )
{
    (void)fd;
    (void)fd2;
    errno = ENOSYS;
    return -1;
}

bool __atomic_compare_exchange_4( volatile void * ptr, void * expected, uint32_t desired,
                                  bool weak, int success, int failure )
{
    (void)weak;
    (void)success;
    (void)failure;
    volatile uint32_t * p = (volatile uint32_t *)ptr;
    uint32_t * e = (uint32_t *)expected;

    int ime = enterCriticalSection();
    bool ok = *p == *e;
    if ( ok )
        *p = desired;
    else
        *e = *p;
    leaveCriticalSection( ime );
    return ok;
}
