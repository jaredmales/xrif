/** \file xrif_test_configuration.c
 * \brief Configuration, optional-codec, live zlib option, and performance regressions.
 */

#include "../src/xrif.h"
#include <check.h>
#include <stdlib.h>
#include <string.h>

/// \cond
#if XRIF_HAVE_ZLIB && defined( XRIF_TEST_ZLIB_FAILURES )
static int fail_stream_allocation;
/// Fail the next wrapper allocation; internal zlib allocations remain the backend's responsibility.
static void *stream_calloc( size_t count, size_t bytes )
{
    if( fail_stream_allocation )
    {
        fail_stream_allocation = 0;
        return NULL;
    }
    return calloc( count, bytes );
}
    #define calloc stream_calloc
    #include "../src/xrif_compress_zlib.c"
    #undef calloc
#endif

static const int methods[] = { XRIF_COMPRESS_NONE,
                               XRIF_COMPRESS_LZ4,
                               XRIF_COMPRESS_LZ4HC,
                               XRIF_COMPRESS_FASTLZ,
                               XRIF_COMPRESS_ZLIB,
                               XRIF_COMPRESS_ZSTD };

/// Configure a small valid handle with real owned buffers.
static xrif_t configured( int method )
{
    xrif_t h;
    ck_assert_int_eq( xrif_new( &h ), XRIF_NOERROR );
    h->m_compress_on_raw = 0;
    ck_assert_int_eq( xrif_set_size( h, 4096, 1, 1, 1, XRIF_TYPECODE_UINT8 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_configure( h, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, method ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( h ), XRIF_NOERROR );
    return h;
}

/// Rejected configuration must retain context identity, options, buffers, and all other fields.
static void unchanged( xrif_t h, const xrif_handle *before )
{
    ck_assert_int_eq( memcmp( h, before, sizeof( *h ) ), 0 );
}
/// \endcond

/// \test \ref xrif_set_compress_direction and other configuration entry points check null before dereference.
START_TEST( null_configuration )
{
    ck_assert_int_eq( xrif_set_compress_direction( NULL, XRIF_DIRECTION_DECOMPRESS ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_set_compress_method( NULL, XRIF_COMPRESS_LZ4 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_set_decompress_method( NULL, XRIF_COMPRESS_LZ4 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_set_compress_method_direction( NULL, XRIF_COMPRESS_LZ4, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_configure( NULL, -1, -1, -1 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_set_difference_method( NULL, -1 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_set_reorder_method( NULL, -1 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_set_lz4_acceleration( NULL, 1 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_set_lz4hc_level( NULL, 1 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_set_fastlz_level( NULL, 1 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_set_zlib_level( NULL, 1 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_set_zlib_strategy( NULL, 1 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_set_zstd_level( NULL, 1 ), XRIF_ERROR_NULLPTR );
    xrif_error_t ( *calls[] )( xrif_t ) = { xrif_setup_zlib,
                                            xrif_shutdown_zlib,
                                            xrif_setup_zstd,
                                            xrif_shutdown_zstd,
                                            xrif_compress_zlib,
                                            xrif_decompress_zlib,
                                            xrif_compress_zstd,
                                            xrif_decompress_zstd,
                                            xrif_reorder,
                                            xrif_unreorder,
                                            xrif_reorder_none,
                                            xrif_unreorder_none };
    for( size_t i = 0; i < sizeof( calls ) / sizeof( calls[0] ); ++i )
        ck_assert_int_eq( calls[i]( NULL ), XRIF_ERROR_NULLPTR );
}
END_TEST

/// \test Invalid \ref xrif_set_compress_method_direction requests preserve valid live configurations.
START_TEST( invalid_configuration )
{
    xrif_t h = configured( methods[_i] );
    if( methods[_i] == XRIF_COMPRESS_FASTLZ )
    {
        /* Keep this test out of the separately tracked FastLZ word-alignment path. */
        ck_assert_int_eq( xrif_set_size( h, 8, 1, 1, 1, XRIF_TYPECODE_UINT8 ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_allocate( h ), XRIF_NOERROR );
    }
    const int directions[] = { XRIF_DIRECTION_COMPRESS, XRIF_DIRECTION_DECOMPRESS };
    for( size_t di = 0; di < sizeof( directions ) / sizeof( directions[0] ); ++di )
    {
        ck_assert_int_eq( xrif_set_compress_direction( h, directions[di] ), XRIF_NOERROR );
        xrif_handle before = *h;
        ck_assert_int_eq( xrif_set_compress_method( h, 123456 ), XRIF_ERROR_BADARG );
        unchanged( h, &before );
        ck_assert_int_eq( xrif_set_decompress_method( h, 123456 ), XRIF_ERROR_BADARG );
        unchanged( h, &before );
        ck_assert_int_eq( xrif_set_compress_direction( h, 123456 ), XRIF_ERROR_BADARG );
        unchanged( h, &before );
        ck_assert_int_eq( xrif_set_compress_method_direction( h, XRIF_COMPRESS_LZ4, 123456 ), XRIF_ERROR_BADARG );
        unchanged( h, &before );
    }
    /* Contexts retained after errors must still support a real encode/decode. */
    ck_assert_int_eq( xrif_set_compress_direction( h, XRIF_DIRECTION_COMPRESS ), XRIF_NOERROR );
    memset( h->m_raw_buffer, 'A', h->m_raw_size );
    ck_assert_int_eq( xrif_encode( h ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_compress_direction( h, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_decode( h ), XRIF_NOERROR );
    for( size_t i = 0; i < h->m_raw_size; ++i )
        ck_assert_int_eq( h->m_raw_buffer[i], 'A' );
    ck_assert_int_eq( xrif_delete( h ), XRIF_NOERROR );
}
END_TEST

/// \test Disabled codec APIs remain linkable, reject payload operations, and retain readable header metadata.
START_TEST( unavailable_codec )
{
    int         zlib   = _i == 0;
    int         method = zlib ? XRIF_COMPRESS_ZLIB : XRIF_COMPRESS_ZSTD;
    xrif_t      h      = configured( XRIF_COMPRESS_LZ4 );
    xrif_handle before = *h;
    ck_assert_int_eq( xrif_set_compress_method( h, method ), XRIF_ERROR_NOTIMPL );
    unchanged( h, &before );
    ck_assert_int_eq( xrif_set_decompress_method( h, method ), XRIF_ERROR_NOTIMPL );
    unchanged( h, &before );
    ck_assert_int_eq( zlib ? xrif_set_zlib_level( h, 1 ) : xrif_set_zstd_level( h, 1 ), XRIF_ERROR_NOTIMPL );
    if( zlib )
        ck_assert_int_eq( xrif_set_zlib_strategy( h, 0 ), XRIF_ERROR_NOTIMPL );
    unchanged( h, &before );
    ck_assert_int_eq( zlib ? xrif_setup_zlib( h ) : xrif_setup_zstd( h ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( zlib ? xrif_compress_zlib( h ) : xrif_compress_zstd( h ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( zlib ? xrif_decompress_zlib( h ) : xrif_decompress_zstd( h ), XRIF_ERROR_NOTIMPL );
    ck_assert( ( zlib ? xrif_min_compressed_size_zlib( h ) : xrif_min_compressed_size_zstd( h ) ) == 0 );
    unchanged( h, &before );
    h->m_compress_method = method;
    h->m_compressed_size = 20;
    char header[XRIF_HEADER_SIZE];
    ck_assert_int_eq( xrif_write_header( header, h ), XRIF_NOERROR );
    xrif_t out;
    ck_assert_int_eq( xrif_new( &out ), XRIF_NOERROR );
    uint32_t length;
    ck_assert_int_eq( xrif_read_header_sized( out, &length, header, sizeof( header ) ), XRIF_NOERROR );
    ck_assert_int_eq( out->m_compress_method, method );
    ck_assert_int_eq( xrif_set_compress_direction( out, XRIF_DIRECTION_DECOMPRESS ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( xrif_compress( h ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( xrif_decompress( h ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( xrif_delete( out ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_delete( h ), XRIF_NOERROR );
}
END_TEST

#if XRIF_HAVE_ZLIB
/// \cond
/// Compare a reused compressor against one initialized with the same options before any stream exists.
static void zlib_matches_fresh( xrif_t h )
{
    xrif_t fresh = configured( XRIF_COMPRESS_NONE );
    ck_assert_int_eq( xrif_set_zlib_level( fresh, h->m_zlib_level ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_zlib_strategy( fresh, h->m_zlib_strategy ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_compress_method( fresh, XRIF_COMPRESS_ZLIB ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( fresh ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( h ), XRIF_NOERROR );
    for( size_t i = 0; i < h->m_raw_size; ++i )
        fresh->m_raw_buffer[i] = h->m_raw_buffer[i] = (char)( ( i / 19 ) % 7 );
    ck_assert_int_eq( xrif_encode( fresh ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_encode( h ), XRIF_NOERROR );
    ck_assert( h->m_compressed_size == fresh->m_compressed_size );
    ck_assert_int_eq( memcmp( h->m_compressed_buffer, fresh->m_compressed_buffer, h->m_compressed_size ), 0 );
    if( h->m_zlib_level == 0 )
        ck_assert( h->m_compressed_size > h->m_raw_size );
    ck_assert_int_eq( xrif_delete( fresh ), XRIF_NOERROR );
}
/// \endcond

/// \test \ref xrif_set_zlib_level / \ref xrif_set_zlib_strategy immediately update reused compressors.
START_TEST( zlib_options )
{
    xrif_t h           = configured( XRIF_COMPRESS_ZLIB );
    int    saved_level = h->m_zlib_level;
    h->m_zlib_level    = 99; /* Force initialization failure through writable metadata. */
    xrif_handle before = *h;
    ck_assert_int_eq( xrif_set_compress_method( h, XRIF_COMPRESS_ZLIB ), XRIF_ERROR_LIBERR + Z_STREAM_ERROR );
    unchanged( h, &before );
    h->m_zlib_level    = saved_level;
    const int levels[] = { 0, 9, 6 };
    for( size_t li = 0; li < sizeof( levels ) / sizeof( levels[0] ); ++li )
        for( int strategy = 0; strategy <= 4; ++strategy )
        {
            ck_assert_int_eq( xrif_set_zlib_level( h, levels[li] ), XRIF_NOERROR );
            ck_assert_int_eq( xrif_set_zlib_strategy( h, strategy ), XRIF_NOERROR );
            zlib_matches_fresh( h );
        }
    ck_assert_int_eq( xrif_set_zlib_level( h, -1 ), XRIF_ERROR_BADARG );
    ck_assert_int_eq( h->m_zlib_level, XRIF_ZLIB_LEVEL_DEFAULT );
    zlib_matches_fresh( h );
    ck_assert_int_eq( xrif_set_zlib_strategy( h, 5 ), XRIF_ERROR_BADARG );
    ck_assert_int_eq( h->m_zlib_strategy, XRIF_ZLIB_STRATEGY_DEFAULT );
    zlib_matches_fresh( h );
    ck_assert_int_eq( xrif_set_compress_direction( h, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
    z_stream *stream = h->m_zlib_stream;
    ck_assert_int_eq( xrif_set_zlib_level( h, 0 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_zlib_strategy( h, Z_DEFAULT_STRATEGY ), XRIF_NOERROR );
    ck_assert_ptr_eq( h->m_zlib_stream, stream );
    memset( h->m_raw_buffer, 0, h->m_raw_size );
    ck_assert_int_eq( xrif_decode( h ), XRIF_NOERROR );
    for( size_t i = 0; i < h->m_raw_size; ++i )
        ck_assert_int_eq( h->m_raw_buffer[i], (int)( ( i / 19 ) % 7 ) );
    ck_assert_int_eq( xrif_set_compress_direction( h, XRIF_DIRECTION_COMPRESS ), XRIF_NOERROR );
    zlib_matches_fresh( h );
    ck_assert_int_eq( xrif_delete( h ), XRIF_NOERROR );
}
END_TEST

    #if defined( XRIF_TEST_ZLIB_FAILURES )
/// \test Zlib replacement allocation failure leaves live options/contexts intact and retryable.
START_TEST( zlib_allocation_failure )
{
    xrif_t      h          = configured( XRIF_COMPRESS_ZLIB );
    xrif_handle before     = *h;
    fail_stream_allocation = 1;
    ck_assert_int_eq( xrif_set_zlib_level( h, 0 ), XRIF_ERROR_MALLOC );
    ck_assert_int_eq( fail_stream_allocation, 0 );
    unchanged( h, &before );
    fail_stream_allocation = 1;
    ck_assert_int_eq( xrif_set_zlib_strategy( h, 0 ), XRIF_ERROR_MALLOC );
    ck_assert_int_eq( fail_stream_allocation, 0 );
    unchanged( h, &before );
    fail_stream_allocation = 1;
    ck_assert_int_eq( xrif_set_compress_direction( h, XRIF_DIRECTION_DECOMPRESS ), XRIF_ERROR_MALLOC );
    ck_assert_int_eq( fail_stream_allocation, 0 );
    unchanged( h, &before );
    zlib_matches_fresh( h );
    ck_assert_int_eq( xrif_delete( h ), XRIF_NOERROR );
}
END_TEST
    #endif
#endif

/// \test \ref xrif_difference_time / \ref xrif_reorder_time and rates use their own stage boundaries.
START_TEST( performance_stages )
{
    xrif_t h                 = configured( XRIF_COMPRESS_NONE );
    h->m_raw_size            = 120;
    h->m_ts_difference_start = (struct timespec){ 10, 250000000 };
    h->m_ts_reorder_start    = (struct timespec){ 11, 750000000 };
    h->m_ts_compress_start   = (struct timespec){ 15, 0 };
    ck_assert_double_eq_tol( xrif_difference_time( h ), 1.5, 1e-12 );
    ck_assert_double_eq_tol( xrif_reorder_time( h ), 3.25, 1e-12 );
    ck_assert_double_eq_tol( xrif_difference_rate( h ), 80.0, 1e-12 );
    ck_assert_double_eq_tol( xrif_reorder_rate( h ), 120.0 / 3.25, 1e-12 );
    ck_assert_int_eq( xrif_set_size( h, 1024, 1, 1, 2, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_configure( h, XRIF_DIFFERENCE_PIXEL0, XRIF_REORDER_BYTEPACK, XRIF_COMPRESS_LZ4 ),
                      XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( h ), XRIF_NOERROR );
    for( size_t i = 0; i < h->m_raw_size / 2; ++i )
        ( (int16_t *)h->m_raw_buffer )[i] = (int16_t)( i % 31 );
    ck_assert_int_eq( xrif_encode( h ), XRIF_NOERROR );
    double difference = xrif_ts_difference( &h->m_ts_reorder_start, &h->m_ts_difference_start );
    double reorder    = xrif_ts_difference( &h->m_ts_compress_start, &h->m_ts_reorder_start );
    ck_assert_double_eq( h->m_difference_time, difference );
    ck_assert_double_eq( h->m_reorder_time, reorder );
    ck_assert( difference > 0 && reorder > 0 );
    ck_assert_double_eq( h->m_difference_rate, h->m_raw_size / difference );
    ck_assert_double_eq( h->m_reorder_rate, h->m_raw_size / reorder );
    ck_assert_int_eq( xrif_delete( h ), XRIF_NOERROR );
}
END_TEST

/// Run configuration regressions for this build's enabled and disabled codecs.
int main( void )
{
    Suite *suite = suite_create( "configuration" );
    TCase *tests = tcase_create( "contracts" );
    tcase_add_test( tests, null_configuration );
    for( int i = 0; i < 6; ++i )
    {
        if( ( i == 4 && !XRIF_HAVE_ZLIB ) || ( i == 5 && !XRIF_HAVE_ZSTD ) )
            continue;
        tcase_add_loop_test( tests, invalid_configuration, i, i + 1 );
    }
    if( !XRIF_HAVE_ZLIB )
        tcase_add_loop_test( tests, unavailable_codec, 0, 1 );
    if( !XRIF_HAVE_ZSTD )
        tcase_add_loop_test( tests, unavailable_codec, 1, 2 );
#if XRIF_HAVE_ZLIB
    tcase_add_test( tests, zlib_options );
    #if defined( XRIF_TEST_ZLIB_FAILURES )
    tcase_add_test( tests, zlib_allocation_failure );
    #endif
#endif
    tcase_add_test( tests, performance_stages );
    suite_add_tcase( suite, tests );
    SRunner *runner = srunner_create( suite );
    srunner_run_all( runner, CK_NORMAL );
    int failures = srunner_ntests_failed( runner );
    srunner_free( runner );
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
