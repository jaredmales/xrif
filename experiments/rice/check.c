/** \file check.c
 * \brief Cross-check the experimental codec against the vendored Rice stream.
 */
#include "../../benchmarks/rice_codec.h"
#include "../../src/optimized_ricecomp.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/// Compare exact streams, cross-decode and reject incomplete final bytes.
static int check( short *pixels, int count, int selector )
{
    unsigned char  ref[2066], trial[2066];
    unsigned short out[1024];
    int            capacity = 2 + 2 * count + ( count + 63 ) / 64;
    int            size     = bench_rcomp_short( pixels, count, ref, capacity, 32 );
    if( size <= 0 || size > capacity || ( selector >= 0 && ref[2] >> 4 != selector ) ||
        xrif_rice16_encode( pixels, count, trial, capacity - 1 ) >= 0 ||
        xrif_rice16_encode( pixels, count, trial, capacity ) != size || memcmp( ref, trial, size ) )
        return 1;
    memset( out, 0x55, sizeof( out ) );
    if( bench_rdecomp_short( trial, size, out, count, 32 ) || memcmp( out, pixels, 2 * count ) )
        return 1;
    memset( out, 0xaa, sizeof( out ) );
    if( xrif_rice16_decode( ref, size, out, count ) || memcmp( out, pixels, 2 * count ) )
        return 1;
    return !xrif_rice16_decode( ref, size - 1, out, count );
}

/// Synthesize a block with a chosen folded sum, concentrating long codes in as few samples as possible.
static int threshold( unsigned sum, int selector )
{
    short pixels[32] = { 0 };
    for( int i = 1; i < 32; ++i )
    {
        unsigned u = sum > 65535 ? 65535 : sum;
        sum -= u;
        int delta = ( u & 1 ) ? -(int)( u / 2 ) - 1 : (int)( u / 2 );
        pixels[i] = (short)( pixels[i - 1] + delta );
    }
    return check( pixels, 32, selector );
}

/// Verify the worked example in benchmarks/cfitsio/rice.md independently of the reference encoder.
static int example( void )
{
    short               pixels[]   = { 100, 101, 99, 102 };
    const unsigned char expected[] = { 0x00, 0x64, 0x29, 0x31, 0x00 };
    unsigned char       stream[11];
    unsigned short      decoded[4];
    if( xrif_rice16_encode( pixels, 4, stream, sizeof( stream ) ) != (int)sizeof( expected ) ||
        memcmp( stream, expected, sizeof( expected ) ) ||
        xrif_rice16_decode( expected, sizeof( expected ), decoded, 4 ) || memcmp( decoded, pixels, sizeof( pixels ) ) )
        return 1;
    return check( pixels, 4, 2 );
}

/// Exercise every selector transition, signed extrema and all possible final block lengths.
int main( void )
{
    if( example() || threshold( 0, 0 ) || threshold( 1, 1 ) )
        return EXIT_FAILURE;
    for( int k = 1; k <= 14; ++k )
    {
        unsigned edge = 17u + ( 32u << k );
        if( threshold( edge - 1, k ) || threshold( edge, k + 1 ) )
        {
            fprintf( stderr, "Failed split threshold %d\n", k );
            return EXIT_FAILURE;
        }
    }
    uint32_t state = 12345;
    short    pixels[1024];
    for( int mode = 0; mode < 18; ++mode )
    {
        for( int count = 1; count <= 1024; ++count )
        {
            for( int i = 0; i < count; ++i )
            {
                state = 1664525u * state + 1013904223u;
                if( mode == 0 )
                    pixels[i] = -32768;
                else if( mode == 17 )
                    pixels[i] = i % 2 ? 32767 : -32768;
                else
                    pixels[i] = (short)( state >> ( 31 - mode ) );
            }
            if( check( pixels, count, -1 ) )
            {
                fprintf( stderr, "Failed mode %d, count %d\n", mode, count );
                return EXIT_FAILURE;
            }
        }
    }
    return EXIT_SUCCESS;
}
