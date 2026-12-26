/* Nintendo DS(i) port: a small HTTP client, for maps (nds_http.cpp). */
#ifndef NDS_HTTP_H
#define NDS_HTTP_H

#include <string>

/* Fetches a http:// URL into body; follows redirects. Blocks, 20 s at most, but keeps the
 * Wi-Fi going. Returns the HTTP status, 200 if all is well, or -1; error says in a few
 * words what went wrong. No https. */
int nds_HttpGet( char const * url, std::string & body, std::string & error );

#endif
