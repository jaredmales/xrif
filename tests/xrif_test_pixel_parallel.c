/** \file xrif_test_pixel_parallel.c
 * \brief Independent-reference regressions for serial and parallel pixel differencing.
 */

/* Private fixtures exercise deliberately invalid state and allocation boundaries. */
#include "../src/xrif_internal.h"
#include <check.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined( _OPENMP ) && !defined( XRIF_NO_OMP )
    #include <omp.h>
#endif

/// \cond
/// Typed implementation symbols are linked from production code but are not public-header declarations.
extern xrif_error_t xrif_difference_pixel0_sint8( xrif_context handle );
extern xrif_error_t xrif_difference_pixel0_sint16( xrif_context handle );
extern xrif_error_t xrif_difference_pixel0_sint32( xrif_context handle );
extern xrif_error_t xrif_difference_pixel0_sint64( xrif_context handle );
extern xrif_error_t xrif_undifference_pixel0_sint8( xrif_context handle );
extern xrif_error_t xrif_undifference_pixel0_sint16( xrif_context handle );
extern xrif_error_t xrif_undifference_pixel0_sint32( xrif_context handle );
extern xrif_error_t xrif_undifference_pixel0_sint64( xrif_context handle );
extern xrif_error_t xrif_difference_pixelL_sint8( xrif_context handle );
extern xrif_error_t xrif_difference_pixelL_sint16( xrif_context handle );
extern xrif_error_t xrif_difference_pixelL_sint32( xrif_context handle );
extern xrif_error_t xrif_difference_pixelL_sint64( xrif_context handle );
extern xrif_error_t xrif_undifference_pixelL_sint8( xrif_context handle );
extern xrif_error_t xrif_undifference_pixelL_sint16( xrif_context handle );
extern xrif_error_t xrif_undifference_pixelL_sint32( xrif_context handle );
extern xrif_error_t xrif_undifference_pixelL_sint64( xrif_context handle );

/// Include narrow planes, row crossings, plane boundaries, and uneven worker partitions.
typedef struct
{
    uint32_t m_width, m_height, m_depth, m_frames;
} shape;

static const shape shapes[]                            = { { 1, 1, 1, 1 },
                                                           { 2, 1, 1, 1 },
                                                           { 1, 7, 1, 1 },
                                                           { 7, 1, 1, 1 },
                                                           { 3, 5, 1, 1 },
                                                           { 127, 17, 1, 1 },
                                                           { 2, 1, 3, 1 },
                                                           { 2, 3, 1, 5 },
                                                           { 7, 5, 3, 2 },
                                                           { 17, 13, 2, 3 },
                                                           { 4096, 1, 1, 1 },
                                                           { 19, 7, 2, 5 } };
static const int   types[]                             = { XRIF_TYPECODE_INT8,
                                                           XRIF_TYPECODE_UINT8,
                                                           XRIF_TYPECODE_INT16,
                                                           XRIF_TYPECODE_UINT16,
                                                           XRIF_TYPECODE_INT32,
                                                           XRIF_TYPECODE_UINT32,
                                                           XRIF_TYPECODE_INT64,
                                                           XRIF_TYPECODE_UINT64 };
static const int   methods[]                           = { XRIF_DIFFERENCE_PIXEL0, XRIF_DIFFERENCE_PIXELL };
static xrif_error_t ( *const forward[2][4] )( xrif_context ) = { { xrif_difference_pixel0_sint8,
                                                                   xrif_difference_pixel0_sint16,
                                                                   xrif_difference_pixel0_sint32,
                                                                   xrif_difference_pixel0_sint64 },
                                                                 { xrif_difference_pixelL_sint8,
                                                                   xrif_difference_pixelL_sint16,
                                                                   xrif_difference_pixelL_sint32,
                                                                   xrif_difference_pixelL_sint64 } };
static xrif_error_t ( *const inverse[2][4] )( xrif_context ) = { { xrif_undifference_pixel0_sint8,
                                                                   xrif_undifference_pixel0_sint16,
                                                                   xrif_undifference_pixel0_sint32,
                                                                   xrif_undifference_pixel0_sint64 },
                                                                 { xrif_undifference_pixelL_sint8,
                                                                   xrif_undifference_pixelL_sint16,
                                                                   xrif_undifference_pixelL_sint32,
                                                                   xrif_undifference_pixelL_sint64 } };

/// Verify the actual team size so a serialized runtime cannot silently pass parallel coverage.
static void workers( int requested )
{
#if defined( _OPENMP ) && !defined( XRIF_NO_OMP )
    omp_set_dynamic( 0 );
    omp_set_num_threads( requested );
    int                  actual = 0;
    #pragma omp parallel reduction( max : actual )
    actual = omp_get_num_threads();
    ck_assert_int_eq( actual, requested );
#else
    (void)requested;
#endif
}

/// Bounded samples avoid the independent F12 signed-arithmetic overflow issue.
static int64_t sample( size_t plane, size_t pixel, int pattern, int unsigned_type )
{
    int64_t value = pattern == 0   ? (int64_t)( plane % 7 ) + 1
                    : pattern == 1 ? (int64_t)( ( pixel * 7 + plane * 11 ) % 61 ) - 30
                                   : ( pixel % 2 ? -20 : 20 ) + (int64_t)( plane % 5 );
    return value + ( unsigned_type ? 64 : 0 );
}

/// Store reference object bytes without relying on an unaligned typed test pointer.
static void put( char *where, size_t bytes, int64_t value )
{
    switch( bytes )
    {
    case 1:
    {
        int8_t v = (int8_t)value;
        memcpy( where, &v, bytes );
        break;
    }
    case 2:
    {
        int16_t v = (int16_t)value;
        memcpy( where, &v, bytes );
        break;
    }
    case 4:
    {
        int32_t v = (int32_t)value;
        memcpy( where, &v, bytes );
        break;
    }
    case 8:
        memcpy( where, &value, bytes );
        break;
    default:
        ck_abort_msg( "unexpected element size" );
    }
}

/// Compute expected bytes from immutable samples, independently of the library's in-place traversal.
static void reference( char *original, char *encoded, const shape *s, int type, int method, int pattern )
{
    size_t bytes        = xrif_typesize( types[type] );
    size_t plane_pixels = (size_t)s->m_width * s->m_height;
    size_t planes       = (size_t)s->m_depth * s->m_frames;
    for( size_t plane = 0; plane < planes; ++plane )
        for( size_t pixel = 0; pixel < plane_pixels; ++pixel )
        {
            int64_t value    = sample( plane, pixel, pattern, type % 2 );
            int64_t previous = 0;
            if( pixel )
            {
                size_t predecessor = method == 1 && pixel % s->m_width == 0 ? pixel - s->m_width : pixel - 1;
                previous           = sample( plane, predecessor, pattern, type % 2 );
            }
            size_t offset = ( plane * plane_pixels + pixel ) * bytes;
            put( original + offset, bytes, value );
            put( encoded + offset, bytes, value - previous );
        }
}

/// Construct a configured handle; tests choose exact storage or the production allocator explicitly.
static xrif_context make_handle( const shape *s, int type, int method )
{
    xrif_context h;
    ck_assert_int_eq( xrif_impl_new( &h ), XRIF_NOERROR );
    h->m_calc_performance = 0;
    ck_assert_int_eq( xrif_impl_set_size( h, s->m_width, s->m_height, s->m_depth, s->m_frames, types[type] ),
                      XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_configure( h, methods[method], XRIF_REORDER_NONE, XRIF_COMPRESS_NONE ), XRIF_NOERROR );
    return h;
}

/// Exercise each exported typed function and both dispatcher layers.
static xrif_error_t transform( xrif_context h, int type, int method, int path, int undo )
{
    if( path == 0 )
        return undo ? inverse[method][type / 2]( h ) : forward[method][type / 2]( h );
    if( path == 2 )
        return undo ? xrif_impl_undifference( h ) : xrif_impl_difference( h );
    if( method == 0 )
        return undo ? xrif_impl_undifference_pixel0( h ) : xrif_impl_difference_pixel0( h );
    return undo ? xrif_impl_undifference_pixelL( h ) : xrif_impl_difference_pixelL( h );
}

/// Report which shape/type/direction failed instead of relying only on a round-trip comparison.
static void equal_bytes( const char *actual,
                         const char *expected,
                         size_t      bytes,
                         int         type,
                         int         method,
                         int         path,
                         size_t      shape_index,
                         int         threads,
                         int         parallel,
                         const char *stage )
{
    ck_assert_msg( memcmp( actual, expected, bytes ) == 0,
                   "type=%d method=%d path=%d shape=%zu workers=%d parallel=%d stage=%s",
                   types[type],
                   methods[method],
                   path,
                   shape_index,
                   threads,
                   parallel,
                   stage );
}
/// \endcond

/// independent_directions
/**
 * \anchor pixel_parallel_references
 * All typed PIXEL0 functions (xrif_difference_pixel0_sint8(), xrif_difference_pixel0_sint16(),
 * xrif_difference_pixel0_sint32(), xrif_difference_pixel0_sint64(), xrif_undifference_pixel0_sint8(),
 * xrif_undifference_pixel0_sint16(), xrif_undifference_pixel0_sint32(), xrif_undifference_pixel0_sint64())
 * and their PIXELL counterparts match independent references. Also tests xrif_difference_pixel0(),
 * xrif_undifference_pixel0(), xrif_difference_pixelL(), xrif_undifference_pixelL(),
 * xrif_difference(), and xrif_undifference() with 1/2/4 workers and mixed parallel flags.
 * \ingroup xrif_test_pixel_parallel
 */
START_TEST( independent_directions )
{
#ifdef __DOXY_ONLY__
    xrif_difference_pixel0();
    xrif_undifference_pixel0();
    xrif_difference_pixelL();
    xrif_undifference_pixelL();
    xrif_difference();
    xrif_undifference();
#endif
    int method = _i / 24;
    int type   = ( _i / 3 ) % 8;
    int path   = _i % 3;
    for( int threads = 1; threads <= 4; threads *= 2 )
    {
        workers( threads );
        for( size_t si = 0; si < sizeof( shapes ) / sizeof( shapes[0] ); ++si )
        {
            xrif_context h        = make_handle( &shapes[si], type, method );
            size_t bytes    = h->m_raw_size;
            size_t guard    = si % 2 ? 16 : 0; /* Alternate exact allocations and writable canary tails. */
            char  *raw      = malloc( bytes + guard );
            char  *original = malloc( bytes );
            char  *encoded  = malloc( bytes );
            ck_assert_ptr_nonnull( raw );
            ck_assert_ptr_nonnull( original );
            ck_assert_ptr_nonnull( encoded );
            memset( raw + bytes, 0x5a, guard );
            h->m_raw_buffer      = raw;
            h->m_raw_buffer_size = bytes;
            for( int pattern = 0; pattern < 3; ++pattern )
            {
                reference( original, encoded, &shapes[si], type, method, pattern );
                for( int parallel = 0; parallel < 2; ++parallel )
                {
                    h->m_omp_parallel = parallel;
                    memcpy( raw, original, bytes );
                    ck_assert_int_eq( transform( h, type, method, path, 0 ), XRIF_NOERROR );
                    equal_bytes( raw, encoded, bytes, type, method, path, si, threads, parallel, "forward" );
                    h->m_omp_parallel = !parallel;
                    ck_assert_int_eq( transform( h, type, method, path, 1 ), XRIF_NOERROR );
                    equal_bytes( raw, original, bytes, type, method, path, si, threads, !parallel, "roundtrip" );
                    /* Inverse input comes from the reference, independent of forward implementation. */
                    h->m_omp_parallel = parallel;
                    memcpy( raw, encoded, bytes );
                    ck_assert_int_eq( transform( h, type, method, path, 1 ), XRIF_NOERROR );
                    equal_bytes( raw, original, bytes, type, method, path, si, threads, parallel, "inverse" );
                    for( size_t i = 0; i < guard; ++i )
                        ck_assert_int_eq( (unsigned char)raw[bytes + i], 0x5a );
                    ck_assert_ptr_eq( h->m_raw_buffer, raw );
                    ck_assert( h->m_raw_buffer_size == bytes && !h->m_own_raw );
                }
            }
            ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
            free( encoded );
            free( original );
            free( raw );
        }
    }
}
END_TEST

/// pipeline_modes
/**
 * xrif_encode() / xrif_decode() preserve PIXEL0 bytes across serial/parallel modes and source choices.
 * \ingroup xrif_test_pixel_parallel
 */
START_TEST( pipeline_modes )
{
#ifdef __DOXY_ONLY__
    xrif_encode();
    xrif_decode();
#endif
    int type   = _i / 2;
    int on_raw = _i % 2;
    workers( 4 );
    const shape s        = { 19, 7, 2, 3 };
    xrif_context h        = make_handle( &s, type, 0 );
    h->m_compress_on_raw = on_raw;
    size_t bytes         = h->m_raw_size;
    char  *original      = malloc( bytes );
    char  *encoded       = malloc( bytes );
    ck_assert_ptr_nonnull( original );
    ck_assert_ptr_nonnull( encoded );
    reference( original, encoded, &s, type, 0, 1 );
    const int codecs[] = { XRIF_COMPRESS_NONE, XRIF_COMPRESS_LZ4 };
    for( size_t ci = 0; ci < sizeof( codecs ) / sizeof( codecs[0] ); ++ci )
    {
        ck_assert_int_eq( xrif_impl_set_compress_method( h, codecs[ci] ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_impl_allocate( h ), XRIF_NOERROR );
        char  *serial_payload = NULL;
        size_t serial_size    = 0;
        for( int encoding = 0; encoding < 2; ++encoding )
            for( int decoding = 0; decoding < 2; ++decoding )
            {
                memcpy( h->m_raw_buffer, original, bytes );
                h->m_omp_parallel = encoding;
                ck_assert_int_eq( xrif_impl_encode( h ), XRIF_NOERROR );
                char *source = on_raw ? h->m_raw_buffer : h->m_compressed_buffer;
                if( !serial_payload )
                {
                    serial_size    = h->m_compressed_size;
                    serial_payload = malloc( serial_size );
                    ck_assert_ptr_nonnull( serial_payload );
                    memcpy( serial_payload, source, serial_size );
                }
                ck_assert( h->m_compressed_size == serial_size );
                ck_assert_int_eq( memcmp( source, serial_payload, serial_size ), 0 );
                if( codecs[ci] == XRIF_COMPRESS_NONE )
                {
                    ck_assert( serial_size == bytes );
                    ck_assert_int_eq( memcmp( source, encoded, bytes ), 0 );
                }
                if( !on_raw )
                    memset( h->m_raw_buffer, 0x5a, bytes );
                h->m_omp_parallel = decoding;
                ck_assert_int_eq( xrif_impl_decode( h ), XRIF_NOERROR );
                ck_assert_int_eq( memcmp( h->m_raw_buffer, original, bytes ), 0 );
            }
        free( serial_payload );
    }
    ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
    free( encoded );
    free( original );
}
END_TEST

/// parallel_preflight
/**
 * PIXEL0 preflight rejects missing/short storage before launching any plane traversal.
 * \ingroup xrif_test_pixel_parallel
 */
START_TEST( parallel_preflight )
{
    int type = _i;
    workers( 4 );
    const shape s = { 7, 3, 2, 3 };
    for( int path = 0; path < 3; ++path )
        for( int undo = 0; undo < 2; ++undo )
        {
            xrif_context h    = make_handle( &s, type, 0 );
            h->m_omp_parallel = 1;
            size_t capacity   = h->m_raw_size - 1;
            char  *raw        = malloc( capacity );
            ck_assert_ptr_nonnull( raw );
            memset( raw, 0x5a, capacity );
            h->m_raw_buffer      = raw;
            h->m_raw_buffer_size = capacity;
            ck_assert_int_eq( transform( h, type, 0, path, undo ), XRIF_ERROR_INSUFFICIENT_SIZE );
            for( size_t i = 0; i < capacity; ++i )
                ck_assert_int_eq( (unsigned char)raw[i], 0x5a );
            ck_assert_ptr_eq( h->m_raw_buffer, raw );
            ck_assert( h->m_raw_buffer_size == capacity && !h->m_own_raw );
            h->m_raw_buffer      = NULL;
            h->m_raw_buffer_size = h->m_raw_size;
            ck_assert_int_eq( transform( h, type, 0, path, undo ), XRIF_ERROR_NOT_SETUP );
            ck_assert_int_eq( transform( NULL, type, 0, path, undo ), XRIF_ERROR_NULLPTR );
            ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
            free( raw );
        }
}
END_TEST

/// repeated_planes
/**
 * Repeated single-/multiple-plane PIXEL0 calls remain deterministic with four workers.
 * \ingroup xrif_test_pixel_parallel
 */
START_TEST( repeated_planes )
{
    workers( 4 );
    const shape s = { 4096, 1, _i ? 3 : 1, _i ? 2 : 1 };
    xrif_context h = make_handle( &s, 2, 0 );
    ck_assert_int_eq( xrif_impl_allocate_raw( h ), XRIF_NOERROR );
    size_t bytes    = h->m_raw_size;
    char  *original = malloc( bytes );
    char  *encoded  = malloc( bytes );
    ck_assert_ptr_nonnull( original );
    ck_assert_ptr_nonnull( encoded );
    reference( original, encoded, &s, 2, 0, 1 );
    h->m_omp_parallel = 1;
    for( int trial = 0; trial < 100; ++trial )
    {
        memcpy( h->m_raw_buffer, original, bytes );
        ck_assert_int_eq( xrif_impl_difference_pixel0( h ), XRIF_NOERROR );
        ck_assert_int_eq( memcmp( h->m_raw_buffer, encoded, bytes ), 0 );
        ck_assert_int_eq( xrif_impl_undifference_pixel0( h ), XRIF_NOERROR );
        ck_assert_int_eq( memcmp( h->m_raw_buffer, original, bytes ), 0 );
        memcpy( h->m_raw_buffer, encoded, bytes );
        ck_assert_int_eq( xrif_impl_undifference_pixel0( h ), XRIF_NOERROR );
        ck_assert_int_eq( memcmp( h->m_raw_buffer, original, bytes ), 0 );
    }
    ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
    free( encoded );
    free( original );
}
END_TEST

/// Run pixel-chain dependency and parallel compatibility tests.
int main( void )
{
#if defined( _OPENMP ) && !defined( XRIF_NO_OMP )
    puts( "OpenMP enabled: each test verifies its actual 1/2/4-worker teams." );
#else
    puts( "OpenMP disabled: serial fallback only; no worker coverage claimed." );
#endif
    Suite *suite = suite_create( "pixel_parallel" );
    TCase *tests = tcase_create( "references" );
    tcase_set_timeout( tests, 60 );
    tcase_add_loop_test( tests, independent_directions, 0, 48 );
    tcase_add_loop_test( tests, pipeline_modes, 0, 16 );
    tcase_add_loop_test( tests, parallel_preflight, 0, 8 );
    tcase_add_loop_test( tests, repeated_planes, 0, 2 );
    suite_add_tcase( suite, tests );
    SRunner *runner = srunner_create( suite );
    srunner_run_all( runner, CK_NORMAL );
    int failures = srunner_ntests_failed( runner );
    srunner_free( runner );
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
