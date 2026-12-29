/** \file xrif_test_api.c
 * \brief Exercise staged operations and public codec and performance accessors.
 */
#include "xrif.h"
#include "optimized_ricecomp.h"
#include <check.h>
#include <string.h>

/// method_names
/**
 * Verify the method names used for human-readable configuration reports.
 * \ingroup xrif_test_api
 */
START_TEST( method_names )
{
    ck_assert_str_eq( xrif_difference_method_string( XRIF_DIFFERENCE_NONE ), "none" );
    ck_assert_str_eq( xrif_difference_method_string( XRIF_DIFFERENCE_PREVIOUS0 ), "previous" );
    ck_assert_str_eq( xrif_difference_method_string( XRIF_DIFFERENCE_PREVIOUS ), "previous" );
    ck_assert_str_eq( xrif_difference_method_string( XRIF_DIFFERENCE_FIRST ), "first" );
    ck_assert_str_eq( xrif_difference_method_string( XRIF_DIFFERENCE_MEAN ), "mean" );
    ck_assert_str_eq( xrif_difference_method_string( XRIF_DIFFERENCE_MEAN_PAETH ), "mean-paeth" );
    ck_assert_str_eq( xrif_difference_method_string( XRIF_DIFFERENCE_TIMESPEC ), "timespec" );
    ck_assert_str_eq( xrif_difference_method_string( XRIF_DIFFERENCE_PIXEL0 ), "pixel0" );
    ck_assert_str_eq( xrif_difference_method_string( XRIF_DIFFERENCE_PIXELL ), "pixell" );
    ck_assert_str_eq( xrif_difference_method_string( XRIF_DIFFERENCE_PAETH ), "paeth" );
    ck_assert_str_eq( xrif_difference_method_string( 999 ), "unknown" );
    ck_assert_str_eq( xrif_reorder_method_string( XRIF_REORDER_NONE ), "none" );
    ck_assert_str_eq( xrif_reorder_method_string( XRIF_REORDER_BYTEPACK ), "bytepack" );
    ck_assert_str_eq( xrif_reorder_method_string( XRIF_REORDER_BYTEPACK_RENIBBLE ), "bytepack w/ renibble" );
    ck_assert_str_eq( xrif_reorder_method_string( XRIF_REORDER_BITPACK ), "bitpack" );
    ck_assert_str_eq( xrif_reorder_method_string( 999 ), "unknown" );
    ck_assert_str_eq( xrif_compress_method_string( XRIF_COMPRESS_NONE ), "none" );
    ck_assert_str_eq( xrif_compress_method_string( XRIF_COMPRESS_LZ4 ), "LZ4" );
    ck_assert_str_eq( xrif_compress_method_string( XRIF_COMPRESS_LZ4HC ), "LZ4HC" );
    ck_assert_str_eq( xrif_compress_method_string( XRIF_COMPRESS_FASTLZ ), "FastLZ" );
    ck_assert_str_eq( xrif_compress_method_string( XRIF_COMPRESS_ZLIB ), "zlib" );
    ck_assert_str_eq( xrif_compress_method_string( XRIF_COMPRESS_ZSTD ), "zstd" );
    ck_assert_str_eq( xrif_compress_method_string( XRIF_COMPRESS_HYBRID ), "hybrid" );
    ck_assert_str_eq( xrif_compress_method_string( XRIF_COMPRESS_RICE ), "Rice" );
    ck_assert_str_eq( xrif_compress_method_string( XRIF_COMPRESS_XZ ), "XZ" );
    ck_assert_str_eq( xrif_compress_method_string( 999 ), "unknown" );
}
END_TEST

/// codec_settings
/**
 * Verify clamping and the lifetime of native compression and decompression contexts.
 * \ingroup xrif_test_api
 */
START_TEST( codec_settings )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), 0 );
    ck_assert_int_eq( xrif_set_lz4_acceleration( id, INT32_MIN ), XRIF_ERROR_BADARG );
    ck_assert_int_eq( xrif_lz4_acceleration( id ), XRIF_LZ4_ACCELERATION_MIN );
    ck_assert_int_eq( xrif_set_lz4_acceleration( id, INT32_MAX ), XRIF_ERROR_BADARG );
    ck_assert_int_eq( xrif_lz4_acceleration( id ), XRIF_LZ4_ACCELERATION_MAX );
    ck_assert_int_eq( xrif_set_lz4_acceleration( id, XRIF_LZ4_ACCELERATION_MIN ), 0 );
    ck_assert_int_eq( xrif_set_fastlz_level( id, INT32_MIN ), XRIF_ERROR_BADARG );
    ck_assert_int_eq( xrif_fastlz_level( id ), 1 );
    ck_assert_int_eq( xrif_set_fastlz_level( id, INT32_MAX ), XRIF_ERROR_BADARG );
    ck_assert_int_eq( xrif_fastlz_level( id ), 2 );
    ck_assert_int_eq( xrif_set_fastlz_level( id, 1 ), 0 );
    ck_assert_int_eq( xrif_set_lz4hc_level( id, INT32_MIN ), XRIF_ERROR_BADARG );
    ck_assert_int_eq( xrif_lz4hc_level( id ), LZ4HC_CLEVEL_MIN );
    ck_assert_int_eq( xrif_set_lz4hc_level( id, INT32_MAX ), XRIF_ERROR_BADARG );
    ck_assert_int_eq( xrif_lz4hc_level( id ), LZ4HC_CLEVEL_MAX );
    ck_assert_int_eq( xrif_set_lz4hc_level( id, LZ4HC_CLEVEL_MIN ), 0 );
    ck_assert_ptr_null( xrif_zstd_cctx( id ) );
    ck_assert_ptr_null( xrif_zstd_dctx( id ) );
#if XRIF_HAVE_ZSTD
    ck_assert_int_eq( xrif_set_compress_method( id, XRIF_COMPRESS_ZSTD ), 0 );
    ck_assert_ptr_nonnull( xrif_zstd_cctx( id ) );
    ck_assert_int_eq( xrif_set_zstd_level( id, INT32_MIN ), 0 );
    ck_assert_int_eq( xrif_zstd_level( id ), ZSTD_minCLevel() );
    ck_assert_int_eq( xrif_set_zstd_level( id, INT32_MAX ), 0 );
    ck_assert_int_eq( xrif_zstd_level( id ), ZSTD_maxCLevel() );
    ck_assert_int_eq( xrif_set_zstd_level( id, 0 ), 0 );
    ck_assert_int_eq( xrif_zstd_level( id ), ZSTD_CLEVEL_DEFAULT );
    ck_assert_int_eq( xrif_set_decompress_method( id, XRIF_COMPRESS_ZSTD ), 0 );
    ck_assert_ptr_nonnull( xrif_zstd_dctx( id ) );
    ck_assert_ptr_null( xrif_zstd_cctx( id ) );
#else
    ck_assert_int_eq( xrif_set_zstd_level( id, 1 ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( xrif_zstd_level( id ), XRIF_ZSTD_LEVEL_DEFAULT );
#endif
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST

/// stage_measurements
/**
 * Verify direct transforms and compare recorded stage rates with recomputed values.
 * \ingroup xrif_test_api
 */
START_TEST( stage_measurements )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), 0 );
    ck_assert_int_eq( xrif_set_size( id, 16, 16, 1, 4, XRIF_TYPECODE_INT16 ), 0 );
    ck_assert_int_eq( xrif_configure( id,
                                      XRIF_DIFFERENCE_PREVIOUS,
                                      _i ? XRIF_REORDER_BYTEPACK_RENIBBLE : XRIF_REORDER_BYTEPACK,
                                      XRIF_COMPRESS_LZ4 ),
                      0 );
    ck_assert_int_eq( xrif_allocate( id ), 0 );
    ck_assert_int_eq( xrif_set_calc_performance( id, 1 ), 0 );
    int16_t samples[1024];
    for( size_t i = 0; i < 1024; ++i )
        samples[i] = (int16_t)( i * 31 );
    char *raw = xrif_raw_buffer( id );
    memcpy( raw, samples, sizeof( samples ) );
    ck_assert_int_eq( _i ? xrif_reorder_bytepack_renibble( id ) : xrif_reorder_bytepack( id ), 0 );
    memset( raw, 0, sizeof( samples ) );
    ck_assert_int_eq( _i ? xrif_unreorder_bytepack_renibble( id ) : xrif_unreorder_bytepack( id ), 0 );
    ck_assert_int_eq( memcmp( raw, samples, sizeof( samples ) ), 0 );
    ck_assert_int_eq( xrif_encode( id ), 0 );
    ck_assert_int_eq( xrif_decode( id ), 0 );
    ck_assert_int_eq( memcmp( raw, samples, sizeof( samples ) ), 0 );
    ck_assert( xrif_encode_time( id ) == xrif_calc_encode_time( id ) );
    ck_assert( xrif_encode_rate( id ) == xrif_calc_encode_rate( id ) );
    ck_assert( xrif_difference_time( id ) == xrif_calc_difference_time( id ) );
    ck_assert( xrif_difference_rate( id ) == xrif_calc_difference_rate( id ) );
    ck_assert( xrif_reorder_time( id ) == xrif_calc_reorder_time( id ) );
    ck_assert( xrif_reorder_rate( id ) == xrif_calc_reorder_rate( id ) );
    ck_assert( xrif_compress_time( id ) == xrif_calc_compress_time( id ) );
    ck_assert( xrif_compress_rate( id ) == xrif_calc_compress_rate( id ) );
    ck_assert( xrif_decode_time( id ) == xrif_calc_decode_time( id ) );
    ck_assert( xrif_decode_rate( id ) == xrif_calc_decode_rate( id ) );
    ck_assert( xrif_decompress_time( id ) == xrif_calc_decompress_time( id ) );
    ck_assert( xrif_decompress_rate( id ) == xrif_calc_decompress_rate( id ) );
    ck_assert( xrif_unreorder_time( id ) == xrif_calc_unreorder_time( id ) );
    ck_assert( xrif_unreorder_rate( id ) == xrif_calc_unreorder_rate( id ) );
    ck_assert( xrif_undifference_time( id ) == xrif_calc_undifference_time( id ) );
    ck_assert( xrif_undifference_rate( id ) == xrif_calc_undifference_rate( id ) );
    struct timespec start = xrif_ts_compress_start( id ), end = xrif_ts_compress_done( id );
    ck_assert( xrif_ts_difference( &end, &start ) == xrif_compress_time( id ) );
    start = xrif_ts_decompress_start( id );
    end   = xrif_ts_unreorder_start( id );
    ck_assert( xrif_ts_difference( &end, &start ) == xrif_decompress_time( id ) );
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST

/// rice_long_quotient
/**
 * Check long Rice quotients spanning a word and every truncated prefix of the stream.
 * \ingroup xrif_test_api
 */
START_TEST( rice_long_quotient )
{
    uint16_t input[32] = { 0 }, output[32];
    input[31]          = _i ? 39 : 21;
    unsigned char stream[72];
    int           bytes = xrif_rice16_encode( input, 32, stream, sizeof( stream ) );
    ck_assert_int_gt( bytes, 8 );
    for( int n = 0; n < bytes; ++n )
        ck_assert_int_ne( xrif_rice16_decode( stream, n, output, 32 ), 0 );
    ck_assert_int_eq( xrif_rice16_decode( stream, bytes, output, 32 ), 0 );
    ck_assert_int_eq( memcmp( input, output, sizeof( input ) ), 0 );
    memset( stream, 0, sizeof( stream ) );
    stream[2] = 0xe0;
    ck_assert_int_ne( xrif_rice16_decode( stream, sizeof( stream ), output, 32 ), 0 );
}
END_TEST

/// rice_invalid_symbols
/** Reject incomplete block tags, literals, oversized quotients and partial remainders.
 * \ingroup xrif_test_api
 */
START_TEST( rice_invalid_symbols )
{
    unsigned char stream[12] = { 0 };
    uint16_t      pixels[65] = { 0 };
    ck_assert_int_eq( xrif_rice16_encode( pixels, 65, stream, sizeof( stream ) ), -1 );
    // The two zero block tags account for only the first 64 samples.
    ck_assert_int_ne( xrif_rice16_decode( stream, 3, pixels, 65 ), 0 );
    stream[2] = 0xf0;
    ck_assert_int_ne( xrif_rice16_decode( stream, 4, pixels, 1 ), 0 );
    // k = 13. Quotient eight exceeds UINT16_MAX even with a zero remainder.
    stream[2] = 0xe0;
    stream[3] = 0x08;
    ck_assert_int_ne( xrif_rice16_decode( stream, 6, pixels, 1 ), 0 );
    // k = 6. The stop bit after 27 zeros leaves no room for the remainder.
    stream[2] = 0x70;
    stream[3] = 0;
    stream[5] = 1;
    ck_assert_int_ne( xrif_rice16_decode( stream, 6, pixels, 1 ), 0 );
}
END_TEST

/// Run the public interface checks.
int main( void )
{
    Suite *suite = suite_create( "api" );
    TCase *tests = tcase_create( "accessors" );
    tcase_add_test( tests, method_names );
    tcase_add_test( tests, rice_invalid_symbols );
    tcase_add_test( tests, codec_settings );
    tcase_add_loop_test( tests, stage_measurements, 0, 2 );
    tcase_add_loop_test( tests, rice_long_quotient, 0, 2 );
    suite_add_tcase( suite, tests );
    SRunner *runner = srunner_create( suite );
    srunner_run_all( runner, CK_NORMAL );
    int failed = srunner_ntests_failed( runner );
    srunner_free( runner );
    return failed != 0;
}
