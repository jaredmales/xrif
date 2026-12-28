/** \file xrif_test_fastlz_bounds.c
 * \brief FastLZ malformed-input boundaries and compatibility regressions.
 */

/* Private fixtures exercise deliberately invalid state and allocation boundaries. */
#include "../src/xrif_internal.h"
#include "../src/fastlz/fastlz.h"
#include <check.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/// \cond
/// Small literal/match streams with independent expected output and XRIF status.
typedef struct
{
    unsigned char m_bytes[8];
    size_t        m_length;
    size_t        m_output;
    xrif_error_t  m_result;
} stream_case;

static const stream_case streams[] = {
    { { 0x00, 'A' }, 2, 1, XRIF_NOERROR },
    { { 0x20, 'A' }, 2, 1, XRIF_NOERROR },
    { { 0x00, 'A', 0x20, 0x00 }, 4, 4, XRIF_NOERROR },
    { { 0x20, 'A', 0x20, 0x00 }, 4, 4, XRIF_NOERROR },
    { { 0x00, 'A', 0xe0, 0x00, 0x00 }, 5, 10, XRIF_NOERROR },
    { { 0x20, 'A', 0xe0, 0x00, 0x00 }, 5, 10, XRIF_NOERROR },
    { { 0x20, 'A', 0xe0, 0xff, 0x00, 0x00 }, 6, 265, XRIF_NOERROR },
    { { 0x00 }, 1, 4, XRIF_ERROR_LIBERR },
    { { 0x20 }, 1, 4, XRIF_ERROR_LIBERR },
    { { 0x20, 'A', 0x20 }, 3, 4, XRIF_ERROR_LIBERR },
    { { 0x20, 'A', 0xe0 }, 3, 10, XRIF_ERROR_LIBERR },
    { { 0x20, 'A', 0xe0, 0x00 }, 4, 10, XRIF_ERROR_LIBERR },
    { { 0x20, 'A', 0xe0, 0xff }, 4, 265, XRIF_ERROR_LIBERR },
    { { 0x00, 'A', 0xe0, 0x00 }, 4, 10, XRIF_ERROR_LIBERR },
    { { 0x20, 'A', 0x3f, 0xff }, 4, 4, XRIF_ERROR_LIBERR },
    { { 0x20, 'A', 0x3f, 0xff, 0x00 }, 5, 4, XRIF_ERROR_LIBERR },
    { { 0x20, 'A', 0x20, 0x01 }, 4, 4, XRIF_ERROR_LIBERR },
    { { 0x40, 'A' }, 2, 4, XRIF_ERROR_LIBERR },
    /* Level 1 historically ignores a single trailing byte; XRIF rejects the short output. */
    { { 0x00, 'A', 0x20 }, 3, 4, XRIF_ERROR_INVALID_SIZE },
};

/// Verify a stream through one XRIF entry point with truthful, independently sized storage.
static void check_xrif( const stream_case *s, int on_raw, int path, int fault )
{
    xrif_context h;
    ck_assert_int_eq( xrif_impl_new( &h ), XRIF_NOERROR );
    h->m_compress_on_raw  = on_raw;
    h->m_calc_performance = 0;
    ck_assert_int_eq( xrif_impl_set_size( h, (uint32_t)s->m_output, 1, 1, 1, XRIF_TYPECODE_UINT8 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, XRIF_COMPRESS_FASTLZ ),
                      XRIF_NOERROR );
    /* Full decode needs raw destination space; direct decompression only needs source space. */
    size_t capacity  = on_raw && path == 2 && s->m_output > s->m_length ? s->m_output : s->m_length;
    char  *source    = malloc( capacity );
    char  *raw       = on_raw ? source : malloc( s->m_output );
    char  *reordered = malloc( s->m_output );
    ck_assert_ptr_nonnull( source );
    ck_assert_ptr_nonnull( raw );
    ck_assert_ptr_nonnull( reordered );
    memset( raw, 0x5a, on_raw ? capacity : s->m_output );
    memset( source, 0x5a, capacity );
    memcpy( source, s->m_bytes, s->m_length );
    memset( reordered, 0x5a, s->m_output );
    h->m_raw_buffer             = raw;
    h->m_raw_buffer_size        = on_raw ? capacity : s->m_output;
    h->m_reordered_buffer       = reordered;
    h->m_reordered_buffer_size  = s->m_output;
    h->m_compressed_buffer      = on_raw ? NULL : source;
    h->m_compressed_buffer_size = on_raw ? 0 : capacity;
    h->m_compressed_size        = s->m_length;
    xrif_error_t expected       = s->m_result;
    if( fault == 1 )
    {
        h->m_compressed_size = capacity + 1;
        expected             = XRIF_ERROR_INSUFFICIENT_SIZE;
    }
    if( fault == 2 )
    {
        h->m_compressed_size = 0;
        expected             = XRIF_ERROR_INVALID_SIZE;
    }
    if( fault == 3 )
    {
        h->m_compressed_size = (size_t)INT_MAX + 1;
        expected             = XRIF_ERROR_INVALID_SIZE;
    }
    if( fault == 4 )
    {
        --h->m_reordered_buffer_size;
        expected = XRIF_ERROR_INSUFFICIENT_SIZE;
    }
    size_t       declared           = h->m_compressed_size;
    size_t       reordered_capacity = h->m_reordered_buffer_size;
    xrif_error_t result             = path == 0   ? xrif_impl_decompress_fastlz( h )
                                      : path == 1 ? xrif_impl_decompress( h )
                                                  : xrif_impl_decode( h );
    ck_assert_int_eq( result, expected );
    ck_assert_ptr_eq( h->m_raw_buffer, raw );
    ck_assert_ptr_eq( h->m_reordered_buffer, reordered );
    ck_assert_ptr_eq( h->m_compressed_buffer, on_raw ? NULL : source );
    ck_assert( h->m_raw_buffer_size == ( on_raw ? capacity : s->m_output ) );
    ck_assert( h->m_compressed_buffer_size == ( on_raw ? 0 : capacity ) );
    ck_assert( h->m_reordered_buffer_size == reordered_capacity );
    ck_assert( h->m_compressed_size == declared );
    ck_assert( !h->m_own_raw && !h->m_own_reordered && !h->m_own_compressed );
    if( result == XRIF_NOERROR )
        for( size_t i = 0; i < s->m_output; ++i )
            ck_assert_int_eq( ( path == 2 ? raw : reordered )[i], 'A' );
    if( fault || path != 2 || result != XRIF_NOERROR )
        ck_assert_int_eq( memcmp( source, s->m_bytes, s->m_length ), 0 );
    if( fault )
        for( size_t i = 0; i < s->m_output; ++i )
            ck_assert_int_eq( (unsigned char)reordered[i], 0x5a );
    ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
    free( reordered );
    if( !on_raw )
        free( raw );
    free( source );
}
/// \endcond

/// empty_and_short
/**
 * \c fastlz_decompress rejects short input and unusable output before forming pointers.
 * \ingroup xrif_test_fastlz_bounds
 */
START_TEST( empty_and_short )
{
    unsigned char output[4] = { 0 };
    ck_assert_int_eq( fastlz_decompress( NULL, 0, output, 4 ), 0 );
    ck_assert_int_eq( fastlz_decompress( NULL, -1, output, 4 ), 0 );
    unsigned char *input = malloc( 1 );
    ck_assert_ptr_nonnull( input );
    for( int level = 0; level < 2; ++level )
    {
        input[0] = (unsigned char)( level << 5 );
        ck_assert_int_eq( fastlz_decompress( input, 1, output, 4 ), 0 );
    }
    free( input );
    const unsigned char valid[] = { 0x00, 'A' };
    ck_assert_int_eq( fastlz_decompress( valid, 2, NULL, 0 ), 0 );
    ck_assert_int_eq( fastlz_decompress( valid, 2, NULL, -1 ), 0 );
}
END_TEST

/// backend_streams
/**
 * Exact allocations expose \c fastlz_decompress overreads; complete terminal matches stay valid.
 * \ingroup xrif_test_fastlz_bounds
 */
START_TEST( backend_streams )
{
    const stream_case *s      = &streams[_i];
    unsigned char     *input  = malloc( s->m_length );
    unsigned char     *output = malloc( s->m_output );
    ck_assert_ptr_nonnull( input );
    ck_assert_ptr_nonnull( output );
    memcpy( input, s->m_bytes, s->m_length );
    memset( output, 0x5a, s->m_output );
    int result = fastlz_decompress( input, (int)s->m_length, output, (int)s->m_output );
    ck_assert_int_eq( result,
                      s->m_result == XRIF_NOERROR              ? (int)s->m_output
                      : s->m_result == XRIF_ERROR_INVALID_SIZE ? 1
                                                               : 0 );
    if( s->m_result == XRIF_NOERROR )
        for( size_t i = 0; i < s->m_output; ++i )
            ck_assert_int_eq( output[i], 'A' );
    ck_assert_int_eq( memcmp( input, s->m_bytes, s->m_length ), 0 );
    free( output );
    free( input );
}
END_TEST

/// xrif_streams
/**
 * xrif_decompress_fastlz(), xrif_decompress(), and xrif_decode() preserve bounded errors in both modes.
 * \ingroup xrif_test_fastlz_bounds
 */
START_TEST( xrif_streams )
{
#ifdef __DOXY_ONLY__
    xrif_decompress_fastlz();
    xrif_decompress();
    xrif_decode();
#endif
    for( int on_raw = 0; on_raw <= 1; ++on_raw )
        for( int path = 0; path < 3; ++path )
            check_xrif( &streams[_i], on_raw, path, 0 );
}
END_TEST

/// xrif_preflight
/**
 * xrif_decompress_fastlz() rejects invalid lengths and short destinations before backend access.
 * \ingroup xrif_test_fastlz_bounds
 */
START_TEST( xrif_preflight )
{
#ifdef __DOXY_ONLY__
    xrif_decompress_fastlz();
#endif
    for( int on_raw = 0; on_raw <= 1; ++on_raw )
        for( int path = 0; path < 3; ++path )
            check_xrif( &streams[3], on_raw, path, _i );
}
END_TEST

/// far_match
/**
 * \c fastlz_decompress bounds far-distance tokens at every truncated input prefix.
 * \ingroup xrif_test_fastlz_bounds
 */
START_TEST( far_match )
{
    /* 8192 literal A bytes, a three-byte far match at distance 8192, then one literal. */
    unsigned char encoded[8454];
    size_t        length = 0;
    for( size_t block = 0; block < 256; ++block )
    {
        encoded[length++] = block == 0 ? 0x3f : 0x1f;
        memset( encoded + length, 'A', 32 );
        length += 32;
    }
    const unsigned char tail[] = { 0x3f, 0xff, 0x00, 0x00, 0x00, 'A' };
    memcpy( encoded + length, tail, sizeof( tail ) );
    length += sizeof( tail );
    ck_assert( length == sizeof( encoded ) );
    for( size_t end = 1; end <= length; ++end )
    {
        unsigned char *input  = malloc( end );
        unsigned char *output = malloc( 8196 );
        ck_assert_ptr_nonnull( input );
        ck_assert_ptr_nonnull( output );
        memcpy( input, encoded, end );
        int result = fastlz_decompress( input, (int)end, output, 8196 );
        /* Some prefixes are complete shorter streams; no universal truncation-error claim. */
        ck_assert( result >= 0 && result <= 8196 );
        if( end == length )
            ck_assert_int_eq( result, 8196 );
        for( int i = 0; i < result; ++i )
            ck_assert_int_eq( output[i], 'A' );
        free( output );
        free( input );
    }
}
END_TEST

/// roundtrips
/**
 * Both FastLZ levels round-trip tiny, literal-heavy, and match-heavy data through xrif_encode() / xrif_decode().
 * \ingroup xrif_test_fastlz_bounds
 */
START_TEST( roundtrips )
{
#ifdef __DOXY_ONLY__
    xrif_encode();
    xrif_decode();
#endif
    const size_t sizes[] = { 1, 2, 15, 16, 32, 259, 4096, 9000, 70000 };
    int          level   = _i / 2 + 1;
    int          on_raw  = _i % 2;
    for( size_t si = 0; si < sizeof( sizes ) / sizeof( sizes[0] ); ++si )
        for( int pattern = 0; pattern < 3; ++pattern )
        {
            xrif_context h;
            size_t bytes = sizes[si];
            ck_assert_int_eq( xrif_impl_new( &h ), XRIF_NOERROR );
            h->m_compress_on_raw = on_raw;
            ck_assert_int_eq( xrif_impl_set_size( h, (uint32_t)bytes, 1, 1, 1, XRIF_TYPECODE_UINT8 ), XRIF_NOERROR );
            ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, XRIF_COMPRESS_FASTLZ ),
                              XRIF_NOERROR );
            ck_assert_int_eq( xrif_impl_set_fastlz_level( h, level ), XRIF_NOERROR );
            ck_assert_int_eq( xrif_impl_allocate( h ), XRIF_NOERROR );
            char *original = malloc( bytes );
            ck_assert_ptr_nonnull( original );
            uint32_t state = 1234567;
            for( size_t i = 0; i < bytes; ++i )
            {
                state ^= state << 13;
                state ^= state >> 17;
                state ^= state << 5;
                original[i] = (char)( pattern == 0 ? 'A' : pattern == 1 ? i % 251 : state & 255 );
            }
            memcpy( h->m_raw_buffer, original, bytes );
            ck_assert_int_eq( xrif_impl_encode( h ), XRIF_NOERROR );
            if( bytes < 16 )
            {
                char *source = on_raw ? h->m_raw_buffer : h->m_compressed_buffer;
                ck_assert( h->m_compressed_size == bytes + 1 );
                ck_assert_int_eq( (unsigned char)source[0], (int)( bytes - 1 ) + ( level == 2 ? 32 : 0 ) );
                ck_assert_int_eq( memcmp( source + 1, original, bytes ), 0 );
            }
            ck_assert_int_eq( xrif_impl_decode( h ), XRIF_NOERROR );
            ck_assert_int_eq( memcmp( h->m_raw_buffer, original, bytes ), 0 );
            ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
            free( original );
        }
}
END_TEST

/// unaligned_literals
/** Verify byte-aligned buffers, a short literal run before a match and the final partial run.
 * \ingroup xrif_test_fastlz_bounds
 */
START_TEST( unaligned_literals )
{
    for( int n = 16; n <= 128; ++n )
    {
        unsigned char *source  = malloc( n + 1 );
        unsigned char *payload = malloc( 2 * n + 67 );
        unsigned char *decoded = malloc( n + 3 );
        ck_assert_ptr_nonnull( source );
        ck_assert_ptr_nonnull( payload );
        ck_assert_ptr_nonnull( decoded );
        for( int i = 0; i < n; ++i )
            source[i + 1] = (unsigned char)( i % 23 );
        int bytes = fastlz_compress_level( _i, source + 1, n, payload + 1 );
        ck_assert_int_gt( bytes, 0 );
        ck_assert_int_eq( fastlz_decompress( payload + 1, bytes, decoded + 3, n ), n );
        ck_assert_int_eq( memcmp( source + 1, decoded + 3, n ), 0 );
        free( decoded );
        free( payload );
        free( source );
    }
}
END_TEST

/// Run decoder and compressor boundary checks.
int main( void )
{
    Suite *suite  = suite_create( "fastlz_bounds" );
    TCase *bounds = tcase_create( "bounds" );
    tcase_set_timeout( bounds, 30 );
    int count = sizeof( streams ) / sizeof( streams[0] );
    tcase_add_test( bounds, empty_and_short );
    tcase_add_loop_test( bounds, backend_streams, 0, count );
    tcase_add_loop_test( bounds, xrif_streams, 0, count );
    tcase_add_loop_test( bounds, xrif_preflight, 1, 5 );
    tcase_add_test( bounds, far_match );
    suite_add_tcase( suite, bounds );
    TCase *compatibility = tcase_create( "roundtrips" );
    tcase_add_loop_test( compatibility, roundtrips, 0, 4 );
    tcase_add_loop_test( compatibility, unaligned_literals, 1, 3 );
    suite_add_tcase( suite, compatibility );
    SRunner *runner = srunner_create( suite );
    srunner_run_all( runner, CK_NORMAL );
    int failures = srunner_ntests_failed( runner );
    srunner_free( runner );
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
