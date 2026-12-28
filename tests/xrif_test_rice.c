/** \file xrif_test_rice.c
 * \brief Test chunked Rice compression for signed and unsigned 16-bit integers.
 * \anchor rice_chunks
 */
#include "xrif.h"
#include <check.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifndef XRIF_NO_OMP
    #include <omp.h>
#endif

/// \cond
/// Make an unallocated Rice handle.
static xrif_t configured( uint32_t pixels, int type )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), 0 );
    ck_assert_int_eq( xrif_set_size( id, pixels, 1, 1, 1, type ), 0 );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, XRIF_COMPRESS_RICE ), 0 );
    return id;
}

/// Request the same team through the handle and the runtime.
static void workers( xrif_t id, int n )
{
#ifndef XRIF_NO_OMP
    omp_set_dynamic( 0 );
    omp_set_num_threads( n );
#endif
    ck_assert_int_eq( xrif_set_omp_numthreads( id, n ), 0 );
    ck_assert_int_eq( xrif_set_omp_parallel( id, n > 1 ), 0 );
}
/// \endcond

/// rice_configuration
/**
 * Check xrif_configure(), xrif_min_compressed_size() and incompatible xrif_encode_auto() requests.
 * \ingroup xrif_test_rice
 */
START_TEST( rice_configuration )
{
    xrif_t id = configured( 65, XRIF_TYPECODE_INT16 );
    ck_assert_str_eq( xrif_compress_method_string( XRIF_COMPRESS_RICE ), "Rice" );
    ck_assert_uint_eq( xrif_min_compressed_size( id ), 138 );
    ck_assert_int_eq( xrif_allocate( id ), 0 );
    memset( xrif_raw_buffer( id ), 17, 130 );
    ck_assert_int_eq( xrif_encode_auto( id ), XRIF_ERROR_INVALIDCONFIG );
    ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_NONE );
    ck_assert_int_eq( xrif_set_difference_method( id, XRIF_DIFFERENCE_PREVIOUS ), 0 );
    ck_assert_int_eq( xrif_encode( id ), XRIF_ERROR_INVALIDCONFIG );
    ck_assert_int_eq( xrif_decode( id ), XRIF_ERROR_INVALIDCONFIG );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_NONE, XRIF_REORDER_BITPACK, XRIF_COMPRESS_RICE ),
                      XRIF_ERROR_INVALIDCONFIG );
    ck_assert_uint_eq( xrif_min_compressed_size( id ), 0 );
    ck_assert_int_eq( xrif_compress( id ), XRIF_ERROR_INVALIDCONFIG );
    for( size_t i = 0; i < 130; ++i )
        ck_assert_int_eq( xrif_raw_buffer( id )[i], 17 );
    ck_assert_int_eq( xrif_set_reorder_method( id, XRIF_REORDER_NONE ), 0 );
    ck_assert_int_eq( xrif_set_size( id, 65, 1, 1, 1, XRIF_TYPECODE_UINT8 ), 0 );
    ck_assert_uint_eq( xrif_min_compressed_size( id ), 0 );
    ck_assert_int_eq( xrif_encode( id ), XRIF_ERROR_INVALID_TYPE );
#if SIZE_MAX > UINT32_MAX
    ck_assert_int_eq( xrif_set_size( id, UINT32_MAX, 1, 1, 1, XRIF_TYPECODE_INT16 ), 0 );
    ck_assert_uint_eq( xrif_min_compressed_size( id ), 2ULL * UINT32_MAX + 67108864 + 6 * 65536 );
    ck_assert_int_eq( xrif_set_size( id, UINT32_MAX, UINT32_MAX / 2, 1, 1, XRIF_TYPECODE_INT16 ), 0 );
    ck_assert_uint_eq( xrif_min_compressed_size( id ), 0 );
#endif
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST

/// wire
/**
 * Compare xrif_encode() with the worked Rice example and check xrif_decode() on invalid streams.
 * \ingroup xrif_test_rice
 */
START_TEST( wire )
{
    const uint16_t      pixels[]   = { 100, 101, 99, 102 };
    const unsigned char expected[] = { 5, 0, 0, 0, 0, 100, 0x29, 0x31, 0 };
    xrif_t              id         = configured( 4, XRIF_TYPECODE_UINT16 );
    ck_assert_int_eq( xrif_allocate( id ), 0 );
    char *payload = xrif_raw_buffer( id );
    memcpy( payload, pixels, sizeof( pixels ) );
    ck_assert_int_eq( xrif_encode( id ), 0 );
    ck_assert_uint_eq( xrif_compressed_size( id ), sizeof( expected ) );
    ck_assert_int_eq( memcmp( payload, expected, sizeof( expected ) ), 0 );
    for( size_t n = 0; n < sizeof( expected ); ++n )
    {
        ck_assert_int_eq( xrif_set_compressed_size( id, n ), 0 );
        ck_assert_int_eq( xrif_decode( id ), XRIF_ERROR_INVALID_SIZE );
    }
    ck_assert_int_eq( xrif_set_compressed_size( id, xrif_raw_buffer_size( id ) + 1 ), 0 );
    ck_assert_int_eq( xrif_decode( id ), XRIF_ERROR_INSUFFICIENT_SIZE );
    ck_assert_int_eq( xrif_set_compressed_size( id, sizeof( expected ) ), 0 );
    memset( payload, 0xff, 4 );
    ck_assert_int_eq( xrif_decode( id ), XRIF_ERROR_INVALID_SIZE );
    memcpy( payload, expected, sizeof( expected ) );
    payload[8] = 1;
    ck_assert_int_eq( xrif_decode( id ), XRIF_ERROR_LIBERR );
    payload[8] = payload[9] = 0;
    payload[0]              = 6;
    ck_assert_int_eq( xrif_set_compressed_size( id, 10 ), 0 );
    ck_assert_int_eq( xrif_decode( id ), XRIF_ERROR_LIBERR );
    payload[0] = 4;
    ck_assert_int_eq( xrif_set_compressed_size( id, 8 ), 0 );
    ck_assert_int_eq( xrif_decode( id ), XRIF_ERROR_LIBERR );
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST

/// directory
/**
 * Check the fixed chunk boundary, little-endian lengths and predictor restart in xrif_encode().
 * \ingroup xrif_test_rice
 */
START_TEST( directory )
{
    xrif_t id = configured( 65537, XRIF_TYPECODE_INT16 );
    ck_assert_int_eq( xrif_allocate( id ), 0 );
    workers( id, 4 );
    char *payload = xrif_raw_buffer( id );
    memset( payload, 0, 2 * 65536 );
    uint16_t last = 0x8123;
    memcpy( payload + 2 * 65536, &last, 2 );
    ck_assert_int_eq( xrif_encode( id ), 0 );
    const unsigned char lengths[] = { 2, 4, 0, 0, 3, 0, 0, 0 };
    const unsigned char tail[]    = { 0x81, 0x23, 0 };
    ck_assert_uint_eq( xrif_compressed_size( id ), 8 + 1026 + 3 );
    ck_assert_int_eq( memcmp( payload, lengths, sizeof( lengths ) ), 0 );
    ck_assert_int_eq( memcmp( payload + 8 + 1026, tail, sizeof( tail ) ), 0 );
    memset( xrif_reordered_buffer( id ), 42, xrif_min_reordered_size( id ) );
    payload[4] = 2;
    ck_assert_int_eq( xrif_decompress( id ), XRIF_ERROR_INVALID_SIZE );
    ck_assert_int_eq( xrif_reordered_buffer( id )[0], 42 );
    payload[4] = 3;
    ck_assert_int_eq( xrif_decode( id ), 0 );
    ck_assert_int_eq( memcmp( payload + 2 * 65536, &last, 2 ), 0 );
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST

/// rice_roundtrip
/**
 * Compare staged and full xrif_encode() and xrif_decode() with unaligned storage across worker counts.
 * \ingroup xrif_test_rice
 */
START_TEST( rice_roundtrip )
{
    const uint32_t sizes[]  = { 1, 31, 32, 33, 65535, 65536, 65537, 4 * 65536 + 3, 64 * 65536 + 1 };
    uint32_t       n        = sizes[_i];
    size_t         bytes    = 2 * (size_t)n;
    size_t         bound    = bytes + ( n + 63 ) / 64 + 6 * ( ( n + 65535 ) / 65536 );
    unsigned char *original = malloc( bytes ), *reference = malloc( bound ), *storage = malloc( bound + 2 );
    ck_assert( original && reference && storage );
    uint32_t seed = 17;
    for( size_t i = 0; i < bytes; ++i )
    {
        seed        = 1664525u * seed + 1013904223u;
        original[i] = i >= 131072 && i < 262144 ? 0 : seed >> 24;
    }
    size_t length = 0;
    storage[0] = storage[bound + 1] = 73;
    for( int on_raw = 0; on_raw <= 1; ++on_raw )
    {
        xrif_t id = configured( n, on_raw ? XRIF_TYPECODE_INT16 : XRIF_TYPECODE_UINT16 );
        ck_assert_int_eq( xrif_set_compress_on_raw( id, on_raw ), 0 );
        ck_assert_uint_eq( xrif_min_compressed_size( id ), bound );
        size_t cap = on_raw ? bound : bytes;
        ck_assert_int_eq( xrif_set_raw( id, storage + 1, cap - 1 ), XRIF_ERROR_INSUFFICIENT_SIZE );
        ck_assert_int_eq( xrif_set_raw( id, storage + 1, cap ), 0 );
        if( !on_raw )
            ck_assert_int_eq( xrif_allocate_compressed( id ), 0 );
        char *raw     = xrif_raw_buffer( id );
        char *payload = on_raw ? raw : xrif_compressed_buffer( id );
        for( int w = 1; w <= 4; w *= 2 )
        {
            workers( id, w );
            memcpy( raw, original, bytes );
            if( w == 1 && on_raw )
            {
                ck_assert_int_eq( xrif_encode( id ), XRIF_ERROR_NOT_SETUP );
                ck_assert_int_eq( xrif_allocate_reordered( id ), 0 );
            }
            ck_assert_int_eq( xrif_encode( id ), 0 );
            if( !on_raw )
                ck_assert_int_eq( memcmp( raw, original, bytes ), 0 );
            if( !length )
            {
                length = xrif_compressed_size( id );
                ck_assert( length > 0 && length <= bound );
                memcpy( reference, payload, length );
            }
            ck_assert_uint_eq( xrif_compressed_size( id ), length );
            ck_assert_int_eq( memcmp( payload, reference, length ), 0 );
            if( !on_raw )
                memset( raw, 0x55, bytes );
            workers( id, 4 / w );
            ck_assert_int_eq( xrif_decode( id ), 0 );
            ck_assert_int_eq( memcmp( raw, original, bytes ), 0 );
        }
        workers( id, 4 );
        if( !on_raw )
            ck_assert_int_eq( xrif_allocate_reordered( id ), 0 );
        ck_assert_int_eq( xrif_reorder( id ), 0 );
        ck_assert_int_eq( xrif_compress( id ), 0 );
        ck_assert_uint_eq( xrif_compressed_size( id ), length );
        ck_assert_int_eq( memcmp( payload, reference, length ), 0 );
        memset( xrif_reordered_buffer( id ), 0xff, bytes );
        ck_assert_int_eq( xrif_decompress( id ), 0 );
        ck_assert_int_eq( memcmp( xrif_reordered_buffer( id ), original, bytes ), 0 );
        char header[XRIF_HEADER_SIZE];
        ck_assert_int_eq( xrif_write_header_sized( header, sizeof( header ), id ), 0 );
        ck_assert_uint_eq( (unsigned char)header[34], 150 );
        ck_assert_int_eq( header[35], 0 );
        for( int i = 48; i < 56; ++i )
            ck_assert_int_eq( header[i], 0 );
        xrif_t   reader;
        uint32_t size;
        ck_assert_int_eq( xrif_new( &reader ), 0 );
        ck_assert_int_eq( xrif_read_header_sized( reader, &size, header, sizeof( header ) ), 0 );
        ck_assert_int_eq( xrif_allocate( reader ), 0 );
        memcpy( xrif_raw_buffer( reader ), reference, length );
        ck_assert_int_eq( xrif_decode( reader ), 0 );
        ck_assert_int_eq( memcmp( xrif_raw_buffer( reader ), original, bytes ), 0 );
        ck_assert_int_eq( xrif_delete( reader ), 0 );
        ck_assert_int_eq( xrif_delete( id ), 0 );
        ck_assert_int_eq( storage[0], 73 );
        ck_assert_int_eq( storage[bound + 1], 73 );
    }
    free( storage );
    free( reference );
    free( original );
}
END_TEST

/// Run Rice configuration, payload and round-trip checks.
int main( void )
{
    Suite *suite = suite_create( "rice" );
    TCase *tests = tcase_create( "chunks" );
    tcase_set_timeout( tests, 60 );
    tcase_add_test( tests, rice_configuration );
    tcase_add_test( tests, wire );
    tcase_add_test( tests, directory );
    tcase_add_loop_test( tests, rice_roundtrip, 0, 9 );
    suite_add_tcase( suite, tests );
    SRunner *runner = srunner_create( suite );
    srunner_run_all( runner, CK_NORMAL );
    int failures = srunner_ntests_failed( runner );
    srunner_free( runner );
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
