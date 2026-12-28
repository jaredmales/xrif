/** \file xrif_test_xz.c
 * \brief Verify optional XZ streams and decode boundaries.
 */
#include <xrif.h>
#include <check.h>
#include <string.h>

/// xz_stream
/**
 * Verify XZ configuration, stream integrity and both payload locations.
 * \ingroup xrif_test_xz
 */
START_TEST( xz_stream )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    ck_assert_str_eq( xrif_compress_method_string( XRIF_COMPRESS_XZ ), "XZ" );
    ck_assert_int_eq( xrif_set_size( id, 19, 23, 1, 3, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    if( !XRIF_HAVE_XZ )
    {
        int old = xrif_compress_method( id );
        ck_assert_int_eq( xrif_set_compress_method( id, XRIF_COMPRESS_XZ ), XRIF_ERROR_NOTIMPL );
        ck_assert_int_eq( xrif_compress_method( id ), old );
    }
    else
    {
        ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_MEAN, XRIF_REORDER_BITPACK, XRIF_COMPRESS_XZ ), 0 );
        ck_assert_int_eq( xrif_set_compress_on_raw( id, _i ), 0 );
        ck_assert_int_ne( xrif_compress( id ), 0 );
        ck_assert_int_eq( xrif_allocate( id ), 0 );
        int16_t samples[19 * 23 * 3];
        for( size_t i = 0; i < sizeof( samples ) / sizeof( *samples ); ++i )
            samples[i] = (int16_t)( i * 13 );
        memcpy( xrif_raw_buffer( id ), samples, sizeof( samples ) );
        ck_assert_int_eq( xrif_encode( id ), 0 );
        char  *payload = _i ? xrif_raw_buffer( id ) : xrif_compressed_buffer( id );
        size_t n       = xrif_compressed_size( id );
        ck_assert_uint_lt( n, xrif_min_compressed_size( id ) );
        ck_assert_int_eq( memcmp( payload,
                                  "\xfd"
                                  "7zXZ\0",
                                  6 ),
                          0 );
        char     header[XRIF_HEADER_SIZE];
        uint32_t length;
        ck_assert_int_eq( xrif_write_header( header, id ), 0 );
        ck_assert_int_eq( xrif_set_compress_method( id, XRIF_COMPRESS_LZ4 ), 0 );
        ck_assert_int_eq( xrif_read_header( id, &length, header ), 0 );
        ck_assert_int_eq( xrif_compress_method( id ), XRIF_COMPRESS_XZ );
        ck_assert_int_eq( xrif_set_compress_direction( id, XRIF_DIRECTION_DECOMPRESS ), 0 );
        ck_assert_int_eq( xrif_set_compressed_size( id, n - 1 ), 0 );
        ck_assert_int_ne( xrif_decode( id ), 0 );
        payload[n] = 1;
        ck_assert_int_eq( xrif_set_compressed_size( id, n + 1 ), 0 );
        ck_assert_int_eq( xrif_decode( id ), XRIF_ERROR_INVALID_SIZE );
        ck_assert_int_eq( xrif_set_compressed_size( id, n ), 0 );
        payload[n / 2] ^= 1;
        ck_assert_int_ne( xrif_decode( id ), 0 );
        payload[n / 2] ^= 1;
        ck_assert_int_eq( xrif_decode( id ), 0 );
        ck_assert_int_eq( memcmp( samples, xrif_raw_buffer( id ), sizeof( samples ) ), 0 );
    }
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST

/// Run XZ stream checks.
int main( void )
{
    Suite *suite = suite_create( "XZ" );
    TCase *tests = tcase_create( "streams" );
    tcase_add_loop_test( tests, xz_stream, 0, 2 );
    suite_add_tcase( suite, tests );
    SRunner *runner = srunner_create( suite );
    srunner_run_all( runner, CK_NORMAL );
    int failed = srunner_ntests_failed( runner );
    srunner_free( runner );
    return failed != 0;
}
