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

// dswifi's shared state, for WifiData->curMode: Wifi_AssocStatus() goes on saying
// "associated" after the link is lost (2.0.2 and master of December 2026)
#include "common/wifi_shared.h"
extern "C" volatile Wifi_MainStruct * WifiData;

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
int   s_lastStatus = -1;
int   s_failures = 0;               // since the last connection
unsigned long long s_until = 0;     // end of the pause, or of the time for this attempt
unsigned long long s_lastPoll = 0;
char  s_tag[24] = "wifi off";

const unsigned ATTEMPT_SECONDS = 20; // from the start of the search to the IP address
const unsigned SCAN_SECONDS = 4;     // look for melonAP that long
const unsigned LOOKUP_SECONDS = 8;       // for a host name
const unsigned LOOKUP_SECONDS_LATER = 3; // when others were answered (lwIP asks again after 1 and 2 s)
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

void PrintIP()
{
    struct in_addr gateway, mask, dns1, dns2;
    struct in_addr ip = Wifi_GetIPInfo( &gateway, &mask, &dns1, &dns2 );
    unsigned char const * b = (unsigned char const *)&ip.s_addr;
    unsigned char const * d = (unsigned char const *)&dns1.s_addr;
    printf( "\x1b[32mwifi: connected\x1b[39m, IP %u.%u.%u.%u, DNS %u.%u.%u.%u\n",
            b[0], b[1], b[2], b[3], d[0], d[1], d[2], d[3] );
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
        SetTag( "wifi ok" );
        PrintIP();
        nds_NetNote( "wifi: connected" );
        break;
    default:
        break;
    }
}

// ---- host names ----

struct Lookup
{
    char host[128];
    addrinfo * result;
    int error;
    volatile bool done, abandoned; // changed with interrupts off
};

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

void Remember( char const * host, addrinfo const * result )
{
    if ( strlen( host ) >= sizeof( CachedName::host ) )
        return;
    CachedName & n = s_names[s_nextName];
    s_nextName = ( s_nextName + 1 ) % ( sizeof( s_names ) / sizeof( s_names[0] ) );
    strcpy( n.host, host );
    n.found = result != 0;
    if ( result )
        n.address = reinterpret_cast< sockaddr_in const * >( result->ai_addr )->sin_addr;
    n.until = In( result ? 600 : 120 );
}

int LookupThread( void * arg )
{
    Lookup * l = static_cast< Lookup * >( arg );
    addrinfo hints;
    memset( &hints, 0, sizeof( hints ) );
    hints.ai_family = AF_INET;
    l->error = getaddrinfo( l->host, NULL, &hints, &l->result );

    int old = enterCriticalSection();
    bool abandoned = l->abandoned;
    l->done = true;
    leaveCriticalSection( old );
    if ( abandoned )
    {
        // nobody waits any more
        if ( !l->error && l->result )
            freeaddrinfo( l->result );
        free( l );
    }
    return 0;
}

} // namespace

extern "C" {


void nds_NetNote( char const * format, ... )
{
    char text[160];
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
        fprintf( f, "%u.%03u wifi %d/%d received %u sent %u | %s\n", ms / 1000, ms % 1000,
                 WifiData ? WifiData->curMode : -1, int( s_state ),
                 // (dswifi 2.0.2 counts what it receives in DSi mode as sent)
                 WifiData ? unsigned( WifiData->stats[WSTAT_TXPACKETS] ) : 0,
                 WifiData ? unsigned( WifiData->stats[WSTAT_TXQUEUEDPACKETS] ) : 0, text );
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

    if ( !nds_NetConnected() || strlen( host ) >= sizeof( Lookup::host ) )
        return EAI_FAIL;
    Lookup * l = static_cast< Lookup * >( calloc( 1, sizeof( Lookup ) ) );
    if ( !l )
        return EAI_FAIL;
    strcpy( l->host, host );
    nds_NetNote( "looking up %s", host );
    unsigned long long const end = In( s_lookupsWork ? LOOKUP_SECONDS_LATER : LOOKUP_SECONDS );
    unsigned const received = WifiData->stats[WSTAT_TXPACKETS]; // (see nds_NetNote)
    if ( cothread_create( LookupThread, l, 8 * 1024, COTHREAD_DETACHED ) == -1 )
    {
        free( l );
        return EAI_FAIL;
    }
    while ( !l->done && NDS_GetMicroseconds() < end && nds_NetConnected() )
    {
        cothread_yield_irq( IRQ_VBLANK );
        nds_NetPoll();
    }

    int old = enterCriticalSection();
    bool const done = l->done;
    l->abandoned = !done;
    leaveCriticalSection( old );
    unsigned const ms = unsigned( ( NDS_GetMicroseconds() - start ) / 1000 );
    if ( !done )
    {
        if ( !nds_NetConnected() )
        {
            nds_NetNote( "connection lost while looking up %s", host );
            return EAI_FAIL;
        }
        nds_NetNote( "no answer for %s after %u ms", host, ms );
        // It can also be the name: there are servers with outdated ones in the list. The
        // connection is to blame if it never worked and nothing at all arrived, or if it
        // happens twice in a row.
        ++s_lookupsUnanswered;
        if ( s_lookupsUnanswered < 2 && ( s_lookupsWork || WifiData->stats[WSTAT_TXPACKETS] != received ) )
            Remember( host, 0 );
        else
        {
            nds_NetNote( "wifi: connection seems dead, reconnecting" );
            Pause( "wifi lost" );
        }
        return EAI_FAIL;
    }
    int const error = l->error;
    *result = l->result;
    free( l );
    s_lookupsWork = true;
    s_lookupsUnanswered = 0;
    Remember( host, error ? 0 : *result );
    nds_NetNote( "%s: %s after %u ms", host, error ? "not found" : "found", ms );
    return error;
}

void nds_NetInit( void )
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

char const * nds_NetTag( void )
{
    return s_tag;
}

unsigned nds_NetPacketsLost( void )
{
    return s_state == STATE_CONNECTED ? Wifi_GetStats( WSTAT_RXQUEUEDLOST ) : 0;
}

} // extern "C"
