/** \file xrif_test_configuration.c
 * \brief Configuration, optional-codec, live zlib option, and performance regressions.
 */

/* Private fixtures exercise deliberately invalid state and allocation boundaries. */
#include "../src/xrif_internal.h"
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
/// Count deflater initializations, including those that use stack-local z_stream storage.
static unsigned deflater_calls;
static int      fail_deflater;
static int      test_deflate_init(
         z_streamp stream, int level, int method, int bits, int memory, int strategy, const char *version, int bytes )
{
    ++deflater_calls;
    if( fail_deflater )
        return Z_MEM_ERROR;
    return deflateInit2_( stream, level, method, bits, memory, strategy, version, bytes );
}
    #define deflateInit2_ test_deflate_init
    #define calloc stream_calloc
    #include "../src/xrif_compress_zlib.c"
    #undef calloc
    #undef deflateInit2_
#endif

static const int methods[] = { XRIF_COMPRESS_NONE,
                               XRIF_COMPRESS_LZ4,
                               XRIF_COMPRESS_LZ4HC,
                               XRIF_COMPRESS_FASTLZ,
                               XRIF_COMPRESS_ZLIB,
                               XRIF_COMPRESS_ZSTD };

/// Configure a small valid handle with real owned buffers.
static xrif_context configured( int method )
{
    xrif_context h;
    ck_assert_int_eq( xrif_impl_new( &h ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_set_compress_on_raw( h, 0 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_set_size( h, 4096, 1, 1, 1, XRIF_TYPECODE_UINT8 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, method ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_allocate( h ), XRIF_NOERROR );
    return h;
}

/// Configure a small valid handle with real owned buffers.
static xrif_t public_handle( int method )
{
    xrif_t h;
    ck_assert_int_eq( xrif_new( &h ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_compress_on_raw( h, 0 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( h, 4096, 1, 1, 1, XRIF_TYPECODE_UINT8 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_configure( h, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, method ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( h ), XRIF_NOERROR );
    return h;
}

/// Rejected configuration must retain context identity, options, buffers, and all other fields.
static void unchanged( xrif_context h, const xrif_handle *before )
{
    ck_assert_int_eq( memcmp( h, before, sizeof( *h ) ), 0 );
}
/// \endcond

/// null_configuration
/**
 * xrif_set_compress_direction() and other configuration entry points reject zero IDs.
 * \ingroup xrif_test_configuration
 */
START_TEST( null_configuration )
{
    ck_assert_int_eq( xrif_compress_direction( XRIF_NULL_HANDLE ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_set_omp_parallel( XRIF_NULL_HANDLE, 1 ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_set_omp_numthreads( XRIF_NULL_HANDLE, 1 ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_set_compressed_size( XRIF_NULL_HANDLE, 1 ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_set_compress_on_raw( XRIF_NULL_HANDLE, 1 ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_set_calc_performance( XRIF_NULL_HANDLE, 1 ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_calc_performance( XRIF_NULL_HANDLE ), 0 );
    ck_assert_int_eq( xrif_compress_on_raw( XRIF_NULL_HANDLE ), 0 );
    ck_assert_int_eq( xrif_set_compress_direction( XRIF_NULL_HANDLE, XRIF_DIRECTION_DECOMPRESS ),
                      XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_set_compress_method( XRIF_NULL_HANDLE, XRIF_COMPRESS_LZ4 ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_set_decompress_method( XRIF_NULL_HANDLE, XRIF_COMPRESS_LZ4 ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_set_compress_method_direction( XRIF_NULL_HANDLE, XRIF_COMPRESS_LZ4, 0 ),
                      XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_configure( XRIF_NULL_HANDLE, -1, -1, -1 ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_set_difference_method( XRIF_NULL_HANDLE, -1 ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_set_reorder_method( XRIF_NULL_HANDLE, -1 ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_set_lz4_acceleration( XRIF_NULL_HANDLE, 1 ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_set_lz4hc_level( XRIF_NULL_HANDLE, 1 ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_set_fastlz_level( XRIF_NULL_HANDLE, 1 ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_set_zlib_level( XRIF_NULL_HANDLE, 1 ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_set_zlib_strategy( XRIF_NULL_HANDLE, 1 ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_set_zstd_level( XRIF_NULL_HANDLE, 1 ), XRIF_ERROR_INVALID_HANDLE );
}
END_TEST

/// null_operations
/**
 * xrif_encode(), xrif_decode() and individual pipeline operations reject a zero ID.
 * \ingroup xrif_test_configuration
 */
START_TEST( null_operations )
{
#ifdef __DOXY_ONLY__
    xrif_encode();
    xrif_decode();
#endif
    xrif_error_t ( *calls[] )( xrif_t ) = {
        xrif_reset,          xrif_delete,           xrif_encode,          xrif_decode,
        xrif_difference,     xrif_undifference,     xrif_compress,        xrif_decompress,
        xrif_compress_none,  xrif_decompress_none,  xrif_compress_lz4,    xrif_decompress_lz4,
        xrif_compress_lz4hc, xrif_decompress_lz4hc, xrif_compress_fastlz, xrif_decompress_fastlz,
        xrif_setup_zlib,     xrif_shutdown_zlib,    xrif_setup_zstd,      xrif_shutdown_zstd,
        xrif_compress_zlib,  xrif_decompress_zlib,  xrif_compress_zstd,   xrif_decompress_zstd,
        xrif_reorder,        xrif_unreorder,        xrif_reorder_none,    xrif_unreorder_none };
    for( size_t i = 0; i < sizeof( calls ) / sizeof( calls[0] ); ++i )
        ck_assert_int_eq( calls[i]( XRIF_NULL_HANDLE ), XRIF_ERROR_INVALID_HANDLE );
}
END_TEST

/// null_accessors
/**
 * Geometry, configuration and codec accessors return their documented invalid-ID values.
 * \ingroup xrif_test_configuration
 */
START_TEST( null_accessors )
{
    ck_assert( xrif_width( XRIF_NULL_HANDLE ) == 0 );
    ck_assert( xrif_height( XRIF_NULL_HANDLE ) == 0 );
    ck_assert( xrif_depth( XRIF_NULL_HANDLE ) == 0 );
    ck_assert( xrif_frames( XRIF_NULL_HANDLE ) == 0 );
    ck_assert( xrif_type_code( XRIF_NULL_HANDLE ) == 0 );
    ck_assert( xrif_data_size( XRIF_NULL_HANDLE ) == 0 );
    ck_assert( xrif_raw_size( XRIF_NULL_HANDLE ) == 0 );
    ck_assert( xrif_compressed_size( XRIF_NULL_HANDLE ) == 0 );
    ck_assert_int_eq( xrif_difference_method( XRIF_NULL_HANDLE ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_reorder_method( XRIF_NULL_HANDLE ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_compress_method( XRIF_NULL_HANDLE ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_omp_parallel( XRIF_NULL_HANDLE ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_omp_numthreads( XRIF_NULL_HANDLE ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_lz4_acceleration( XRIF_NULL_HANDLE ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_lz4hc_level( XRIF_NULL_HANDLE ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_fastlz_level( XRIF_NULL_HANDLE ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_zlib_level( XRIF_NULL_HANDLE ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_zlib_strategy( XRIF_NULL_HANDLE ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_zstd_level( XRIF_NULL_HANDLE ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_ptr_null( xrif_zlib_stream( XRIF_NULL_HANDLE ) );
    ck_assert_ptr_null( xrif_zstd_cctx( XRIF_NULL_HANDLE ) );
    ck_assert_ptr_null( xrif_zstd_dctx( XRIF_NULL_HANDLE ) );
}
END_TEST

/// missing_codec_storage
/**
 * xrif_compress() checks both buffers. It and xrif_decompress() require live codec contexts.
 * \ingroup xrif_test_configuration
 */
START_TEST( missing_codec_storage )
{
#ifdef __DOXY_ONLY__
    xrif_compress();
    xrif_decompress();
#endif
    xrif_context h = configured( methods[_i] );
    /* Borrow the buffers and contexts so the owning handle stays intact for cleanup. */
    xrif_handle missing        = *h;
    missing.m_reordered_buffer = NULL;
    ck_assert_int_eq( xrif_impl_compress( &missing ), XRIF_ERROR_NOT_SETUP );
    missing                     = *h;
    missing.m_compressed_buffer = NULL;
    ck_assert_int_eq( xrif_impl_compress( &missing ), XRIF_ERROR_NOT_SETUP );
    missing                   = *h;
    missing.m_compress_on_raw = 1;
    missing.m_raw_buffer      = NULL;
    ck_assert_int_eq( xrif_impl_compress( &missing ), XRIF_ERROR_NOT_SETUP );
    if( methods[_i] == XRIF_COMPRESS_ZLIB || methods[_i] == XRIF_COMPRESS_ZSTD )
    {
        xrif_error_t ( *release_context )( xrif_context ) =
            methods[_i] == XRIF_COMPRESS_ZLIB ? xrif_impl_shutdown_zlib : xrif_impl_shutdown_zstd;
        memset( h->m_reordered_buffer, 'A', h->m_raw_size );
        ck_assert_int_eq( xrif_impl_compress( h ), XRIF_NOERROR );
        ck_assert_int_eq( release_context( h ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_impl_compress( h ), XRIF_ERROR_INVALIDCONFIG );
        ck_assert_int_eq( xrif_impl_set_compress_direction( h, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
        ck_assert_int_eq( release_context( h ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_impl_decompress( h ), XRIF_ERROR_INVALIDCONFIG );
    }
    ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
}
END_TEST

/// parallel_settings
/**
 * xrif_set_omp_parallel() and xrif_set_omp_numthreads() store configuration in all builds.
 * \ingroup xrif_test_configuration
 */
START_TEST( parallel_settings )
{
    xrif_t h;
    ck_assert_int_eq( xrif_new( &h ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_omp_parallel( h ), 0 );
    ck_assert_int_eq( xrif_omp_numthreads( h ), 1 );
    ck_assert_int_eq( xrif_set_omp_parallel( h, 2 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_omp_parallel( h ), 1 );
    ck_assert_int_eq( xrif_set_omp_numthreads( h, 4 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_omp_numthreads( h, 0 ), XRIF_ERROR_BADARG );
    ck_assert_int_eq( xrif_set_omp_numthreads( h, -1 ), XRIF_ERROR_BADARG );
    ck_assert_int_eq( xrif_omp_numthreads( h ), 4 );
    ck_assert_int_eq( xrif_set_omp_parallel( h, -1 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_omp_parallel( h ), 0 );
    ck_assert_int_eq( xrif_delete( h ), XRIF_NOERROR );
}
END_TEST

/// buffer_accessors
/**
 * Buffer accessors track ownership and byte capacities independently of xrif_compress_on_raw().
 * \ingroup xrif_test_configuration
 */
START_TEST( buffer_accessors )
{
    xrif_t h = public_handle( XRIF_COMPRESS_NONE );
    ck_assert_int_eq( xrif_compress_on_raw( h ), 0 );
    ck_assert_int_eq( xrif_own_raw( h ), 1 );
    ck_assert_int_eq( xrif_own_reordered( h ), 1 );
    ck_assert_int_eq( xrif_own_compressed( h ), 1 );
    char raw[4096], reordered[4100], compressed[4112];
    ck_assert_int_eq( xrif_set_raw( h, raw, sizeof( raw ) ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_own_raw( h ), 0 );
    ck_assert_int_eq( xrif_own_reordered( h ), 1 );
    ck_assert_int_eq( xrif_own_compressed( h ), 1 );
    ck_assert_int_eq( xrif_set_reordered( h, reordered, sizeof( reordered ) ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_own_reordered( h ), 0 );
    ck_assert_int_eq( xrif_own_compressed( h ), 1 );
    ck_assert_int_eq( xrif_set_compressed( h, compressed, sizeof( compressed ) ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_compress_on_raw( h, 2 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_compress_on_raw( h ), 1 );
    ck_assert_ptr_eq( xrif_raw_buffer( h ), raw );
    ck_assert_ptr_eq( xrif_reordered_buffer( h ), reordered );
    ck_assert_ptr_eq( xrif_compressed_buffer( h ), compressed );
    ck_assert_uint_eq( xrif_raw_buffer_size( h ), sizeof( raw ) );
    ck_assert_uint_eq( xrif_reordered_buffer_size( h ), sizeof( reordered ) );
    ck_assert_uint_eq( xrif_compressed_buffer_size( h ), sizeof( compressed ) );
    ck_assert_int_eq( xrif_own_raw( h ), 0 );
    ck_assert_int_eq( xrif_own_reordered( h ), 0 );
    ck_assert_int_eq( xrif_own_compressed( h ), 0 );
    ck_assert_int_eq( xrif_reset( h ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_compress_on_raw( h ), 1 );
    for( int i = 0; i < 2; ++i )
    {
        xrif_t empty = i ? h : XRIF_NULL_HANDLE;
        ck_assert_ptr_null( xrif_raw_buffer( empty ) );
        ck_assert_ptr_null( xrif_reordered_buffer( empty ) );
        ck_assert_ptr_null( xrif_compressed_buffer( empty ) );
        ck_assert_uint_eq( xrif_raw_buffer_size( empty ), 0 );
        ck_assert_uint_eq( xrif_reordered_buffer_size( empty ), 0 );
        ck_assert_uint_eq( xrif_compressed_buffer_size( empty ), 0 );
        ck_assert_int_eq( xrif_own_raw( empty ), 0 );
        ck_assert_int_eq( xrif_own_reordered( empty ), 0 );
        ck_assert_int_eq( xrif_own_compressed( empty ), 0 );
    }
    ck_assert_int_eq( xrif_delete( h ), XRIF_NOERROR );
}
END_TEST

/// payload_and_performance
/**
 * xrif_set_compressed_size() supplies headerless input while xrif_compression_ratio()
 * retains the last measured result across changes to the live sizes and unmeasured encodes.
 * \ingroup xrif_test_configuration
 */
START_TEST( payload_and_performance )
{
    xrif_t h = public_handle( XRIF_COMPRESS_LZ4 );
    ck_assert_int_eq( xrif_calc_performance( h ), 1 );
    memset( xrif_raw_buffer( h ), 'A', xrif_raw_size( h ) );
    ck_assert_int_eq( xrif_encode( h ), XRIF_NOERROR );
    size_t bytes = xrif_compressed_size( h );
    double ratio = xrif_calc_compression_ratio( h );
    ck_assert( ratio > 0 && ratio < 1 );
    ck_assert_double_eq( xrif_compression_ratio( h ), ratio );
    ck_assert_int_eq( xrif_set_compressed_size( h, 0 ), XRIF_NOERROR );
    ck_assert_double_eq( xrif_calc_compression_ratio( h ), 0.0 );
    ck_assert_double_eq( xrif_compression_ratio( h ), ratio );
    ck_assert_int_eq( xrif_set_compressed_size( h, SIZE_MAX ), XRIF_NOERROR );
    ck_assert( xrif_compressed_size( h ) == SIZE_MAX );
    ck_assert_int_ne( xrif_decode( h ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_compressed_size( h, bytes ), XRIF_NOERROR );
    memset( xrif_raw_buffer( h ), 0, xrif_raw_size( h ) );
    ck_assert_int_eq( xrif_decode( h ), XRIF_NOERROR );
    for( size_t i = 0; i < xrif_raw_size( h ); ++i )
        ck_assert_int_eq( xrif_raw_buffer( h )[i], 'A' );
    ck_assert_int_eq( xrif_set_calc_performance( h, 0 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_calc_performance( h ), 0 );
    ck_assert_int_eq( xrif_set_compress_method( h, XRIF_COMPRESS_NONE ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_encode( h ), XRIF_NOERROR );
    ck_assert_double_eq( xrif_calc_compression_ratio( h ), 1.0 );
    ck_assert_double_eq( xrif_compression_ratio( h ), ratio );
    ck_assert_int_eq( xrif_set_calc_performance( h, 2 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_calc_performance( h ), 1 );
    ck_assert_int_eq( xrif_encode( h ), XRIF_NOERROR );
    ck_assert_double_eq( xrif_compression_ratio( h ), 1.0 );
    ck_assert_int_eq( xrif_delete( h ), XRIF_NOERROR );
}
END_TEST

/// stored_measurements
/**
 * Timestamp and cached output getters return the exact stored fields and zero on reset or NULL.
 * \ingroup xrif_test_configuration
 */
START_TEST( stored_measurements )
{
    xrif_handle handle;
    xrif_context h = &handle;
    memset( h, 0xff, sizeof( *h ) );
    ck_assert_int_eq( xrif_impl_initialize_handle( h ), XRIF_NOERROR );
    struct
    {
        struct timespec ( *m_read )( xrif_context );
        struct timespec *m_field;
    } timestamps[] = {
        { xrif_impl_ts_difference_start, &h->m_ts_difference_start },
        { xrif_impl_ts_reorder_start, &h->m_ts_reorder_start },
        { xrif_impl_ts_compress_start, &h->m_ts_compress_start },
        { xrif_impl_ts_compress_done, &h->m_ts_compress_done },
        { xrif_impl_ts_decompress_start, &h->m_ts_decompress_start },
        { xrif_impl_ts_unreorder_start, &h->m_ts_unreorder_start },
        { xrif_impl_ts_undifference_start, &h->m_ts_undifference_start },
        { xrif_impl_ts_undifference_done, &h->m_ts_undifference_done },
    };
    struct
    {
        double ( *m_read )( xrif_context );
        double *m_field;
    } results[] = {
        { xrif_impl_compression_ratio, &h->m_compression_ratio },
        { xrif_impl_encode_time, &h->m_encode_time },
        { xrif_impl_encode_rate, &h->m_encode_rate },
        { xrif_impl_difference_time, &h->m_difference_time },
        { xrif_impl_difference_rate, &h->m_difference_rate },
        { xrif_impl_reorder_time, &h->m_reorder_time },
        { xrif_impl_reorder_rate, &h->m_reorder_rate },
        { xrif_impl_compress_time, &h->m_compress_time },
        { xrif_impl_compress_rate, &h->m_compress_rate },
        { xrif_impl_decode_time, &h->m_decode_time },
        { xrif_impl_decode_rate, &h->m_decode_rate },
        { xrif_impl_decompress_time, &h->m_decompress_time },
        { xrif_impl_decompress_rate, &h->m_decompress_rate },
        { xrif_impl_unreorder_time, &h->m_unreorder_time },
        { xrif_impl_unreorder_rate, &h->m_unreorder_rate },
        { xrif_impl_undifference_time, &h->m_undifference_time },
        { xrif_impl_undifference_rate, &h->m_undifference_rate },
    };
    for( size_t i = 0; i < sizeof( timestamps ) / sizeof( timestamps[0] ); ++i )
    {
        ck_assert_int_eq( timestamps[i].m_read( h ).tv_sec, 0 );
        ck_assert_int_eq( timestamps[i].m_read( h ).tv_nsec, 0 );
        *timestamps[i].m_field = (struct timespec){ i + 1, i + 11 };
        ck_assert_int_eq( timestamps[i].m_read( h ).tv_sec, i + 1 );
        ck_assert_int_eq( timestamps[i].m_read( h ).tv_nsec, i + 11 );
    }
    for( size_t i = 0; i < sizeof( results ) / sizeof( results[0] ); ++i )
    {
        ck_assert_double_eq( results[i].m_read( h ), 0.0 );
        *results[i].m_field = i + 0.5;
        ck_assert_double_eq( results[i].m_read( h ), i + 0.5 );
    }
    ck_assert_int_eq( xrif_impl_reset( h ), XRIF_NOERROR );
    for( int j = 0; j < 2; ++j )
    {
        xrif_context empty = j ? h : NULL;
        for( size_t i = 0; i < sizeof( timestamps ) / sizeof( timestamps[0] ); ++i )
        {
            ck_assert_int_eq( timestamps[i].m_read( empty ).tv_sec, 0 );
            ck_assert_int_eq( timestamps[i].m_read( empty ).tv_nsec, 0 );
        }
        for( size_t i = 0; i < sizeof( results ) / sizeof( results[0] ); ++i )
            ck_assert_double_eq( results[i].m_read( empty ), 0.0 );
    }
}
END_TEST

/// invalid_configuration
/**
 * Invalid xrif_set_compress_method_direction() requests preserve valid live configurations.
 * \ingroup xrif_test_configuration
 */
START_TEST( invalid_configuration )
{
#ifdef __DOXY_ONLY__
    xrif_set_compress_method_direction();
#endif
    xrif_context h = configured( methods[_i] );
    if( methods[_i] == XRIF_COMPRESS_FASTLZ )
    {
        /* Keep this test out of the separately tracked FastLZ word-alignment path. */
        ck_assert_int_eq( xrif_impl_set_size( h, 8, 1, 1, 1, XRIF_TYPECODE_UINT8 ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_impl_allocate( h ), XRIF_NOERROR );
    }
    const int directions[] = { XRIF_DIRECTION_COMPRESS, XRIF_DIRECTION_DECOMPRESS };
    for( size_t di = 0; di < sizeof( directions ) / sizeof( directions[0] ); ++di )
    {
        ck_assert_int_eq( xrif_impl_set_compress_direction( h, directions[di] ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_impl_compress_direction( h ), directions[di] );
        xrif_handle before = *h;
        ck_assert_int_eq( xrif_impl_set_compress_method( h, 123456 ), XRIF_ERROR_BADARG );
        unchanged( h, &before );
        ck_assert_int_eq( xrif_impl_set_decompress_method( h, 123456 ), XRIF_ERROR_BADARG );
        unchanged( h, &before );
        ck_assert_int_eq( xrif_impl_set_compress_direction( h, 123456 ), XRIF_ERROR_BADARG );
        unchanged( h, &before );
        ck_assert_int_eq( xrif_impl_set_compress_method_direction( h, XRIF_COMPRESS_LZ4, 123456 ), XRIF_ERROR_BADARG );
        unchanged( h, &before );
    }
    /* Contexts retained after errors must still support a real encode/decode. */
    ck_assert_int_eq( xrif_impl_set_compress_direction( h, XRIF_DIRECTION_COMPRESS ), XRIF_NOERROR );
    memset( h->m_raw_buffer, 'A', h->m_raw_size );
    ck_assert_int_eq( xrif_impl_encode( h ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_set_compress_direction( h, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_decode( h ), XRIF_NOERROR );
    for( size_t i = 0; i < h->m_raw_size; ++i )
        ck_assert_int_eq( h->m_raw_buffer[i], 'A' );
    ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
}
END_TEST

/// unavailable_codec
/**
 * Disabled codec APIs remain linkable, reject payload operations, and retain readable header metadata.
 * \ingroup xrif_test_configuration
 */
START_TEST( unavailable_codec )
{
    int         zlib   = _i == 0;
    int         method = zlib ? XRIF_COMPRESS_ZLIB : XRIF_COMPRESS_ZSTD;
    xrif_context h      = configured( XRIF_COMPRESS_LZ4 );
    xrif_handle before = *h;
    ck_assert_int_eq( xrif_impl_set_compress_method( h, method ), XRIF_ERROR_NOTIMPL );
    unchanged( h, &before );
    ck_assert_int_eq( xrif_impl_set_decompress_method( h, method ), XRIF_ERROR_NOTIMPL );
    unchanged( h, &before );
    ck_assert_int_eq( zlib ? xrif_impl_set_zlib_level( h, 1 ) : xrif_impl_set_zstd_level( h, 1 ), XRIF_ERROR_NOTIMPL );
    if( zlib )
        ck_assert_int_eq( xrif_impl_set_zlib_strategy( h, 0 ), XRIF_ERROR_NOTIMPL );
    unchanged( h, &before );
    ck_assert_int_eq( zlib ? xrif_impl_setup_zlib( h ) : xrif_impl_setup_zstd( h ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( zlib ? xrif_impl_compress_zlib( h ) : xrif_impl_compress_zstd( h ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( zlib ? xrif_impl_decompress_zlib( h ) : xrif_impl_decompress_zstd( h ), XRIF_ERROR_NOTIMPL );
    ck_assert( ( zlib ? xrif_impl_min_compressed_size_zlib( h ) : xrif_impl_min_compressed_size_zstd( h ) ) == 0 );
    unchanged( h, &before );
    h->m_compress_method = method;
    h->m_compressed_size = 20;
    char header[XRIF_HEADER_SIZE];
    ck_assert_int_eq( xrif_impl_write_header( header, h ), XRIF_NOERROR );
    xrif_context out;
    ck_assert_int_eq( xrif_impl_new( &out ), XRIF_NOERROR );
    uint32_t length;
    ck_assert_int_eq( xrif_impl_read_header_sized( out, &length, header, sizeof( header ) ), XRIF_NOERROR );
    ck_assert_int_eq( out->m_compress_method, method );
    ck_assert_int_eq( xrif_impl_set_compress_direction( out, XRIF_DIRECTION_DECOMPRESS ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( xrif_impl_compress( h ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( xrif_impl_decompress( h ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( xrif_impl_delete( out ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
}
END_TEST

#if XRIF_HAVE_ZLIB
/// \cond
/// Compare a reused compressor against one initialized with the same options before any stream exists.
static void zlib_matches_fresh( xrif_context h )
{
    xrif_context fresh = configured( XRIF_COMPRESS_NONE );
    ck_assert_int_eq( xrif_impl_set_zlib_level( fresh, h->m_zlib_level ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_set_zlib_strategy( fresh, h->m_zlib_strategy ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_set_compress_method( fresh, XRIF_COMPRESS_ZLIB ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_allocate( fresh ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_allocate( h ), XRIF_NOERROR );
    for( size_t i = 0; i < h->m_raw_size; ++i )
        fresh->m_raw_buffer[i] = h->m_raw_buffer[i] = (char)( ( i / 19 ) % 7 );
    ck_assert_int_eq( xrif_impl_encode( fresh ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_encode( h ), XRIF_NOERROR );
    ck_assert( h->m_compressed_size == fresh->m_compressed_size );
    ck_assert_int_eq( memcmp( h->m_compressed_buffer, fresh->m_compressed_buffer, h->m_compressed_size ), 0 );
    if( h->m_zlib_level == 0 )
        ck_assert( h->m_compressed_size > h->m_raw_size );
    ck_assert_int_eq( xrif_impl_delete( fresh ), XRIF_NOERROR );
}
/// \endcond

/// \cond
/// Compare all sizing paths with a fresh compressor using the linked zlib's current bound.
static void check_bound( xrif_t h )
{
    z_stream stream = { 0 };
    ck_assert_int_eq( deflateInit2( &stream,
                                    xrif_zlib_level( h ),
                                    Z_DEFLATED,
                                    XRIF_ZLIB_WINDOWBITS,
                                    XRIF_ZLIB_MEMLEVEL,
                                    xrif_zlib_strategy( h ) ),
                      Z_OK );
    size_t expected = deflateBound( &stream, xrif_min_reordered_size( h ) );
    ck_assert_int_eq( deflateEnd( &stream ), Z_OK );
    ck_assert( xrif_min_compressed_size_zlib( h ) == expected );
    ck_assert( xrif_min_compressed_size( h ) == expected );
    ck_assert( xrif_min_raw_size( h ) == expected );
}
/// \endcond

/// zlib_bound_changes
/**
 * xrif_min_compressed_size() tracks geometry and zlib options in either setup order.
 * \ingroup xrif_test_configuration
 */
START_TEST( zlib_bound_changes )
{
#ifdef __DOXY_ONLY__
    xrif_min_compressed_size();
#endif
    xrif_t h;
    ck_assert_int_eq( xrif_new( &h ), XRIF_NOERROR );
    if( _i )
        ck_assert_int_eq( xrif_set_compress_method( h, XRIF_COMPRESS_ZLIB ), XRIF_NOERROR );
    ck_assert( xrif_min_compressed_size_zlib( h ) == 0 );
    ck_assert_int_eq( xrif_set_size( h, 1024, 2, 1, 2, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    if( !_i )
        ck_assert_int_eq( xrif_set_compress_method( h, XRIF_COMPRESS_ZLIB ), XRIF_NOERROR );
    check_bound( h );
    ck_assert_int_eq( xrif_set_reorder_method( h, XRIF_REORDER_NONE ), XRIF_NOERROR );
    check_bound( h );
    ck_assert_int_eq( xrif_set_size( h, 1023, 1, 1, 1, XRIF_TYPECODE_UINT8 ), XRIF_NOERROR );
    check_bound( h );
    ck_assert_int_eq( xrif_set_zlib_level( h, 0 ), XRIF_NOERROR );
    check_bound( h );
    ck_assert_int_eq( xrif_set_zlib_level( h, 20 ), XRIF_ERROR_BADARG );
    check_bound( h );
    ck_assert_int_eq( xrif_set_compress_direction( h, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_zlib_strategy( h, Z_FIXED ), XRIF_NOERROR );
    check_bound( h );
    ck_assert_int_eq( xrif_set_zlib_level( h, 0 ), XRIF_NOERROR );
    check_bound( h );
    ck_assert_int_eq( xrif_set_compress_direction( h, XRIF_DIRECTION_COMPRESS ), XRIF_NOERROR );
    check_bound( h );
    ck_assert_int_eq( xrif_delete( h ), XRIF_NOERROR );
}
END_TEST

/// zlib_options
/**
 * xrif_set_zlib_level() / xrif_set_zlib_strategy() immediately update reused compressors.
 * \ingroup xrif_test_configuration
 */
START_TEST( zlib_options )
{
#ifdef __DOXY_ONLY__
    xrif_set_zlib_level();
    xrif_set_zlib_strategy();
#endif
    xrif_context h           = configured( XRIF_COMPRESS_ZLIB );
    int    saved_level = h->m_zlib_level;
    h->m_zlib_level    = 99; /* Force initialization failure through writable metadata. */
    xrif_handle before = *h;
    ck_assert_int_eq( xrif_impl_set_compress_method( h, XRIF_COMPRESS_ZLIB ), XRIF_ERROR_LIBERR + Z_STREAM_ERROR );
    unchanged( h, &before );
    h->m_zlib_level    = saved_level;
    const int levels[] = { 0, 9, 6 };
    for( size_t li = 0; li < sizeof( levels ) / sizeof( levels[0] ); ++li )
        for( int strategy = 0; strategy <= 4; ++strategy )
        {
            ck_assert_int_eq( xrif_impl_set_zlib_level( h, levels[li] ), XRIF_NOERROR );
            ck_assert_int_eq( xrif_impl_set_zlib_strategy( h, strategy ), XRIF_NOERROR );
            zlib_matches_fresh( h );
        }
    ck_assert_int_eq( xrif_impl_set_zlib_level( h, -1 ), XRIF_ERROR_BADARG );
    ck_assert_int_eq( h->m_zlib_level, XRIF_ZLIB_LEVEL_DEFAULT );
    zlib_matches_fresh( h );
    ck_assert_int_eq( xrif_impl_set_zlib_strategy( h, 5 ), XRIF_ERROR_BADARG );
    ck_assert_int_eq( h->m_zlib_strategy, XRIF_ZLIB_STRATEGY_DEFAULT );
    zlib_matches_fresh( h );
    ck_assert_int_eq( xrif_impl_set_compress_direction( h, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
    z_stream *stream = h->m_zlib_stream;
    ck_assert_int_eq( xrif_impl_set_zlib_level( h, 0 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_set_zlib_strategy( h, Z_DEFAULT_STRATEGY ), XRIF_NOERROR );
    ck_assert_ptr_eq( h->m_zlib_stream, stream );
    memset( h->m_raw_buffer, 0, h->m_raw_size );
    ck_assert_int_eq( xrif_impl_decode( h ), XRIF_NOERROR );
    for( size_t i = 0; i < h->m_raw_size; ++i )
        ck_assert_int_eq( h->m_raw_buffer[i], (int)( ( i / 19 ) % 7 ) );
    ck_assert_int_eq( xrif_impl_set_compress_direction( h, XRIF_DIRECTION_COMPRESS ), XRIF_NOERROR );
    zlib_matches_fresh( h );
    ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
}
END_TEST

    #if defined( XRIF_TEST_ZLIB_FAILURES )
/// zlib_standalone_bound
/**
 * xrif_min_compressed_size_zlib() uses a temporary deflater only when the cache misses.
 * \ingroup xrif_test_configuration
 */
START_TEST( zlib_standalone_bound )
{
    xrif_t h      = public_handle( XRIF_COMPRESS_NONE );
    fail_deflater = 1;
    ck_assert( xrif_min_compressed_size_zlib( h ) == 0 );
    ck_assert_ptr_null( xrif_zlib_stream( h ) );
    fail_deflater = 0;
    ck_assert( xrif_min_compressed_size_zlib( h ) > 0 );
    ck_assert_ptr_null( xrif_zlib_stream( h ) );
    ck_assert_int_eq( xrif_set_compress_method( h, XRIF_COMPRESS_ZLIB ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_compress_on_raw( h, 1 ), XRIF_NOERROR );
    unsigned saved = deflater_calls;
    size_t   bound = xrif_min_compressed_size_zlib( h );
    ck_assert( bound > 0 && xrif_min_compressed_size( h ) == bound && xrif_min_raw_size( h ) == bound );
    ck_assert_uint_eq( deflater_calls, saved );
    char header[XRIF_HEADER_SIZE];
    ck_assert_int_eq( xrif_write_header( header, h ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_reset( h ), XRIF_NOERROR );
    uint32_t length;
    ck_assert_int_eq( xrif_read_header( h, &length, header ), XRIF_NOERROR );
    ck_assert( xrif_min_compressed_size( h ) == bound );
    ck_assert_uint_eq( deflater_calls, saved + 1 );
    ck_assert_ptr_null( xrif_zlib_stream( h ) );
    ck_assert_int_eq( xrif_set_compress_direction( h, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
    z_stream *decoder = xrif_zlib_stream( h );
    saved             = deflater_calls;
    ck_assert( xrif_min_compressed_size( h ) == bound );
    ck_assert_ptr_eq( xrif_zlib_stream( h ), decoder );
    ck_assert_uint_eq( deflater_calls, saved );
    ck_assert_int_eq( xrif_delete( h ), XRIF_NOERROR );
}
END_TEST

/// zlib_allocation_failure
/**
 * Zlib replacement allocation failure leaves live options/contexts intact and retryable.
 * \ingroup xrif_test_configuration
 */
START_TEST( zlib_allocation_failure )
{
    xrif_context h          = configured( XRIF_COMPRESS_ZLIB );
    xrif_handle before     = *h;
    fail_stream_allocation = 1;
    ck_assert_int_eq( xrif_impl_set_zlib_level( h, 0 ), XRIF_ERROR_MALLOC );
    ck_assert_int_eq( fail_stream_allocation, 0 );
    unchanged( h, &before );
    fail_stream_allocation = 1;
    ck_assert_int_eq( xrif_impl_set_zlib_strategy( h, 0 ), XRIF_ERROR_MALLOC );
    ck_assert_int_eq( fail_stream_allocation, 0 );
    unchanged( h, &before );
    fail_stream_allocation = 1;
    ck_assert_int_eq( xrif_impl_set_compress_direction( h, XRIF_DIRECTION_DECOMPRESS ), XRIF_ERROR_MALLOC );
    ck_assert_int_eq( fail_stream_allocation, 0 );
    unchanged( h, &before );
    zlib_matches_fresh( h );
    ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
}
END_TEST
    #endif
#endif

/// live_measurement_inputs
/**
 * xrif_calc_compression_ratio() and the live time and rate calculations handle missing or invalid
 * inputs without modifying the saved measurements.
 * \ingroup xrif_test_configuration
 */
START_TEST( live_measurement_inputs )
{
#ifdef __DOXY_ONLY__
    xrif_calc_compression_ratio();
#endif
    xrif_handle h;
    ck_assert_int_eq( xrif_impl_initialize_handle( &h ), XRIF_NOERROR );
    ck_assert_double_eq( xrif_impl_calc_compression_ratio( NULL ), 0.0 );
    ck_assert_double_eq( xrif_impl_calc_compression_ratio( &h ), 0.0 );
    h.m_compressed_size   = 12;
    h.m_compression_ratio = 0.75;
    ck_assert_double_eq( xrif_impl_calc_compression_ratio( &h ), 0.0 );
    h.m_raw_size = 8;
    ck_assert_double_eq( xrif_impl_calc_compression_ratio( &h ), 1.5 );
    ck_assert_double_eq( xrif_impl_compression_ratio( &h ), 0.75 );

    struct
    {
        double ( *m_time )( xrif_context );
        double ( *m_rate )( xrif_context );
        struct timespec *m_start;
        struct timespec *m_end;
    } stages[] = {
        { xrif_impl_calc_encode_time, xrif_impl_calc_encode_rate, &h.m_ts_difference_start, &h.m_ts_compress_done },
        { xrif_impl_calc_difference_time,
          xrif_impl_calc_difference_rate,
          &h.m_ts_difference_start,
          &h.m_ts_reorder_start },
        { xrif_impl_calc_reorder_time, xrif_impl_calc_reorder_rate, &h.m_ts_reorder_start, &h.m_ts_compress_start },
        { xrif_impl_calc_compress_time, xrif_impl_calc_compress_rate, &h.m_ts_compress_start, &h.m_ts_compress_done },
        { xrif_impl_calc_decode_time, xrif_impl_calc_decode_rate, &h.m_ts_decompress_start, &h.m_ts_undifference_done },
        { xrif_impl_calc_decompress_time,
          xrif_impl_calc_decompress_rate,
          &h.m_ts_decompress_start,
          &h.m_ts_unreorder_start },
        { xrif_impl_calc_unreorder_time,
          xrif_impl_calc_unreorder_rate,
          &h.m_ts_unreorder_start,
          &h.m_ts_undifference_start },
        { xrif_impl_calc_undifference_time,
          xrif_impl_calc_undifference_rate,
          &h.m_ts_undifference_start,
          &h.m_ts_undifference_done },
    };
    for( size_t i = 0; i < sizeof( stages ) / sizeof( stages[0] ); ++i )
    {
        ck_assert_double_eq( stages[i].m_time( NULL ), 0.0 );
        ck_assert_double_eq( stages[i].m_rate( NULL ), 0.0 );
        ck_assert_int_eq( xrif_impl_initialize_handle( &h ), XRIF_NOERROR );
        ck_assert_double_eq( stages[i].m_time( &h ), 0.0 );
        ck_assert_double_eq( stages[i].m_rate( &h ), 0.0 );

        *stages[i].m_end = (struct timespec){ 2, 0 };
        ck_assert_double_eq( stages[i].m_time( &h ), 2.0 );
        ck_assert_double_eq( stages[i].m_rate( &h ), 0.0 );
        h.m_raw_size = 8;
        ck_assert_double_eq( stages[i].m_rate( &h ), 4.0 );

        *stages[i].m_start = (struct timespec){ 2, 0 };
        ck_assert_double_eq( stages[i].m_rate( &h ), 0.0 );
        *stages[i].m_start = (struct timespec){ 2, 1 };
        ck_assert_double_eq( stages[i].m_time( &h ), 0.0 );
        ck_assert_double_eq( stages[i].m_rate( &h ), 0.0 );
        *stages[i].m_start = (struct timespec){ 1, -1 };
        ck_assert_double_eq( stages[i].m_time( &h ), 0.0 );
        ck_assert_double_eq( stages[i].m_rate( &h ), 0.0 );
    }
}
END_TEST

/// timestamp_inputs
/**
 * xrif_ts_difference() rejects malformed inputs and preserves signed intervals.
 * \ingroup xrif_test_configuration
 */
START_TEST( timestamp_inputs )
{
    struct timespec start = { 1, 999999999 };
    struct timespec end   = { 2, 0 };
    ck_assert_double_eq( xrif_ts_difference( NULL, &start ), 0.0 );
    ck_assert_double_eq( xrif_ts_difference( &end, NULL ), 0.0 );
    ck_assert_double_eq_tol( xrif_ts_difference( &end, &start ), 1e-9, 1e-16 );
    ck_assert_double_eq_tol( xrif_ts_difference( &start, &end ), -1e-9, 1e-16 );
    const long invalid[] = { -1, 1000000000L };
    for( size_t i = 0; i < sizeof( invalid ) / sizeof( invalid[0] ); ++i )
    {
        struct timespec malformed = { 4, invalid[i] };
        ck_assert_double_eq( xrif_ts_difference( &malformed, &start ), 0.0 );
        ck_assert_double_eq( xrif_ts_difference( &end, &malformed ), 0.0 );
    }
}
END_TEST

/// performance_stages
/**
 * Live calculations use their own stage boundaries. Only xrif_encode() updates saved encode measurements.
 * \ingroup xrif_test_configuration
 */
START_TEST( performance_stages )
{
#ifdef __DOXY_ONLY__
    xrif_encode();
#endif
    xrif_context h           = configured( XRIF_COMPRESS_NONE );
    h->m_raw_size            = 120;
    h->m_ts_difference_start = (struct timespec){ 10, 250000000 };
    h->m_ts_reorder_start    = (struct timespec){ 11, 750000000 };
    h->m_ts_compress_start   = (struct timespec){ 15, 0 };
    h->m_ts_compress_done    = (struct timespec){ 16, 250000000 };
    ck_assert_double_eq( xrif_impl_calc_encode_time( h ), 6.0 );
    ck_assert_double_eq( xrif_impl_calc_encode_rate( h ), 20.0 );
    ck_assert_double_eq_tol( xrif_impl_calc_difference_time( h ), 1.5, 1e-12 );
    ck_assert_double_eq_tol( xrif_impl_calc_reorder_time( h ), 3.25, 1e-12 );
    ck_assert_double_eq_tol( xrif_impl_calc_difference_rate( h ), 80.0, 1e-12 );
    ck_assert_double_eq_tol( xrif_impl_calc_reorder_rate( h ), 120.0 / 3.25, 1e-12 );
    ck_assert_double_eq( xrif_impl_calc_compress_time( h ), 1.25 );
    ck_assert_double_eq( xrif_impl_calc_compress_rate( h ), 96.0 );
    ck_assert_double_eq( xrif_impl_encode_time( h ), 0.0 );
    ck_assert_double_eq( xrif_impl_encode_rate( h ), 0.0 );
    ck_assert_int_eq( xrif_impl_set_size( h, 1024, 1, 1, 2, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_PIXEL0, XRIF_REORDER_BYTEPACK, XRIF_COMPRESS_LZ4 ),
                      XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_allocate( h ), XRIF_NOERROR );
    for( size_t i = 0; i < h->m_raw_size / 2; ++i )
        ( (int16_t *)h->m_raw_buffer )[i] = (int16_t)( i % 31 );
    ck_assert_int_eq( xrif_impl_encode( h ), XRIF_NOERROR );
    double difference = xrif_ts_difference( &h->m_ts_reorder_start, &h->m_ts_difference_start );
    double reorder    = xrif_ts_difference( &h->m_ts_compress_start, &h->m_ts_reorder_start );
    ck_assert_double_eq( xrif_impl_difference_time( h ), difference );
    ck_assert_double_eq( xrif_impl_reorder_time( h ), reorder );
    ck_assert( difference > 0 && reorder > 0 );
    ck_assert_double_eq( xrif_impl_difference_rate( h ), h->m_raw_size / difference );
    ck_assert_double_eq( xrif_impl_reorder_rate( h ), h->m_raw_size / reorder );
    ck_assert_double_eq( xrif_impl_compress_time( h ), xrif_impl_calc_compress_time( h ) );
    ck_assert_double_eq( xrif_impl_compress_rate( h ), xrif_impl_calc_compress_rate( h ) );
    ck_assert_double_eq( xrif_impl_encode_time( h ), xrif_impl_calc_encode_time( h ) );
    ck_assert_double_eq( xrif_impl_encode_rate( h ), xrif_impl_calc_encode_rate( h ) );

    double saved = xrif_impl_encode_time( h );
    h->m_ts_compress_done.tv_sec += 1;
    ck_assert_double_eq( xrif_impl_encode_time( h ), saved );
    ck_assert_double_eq_tol( xrif_impl_calc_encode_time( h ), saved + 1.0, 1e-12 );
    ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
}
END_TEST

/// decode_measurements
/**
 * xrif_calc_decode_time() and the other live calculations leave the stored results untouched.
 * \ingroup xrif_test_configuration
 */
START_TEST( decode_measurements )
{
#ifdef __DOXY_ONLY__
    xrif_calc_decode_time();
#endif
    xrif_context h = configured( XRIF_COMPRESS_NONE );
    /* Exercise \ref xrif_ts_difference with realistic epoch seconds and sub-microsecond intervals. */
    h->m_ts_decompress_start   = (struct timespec){ 1760000000, 123456789 };
    h->m_ts_unreorder_start    = h->m_ts_decompress_start;
    h->m_ts_undifference_start = h->m_ts_decompress_start;
    h->m_ts_undifference_done  = h->m_ts_decompress_start;
    ck_assert_double_eq( xrif_impl_calc_decode_time( h ), 0.0 );
    ck_assert_double_eq( xrif_impl_calc_encode_rate( h ), 0.0 );
    ck_assert_double_eq( xrif_impl_calc_decode_rate( h ), 0.0 );
    ck_assert_double_eq( xrif_impl_calc_decompress_rate( h ), 0.0 );
    ck_assert_double_eq( xrif_impl_calc_unreorder_rate( h ), 0.0 );
    ck_assert_double_eq( xrif_impl_calc_undifference_rate( h ), 0.0 );
    h->m_ts_undifference_done.tv_nsec += 10;
    ck_assert_double_eq_tol( xrif_impl_calc_decode_time( h ), 1e-8, 1e-16 );
    h->m_ts_decompress_start  = (struct timespec){ 1760000000, 999999995 };
    h->m_ts_undifference_done = (struct timespec){ 1760000001, 5 };
    ck_assert_double_eq_tol( xrif_impl_calc_decode_time( h ), 1e-8, 1e-16 );

    h->m_ts_decompress_start   = (struct timespec){ 10, 0 };
    h->m_ts_unreorder_start    = (struct timespec){ 11, 0 };
    h->m_ts_undifference_start = (struct timespec){ 13, 0 };
    h->m_ts_undifference_done  = (struct timespec){ 18, 0 };
    ck_assert_double_eq( xrif_impl_calc_decode_time( h ), 8.0 );
    ck_assert_double_eq( xrif_impl_calc_decompress_time( h ), 1.0 );
    ck_assert_double_eq( xrif_impl_calc_unreorder_time( h ), 2.0 );
    ck_assert_double_eq( xrif_impl_calc_undifference_time( h ), 5.0 );
    ck_assert_double_eq( xrif_impl_calc_decode_rate( h ), xrif_impl_raw_size( h ) / 8.0 );
    ck_assert_double_eq( xrif_impl_calc_decompress_rate( h ), xrif_impl_raw_size( h ) / 1.0 );
    ck_assert_double_eq( xrif_impl_calc_unreorder_rate( h ), xrif_impl_raw_size( h ) / 2.0 );
    ck_assert_double_eq( xrif_impl_calc_undifference_rate( h ), xrif_impl_raw_size( h ) / 5.0 );
    ck_assert_double_eq( xrif_impl_decode_time( h ), 0.0 );
    ck_assert_double_eq( xrif_impl_decode_rate( h ), 0.0 );
    ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
}
END_TEST

/// decode_cache
/**
 * xrif_decode() saves all eight results only on measured success, including the all-NONE shortcut.
 * \ingroup xrif_test_configuration
 */
START_TEST( decode_cache )
{
#ifdef __DOXY_ONLY__
    xrif_decode();
#endif
    xrif_context h = configured( _i ? XRIF_COMPRESS_LZ4 : XRIF_COMPRESS_NONE );
    struct
    {
        double ( *m_saved )( xrif_context );
        double ( *m_live )( xrif_context );
        double *m_field;
    } metrics[] = {
        { xrif_impl_decode_time, xrif_impl_calc_decode_time, &h->m_decode_time },
        { xrif_impl_decode_rate, xrif_impl_calc_decode_rate, &h->m_decode_rate },
        { xrif_impl_decompress_time, xrif_impl_calc_decompress_time, &h->m_decompress_time },
        { xrif_impl_decompress_rate, xrif_impl_calc_decompress_rate, &h->m_decompress_rate },
        { xrif_impl_unreorder_time, xrif_impl_calc_unreorder_time, &h->m_unreorder_time },
        { xrif_impl_unreorder_rate, xrif_impl_calc_unreorder_rate, &h->m_unreorder_rate },
        { xrif_impl_undifference_time, xrif_impl_calc_undifference_time, &h->m_undifference_time },
        { xrif_impl_undifference_rate, xrif_impl_calc_undifference_rate, &h->m_undifference_rate },
    };
    const size_t count = sizeof( metrics ) / sizeof( metrics[0] );
    /* Distinct sentinels expose missed updates even when the clock reports a zero duration. */
    for( size_t i = 0; i < count; ++i )
        *metrics[i].m_field = i + 0.5;
    memset( xrif_impl_raw_buffer( h ), 'B', xrif_impl_raw_size( h ) );
    ck_assert_int_eq( xrif_impl_encode( h ), XRIF_NOERROR );
    double encoded = xrif_impl_encode_time( h );
    size_t bytes   = xrif_impl_compressed_size( h );
    ck_assert_int_eq( xrif_impl_set_compressed_size( h, 0 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_decode( h ), XRIF_ERROR_INVALID_SIZE );
    for( size_t i = 0; i < count; ++i )
        ck_assert_double_eq( metrics[i].m_saved( h ), i + 0.5 );

    ck_assert_int_eq( xrif_impl_set_compressed_size( h, bytes ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_set_calc_performance( h, 0 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_decode( h ), XRIF_NOERROR );
    for( size_t i = 0; i < count; ++i )
        ck_assert_double_eq( metrics[i].m_saved( h ), i + 0.5 );

    ck_assert_int_eq( xrif_impl_set_calc_performance( h, 1 ), XRIF_NOERROR );
    memset( xrif_impl_raw_buffer( h ), 0, xrif_impl_raw_size( h ) );
    ck_assert_int_eq( xrif_impl_decode( h ), XRIF_NOERROR );
    ck_assert_double_eq( xrif_impl_encode_time( h ), encoded );
    for( size_t i = 0; i < count; ++i )
        ck_assert_double_eq( metrics[i].m_saved( h ), metrics[i].m_live( h ) );
    for( size_t i = 0; i < xrif_impl_raw_size( h ); ++i )
        ck_assert_int_eq( xrif_impl_raw_buffer( h )[i], 'B' );

    double saved = xrif_impl_decode_time( h );
    h->m_ts_undifference_done.tv_sec += 1;
    ck_assert_double_eq( xrif_impl_decode_time( h ), saved );
    ck_assert_double_eq_tol( xrif_impl_calc_decode_time( h ), saved + 1.0, 1e-12 );
    ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
}
END_TEST

/// Run configuration regressions for this build's enabled and disabled codecs.
int main( void )
{
    Suite *suite = suite_create( "configuration" );
    TCase *tests = tcase_create( "contracts" );
    tcase_add_test( tests, null_configuration );
    tcase_add_test( tests, null_operations );
    tcase_add_test( tests, null_accessors );
    tcase_add_test( tests, parallel_settings );
    tcase_add_test( tests, buffer_accessors );
    tcase_add_test( tests, payload_and_performance );
    tcase_add_test( tests, stored_measurements );
    for( int i = 0; i < 6; ++i )
    {
        if( ( i == 4 && !XRIF_HAVE_ZLIB ) || ( i == 5 && !XRIF_HAVE_ZSTD ) )
            continue;
        tcase_add_loop_test( tests, invalid_configuration, i, i + 1 );
        tcase_add_loop_test( tests, missing_codec_storage, i, i + 1 );
    }
    if( !XRIF_HAVE_ZLIB )
        tcase_add_loop_test( tests, unavailable_codec, 0, 1 );
    if( !XRIF_HAVE_ZSTD )
        tcase_add_loop_test( tests, unavailable_codec, 1, 2 );
#if XRIF_HAVE_ZLIB
    tcase_add_test( tests, zlib_options );
    tcase_add_loop_test( tests, zlib_bound_changes, 0, 2 );
    #if defined( XRIF_TEST_ZLIB_FAILURES )
    tcase_add_test( tests, zlib_allocation_failure );
    tcase_add_test( tests, zlib_standalone_bound );
    #endif
#endif
    tcase_add_test( tests, live_measurement_inputs );
    tcase_add_test( tests, timestamp_inputs );
    tcase_add_test( tests, performance_stages );
    tcase_add_test( tests, decode_measurements );
    tcase_add_loop_test( tests, decode_cache, 0, 2 );
    suite_add_tcase( suite, tests );
    SRunner *runner = srunner_create( suite );
    srunner_run_all( runner, CK_NORMAL );
    int failures = srunner_ntests_failed( runner );
    srunner_free( runner );
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
