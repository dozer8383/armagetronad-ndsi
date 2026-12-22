/* Nintendo DS(i) port: Wi-Fi bring-up (see nds_net.h).
 *
 * DSWiFi starts in DSi mode (WPA2 capable) and connects in the background
 * to the access points saved in the console's settings (System Settings >
 * Internet). Without saved access points, it looks for melonDS's emulated
 * open access point ("melonAP") so the port can be tested in the emulator.
 * Progress goes to the log; the status row shows a short tag.
 */
#include "nds_net.h"

#include <nds.h>
#include <dswifi9.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>

namespace
{

enum State
{
    STATE_OFF,
    STATE_SAVED,      // connecting to the saved access points
    STATE_SCANNING,   // looking for melonAP
    STATE_OPEN,       // connecting to melonAP
    STATE_CONNECTED,
    STATE_FAILED
};

State s_state = STATE_OFF;
int   s_lastStatus = -1;
int   s_retries = 0;
int   s_scanFrames = 0;
char  s_tag[24] = "wifi off";

const int  MAX_RETRIES = 1;        // failed attempts at the saved APs are retried once
const int  SCAN_FRAMES = 4 * 30;   // look for melonAP that many frames (~4 s)
char const EMULATOR_AP[] = "melonAP";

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
    s_scanFrames = 0;
    s_state = STATE_SCANNING;
    SetTag( "wifi ..." );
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
            s_state = STATE_OPEN;
            s_lastStatus = -1;
            return;
        }
    }
    if ( ++s_scanFrames >= SCAN_FRAMES )
    {
        printf( "\x1b[33mwifi: no access points saved in the console's settings\x1b[39m\n" );
        Wifi_IdleMode();
        s_state = STATE_FAILED;
        SetTag( "wifi: no AP" );
    }
}

void PollConnection()
{
    int status = Wifi_AssocStatus();
    if ( status == s_lastStatus )
        return;
    s_lastStatus = status;

    switch ( status )
    {
    case ASSOCSTATUS_SEARCHING:
    case ASSOCSTATUS_AUTHENTICATING:
    case ASSOCSTATUS_ASSOCIATING:
    case ASSOCSTATUS_ACQUIRINGDHCP:
        SetTag( "wifi ..." );
        printf( "\x1b[90mwifi: %s\x1b[39m\n", ASSOCSTATUS_STRINGS[status] );
        break;
    case ASSOCSTATUS_ASSOCIATED:
        s_state = STATE_CONNECTED;
        SetTag( "wifi ok" );
        PrintIP();
        break;
    case ASSOCSTATUS_CANNOTCONNECT:
        if ( s_state == STATE_SAVED && s_retries++ < MAX_RETRIES )
        {
            printf( "\x1b[33mwifi: can't connect, retrying\x1b[39m\n" );
            Wifi_AutoConnect();
            s_lastStatus = -1;
        }
        else
        {
            printf( "\x1b[31mwifi: can't connect to %s\x1b[39m\n",
                    s_state == STATE_SAVED ? "the saved access points" : EMULATOR_AP );
            s_state = STATE_FAILED;
            SetTag( "wifi failed" );
        }
        break;
    case ASSOCSTATUS_DISCONNECTED:
        if ( s_state == STATE_CONNECTED )
        {
            printf( "\x1b[31mwifi: disconnected\x1b[39m\n" );
            s_state = STATE_FAILED;
            SetTag( "wifi off" );
        }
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
        s_state = STATE_FAILED;
        SetTag( "wifi failed" );
        return;
    }
    int aps = Wifi_GetData( WIFIGETDATA_NUMWFCAPS, 0, NULL );
    printf( "wifi: %s mode, %d saved access point%s\n",
            isDSiMode() ? "DSi" : "DS", aps, aps == 1 ? "" : "s" );
    if ( aps > 0 )
    {
        Wifi_AutoConnect();
        s_state = STATE_SAVED;
        SetTag( "wifi ..." );
    }
    else
        StartScan();
}

void nds_NetPoll( void )
{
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
    default:
        break;
    }
}

bool nds_NetConnected( void )
{
    return s_state == STATE_CONNECTED && Wifi_AssocStatus() == ASSOCSTATUS_ASSOCIATED;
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
