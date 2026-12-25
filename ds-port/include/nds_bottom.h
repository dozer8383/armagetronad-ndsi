/* Nintendo DS(i) port: the bottom screen.
 *
 * Layout (256x192, one 8 bpp bitmap drawn in software):
 *   y   0 .. NDS_LOG_TOP-3   HUD (meters, scores; nds_hud.cpp) and the
 *                            status row
 *   y   NDS_LOG_TOP-2        separator line
 *   y   NDS_LOG_TOP .. 191   log: stdout/stderr in the game's small font
 *                            (5x9 cells, 51 x 10 characters); or touch
 *                            buttons and keyboard (nds_keyboard.cpp)
 */
#ifndef NDS_BOTTOM_H
#define NDS_BOTTOM_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    NDS_LOG_TOP = 102,
    NDS_FONT_WIDTH = 5,
    NDS_FONT_HEIGHT = 9,

    /* palette indices 0..15 are fixed, 16..255 are free for the HUD */
    NDS_COLOR_BACKGROUND = 0,
    NDS_COLOR_TEXT,
    NDS_COLOR_DIM,
    NDS_COLOR_RED,
    NDS_COLOR_GREEN,
    NDS_COLOR_YELLOW,
    NDS_COLOR_CYAN,
    NDS_COLOR_SEPARATOR,
    NDS_COLOR_FIRST_FREE = 16
};

/* Sets up the sub engine and redirects stdout/stderr into the log. */
void nds_BottomInit( void );

/* Drawing into the RAM copy; nds_BottomFlush() makes it visible. */
void nds_BottomFill( int x, int y, int w, int h, uint8_t color );
int  nds_BottomText( int x, int y, uint8_t color, char const * utf8 ); /* returns the end x */
int  nds_BottomTextWidth( char const * utf8 );
void nds_BottomSetColor( uint8_t index, uint16_t rgb15 );
void nds_BottomFlush( void );

/* Takes that many rows at the lower edge from the log (0: gives them back). */
void nds_BottomReserve( int rows );

/* The game won't swap frames any more: show what's written to the log right away. */
void nds_BottomNoMoreFrames( void );
/* Once per frame (the swap): flushes, and lets log output wait for it. */
void nds_BottomFrame( void );

/* Appends to the log (stdout/stderr end up here). */
void nds_LogWrite( char const * text, size_t len );

#ifdef __cplusplus
}
#endif

#endif
