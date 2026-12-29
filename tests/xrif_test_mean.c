/** \file xrif_test_mean.c
 * \brief Check temporal mean prediction, stored references and automatic selection.
 */
#include <xrif.h>
#include <check.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifndef XRIF_NO_OMP
    #include <omp.h>
#endif

/// \cond
/// Prepare a 16-bit cube with storage for a MEAN reference.
static xrif_t cube( uint32_t width, uint32_t depth, uint32_t frames, int type, int reorder, int codec, int on_raw )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( id, width, 1, depth, frames, type ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_MEAN, reorder, codec ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_compress_on_raw( id, on_raw ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_omp_parallel( id, 1 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );
    return id;
}
/// \endcond

/// defaults
/**
 * \anchor mean_defaults
 * Check the effective defaults of xrif_new(), xrif_reset() and xrif_set_size().
 * \ingroup xrif_test_mean
 */
START_TEST( defaults )
{
    xrif_t id;
    int    type = _i ? XRIF_TYPECODE_INT16 : XRIF_TYPECODE_UINT16;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( id, 8, 1, 1, 200, type ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_MEAN );
    ck_assert_uint_eq( xrif_mean_size( id ), 100 );
    ck_assert_int_eq( xrif_reorder_method( id ), XRIF_REORDER_BYTEPACK );
    ck_assert_int_eq( xrif_compress_method( id ), XRIF_COMPRESS_LZ4 );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );

    // The 100 interval centers are all odd. A full-stack mean would be 5.
    uint16_t input[200 * 8] = { 0 };
    for( int f = 1; f < 200; f += 2 )
        input[f * 8] = 10;
    uint16_t *raw = (uint16_t *)xrif_raw_buffer( id );
    memcpy( raw, input, sizeof( input ) );
    ck_assert_int_eq( xrif_difference( id ), XRIF_NOERROR );
    ck_assert_uint_eq( raw[200 * 8], 10 );
    ck_assert_int_eq( xrif_undifference( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_encode( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_compress_direction( id, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_decode( id ), XRIF_NOERROR );
    ck_assert_int_eq( memcmp( input, raw, sizeof( input ) ), 0 );

    ck_assert_int_eq( xrif_set_difference_method( id, XRIF_DIFFERENCE_PREVIOUS ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_mean_size( id, 0 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_reset( id ), XRIF_NOERROR );
    ck_assert_uint_eq( xrif_mean_size( id ), 100 );
    ck_assert_int_eq( xrif_set_size( id, 8, 1, 1, 3, XRIF_TYPECODE_UINT8 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_PREVIOUS );
    ck_assert_int_eq( xrif_set_size( id, 8, 1, 1, 1, type ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_PIXELL );
    ck_assert_int_eq( xrif_set_size( id, 8, 1, 1, 3, type ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_MEAN );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

/// previous
/**
 * Keep an explicit PREVIOUS configuration and its serialized method across changes of geometry.
 * \ingroup xrif_test_mean
 */
START_TEST( previous )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_difference_method( id, XRIF_DIFFERENCE_PREVIOUS ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( id, 8, 1, 1, 3, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_PREVIOUS );
    char header[XRIF_HEADER_SIZE];
    ck_assert_int_eq( xrif_write_header( header, id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_reset( id ), XRIF_NOERROR );
    uint32_t length;
    ck_assert_int_eq( xrif_read_header_sized( id, &length, header, sizeof( header ) ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( id, 8, 1, 1, 4, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_PREVIOUS );
    ck_assert_int_eq( xrif_set_difference_method( id, XRIF_DIFFERENCE_DEFAULT ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_MEAN );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

/// reference
/**
 * \anchor mean_reference
 * Check xrif_set_mean_size(), xrif_difference_mean() and xrif_undifference_mean().
 * \ingroup xrif_test_mean
 */
START_TEST( reference )
{
    xrif_t         id         = cube( 2, 1, 6, XRIF_TYPECODE_INT16, XRIF_REORDER_NONE, XRIF_COMPRESS_NONE, 0 );
    const int16_t  input[]    = { 50, -50, 10, -10, 20, -20, 30, -30, 11, -11, 35, -35 };
    const uint32_t limit[]    = { 100, 0, 6, 2, 1, UINT32_MAX };
    const int16_t  expected[] = { 26, 26, 26, 11, 30, 26 };
    ck_assert_uint_eq( xrif_mean_size( id ), 100 );
    ck_assert_uint_eq( xrif_min_raw_size( id ), sizeof( input ) + 4 );
    int16_t *raw = (int16_t *)xrif_raw_buffer( id );
    for( size_t i = 0; i < sizeof( limit ) / sizeof( *limit ); ++i )
    {
        memcpy( raw, input, sizeof( input ) );
        ck_assert_int_eq( xrif_set_mean_size( id, limit[i] ), XRIF_NOERROR );
        ck_assert_uint_eq( xrif_mean_size( id ), limit[i] );
        ck_assert_int_eq( xrif_difference_mean( id ), XRIF_NOERROR );
        ck_assert_int_eq( raw[0], 50 - expected[i] );
        ck_assert_int_eq( raw[12], expected[i] );
        ck_assert_int_eq( raw[13], -2 * expected[i] );
        ck_assert_int_eq( xrif_undifference_mean( id ), XRIF_NOERROR );
        ck_assert_int_eq( memcmp( raw, input, sizeof( input ) ), 0 );
    }
    ck_assert_int_eq( xrif_reset( id ), XRIF_NOERROR );
    ck_assert_uint_eq( xrif_mean_size( id ), 100 );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_mean_size( id, 0 ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_uint_eq( xrif_mean_size( id ), 0 );
}
END_TEST

/// limits
/**
 * Check unsigned means across the 32-bit accumulation boundary and the 64-bit fallback.
 * \ingroup xrif_test_mean
 */
START_TEST( limits )
{
    const uint32_t frames = _i ? 32769 : 32768;
    xrif_t         id     = cube( 8, 1, frames, XRIF_TYPECODE_UINT16, XRIF_REORDER_BITPACK, XRIF_COMPRESS_LZ4, 1 );
    uint16_t      *raw    = (uint16_t *)xrif_raw_buffer( id );
    memset( raw, 0xff, xrif_raw_size( id ) );
    for( size_t f = 0; f < frames; ++f )
        raw[f * 8] = f % 2 ? 1 : 65535;
    ck_assert_int_eq( xrif_set_mean_size( id, 0 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_difference( id ), XRIF_NOERROR );
    ck_assert_uint_eq( raw[frames * 8], 32768 + _i );
    ck_assert_uint_eq( raw[frames * 8 + 1], 32767 - _i );
    ck_assert_int_eq( xrif_undifference( id ), XRIF_NOERROR );
    for( size_t f = 0; f < frames; ++f )
        ck_assert_uint_eq( raw[f * 8], f % 2 ? 1 : 65535 );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

/// mean_roundtrip
/**
 * Decode a MEAN header with the encoder's sample limit, using both payload locations.
 * \ingroup xrif_test_mean
 */
START_TEST( mean_roundtrip )
{
    const int reorder[] = { XRIF_REORDER_BITPACK,
                            XRIF_REORDER_BITPACK,
                            XRIF_REORDER_NONE,
                            XRIF_REORDER_BYTEPACK,
                            XRIF_REORDER_BYTEPACK_RENIBBLE,
                            XRIF_REORDER_BITPACK };
    const int codec[]   = { XRIF_COMPRESS_LZ4,
                            XRIF_COMPRESS_NONE,
                            XRIF_COMPRESS_LZ4,
                            XRIF_COMPRESS_LZ4,
                            XRIF_COMPRESS_LZ4,
                            XRIF_COMPRESS_LZ4 };
    int       k = ( _i % 12 ) / 2, on_raw = _i % 2;
    uint32_t  width  = k == 1 ? 9 : ( k == 5 ? 13 : 4104 );
    uint32_t  depth  = k == 1 ? 1 : 2;
    uint32_t  frames = k == 1 ? 8 : 23;
    xrif_t    id =
        cube( width, depth, frames, k % 2 ? XRIF_TYPECODE_UINT16 : XRIF_TYPECODE_INT16, reorder[k], codec[k], on_raw );
    int method = _i >= 12 ? XRIF_DIFFERENCE_MEAN_PAETH : XRIF_DIFFERENCE_MEAN;
    ck_assert_int_eq( xrif_set_difference_method( id, method ), XRIF_NOERROR );
    size_t    bytes = (size_t)width * depth * frames * 2;
    uint16_t *input = malloc( bytes );
    ck_assert_ptr_nonnull( input );
    for( size_t i = 0; i < bytes / 2; ++i )
        input[i] = (uint16_t)( i * 7919u + ( i >> 7 ) );
    memcpy( xrif_raw_buffer( id ), input, bytes );
    ck_assert_int_eq( xrif_set_mean_size( id, 3 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_encode( id ), XRIF_NOERROR );
    ck_assert_uint_eq( xrif_frames( id ), frames );
    ck_assert_uint_eq( xrif_raw_size( id ), bytes );
    size_t count = xrif_compressed_size( id );
    ck_assert( xrif_compression_ratio( id ) == (double)count / bytes );
    char header[XRIF_HEADER_SIZE];
    ck_assert_int_eq( xrif_write_header_sized( header, sizeof( header ), id ), XRIF_NOERROR );
    char *payload = malloc( count );
    ck_assert_ptr_nonnull( payload );
    memcpy( payload, on_raw ? xrif_raw_buffer( id ) : xrif_compressed_buffer( id ), count );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    uint32_t length;
    ck_assert_int_eq( xrif_read_header_sized( id, &length, header, sizeof( header ) ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_difference_method( id ), method );
    ck_assert_uint_eq( xrif_frames( id ), frames );
    ck_assert_uint_eq( xrif_mean_size( id ), 3 );
    ck_assert_int_eq( xrif_set_compress_on_raw( id, on_raw ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_compress_direction( id, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );
    ck_assert_uint_eq( xrif_compressed_size( id ), count );
    memset( xrif_raw_buffer( id ), 0x5a, xrif_raw_buffer_size( id ) );
    memcpy( on_raw ? xrif_raw_buffer( id ) : xrif_compressed_buffer( id ), payload, count );
    ck_assert_int_eq( xrif_decode( id ), XRIF_NOERROR );
    ck_assert_int_eq( memcmp( input, xrif_raw_buffer( id ), bytes ), 0 );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
    free( payload );
    free( input );
}
END_TEST

/// single
/**
 * A single image uses PIXELL with no extra reference, even on a reused handle.
 * \ingroup xrif_test_mean
 */
START_TEST( single )
{
    xrif_t id = cube( 17, 2, 1, XRIF_TYPECODE_INT16, XRIF_REORDER_BITPACK, XRIF_COMPRESS_LZ4, 1 );
    ck_assert_uint_eq( xrif_min_reordered_size( id ), 136 );
    memset( xrif_raw_buffer( id ), 23, xrif_raw_size( id ) );
    ck_assert_int_eq( xrif_encode( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_PIXELL );
    char header[XRIF_HEADER_SIZE];
    ck_assert_int_eq( xrif_write_header( header, id ), XRIF_NOERROR );
    ck_assert_uint_eq( (unsigned char)header[30] + 256u * (unsigned char)header[31], XRIF_DIFFERENCE_PIXELL );
    ck_assert_int_eq( xrif_set_compress_direction( id, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_decode( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( id, 17, 1, 2, 2, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_MEAN );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

/// automatic
/**
 * Exercise xrif_encode_auto() with stationary noise, repeated pixels and exact legacy buffers.
 * \ingroup xrif_test_mean
 */
START_TEST( automatic )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( id, 128, 1, 1, 64, XRIF_TYPECODE_UINT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_PREVIOUS, XRIF_REORDER_BITPACK, XRIF_COMPRESS_LZ4 ),
                      XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_compress_on_raw( id, 0 ), XRIF_NOERROR );
    size_t raw = xrif_min_raw_size( id ), packed = xrif_min_reordered_size( id ),
           payload = xrif_min_compressed_size( id );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );
    uint16_t input[128 * 64];
    uint32_t seed = 7;
    for( size_t i = 0; i < 128 * 64; ++i )
    {
        seed     = seed * 1664525u + 1013904223u;
        input[i] = (uint16_t)( 1000 + 400 * ( i % 128 ) + ( seed >> 26 ) );
    }
    memcpy( xrif_raw_buffer( id ), input, raw );
    ck_assert_int_eq( xrif_encode_auto( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_MEAN );
    ck_assert_int_eq( xrif_set_compress_direction( id, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_decode( id ), XRIF_NOERROR );
    ck_assert_int_eq( memcmp( input, xrif_raw_buffer( id ), raw ), 0 );
    ck_assert_int_eq( xrif_set_compress_direction( id, XRIF_DIRECTION_COMPRESS ), XRIF_NOERROR );
    memset( xrif_raw_buffer( id ), 0, raw );
    ck_assert_int_eq( xrif_encode_auto( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_PREVIOUS );
    ck_assert_int_eq( xrif_set_raw( id, xrif_raw_buffer( id ), raw ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_reordered( id, xrif_reordered_buffer( id ), packed ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_compressed( id, xrif_compressed_buffer( id ), payload ), XRIF_NOERROR );
    memcpy( xrif_raw_buffer( id ), input, raw );
    ck_assert_int_eq( xrif_encode_auto( id ), XRIF_NOERROR );
    ck_assert_int_ne( xrif_difference_method( id ), XRIF_DIFFERENCE_MEAN );
    ck_assert_int_eq( xrif_set_difference_method( id, XRIF_DIFFERENCE_MEAN ), XRIF_NOERROR );
    memcpy( xrif_raw_buffer( id ), input, raw );
    ck_assert_int_eq( xrif_difference( id ), XRIF_ERROR_INSUFFICIENT_SIZE );
    ck_assert_int_eq( memcmp( input, xrif_raw_buffer( id ), raw ), 0 );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

/// metadata
/**
 * Check xrif_auto_selected() and version-1 metadata across successful and failed reads.
 * \ingroup xrif_test_mean
 */
START_TEST( metadata )
{
    xrif_t   id = cube( 8, 1, 16, XRIF_TYPECODE_INT16, XRIF_REORDER_BITPACK, XRIF_COMPRESS_LZ4, 1 );
    char     header[XRIF_HEADER_SIZE];
    uint32_t length = 0;
    memset( xrif_raw_buffer( id ), 0, xrif_raw_size( id ) );
    ck_assert_int_eq( xrif_set_mean_size( id, 0 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_encode_auto( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_auto_selected( id ), 1 );
    ck_assert_int_eq( xrif_write_header( header, id ), XRIF_NOERROR );
    ck_assert_int_eq( header[52], 5 );
    ck_assert_int_eq( xrif_reset( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_auto_selected( id ), 0 );
    ck_assert_int_eq( xrif_read_header( id, &length, header ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_auto_selected( id ), 1 );
    ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_PREVIOUS );
    ck_assert_uint_eq( xrif_mean_size( id ), 0 );
    header[52] = 8;
    ck_assert_int_eq( xrif_read_header( id, &length, header ), XRIF_ERROR_BADHEADER );
    ck_assert_int_eq( xrif_auto_selected( id ), 1 );
    header[52] = 0;
    ck_assert_int_eq( xrif_read_header( id, &length, header ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_auto_selected( id ), 0 );
    ck_assert_uint_eq( xrif_mean_size( id ), 100 );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_auto_selected( id ), XRIF_ERROR_INVALID_HANDLE );
}
END_TEST

/// paeth
/**
 * Check \ref XRIF_DIFFERENCE_PAETH against an independent signed 16-bit calculation.
 * \ingroup xrif_test_mean
 */
START_TEST( paeth )
{
    int16_t input[] = { -10, 20, 10, -32768, 5, -10, -30, 32767, 8, 3, 2, 1 };
    xrif_t  id      = cube( 4, 1, 1, XRIF_TYPECODE_INT16, XRIF_REORDER_BITPACK, XRIF_COMPRESS_LZ4, 1 );
    ck_assert_int_eq( xrif_set_size( id, 4, 3, 1, 1, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_difference_method( id, XRIF_DIFFERENCE_MEAN_PAETH ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_PAETH );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );
    uint16_t *raw = (uint16_t *)xrif_raw_buffer( id );
    memcpy( raw, input, sizeof input );
    ck_assert_int_eq( xrif_difference( id ), XRIF_NOERROR );
    for( int i = 0; i < 12; ++i )
    {
        int a = i % 4 ? input[i - 1] : 0, b = i >= 4 ? input[i - 4] : 0;
        int c      = i >= 4 && i % 4 ? input[i - 5] : 0;
        int target = a + b - c;
        int l = abs( target - a ), u = abs( target - b ), d = abs( target - c );
        int pred = l <= u && l <= d ? a : u <= d ? b : c;
        ck_assert_uint_eq( raw[i], (uint16_t)( input[i] - pred ) );
    }
    ck_assert_int_eq( xrif_undifference( id ), XRIF_NOERROR );
    ck_assert_int_eq( memcmp( raw, input, sizeof input ), 0 );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

/// Run the MEAN regression suite.
int main( void )
{
#ifndef XRIF_NO_OMP
    omp_set_num_threads( 4 );
#endif
    Suite *suite = suite_create( "mean" );
    TCase *tests = tcase_create( "prediction" );
    tcase_add_loop_test( tests, defaults, 0, 2 );
    tcase_add_test( tests, previous );
    tcase_add_test( tests, reference );
    tcase_add_loop_test( tests, limits, 0, 2 );
    tcase_add_loop_test( tests, mean_roundtrip, 0, 24 );
    tcase_add_test( tests, single );
    tcase_add_test( tests, paeth );
    tcase_add_test( tests, automatic );
    tcase_add_test( tests, metadata );
    suite_add_tcase( suite, tests );
    SRunner *runner = srunner_create( suite );
    srunner_run_all( runner, CK_NORMAL );
    int failures = srunner_ntests_failed( runner );
    srunner_free( runner );
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
