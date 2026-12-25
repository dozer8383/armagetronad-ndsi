/* Nintendo DS(i) port: touch keyboard and touch buttons (see nds_keyboard.h). */
#include "nds_keyboard.h"
#include "nds_bottom.h"

#include <nds.h>
#include <string.h>

namespace
{

enum { PAL_KEY = 32, PAL_SPECIAL, PAL_PRESSED, PAL_ACTIVE };

const int SW = 256, SH = 192;

// ---- layout: 11 columns, 5 rows below a line with the text

const int COLS = 11, CHAR_ROWS = 4;
const int KEY_X = 1, KEY_W = 23, KEY_H = 15, KEY_Y = 115;
const int TEXT_Y = NDS_LOG_TOP + 1, TEXT_COLS = 50;

#define BKSP  "\1"
#define ENTER "\2"
#define SHIFT "\3"

enum { LAYER_LOWER, LAYER_UPPER, LAYER_SYMBOLS, LAYER_SYMBOLS_UPPER, LAYERS };
char const * const CHARS[LAYERS][CHAR_ROWS][COLS] = {
    { { "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", BKSP },
      { "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "'" },
      { "a", "s", "d", "f", "g", "h", "j", "k", "l", "?", ENTER },
      { SHIFT, "z", "x", "c", "v", "b", "n", "m", ",", ".", "/" } },
    { { "!", "@", "#", "$", "%", "^", "&", "*", "(", ")", BKSP },
      { "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\"" },
      { "A", "S", "D", "F", "G", "H", "J", "K", "L", "!", ENTER },
      { SHIFT, "Z", "X", "C", "V", "B", "N", "M", ";", ":", "_" } },
    { { "-", "_", "+", "=", "*", "&", "%", "$", "#", "@", BKSP },
      { "(", ")", "[", "]", "{", "}", "<", ">", "|", "\\", "~" },
      { "!", "\"", "^", "`", ";", ":", "¡", "¿", "°", "§", ENTER },
      { SHIFT, "ä", "ö", "ü", "ß", "é", "è", "ñ", "ç", "å", "ø" } },
    { { "-", "_", "+", "=", "*", "&", "%", "$", "#", "@", BKSP },
      { "(", ")", "[", "]", "{", "}", "<", ">", "|", "\\", "~" },
      { "!", "\"", "^", "`", ";", ":", "¡", "¿", "°", "§", ENTER },
      { SHIFT, "Ä", "Ö", "Ü", "ß", "É", "È", "Ñ", "Ç", "Å", "Ø" } } };

// the last row
enum { WIDE_SYMBOLS, WIDE_SPACE, WIDE_TAB, WIDE_LEFT, WIDE_RIGHT, WIDE_CANCEL, WIDE_COUNT };
struct { int cols; char const * label; } const WIDE[WIDE_COUNT] = {
    { 2, "Sym" }, { 4, "Space" }, { 1, "Tab" }, { 1, "<-" }, { 1, "->" }, { 2, "Cancel" } };

// ---- the buttons, along the lower edge

const int BUTTONS_H = 18, BUTTON_W = 58;
struct { int x; char const * label; int key; } const BUTTONS[] = {
    { 136, "Chat", NDS_KEY_CHAT }, { 197, "Console", NDS_KEY_CONSOLE } };

// ---- state

enum { SHOW_NOTHING, SHOW_BUTTONS, SHOW_KEYBOARD };
int  s_shown = SHOW_NOTHING;
int  s_shownButtons = 0, s_buttons = 0; // bits
bool s_textGiven = false;               // in this frame

char s_text[1100];
int  s_cursor = -1;
bool s_textChanged = false;

enum { SHIFT_OFF, SHIFT_ONCE, SHIFT_LOCK } s_shift = SHIFT_OFF;
bool s_symbols = false;
int  s_shownLayer = -1, s_shownShift = -1;

struct Key { int row, col; };
const Key NO_KEY = { -1, -1 };
Key  s_pressed = NO_KEY, s_shownPressed = NO_KEY; // (row CHAR_ROWS: col is the wide key or button)
int  s_heldKey = -1;                              // KEYDOWN sent, KEYUP still to come

bool operator==( Key const & a, Key const & b ) { return a.row == b.row && a.col == b.col; }

int Layer()
{
    // L and R do nothing else in a text field
    bool const upper = s_shift != SHIFT_OFF || ( keysHeld() & ( KEY_L | KEY_R ) );
    return ( s_symbols ? LAYER_SYMBOLS : LAYER_LOWER ) + ( upper ? 1 : 0 );
}

void Box( int x, int y, int w, int h, uint8_t color, char const * label )
{
    nds_BottomFill( x, y, w, h, color );
    nds_BottomText( x + ( w - nds_BottomTextWidth( label ) + 1 ) / 2, y + ( h - NDS_FONT_HEIGHT ) / 2,
                    NDS_COLOR_TEXT, label );
}

void DrawKey( Key const & k )
{
    int x = KEY_X + k.col * KEY_W, w = KEY_W;
    uint8_t color = PAL_KEY;
    char const * label;
    if ( k.row < CHAR_ROWS )
    {
        label = CHARS[Layer()][k.row][k.col];
        if ( *label < 4 && *label > 0 )
        {
            color = *label == *SHIFT && s_shift != SHIFT_OFF ? PAL_ACTIVE : PAL_SPECIAL;
            label = *label == *BKSP ? "Del" : *label == *ENTER ? "OK" : s_shift == SHIFT_LOCK ? "LOCK" : "Shft";
        }
    }
    else
    {
        int col = 0;
        for ( int i = 0; i < k.col; ++i )
            col += WIDE[i].cols;
        x = KEY_X + col * KEY_W;
        w = WIDE[k.col].cols * KEY_W;
        color = k.col == WIDE_SPACE ? PAL_KEY : PAL_SPECIAL;
        label = k.col == WIDE_SYMBOLS && s_symbols ? "Abc" : WIDE[k.col].label;
    }
    Box( x, KEY_Y + k.row * KEY_H, w - 1, KEY_H - 1, k == s_pressed ? PAL_PRESSED : color, label );
}

void DrawKeys()
{
    for ( int row = 0; row <= CHAR_ROWS; ++row )
        for ( int col = 0; col < ( row < CHAR_ROWS ? COLS : WIDE_COUNT ); ++col )
            DrawKey( { row, col } );
}

bool Continues( char c ) { return ( c & 0xc0 ) == 0x80; } // UTF-8

void DrawText()
{
    // the part around the cursor
    int before = 0; // characters
    for ( int i = 0; i < s_cursor; ++i )
        before += !Continues( s_text[i] );
    char const * from = s_text;
    for ( ; before > TEXT_COLS - 1; --before )
        do
            ++from;
        while ( Continues( *from ) );
    char part[TEXT_COLS * 4 + 1];
    int n = 0, chars = 0;
    for ( char const * c = from; *c; ++c )
    {
        chars += !Continues( *c );
        if ( chars > TEXT_COLS )
            break;
        part[n++] = *c;
    }
    part[n] = 0;
    nds_BottomFill( 0, NDS_LOG_TOP, SW, KEY_Y - NDS_LOG_TOP, NDS_COLOR_BACKGROUND );
    nds_BottomText( 3, TEXT_Y, NDS_COLOR_TEXT, part );
    nds_BottomFill( 2 + before * NDS_FONT_WIDTH, TEXT_Y, 1, NDS_FONT_HEIGHT, NDS_COLOR_YELLOW );
}

void DrawButtons()
{
    for ( int i = 0; i < 2; ++i )
        if ( s_shownButtons & ( 1 << i ) )
            Box( BUTTONS[i].x, SH - BUTTONS_H + 2, BUTTON_W, BUTTONS_H - 3,
                 s_pressed == Key{ CHAR_ROWS, i } ? PAL_PRESSED : PAL_SPECIAL, BUTTONS[i].label );
}

Key KeyAt( int x, int y )
{
    if ( y < KEY_Y - 2 )
        return NO_KEY;
    int col = ( x - KEY_X ) / KEY_W, row = ( y - KEY_Y ) / KEY_H;
    col = col < 0 ? 0 : col >= COLS ? COLS - 1 : col;
    row = y < KEY_Y ? 0 : row > CHAR_ROWS ? CHAR_ROWS : row;
    if ( row == CHAR_ROWS )
    {
        int wide = 0;
        while ( ( col -= WIDE[wide].cols ) >= 0 )
            ++wide;
        col = wide;
    }
    return { row, col };
}

void Text( nds_TouchEvent * e, char const * text )
{
    e->type = NDS_TOUCH_TEXT;
    e->text = text;
    if ( s_shift == SHIFT_ONCE )
        s_shift = SHIFT_OFF;
}

void Down( nds_TouchEvent * e, int key )
{
    e->type = NDS_TOUCH_KEYDOWN;
    e->key = s_heldKey = key;
}

void PressKey( Key const & k, nds_TouchEvent * e )
{
    s_pressed = k;
    if ( k.row < 0 )
        return;
    if ( k.row < CHAR_ROWS )
    {
        char const * text = CHARS[Layer()][k.row][k.col];
        if ( *text == *BKSP )
            Down( e, NDS_KEY_BACKSPACE );
        else if ( *text == *ENTER )
            Down( e, NDS_KEY_RETURN );
        else if ( *text == *SHIFT )
            s_shift = s_shift == SHIFT_OFF ? SHIFT_ONCE : s_shift == SHIFT_ONCE ? SHIFT_LOCK : SHIFT_OFF;
        else
            Text( e, text );
        return;
    }
    switch ( k.col )
    {
    case WIDE_SYMBOLS: s_symbols = !s_symbols; break;
    case WIDE_SPACE:   Text( e, " " ); break;
    case WIDE_TAB:     Down( e, NDS_KEY_TAB ); break;
    case WIDE_LEFT:    Down( e, NDS_KEY_LEFT ); break;
    case WIDE_RIGHT:   Down( e, NDS_KEY_RIGHT ); break;
    case WIDE_CANCEL:  Down( e, NDS_KEY_ESCAPE ); break;
    }
}

} // namespace

extern "C" {

void nds_KeyboardText( char const * text, int cursor )
{
    s_textGiven = true;
    if ( cursor == s_cursor && !strcmp( text, s_text ) )
        return;
    strlcpy( s_text, text, sizeof( s_text ) );
    int const length = strlen( s_text );
    s_cursor = cursor > length ? length : cursor;
    s_textChanged = true;
}

void nds_TouchButtons( int chat, int console )
{
    s_buttons = ( chat ? 1 : 0 ) | ( console ? 2 : 0 );
}

void nds_KeyboardEndFrame( void )
{
    int const show = s_textGiven ? SHOW_KEYBOARD : s_buttons ? SHOW_BUTTONS : SHOW_NOTHING;
    bool const all = show != s_shown || ( show == SHOW_BUTTONS && s_buttons != s_shownButtons );
    if ( all )
    {
        nds_BottomSetColor( PAL_KEY, RGB15( 7, 7, 9 ) );
        nds_BottomSetColor( PAL_SPECIAL, RGB15( 3, 6, 13 ) );
        nds_BottomSetColor( PAL_PRESSED, RGB15( 22, 16, 2 ) );
        nds_BottomSetColor( PAL_ACTIVE, RGB15( 4, 16, 8 ) );
        s_shown = show;
        s_shownButtons = s_buttons;
        s_shift = SHIFT_OFF;
        s_symbols = false;
        nds_BottomReserve( show == SHOW_KEYBOARD ? SH - NDS_LOG_TOP : show == SHOW_BUTTONS ? BUTTONS_H : 0 );
    }

    if ( show == SHOW_KEYBOARD )
    {
        if ( all || s_textChanged )
            DrawText();
        int const layer = Layer();
        if ( all || layer != s_shownLayer || s_shift != s_shownShift )
            DrawKeys();
        else if ( !( s_pressed == s_shownPressed ) )
        {
            if ( s_shownPressed.row >= 0 )
                DrawKey( s_shownPressed );
            if ( s_pressed.row >= 0 )
                DrawKey( s_pressed );
        }
        s_shownLayer = layer;
        s_shownShift = s_shift;
        s_textChanged = false;
    }
    else if ( show == SHOW_BUTTONS && ( all || !( s_pressed == s_shownPressed ) ) )
        DrawButtons();
    s_shownPressed = s_pressed;

    s_textGiven = false;
    s_buttons = 0;
}

int nds_KeyboardStylus( int touching, int x, int y, nds_TouchEvent * e )
{
    static bool wasTouching = false, ours = false;
    e->type = NDS_TOUCH_NONE;
    if ( touching && !wasTouching )
    {
        ours = false;
        if ( s_shown == SHOW_KEYBOARD && y >= NDS_LOG_TOP )
        {
            ours = true;
            PressKey( KeyAt( x, y ), e );
        }
        else if ( s_shown == SHOW_BUTTONS && y >= SH - BUTTONS_H )
            for ( int i = 0; i < 2; ++i )
                if ( ( s_shownButtons & ( 1 << i ) ) && x >= BUTTONS[i].x && x < BUTTONS[i].x + BUTTON_W )
                {
                    ours = true;
                    s_pressed = { CHAR_ROWS, i };
                    Down( e, BUTTONS[i].key );
                }
    }
    else if ( !touching && wasTouching && ours )
    {
        s_pressed = NO_KEY;
        if ( s_heldKey >= 0 )
        {
            e->type = NDS_TOUCH_KEYUP;
            e->key = s_heldKey;
            s_heldKey = -1;
        }
        wasTouching = false;
        return 1;
    }
    wasTouching = touching;
    return ours && touching;
}

} // extern "C"
