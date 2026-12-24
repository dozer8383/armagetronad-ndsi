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

#include <nds.h>
#include <dswifi9.h>
#include <netinet/in.h>
#include <stdio.h>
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
            printf( "\x1b[31mwifi: connection lost\x1b[39m, reconnecting\n" );
            Pause( "wifi lost" );
        }
        return;
    }

    if ( status == ASSOCSTATUS_CANNOTCONNECT || NDS_GetMicroseconds() > s_until )
    {
        printf( "\x1b[33mwifi: %s\x1b[39m, trying again\n",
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
        SetTag( "wifi ok" );
        PrintIP();
        break;
    default:
        break;
    }
}

} // namespace

extern "C" {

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
