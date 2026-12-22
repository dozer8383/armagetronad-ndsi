/* Nintendo DS(i) port: sqrtf() on the hardware square root unit, in ITCM.
 *
 * Replaces the library's, which goes through the software double sqrt()
 * (linked with --wrap=sqrtf: the library's object has other functions we need).
 * Correctly rounded like that one, so the results are the same (compared on the
 * PC for all mantissas, all denormals and a sample of all exponents). Not for
 * interrupt handlers: they'd disturb a calculation in progress.
 */
#include <nds.h>
#include <stdint.h>

float __wrap_sqrtf( float x )
{
    union { float f; uint32_t u; } v = { x };
    int exponent = v.u >> 23; /* (with the sign) */
    uint32_t mantissa = v.u & 0x7fffff;

    if ( exponent == 0 )
    {
        if ( mantissa == 0 )
            return x;
        int shift = __builtin_clz( mantissa ) - 8;
        mantissa <<= shift;
        exponent = 1 - shift;
    }
    else if ( exponent >= 255 )
    {
        if ( v.u == 0x7f800000 || v.u == 0x80000000 )
            return x; /* infinity, -0 */
        v.u = 0x7fc00000;
        return v.f;
    }
    else
        mantissa |= 0x800000;

    exponent -= 127;
    mantissa <<= exponent & 1;

    /* the root of mantissa * 2^25 has 25 bits: one more than needed, for rounding
       (there are no ties) */
    REG_SQRTCNT = SQRT_64;
    REG_SQRT_PARAM = (int64_t)( (uint64_t)mantissa << 25 );
    while ( REG_SQRTCNT & SQRT_BUSY )
        ;
    v.u = ( (uint32_t)( ( exponent >> 1 ) + 126 ) << 23 ) + ( ( REG_SQRT_RESULT + 1 ) >> 1 );
    return v.f;
}
