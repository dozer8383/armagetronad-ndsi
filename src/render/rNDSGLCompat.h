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
// already parsed and unaffected by the macros below.
//
// 1. Immediate-mode vertex/color/texcoord and matrix calls are routed into the
//    rRenderer backend, so they mix correctly with Begin*/End, get the world
//    scale applied and end up in display lists while one is being recorded.
// 2. State the DS hardware doesn't have is accepted and ignored: depth test
//    and depth mask toggles, blend functions (the DS only does src-alpha
//    blending), front face, back face toggles, normals.
// Anything not listed here fails to compile and has to be ported explicitly.

typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef unsigned char GLboolean;
typedef float GLclampf;

void sr_ndsColor( float r, float g, float b, float a );
void sr_ndsVertex( float x, float y, float z, float w );
void sr_ndsTexCoord( float u, float v );
void sr_ndsLoadIdentity();
void sr_ndsTranslate( float x, float y, float z );
void sr_ndsScale( float x, float y, float z );
void sr_ndsPushMatrix();
void sr_ndsPopMatrix();
void sr_ndsMultMatrix( float const * m );

// ---- routed to the renderer ----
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
#define glTexCoord4f( u, v, w, q )  sr_ndsTexCoord( (u), (v) )
#define glLoadIdentity()            sr_ndsLoadIdentity()
#define glTranslatef( x, y, z )     sr_ndsTranslate( (x), (y), (z) )
#define glScalef( x, y, z )         sr_ndsScale( (x), (y), (z) )
#define glPushMatrix()              sr_ndsPushMatrix()
#define glPopMatrix()               sr_ndsPopMatrix()
#define glMultMatrixf( m )          sr_ndsMultMatrix( (m) )
#define glNormal3f( x, y, z )       ((void)0)
#define glNormal3fv( n )            ((void)0)

// ---- not supported by the hardware: ignored ----
// glEnable/glDisable are libnds' (they set DS 3D control bits); the desktop
// capabilities that have no DS bit are 0 so enabling them does nothing.
// GL_TEXTURE_2D, GL_BLEND, GL_ALPHA_TEST and GL_FOG keep their libnds meaning.
#define GL_DEPTH_TEST            0
#define GL_CULL_FACE             0
#define GL_LIGHTING              0
#define GL_LINE_SMOOTH           0
#define GL_POLYGON_OFFSET_FILL   0
#define GL_POLYGON_OFFSET_LINE   0

#ifndef GL_FALSE
#define GL_FALSE 0
#endif
#ifndef GL_TRUE
#define GL_TRUE 1
#endif

#define GL_ZERO                  0
#define GL_ONE                   1
#define GL_SRC_ALPHA             0x0302
#define GL_ONE_MINUS_SRC_ALPHA   0x0303
#define GL_LEQUAL                0x0203
#define GL_LESS                  0x0201
#define GL_ALWAYS                0x0207
#define GL_CW                    0x0900
#define GL_CCW                   0x0901

inline void glDepthMask( GLboolean ) {}
inline void glDepthFunc( GLenum ) {}
inline void glBlendFunc( GLenum, GLenum ) {}
inline void glFrontFace( GLenum ) {}

// libnds takes int* for texture names; the game uses GLuint
inline int glGenTextures( int n, GLuint * names )    { return glGenTextures( n, reinterpret_cast< int * >( names ) ); }
inline int glDeleteTextures( int n, GLuint * names ) { return glDeleteTextures( n, reinterpret_cast< int * >( names ) ); }

#endif
