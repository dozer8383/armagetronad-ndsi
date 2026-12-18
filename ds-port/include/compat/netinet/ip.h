/* DS: dswifi has no <netinet/ip.h>; the game only needs IP_TOS */
#pragma once
#include <netinet/in.h>
#ifndef IP_TOS
#define IP_TOS 1
#endif
