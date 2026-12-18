// Test ROM for the DS rRenderer backend (src/render/rNDSRender.cpp).
//
// Draws an Armagetron-like arena: floor grid (the eDisplay.cpp DS path:
// recorded once at the origin, moved in whole cells), rim walls and cycle
// walls, plus an animated fan that stays immediate.
// For the first 600 frames the static part is drawn immediately (float
// conversion every frame), after that it is replayed from display lists.
// The camera is fixed so screenshots of both phases can be diffed.

#include <stdio.h>
#include <nds.h>

#include <filesystem.h>

#include "rRender.h"
#include "rNDSRender.h"
#include "rNDSTexture.h"
#include "rNDSSDL.h"
#include "rNDSFont.h"

void sr_glRendererInit();

static const float SIZE = 500.0f;
static const float SIDE = 25.0f;       // grid spacing for this test
static const int   EXT  = 10;          // as se_floorGridExtension

// copy of se_RenderFloorGrid() from eDisplay.cpp (that file needs the engine)
static void RenderFloorGrid( float x, float y, float side )
{
    int xn = static_cast< int >( x / side );
    int yn = static_cast< int >( y / side );
    float const fade = 1 / ( EXT * side * EXT * side );

    BeginLines();
    for ( int i = xn - EXT; i <= xn + EXT; i++ )
    {
        float d = i * side - x;
        float intens = 1 - d * d * fade;
        if ( intens < 0 ) intens = 0;
        Color( .15f, .3f, .15f, intens );
        Vertex( i * side, y - side * ( EXT + 1 ) );
        Vertex( i * side, y + side * ( EXT + 1 ) );
    }
    for ( int j = yn - EXT; j <= yn + EXT; j++ )
    {
        float d = j * side - y;
        float intens = 1 - d * d * fade;
        if ( intens < 0 ) intens = 0;
        Color( .15f, .3f, .15f, intens );
        Vertex( x - ( EXT + 1 ) * side, j * side );
        Vertex( x + ( EXT + 1 ) * side, j * side );
    }
    RenderEnd();
}

static rNDSTexture s_floorTex, s_rimTex, s_fontTex, s_cycleTex, s_cycleTint;

// the path rTexture takes for gTextureCycle: expand the .ntx to RGBA, tint
// it like gTextureCycle::ProcessImage, upload as direct color
static bool LoadTintedCycle( float r, float g, float b )
{
    rNDSImage image;
    if ( !sr_ndsReadImage( "nitro:/textures/cycle_body.ntx", image ) )
        return false;
    sr_ndsUploadImage( image, false, false, s_cycleTex ); // untinted, native A5I3

    SDL_Surface * im = sr_ndsExpandImage( image );
    if ( !im )
        return false;
    // --- from gTextureCycle::ProcessImage (gCycle.cpp) ---
    unsigned char R = int( r * 255 ), G = int( g * 255 ), B = int( b * 255 );
    unsigned char * pixels = reinterpret_cast< unsigned char * >( im->pixels );
    for ( int i = im->w * im->h - 1; i >= 0; i-- )
    {
        unsigned char alpha = pixels[4 * i + 3];
        pixels[4 * i    ] = ( alpha * pixels[4 * i    ] + ( 255 - alpha ) * R ) >> 8;
        pixels[4 * i + 1] = ( alpha * pixels[4 * i + 1] + ( 255 - alpha ) * G ) >> 8;
        pixels[4 * i + 2] = ( alpha * pixels[4 * i + 2] + ( 255 - alpha ) * B ) >> 8;
        pixels[4 * i + 3] = 255;
    }
    // ---
    bool ok = sr_ndsUploadSurface( im, false, false, s_cycleTint );
    SDL_FreeSurface( im );
    return ok;
}

static void TexQuad( rNDSTexture const * tex, float x0, float y0, float x1, float y1 )
{
    sr_ndsSelectTexture( tex );
    Color( 1, 1, 1 );
    BeginQuads();
    TexCoord( 0, 1 ); Vertex( x0, y0, -0.9f );
    TexCoord( 1, 1 ); Vertex( x1, y0, -0.9f );
    TexCoord( 1, 0 ); Vertex( x1, y1, -0.9f );
    TexCoord( 0, 0 ); Vertex( x0, y1, -0.9f );
    RenderEnd();
    sr_ndsSelectTexture( 0 );
}

static void DrawWalls()
{
    // textured floor: one quad, texture repeated every 25 units
    sr_ndsSelectTexture( &s_floorTex );
    Color( 0.4f, 0.8f, 0.4f );
    BeginQuads();
    TexCoord( 0, 0 );   Vertex( 0, 0, -0.1f );
    TexCoord( 20, 0 );  Vertex( SIZE, 0, -0.1f );
    TexCoord( 20, 20 ); Vertex( SIZE, SIZE, -0.1f );
    TexCoord( 0, 20 );  Vertex( 0, SIZE, -0.1f );
    RenderEnd();

    // rim walls, texture repeated every 50 units along the wall
    sr_ndsSelectTexture( &s_rimTex );
    Color( 1, 1, 1 );
    BeginQuads();
    float h = 20;
    float rim[5][2] = { {0,0}, {SIZE,0}, {SIZE,SIZE}, {0,SIZE}, {0,0} };
    for ( int i = 0; i < 4; ++i )
    {
        float u = SIZE / 50;
        TexCoord( 0, 1 ); Vertex( rim[i][0], rim[i][1], 0 );
        TexCoord( u, 1 ); Vertex( rim[i+1][0], rim[i+1][1], 0 );
        TexCoord( u, 0 ); Vertex( rim[i+1][0], rim[i+1][1], h );
        TexCoord( 0, 0 ); Vertex( rim[i][0], rim[i][1], h );
    }
    RenderEnd();
    sr_ndsSelectTexture( 0 );

    // cycle walls: translucent quad strips
    renderer->SetFlag( rRenderer::ALPHA_BLEND, true );
    Color( 1.0f, 0.5f, 0.0f, 0.6f );
    BeginQuadStrip();
    float path[6][2] = { {100,100}, {250,100}, {250,200}, {350,200}, {350,350}, {150,350} };
    for ( int i = 0; i < 6; ++i )
    {
        Vertex( path[i][0], path[i][1], 0 );
        Vertex( path[i][0], path[i][1], 4 );
    }
    RenderEnd();

    Color( 0.2f, 1.0f, 0.3f, 0.6f );
    BeginQuadStrip();
    float path2[4][2] = { {400,60}, {400,300}, {200,300}, {200,450} };
    for ( int i = 0; i < 4; ++i )
    {
        Vertex( path2[i][0], path2[i][1], 0 );
        Vertex( path2[i][0], path2[i][1], 4 );
    }
    RenderEnd();
    renderer->SetFlag( rRenderer::ALPHA_BLEND, false );
}

// floor grid as eDisplay.cpp does it on the DS
static void DrawGrid( bool useList, GLuint list, float cx, float cy )
{
    renderer->SetFlag( rRenderer::ALPHA_BLEND, true );
    ModelMatrix();
    PushMatrix();
    TranslateMatrix( static_cast< int >( cx / SIDE ) * SIDE,
                     static_cast< int >( cy / SIDE ) * SIDE, 0 );
    if ( useList )
        sr_ndsCallList( list );
    else
        RenderFloorGrid( 0, 0, SIDE );
    PopMatrix();
    renderer->SetFlag( rRenderer::ALPHA_BLEND, false );
}

static void DrawFan( float t )
{
    BeginTriangleFan();
    Color( 1, 1, 0.6f );
    Vertex( 250, 250, 1 );
    Color( 1, 0.2f, 0 );
    for ( int i = 0; i <= 16; ++i )
    {
        float a = i * ( 2 * 3.14159265f / 16 ) + t;
        Vertex( 250 + 30 * cosf( a ), 250 + 30 * sinf( a ), 1 );
    }
    RenderEnd();
}

// HUD text from the small font atlas (textures/font_s.png): Latin-1 32..255,
// 16 glyphs per row in 5x9 pixel cells; x, y in -1..1 screen units
[[maybe_unused]] static void DrawText( float x, float y, char const * text )
{
    float gw = 5.0f / 128, gh = 9.0f / 96;   // 5x9 screen pixels
    sr_ndsSelectTexture( &s_fontTex );
    renderer->SetFlag( rRenderer::ALPHA_BLEND, true );
    Color( 1, 1, 0.6f );
    BeginQuads();
    for ( ; *text; ++text, x += gw )
    {
        unsigned char c = *text < 32 ? 32 : *text;
        float du = 5 / 128.0f, dv = 9 / 128.0f;
        float u = ( ( c - 32 ) % 16 ) * du, v = ( ( c - 32 ) / 16 ) * dv;
        TexCoord( u, v + dv );      Vertex( x, y - gh, -0.9f );
        TexCoord( u + du, v + dv ); Vertex( x + gw, y - gh, -0.9f );
        TexCoord( u + du, v );      Vertex( x + gw, y, -0.9f );
        TexCoord( u, v );           Vertex( x, y, -0.9f );
    }
    RenderEnd();
    renderer->SetFlag( rRenderer::ALPHA_BLEND, false );
    sr_ndsSelectTexture( 0 );
}

// the test program's font atlas (the game uses an rFileTexture)
void sr_ndsSelectFontAtlas()
{
    sr_ndsSelectTexture( &s_fontTex );
}

static void FontLine( float x, float y, int size, char const * utf8 )
{
    static FTGLTextureFont font( "unused" );
    font.FaceSize( size );
    glPushMatrix();
    glTranslatef( x, y, 0 );
    glScalef( 2.0f / 256, 2.0f / 192, 1 );
    glEnable( GL_TEXTURE_2D );
    glEnable( GL_BLEND );
    glColor4f( 1, 1, 0.5f, 1 );
    font.Render( utf8 );
    glDisable( GL_BLEND );
    glPopMatrix();
    sr_ndsSelectTexture( 0 );
}

static void DrawHUD()
{
    sr_ndsSetWorldScale( 1 );
    ProjMatrix();
    IdentityMatrix();
    ModelMatrix();
    IdentityMatrix();

    // the whole font atlas, top right, 64x64 px
    sr_ndsSelectTexture( &s_fontTex );
    renderer->SetFlag( rRenderer::ALPHA_BLEND, true );
    Color( 1, 1, 1 );
    BeginQuads();
    TexCoord( 0, 1 ); Vertex( 0.5f, 0.33f, -0.9f );
    TexCoord( 1, 1 ); Vertex( 1.0f, 0.33f, -0.9f );
    TexCoord( 1, 0 ); Vertex( 1.0f, 1.0f, -0.9f );
    TexCoord( 0, 0 ); Vertex( 0.5f, 1.0f, -0.9f );
    RenderEnd();
    renderer->SetFlag( rRenderer::ALPHA_BLEND, false );

    // cycle body texture: native (left) and tinted orange via RGBA (right), 48x48 px
    TexQuad( &s_cycleTex,  -1.0f, 0.0f, -0.625f, 0.5f );
    TexQuad( &s_cycleTint, -0.6f, 0.0f, -0.225f, 0.5f );

    // text through the DS FTFont, set up the way rFontContainer::Render does
    FontLine( -0.95f, -0.62f, 18, "FTFont 2x: Tron!" );
    FontLine( -0.95f, -0.78f, 9, "FTFont 1x: Gr\xc3\xbc\xc3\x9f\x65, Tron! 0123456789" );
    FontLine( -0.95f, -0.90f, 9, "UTF-8: \xc3\xa4\xc3\xb6\xc3\xbc \xc3\x84 \xe2\x82\xac=? [x]" );
}

// last few events, for the bottom screen
static const int logLines = 8;
static char s_log[logLines][32];
static int s_logNext = 0;

static void LogEvent( SDL_Event const & e )
{
    char * line = s_log[s_logNext];
    s_logNext = ( s_logNext + 1 ) % logLines;
    switch ( e.type )
    {
    case SDL_KEYDOWN:
    case SDL_KEYUP:
        snprintf( line, 32, "%s %s%s sym %s", e.type == SDL_KEYDOWN ? "dn" : "up",
                  SDL_GetScancodeName( e.key.keysym.scancode ), e.key.repeat ? "*" : "",
                  SDL_GetKeyName( e.key.keysym.sym ) );
        break;
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
        snprintf( line, 32, "mouse %s %d,%d", e.type == SDL_MOUSEBUTTONDOWN ? "dn" : "up",
                  int( e.button.x ), int( e.button.y ) );
        break;
    case SDL_MOUSEMOTION:
        snprintf( line, 32, "motion %d,%d", int( e.motion.x ), int( e.motion.y ) );
        break;
    default:
        snprintf( line, 32, "event %lx", (unsigned long)e.type );
    }
}

int main()
{
    consoleDemoInit();
    bool fs = nitroFSInit( NULL );
    // video setup the way rScreen does it, through the SDL stand-in
    SDL_Window * window = SDL_CreateWindow( "", 0, 0, 640, 480, SDL_WINDOW_OPENGL );
    SDL_GLContext context = SDL_GL_CreateContext( window );
    glViewport( 0, 0, 256, 192 ); // desktop semantics via rNDSGLCompat.h

    sr_glRendererInit();

    bool texOk = fs
        && sr_ndsLoadTexture( "nitro:/textures/floor.ntx", true, true, s_floorTex )
        && sr_ndsLoadTexture( "nitro:/textures/rim_wall.ntx", true, false, s_rimTex )
        && sr_ndsLoadTexture( "nitro:/textures/font.ntx", false, false, s_fontTex )
        && LoadTintedCycle( 1.0f, 0.5f, 0.0f );

    // record the static geometry, exactly as rDisplayList/rDisplayListFiller would
    sr_ndsSetWorldScale( 64 );
    GLuint gridList = sr_ndsGenList();
    sr_ndsNewList( gridList );
    renderer->SetFlag( rRenderer::ALPHA_BLEND, true );
    RenderFloorGrid( 0, 0, SIDE );
    renderer->SetFlag( rRenderer::ALPHA_BLEND, false );
    sr_ndsEndList();
    GLuint wallList = sr_ndsGenList();
    sr_ndsNewList( wallList );
    DrawWalls();
    sr_ndsEndList();

    int frame = 0;
    while ( 1 )
    {
        bool useLists = frame >= 600;
        float t = frame / 60.0f;
        sr_ndsResetPolygonCount();

        sr_ndsSetWorldScale( 64 );
        ProjMatrix();
        IdentityMatrix();
        gluPerspective( 70, 256.0f / 192.0f, 1.0f, 2000.0f );
        sr_ndsApplyWorldScaleToProjection();

        ModelMatrix();
        IdentityMatrix();
        // fixed camera; gluLookAt bypasses the backend, so scale by hand
        float s = 1.0f / sr_ndsGetWorldScale();
        gluLookAt( -60 * s, -90 * s, 160 * s, 250 * s, 250 * s, 0, 0, 0, 1 );

        // static part: timed
        cpuStartTiming( 0 );
        DrawGrid( useLists, gridList, 250, 250 );
        if ( useLists )
            sr_ndsCallList( wallList );
        else
            DrawWalls();
        unsigned ticks = cpuEndTiming();

        DrawFan( t );
        DrawHUD();

        SDL_GL_SwapWindow( window );

        // input through the SDL stand-in, as the game's uInputQueue sees it
        SDL_Event e;
        while ( SDL_PollEvent( &e ) )
            LogEvent( e );

        if ( ( frame & 15 ) == 0 )
        {
            printf( "\x1b[0;0H%s mode, frame %4d\n", isDSiMode() ? "DSi" : "DS", frame );
            printf( "static part: %s   \n", useLists ? "DISPLAY LISTS" : "immediate    " );
            printf( "polys/frame: %4d   \n", sr_ndsPolygonCount() );
            printf( "static CPU:  %5lu us   \n", timerTicks2usec( ticks ) );
            printf( "list words: grid %u walls %u  \n",
                    sr_ndsListWords( gridList ), sr_ndsListWords( wallList ) );
            printf( "nitrofs %d textures %d\n", fs, texOk );
            printf( "floor %dx%d par %08x pal %04x\n", s_floorTex.width, s_floorTex.height,
                    s_floorTex.texParam, s_floorTex.palParam );
            printf( "font  %dx%d par %08x pal %04x\n", s_fontTex.width, s_fontTex.height,
                    s_fontTex.texParam, s_fontTex.palParam );
            printf( "window %d context %d (SDL)  \n", window != 0, context != 0 );
            printf( "SDL_GetTicks %7lu (frame*1000/60 %7d)\n", SDL_GetTicks(), frame * 1000 / 60 );
            printf( "events (newest last):\n" );
            for ( int i = 0; i < logLines; ++i )
                printf( "%-31s\n", s_log[( s_logNext + i ) % logLines] );
        }
        ++frame;
    }
}
