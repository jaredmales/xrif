/** \file xrif_test_contracts.c
 * \brief Verify transform, clock and private dispatch boundaries.
 */
#include "xrif_internal.h"
#include "xrif_size_internal.h"
#include <check.h>
#include <string.h>

/// missing_context
/**
 * Verify private context checks independently of registry rejection of invalid public IDs.
 * \ingroup xrif_test_contracts
 */
START_TEST( missing_context )
{
    ck_assert_int_eq( xrif_impl_configure( NULL, 0, 0, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_reset( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_delete( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_set_difference_method( NULL, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_set_reorder_method( NULL, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_set_mean_size( NULL, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_set_compress_method_direction( NULL, 0, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_set_compress_direction( NULL, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_set_compress_on_raw( NULL, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_set_compressed_size( NULL, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_difference_method( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_reorder_method( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_compress_method( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_set_zlib_adaptive( NULL, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_set_omp_parallel( NULL, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_set_omp_numthreads( NULL, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_omp_parallel( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_omp_numthreads( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_encode_auto( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_decode( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_set_calc_performance( NULL, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_set_lz4_acceleration( NULL, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_lz4_acceleration( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_set_fastlz_level( NULL, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_fastlz_level( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_set_lz4hc_level( NULL, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_lz4hc_level( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_set_zstd_level( NULL, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_zstd_level( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_setup_zstd( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_shutdown_zstd( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_decompress_zstd( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_setup_zlib( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_shutdown_zlib( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_set_zlib_level( NULL, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_set_zlib_strategy( NULL, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_zlib_level( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_zlib_strategy( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_compress_zlib( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_decompress_zlib( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_decompress_fastlz( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_decompress_lz4( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_impl_decompress_lz4hc( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert_uint_eq( xrif_impl_width( NULL ), 0 );
    ck_assert_uint_eq( xrif_impl_height( NULL ), 0 );
    ck_assert_uint_eq( xrif_impl_depth( NULL ), 0 );
    ck_assert_uint_eq( xrif_impl_frames( NULL ), 0 );
    ck_assert_uint_eq( xrif_impl_type_code( NULL ), 0 );
    ck_assert_uint_eq( xrif_impl_data_size( NULL ), 0 );
    ck_assert_uint_eq( xrif_impl_raw_size( NULL ), 0 );
    ck_assert_uint_eq( xrif_impl_compressed_size( NULL ), 0 );
    ck_assert_ptr_null( xrif_impl_zstd_cctx( NULL ) );
    ck_assert_ptr_null( xrif_impl_zstd_dctx( NULL ) );
    ck_assert_ptr_null( xrif_impl_zlib_stream( NULL ) );
    ck_assert_int_eq( xrif_mean_transform( NULL, 0, 0 ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_paeth_transform( NULL, 1 ), XRIF_ERROR_NULLPTR );
}
END_TEST

/// dispatch_boundaries
/**
 * Reject malformed method IDs and check historical zero defaults with allocated storage.
 * \ingroup xrif_test_contracts
 */
START_TEST( dispatch_boundaries )
{
    xrif_context h;
    ck_assert_int_eq( xrif_impl_new( &h ), 0 );
    ck_assert_int_eq( xrif_impl_set_size( h, 16, 4, 1, 2, XRIF_TYPECODE_INT16 ), 0 );
    ck_assert_int_eq( xrif_impl_set_difference_method( h, 12345 ), XRIF_ERROR_BADARG );
    ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_NONE, XRIF_REORDER_BITPACK, XRIF_COMPRESS_LZ4 ), 0 );
    ck_assert_int_eq( xrif_impl_allocate( h ), 0 );
    memset( h->m_raw_buffer, 0, h->m_raw_size );
    ck_assert_int_eq( xrif_mean_transform( h, 0, 0 ), XRIF_ERROR_INVALIDCONFIG );
    h->m_difference_method = 12345;
    ck_assert_int_eq( xrif_impl_difference( h ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( xrif_impl_undifference( h ), XRIF_ERROR_NOTIMPL );
    h->m_difference_method = XRIF_DIFFERENCE_NONE;
    h->m_reorder_method    = 0;
    ck_assert_int_eq( xrif_impl_reorder( h ), 0 );
    ck_assert_int_eq( xrif_impl_unreorder( h ), 0 );
    h->m_reorder_method = 12345;
    ck_assert_uint_eq( xrif_impl_min_reordered_size( h ), 0 );
    ck_assert_int_eq( xrif_impl_reorder( h ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( xrif_impl_unreorder( h ), XRIF_ERROR_NOTIMPL );
    h->m_reorder_method  = XRIF_REORDER_BITPACK;
    h->m_compress_method = 12345;
    ck_assert_uint_eq( xrif_impl_min_compressed_size( h ), 0 );
    ck_assert_int_eq( xrif_impl_compress( h ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( xrif_impl_decompress( h ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( xrif_impl_delete( h ), 0 );
}
END_TEST

/// unsuitable_samples
/**
 * Preserve type metadata while rejecting unsupported operations.
 * \ingroup xrif_test_contracts
 */
START_TEST( unsuitable_samples )
{
    ck_assert_uint_eq( xrif_typesize( XRIF_TYPECODE_HALF ), 2 );
    ck_assert_uint_eq( xrif_typesize( XRIF_TYPECODE_DOUBLE ), sizeof( double ) );
    ck_assert_uint_eq( xrif_typesize( XRIF_TYPECODE_COMPLEX_FLOAT ), 2 * sizeof( float ) );
    ck_assert_uint_eq( xrif_typesize( XRIF_TYPECODE_COMPLEX_DOUBLE ), 2 * sizeof( double ) );
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), 0 );
    ck_assert_int_eq( xrif_set_size( id, 8, 1, 1, 3, XRIF_TYPECODE_FLOAT ), 0 );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_PAETH, XRIF_REORDER_NONE, XRIF_COMPRESS_NONE ), 0 );
    ck_assert_int_eq( xrif_allocate( id ), 0 );
    ck_assert_int_eq( xrif_difference( id ), XRIF_ERROR_INVALID_TYPE );
    ck_assert_int_ne( xrif_difference_first( id ), XRIF_NOERROR );
    ck_assert_int_ne( xrif_undifference_first( id ), XRIF_NOERROR );
    ck_assert_int_ne( xrif_difference_pixel0( id ), XRIF_NOERROR );
    ck_assert_int_ne( xrif_undifference_pixel0( id ), XRIF_NOERROR );
    ck_assert_int_ne( xrif_difference_pixelL( id ), XRIF_NOERROR );
    ck_assert_int_ne( xrif_undifference_pixelL( id ), XRIF_NOERROR );
    ck_assert_int_ne( xrif_difference_previous( id ), XRIF_NOERROR );
    ck_assert_int_ne( xrif_undifference_previous( id ), XRIF_NOERROR );
    ck_assert_int_ne( xrif_difference_previous0( id ), XRIF_NOERROR );
    ck_assert_int_ne( xrif_undifference_previous0( id ), XRIF_NOERROR );
    ck_assert_int_ne( xrif_reorder_bytepack( id ), XRIF_NOERROR );
    ck_assert_int_ne( xrif_unreorder_bytepack( id ), XRIF_NOERROR );
    ck_assert_int_ne( xrif_reorder_bytepack_renibble( id ), XRIF_NOERROR );
    ck_assert_int_ne( xrif_unreorder_bytepack_renibble( id ), XRIF_NOERROR );
    ck_assert_int_ne( xrif_reorder_bitpack( id ), XRIF_NOERROR );
    ck_assert_int_ne( xrif_unreorder_bitpack( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST

/// bayer_rows
/**
 * Verify the two interleaved Bayer rows and the odd-width rejection.
 * \ingroup xrif_test_contracts
 */
START_TEST( bayer_rows )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), 0 );
    ck_assert_int_eq( xrif_set_size( id, 6, 2, 2, 2, XRIF_TYPECODE_INT16 ), 0 );
    ck_assert_int_eq( xrif_allocate( id ), 0 );
    int16_t *raw = (int16_t *)xrif_raw_buffer( id );
    for( int i = 0; i < 48; ++i )
        raw[i] = i * 3;
    ck_assert_int_eq( xrif_difference_bayer( id ), 0 );
    for( int i = 0; i < 48; ++i )
        ck_assert_int_eq( raw[i], i % 6 < 2 ? i * 3 : 6 );
    ck_assert_int_eq( xrif_set_size( id, 5, 2, 2, 2, XRIF_TYPECODE_INT16 ), 0 );
    ck_assert_int_eq( xrif_difference_bayer( id ), XRIF_ERROR_INVALID_SIZE );
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST

/// single_header
/**
 * Restore the requested MEAN variant after reading a single-frame fallback header.
 * \ingroup xrif_test_contracts
 */
START_TEST( single_header )
{
    xrif_t id;
    int    mean = _i ? XRIF_DIFFERENCE_MEAN_PAETH : XRIF_DIFFERENCE_MEAN;
    ck_assert_int_eq( xrif_new( &id ), 0 );
    ck_assert_int_eq( xrif_set_size( id, 8, 2, 1, 1, XRIF_TYPECODE_INT16 ), 0 );
    ck_assert_int_eq( xrif_configure( id, mean, XRIF_REORDER_BITPACK, XRIF_COMPRESS_LZ4 ), 0 );
    char     header[XRIF_HEADER_SIZE];
    uint32_t size;
    ck_assert_int_eq( xrif_write_header( header, id ), 0 );
    ck_assert_int_eq( xrif_reset( id ), 0 );
    ck_assert_int_eq( xrif_read_header( id, &size, header ), 0 );
    ck_assert_int_eq( xrif_difference_method( id ), _i ? XRIF_DIFFERENCE_PAETH : XRIF_DIFFERENCE_PIXELL );
    ck_assert_int_eq( xrif_set_size( id, 8, 2, 1, 3, XRIF_TYPECODE_INT16 ), 0 );
    ck_assert_int_eq( xrif_difference_method( id ), mean );
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST

/// paeth_bytes
/**
 * Check signed byte extrema through Paeth with multiple planes.
 * \ingroup xrif_test_contracts
 */
START_TEST( paeth_bytes )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), 0 );
    ck_assert_int_eq( xrif_set_size( id, 3, 2, 2, 1, XRIF_TYPECODE_INT8 ), 0 );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_PAETH, XRIF_REORDER_NONE, XRIF_COMPRESS_NONE ), 0 );
    ck_assert_int_eq( xrif_allocate( id ), 0 );
    int8_t input[] = { -128, 127, 56, 4, 12, -1, 9, -1, 2, 3, 4, 8 };
    memcpy( xrif_raw_buffer( id ), input, sizeof( input ) );
    ck_assert_int_eq( xrif_difference( id ), 0 );
    ck_assert_int_eq( xrif_undifference( id ), 0 );
    ck_assert_int_eq( memcmp( input, xrif_raw_buffer( id ), sizeof( input ) ), 0 );
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST

/// clock_jitter
/**
 * Check negative jitter, the half-second boundary and invalid clock layouts.
 * \ingroup xrif_test_contracts
 */
START_TEST( clock_jitter )
{
    xrif_t          id;
    struct timespec input[] = { { 9, 0 }, { 9, 500000000 }, { 9, 999999999 } };
    ck_assert_int_eq( xrif_new( &id ), 0 );
    ck_assert_int_ne( xrif_set_timespecs( id, 0, input, 3 ), 0 );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_TIMESPEC, XRIF_REORDER_NONE, XRIF_COMPRESS_NONE ), 0 );
    ck_assert_int_eq( xrif_set_size( id, 2, 1, 1, 3, XRIF_TYPECODE_INT64 ), 0 );
    ck_assert_int_eq( xrif_allocate( id ), 0 );
    ck_assert_int_eq( xrif_difference( id ), XRIF_ERROR_INVALID_TYPE );
    ck_assert_int_eq( xrif_set_size( id, 2, 1, 1, 3, XRIF_TYPECODE_UINT64 ), 0 );
    ck_assert_int_eq( xrif_set_timespecs( id, 0, input, 3 ), 0 );
    uint64_t *raw = (uint64_t *)xrif_raw_buffer( id );
    ck_assert_int_eq( xrif_difference( id ), 0 );
    ck_assert_uint_eq( raw[3], UINT64_MAX - 499999999 );
    ck_assert_uint_eq( raw[5], UINT64_MAX );
    ck_assert_int_eq( xrif_undifference( id ), 0 );
    ck_assert_uint_eq( raw[3], 500000000 );
    ck_assert_uint_eq( raw[5], 999999999 );
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST

/// Run the boundary checks.
int main( void )
{
    Suite *suite = suite_create( "contracts" );
    TCase *tests = tcase_create( "boundaries" );
    tcase_add_test( tests, missing_context );
    tcase_add_test( tests, dispatch_boundaries );
    tcase_add_test( tests, unsuitable_samples );
    tcase_add_test( tests, bayer_rows );
    tcase_add_loop_test( tests, single_header, 0, 2 );
    tcase_add_test( tests, paeth_bytes );
    tcase_add_test( tests, clock_jitter );
    suite_add_tcase( suite, tests );
    SRunner *runner = srunner_create( suite );
    srunner_run_all( runner, CK_NORMAL );
    int failed = srunner_ntests_failed( runner );
    srunner_free( runner );
    return failed != 0;
}
