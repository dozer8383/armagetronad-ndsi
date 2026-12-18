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

#include "rRender.h"
#include "rNDSRender.h"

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

static void DrawWalls()
{
    // rim walls
    Color( 0.9f, 0.9f, 0.9f );
    BeginQuads();
    float h = 20;
    float rim[5][2] = { {0,0}, {SIZE,0}, {SIZE,SIZE}, {0,SIZE}, {0,0} };
    for ( int i = 0; i < 4; ++i )
    {
        Vertex( rim[i][0], rim[i][1], 0 );     Vertex( rim[i+1][0], rim[i+1][1], 0 );
        Vertex( rim[i+1][0], rim[i+1][1], h ); Vertex( rim[i][0], rim[i][1], h );
    }
    RenderEnd();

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

int main()
{
    consoleDemoInit();
    videoSetMode( MODE_0_3D );
    glInit();
    glClearColor( 0, 0, 0, 31 );
    glClearPolyID( 63 );
    glClearDepth( GL_MAX_DEPTH );
    glViewport( 0, 0, 256, 192 ); // desktop semantics via rNDSGLCompat.h

    sr_glRendererInit();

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

        glFlush( 0 );
        swiWaitForVBlank();

        if ( ( frame & 15 ) == 0 )
        {
            printf( "\x1b[0;0H%s mode, frame %4d\n", isDSiMode() ? "DSi" : "DS", frame );
            printf( "static part: %s   \n", useLists ? "DISPLAY LISTS" : "immediate    " );
            printf( "polys/frame: %4d   \n", sr_ndsPolygonCount() );
            printf( "static CPU:  %5lu us   \n", timerTicks2usec( ticks ) );
            printf( "list words: grid %u walls %u  \n",
                    sr_ndsListWords( gridList ), sr_ndsListWords( wallList ) );
        }
        ++frame;
    }
}
