/* Nintendo DS(i) port: HUD on the bottom screen (nds_hud.cpp).
 * The game's cockpit hands its values over each frame
 * (tron/cockpit/cCockpit.cpp); the swap ends the frame. */
#ifndef NDS_HUD_H
#define NDS_HUD_H

#ifdef __cplusplus
extern "C" {
#endif

/* Speed needle (0 .. maxSpeed), used rubber bar (0 .. maxRubber), brakes
 * reservoir bar (0 .. 1). */
void nds_HudMeters( float speed, float maxSpeed, float rubber, float maxRubber, float brakes );

/* Enemies/friends alive (top row) and the round's fastest player (row
 * under the speed dial; empty: nothing). */
void nds_HudInfo( int enemies, int friends, char const * fastest );

/* Called once per frame (SDL_GL_SwapWindow): clears what wasn't updated. */
void nds_HudEndFrame( void );

#ifdef __cplusplus
}
#endif

#endif
