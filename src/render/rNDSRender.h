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

#ifndef ArmageTron_NDSRENDER_H
#define ArmageTron_NDSRENDER_H

// DS-only hooks for the videoGL renderer backend (rNDSRender.cpp).

// Hardware vertices are 4.12 fixed point (range +-8). World geometry is
// divided by this scale before submission, modelview translations too, and
// sr_ndsApplyWorldScaleToProjection() puts the factor back on the projection
// side, so the rendered image is unchanged. Use 1 for HUD/ortho passes.
void sr_ndsSetWorldScale( float scale );
float sr_ndsGetWorldScale();

// call right after the projection matrix has been set up (in projection mode)
void sr_ndsApplyWorldScaleToProjection();

// The scale used for 3D passes, chosen from the arena size. The world scale
// follows the projection: loading identity into it switches to 1 (2D),
// sr_ndsBeginPerspective() (rViewport::Perspective) to the arena scale, and
// projection push/pop restores it.
void sr_ndsSetArenaScale( float scale );
void sr_ndsBeginPerspective();

// false if a display list was recorded with a different world scale (then
// it has to be recorded again)
bool sr_ndsListUsable( unsigned int id );

// Texture state goes through the command sink, so binds are recorded into
// display lists like geometry. texParam/palParam are the TEXIMAGE_PARAM and
// PLTT_BASE words (see rNDSTexture). DS texture coordinates are in texels,
// so the size of the bound texture is needed too.
void sr_ndsBindTexture( unsigned int texParam, unsigned int palParam, int width, int height );
// GL_TEXTURE_2D on/off (rNDSGLCompat routes glEnable/glDisable here)
void sr_ndsEnableTexturing( bool enable );

// Fast path for effects with many small lines: like BeginLines() and two
// Vertex() calls, but the world coordinates are already 16.16 fixed point, so
// there is no float math. Uses the current color.
void sr_ndsLineFixed( int const a[3], int const b[3] );

// Fast path for geometry that changes every frame (see gWall.cpp): vertices in
// hardware units, no float math.
struct rNDSVertex
{
    short x, y, z;        // 4.12, see sr_ndsVertexFactorFixed()
    short u, v;           // 12.4 texels, see sr_ndsTextureSize()
    unsigned short color; // RGB15
    unsigned char alpha;  // 0..31, the first vertex of a polygon counts
};
// 16.16 world coordinate * this >> 32 = hardware coordinate
int sr_ndsVertexFactorFixed();
void sr_ndsTextureSize( int & width, int & height ); // of the bound texture
void sr_ndsDrawLines( rNDSVertex const * vertices, int lines ); // 2 each
void sr_ndsDrawQuads( rNDSVertex const * vertices, int quads ); // 4 each
void sr_ndsGetColor( unsigned short & color, unsigned char & alpha ); // current one, as in rNDSVertex

bool sr_ndsModelviewActive(); // false in projection mode

// where the origin of the modelview matrix ends up on screen: clip coordinates,
// 20.12 fixed point; it is behind the camera if w <= 0
void sr_ndsClipOrigin( int & x, int & y, int & w );

// The fastest way: finished commands in hardware units, packed four per word as
// the hardware wants them. Between Begin and End write them to the port; only
// colors, texture coordinates and vertices of complete polygons, starting with a
// color. Not for display lists. Call Done after the last End.
void sr_ndsBeginPacked( bool quads, int alpha, bool texture ); // otherwise triangles; alpha 1..31
void sr_ndsEndPacked( int polygons );
void sr_ndsPackedDone();
inline volatile unsigned int & sr_ndsPackedPort() { return *reinterpret_cast< volatile unsigned int * >( 0x04000400 ); }

unsigned int sr_ndsFrame(); // changes with every frame

// projection * modelview, 20.12 fixed point: hardware units to clip coordinates.
// x = m[0] * vx + m[4] * vy + m[8] * vz + m[12] and so on. False if unknown.
bool sr_ndsClipMatrix( int m[16] );

// polygons submitted this frame (hardware limit: 2048 polys / 6144 vertices)
int sr_ndsPolygonCount();
void sr_ndsResetPolygonCount();

// Display lists, backing rDisplayList. While a list is being recorded, all
// rRenderer output is stored as packed GXFIFO commands (already fixed point)
// instead of being executed; calling it later just copies the words to the
// GPU. Geometry is converted with the world scale active while recording.
// Direct libnds calls are NOT recorded, only rRenderer output.
typedef unsigned int GLuint;
GLuint sr_ndsGenList();
void sr_ndsDeleteList( GLuint list );
void sr_ndsNewList( GLuint list ); // start recording (compile only)
void sr_ndsEndList();
void sr_ndsCallList( GLuint list );
unsigned int sr_ndsListWords( GLuint list ); // size in 32-bit words

#endif
