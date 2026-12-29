/** \file xrif_test_timespec.c
 * \brief Verify timestamp vectors and structured counter and clock records.
 */
#include <xrif.h>
#include <check.h>
#include <string.h>

/// records
/**
 * Check xrif_set_timespecs(), xrif_get_timespecs() and \ref XRIF_DIFFERENCE_TIMESPEC.
 * \ingroup xrif_test_timespec
 */
START_TEST( records )
{
    enum
    {
        n = 1024
    };
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    int w = _i ? 5 : 2;
    ck_assert_int_eq( xrif_set_size( id, w, 1, 1, n, XRIF_TYPECODE_UINT64 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_TIMESPEC, XRIF_REORDER_BYTEPACK, XRIF_COMPRESS_LZ4 ),
                      XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );
    struct timespec ts[n], out[n];
    uint64_t       *raw = (uint64_t *)xrif_raw_buffer( id );
    for( size_t i = 0; i < n; ++i )
    {
        ts[i].tv_sec  = (time_t)( i / 10 ) - 1;
        ts[i].tv_nsec = i % 10 * 100000000;
        if( _i )
            raw[i * w] = UINT64_MAX - 42 + i;
    }
    ck_assert_int_eq( xrif_set_timespecs( id, 0, ts, n ), XRIF_NOERROR );
    if( _i )
    {
        ts[2].tv_sec  = -10;
        ts[6].tv_nsec = 999999999;
        ck_assert_int_eq( xrif_set_timespecs( id, 1, ts, n ), XRIF_NOERROR );
    }
    uint64_t saved[n * 5];
    memcpy( saved, raw, xrif_raw_size( id ) );
    ck_assert_int_eq( xrif_difference( id ), XRIF_NOERROR );
    for( size_t i = 11; i < n; ++i )
        for( int j = 0; j < w; ++j )
            ck_assert_uint_eq( raw[i * w + j], 0 );
    ck_assert_int_eq( xrif_undifference( id ), XRIF_NOERROR );
    ck_assert_int_eq( memcmp( raw, saved, xrif_raw_size( id ) ), 0 );
    ck_assert_int_eq( xrif_encode( id ), XRIF_NOERROR );
    ck_assert_uint_lt( xrif_compressed_size( id ), xrif_raw_size( id ) / 10 );
    char     header[XRIF_HEADER_SIZE];
    uint32_t len;
    ck_assert_int_eq( xrif_write_header( header, id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_difference_method( id, XRIF_DIFFERENCE_NONE ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_read_header( id, &len, header ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_TIMESPEC );
    ck_assert_int_eq( xrif_set_compress_direction( id, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_decode( id ), XRIF_NOERROR );
    ck_assert_int_eq( memcmp( raw, saved, xrif_raw_size( id ) ), 0 );
    ck_assert_int_eq( xrif_get_timespecs( id, _i, out, n ), XRIF_NOERROR );
    for( size_t i = 0; i < n; ++i )
    {
        ck_assert( out[i].tv_sec == ts[i].tv_sec );
        ck_assert( out[i].tv_nsec == ts[i].tv_nsec );
    }
    ts[n - 1].tv_nsec = 1000000000;
    ck_assert_int_eq( xrif_set_timespecs( id, _i, ts, n ), XRIF_ERROR_BADARG );
    ck_assert_int_eq( memcmp( raw, saved, xrif_raw_size( id ) ), 0 );
    ck_assert_int_eq( xrif_set_timespecs( id, 0, NULL, n ), XRIF_ERROR_NULLPTR );
    ck_assert_int_eq( xrif_get_timespecs( id, 2, out, n ), XRIF_ERROR_INVALID_SIZE );
    ck_assert_int_eq( xrif_set_timespecs( id, 0, ts, n - 1 ), XRIF_ERROR_INVALID_SIZE );
    raw[n * w - 1] = UINT64_MAX;
    ck_assert_int_eq( xrif_difference( id ), XRIF_ERROR_BADARG );
    ck_assert_int_eq( xrif_get_timespecs( id, _i, out, n ), XRIF_ERROR_BADARG );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

/// Run timestamp checks.
int main( void )
{
    Suite *suite = suite_create( "timespec" );
    TCase *tests = tcase_create( "records" );
    tcase_add_loop_test( tests, records, 0, 2 );
    suite_add_tcase( suite, tests );
    SRunner *r = srunner_create( suite );
    srunner_run_all( r, CK_NORMAL );
    int failed = srunner_ntests_failed( r );
    srunner_free( r );
    return failed != 0;
}
