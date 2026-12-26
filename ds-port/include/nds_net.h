/* Nintendo DS(i) port: Wi-Fi (nds_net.cpp). */
#ifndef NDS_NET_H
#define NDS_NET_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Starts DSWiFi a second later (DSi mode when available) and connects in the background
 * to the access points saved in the console's settings. Tries again after
 * failures and when the connection is lost. */
void nds_NetInit( void );

/* Follows the connection; call once per frame. Logs state changes. */
void nds_NetPoll( void );

/* Connected with an IP address. */
bool nds_NetConnected( void );

/* Somebody is waiting for the connection: ends a long pause between attempts. */
void nds_NetHurry( void );

/* Disconnects; nds_NetPoll connects again after a second. */
void nds_NetDisconnect( void );

/* getaddrinfo() for IPv4 with a time limit (6 s) that ends early when the connection is
 * lost. Asks the router's DNS server, after a second also public ones; the master servers
 * have a last known address for when nobody answers. If nothing at all arrives, the
 * connection is dead, whatever the Wi-Fi says: connects again. */
struct addrinfo;
int nds_NetLookup( char const * host, struct addrinfo ** result );

/* One line about what the network is doing, with the time and the state of the Wi-Fi:
 * for the log on the bottom screen, and with NDS_PROFILE_LOG also for online.txt in
 * the user directory, to find out where it stops on a console. */
void nds_NetNote( char const * format, ... ) __attribute__(( format( printf, 1, 2 ) ));
void nds_NetNotesToFile( bool on );

/* Short state for the status row ("wifi ok", "wifi ...", ...). */
char const * nds_NetTag( void );
// packets that arrived but were dropped because the receive queue was full
unsigned nds_NetPacketsLost( void );

#ifdef __cplusplus
}
#endif

#endif
