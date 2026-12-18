// Nintendo DS(i): no clipboard. Replaces src/thirdparty/scrap/scrap.cpp
// (X11/Windows); init_scrap() fails, so uMenu's paste does nothing.
#include "scrap.h"

int init_scrap( void ) { return -1; }
int lost_scrap( void ) { return 1; }
void put_scrap( int, int, char * ) {}
void get_scrap( int, int * dstlen, char ** dst )
{
    *dstlen = 0;
    *dst = 0;
}
