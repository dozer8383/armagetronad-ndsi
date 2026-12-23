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

// rRenderer backend for the Nintendo DS(i) 3D engine.
//
// Deliberately minimal; the game's look is simple, so we only support what the
// hardware does natively and drop the rest:
//  - every primitive type is assembled in software into independent
//    triangles/quads; lines become degenerate triangles (the DS draws those as
//    lines), fans/loops/strips are unrolled.
//  - alpha is per polygon on the DS, so each polygon takes its first vertex's
//    alpha. Alpha ~0 polygons are skipped (alpha 0 means wireframe on the DS).
//  - no filtering/mipmaps (hardware has none), no depth-test disable, no
//    polygon offset: those flags are no-ops.
//
// All output goes through one command sink: either written straight to the
// geometry engine's command ports, or recorded as packed GXFIFO commands into
// a display list. Recording converts REAL to fixed point once; replaying a
// list is a plain word copy into GXFIFO with no float math, which is what
// makes static geometry (rim walls, laid cycle walls, models) cheap.

#include "aa_config.h"

#if !defined(DEDICATED) && defined(__NDS__)

#define DONTDOIT
#include "rRender.h"
#include "rNDSRender.h"
#include "rNDSProfile.h"

#include <vector>

namespace
{

typedef rNDSVertex ndsVertex;

enum Prim { P_NONE, P_LINES, P_TRIS, P_QUADS, P_LINE_STRIP, P_LINE_LOOP,
            P_TRI_STRIP, P_QUAD_STRIP, P_TRI_FAN };

float s_worldScale   = 1.0f;
float s_vertexFactor = 4096.0f;   // (1 << 12) / s_worldScale
int   s_vertexFactorFixed = 4096 << 16; // the same in 16.16, for sr_ndsLineFixed
float s_arenaScale   = 1.0f;      // scale for 3D passes (sr_ndsSetArenaScale)

// the world scale belongs to the projection: 3D (rViewport::Perspective)
// uses the arena scale, anything else (2D overlays, menus) 1. Projection
// push/pop saves and restores it with the matrix.
//
// The hardware projection stack has a single entry, and the game nests
// projection pushes (name labels over cycles -> cockpit), so the stack is
// done in software: push reads the projection back (the clip matrix with an
// identity modelview), pop loads it again.
struct ndsSavedProjection
{
    s32   m[16];
    float worldScale;
};
ndsSavedProjection s_projStack[8];
int s_projDepth = 0;

void SetWorldScaleRaw( float scale )
{
    s_worldScale = scale;
    s_vertexFactor = 4096.0f / scale;
    s_vertexFactorFixed = static_cast< int >( s_vertexFactor * 65536.0f );
}

// texture state: what is bound and whether texturing is on
int   s_texW = 0, s_texH = 0;
u32   s_texParam = 0, s_palParam = 0;
bool  s_texEnabled = false;
inline bool TexturingActive() { return s_texEnabled && s_texParam != 0; }
int   s_polyCount = 0;
int   s_depthLayer = 0;

const u32 NO_STATE = 0xffffffff;

const u32 CMD_MTX_MODE  = REG2ID( MATRIX_CONTROL );
const u32 CMD_MTX_PUSH  = REG2ID( MATRIX_PUSH );
const u32 CMD_MTX_POP   = REG2ID( MATRIX_POP );
const u32 CMD_MTX_IDENT = REG2ID( MATRIX_IDENTITY );
const u32 CMD_MTX_MULT  = REG2ID( MATRIX_MULT4x4 );
const u32 CMD_MTX_SCALE = REG2ID( MATRIX_SCALE );
const u32 CMD_MTX_TRANS = REG2ID( MATRIX_TRANSLATE );
const u32 CMD_MTX_LOAD4 = REG2ID( MATRIX_LOAD4x4 );

inline v16 toV16( float f )
{
    int i = static_cast< int >( f * s_vertexFactor );
    if ( i > 32767 )  i = 32767;
    if ( i < -32768 ) i = -32768;
    return static_cast< v16 >( i );
}

// the same for 16.16 fixed point
inline v16 toV16Fixed( int f )
{
    int i = static_cast< int >( ( static_cast< long long >( f ) * s_vertexFactorFixed ) >> 32 );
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

// one recorded display list
struct ndsList
{
    std::vector< u32 > words; // complete packed GXFIFO command stream
    bool  used;
    bool  changesMode;        // contains matrix mode switches
    bool  modelviewAtEnd;
    float worldScale;         // scale the geometry was converted with
    int   polys;              // polygons in the list, for the budget counter
    int   layers;             // depth layers in the list (see Emit)
    bool  changesTexture;     // contains texture binds

    ndsList(): used( false ), changesMode( false ), modelviewAtEnd( true ), worldScale( 1 ), polys( 0 ), layers( 0 ), changesTexture( false ) {}
};

std::vector< ndsList > s_lists; // index = id - 1

// packs commands 4 per word, their parameters following, as GXFIFO wants them
class Packer
{
public:
    Packer(): out_( 0 ), slot_( 0 ), word_( 0 ), param_( false ) {}

    void Start( std::vector< u32 > * out ) { out_ = out; slot_ = 0; }

    void Cmd( u32 id )
    {
        if ( slot_ == 4 )
            Close();
        if ( slot_ == 0 )
        {
            word_ = out_->size();
            out_->push_back( 0 );
            param_ = false;
        }
        ( *out_ )[word_] |= id << ( slot_ * 8 );
        ++slot_;
    }

    void Param( u32 p ) { out_->push_back( p ); param_ = true; }

    void Close()
    {
        // a command word with only parameterless commands gets a dummy
        // parameter; if the hardware doesn't want it, a 0 word is 4 NOPs
        if ( slot_ > 0 && !param_ )
            out_->push_back( 0 );
        slot_ = 0;
    }

private:
    std::vector< u32 > * out_;
    int    slot_;
    size_t word_;
    bool   param_;
};

class ndsRenderer;
ndsRenderer * s_nds = 0;

class ndsRenderer: public rRenderer
{
public:
    ndsRenderer()
    : prim_( P_NONE ), count_( 0 ), total_( 0 ), u_( 0 ), v_( 0 ),
      color_( RGB15( 31, 31, 31 ) ), alpha_( 31 ),
      blend_( false ), cull_( false ), modelview_( true ), projection_( false ), depthTest_( true ),
      recording_( 0 ), recList_( 0 ),
      batchMode_( NO_STATE ), lastFmt_( NO_STATE ), lastColor_( NO_STATE ),
      savedFmt_( NO_STATE ), savedModelview_( true )
    {
        s_nds = this;
        // blending is decided per polygon through POLY_ALPHA; keep the
        // hardware switch on (see Emit)
        // (parentheses: the raw libnds functions, not the rNDSGLCompat.h macros)
        (glEnable)( GL_BLEND );
        (glEnable)( GL_TEXTURE_2D ); // texturing is decided by TEXIMAGE_PARAM
        (glAlphaFunc)( 1 );
    }

    virtual ~ndsRenderer() { if ( s_nds == this ) s_nds = 0; }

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
        if ( force )
            CloseBatch();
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

    // see sr_ndsLineFixed
    void LineFixed( int const a[3], int const b[3] )
    {
        if ( prim_ != P_LINES )
            Begin( P_LINES );
        ndsVertex va, vb;
        va.x = toV16Fixed( a[0] ); va.y = toV16Fixed( a[1] ); va.z = toV16Fixed( a[2] );
        vb.x = toV16Fixed( b[0] ); vb.y = toV16Fixed( b[1] ); vb.z = toV16Fixed( b[2] );
        va.u = vb.u = u_; va.v = vb.v = v_;
        va.color = vb.color = color_;
        va.alpha = vb.alpha = alpha_;
        EmitLine( va, vb );
    }

    // see sr_ndsBeginPacked
    void BeginPacked( bool quads, int alpha, bool texture )
    {
        End();
        // (without touching the state the game sees, see PackedDone)
        Cmd1( FIFO_TEX_FORMAT, texture ? s_texParam : 0 );
        if ( texture )
            Cmd1( FIFO_PAL_FORMAT, s_palParam );
        u32 const fmt = POLY_ALPHA( alpha ) | POLY_ID( alpha == 31 ? 0 : 1 ) | POLY_CULL_NONE;
        if ( fmt != lastFmt_ )
        {
            Cmd1( FIFO_POLY_FORMAT, fmt );
            lastFmt_ = fmt;
        }
        batchMode_ = quads ? GL_QUADS : GL_TRIANGLES;
        Cmd1( FIFO_BEGIN, batchMode_ );
    }

    void EndPacked( int polygons )
    {
        s_polyCount += polygons;
        CloseBatch();
    }

    void GetColor( unsigned short & color, unsigned char & alpha ) const { color = color_; alpha = alpha_; }
    bool ModelviewActive() const { return modelview_; }

    // see sr_ndsDrawLines, sr_ndsDrawQuads
    void DrawPrepared( ndsVertex const * v, int count, bool quads )
    {
        End( false );
        for ( ; count > 0; --count )
        {
            if ( quads )
            {
                Emit( GL_QUADS, v[0], v[1], v[2], v + 3 );
                v += 4;
            }
            else
            {
                EmitLine( v[0], v[1] );
                v += 2;
            }
        }
        End();
    }

    // ---------------- matrices ----------------

    virtual void ProjMatrix()  { MatrixMode( GL_PROJECTION ); }
    virtual void ModelMatrix() { MatrixMode( GL_MODELVIEW ); }
    virtual void TexMatrix()   { MatrixMode( GL_TEXTURE ); }

    virtual void PushMatrix()
    {
        End();
        if ( projection_ && !recording_ )
        {
            if ( s_projDepth < 8 )
            {
                ndsSavedProjection & saved = s_projStack[s_projDepth++];
                saved.worldScale = s_worldScale;
                // clip = projection * modelview; make the modelview identity
                Port( CMD_MTX_MODE ) = GL_MODELVIEW;
                Port( CMD_MTX_PUSH ) = 0;
                Port( CMD_MTX_IDENT ) = 0;
                {
                    NDS_POLYS( NDS_POLY_GPUWAIT );
                    while ( GFX_STATUS & ( 1 << 27 ) )
                        ;
                }
                for ( int i = 0; i < 16; ++i )
                    saved.m[i] = MATRIX_READ_CLIP[i];
                Port( CMD_MTX_POP ) = 1;
                Port( CMD_MTX_MODE ) = GL_PROJECTION;
            }
            return;
        }
        Cmd0( CMD_MTX_PUSH );
    }
    virtual void PopMatrix()
    {
        End();
        if ( projection_ && !recording_ )
        {
            if ( s_projDepth > 0 )
            {
                ndsSavedProjection const & saved = s_projStack[--s_projDepth];
                vu32 & port = Port( CMD_MTX_LOAD4 );
                for ( int i = 0; i < 16; ++i )
                    port = u32( saved.m[i] );
                SetWorldScaleRaw( saved.worldScale );
            }
            return;
        }
        Cmd1( CMD_MTX_POP, 1 );
    }
    virtual void IdentityMatrix()
    {
        End();
        Cmd0( CMD_MTX_IDENT );
        // a fresh projection is 2D until Perspective() says otherwise
        if ( projection_ && !recording_ )
            SetWorldScaleRaw( 1.0f );
    }

    virtual void MultMatrix( REAL mdata[4][4] )
    {
        End();
        // GL column-major memory order matches the DS's MTX_MULT_4x4 order
        u32 m[16];
        REAL const * src = &mdata[0][0];
        for ( int i = 0; i < 16; ++i )
            m[i] = toF32( src[i] );
        if ( modelview_ )
        {
            // translation column, see rNDSRender.h about the world scale
            REAL inv = 1.0f / s_worldScale;
            m[12] = toF32( mdata[3][0] * inv );
            m[13] = toF32( mdata[3][1] * inv );
            m[14] = toF32( mdata[3][2] * inv );
        }
        CmdN( CMD_MTX_MULT, m, 16 );
    }

    virtual void ScaleMatrix( REAL f )
    {
        ScaleMatrix( f, f, f );
    }

    virtual void ScaleMatrix( REAL f1, REAL f2, REAL f3 )
    {
        End();
        u32 p[3] = { u32( toF32( f1 ) ), u32( toF32( f2 ) ), u32( toF32( f3 ) ) };
        CmdN( CMD_MTX_SCALE, p, 3 );
    }

    virtual void TranslateMatrix( REAL x, REAL y, REAL z )
    {
        End();
        REAL inv = modelview_ ? 1.0f / s_worldScale : 1.0f;
        u32 p[3] = { u32( toF32( x * inv ) ), u32( toF32( y * inv ) ), u32( toF32( z * inv ) ) };
        CmdN( CMD_MTX_TRANS, p, 3 );
    }

    virtual void ReallySetFlag( flag f, bool c )
    {
        switch ( f )
        {
        case BACKFACE_CULL: cull_ = c; break;
        case ALPHA_BLEND:   blend_ = c; break;
        case ALPHA_TEST:
            if ( c ) (glEnable)( GL_ALPHA_TEST ); else (glDisable)( GL_ALPHA_TEST );
            break;
        case DEPTH_TEST:
            // the DS always depth-tests; see s_depthLayer
            End();
            depthTest_ = c;
            break;
        default: // SMOOTH_SHADE, Z_OFFSET: not supported, ignored
            break;
        }
    }

    // ---------------- display lists ----------------

    bool IsRecording() const { return recording_ != 0; }

    void TextureChanged()
    {
        ApplyTexture();
        if ( recList_ )
            recList_->changesTexture = true;
    }

    void StartRecording( ndsList & list )
    {
        End();
        savedFmt_ = lastFmt_;
        savedModelview_ = modelview_;

        list.words.clear();
        list.changesMode = false;
        list.changesTexture = false;
        list.worldScale = s_worldScale;
        recPolyStart_ = s_polyCount;
        savedDepthLayer_ = s_depthLayer;
        s_depthLayer = 0;
        recList_ = &list;
        recording_ = &list.words;
        packer_.Start( recording_ );
        lastFmt_ = NO_STATE;
    }

    void StopRecording()
    {
        End();
        packer_.Close();
        recList_->modelviewAtEnd = modelview_;
        recList_->polys = s_polyCount - recPolyStart_;
        s_polyCount = recPolyStart_; // recording doesn't draw
        recList_->layers = s_depthLayer;
        s_depthLayer = savedDepthLayer_;
        recording_ = 0;
        recList_ = 0;

        // nothing was executed while recording: restore the live state
        lastFmt_ = savedFmt_;
        modelview_ = savedModelview_;
    }

    // sends the current texture state; TEXIMAGE_PARAM 0 = untextured
    void ApplyTexture()
    {
        End();
        Cmd1( FIFO_TEX_FORMAT, TexturingActive() ? s_texParam : 0 );
        if ( TexturingActive() )
            Cmd1( FIFO_PAL_FORMAT, s_palParam );
    }

    void Replay( ndsList const & list )
    {
        End();
        if ( recording_ )
        {
            // nested call while recording: inline the other list
            packer_.Close();
            recording_->insert( recording_->end(), list.words.begin(), list.words.end() );
            recList_->changesMode |= list.changesMode;
            recList_->changesTexture |= list.changesTexture;
        }
        else
        {
            // 2D polygons were recorded with depth layers from 0 on: move them
            // in front of everything drawn before them in this frame
            bool const shift = list.layers > 0 && s_depthLayer > 0 && modelview_ && !list.changesMode;
            if ( shift )
            {
                Port( CMD_MTX_PUSH ) = 0;
                vu32 & port = Port( CMD_MTX_TRANS );
                port = 0;
                port = 0;
                port = u32( -s_depthLayer );
            }
            u32 const * w = &list.words[0];
            for ( size_t i = list.words.size(); i > 0; --i )
                GFX_FIFO = *w++;
            if ( shift )
                Port( CMD_MTX_POP ) = 1;
            s_depthLayer += list.layers;
        }
        s_polyCount += list.polys;
        lastFmt_ = NO_STATE;
        if ( list.changesTexture )
            ApplyTexture(); // the list left its own texture bound
        if ( list.changesMode )
            modelview_ = list.modelviewAtEnd;
    }

private:
    // ---------------- command sink ----------------

    static vu32 & Port( u32 id ) { return *reinterpret_cast< vu32 * >( 0x04000400 + id * 4 ); }

    void Cmd0( u32 id )
    {
        if ( recording_ ) packer_.Cmd( id );
        else              Port( id ) = 0;
    }

    void Cmd1( u32 id, u32 p )
    {
        if ( recording_ ) { packer_.Cmd( id ); packer_.Param( p ); }
        else              Port( id ) = p;
    }

    void Cmd2( u32 id, u32 p0, u32 p1 )
    {
        if ( recording_ ) { packer_.Cmd( id ); packer_.Param( p0 ); packer_.Param( p1 ); }
        else              { vu32 & port = Port( id ); port = p0; port = p1; }
    }

    void CmdN( u32 id, u32 const * p, int n )
    {
        if ( recording_ )
        {
            packer_.Cmd( id );
            for ( int i = 0; i < n; ++i ) packer_.Param( p[i] );
        }
        else
        {
            vu32 & port = Port( id );
            for ( int i = 0; i < n; ++i ) port = p[i];
        }
    }

    void MatrixMode( u32 mode )
    {
        End();
        Cmd1( CMD_MTX_MODE, mode );
        modelview_ = ( mode == GL_MODELVIEW );
        projection_ = ( mode == GL_PROJECTION );
        if ( recList_ )
            recList_->changesMode = true;
    }

    // ---------------- primitive assembly ----------------

    void Begin( Prim p )
    {
        if ( prim_ != P_NONE )
            End( false );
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

    void CloseBatch()
    {
        if ( batchMode_ != NO_STATE )
        {
            Cmd0( FIFO_END );
            batchMode_ = NO_STATE;
        }
        lastColor_ = NO_STATE;
    }

    void Emit( u32 mode, ndsVertex const & a, ndsVertex const & b,
               ndsVertex const & c, ndsVertex const * d )
    {
        u32 alpha = blend_ ? a.alpha : 31;
        if ( alpha == 0 )
            return; // invisible; DS alpha 0 would draw wireframe instead

        // translucent polygons need an ID different from what is below them,
        // otherwise the hardware won't blend: 0 is opaque, 2 is for letters,
        // which may have a translucent box below them (names in dark colors)
        u32 fmt = POLY_ALPHA( alpha )
                | POLY_ID( alpha == 31 ? 0 : ( s_worldScale == 1.0f && TexturingActive() ) ? 2 : 1 )
                | ( cull_ ? POLY_CULL_BACK : POLY_CULL_NONE );

        // the polygon format is latched at BEGIN, so a change needs a new batch
        if ( fmt != lastFmt_ || mode != batchMode_ )
        {
            CloseBatch();
            if ( fmt != lastFmt_ )
            {
                Cmd1( FIFO_POLY_FORMAT, fmt );
                lastFmt_ = fmt;
            }
            Cmd1( FIFO_BEGIN, mode );
            batchMode_ = mode;
        }

        // depth test off (2D overlays): the hardware still tests "less", so
        // equal-z quads drawn later would be rejected. Move every polygon one
        // v16 step nearer than the previous one (painter's order, like GL2D).
        // Only in 2D passes (world scale 1): in 3D, z is a world axis, and a
        // 2D overlay drawn mid-scene (names over cycles) that leaves the depth
        // test off would sink the following geometry (cycle walls) further
        // with every polygon.
        int zBias = ( depthTest_ || s_worldScale != 1.0f ) ? 0 : ++s_depthLayer;

        bool tex = TexturingActive();
        Out( a, tex, zBias );
        Out( b, tex, zBias );
        Out( c, tex, zBias );
        if ( d )
            Out( *d, tex, zBias );
        ++s_polyCount;
    }

    void Out( ndsVertex const & v, bool tex, int zBias )
    {
        if ( v.color != lastColor_ )
        {
            Cmd1( FIFO_COLOR, v.color );
            lastColor_ = v.color;
        }
        if ( tex )
            Cmd1( FIFO_TEX_COORD, TEXTURE_PACK( v.u, v.v ) );
        int z = v.z - zBias;
        if ( z < -32768 ) z = -32768;
        Cmd2( FIFO_VERTEX16, VERTEX_PACK( v.x, v.y ), static_cast< u16 >( z ) );
    }

    Prim      prim_;
    int       count_, total_;
    ndsVertex buf_[4], first_, last_;
    t16       u_, v_;
    rgb       color_;
    u8        alpha_;
    bool      blend_, cull_, modelview_, projection_, depthTest_;

    std::vector< u32 > * recording_;
    ndsList * recList_;
    Packer    packer_;
    u32       batchMode_, lastFmt_, lastColor_;
    u32       savedFmt_;
    bool      savedModelview_;
    int       recPolyStart_ = 0;
    int       savedDepthLayer_ = 0;
};

ndsList * GetList( GLuint id )
{
    if ( id == 0 || id > s_lists.size() || !s_lists[id - 1].used )
        return 0;
    return &s_lists[id - 1];
}

} // namespace

void sr_ndsSetWorldScale( float scale )
{
    if ( renderer )
        renderer->End();
    SetWorldScaleRaw( scale );
}

void sr_ndsSetArenaScale( float scale )
{
    s_arenaScale = scale;
}

void sr_ndsBeginPerspective()
{
    sr_ndsSetWorldScale( s_arenaScale );
}

float sr_ndsGetWorldScale()
{
    return s_worldScale;
}

void sr_ndsApplyWorldScaleToProjection()
{
    if ( renderer )
        renderer->ScaleMatrix( s_worldScale );
}

void sr_ndsBindTexture( unsigned int texParam, unsigned int palParam, int width, int height )
{
    s_texParam = texParam;
    s_palParam = palParam;
    s_texW = width;
    s_texH = height;
    if ( s_nds )
        s_nds->TextureChanged();
}

void sr_ndsEnableTexturing( bool enable )
{
    s_texEnabled = enable;
    if ( s_nds )
        s_nds->TextureChanged();
}

void sr_ndsLineFixed( int const a[3], int const b[3] )
{
    if ( s_nds )
        s_nds->LineFixed( a, b );
}

int sr_ndsVertexFactorFixed()
{
    return s_vertexFactorFixed;
}

void sr_ndsTextureSize( int & width, int & height )
{
    width = s_texW;
    height = s_texH;
}

void sr_ndsDrawLines( rNDSVertex const * vertices, int lines )
{
    if ( s_nds )
        s_nds->DrawPrepared( vertices, lines, false );
}

void sr_ndsDrawQuads( rNDSVertex const * vertices, int quads )
{
    if ( s_nds )
        s_nds->DrawPrepared( vertices, quads, true );
}

void sr_ndsGetColor( unsigned short & color, unsigned char & alpha )
{
    color = 0x7fff;
    alpha = 31;
    if ( s_nds )
        s_nds->GetColor( color, alpha );
}

bool sr_ndsModelviewActive()
{
    return s_nds && s_nds->ModelviewActive();
}

int sr_ndsPolygonCount()          { return s_polyCount; }
void sr_ndsResetPolygonCount()    { s_polyCount = 0; }
static unsigned int s_frame = 0;
void sr_ndsNewFrame()             { s_polyCount = 0; s_depthLayer = 0; ++s_frame; }
unsigned int sr_ndsFrame()        { return s_frame; }

void sr_ndsBeginPacked( bool quads, int alpha, bool texture )
{
    if ( s_nds )
        s_nds->BeginPacked( quads, alpha, texture );
}

void sr_ndsPackedDone()
{
    if ( s_nds )
        s_nds->ApplyTexture();
}

void sr_ndsEndPacked( int polygons )
{
    if ( s_nds )
        s_nds->EndPacked( polygons );
}

bool sr_ndsClipMatrix( int m[16] )
{
    if ( !s_nds || s_nds->IsRecording() )
        return false;
    s_nds->End();
    {
        NDS_POLYS( NDS_POLY_GPUWAIT );
        while ( GFX_STATUS & GFX_STATUS_BUSY )
            ;
    }
    for ( int i = 0; i < 16; ++i )
        m[i] = MATRIX_READ_CLIP[i];
    return true;
}

GLuint sr_ndsGenList()
{
    for ( size_t i = 0; i < s_lists.size(); ++i )
        if ( !s_lists[i].used )
        {
            s_lists[i].used = true;
            return i + 1;
        }
    s_lists.push_back( ndsList() );
    s_lists.back().used = true;
    return s_lists.size();
}

void sr_ndsDeleteList( GLuint id )
{
    ndsList * list = GetList( id );
    if ( list )
    {
        std::vector< u32 >().swap( list->words ); // actually release the memory
        list->used = false;
    }
}

void sr_ndsNewList( GLuint id )
{
    ndsList * list = GetList( id );
    if ( list && s_nds && !s_nds->IsRecording() )
        s_nds->StartRecording( *list );
}

void sr_ndsEndList()
{
    if ( s_nds && s_nds->IsRecording() )
        s_nds->StopRecording();
}

void sr_ndsCallList( GLuint id )
{
    ndsList * list = GetList( id );
    if ( list && s_nds && !list->words.empty() )
        s_nds->Replay( *list );
}

bool sr_ndsListUsable( GLuint id )
{
    // geometry was converted with the world scale active while recording
    ndsList * list = GetList( id );
    return !list || list->worldScale == s_worldScale;
}

unsigned int sr_ndsListWords( GLuint id )
{
    ndsList * list = GetList( id );
    return list ? list->words.size() : 0;
}

// ---- desktop GL compatibility (rNDSGLCompat.h): route into the renderer ----

void sr_ndsColor( float r, float g, float b, float a )
{
    if ( renderer ) renderer->Color( r, g, b, a );
}

void sr_ndsVertex( float x, float y, float z, float w )
{
    if ( renderer ) renderer->Vertex( x, y, z, w );
}

void sr_ndsTexCoord( float u, float v )
{
    if ( renderer ) renderer->TexCoord( u, v );
}

void sr_ndsBegin( GLenum mode )
{
    if ( !renderer )
        return;
    switch ( mode )
    {
    case GL_TRIANGLES:      renderer->BeginTriangles(); break;
    case GL_QUADS:          renderer->BeginQuads(); break;
    case GL_TRIANGLE_STRIP: renderer->BeginTriangleStrip(); break;
    case GL_QUAD_STRIP:     renderer->BeginQuadStrip(); break;
    case GL_LINES:          renderer->BeginLines(); break;
    case GL_LINE_STRIP:     renderer->BeginLineStrip(); break;
    case GL_LINE_LOOP:      renderer->BeginLineLoop(); break;
    case GL_TRIANGLE_FAN:
    case GL_POLYGON:        renderer->BeginTriangleFan(); break; // convex only, as in GL
    default:                renderer->End(); break; // points: not drawn
    }
}

void sr_ndsEnd()
{
    if ( renderer ) renderer->End();
}

void sr_ndsRect( float x1, float y1, float x2, float y2 )
{
    if ( !renderer )
        return;
    renderer->BeginQuads();
    renderer->Vertex( x1, y1 );
    renderer->Vertex( x2, y1 );
    renderer->Vertex( x2, y2 );
    renderer->Vertex( x1, y2 );
    renderer->End();
}

void sr_ndsMatrixMode( GLenum mode )
{
    if ( !renderer )
        return;
    switch ( mode )
    {
    case GL_PROJECTION: renderer->ProjMatrix(); break;
    case GL_MODELVIEW:  renderer->ModelMatrix(); break;
    case GL_TEXTURE:    renderer->TexMatrix(); break;
    default: break;
    }
}

void sr_ndsEnable( int cap, bool enable )
{
    if ( renderer )
    {
        if ( cap & GL_CULL_FACE )
            renderer->SetFlag( rRenderer::BACKFACE_CULL, enable );
        if ( cap & GL_BLEND )
            renderer->SetFlag( rRenderer::ALPHA_BLEND, enable );
        if ( cap & GL_DEPTH_TEST )
            renderer->SetFlag( rRenderer::DEPTH_TEST, enable );
    }

    if ( cap & GL_TEXTURE_2D )
        sr_ndsEnableTexturing( enable );

    // DS control bits; the blend and texture bits stay on, both are decided
    // per polygon
    int hw = cap & 0x00ffffff & ~( GL_BLEND | GL_TEXTURE_2D );
    if ( hw )
    {
        if ( enable ) (glEnable)( hw );
        else          (glDisable)( hw );
    }
}

void sr_ndsViewport( int x, int y, int w, int h )
{
    // both GL and the DS count y from the bottom; the DS wants corners
    int x2 = x + w - 1, y2 = y + h - 1;
    if ( x < 0 ) x = 0;
    if ( y < 0 ) y = 0;
    if ( x2 > 255 ) x2 = 255;
    if ( y2 > 191 ) y2 = 191;
    (glViewport)( x, y, x2, y2 );
}

void sr_ndsGetMatrix( GLenum pname, float * m )
{
    // The DS can only read back the combined clip matrix (projection *
    // modelview). It is reported as the projection, with an identity
    // modelview, so code computing projection * modelview * v gets the
    // right result. (The world scale cancels out in the product.)
    for ( int i = 0; i < 16; ++i )
        m[i] = ( i % 5 == 0 ) ? 1.0f : 0.0f;

    if ( pname != GL_PROJECTION_MATRIX || !s_nds || s_nds->IsRecording() )
        return;

    s_nds->End();
    {
        NDS_POLYS( NDS_POLY_GPUWAIT );
        while ( GFX_STATUS & GFX_STATUS_BUSY )
            ;
    }
    for ( int i = 0; i < 16; ++i )
        m[i] = MATRIX_READ_CLIP[i] * ( 1.0f / 4096 );
}

void sr_ndsClipOrigin( int & x, int & y, int & w )
{
    x = y = 0;
    w = -1;
    if ( !s_nds || s_nds->IsRecording() )
        return;
    s_nds->End();
    {
        NDS_POLYS( NDS_POLY_GPUWAIT );
        while ( GFX_STATUS & GFX_STATUS_BUSY )
            ;
    }
    x = MATRIX_READ_CLIP[12];
    y = MATRIX_READ_CLIP[13];
    w = MATRIX_READ_CLIP[15];
}

void sr_ndsLoadIdentity()                          { if ( renderer ) renderer->IdentityMatrix(); }
void sr_ndsTranslate( float x, float y, float z )  { if ( renderer ) renderer->TranslateMatrix( x, y, z ); }
void sr_ndsScale( float x, float y, float z )      { if ( renderer ) renderer->ScaleMatrix( x, y, z ); }
void sr_ndsPushMatrix()                            { if ( renderer ) renderer->PushMatrix(); }
void sr_ndsPopMatrix()                             { if ( renderer ) renderer->PopMatrix(); }

void sr_ndsMultMatrix( float const * m )
{
    if ( !renderer )
        return;
    REAL mdata[4][4];
    for ( int i = 0; i < 16; ++i )
        mdata[i / 4][i % 4] = m[i];
    renderer->MultMatrix( mdata );
}

// same entry point as the GL backend so rScreen doesn't need to care
void sr_glRendererInit()
{
    new ndsRenderer;
}

#endif
