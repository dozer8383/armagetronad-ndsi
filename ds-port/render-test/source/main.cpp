// Drives the DS rRenderer backend with an Armagetron-like scene:
// 500x500 arena grid (lines), rim walls (quads), cycle walls (translucent
// quad strip), a triangle fan, a line loop, and a 2D HUD pass at world scale 1.
// Bottom screen: polygon count and CPU time spent submitting the scene.

#include <stdio.h>
#include <nds.h>

#include "rRender.h"
#include "rNDSRender.h"

void sr_glRendererInit();

static const float SIZE = 500.0f;

static unsigned s_gridTicks, s_fanTicks;
static bool s_segTiming; // cpuEndTiming() stops the last-started timer: no nesting

static void DrawScene( float t )
{
    if ( s_segTiming ) cpuStartTiming( 0 );
    // floor grid, z = 0 is the ground, z points up like in the game
    Color( 0.2f, 0.3f, 0.6f );
    BeginLines();
    for ( int i = 0; i <= 20; ++i )
    {
        float c = i * SIZE / 20;
        Vertex( c, 0, 0 );    Vertex( c, SIZE, 0 );
        Vertex( 0, c, 0 );    Vertex( SIZE, c, 0 );
    }
    RenderEnd();
    if ( s_segTiming ) s_gridTicks = cpuEndTiming();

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

    // a cycle wall: zigzag path drawn as a translucent quad strip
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

    // explosion-ish disc: triangle fan
    if ( s_segTiming ) cpuStartTiming( 0 );
    BeginTriangleFan();
    Color( 1, 1, 0.6f );
    Vertex( 250, 250, 1 );
    Color( 1, 0.2f, 0 );
    for ( int i = 0; i <= 16; ++i )
    {
        float a = i * (2 * 3.14159265f / 16) + t;
        Vertex( 250 + 30 * cosf( a ), 250 + 30 * sinf( a ), 1 );
    }
    RenderEnd();
    if ( s_segTiming ) s_fanTicks = cpuEndTiming();

    // line loop: zone outline
    Color( 0, 1, 1 );
    BeginLineLoop();
    Vertex( 60, 420, 0.5f ); Vertex( 120, 420, 0.5f );
    Vertex( 120, 480, 0.5f ); Vertex( 60, 480, 0.5f );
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
    glViewport( 0, 0, 255, 191 );

    sr_glRendererInit();

    float t = 0;
    int frame = 0;
    while ( 1 )
    {
        sr_ndsResetPolygonCount();

        // 3D pass, world scale 64: coordinates up to +-512 fit in v16
        sr_ndsSetWorldScale( 64 );
        ProjMatrix();
        IdentityMatrix();
        gluPerspective( 70, 256.0f / 192.0f, 1.0f, 2000.0f );
        sr_ndsApplyWorldScaleToProjection();

        ModelMatrix();
        IdentityMatrix();
        // orbiting camera; gluLookAt bypasses the backend, so scale by hand
        float s = 1.0f / sr_ndsGetWorldScale();
        float ex = 250 + 380 * cosf( t * 0.3f ), ey = 250 + 380 * sinf( t * 0.3f );
        gluLookAt( ex * s, ey * s, 180 * s, 250 * s, 250 * s, 0, 0, 0, 1 );

        static unsigned sceneTicks;
        s_segTiming = frame & 1;
        if ( !s_segTiming ) cpuStartTiming( 0 );
        DrawScene( t );
        if ( !s_segTiming ) sceneTicks = cpuEndTiming();

        // HUD pass: identity projection, world scale 1
        sr_ndsSetWorldScale( 1 );
        ProjMatrix();
        IdentityMatrix();
        ModelMatrix();
        IdentityMatrix();
        renderer->SetFlag( rRenderer::ALPHA_BLEND, true );
        Color( 0, 0, 0, 0.5f );
        BeginQuads();
        Vertex( -1, -1, -0.99f ); Vertex( -0.2f, -1, -0.99f );
        Vertex( -0.2f, -0.75f, -0.99f ); Vertex( -1, -0.75f, -0.99f );
        RenderEnd();
        renderer->SetFlag( rRenderer::ALPHA_BLEND, false );
        Color( 1, 1, 1 );
        Line( -0.95f, -0.8f, -0.99f, -0.25f, -0.8f, -0.99f );


        glFlush( 0 );
        swiWaitForVBlank();

        if ( ( frame++ & 15 ) == 0 )
        {
            printf( "\x1b[0;0H%s mode\n", isDSiMode() ? "DSi" : "DS" );
            printf( "polys/frame: %4d   \n", sr_ndsPolygonCount() );
            printf( "grid 42 lines: %5lu us  \n", timerTicks2usec( s_gridTicks ) );
            printf( "fan 16 tris:   %5lu us  \n", timerTicks2usec( s_fanTicks ) );
            printf( "whole scene:   %5lu us  \n", timerTicks2usec( sceneTicks ) );
            printf( "(16.7 ms/frame at 60 fps)\n" );
        }
        t += 1.0f / 60.0f;
    }
}
