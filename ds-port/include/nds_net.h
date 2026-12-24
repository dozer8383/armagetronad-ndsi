/* Nintendo DS(i) port: Wi-Fi (nds_net.cpp). */
#ifndef NDS_NET_H
#define NDS_NET_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Starts DSWiFi (DSi mode when available) and connects in the background
 * to the access points saved in the console's settings. Tries again after
 * failures and when the connection is lost. */
void nds_NetInit( void );

/* Follows the connection; call once per frame. Logs state changes. */
void nds_NetPoll( void );

/* Connected with an IP address. */
bool nds_NetConnected( void );

/* Somebody is waiting for the connection: ends a long pause between attempts. */
void nds_NetHurry( void );

/* Short state for the status row ("wifi ok", "wifi ...", ...). */
char const * nds_NetTag( void );
// packets that arrived but were dropped because the receive queue was full
unsigned nds_NetPacketsLost( void );

#ifdef __cplusplus
}
#endif

#endif
