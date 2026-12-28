/** \file xrif_test_wide.c
 * \brief Exercise 32-bit and 64-bit integer transforms.
 */
#include <xrif.h>
#include <check.h>
#include <stdint.h>
#include <string.h>
#ifndef XRIF_NO_OMP
    #include <omp.h>
#endif

/// wide_series
/**
 * Round-trip full-range integers through xrif_encode(), xrif_encode_auto() and a fresh header.
 * \ingroup xrif_test_wide
 */
START_TEST( wide_series )
{
    const int types[]      = { XRIF_TYPECODE_INT32, XRIF_TYPECODE_UINT32, XRIF_TYPECODE_INT64, XRIF_TYPECODE_UINT64 };
    const int predictors[] = { XRIF_DIFFERENCE_PREVIOUS,
                               XRIF_DIFFERENCE_PIXEL0,
                               XRIF_DIFFERENCE_FIRST,
                               XRIF_DIFFERENCE_PREVIOUS0,
                               XRIF_DIFFERENCE_PIXELL,
                               XRIF_DIFFERENCE_NONE,
                               XRIF_DIFFERENCE_MEAN,
                               XRIF_DIFFERENCE_MEAN_PAETH,
                               XRIF_DIFFERENCE_PAETH,
                               0 };
    const int pack[]       = {
        XRIF_REORDER_NONE, XRIF_REORDER_BYTEPACK, XRIF_REORDER_BYTEPACK_RENIBBLE, XRIF_REORDER_BITPACK };
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    unsigned char input[7 * 3 * 2 * 21 * 8];
    uint64_t      state = UINT64_MAX;
    for( size_t i = 0; i < sizeof input; ++i )
    {
        state    = state * UINT64_C( 6364136223846793005 ) + 1;
        input[i] = state >> 56;
    }
    memset( input, 255, 16 );
    memset( input + 16, 0, 16 );
    for( int k = 0; k < 10; ++k )
        for( int j = 0; j < 4; ++j )
        {
            ck_assert_int_eq( xrif_reset( id ), XRIF_NOERROR );
            ck_assert_int_eq( xrif_set_size( id, 7, 3, _i % 2 + 1, 21, types[_i % 4] ), XRIF_NOERROR );
            ck_assert_int_eq(
                xrif_configure(
                    id, predictors[k] ? predictors[k] : XRIF_DIFFERENCE_PREVIOUS, pack[j], XRIF_COMPRESS_LZ4 ),
                XRIF_NOERROR );
            ck_assert_int_eq( xrif_set_omp_parallel( id, _i / 4 ), XRIF_NOERROR );
            ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );
            size_t size = xrif_raw_size( id );
            memcpy( xrif_raw_buffer( id ), input, size );
            int rv = predictors[k] ? xrif_encode( id ) : xrif_encode_auto( id );
            ck_assert_msg( rv == XRIF_NOERROR, "encode %d predictor %d pack %d", rv, k, j );
            char     header[XRIF_HEADER_SIZE];
            uint32_t len;
            ck_assert_int_eq( xrif_write_header( header, id ), XRIF_NOERROR );
            unsigned char payload[sizeof input + 2048];
            size_t        bytes = xrif_compressed_size( id );
            ck_assert_uint_le( bytes, sizeof payload );
            memcpy( payload, xrif_raw_buffer( id ), bytes );
            ck_assert_int_eq( xrif_reset( id ), XRIF_NOERROR );
            ck_assert_int_eq( xrif_read_header( id, &len, header ), XRIF_NOERROR );
            ck_assert_int_eq( xrif_set_omp_parallel( id, _i / 4 ), XRIF_NOERROR );
            ck_assert_int_eq( xrif_set_compress_direction( id, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
            ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );
            memcpy( xrif_raw_buffer( id ), payload, bytes );
            ck_assert_int_eq( xrif_decode( id ), XRIF_NOERROR );
            ck_assert_msg( !memcmp( input, xrif_raw_buffer( id ), size ), "predictor %d pack %d", k, j );
        }
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

/// wide_limits
/**
 * Check exact wide means including the full unsigned range and half-way ties.
 * \ingroup xrif_test_wide
 */
START_TEST( wide_limits )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_difference_method( id, XRIF_DIFFERENCE_MEAN ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( id, 1, 1, 1, 2, _i ? XRIF_TYPECODE_UINT64 : XRIF_TYPECODE_INT64 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );
    uint64_t *raw = (uint64_t *)xrif_raw_buffer( id );
    raw[0]        = _i ? UINT64_MAX : (uint64_t)INT64_MIN;
    raw[1]        = _i ? UINT64_MAX - 1 : INT64_MAX;
    ck_assert_int_eq( xrif_difference_mean( id ), XRIF_NOERROR );
    ck_assert( raw[2] == UINT64_MAX );
    ck_assert_int_eq( xrif_undifference_mean( id ), XRIF_NOERROR );
    ck_assert( raw[0] == ( _i ? UINT64_MAX : (uint64_t)INT64_MIN ) );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

/// Run the wide integer tests.
int main( void )
{
#ifndef XRIF_NO_OMP
    omp_set_num_threads( 4 );
#endif
    Suite *suite = suite_create( "wide" );
    TCase *tests = tcase_create( "integers" );
    tcase_add_loop_test( tests, wide_series, 0, 8 );
    tcase_add_loop_test( tests, wide_limits, 0, 2 );
    suite_add_tcase( suite, tests );
    SRunner *r = srunner_create( suite );
    srunner_run_all( r, CK_NORMAL );
    int failed = srunner_ntests_failed( r );
    srunner_free( r );
    return failed != 0;
}
