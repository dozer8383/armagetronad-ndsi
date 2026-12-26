/* Nintendo DS(i) port: Wi-Fi bring-up (see nds_net.h).
 *
 * DSWiFi starts in DSi mode (WPA2 capable) and connects in the background
 * to the access points saved in the console's settings (System Settings >
 * Internet). Without saved access points, it looks for melonDS's emulated
 * open access point ("melonAP") so the port can be tested in the emulator.
 * Progress goes to the log; the status row shows a short tag.
 *
 * Whatever goes wrong (no answer, wrong moment, link lost during a game), it
 * tries again after a pause, for as long as the game runs.
 */
#include "nds_net.h"
#include "nds_port.h"

#include <nds.h>
#include <dswifi9.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

// dswifi's shared state, for WifiData->curMode: Wifi_AssocStatus() goes on saying
// "associated" after the link is lost (2.0.2 and master of December 2026)
#include "common/wifi_shared.h"
extern "C" volatile Wifi_MainStruct * WifiData;
// our dswifi: received packets, multicast, broadcast, to us; of these ARP, DNS; address conflicts
extern "C" volatile u32 dswifi_rx_kinds[6];

unsigned long long NDS_GetMicroseconds( void );

namespace
{

enum State
{
    STATE_OFF,
    STATE_SAVED,      // connecting to the saved access points
    STATE_SCANNING,   // looking for melonAP
    STATE_OPEN,       // connecting to melonAP
    STATE_CONNECTED,
    STATE_PAUSE       // after a failure; tries again at s_until
};

State s_state = STATE_OFF;
int s_startIn = 0; // frames until Wi-Fi starts, 0: not asked to or done
int   s_lastStatus = -1;
int   s_failures = 0;               // since the last connection
unsigned long long s_until = 0;     // end of the pause, or of the time for this attempt
unsigned long long s_lastPoll = 0;
char  s_tag[24] = "wifi off";

const unsigned ATTEMPT_SECONDS = 20; // from the start of the search to the IP address
const unsigned SCAN_SECONDS = 4;     // look for melonAP that long
const unsigned LOOKUP_SECONDS = 6;       // for a host name
const unsigned LOOKUP_SECONDS_LATER = 3; // when others were answered
const unsigned MAX_PAUSE = 15;       // seconds between attempts: 1, 2, 4, 8, 15, 15, ...
char const EMULATOR_AP[] = "melonAP";

unsigned long long In( unsigned seconds )
{
    return NDS_GetMicroseconds() + seconds * 1000000ull;
}

void SetTag( char const * tag )
{
    snprintf( s_tag, sizeof( s_tag ), "%s", tag );
}

char const * IP( in_addr a )
{
    static char text[4][16];
    static int next = 0;
    next = ( next + 1 ) % 4;
    unsigned char const * b = (unsigned char const *)&a.s_addr;
    snprintf( text[next], sizeof( text[next] ), "%u.%u.%u.%u", b[0], b[1], b[2], b[3] );
    return text[next];
}

void StartScan()
{
    Wifi_ScanMode();
    s_until = In( SCAN_SECONDS );
    s_state = STATE_SCANNING;
}

int SavedAPs()
{
    return Wifi_GetData( WIFIGETDATA_NUMWFCAPS, 0, NULL );
}

bool s_notesToFile = false;
bool s_lookupsWork = false;   // host names: somebody answered since the last connection
int  s_lookupsUnanswered = 0; // in a row
bool s_deadBefore = false;    // already reconnected because nothing at all arrived
unsigned long long s_noLookupsUntil = 0; // the link works, but nobody answers lookups

void Connect()
{
    s_lastStatus = -1;
    SetTag( "wifi ..." );
    if ( SavedAPs() > 0 )
    {
        Wifi_AutoConnect();
        s_until = In( ATTEMPT_SECONDS );
        s_state = STATE_SAVED;
    }
    else
        StartScan();
}

// Gives up this attempt. The pause is also needed by dswifi: the ARM7 only leaves
// its error state when it sees that nobody asks for a connection any more.
void Pause( char const * tag )
{
    Wifi_DisconnectAP();
    unsigned seconds = s_failures < 4 ? 1u << s_failures : MAX_PAUSE;
    ++s_failures;
    s_until = In( seconds );
    s_state = STATE_PAUSE;
    SetTag( tag );
}

// during the scan: connect once melonAP shows up
void PollScan()
{
    int n = Wifi_GetNumAP();
    for ( int i = 0; i < n; ++i )
    {
        Wifi_AccessPoint ap;
        if ( Wifi_GetAPData( i, &ap ) != WIFI_RETURN_OK )
            continue;
        if ( ap.ssid_len == sizeof( EMULATOR_AP ) - 1 &&
             !memcmp( ap.ssid, EMULATOR_AP, ap.ssid_len ) &&
             ap.security_type == AP_SECURITY_OPEN )
        {
            printf( "wifi: no saved access points; using the emulator's %s\n", EMULATOR_AP );
            Wifi_ConnectOpenAP( &ap );
            s_until = In( ATTEMPT_SECONDS );
            s_state = STATE_OPEN;
            s_lastStatus = -1;
            return;
        }
    }
    if ( NDS_GetMicroseconds() > s_until )
    {
        if ( s_failures == 0 )
            printf( "\x1b[33mwifi: no access points saved in the console's settings\x1b[39m\n" );
        Pause( "wifi: no AP" );
    }
}

void PollConnection()
{
    int status = Wifi_AssocStatus(); // (also what makes dswifi go on to the next step)

    if ( s_state == STATE_CONNECTED )
    {
        if ( WifiData->curMode != WIFIMODE_CONNECTED )
        {
            nds_NetNote( "wifi: connection lost, reconnecting" );
            Pause( "wifi lost" );
        }
        return;
    }

    if ( status == ASSOCSTATUS_CANNOTCONNECT || NDS_GetMicroseconds() > s_until )
    {
        nds_NetNote( "wifi: %s, trying again",
                status == ASSOCSTATUS_CANNOTCONNECT ? "can't connect" :
                status == ASSOCSTATUS_SEARCHING     ? "access point not found" :
                status == ASSOCSTATUS_ACQUIRINGDHCP ? "no IP address (DHCP)" : "no answer" );
        Pause( "wifi failed" );
        return;
    }

    if ( status == s_lastStatus )
        return;
    s_lastStatus = status;

    switch ( status )
    {
    case ASSOCSTATUS_SEARCHING:
    case ASSOCSTATUS_AUTHENTICATING:
    case ASSOCSTATUS_ASSOCIATING:
    case ASSOCSTATUS_ACQUIRINGDHCP:
        printf( "\x1b[90mwifi: %s\x1b[39m\n", ASSOCSTATUS_STRINGS[status] );
        break;
    case ASSOCSTATUS_ASSOCIATED:
        s_state = STATE_CONNECTED;
        s_failures = 0;
        s_lookupsWork = false;
        s_lookupsUnanswered = 0;
        s_noLookupsUntil = 0;
        SetTag( "wifi ok" );
        {
            in_addr gateway, mask, dns1, dns2;
            in_addr const ip = Wifi_GetIPInfo( &gateway, &mask, &dns1, &dns2 );
            nds_NetNote( "wifi: connected, IP %s router %s DNS %s %s", IP( ip ), IP( gateway ), IP( dns1 ),
                         dns2.s_addr == INADDR_NONE || !dns2.s_addr ? "" : IP( dns2 ) );
        }
        break;
    default:
        break;
    }
}

// ---- host names ----

// The server list has dozens of entries, but only about 15 different names.
struct CachedName
{
    char host[64];
    in_addr address;
    bool found;
    unsigned long long until;
};
CachedName s_names[32];
int s_nextName = 0;

void Remember( char const * host, in_addr const * address )
{
    if ( strlen( host ) >= sizeof( CachedName::host ) )
        return;
    CachedName & n = s_names[s_nextName];
    s_nextName = ( s_nextName + 1 ) % ( sizeof( s_names ) / sizeof( s_names[0] ) );
    strcpy( n.host, host );
    n.found = address != 0;
    if ( address )
        n.address = *address;
    n.until = In( address ? 600 : 120 );
}

// DNS, done here and not by lwIP's getaddrinfo(): that one only knows the server the
// router names, and says nothing about what goes wrong. The router's answer counts if it
// comes within a second; then public servers are asked, too.
const int MAX_DNS = 5;

int DnsServers( in_addr * servers )
{
    in_addr gateway, mask, all[MAX_DNS];
    Wifi_GetIPInfo( &gateway, &mask, &all[0], &all[1] );
    all[2] = gateway;
    all[3].s_addr = inet_addr( "1.1.1.1" );
    all[4].s_addr = inet_addr( "8.8.8.8" );
    int n = 0;
    for ( in_addr const & a : all )
    {
        bool known = !a.s_addr || a.s_addr == INADDR_NONE;
        for ( int i = 0; i < n; ++i )
            known = known || servers[i].s_addr == a.s_addr;
        if ( !known )
            servers[n++] = a;
    }
    return n;
}

int MakeQuery( u8 * p, char const * host, u16 id ) // p: strlen( host ) + 18 bytes
{
    u8 const head[12] = { u8( id >> 8 ), u8( id ), 1, 0, 0, 1 }; // recursion, one question
    memcpy( p, head, 12 );
    int n = 12;
    while ( *host )
    {
        int const length = strcspn( host, "." );
        if ( length == 0 || length > 63 )
            return 0;
        p[n++] = length;
        memcpy( p + n, host, length );
        n += length;
        host += length;
        if ( *host == '.' )
            ++host;
    }
    u8 const tail[5] = { 0, 0, 1, 0, 1 }; // type A, internet
    memcpy( p + n, tail, 5 );
    return n + 5;
}

// 1: address found, 0: there is none, -1: not an answer to the question, or the server failed
int ReadReply( u8 const * p, int size, u8 const * query, int querySize, in_addr & address )
{
    if ( size < querySize || memcmp( p, query, 2 ) || !( p[2] & 0x80 ) || p[4] || p[5] != 1 ||
         strncasecmp( (char const *)p + 12, (char const *)query + 12, querySize - 12 - 5 ) )
        return -1;
    int const code = p[3] & 15;
    if ( code == 3 )
        return 0;
    if ( code )
        return -1;
    int n = querySize;
    for ( int answers = p[6] << 8 | p[7]; answers > 0; --answers )
    {
        while ( n < size && p[n] && p[n] < 0xc0 )
            n += p[n] + 1;
        if ( n >= size )
            return -1;
        n += p[n] ? 2 : 1;
        if ( n + 10 > size )
            return -1;
        int const type = p[n] << 8 | p[n + 1], length = p[n + 8] << 8 | p[n + 9];
        n += 10;
        if ( n + length > size )
            return -1;
        if ( type == 1 && length == 4 )
        {
            memcpy( &address.s_addr, p + n, 4 );
            return 1;
        }
        n += length;
    }
    return 0;
}

// The same as ReadReply; the server that answered
int Ask( char const * host, unsigned seconds, in_addr & address, in_addr & by )
{
    int const s = socket( AF_INET, SOCK_DGRAM, 0 );
    if ( s < 0 )
        return -1;
    int yes = 1;
    ioctl( s, FIONBIO, &yes );

    in_addr servers[MAX_DNS];
    int const count = DnsServers( servers );
    static u16 id = u16( NDS_GetMicroseconds() );
    id = id * 25173 + 13849;
    u8 query[160];
    int const querySize = MakeQuery( query, host, id );
    unsigned long long const start = NDS_GetMicroseconds();
    static unsigned const times[] = { 0, 1, 2, 4, 1000 }; // seconds
    int sent = 0, ret = -1;
    while ( ret < 0 && querySize && nds_NetConnected() && NDS_GetMicroseconds() < start + seconds * 1000000ull )
    {
        if ( NDS_GetMicroseconds() >= start + times[sent] * 1000000ull )
        {
            for ( int i = 0; i < ( sent ? count : 1 ); ++i )
            {
                sockaddr_in to;
                memset( &to, 0, sizeof( to ) );
                to.sin_family = AF_INET;
                to.sin_port = htons( 53 );
                to.sin_addr = servers[i];
                sendto( s, query, querySize, 0, (sockaddr *)&to, sizeof( to ) );
            }
            ++sent;
        }
        cothread_yield_irq( IRQ_VBLANK );
        nds_NetPoll();

        u8 reply[512];
        sockaddr_in from;
        socklen_t length = sizeof( from );
        int size;
        while ( ret < 0 && ( size = recvfrom( s, reply, sizeof( reply ), 0, (sockaddr *)&from, &length ) ) > 0 )
        {
            for ( int i = 0; i < count; ++i )
                if ( from.sin_port == htons( 53 ) && from.sin_addr.s_addr == servers[i].s_addr )
                    ret = ReadReply( reply, size, query, querySize, address );
            by = from.sin_addr;
            if ( ret < 0 )
                nds_NetNote( "DNS %s refuses, code %d", IP( by ), size > 3 ? reply[3] & 15 : -1 );
            length = sizeof( from );
        }
    }
    close( s );
    return ret;
}

// The master servers' addresses of 2026-12-24, for when nobody answers name lookups.
char const * KnownAddress( char const * host )
{
    static char const * const known[][2] = {
        { "master1.armagetronad.org", "168.235.65.134" }, { "master2.armagetronad.org", "51.38.83.217" },
        { "master3.armagetronad.net", "139.162.192.121" }, { "master4.armagetronad.net", "95.111.241.79" } };
    for ( auto const & k : known )
        if ( !strcmp( host, k[0] ) )
            return k[1];
    return 0;
}

} // namespace

extern "C" {

void nds_NetNote( char const * format, ... )
{
    char text[200];
    va_list args;
    va_start( args, format );
    vsnprintf( text, sizeof( text ), format, args );
    va_end( args );
    unsigned ms = unsigned( NDS_GetMicroseconds() / 1000 );
    printf( "%s\n", text );
    if ( !s_notesToFile )
        return;
    char path[64];
    snprintf( path, sizeof( path ), "%s/online.txt", nds_UserDir() );
    // (closed each time: the next line may never come)
    if ( FILE * f = fopen( path, "a" ) )
    {
        volatile u32 const * k = dswifi_rx_kinds;
        fprintf( f, "%u.%03u wifi %d/%d sent %u, got %lu (arp %lu dns %lu) broad %lu multi %lu lost %u conflict %lu | %s\n",
                 ms / 1000, ms % 1000, WifiData ? WifiData->curMode : -1, int( s_state ),
                 WifiData ? unsigned( WifiData->stats[WSTAT_TXQUEUEDPACKETS] ) : 0, k[2], k[3], k[4], k[1], k[0],
                 WifiData ? unsigned( WifiData->stats[WSTAT_RXQUEUEDLOST] ) : 0, k[5], text );
        fclose( f );
    }
}

void nds_NetNotesToFile( bool on )
{
    bool const start = on && !s_notesToFile;
    s_notesToFile = on;
    if ( start )
        nds_NetNote( "%s", nds_Build ); // which ROM the lines below are from
}

int nds_NetLookup( char const * host, addrinfo ** result )
{
    *result = 0;
    addrinfo hints;
    memset( &hints, 0, sizeof( hints ) );
    hints.ai_family = AF_INET;
    in_addr dummy;
    if ( inet_aton( host, &dummy ) )
        return getaddrinfo( host, NULL, &hints, result ); // just a number

    unsigned long long const start = NDS_GetMicroseconds();
    for ( CachedName const & n : s_names )
        if ( n.until > start && !strcmp( n.host, host ) )
            return n.found ? getaddrinfo( inet_ntoa( n.address ), NULL, &hints, result ) : EAI_FAIL;

    if ( !nds_NetConnected() || strlen( host ) > 128 )
        return EAI_FAIL;
    char const * const known = KnownAddress( host );
    if ( start < s_noLookupsUntil )
        return known ? getaddrinfo( known, NULL, &hints, result ) : EAI_FAIL;
    nds_NetNote( "looking up %s", host );
    u32 const gotBefore = dswifi_rx_kinds[2];
    in_addr address, by;
    int const ret = Ask( host, s_lookupsWork ? LOOKUP_SECONDS_LATER : LOOKUP_SECONDS, address, by );
    unsigned const ms = unsigned( ( NDS_GetMicroseconds() - start ) / 1000 );
    if ( ret < 0 )
    {
        if ( !nds_NetConnected() )
        {
            nds_NetNote( "connection lost while looking up %s", host );
            return EAI_FAIL;
        }
        nds_NetNote( "no answer for %s after %u ms", host, ms );
        // It can be the name: there are servers with outdated ones in the list. Or the
        // connection, if it never answered or doesn't twice in a row, and nothing at all
        // arrived. If a new connection didn't help either, or other things arrive, it's
        // only the lookups: do without them for a while.
        if ( s_lookupsWork && ++s_lookupsUnanswered < 2 )
            Remember( host, 0 );
        else if ( dswifi_rx_kinds[2] == gotBefore && !s_deadBefore )
        {
            nds_NetNote( "wifi: connection seems dead, reconnecting" );
            s_deadBefore = true;
            Pause( "wifi lost" );
            return EAI_FAIL;
        }
        else
            s_noLookupsUntil = In( 120 );
        if ( known )
        {
            nds_NetNote( "trying its last known address, %s", known );
            return getaddrinfo( known, NULL, &hints, result );
        }
        return EAI_FAIL;
    }
    s_lookupsWork = true;
    s_lookupsUnanswered = 0;
    s_deadBefore = false;
    Remember( host, ret ? &address : 0 );
    nds_NetNote( "%s: %s after %u ms, DNS %s", host, ret ? IP( address ) : "not found", ms, IP( by ) );
    return ret ? getaddrinfo( IP( address ), NULL, &hints, result ) : EAI_FAIL;
}

extern bool nds_noWifi; // nds_main.cpp

// Not at once, and not before the main menu: while Wi-Fi started, the console hung in
// the middle of reading a file (cd69383). The ARM7 does both, and its Wi-Fi driver has
// loops without a time limit. So first everything is loaded, then Wi-Fi starts.
void nds_NetInit( void )
{
    if ( !nds_noWifi )
        s_startIn = 60;
}

static void Start()
{
    if ( !Wifi_InitDefault( INIT_ONLY | WIFI_ATTEMPT_DSI_MODE ) )
    {
        printf( "\x1b[31mwifi: init failed\x1b[39m\n" );
        SetTag( "wifi failed" );
        return;
    }
    int aps = SavedAPs();
    printf( "wifi: %s mode, %d saved access point%s\n",
            isDSiMode() ? "DSi" : "DS", aps, aps == 1 ? "" : "s" );
    s_lastPoll = NDS_GetMicroseconds();
    Connect();
}

void nds_NetPoll( void )
{
    if ( s_startIn && !--s_startIn )
        Start();

    // loading can stop the game for seconds: that doesn't count as waiting
    unsigned long long now = NDS_GetMicroseconds();
    if ( now - s_lastPoll > 500000 )
        s_until += now - s_lastPoll;
    s_lastPoll = now;

    switch ( s_state )
    {
    case STATE_SCANNING:
        PollScan();
        break;
    case STATE_SAVED:
    case STATE_OPEN:
    case STATE_CONNECTED:
        PollConnection();
        break;
    case STATE_PAUSE:
        if ( now > s_until )
            Connect();
        break;
    default:
        break;
    }
}

bool nds_NetConnected( void )
{
    return s_state == STATE_CONNECTED && WifiData->curMode == WIFIMODE_CONNECTED;
}

void nds_NetHurry( void )
{
    // (not below a second: see Pause)
    s_failures = 0;
    if ( s_state == STATE_PAUSE && s_until > In( 1 ) )
        s_until = In( 1 );
}

void nds_NetDisconnect( void )
{
    if ( s_state == STATE_OFF )
        return;
    s_failures = 0;
    Pause( "wifi off" );
}

char const * nds_NetTag( void )
{
    return s_tag;
}

unsigned nds_NetPacketsLost( void )
{
    return s_state == STATE_CONNECTED ? Wifi_GetStats( WSTAT_RXQUEUEDLOST ) : 0;
}

} // extern "C"
