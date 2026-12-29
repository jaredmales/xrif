/** \file xrif_test_hybrid.c
 * \brief Check hybrid compression of signed and unsigned 16-bit BITPACK data.
 * \anchor hybrid_bitpack
 */
#include "../src/xrif_internal.h"
#include <check.h>
#include <stdlib.h>
#include <string.h>
#if XRIF_HAVE_ZLIB && XRIF_HAVE_ZSTD
    #include <zlib.h>
    #include <zstd.h>
#endif
#ifndef XRIF_NO_OMP
    #include <omp.h>
#endif

/// hybrid_configuration
/**
 * Verify xrif_set_compress_method() availability and incompatible reorder handling.
 * \ingroup xrif_test_hybrid
 */
START_TEST( hybrid_configuration )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_reorder_method( id, XRIF_REORDER_BYTEPACK ), XRIF_NOERROR );
    int prior = xrif_compress_method( id );
#if XRIF_HAVE_ZLIB && XRIF_HAVE_ZSTD
    ck_assert_int_eq( xrif_set_compress_method( id, XRIF_COMPRESS_HYBRID ), XRIF_ERROR_INVALIDCONFIG );
    ck_assert_int_eq( xrif_compress_method( id ), prior );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_NONE, XRIF_REORDER_BITPACK, XRIF_COMPRESS_HYBRID ), 0 );
    ck_assert_int_eq( xrif_set_size( id, 64, 1, 1, 1, XRIF_TYPECODE_UINT8 ), 0 );
    ck_assert_uint_eq( xrif_min_compressed_size( id ), 0 );
    ck_assert_int_eq( xrif_set_size( id, 9, 1, 1, 2, XRIF_TYPECODE_INT16 ), 0 );
    ck_assert_uint_eq( xrif_min_compressed_size( id ), 0 );
    ck_assert_int_eq( xrif_set_size( id, UINT32_MAX, 1, 1, 1, XRIF_TYPECODE_INT16 ),
                      SIZE_MAX > UINT32_MAX ? XRIF_NOERROR : XRIF_ERROR_INVALID_SIZE );
    #if SIZE_MAX > UINT32_MAX
    ck_assert_int_eq( xrif_set_size( id, UINT32_MAX, UINT32_MAX / 2, 1, 1, XRIF_TYPECODE_INT16 ), 0 );
    #endif
    ck_assert_uint_eq( xrif_min_compressed_size( id ), 0 );
#else
    ck_assert_int_eq( xrif_set_compress_method( id, XRIF_COMPRESS_HYBRID ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( xrif_compress_method( id ), prior );
    xrif_handle h       = { 0 };
    h.m_compress_method = XRIF_COMPRESS_HYBRID;
    ck_assert_uint_eq( xrif_impl_min_compressed_size( &h ), 0 );
    ck_assert_int_eq( xrif_impl_compress( &h ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( xrif_impl_decompress( &h ), XRIF_ERROR_NOTIMPL );
#endif
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

#if XRIF_HAVE_ZLIB && XRIF_HAVE_ZSTD
/// \cond
/// Read a serialized hybrid payload without using the encoder's state.
static void check_reader( xrif_t id, const char *payload, const char *original, int workers )
{
    char     header[XRIF_HEADER_SIZE];
    uint32_t length;
    ck_assert_int_eq( xrif_write_header_sized( header, sizeof( header ), id ), 0 );
    ck_assert_uint_eq( (unsigned char)header[34], 140 );
    ck_assert_int_eq( header[35], 0 );
    xrif_t reader;
    ck_assert_int_eq( xrif_new( &reader ), 0 );
    ck_assert_int_eq( xrif_read_header_sized( reader, &length, header, sizeof( header ) ), 0 );
    ck_assert_int_eq( xrif_compress_method( reader ), XRIF_COMPRESS_HYBRID );
    ck_assert_int_eq( xrif_set_compress_direction( reader, XRIF_DIRECTION_DECOMPRESS ), 0 );
    ck_assert_int_eq( xrif_set_omp_parallel( reader, workers > 1 ), 0 );
    ck_assert_int_eq( xrif_allocate( reader ), 0 );
    ck_assert_uint_eq( xrif_compressed_size( reader ), xrif_compressed_size( id ) );
    memcpy( xrif_raw_buffer( reader ), payload, xrif_compressed_size( reader ) );
    ck_assert_int_eq( xrif_decode( reader ), 0 );
    ck_assert_int_eq( memcmp( xrif_raw_buffer( reader ), original, xrif_raw_size( id ) ), 0 );
    ck_assert_int_eq( xrif_delete( reader ), 0 );
}
/// \endcond

/// hybrid_roundtrip
/**
 * Compare xrif_encode() and xrif_decode() across workers, storage modes and predictor layouts.
 * \ingroup xrif_test_hybrid
 */
START_TEST( hybrid_roundtrip )
{
#ifdef __DOXY_ONLY__
    xrif_decode();
#endif
    const int predictors[] = { XRIF_DIFFERENCE_PREVIOUS,
                               XRIF_DIFFERENCE_PIXELL,
                               XRIF_DIFFERENCE_FIRST,
                               XRIF_DIFFERENCE_PREVIOUS0,
                               XRIF_DIFFERENCE_NONE };
    const int on_raw       = _i % 2;
    xrif_t    id;
    ck_assert_int_eq( xrif_new( &id ), 0 );
    ck_assert_int_eq( xrif_set_size( id,
                                     _i == 4 ? 1 : 129,
                                     _i == 4 ? 1 : 67,
                                     1,
                                     _i == 4 ? 1 : 5,
                                     on_raw ? XRIF_TYPECODE_UINT16 : XRIF_TYPECODE_INT16 ),
                      0 );
    ck_assert_int_eq( xrif_configure( id, predictors[_i], XRIF_REORDER_BITPACK, XRIF_COMPRESS_HYBRID ), 0 );
    ck_assert_int_eq( xrif_set_compress_on_raw( id, on_raw ), 0 );
    ck_assert_int_eq( xrif_allocate( id ), 0 );
    size_t bytes = xrif_raw_size( id ), bound = xrif_min_compressed_size( id );
    ck_assert_uint_eq( bound, 128 + xrif_min_reordered_size( id ) );
    char *input = malloc( bytes ), *reference = malloc( bound ), *output = malloc( bound + 1 );
    ck_assert( input && reference && output );
    output[bound] = 73;
    if( on_raw )
        ck_assert_int_eq( xrif_set_raw( id, output, bound ), 0 );
    else
    {
        ck_assert_int_eq( xrif_set_compressed( id, output, bound - 1 ), XRIF_ERROR_INSUFFICIENT_SIZE );
        ck_assert_int_eq( xrif_set_compressed( id, output, bound ), 0 );
    }
    for( size_t i = 0; i < bytes / 2; ++i )
        ( (uint16_t *)input )[i] = (uint16_t)( i * 7919u + 32768u );
    size_t first = 0;
    for( int workers = 1; workers <= 4; workers *= 2 )
    {
    #ifndef XRIF_NO_OMP
        omp_set_dynamic( 0 );
        omp_set_num_threads( workers );
    #endif
        ck_assert_int_eq( xrif_set_omp_parallel( id, workers > 1 ), 0 );
        memcpy( xrif_raw_buffer( id ), input, bytes );
        ck_assert_int_eq( xrif_encode( id ), 0 );
        ck_assert_int_eq( output[bound], 73 );
        size_t size = xrif_compressed_size( id );
        ck_assert( size >= 128 && size <= bound );
        if( workers == 1 )
        {
            first = size;
            memcpy( reference, output, size );
        }
        ck_assert_uint_eq( size, first );
        ck_assert_int_eq( memcmp( output, reference, size ), 0 );
        check_reader( id, output, input, workers );
    }
    ck_assert_int_eq( xrif_delete( id ), 0 );
    free( input );
    free( reference );
    free( output );
}
END_TEST

/// wire_layout
/**
 * Check the wire representation independently of xrif_decompress(), including incompressible planes.
 * \ingroup xrif_test_hybrid
 */
START_TEST( wire_layout )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), 0 );
    ck_assert_int_eq( xrif_set_size( id, 8193, 1, 1, 1, XRIF_TYPECODE_INT16 ), 0 );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_NONE, XRIF_REORDER_BITPACK, XRIF_COMPRESS_HYBRID ), 0 );
    ck_assert_int_eq( xrif_allocate( id ), 0 );
    enum
    {
        stride = 2048,
        tail   = 4
    };
    char     original[16 * stride + tail], decoded[stride];
    uint32_t state = 7919;
    for( size_t i = 0; i < sizeof( original ); ++i )
    {
        state       = state * 1664525u + 1013904223u;
        int plane   = i / stride;
        original[i] = plane == 5 || plane == 11 ? (char)( state >> 24 ) : (char)plane;
    }
    char *packed = xrif_reordered_buffer( id );
    ck_assert_uint_eq( xrif_min_reordered_size( id ), sizeof( original ) );
    memcpy( packed, original, sizeof( original ) );
    ck_assert_int_eq( xrif_compress( id ), 0 );
    const unsigned char *payload = (const unsigned char *)xrif_raw_buffer( id );
    size_t               cursor  = 128;
    for( int i = 0; i < 16; ++i )
    {
        size_t n = payload[8 * i] + 256u * payload[8 * i + 1];
        for( int j = 2; j < 8; ++j )
            ck_assert_int_eq( payload[8 * i + j], 0 );
        ck_assert( n > 0 && n <= stride );
        if( ( i >= 1 && i <= 3 ) || i == 5 || i == 11 )
        {
            ck_assert_uint_eq( n, stride );
            memcpy( decoded, payload + cursor, stride );
        }
        else if( i < 10 )
        {
            uLongf length = stride;
            ck_assert_int_eq( uncompress( (Bytef *)decoded, &length, payload + cursor, n ), Z_OK );
            ck_assert_uint_eq( length, stride );
        }
        else
            ck_assert_uint_eq( ZSTD_decompress( decoded, stride, payload + cursor, n ), stride );
        ck_assert_int_eq( memcmp( original + i * stride, decoded, stride ), 0 );
        cursor += n;
    }
    ck_assert_uint_eq( cursor + tail, xrif_compressed_size( id ) );
    ck_assert_int_eq( memcmp( payload + cursor, original + 16 * stride, tail ), 0 );
    memset( packed, 0, sizeof( original ) );
    ck_assert_int_eq( xrif_set_compress_direction( id, XRIF_DIRECTION_DECOMPRESS ), 0 );
    ck_assert_int_eq( xrif_decompress( id ), 0 );
    ck_assert_int_eq( memcmp( original, packed, sizeof( original ) ), 0 );
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST

/// noisy_planes
/**
 * Check literal selection in xrif_compress() on a noisy plane. Preserve compression
 * for substantial padding and for a plane whose last sample contains a long run.
 * \ingroup xrif_test_hybrid
 */
START_TEST( noisy_planes )
{
    enum
    {
        stride = 320 * 1024
    };
    const unsigned frames = _i ? 63 : 255;
    const unsigned width  = 8 * stride / ( frames + 1 );
    xrif_t         id;
    ck_assert_int_eq( xrif_new( &id ), 0 );
    ck_assert_int_eq( xrif_set_size( id, width, 1, 1, frames, XRIF_TYPECODE_UINT16 ), 0 );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_NONE, XRIF_REORDER_BITPACK, XRIF_COMPRESS_HYBRID ), 0 );
    ck_assert_int_eq( xrif_allocate( id ), 0 );
    ck_assert_uint_eq( xrif_min_reordered_size( id ), 16 * stride );
    char *packed = xrif_reordered_buffer( id );
    memset( packed, 0, 16 * stride );
    uint32_t state = 7919;
    for( size_t i = 0; i < stride - width / 8; ++i )
    {
        state     = 1664525u * state + 1013904223u;
        packed[i] = (char)( state >> 24 );
    }
    memcpy( packed + 4 * stride, packed, stride - 32768 );
    char *input = malloc( 16 * stride ), *reference = malloc( xrif_min_compressed_size( id ) );
    ck_assert( input && reference );
    memcpy( input, packed, 16 * stride );
    size_t bytes = 0;
    for( int workers = 1; workers <= 4; workers *= 2 )
    {
    #ifndef XRIF_NO_OMP
        omp_set_num_threads( workers );
    #endif
        ck_assert_int_eq( xrif_set_omp_parallel( id, workers > 1 ), 0 );
        ck_assert_int_eq( xrif_set_compress_direction( id, XRIF_DIRECTION_COMPRESS ), 0 );
        ck_assert_int_eq( xrif_compress( id ), 0 );
        char *payload = xrif_raw_buffer( id );
        if( _i )
            ck_assert_uint_lt( xrif_header_get( payload, 0, 8, 0 ), stride );
        else
            ck_assert_uint_eq( xrif_header_get( payload, 0, 8, 0 ), stride );
        ck_assert_uint_lt( xrif_header_get( payload, 4 * 8, 8, 0 ), stride );
        if( workers == 1 )
        {
            bytes = xrif_compressed_size( id );
            memcpy( reference, payload, bytes );
        }
        ck_assert_uint_eq( xrif_compressed_size( id ), bytes );
        ck_assert_int_eq( memcmp( payload, reference, bytes ), 0 );
        memset( packed, 42, 16 * stride );
        ck_assert_int_eq( xrif_set_compress_direction( id, XRIF_DIRECTION_DECOMPRESS ), 0 );
        ck_assert_int_eq( xrif_decompress( id ), 0 );
        ck_assert_int_eq( memcmp( packed, input, 16 * stride ), 0 );
    }
    free( reference );
    free( input );
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST

/// malformed
/**
 * Reject damaged directories and invalid zlib and Zstandard frames in xrif_decompress().
 * \ingroup xrif_test_hybrid
 */
START_TEST( malformed )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), 0 );
    ck_assert_int_eq( xrif_set_size( id, 8192, 1, 1, 1, XRIF_TYPECODE_INT16 ), 0 );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_NONE, XRIF_REORDER_BITPACK, XRIF_COMPRESS_HYBRID ), 0 );
    ck_assert_int_eq( xrif_allocate( id ), 0 );
    size_t stride = xrif_min_reordered_size( id ) / 16;
    char  *packed = xrif_reordered_buffer( id );
    memset( packed, 0, stride * 16 );
    ck_assert_int_eq( xrif_compress( id ), 0 );
    char  *payload = xrif_raw_buffer( id );
    size_t bytes   = xrif_compressed_size( id );
    size_t zstd    = 128;
    for( int i = 0; i < 16; ++i )
    {
        size_t size = xrif_header_get( payload, 8 * i, 8, 0 );
        if( i >= 1 && i <= 3 )
            ck_assert_uint_eq( size, stride );
        else
            ck_assert( size > 0 && size < stride );
        if( i < 10 )
            zstd += size;
    }
    ck_assert_int_eq( xrif_decompress( id ), XRIF_ERROR_INVALIDCONFIG );
    ck_assert_int_eq( xrif_set_compress_direction( id, XRIF_DIRECTION_DECOMPRESS ), 0 );
    ck_assert_int_eq( xrif_compress( id ), XRIF_ERROR_INVALIDCONFIG );
    memset( packed, 42, stride * 16 );
    const size_t lengths[] = { 0, 127, bytes - 1, bytes + 1 };
    for( size_t i = 0; i < sizeof( lengths ) / sizeof( *lengths ); ++i )
    {
        ck_assert_int_eq( xrif_set_compressed_size( id, lengths[i] ), 0 );
        ck_assert_int_eq( xrif_decompress( id ), XRIF_ERROR_INVALID_SIZE );
    }
    ck_assert_int_eq( xrif_set_compressed_size( id, bytes ), 0 );
    for( int i = 0; i < 16; ++i )
    {
        uint64_t saved = xrif_header_get( payload, 8 * i, 8, 0 );
        xrif_header_put( payload, 8 * i, 8, UINT64_MAX );
        ck_assert_int_eq( xrif_decompress( id ), XRIF_ERROR_INVALID_SIZE );
        xrif_header_put( payload, 8 * i, 8, 0 );
        ck_assert_int_eq( xrif_decompress( id ), XRIF_ERROR_INVALID_SIZE );
        xrif_header_put( payload, 8 * i, 8, saved );
    }
    for( size_t i = 0; i < stride * 16; ++i )
        ck_assert_int_eq( packed[i], 42 );
    payload[128] ^= 1;
    ck_assert_int_eq( xrif_decompress( id ), XRIF_ERROR_LIBERR );
    payload[128] ^= 1;
    payload[zstd] ^= 1;
    ck_assert_int_eq( xrif_decompress( id ), XRIF_ERROR_LIBERR );
    payload[zstd] ^= 1;
    ck_assert_int_eq( xrif_decompress( id ), 0 );
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST
#endif

/// Run hybrid codec tests including configurations without either dependency.
int main( void )
{
    Suite *suite = suite_create( "hybrid" );
    TCase *tests = tcase_create( "compression" );
    tcase_set_timeout( tests, 60 );
    tcase_add_test( tests, hybrid_configuration );
#if XRIF_HAVE_ZLIB && XRIF_HAVE_ZSTD
    tcase_add_loop_test( tests, hybrid_roundtrip, 0, 5 );
    tcase_add_test( tests, wire_layout );
    tcase_add_loop_test( tests, noisy_planes, 0, 2 );
    tcase_add_test( tests, malformed );
#endif
    suite_add_tcase( suite, tests );
    SRunner *runner = srunner_create( suite );
    srunner_run_all( runner, CK_NORMAL );
    int failures = srunner_ntests_failed( runner );
    srunner_free( runner );
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
