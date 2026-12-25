/* Nintendo DS(i) port: touch keyboard, and the Chat and Console buttons
 * (nds_keyboard.cpp). They take the place of the log on the bottom screen.
 * What is shown is said anew in each frame; the swap ends the frame. */
#ifndef NDS_KEYBOARD_H
#define NDS_KEYBOARD_H

#ifdef __cplusplus
extern "C" {
#endif

/* A text field is selected: shows the keyboard, with the text above the keys.
 * cursor: offset in bytes. */
void nds_KeyboardText( char const * utf8, int cursor );

/* A game is running without a menu: shows the buttons. Ignored while the keyboard is up. */
void nds_TouchButtons( int chat, int console );

/* Once per frame (SDL_GL_SwapWindow): draws what changed, hides what wasn't asked for. */
void nds_KeyboardEndFrame( void );

enum nds_TouchKey
{
    NDS_KEY_BACKSPACE, NDS_KEY_RETURN, NDS_KEY_ESCAPE, NDS_KEY_TAB, NDS_KEY_LEFT, NDS_KEY_RIGHT,
    NDS_KEY_CHAT, NDS_KEY_CONSOLE
};
enum nds_TouchEventType { NDS_TOUCH_NONE, NDS_TOUCH_TEXT, NDS_TOUCH_KEYDOWN, NDS_TOUCH_KEYUP };
typedef struct
{
    int type;          /* nds_TouchEventType */
    int key;           /* nds_TouchKey, for KEYDOWN and KEYUP */
    char const * text; /* UTF-8, for TEXT */
} nds_TouchEvent;

/* The stylus, each time it's read. Returns whether the touch belongs to the keyboard or
 * the buttons (then until the stylus is lifted); what it does is in the event. */
int nds_KeyboardStylus( int touching, int x, int y, nds_TouchEvent * event );

#ifdef __cplusplus
}
#endif

#endif
