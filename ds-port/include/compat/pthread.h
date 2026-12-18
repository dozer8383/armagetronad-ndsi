/* Nintendo DS(i): single-threaded pthread for libraries that expect it.
 *
 * BlocksDS has no pthreads. The port never starts threads, so this gives
 * correct single-threaded semantics: mutexes and condition variables do
 * nothing, pthread_once runs once, thread-specific keys are plain global
 * slots (protobuf built with GOOGLE_PROTOBUF_NO_THREADLOCAL keeps its
 * per-thread data there), thread creation fails.
 *
 * Lives in ds-port/include/compat, which is on the include path of the
 * protobuf build and the game. */
#pragma once
#include <errno.h>
#include <stddef.h>
#include <sys/types.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int pthread_t;
typedef int pthread_attr_t;
typedef int pthread_mutex_t;
typedef int pthread_mutexattr_t;
typedef int pthread_cond_t;
typedef int pthread_condattr_t;
typedef int pthread_once_t;
typedef unsigned int pthread_key_t;
typedef int pthread_rwlock_t;
typedef int pthread_rwlockattr_t;

#define PTHREAD_MUTEX_INITIALIZER 0
#define PTHREAD_COND_INITIALIZER 0
#define PTHREAD_RWLOCK_INITIALIZER 0
#define PTHREAD_ONCE_INIT 0
#define PTHREAD_MUTEX_NORMAL 0
#define PTHREAD_MUTEX_RECURSIVE 1
#define PTHREAD_CREATE_JOINABLE 0
#define PTHREAD_CREATE_DETACHED 1

static inline int pthread_mutex_init( pthread_mutex_t * m, const pthread_mutexattr_t * a ) { (void)m; (void)a; return 0; }
static inline int pthread_mutex_destroy( pthread_mutex_t * m ) { (void)m; return 0; }
static inline int pthread_mutex_lock( pthread_mutex_t * m ) { (void)m; return 0; }
static inline int pthread_mutex_trylock( pthread_mutex_t * m ) { (void)m; return 0; }
static inline int pthread_mutex_unlock( pthread_mutex_t * m ) { (void)m; return 0; }
static inline int pthread_mutexattr_init( pthread_mutexattr_t * a ) { (void)a; return 0; }
static inline int pthread_mutexattr_settype( pthread_mutexattr_t * a, int t ) { (void)a; (void)t; return 0; }
static inline int pthread_mutexattr_destroy( pthread_mutexattr_t * a ) { (void)a; return 0; }

static inline int pthread_rwlock_init( pthread_rwlock_t * l, const pthread_rwlockattr_t * a ) { (void)l; (void)a; return 0; }
static inline int pthread_rwlock_destroy( pthread_rwlock_t * l ) { (void)l; return 0; }
static inline int pthread_rwlock_rdlock( pthread_rwlock_t * l ) { (void)l; return 0; }
static inline int pthread_rwlock_wrlock( pthread_rwlock_t * l ) { (void)l; return 0; }
static inline int pthread_rwlock_unlock( pthread_rwlock_t * l ) { (void)l; return 0; }

static inline int pthread_cond_init( pthread_cond_t * c, const pthread_condattr_t * a ) { (void)c; (void)a; return 0; }
static inline int pthread_cond_destroy( pthread_cond_t * c ) { (void)c; return 0; }
static inline int pthread_cond_wait( pthread_cond_t * c, pthread_mutex_t * m ) { (void)c; (void)m; return 0; }
static inline int pthread_cond_timedwait( pthread_cond_t * c, pthread_mutex_t * m, const struct timespec * t ) { (void)c; (void)m; (void)t; return ETIMEDOUT; }
static inline int pthread_cond_signal( pthread_cond_t * c ) { (void)c; return 0; }
static inline int pthread_cond_broadcast( pthread_cond_t * c ) { (void)c; return 0; }

static inline int pthread_create( pthread_t * t, const pthread_attr_t * a, void * ( *f )( void * ), void * d ) { (void)t; (void)a; (void)f; (void)d; return EAGAIN; }
static inline int pthread_join( pthread_t t, void ** r ) { (void)t; (void)r; return ESRCH; }
static inline int pthread_detach( pthread_t t ) { (void)t; return 0; }
static inline pthread_t pthread_self( void ) { return 1; }
static inline int pthread_equal( pthread_t a, pthread_t b ) { return a == b; }
static inline int pthread_attr_init( pthread_attr_t * a ) { (void)a; return 0; }
static inline int pthread_attr_destroy( pthread_attr_t * a ) { (void)a; return 0; }
static inline int pthread_attr_setdetachstate( pthread_attr_t * a, int s ) { (void)a; (void)s; return 0; }
static inline int pthread_attr_setstacksize( pthread_attr_t * a, size_t s ) { (void)a; (void)s; return 0; }

static inline int pthread_once( pthread_once_t * once, void ( *f )( void ) )
{
    if ( !*once )
    {
        *once = 1;
        f();
    }
    return 0;
}

/* thread-specific data: one thread, so each key is a global slot */
#define NDS_PTHREAD_KEYS 32
extern void * nds_pthread_values[NDS_PTHREAD_KEYS];
extern unsigned int nds_pthread_nextKey;

static inline int pthread_key_create( pthread_key_t * key, void ( *destructor )( void * ) )
{
    (void)destructor; /* the only thread never exits */
    if ( nds_pthread_nextKey >= NDS_PTHREAD_KEYS )
        return EAGAIN;
    *key = nds_pthread_nextKey++;
    nds_pthread_values[*key] = 0;
    return 0;
}

static inline int pthread_key_delete( pthread_key_t key ) { (void)key; return 0; }
static inline void * pthread_getspecific( pthread_key_t key ) { return key < NDS_PTHREAD_KEYS ? nds_pthread_values[key] : 0; }

static inline int pthread_setspecific( pthread_key_t key, const void * value )
{
    if ( key >= NDS_PTHREAD_KEYS )
        return EINVAL;
    nds_pthread_values[key] = (void *)value;
    return 0;
}

#ifdef __cplusplus
}
#endif
