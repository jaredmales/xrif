/** \file bitpack_check.c
 * \brief Verify fused PREVIOUS bitpack against the stock XRIF encoders and decoders.
 */
#include "bitpack.h"
#include "fits_input.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xrif.h>

/// Check both directions against stock XRIF, including all padding and the partial last word.
static bool verify( const bench_case *cfg, fitsfile *file, int codec )
{
    const size_t width = cfg->m_width, height = cfg->m_height, frames = cfg->m_frames;
    xrif_t       id;
    if( xrif_new( &id ) )
        return false;
    bool           ok       = false;
    uint16_t      *original = NULL;
    unsigned char *expected = NULL;
    if( xrif_set_size( id, width, height, 1, frames, XRIF_TYPECODE_INT16 ) ||
        xrif_configure( id, XRIF_DIFFERENCE_PREVIOUS, XRIF_REORDER_BITPACK, codec ) || xrif_set_omp_parallel( id, 0 ) ||
        xrif_allocate( id ) )
        goto done;
    const size_t   frame = width * height, count = frame * frames;
    uint16_t      *raw    = (uint16_t *)xrif_raw_buffer( id );
    unsigned char *packed = (unsigned char *)xrif_reordered_buffer( id );
    size_t         bytes  = xrif_reordered_buffer_size( id );
    expected              = malloc( bytes );
    original              = malloc( 2 * count );
    if( !original || !expected )
        goto done;
    if( file )
    {
        if( !bench_fits_read( file, cfg, original, 2 * count ) )
            goto done;
    }
    else
        for( size_t i = 0; i < count; ++i )
        {
            // Sweep all signed residuals in every vector lane on the long 32-pixel series.
            uint16_t delta = (uint16_t)( ( i % frame ) * 7919u + i / frame + 32768u );
            original[i]    = i < frame ? delta : original[i - frame] + delta;
        }
    memcpy( raw, original, 2 * count );
    if( bytes / 32 < ( count + 15 ) / 16 )
    {
        // A short stride would let a final word overwrite the start of the next plane.
        memset( expected, 0xa5, bytes );
        memcpy( packed, expected, bytes );
        ok = xrif_reorder( id ) == XRIF_ERROR_INVALID_SIZE &&
             !bitpack( raw, packed, bytes, width, frame, count, false, have_avx2() ) &&
             !bitpack( raw, packed, bytes, width, frame, count, true, have_avx2() ) &&
             !memcmp( expected, packed, bytes ) && !memcmp( raw, original, 2 * count );
        goto done;
    }
    if( xrif_set_compress_direction( id, XRIF_DIRECTION_COMPRESS ) || xrif_encode( id ) ||
        xrif_set_compress_direction( id, XRIF_DIRECTION_DECOMPRESS ) || xrif_decompress( id ) )
        goto done;
    memcpy( expected, packed, bytes );
    for( int vector = 0; vector <= have_avx2(); ++vector )
    {
        memcpy( packed, expected, bytes );
        memset( raw, 0x5a, 2 * count );
        if( !bitpack( raw, packed, bytes, width, frame, count, true, vector ) || memcmp( raw, original, 2 * count ) )
            goto done;

        memset( packed, 0xa5, bytes );
        if( !bitpack( raw, packed, bytes, width, frame, count, false, vector ) || memcmp( expected, packed, bytes ) ||
            memcmp( raw, original, 2 * count ) )
            goto done;
        if( xrif_set_compress_direction( id, XRIF_DIRECTION_COMPRESS ) || xrif_compress( id ) ||
            xrif_set_compress_direction( id, XRIF_DIRECTION_DECOMPRESS ) || xrif_decode( id ) ||
            memcmp( raw, original, 2 * count ) )
            goto done;
    }
    ok = true;
done:
    if( !ok )
        fprintf( stderr, "Bitpack mismatch at %zu x %zu x %zu, codec %d\n", width, height, frames, codec );
    free( original );
    free( expected );
    return xrif_delete( id ) == XRIF_NOERROR && ok;
}

/// Generate a synthetic series with known temporal residuals.
static bool check( uint32_t width, uint32_t height, uint32_t frames, int codec )
{
    bench_case cfg = { .m_width = width, .m_height = height, .m_depth = 1, .m_frames = frames };
    return verify( &cfg, NULL, codec );
}

/// Exercise first-frame boundaries, odd strides, short tails and cache-line tiles.
int main( int argc, char **argv )
{
    printf( "Testing portable%s\n", have_avx2() ? " and AVX2" : "" );
    for( uint32_t w = 1; w <= 67; ++w )
        for( uint32_t f = 1; f <= 5; ++f )
            if( !check( w, 1, f, XRIF_COMPRESS_LZ4 ) || !check( w, 3, f, XRIF_COMPRESS_LZ4 ) )
                return EXIT_FAILURE;
    if( !check( 8, 4, 65537, XRIF_COMPRESS_LZ4 ) || !check( 120, 120, 3, XRIF_COMPRESS_ZSTD ) ||
        !check( 32, 32, 31, XRIF_COMPRESS_LZ4 ) || !check( 11, 3, 992, XRIF_COMPRESS_ZSTD ) )
        return EXIT_FAILURE;

    // Optional full-cube checks use one codec because the packed layout is codec-independent.
    for( int i = 1; i < argc; ++i )
    {
        bench_case cfg  = { .m_file = argv[i] };
        fitsfile  *file = NULL;
        bool       ok   = bench_fits_open( &file, &cfg ) && verify( &cfg, file, XRIF_COMPRESS_LZ4 );
        if( file && !bench_fits_close( &file ) )
            ok = false;
        if( !ok )
            return EXIT_FAILURE;
        printf( "Verified %s\n", argv[i] );
    }
    return EXIT_SUCCESS;
}
