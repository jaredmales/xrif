/** \file xrif_test_codec_failures.c
 * \brief Exercise codec error propagation, replacement and cleanup.
 */
#include "xrif_internal.h"
#include "xrif_size_internal.h"
#include "optimized_ricecomp.h"
#include <check.h>
#include <stdlib.h>
#include <string.h>
#ifndef XRIF_NO_OMP
    #include <omp.h>
#endif

/// \cond
#ifndef __DOXY_ONLY__
static int fail_reference;
    #define xrif_reference_transform( h, inverse )                                                                     \
        ( fail_reference ? XRIF_ERROR_FAILURE : xrif_reference_transform( h, inverse ) )
    #include "../src/xrif_difference_mean.c"
    #define fold wide_fold
    #include "../src/xrif_wide.c"
    #undef fold
    #undef xrif_reference_transform
// Substitute only calls inside the test's copies of the adapters. Each suite runs with real XRIF storage.
static int fail_compress, fail_alloc;
    #define LZ4_compress_fast( ... ) ( fail_compress ? 0 : LZ4_compress_fast( __VA_ARGS__ ) )
    #define LZ4_compress_HC( ... ) ( fail_compress ? 0 : LZ4_compress_HC( __VA_ARGS__ ) )
    #define fastlz_compress_level( ... ) ( fail_compress ? 0 : fastlz_compress_level( __VA_ARGS__ ) )
    #include "../src/xrif_compress_lz4.c"
    #include "../src/xrif_compress_lz4hc.c"
    #include "../src/xrif_compress_fastlz.c"
    #undef LZ4_compress_fast
    #undef LZ4_compress_HC
    #undef fastlz_compress_level
    #define xrif_rice16_encode( ... ) ( fail_compress ? -1 : xrif_rice16_encode( __VA_ARGS__ ) )
    #define malloc( bytes ) ( fail_alloc ? NULL : malloc( bytes ) )
    #include "../src/xrif_compress_rice.c"
    #undef malloc
    #undef xrif_rice16_encode

    #if XRIF_HAVE_ZSTD
static int fail_parameter, fail_free;
        #define ZSTD_createCCtx() ( fail_alloc ? NULL : ZSTD_createCCtx() )
        #define ZSTD_createDCtx() ( fail_alloc ? NULL : ZSTD_createDCtx() )
        #define ZSTD_CCtx_setParameter( ... ) ( fail_parameter ? SIZE_MAX : ZSTD_CCtx_setParameter( __VA_ARGS__ ) )
        #define ZSTD_compress2( ... ) ( fail_compress ? SIZE_MAX : ZSTD_compress2( __VA_ARGS__ ) )
        // Always release real storage before reporting the simulated error.
        #define ZSTD_freeCCtx( ptr ) ( ZSTD_freeCCtx( ptr ) | ( fail_free ? SIZE_MAX : 0 ) )
        #define ZSTD_freeDCtx( ptr ) ( ZSTD_freeDCtx( ptr ) | ( fail_free ? SIZE_MAX : 0 ) )
        #include "../src/xrif_compress_zstd.c"
        #undef ZSTD_createCCtx
        #undef ZSTD_createDCtx
        #undef ZSTD_CCtx_setParameter
        #undef ZSTD_compress2
        #undef ZSTD_freeCCtx
        #undef ZSTD_freeDCtx
    #endif

    #if XRIF_HAVE_ZLIB
static int fail_end, fail_bound, fail_init, fail_reset;
        #define deflateEnd( ptr ) ( deflateEnd( ptr ) == Z_OK && !fail_end ? Z_OK : Z_STREAM_ERROR )
        #define inflateEnd( ptr ) ( inflateEnd( ptr ) == Z_OK && !fail_end ? Z_OK : Z_STREAM_ERROR )
        #define deflateBound( ... ) ( fail_bound ? 0 : deflateBound( __VA_ARGS__ ) )
        #define deflateInit2_( ... ) ( fail_init ? Z_MEM_ERROR : deflateInit2_( __VA_ARGS__ ) )
        #define deflateReset( ptr ) ( fail_reset ? Z_STREAM_ERROR : deflateReset( ptr ) )
        #define deflate( ... ) ( fail_compress ? Z_STREAM_ERROR : deflate( __VA_ARGS__ ) )
        #include "../src/xrif_compress_zlib.c"
        #include "../src/xrif_zlib_adaptive.c"
        #if XRIF_HAVE_ZSTD
            #define ZSTD_decompress( ... ) ( fail_compress ? SIZE_MAX : ZSTD_decompress( __VA_ARGS__ ) )
            #include "../src/xrif_compress_hybrid.c"
            #undef ZSTD_decompress
        #endif
        #undef deflateEnd
        #undef inflateEnd
        #undef deflateBound
        #undef deflateInit2_
        #undef deflateReset
        #undef deflate
    #endif
#endif
/// \endcond

/// failed_payload
/** Check the reported length and retry after an encoder failure.
 * \ingroup xrif_test_codec_failures
 */
START_TEST( failed_payload )
{
    const int methods[] = {
        XRIF_COMPRESS_LZ4, XRIF_COMPRESS_LZ4HC, XRIF_COMPRESS_FASTLZ, XRIF_COMPRESS_RICE, XRIF_COMPRESS_ZSTD };
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), 0 );
    ck_assert_int_eq( xrif_set_size( id, 65537, 1, 1, 1, XRIF_TYPECODE_INT16 ), 0 );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, methods[_i] ), 0 );
    ck_assert_int_eq( xrif_allocate( id ), 0 );
    for( int parallel = 0; parallel < 2; ++parallel )
    {
        ck_assert_int_eq( xrif_set_omp_parallel( id, parallel ), 0 );
        memset( xrif_raw_buffer( id ), 0, xrif_raw_size( id ) );
        ck_assert_int_eq( xrif_set_compressed_size( id, 17 ), 0 );
        fail_compress = 1;
        ck_assert_int_eq( xrif_encode( id ), XRIF_ERROR_FAILURE );
        ck_assert_uint_eq( xrif_compressed_size( id ), 0 );
        fail_compress = 0;
        ck_assert_int_eq( xrif_encode( id ), 0 );
        ck_assert_uint_gt( xrif_compressed_size( id ), 0 );
    }
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST

/// rice_workspace
/** Fail offset allocation for a cube larger than the stack directory.
 * \ingroup xrif_test_codec_failures
 */
START_TEST( rice_workspace )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), 0 );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, XRIF_COMPRESS_RICE ), 0 );
    ck_assert_uint_eq( xrif_min_compressed_size( id ), 0 );
    ck_assert_int_eq( xrif_set_size( id, 65536, 1, 1, 65, XRIF_TYPECODE_INT16 ), 0 );
    ck_assert_int_eq( xrif_allocate( id ), 0 );
    fail_alloc = 1;
    ck_assert_int_eq( xrif_encode( id ), XRIF_ERROR_MALLOC );
    fail_alloc = 0;
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST

#if XRIF_HAVE_ZSTD
/// zstd_failures
/** Verify native allocation, live level updates, and shutdown errors in both directions.
 * \ingroup xrif_test_codec_failures
 */
START_TEST( zstd_failures )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), 0 );
    int direction = _i ? XRIF_DIRECTION_DECOMPRESS : XRIF_DIRECTION_COMPRESS;
    fail_alloc    = 1;
    ck_assert_int_eq( xrif_set_compress_method_direction( id, XRIF_COMPRESS_ZSTD, direction ), XRIF_ERROR_MALLOC );
    fail_alloc = 0;
    ck_assert_int_eq( xrif_compress_method( id ), XRIF_COMPRESS_LZ4 );
    fail_parameter = 1;
    ck_assert_int_eq( xrif_set_compress_method( id, XRIF_COMPRESS_ZSTD ), XRIF_ERROR_LIBERR );
    fail_parameter = 0;
    ck_assert_int_eq( xrif_set_compress_method_direction( id, XRIF_COMPRESS_ZSTD, direction ), 0 );
    if( !_i )
    {
        int before     = xrif_zstd_level( id );
        fail_parameter = 1;
        ck_assert_int_eq( xrif_set_zstd_level( id, 4 ), XRIF_ERROR_LIBERR );
        fail_parameter = 0;
        ck_assert_int_eq( xrif_zstd_level( id ), before );
    }
    fail_free = 1;
    ck_assert_int_eq( xrif_setup_zstd( id ), XRIF_ERROR_LIBERR );
    fail_free = 0;
    ck_assert_ptr_null( xrif_zstd_cctx( id ) );
    ck_assert_ptr_null( xrif_zstd_dctx( id ) );
    ck_assert_int_eq( xrif_setup_zstd( id ), 0 );
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST
#endif

#if XRIF_HAVE_ZLIB
/// zlib_failures
/** Verify cleanup on replacement errors and rejection of wrong decoded lengths.
 * \ingroup xrif_test_codec_failures
 */
START_TEST( zlib_failures )
{
    xrif_context h;
    ck_assert_int_eq( xrif_impl_new( &h ), 0 );
    ck_assert_int_eq( xrif_impl_set_size( h, 32, 32, 1, 2, XRIF_TYPECODE_INT16 ), 0 );
    h->m_compress_direction = 77;
    ck_assert_int_eq( xrif_impl_setup_zlib( h ), XRIF_ERROR_INVALIDCONFIG );
    #if XRIF_HAVE_ZSTD
    ck_assert_int_eq( xrif_impl_setup_zstd( h ), XRIF_ERROR_INVALIDCONFIG );
    #endif
    int direction           = _i ? XRIF_DIRECTION_DECOMPRESS : XRIF_DIRECTION_COMPRESS;
    h->m_compress_direction = direction;
    fail_bound              = 1;
    ck_assert_uint_eq( xrif_impl_min_compressed_size_zlib( h ), 0 );
    fail_bound = 0;
    fail_end   = 1;
    ck_assert_uint_eq( xrif_impl_min_compressed_size_zlib( h ), 0 );
    fail_end = 0;
    ck_assert_int_eq( xrif_impl_set_compress_method_direction( h, XRIF_COMPRESS_ZLIB, direction ), 0 );
    h->m_compress_direction = 77;
    ck_assert_int_eq( xrif_impl_shutdown_zlib( h ), XRIF_ERROR_INVALIDCONFIG );
    h->m_compress_direction = direction;
    fail_end                = 1;
    ck_assert_int_ne( xrif_impl_setup_zlib( h ), 0 );
    ck_assert_ptr_null( h->m_zlib_stream );
    ck_assert_int_eq( xrif_impl_setup_zlib( h ), 0 );
    if( !_i )
    {
        ck_assert_int_ne( xrif_impl_set_zlib_level( h, 1 ), 0 );
        ck_assert_ptr_null( h->m_zlib_stream );
        ck_assert_int_eq( xrif_impl_setup_zlib( h ), 0 );
    }
    ck_assert_int_ne( xrif_impl_set_compress_method( h, XRIF_COMPRESS_LZ4 ), 0 );
    ck_assert_int_eq( xrif_impl_setup_zlib( h ), 0 );
    ck_assert_int_ne( xrif_impl_reset( h ), 0 );
    fail_end = 0;
    ck_assert_int_eq( xrif_impl_delete( h ), 0 );

    char     input[24] = { 0 }, packed[128], output[25];
    size_t   n = 0, written = 0;
    z_stream stream = { 0 };
    ck_assert_int_eq( xrif_zlib_transfer( &stream, input, 24, packed, 128, 0, &n ), XRIF_ERROR_LIBERR );
    ck_assert_int_eq( deflateInit( &stream, 1 ), Z_OK );
    ck_assert_int_eq( xrif_zlib_transfer( &stream, input, 24, packed, 128, 0, &n ), 0 );
    ck_assert_int_eq( deflateEnd( &stream ), Z_OK );
    ck_assert_int_eq( inflateInit( &stream ), Z_OK );
    ck_assert_int_eq( xrif_zlib_transfer( &stream, packed, n, output, _i ? 25 : 23, 1, &written ),
                      XRIF_ERROR_INVALID_SIZE );
    ck_assert_int_eq( inflateEnd( &stream ), Z_OK );
}
END_TEST

/// adaptive_fallback
/** Each native block failure must request the safe ordinary encoder fallback.
 * \ingroup xrif_test_codec_failures
 */
START_TEST( adaptive_fallback )
{
    xrif_context h;
    ck_assert_int_eq( xrif_impl_new( &h ), 0 );
    ck_assert_int_eq( xrif_impl_set_size( h, 512, 512, 1, 1, XRIF_TYPECODE_INT16 ), 0 );
    ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_NONE, XRIF_REORDER_BITPACK, XRIF_COMPRESS_ZLIB ), 0 );
    ck_assert_int_eq( xrif_impl_allocate( h ), 0 );
    memset( h->m_reordered_buffer, 0, h->m_reordered_buffer_size );
    fail_init     = _i == 0;
    fail_reset    = _i == 1;
    fail_compress = _i == 2;
    ck_assert_uint_eq(
        xrif_zlib_adaptive_encode( h, h->m_raw_size, (unsigned char *)h->m_raw_buffer, h->m_raw_buffer_size ), 0 );
    #if XRIF_HAVE_ZSTD
    if( fail_init )
        ck_assert_int_eq( xrif_hybrid_transfer( h, 0 ), XRIF_ERROR_LIBERR );
    #endif
    fail_init = fail_reset = fail_compress = 0;
    ck_assert_int_eq( xrif_impl_delete( h ), 0 );
}
END_TEST
#endif

/// reference_failure
/** Reject short MEAN buffers and stop before applying residuals if the reference fails to decode.
 * \ingroup xrif_test_codec_failures
 */
START_TEST( reference_failure )
{
#ifdef __DOXY_ONLY__
    xrif_undifference_mean();
#endif
    xrif_context h;
    ck_assert_int_eq( xrif_impl_new( &h ), 0 );
    ck_assert_int_eq( xrif_impl_set_size( h, 4, 1, 1, 2, _i ? XRIF_TYPECODE_UINT64 : XRIF_TYPECODE_UINT16 ), 0 );
    ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_MEAN, XRIF_REORDER_BITPACK, XRIF_COMPRESS_NONE ), 0 );
    ck_assert_int_eq( xrif_impl_difference_mean( h ), XRIF_ERROR_NOT_SETUP );
    ck_assert_int_eq( xrif_wide_pack( h, XRIF_REORDER_BITPACK, 0 ), XRIF_ERROR_NOT_SETUP );
    ck_assert_int_eq( xrif_impl_allocate( h ), 0 );
    if( !_i )
        ck_assert_int_eq( xrif_wide_pack( h, XRIF_REORDER_BITPACK, 0 ), XRIF_ERROR_INVALID_TYPE );
    size_t capacity      = h->m_raw_buffer_size;
    h->m_raw_buffer_size = h->m_raw_size;
    ck_assert_int_eq( xrif_impl_undifference_mean( h ), XRIF_ERROR_INSUFFICIENT_SIZE );
    ck_assert_int_eq( xrif_impl_reorder_bitpack( h ), XRIF_ERROR_INSUFFICIENT_SIZE );
    h->m_raw_buffer_size = capacity;
    unsigned char original[8 * sizeof( uint64_t )], residuals[12 * sizeof( uint64_t )];
    for( size_t i = 0; i < sizeof( original ); ++i )
        original[i] = (unsigned char)( i * 23 );
    memcpy( h->m_raw_buffer, original, h->m_raw_size );
    ck_assert_int_eq( xrif_impl_difference_mean( h ), 0 );
    ck_assert_int_eq( xrif_impl_reorder_bitpack( h ), 0 );
    memset( h->m_raw_buffer, 0, capacity );
    ck_assert_int_eq( xrif_impl_unreorder_bitpack( h ), 0 );
    size_t stored = 12 * h->m_data_size;
    memcpy( residuals, h->m_raw_buffer, stored );
    fail_reference = 1;
    ck_assert_int_eq( xrif_impl_undifference_mean( h ), XRIF_ERROR_FAILURE );
    fail_reference = 0;
    ck_assert_mem_eq( h->m_raw_buffer, residuals, stored );
    ck_assert_int_eq( xrif_impl_undifference_mean( h ), 0 );
    ck_assert_mem_eq( h->m_raw_buffer, original, h->m_raw_size );
    ck_assert_int_eq( xrif_impl_delete( h ), 0 );
}
END_TEST

/// invalid_extents
/** Check geometry failures before data access and reject an invalid tiny FastLZ level.
 * \ingroup xrif_test_codec_failures
 */
START_TEST( invalid_extents )
{
    xrif_context  h;
    xrif_geometry g;
    ck_assert_int_eq( xrif_impl_new( &h ), 0 );
    ck_assert_uint_eq( xrif_impl_min_compressed_size_fastlz( h ), 0 );
    ck_assert_uint_eq( xrif_impl_min_compressed_size_zstd( h ), 0 );
    ck_assert_int_eq( xrif_impl_set_size( h, 2, 1, 1, 1, XRIF_TYPECODE_UINT16 ), 0 );
    ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, XRIF_COMPRESS_FASTLZ ), 0 );
    ck_assert_int_eq( xrif_impl_allocate( h ), 0 );
    h->m_fastlz_level = 3;
    ck_assert_int_eq( xrif_impl_compress( h ), XRIF_ERROR_INVALIDCONFIG );
    ck_assert_int_eq( xrif_validate_reorder( h, &g, 0, 999 ), XRIF_ERROR_INVALID_SIZE );
    h->m_type_code = 99;
    ck_assert_int_eq( xrif_geometry_get( h, &g ), XRIF_ERROR_INVALID_TYPE );
    ck_assert_int_eq( xrif_impl_reset( h ), 0 );

    // Exercise extent calculations only. No memory proportional to the shapes is allocated.
#if SIZE_MAX == UINT64_MAX
    const uint32_t width = 1u << 31, height = 1u << 30;
#else
    const uint32_t width = 1u << 15, height = 1u << 14;
#endif
    ck_assert_int_eq( xrif_impl_set_size( h, width, height, 1, 3, XRIF_TYPECODE_UINT16 ), 0 );
    ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_MEAN, XRIF_REORDER_BITPACK, XRIF_COMPRESS_NONE ), 0 );
    ck_assert_uint_eq( xrif_impl_min_reordered_size( h ), 0 );
#if XRIF_HAVE_ZLIB && XRIF_HAVE_ZSTD
    ck_assert_uint_eq( xrif_hybrid_bound( h ), 0 );
#endif
    // A byte cube can fit when the requested 16-plane padded representation cannot.
    ck_assert_int_eq( xrif_geometry_make( &g, width + ( width - 1 ), 1, 1, width + ( width - 1 ), XRIF_TYPECODE_UINT8 ),
                      0 );
    ck_assert_uint_eq( xrif_reordered_bytes( &g, g.m_storage_frames - 1, XRIF_REORDER_BITPACK ), 0 );
#if XRIF_HAVE_ZSTD
    // The native bound exceeds PTRDIFF_MAX. Supply metadata only and intercept any backend call.
    ck_assert_int_eq( xrif_impl_set_size( h, width, height, 1, 2, XRIF_TYPECODE_UINT16 ), 0 );
    ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, XRIF_COMPRESS_ZSTD ), 0 );
    char raw, reordered;
    h->m_raw_buffer       = &raw;
    h->m_reordered_buffer = &reordered;
    h->m_raw_buffer_size = h->m_reordered_buffer_size = SIZE_MAX;
    fail_compress                                     = 1;
    ck_assert_int_eq( xrif_impl_compress_zstd( h ), XRIF_ERROR_INVALID_SIZE );
    fail_compress = 0;
#endif
    ck_assert_int_eq( xrif_impl_delete( h ), 0 );
}
END_TEST

/// rice_surplus
/** Reject surplus bytes both inside and beyond the maximum chunk extent.
 * \ingroup xrif_test_codec_failures
 */
START_TEST( rice_surplus )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), 0 );
    ck_assert_int_eq( xrif_set_size( id, 32, 1, 1, 1, XRIF_TYPECODE_UINT16 ), 0 );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, XRIF_COMPRESS_RICE ), 0 );
    ck_assert_int_eq( xrif_set_compress_on_raw( id, 0 ), 0 );
    ck_assert_int_eq( xrif_allocate_raw( id ), 0 );
    char payload[128] = { 0 };
    ck_assert_int_eq( xrif_set_compressed( id, payload, sizeof( payload ) ), 0 );
    memset( xrif_raw_buffer( id ), 0, 64 );
    ck_assert_int_eq( xrif_encode( id ), 0 );
    ck_assert_int_eq( xrif_set_compressed_size( id, xrif_compressed_size( id ) + 1 ), 0 );
    ck_assert_int_eq( xrif_decode( id ), XRIF_ERROR_INVALID_SIZE );
    ck_assert_int_eq( xrif_set_compressed_size( id, sizeof( payload ) ), 0 );
    ck_assert_int_eq( xrif_decode( id ), XRIF_ERROR_INVALID_SIZE );
    ck_assert_int_eq( xrif_delete( id ), 0 );
}
END_TEST

#if XRIF_HAVE_ZLIB && XRIF_HAVE_ZSTD
/// hybrid_failure
/** Cap the worker team at the plane count and propagate errors from a valid Zstandard frame.
 * \ingroup xrif_test_codec_failures
 */
START_TEST( hybrid_failure )
{
    xrif_context h;
    ck_assert_int_eq( xrif_impl_new( &h ), 0 );
    ck_assert_int_eq( xrif_hybrid_transfer( h, 0 ), XRIF_ERROR_NOT_SETUP );
    ck_assert_int_eq( xrif_impl_set_size( h, 256, 16, 1, 1, XRIF_TYPECODE_UINT16 ), 0 );
    ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_NONE, XRIF_REORDER_BITPACK, XRIF_COMPRESS_HYBRID ), 0 );
    ck_assert_int_eq( xrif_impl_allocate( h ), 0 );
    memset( h->m_raw_buffer, 0, h->m_raw_size );
    #ifndef XRIF_NO_OMP
    int saved = omp_get_max_threads();
    omp_set_num_threads( 17 );
    h->m_omp_parallel = 1;
    #endif
    ck_assert_int_eq( xrif_impl_encode( h ), 0 );
    #ifndef XRIF_NO_OMP
    omp_set_num_threads( saved );
    #endif
    ck_assert_int_eq( xrif_impl_set_compress_direction( h, XRIF_DIRECTION_DECOMPRESS ), 0 );
    fail_compress = 1;
    ck_assert_int_eq( xrif_impl_decode( h ), XRIF_ERROR_LIBERR );
    fail_compress = 0;
    ck_assert_int_eq( xrif_impl_decode( h ), 0 );
    ck_assert_int_eq( xrif_impl_delete( h ), 0 );
}
END_TEST
#endif

/// Run failure and recovery tests independently of external codec availability.
int main( void )
{
    Suite *suite = suite_create( "codec failures" );
    TCase *tests = tcase_create( "failures" );
    tcase_add_loop_test( tests, failed_payload, 0, 4 + XRIF_HAVE_ZSTD );
    tcase_add_test( tests, rice_workspace );
    tcase_add_test( tests, rice_surplus );
    tcase_add_test( tests, invalid_extents );
    tcase_add_loop_test( tests, reference_failure, 0, 2 );
#if XRIF_HAVE_ZLIB && XRIF_HAVE_ZSTD
    tcase_add_test( tests, hybrid_failure );
#endif
#if XRIF_HAVE_ZSTD
    tcase_add_loop_test( tests, zstd_failures, 0, 2 );
#endif
#if XRIF_HAVE_ZLIB
    tcase_add_loop_test( tests, zlib_failures, 0, 2 );
    tcase_add_loop_test( tests, adaptive_fallback, 0, 3 );
#endif
    suite_add_tcase( suite, tests );
    SRunner *runner = srunner_create( suite );
    srunner_run_all( runner, CK_NORMAL );
    int failed = srunner_ntests_failed( runner );
    srunner_free( runner );
    return failed != 0;
}
