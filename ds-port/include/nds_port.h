/* Nintendo DS(i) port: startup hooks called from the game. */
#ifndef NDS_PORT_H
#define NDS_PORT_H

#ifdef __cplusplus
extern "C" {
#endif

/* First thing in main(): debug console on the bottom screen, exception
 * handler, file systems (NitroFS for the game data, SD for user files).
 * Prints a short status report. */
void nds_Startup( void );

/* Directory for user data and configuration: sd:/data/armagetronad on the
 * DSi (its SD slot), fat:/data/armagetronad on a DS (DLDI flash card). Also
 * declared in aa_config.h, where it backs USER_DATA_DIR. */
const char * nds_UserDir( void );

/* The user name from the console's settings, UTF-8 ("" if not set). */
const char * nds_UserName( void );

/* CPU exception handler (nds_crash.cpp); prints a report and halts. */
void nds_InstallCrashHandler( void );

/* "armagetronad build COMMIT", with "-dirty" if there were uncommitted changes */
extern char const nds_Build[];

/* Watches the main thread: when no frame has been drawn for 20 seconds, says on the
 * bottom screen (and in online.txt) where in the program it is. */
void nds_StartWatchdog( void );
void nds_Alive( void ); /* a frame has been drawn */

/* The lid was closed: called from st_DoToDo. Has to call nds_LidWait. */
extern void ( *nds_lidClosed )( void );
/* Looks at the lid. The swap calls it; loops without frames have to. */
void nds_LidPoll( void );
/* Waits until the lid is open again, with everything off and the clock standing still. */
void nds_LidWait( void );

/* Leaves the program: back to the loader, or resets the console if there is none to
 * return to. Doesn't run destructors or atexit functions. Doesn't return. */
void nds_Exit( void ) __attribute__(( noreturn ));

/* Selects the log console (used by the crash report). */
void nds_ShowLog( void );

/* Overwrites the status row (bottom of the progress pane). */
void nds_Status( const char * text );

/* Prints a progress line with the time since startup and the free heap.
 * Walks the heap, 10-20 ms during a game: only for startup. */
void nds_Checkpoint( char const * what );

/* Free heap in bytes (walks the heap: not every frame). */
unsigned nds_FreeHeap( void );

#ifdef __cplusplus
}
#endif

#endif
