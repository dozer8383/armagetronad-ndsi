/* Storage for the single-threaded pthread keys (compat/pthread.h). */
#include <pthread.h>

void * nds_pthread_values[NDS_PTHREAD_KEYS];
unsigned int nds_pthread_nextKey = 0;
