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

// rRenderer backend for the Nintendo DS(i) 3D engine (libnds videoGL).
//
// Deliberately minimal; the game's look is simple, so we only support what the
// hardware does natively and drop the rest:
//  - every primitive type is assembled in software into independent
//    triangles/quads; lines become degenerate triangles (the DS draws those as
//    lines), fans/loops/strips are unrolled.
//  - alpha is per polygon on the DS, so each polygon takes its first vertex's
//    alpha. Alpha ~0 polygons are skipped (alpha 0 means wireframe on the DS).
//  - no filtering/mipmaps (hardware has none), no texture matrix effects,
//    no depth-test disable, no polygon offset: those flags are no-ops.
//  - REAL inputs are converted to fixed point once per vertex here; callers
//    that already have fixed-point data can be given an integer path later.

#include "aa_config.h"

#if !defined(DEDICATED) && defined(__NDS__)

#define DONTDOIT
#include "rRender.h"
#include "rNDSRender.h"

namespace
{

struct ndsVertex
{
    v16 x, y, z;
    t16 u, v;
    rgb color;
    u8  alpha; // 0..31
};

enum Prim { P_NONE, P_LINES, P_TRIS, P_QUADS, P_LINE_STRIP, P_LINE_LOOP,
            P_TRI_STRIP, P_QUAD_STRIP, P_TRI_FAN };

float s_worldScale   = 1.0f;
float s_vertexFactor = 4096.0f;   // (1 << 12) / s_worldScale
int   s_texW = 0, s_texH = 0;
int   s_polyCount = 0;

inline v16 toV16( float f )
{
    int i = static_cast< int >( f * s_vertexFactor );
    if ( i > 32767 )  i = 32767;
    if ( i < -32768 ) i = -32768;
    return static_cast< v16 >( i );
}

inline int to5( REAL c )
{
    int i = static_cast< int >( c * 31.0f + 0.5f );
    return i < 0 ? 0 : ( i > 31 ? 31 : i );
}

inline int toF32( REAL f )
{
    return static_cast< int >( f * 4096.0f );
}

class ndsRenderer: public rRenderer
{
public:
    ndsRenderer()
    : prim_( P_NONE ), count_( 0 ), total_( 0 ), u_( 0 ), v_( 0 ),
      color_( RGB15( 31, 31, 31 ) ), alpha_( 31 ),
      blend_( false ), cull_( false ), modelview_( true ), lastFmt_( 0xffffffff )
    {
        // blending is configured per polygon through POLY_ALPHA; keep the
        // hardware switch on and decide per polygon (see Emit)
        glEnable( GL_BLEND );
        glAlphaFunc( 1 );
    }

    virtual ~ndsRenderer() {}

    // ---------------- vertices ----------------

    virtual void Vertex( REAL x, REAL y )            { Push( x, y, 0 ); }
    virtual void Vertex( REAL x, REAL y, REAL z )    { Push( x, y, z ); }
    virtual void Vertex3( REAL *x )                  { Push( x[0], x[1], x[2] ); }
    virtual void Vertex( REAL x, REAL y, REAL z, REAL w )
    {
        if ( w > 0.0001f || w < -0.0001f )
        {
            REAL iw = 1.0f / w;
            Push( x * iw, y * iw, z * iw );
        }
        else
        {
            // point at infinity: push it as far out as the format allows
            REAL far = 32000.0f / s_vertexFactor;
            Push( x * far, y * far, z * far );
        }
    }

    virtual void TexCoord( REAL u, REAL v )                 { SetUV( u, v ); }
    virtual void TexCoord( REAL u, REAL v, REAL )           { SetUV( u, v ); }
    virtual void TexCoord( REAL u, REAL v, REAL, REAL )     { SetUV( u, v ); }

    virtual void Color( REAL r, REAL g, REAL b )
    {
        color_ = RGB15( to5( r ), to5( g ), to5( b ) );
        alpha_ = 31;
    }

    virtual void Color( REAL r, REAL g, REAL b, REAL a )
    {
        color_ = RGB15( to5( r ), to5( g ), to5( b ) );
        alpha_ = static_cast< u8 >( to5( a ) );
    }

    // ---------------- primitives ----------------

    virtual void End( bool force = true )
    {
        if ( prim_ == P_LINE_LOOP && total_ > 2 )
            EmitLine( last_, first_ );
        prim_ = P_NONE;
        count_ = total_ = 0;
    }

    virtual void BeginLines()          { Begin( P_LINES ); }
    virtual void BeginTriangles()      { Begin( P_TRIS ); }
    virtual void BeginQuads()          { Begin( P_QUADS ); }
    virtual void BeginLineStrip()      { Begin( P_LINE_STRIP ); }
    virtual void BeginLineLoop()       { Begin( P_LINE_LOOP ); }
    virtual void BeginTriangleStrip()  { Begin( P_TRI_STRIP ); }
    virtual void BeginQuadStrip()      { Begin( P_QUAD_STRIP ); }
    virtual void BeginTriangleFan()    { Begin( P_TRI_FAN ); }

    virtual void Line( REAL x1, REAL y1, REAL z1, REAL x2, REAL y2, REAL z2 )
    {
        Begin( P_LINES );
        Push( x1, y1, z1 );
        Push( x2, y2, z2 );
        End();
    }

    // ---------------- matrices ----------------

    virtual void ProjMatrix()  { End(); glMatrixMode( GL_PROJECTION ); modelview_ = false; }
    virtual void ModelMatrix() { End(); glMatrixMode( GL_MODELVIEW );  modelview_ = true; }
    virtual void TexMatrix()   { End(); glMatrixMode( GL_TEXTURE );    modelview_ = false; }

    virtual void PushMatrix()  { End(); glPushMatrix(); }
    virtual void PopMatrix()   { End(); glPopMatrix( 1 ); }
    virtual void IdentityMatrix() { End(); glLoadIdentity(); }

    virtual void MultMatrix( REAL mdata[4][4] )
    {
        End();
        // GL column-major memory order matches the DS's MTX_MULT_4x4 order
        m4x4 m;
        REAL const * src = &mdata[0][0];
        for ( int i = 0; i < 16; ++i )
            m.m[i] = toF32( src[i] );
        if ( modelview_ )
        {
            // translation column, see rNDSRender.h about the world scale
            REAL inv = 1.0f / s_worldScale;
            m.m[12] = toF32( mdata[3][0] * inv );
            m.m[13] = toF32( mdata[3][1] * inv );
            m.m[14] = toF32( mdata[3][2] * inv );
        }
        glMultMatrix4x4( &m );
    }

    virtual void ScaleMatrix( REAL f )
    {
        End();
        int s = toF32( f );
        glScalef32( s, s, s );
    }

    virtual void ScaleMatrix( REAL f1, REAL f2, REAL f3 )
    {
        End();
        glScalef32( toF32( f1 ), toF32( f2 ), toF32( f3 ) );
    }

    virtual void TranslateMatrix( REAL x, REAL y, REAL z )
    {
        End();
        REAL inv = modelview_ ? 1.0f / s_worldScale : 1.0f;
        glTranslatef32( toF32( x * inv ), toF32( y * inv ), toF32( z * inv ) );
    }

    virtual void ReallySetFlag( flag f, bool c )
    {
        switch ( f )
        {
        case BACKFACE_CULL: cull_ = c; break;
        case ALPHA_BLEND:   blend_ = c; break;
        case ALPHA_TEST:
            if ( c ) glEnable( GL_ALPHA_TEST ); else glDisable( GL_ALPHA_TEST );
            break;
        default: // DEPTH_TEST, SMOOTH_SHADE, Z_OFFSET: not supported, ignored
            break;
        }
    }

private:
    void Begin( Prim p )
    {
        if ( prim_ != P_NONE )
            End();
        prim_ = p;
        count_ = total_ = 0;
    }

    void SetUV( REAL u, REAL v )
    {
        u_ = static_cast< t16 >( u * static_cast< REAL >( s_texW << 4 ) );
        v_ = static_cast< t16 >( v * static_cast< REAL >( s_texH << 4 ) );
    }

    void Push( REAL x, REAL y, REAL z )
    {
        ndsVertex vx;
        vx.x = toV16( x ); vx.y = toV16( y ); vx.z = toV16( z );
        vx.u = u_; vx.v = v_;
        vx.color = color_;
        vx.alpha = alpha_;

        switch ( prim_ )
        {
        case P_LINES:
            buf_[count_++] = vx;
            if ( count_ == 2 ) { EmitLine( buf_[0], buf_[1] ); count_ = 0; }
            break;
        case P_TRIS:
            buf_[count_++] = vx;
            if ( count_ == 3 ) { Emit( GL_TRIANGLES, buf_[0], buf_[1], buf_[2], 0 ); count_ = 0; }
            break;
        case P_QUADS:
            buf_[count_++] = vx;
            if ( count_ == 4 ) { Emit( GL_QUADS, buf_[0], buf_[1], buf_[2], &buf_[3] ); count_ = 0; }
            break;
        case P_LINE_STRIP:
        case P_LINE_LOOP:
            if ( total_ == 0 ) first_ = vx;
            else               EmitLine( last_, vx );
            last_ = vx;
            break;
        case P_TRI_STRIP:
            if ( total_ >= 2 )
            {
                // keep winding consistent: odd triangles are flipped
                if ( total_ & 1 ) Emit( GL_TRIANGLES, buf_[1], buf_[0], vx, 0 );
                else              Emit( GL_TRIANGLES, buf_[0], buf_[1], vx, 0 );
            }
            buf_[0] = total_ >= 1 ? buf_[1] : vx;
            buf_[1] = vx;
            break;
        case P_QUAD_STRIP:
            // GL quad strip v0 v1 v2 v3 -> quad v0 v1 v3 v2
            // buf_[0], buf_[1]: previous pair; buf_[2]: first vertex of new pair
            if ( !( total_ & 1 ) )
                buf_[total_ == 0 ? 0 : 2] = vx;
            else if ( total_ == 1 )
                buf_[1] = vx;
            else
            {
                Emit( GL_QUADS, buf_[0], buf_[1], vx, &buf_[2] );
                buf_[0] = buf_[2];
                buf_[1] = vx;
            }
            break;
        case P_TRI_FAN:
            if ( total_ == 0 )      first_ = vx;
            else if ( total_ >= 2 ) Emit( GL_TRIANGLES, first_, last_, vx, 0 );
            last_ = vx;
            break;
        case P_NONE:
            break;
        }
        ++total_;
    }

    void EmitLine( ndsVertex const & a, ndsVertex const & b )
    {
        Emit( GL_TRIANGLES, a, b, b, 0 );
    }

    void Emit( GL_GLBEGIN_ENUM mode, ndsVertex const & a, ndsVertex const & b,
               ndsVertex const & c, ndsVertex const * d )
    {
        u32 alpha = blend_ ? a.alpha : 31;
        if ( alpha == 0 )
            return; // invisible; DS alpha 0 would draw wireframe instead

        // translucent polygons need an ID different from opaque ones that are
        // below them, otherwise the hardware won't blend
        u32 fmt = POLY_ALPHA( alpha ) | POLY_ID( alpha < 31 ? 1 : 0 )
                | ( cull_ ? POLY_CULL_BACK : POLY_CULL_NONE );
        if ( fmt != lastFmt_ )
        {
            glPolyFmt( fmt );
            lastFmt_ = fmt;
        }

        bool tex = s_texW > 0;
        glBegin( mode );
        Out( a, tex );
        Out( b, tex );
        Out( c, tex );
        if ( d )
            Out( *d, tex );
        glEnd();
        ++s_polyCount;
    }

    static void Out( ndsVertex const & v, bool tex )
    {
        glColor( v.color );
        if ( tex )
            glTexCoord2t16( v.u, v.v );
        glVertex3v16( v.x, v.y, v.z );
    }

    Prim      prim_;
    int       count_, total_;
    ndsVertex buf_[4], first_, last_;
    t16       u_, v_;
    rgb       color_;
    u8        alpha_;
    bool      blend_, cull_, modelview_;
    u32       lastFmt_;
};

} // namespace

void sr_ndsSetWorldScale( float scale )
{
    if ( renderer )
        renderer->End();
    s_worldScale = scale;
    s_vertexFactor = 4096.0f / scale;
}

float sr_ndsGetWorldScale()
{
    return s_worldScale;
}

void sr_ndsApplyWorldScaleToProjection()
{
    int s = toF32( s_worldScale );
    glScalef32( s, s, s );
}

void sr_ndsSetTexture( int width, int height )
{
    if ( renderer )
        renderer->End();
    s_texW = width;
    s_texH = height;
}

int sr_ndsPolygonCount()          { return s_polyCount; }
void sr_ndsResetPolygonCount()    { s_polyCount = 0; }

// same entry point as the GL backend so rScreen doesn't need to care
void sr_glRendererInit()
{
    new ndsRenderer;
}

#endif
