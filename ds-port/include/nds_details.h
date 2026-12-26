/* Nintendo DS(i) port: details of what is selected in a menu, on the upper half of the
 * bottom screen (nds_details.cpp). The server browser uses it. Asked for anew in each
 * frame; the swap ends the frame. */
#ifndef NDS_DETAILS_H
#define NDS_DETAILS_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    char const * text; /* UTF-8, with the game's colour codes and line breaks */
    int maxLines;      /* the rest is cut off, with "..." */
} nds_DetailsPart;

/* Shows the parts below each other, 51 characters per line, and the hint (one line,
 * dim) at the lower edge. The texts are copied. */
void nds_Details( nds_DetailsPart const * parts, int count, char const * hint );

/* Goes on showing the same. */
void nds_DetailsKeep( void );

/* Once per frame (SDL_GL_SwapWindow), after nds_HudEndFrame: draws what's new, clears
 * what wasn't asked for. */
void nds_DetailsEndFrame( void );

#ifdef __cplusplus
}
#endif

#endif
