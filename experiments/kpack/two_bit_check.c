/** \file two_bit_check.c
 * \brief Verify the experimental two-bit format and fused PREVIOUS predictor.
 */
#include "two_bit.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xrif.h>

/// Compare with standard XRIF differences and a per-field reference independent of the bit transpose.
static bool check( size_t width, size_t height, size_t frames )
{
    size_t frame = width * height, n = frame * frames, stride = ( n + 3 ) / 4;
    xrif_t id;
    if( xrif_new( &id ) )
        return false;
    uint16_t      *original = malloc( n * 2 ), *raw = malloc( n * 2 );
    unsigned char *expected = calloc( 8, stride ), *packed = malloc( 8 * stride );
    bool           ok = false;
    if( !original || !raw || !expected || !packed ||
        xrif_set_size( id, width, height, 1, frames, XRIF_TYPECODE_INT16 ) ||
        xrif_configure( id, XRIF_DIFFERENCE_PREVIOUS, XRIF_REORDER_BYTEPACK_RENIBBLE, XRIF_COMPRESS_LZ4 ) ||
        xrif_set_omp_parallel( id, 0 ) || xrif_allocate_raw( id ) )
        goto done;
    for( size_t i = 0; i < n; ++i )
    {
        // A 32-pixel plane sweeps every possible temporal residual in every lane.
        uint16_t delta = (uint16_t)( ( i % frame ) * 7919u + i / frame + 32768u );
        original[i]    = i < frame ? delta : original[i - frame] + delta;
    }
    memcpy( xrif_raw_buffer( id ), original, 2 * n );
    if( xrif_difference( id ) )
        goto done;
    const int16_t *diff = (const int16_t *)xrif_raw_buffer( id );
    for( size_t i = 0; i < n; ++i )
    {
        int      v    = diff[i];
        uint16_t code = (uint16_t)( 2 * abs( v ) + ( v < 0 ) );
        for( unsigned plane = 0; plane < 8; ++plane )
            expected[plane * stride + i / 4] |= ( ( code >> ( 2 * plane ) ) & 3u ) << ( 6 - 2 * ( i % 4 ) );
    }
    for( int vector = 0; vector <= have_avx2(); ++vector )
    {
        memcpy( raw, original, n * 2 );
        memset( packed, 0xa5, 8 * stride );
        two_bit( raw, packed, width, frame, n, false, vector );
        if( memcmp( expected, packed, 8 * stride ) || memcmp( raw, original, 2 * n ) )
            goto done;
        if( n % 4 )
            for( unsigned plane = 1; plane <= 8; ++plane )
                packed[plane * stride - 1] |= ( 1u << ( 8 - 2 * ( n % 4 ) ) ) - 1;
        memset( raw, 0x5a, n * 2 );
        two_bit( raw, packed, width, frame, n, true, vector );
        if( memcmp( original, raw, n * 2 ) )
            goto done;
    }
    ok = true;
done:
    free( original );
    free( raw );
    free( expected );
    free( packed );
    return xrif_delete( id ) == XRIF_NOERROR && ok;
}

/// Exercise spatial, temporal, odd-stride and partial-vector boundaries.
int main( void )
{
    printf( "Testing portable%s\n", have_avx2() ? " and AVX2" : "" );
    for( size_t w = 1; w <= 67; ++w )
        for( size_t f = 1; f <= 5; ++f )
            if( !check( w, 1, f ) || !check( w, 3, f ) )
            {
                fprintf( stderr, "Two-bit mismatch at width %zu, frames %zu\n", w, f );
                return EXIT_FAILURE;
            }
    return check( 8, 4, 65537 ) && check( 120, 120, 3 ) ? EXIT_SUCCESS : EXIT_FAILURE;
}
