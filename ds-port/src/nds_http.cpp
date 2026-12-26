/* Nintendo DS(i) port: a small HTTP client (see nds_http.h).
 *
 * HTTP/1.0, so that the answer comes in one piece and ends with the connection. The
 * whole answer is collected in memory: the caller writes to the SD card afterwards.
 */
#include "nds_http.h"
#include "nds_net.h"
#include "nds_port.h"

#include <nds.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

unsigned long long NDS_GetMicroseconds( void );

namespace
{

const unsigned CONNECT_SECONDS = 8;
const unsigned TOTAL_SECONDS = 20;    // with all redirects
const size_t MAX_SIZE = 512 * 1024;   // maps are a few KB, the biggest ones about 100
const int MAX_REDIRECTS = 4;

typedef unsigned long long Time;

// one frame; false: too late, or the Wi-Fi is gone
bool Wait( Time until, std::string & error )
{
    cothread_yield_irq( IRQ_VBLANK );
    nds_NetPoll();
    nds_Alive();
    if ( !nds_NetConnected() )
        error = "Wi-Fi connection lost";
    else if ( NDS_GetMicroseconds() > until )
        error = "no answer in time";
    else
        return true;
    return false;
}

struct Socket
{
    int s;
    Socket(): s( socket( AF_INET, SOCK_STREAM, 0 ) ) {}
    ~Socket() { if ( s >= 0 ) close( s ); }
};

bool Connect( int s, sockaddr_in const & to, Time until, std::string & error )
{
    int yes = 1;
    ioctl( s, FIONBIO, &yes );
    if ( connect( s, (sockaddr const *)&to, sizeof( to ) ) == 0 )
        return true;
    if ( errno != EINPROGRESS )
    {
        error = "can't connect";
        return false;
    }
    while ( Wait( until, error ) )
    {
        fd_set writable;
        FD_ZERO( &writable );
        FD_SET( s, &writable );
        timeval none = { 0, 0 };
        if ( select( s + 1, 0, &writable, 0, &none ) <= 0 )
            continue;
        int code = 0;
        socklen_t length = sizeof( code );
        if ( getsockopt( s, SOL_SOCKET, SO_ERROR, &code, &length ) == 0 && code == 0 )
            return true;
        error = "connection refused";
        return false;
    }
    return false;
}

// the value of a header line, "" if there is none; head starts with the status line
std::string Header( std::string const & head, char const * name )
{
    size_t const length = strlen( name );
    for ( size_t line = head.find( '\n' ); line != std::string::npos; line = head.find( '\n', line ) )
    {
        ++line;
        if ( strncasecmp( head.c_str() + line, name, length ) || head[line + length] != ':' )
            continue;
        size_t const start = head.find_first_not_of( " \t", line + length + 1 );
        size_t const end = head.find_first_of( "\r\n", line );
        return start < end ? head.substr( start, end - start ) : std::string();
    }
    return std::string();
}

// one request; the status, or -1. location: where a redirect leads
int Request( std::string const & url, Time until, std::string & body, std::string & location, std::string & error )
{
    body.clear();
    if ( strncasecmp( url.c_str(), "http://", 7 ) )
    {
        error = strncasecmp( url.c_str(), "https://", 8 ) ? "not a http address" : "https doesn't work on the DS";
        return -1;
    }
    size_t const slash = std::min( url.find( '/', 7 ), url.size() );
    std::string const server = url.substr( 7, slash - 7 );
    std::string const path = slash < url.size() ? url.substr( slash, url.find( '#', slash ) - slash ) : "/";
    size_t const colon = server.find( ':' );
    std::string const host = server.substr( 0, colon );
    int const port = colon == std::string::npos ? 80 : atoi( server.c_str() + colon + 1 );
    // (a line break in there would end the request line)
    if ( host.empty() || port <= 0 || port > 65535 || url.find_first_of( " \r\n\t" ) != std::string::npos )
    {
        error = "bad address";
        return -1;
    }

    addrinfo * found = 0;
    if ( nds_NetLookup( host.c_str(), &found ) || !found )
    {
        error = nds_NetConnected() ? "server name not found" : "no Wi-Fi connection";
        return -1;
    }
    sockaddr_in to;
    memcpy( &to, found->ai_addr, sizeof( to ) );
    freeaddrinfo( found );
    to.sin_port = htons( port );

    Socket const connection;
    int const s = connection.s;
    if ( s < 0 )
    {
        error = "no socket";
        return -1;
    }
    if ( !Connect( s, to, std::min( until, NDS_GetMicroseconds() + CONNECT_SECONDS * 1000000ull ), error ) )
        return -1;

    std::string const request = "GET " + path + " HTTP/1.0\r\nHost: " + server +
                                "\r\nUser-Agent: Armagetron Advanced\r\nConnection: close\r\n\r\n";
    for ( size_t sent = 0; sent < request.size(); )
    {
        int const n = send( s, request.data() + sent, request.size() - sent, 0 );
        if ( n > 0 )
            sent += n;
        else if ( n < 0 && errno != EWOULDBLOCK && errno != EAGAIN )
        {
            error = "connection lost";
            return -1;
        }
        else if ( !Wait( until, error ) )
            return -1;
    }

    std::string answer;
    while ( true )
    {
        char part[1460];
        int const n = recv( s, part, sizeof( part ), 0 );
        if ( n == 0 )
            break;
        if ( n > 0 )
        {
            if ( answer.size() + n > MAX_SIZE )
            {
                error = "file too big";
                return -1;
            }
            answer.append( part, n );
        }
        else if ( errno != EWOULDBLOCK && errno != EAGAIN )
        {
            error = "connection lost";
            return -1;
        }
        else if ( !Wait( until, error ) )
            return -1;
    }

    size_t const end = answer.find( "\r\n\r\n" );
    if ( end == std::string::npos || answer.compare( 0, 5, "HTTP/" ) || answer.find( ' ' ) > end )
    {
        error = "strange answer";
        return -1;
    }
    std::string const head = answer.substr( 0, end + 2 );
    int const status = atoi( head.c_str() + head.find( ' ' ) );
    location = Header( head, "Location" );
    std::string const length = Header( head, "Content-Length" );
    body = answer.substr( end + 4 );
    if ( !Header( head, "Transfer-Encoding" ).empty() )
    {
        error = "strange answer"; // (not allowed in an answer to HTTP/1.0)
        return -1;
    }
    if ( !length.empty() && body.size() < strtoul( length.c_str(), 0, 10 ) )
    {
        error = "connection lost";
        return -1;
    }
    return status;
}

} // namespace

int nds_HttpGet( char const * address, std::string & body, std::string & error )
{
    Time const start = NDS_GetMicroseconds();
    std::string url = address ? address : "";
    int status = -1;
    error.clear();
    for ( int redirects = 0; ; ++redirects )
    {
        std::string location;
        status = Request( url, start + TOTAL_SECONDS * 1000000ull, body, location, error );
        if ( status < 300 || status > 399 || location.empty() )
            break;
        // (the map repository sends us from missing files to a page that is there: 200)
        size_t const page = location.rfind( '/' ) + 1; // 0 without a slash
        if ( location.compare( page, std::string::npos, "404.html" ) == 0 )
        {
            status = 404;
            break;
        }
        if ( redirects == MAX_REDIRECTS )
        {
            error = "too many redirects";
            status = -1;
            break;
        }
        if ( location.find( "://" ) == std::string::npos )
        {
            size_t const root = std::min( url.find( '/', 7 ), url.size() );
            if ( location[0] == '/' )
                location = url.substr( 0, root ) + location;
            else
                location = ( root == url.size() ? url + "/" : url.substr( 0, url.rfind( '/' ) + 1 ) ) + location;
        }
        url = location;
    }
    if ( status != 200 )
    {
        body.clear();
        if ( error.empty() )
            error = status == 404 ? "not found" : "error " + std::to_string( status );
    }
    nds_NetNote( "http: %d %s, %u bytes, %u ms: %s", status, error.c_str(), unsigned( body.size() ),
                 unsigned( ( NDS_GetMicroseconds() - start ) / 1000 ), address ? address : "" );
    return status;
}
