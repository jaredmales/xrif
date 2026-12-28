/** \file xrif_test_zlib_adaptive.c
 * \brief Verify adaptive zlib compression and compatibility with ordinary readers.
 *
 * \anchor adaptive_zlib_stream
 * With zlib enabled, check that \ref xrif_set_zlib_adaptive produces streams readable
 * by stock inflate and \ref xrif_decode across worker counts and buffer modes.
 */

#include "../src/xrif_internal.h"
#include <check.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#if XRIF_HAVE_ZLIB
    #include <zlib.h>
    #ifndef XRIF_NO_OMP
        #include <omp.h>
    #endif
#endif

/// preference
/**
 * Check xrif_set_zlib_adaptive() and xrif_zlib_adaptive() on fresh, reset and invalid handles.
 * \ingroup xrif_test_zlib_adaptive
 */
START_TEST( preference )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_zlib_adaptive( id ), 0 );
#if XRIF_HAVE_ZLIB
    ck_assert_int_eq( xrif_set_zlib_adaptive( id, 1 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_zlib_adaptive( id ), 1 );
#else
    ck_assert_int_eq( xrif_set_zlib_adaptive( id, 1 ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( xrif_zlib_adaptive( id ), 0 );
#endif
    ck_assert_int_eq( xrif_reset( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_zlib_adaptive( id ), 0 );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_zlib_adaptive( id ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_set_zlib_adaptive( id, 1 ), XRIF_ERROR_INVALID_HANDLE );
}
END_TEST

#if XRIF_HAVE_ZLIB
/// \cond
enum
{
    block = 256 * 1024
};

/// Alternate noise and constant runs, including runs with a uniform byte histogram.
static void fill_input( unsigned char *input, size_t bytes )
{
    uint32_t state = 7919;
    for( size_t i = 0; i < bytes; ++i )
    {
        state    = 1664525u * state + 1013904223u;
        input[i] = ( i / block ) % 2 ? (unsigned char)( i / 256 ) : (unsigned char)( state >> 24 );
    }
}

/// Decode through a new handle configured solely from the serialized header.
static void check_reader( xrif_t id, const unsigned char *payload, const unsigned char *input, size_t bytes )
{
    char     header[XRIF_HEADER_SIZE];
    uint32_t length;
    ck_assert_int_eq( xrif_write_header_sized( header, sizeof( header ), id ), XRIF_NOERROR );
    xrif_t reader;
    ck_assert_int_eq( xrif_new( &reader ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_read_header_sized( reader, &length, header, sizeof( header ) ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_zlib_adaptive( reader ), 1 );
    ck_assert_int_eq( xrif_zlib_strategy( reader ), Z_RLE );
    ck_assert_int_eq( xrif_set_compress_direction( reader, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( reader ), XRIF_NOERROR );
    size_t size = xrif_compressed_size( reader );
    ck_assert_uint_eq( size, xrif_compressed_size( id ) );
    ck_assert( size <= xrif_raw_buffer_size( reader ) );
    memcpy( xrif_raw_buffer( reader ), payload, size );
    ck_assert_int_eq( xrif_decode( reader ), XRIF_NOERROR );
    ck_assert_int_eq( memcmp( xrif_raw_buffer( reader ), input, bytes ), 0 );
    ck_assert_int_eq( xrif_delete( reader ), XRIF_NOERROR );
}

/// Exercise both storage modes and compare the stream across team sizes.
static void check_size( size_t bytes, int on_raw )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( id, bytes, 1, 1, 1, XRIF_TYPECODE_UINT8 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, XRIF_COMPRESS_ZLIB ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_compress_on_raw( id, on_raw ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );
    const size_t   bound = xrif_min_compressed_size_zlib( id );
    unsigned char *input = malloc( bytes ), *reference = malloc( bound ), *decoded = malloc( bytes );
    unsigned char *out = malloc( bound + 1 );
    ck_assert( input && reference && decoded && out );
    fill_input( input, bytes );
    out[bound] = 0xa5;
    if( on_raw )
        ck_assert_int_eq( xrif_set_raw( id, out, bound ), XRIF_NOERROR );
    else
    {
        ck_assert_int_eq( xrif_set_compressed( id, out, bound - 1 ), XRIF_ERROR_INSUFFICIENT_SIZE );
        ck_assert_int_eq( xrif_set_compressed( id, out, bound ), XRIF_NOERROR );
    }
    ck_assert_int_eq( xrif_set_zlib_adaptive( id, 1 ), XRIF_NOERROR );
    ck_assert_uint_eq( xrif_min_compressed_size_zlib( id ), bound );
    size_t first = 0;
    for( int workers = 1; workers <= 4; workers *= 2 )
    {
    #ifndef XRIF_NO_OMP
        omp_set_dynamic( 0 );
        omp_set_num_threads( workers );
        int                  observed = 0;
        #pragma omp parallel reduction( max : observed )
        observed = omp_get_num_threads();
        ck_assert_int_eq( observed, workers );
    #endif
        ck_assert_int_eq( xrif_set_omp_parallel( id, workers > 1 ), XRIF_NOERROR );
        memcpy( xrif_raw_buffer( id ), input, bytes );
        ck_assert_int_eq( xrif_encode( id ), XRIF_NOERROR );
        const size_t size = xrif_compressed_size( id );
        ck_assert( size && size <= bound );
        ck_assert_uint_eq( out[bound], 0xa5 );
        if( workers == 1 )
        {
            first = size;
            memcpy( reference, out, size );
            if( bytes >= 2 * block )
                ck_assert( size < bytes * 3 / 4 );
        }
        ck_assert_uint_eq( first, size );
        ck_assert_int_eq( memcmp( out, reference, size ), 0 );
        z_stream dec = { 0 };
        ck_assert_int_eq( inflateInit( &dec ), Z_OK );
        dec.next_in   = out;
        dec.avail_in  = size;
        dec.next_out  = decoded;
        dec.avail_out = bytes;
        ck_assert_int_eq( inflate( &dec, Z_FINISH ), Z_STREAM_END );
        ck_assert_uint_eq( dec.total_out, bytes );
        ck_assert_uint_eq( dec.avail_in, 0 );
        ck_assert_int_eq( inflateEnd( &dec ), Z_OK );
        ck_assert_int_eq( memcmp( input, decoded, bytes ), 0 );
        check_reader( id, out, input, bytes );
    }
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
    free( out );
    free( input );
    free( reference );
    free( decoded );
}
/// \endcond

/// adaptive_stream
/**
 * Decode xrif_encode() streams using stock inflate and xrif_decode() across block boundaries.
 * \ingroup xrif_test_zlib_adaptive
 */
START_TEST( adaptive_stream )
{
#ifdef __DOXY_ONLY__
    xrif_encode();
    xrif_decode();
#endif
    const size_t lengths[] = { block - 1, block, block + 1, 2 * block, 4 * block + 8191, 5 * block + 8192 };
    for( size_t i = 0; i < sizeof( lengths ) / sizeof( lengths[0] ); ++i )
        check_size( lengths[i], _i );
}
END_TEST

/// ordinary_stream
/**
 * Check fallback and reconfiguration of xrif_compress_zlib() on a reused handle.
 * \ingroup xrif_test_zlib_adaptive
 */
START_TEST( ordinary_stream )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    size_t bytes = _i == 0 ? block - 1 : 2 * block;
    ck_assert_int_eq( xrif_set_size( id, bytes, 1, 1, 1, XRIF_TYPECODE_UINT8 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, XRIF_COMPRESS_ZLIB ), XRIF_NOERROR );
    if( _i == 1 )
        ck_assert_int_eq( xrif_set_zlib_level( id, 0 ), XRIF_NOERROR );
    if( _i == 2 )
        ck_assert_int_eq( xrif_set_zlib_strategy( id, Z_FILTERED ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );
    memset( xrif_reordered_buffer( id ), 0, bytes );
    ck_assert_int_eq( xrif_compress_zlib( id ), XRIF_NOERROR );
    size_t size = xrif_compressed_size( id );
    char  *ref  = malloc( size );
    ck_assert_ptr_nonnull( ref );
    memcpy( ref, xrif_raw_buffer( id ), size );
    ck_assert_int_eq( xrif_set_zlib_adaptive( id, 1 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_compress_zlib( id ), XRIF_NOERROR );
    if( _i == 3 )
        ck_assert( size != xrif_compressed_size( id ) || memcmp( ref, xrif_raw_buffer( id ), size ) != 0 );
    else
    {
        ck_assert_uint_eq( size, xrif_compressed_size( id ) );
        ck_assert_int_eq( memcmp( ref, xrif_raw_buffer( id ), size ), 0 );
    }
    ck_assert_int_eq( xrif_set_zlib_adaptive( id, 0 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_compress_zlib( id ), XRIF_NOERROR );
    ck_assert_uint_eq( size, xrif_compressed_size( id ) );
    ck_assert_int_eq( memcmp( ref, xrif_raw_buffer( id ), size ), 0 );
    free( ref );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

/// adaptive_retry
/**
 * Verify that a short internal output budget requests a retry without overrunning the destination.
 * \ingroup xrif_test_zlib_adaptive
 */
START_TEST( adaptive_retry )
{
    xrif_handle h        = { 0 };
    h.m_zlib_strategy    = Z_RLE;
    h.m_zlib_level       = 6;
    h.m_reordered_buffer = calloc( 2, block );
    ck_assert_ptr_nonnull( h.m_reordered_buffer );
    unsigned char out[64];
    memset( out, 0x5a, sizeof( out ) );
    ck_assert_uint_eq( xrif_zlib_adaptive_encode( &h, 2 * block, out, sizeof( out ) - 1 ), 0 );
    ck_assert_uint_eq( out[sizeof( out ) - 1], 0x5a );
    free( h.m_reordered_buffer );
}
END_TEST
#endif

/// Run adaptive compression checks with and without the optional codec.
int main( void )
{
    Suite *suite = suite_create( "zlib_adaptive" );
    TCase *tests = tcase_create( "compression" );
    tcase_set_timeout( tests, 60 );
    tcase_add_test( tests, preference );
#if XRIF_HAVE_ZLIB
    tcase_add_loop_test( tests, adaptive_stream, 0, 2 );
    tcase_add_loop_test( tests, ordinary_stream, 0, 4 );
    tcase_add_test( tests, adaptive_retry );
#endif
    suite_add_tcase( suite, tests );
    SRunner *runner = srunner_create( suite );
    srunner_run_all( runner, CK_NORMAL );
    int failures = srunner_ntests_failed( runner );
    srunner_free( runner );
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
