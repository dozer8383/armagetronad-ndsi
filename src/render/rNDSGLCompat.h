/*

*************************************************************************

ArmageTron -- Just another Tron Lightcycle Game in 3D.
Copyright (C) 2026  Armagetron Advanced Development Team

**************************************************************************

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

***************************************************************************

*/

#ifndef ArmageTron_NDSGLCOMPAT_H
#define ArmageTron_NDSGLCOMPAT_H

// Desktop-GL compatibility for game code on the Nintendo DS(i).
// Included from rGL.h after <nds.h>, so libnds' own inline functions are
// already parsed and unaffected by the macros below. Code that needs the raw
// libnds function writes its name in parentheses, e.g. (glEnable)( GL_BLEND ).
//
// 1. Immediate-mode drawing, glBegin/glEnd, matrix calls and the
//    enable/disable switches the renderer tracks (blending, culling) are routed
//    into the rRenderer backend, so they mix correctly with Begin*/End, get the
//    world scale applied and end up in display lists while one is recorded.
// 2. State the DS hardware doesn't have is accepted and ignored: depth test,
//    depth mask/func, blend functions (the DS only does src-alpha blending),
//    front face, shading model, hints, polygon offset, color mask, clip
//    planes, texture filtering, normals, buffer clears (the DS clears every
//    frame by itself).
// Anything not listed here fails to compile and has to be ported explicitly.

typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int GLint;
typedef int GLsizei;
typedef unsigned char GLboolean;
typedef float GLclampf;
typedef double GLdouble;

void sr_ndsColor( float r, float g, float b, float a );
void sr_ndsVertex( float x, float y, float z, float w );
void sr_ndsTexCoord( float u, float v );
void sr_ndsBegin( GLenum mode );
void sr_ndsEnd();
void sr_ndsRect( float x1, float y1, float x2, float y2 );
void sr_ndsNewFrame( void );      // per-frame counters (call after the swap)
void sr_ndsMatrixMode( GLenum mode );
void sr_ndsLoadIdentity();
void sr_ndsTranslate( float x, float y, float z );
void sr_ndsScale( float x, float y, float z );
void sr_ndsPushMatrix();
void sr_ndsPopMatrix();
void sr_ndsMultMatrix( float const * m );
void sr_ndsEnable( int cap, bool enable );
void sr_ndsGetMatrix( GLenum pname, float * m );
void sr_ndsViewport( int x, int y, int w, int h );

// ---- primitive types for glBegin ----
// GL_TRIANGLES, GL_QUADS, GL_TRIANGLE_STRIP, GL_QUAD_STRIP come from libnds
// (values 0-3); the rest only exist in software and are kept clear of those.
#define GL_POINTS                0x100
#define GL_LINES                 0x101
#define GL_LINE_LOOP             0x102
#define GL_LINE_STRIP            0x103
#define GL_TRIANGLE_FAN          0x106
#define GL_POLYGON               0x109

// ---- routed to the renderer ----
#define glBegin( mode )             sr_ndsBegin( (mode) )
#define glEnd()                     sr_ndsEnd()
#define glColor3f( r, g, b )        sr_ndsColor( (r), (g), (b), 1 )
#define glColor4f( r, g, b, a )     sr_ndsColor( (r), (g), (b), (a) )
#define glColor3fv( c )             sr_ndsColor( (c)[0], (c)[1], (c)[2], 1 )
#define glColor4fv( c )             sr_ndsColor( (c)[0], (c)[1], (c)[2], (c)[3] )
#define glVertex2f( x, y )          sr_ndsVertex( (x), (y), 0, 1 )
#define glVertex3f( x, y, z )       sr_ndsVertex( (x), (y), (z), 1 )
#define glVertex3fv( v )            sr_ndsVertex( (v)[0], (v)[1], (v)[2], 1 )
#define glVertex4f( x, y, z, w )    sr_ndsVertex( (x), (y), (z), (w) )
#define glTexCoord2f( u, v )        sr_ndsTexCoord( (u), (v) )
#define glTexCoord2d( u, v )        sr_ndsTexCoord( (u), (v) )
#define glTexCoord3f( u, v, w )     sr_ndsTexCoord( (u), (v) )
#define glTexCoord3fv( t )          sr_ndsTexCoord( (t)[0], (t)[1] )
#define glTexCoord4f( u, v, w, q )  sr_ndsTexCoord( (u), (v) )
#define glRectf( x1, y1, x2, y2 )   sr_ndsRect( (x1), (y1), (x2), (y2) )
#define glMatrixMode( mode )        sr_ndsMatrixMode( (mode) )
#define glLoadIdentity()            sr_ndsLoadIdentity()
#define glTranslatef( x, y, z )     sr_ndsTranslate( (x), (y), (z) )
#define glScalef( x, y, z )         sr_ndsScale( (x), (y), (z) )
#define glPushMatrix()              sr_ndsPushMatrix()
#define glPopMatrix()               sr_ndsPopMatrix()
#define glMultMatrixf( m )          sr_ndsMultMatrix( (m) )
#define glLoadMatrixf( m )          ( sr_ndsLoadIdentity(), sr_ndsMultMatrix( (m) ) )
#define glEnable( cap )             sr_ndsEnable( (cap), true )
#define glDisable( cap )            sr_ndsEnable( (cap), false )
// desktop viewport is x, y, width, height; the DS takes two corners
#define glViewport( x, y, w, h )    sr_ndsViewport( (x), (y), (w), (h) )
#define glNormal3f( x, y, z )       ((void)0)
#define glNormal3fv( n )            ((void)0)

// ---- capabilities ----
// GL_TEXTURE_2D, GL_BLEND, GL_ALPHA_TEST and GL_FOG are libnds' DS bits
// (GL_BLEND goes to the renderer's per-polygon alpha). Desktop-only
// capabilities live in bits the DS doesn't use: culling goes to the renderer,
// the rest is ignored.
#define GL_CULL_FACE             ( 1 << 24 )
#define GL_DEPTH_TEST            ( 1 << 25 )
#define GL_LIGHTING              ( 1 << 26 )
#define GL_LIGHT0                ( 1 << 26 )
#define GL_LIGHT1                ( 1 << 26 )
#define GL_LINE_SMOOTH           ( 1 << 26 )
#define GL_DITHER                ( 1 << 26 )
#define GL_POLYGON_OFFSET_FILL   ( 1 << 27 )
#define GL_POLYGON_OFFSET_LINE   ( 1 << 27 )
#define GL_POLYGON_OFFSET_POINT  ( 1 << 27 )
#define GL_CLIP_PLANE0           ( 1 << 28 )
#define GL_CLIP_PLANE1           ( 1 << 28 )
#define GL_CLIP_PLANE2           ( 1 << 28 )
#define GL_CLIP_PLANE3           ( 1 << 28 )
#define GL_CLIP_PLANE4           ( 1 << 28 )
#define GL_CLIP_PLANE5           ( 1 << 28 )

#ifndef GL_FALSE
#define GL_FALSE 0
#endif
#ifndef GL_TRUE
#define GL_TRUE 1
#endif

// ---- enums for ignored state ----
#define GL_ZERO                          0
#define GL_ONE                           1
#define GL_SRC_ALPHA                     0x0302
#define GL_ONE_MINUS_SRC_ALPHA           0x0303
#define GL_LESS                          0x0201
#define GL_LEQUAL                        0x0203
#define GL_GREATER                       0x0204
#define GL_ALWAYS                        0x0207
#define GL_CW                            0x0900
#define GL_CCW                           0x0901
#define GL_COLOR_BUFFER_BIT              0x4000
#define GL_DEPTH_BUFFER_BIT              0x0100
#define GL_SMOOTH                        0x1D01
#define GL_FLAT                          0x1D00
#define GL_FASTEST                       0x1101
#define GL_NICEST                        0x1102
#define GL_PERSPECTIVE_CORRECTION_HINT   0x0C50
#define GL_LINE_SMOOTH_HINT              0x0C52
#define GL_MAX_CLIP_PLANES               0x0D32
#define GL_MAX_TEXTURE_SIZE              0x0D33
#define GL_TEXTURE_MAG_FILTER            0x2800
#define GL_TEXTURE_MIN_FILTER            0x2801
#define GL_NEAREST                       0x2600
#define GL_LINEAR                        0x2601
#define GL_NEAREST_MIPMAP_NEAREST        0x2700
#define GL_LINEAR_MIPMAP_NEAREST         0x2701
#define GL_NEAREST_MIPMAP_LINEAR         0x2702
#define GL_LINEAR_MIPMAP_LINEAR          0x2703
#define GL_REPEAT                        0x2901
#define GL_CLAMP                         0x2900

inline void glDepthMask( GLboolean ) {}
inline void glDepthFunc( GLenum ) {}
inline void glBlendFunc( GLenum, GLenum ) {}
inline void glFrontFace( GLenum ) {}
inline void glShadeModel( GLenum ) {}
inline void glHint( GLenum, GLenum ) {}
inline void glPolygonOffset( float, float ) {}
inline void glColorMask( GLboolean, GLboolean, GLboolean, GLboolean ) {}
inline void glClipPlane( GLenum, GLdouble const * ) {}
inline void glClear( unsigned int ) {}
inline void glFinish() {}
#include <string.h>
// glFlush( 0 ) is libnds' buffer swap; the game's glFlush() only means
// "submit", which the DS does anyway. The swap is in SDL_GL_SwapWindow.
inline void glFlush() {}

// queries: the renderer identifies itself; rScreen matches vendor strings
#define GL_VENDOR     0x1F00
#define GL_RENDERER   0x1F01
#define GL_VERSION    0x1F02
#define GL_EXTENSIONS 0x1F03
inline GLubyte const * glGetString( GLenum name )
{
    char const * s = "";
    switch ( name )
    {
    case GL_VENDOR:   s = "Nintendo"; break;
    case GL_RENDERER: s = "DS 3D engine (BlocksDS videoGL)"; break;
    case GL_VERSION:  s = "1.1 NDS"; break;
    default: break;
    }
    return reinterpret_cast< GLubyte const * >( s );
}

// no frame buffer readback (screenshots, motion blur): black pixels
#define GL_UNSIGNED_BYTE 0x1401
#define GL_FRONT         0x0404
#define GL_BACK          0x0405
inline void glReadPixels( GLint, GLint, GLsizei w, GLsizei h, GLenum format, GLenum, void * pixels )
{
    memset( pixels, 0, w * h * ( format == GL_RGB ? 3 : 4 ) );
}
inline void glDrawBuffer( GLenum ) {}

// matrix readback: see sr_ndsGetMatrix (clip matrix as projection, identity modelview)
#define GL_MODELVIEW_MATRIX  0x0BA6
#define GL_PROJECTION_MATRIX 0x0BA7
inline void glGetFloatv( GLenum pname, GLfloat * v ) { sr_ndsGetMatrix( pname, v ); }

// fixed-function lighting is not used: cycles are drawn with flat colors
#define GL_FRONT_AND_BACK 0x0408
#define GL_POSITION       0x1203
inline void glMaterialfv( GLenum, GLenum, GLfloat const * ) {}
inline void glLightfv( GLenum, GLenum, GLfloat const * ) {}
// texture filtering doesn't exist on the DS; wrapping is set at upload (rTexture)
inline void glTexParameteri( GLenum, GLenum, GLint ) {}

// DS control bits are real state; desktop-only capabilities read as off
inline GLboolean glIsEnabled( int cap ) { return ( GFX_CONTROL & cap & 0x00ffffff ) != 0; }

inline void glGetIntegerv( GLenum pname, GLint * v )
{
    switch ( pname )
    {
    case GL_MAX_CLIP_PLANES:  *v = 6; break;   // cMap uses this as its circle edge count
    case GL_MAX_TEXTURE_SIZE: *v = 256; break; // keep textures small, VRAM is 512 KB
    default:                  *v = 0; break;
    }
}

// desktop alpha test takes a comparison and a float reference; DS: 0..31
inline void glAlphaFunc( GLenum, float ref ) { glAlphaFunc( static_cast< int >( ref * 31 ) ); }

// libnds takes int* for texture names; the game uses GLuint
inline int glGenTextures( int n, GLuint * names )    { return glGenTextures( n, reinterpret_cast< int * >( names ) ); }
inline int glDeleteTextures( int n, GLuint * names ) { return glDeleteTextures( n, reinterpret_cast< int * >( names ) ); }

#endif
