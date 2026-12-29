/** \file xrif_test_decoder_bounds.c
 * \brief Decoder source selection, capacity, header length, and truncation regressions.
 */

/* Private fixtures exercise deliberately invalid state and allocation boundaries. */
#include "../src/xrif_internal.h"
#include <check.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/// \cond
/// Production adapters, ordered identically to their method identifiers below.
static xrif_error_t ( *const decoders[] )( xrif_context ) = { xrif_impl_decompress_none,
                                                              xrif_impl_decompress_lz4,
                                                              xrif_impl_decompress_lz4hc,
                                                              xrif_impl_decompress_fastlz,
                                                              xrif_impl_decompress_zstd,
                                                              xrif_impl_decompress_zlib };
static const int methods[]                          = { XRIF_COMPRESS_NONE,
                                                        XRIF_COMPRESS_LZ4,
                                                        XRIF_COMPRESS_LZ4HC,
                                                        XRIF_COMPRESS_FASTLZ,
                                                        XRIF_COMPRESS_ZSTD,
                                                        XRIF_COMPRESS_ZLIB };

/// A valid encoded image with a padded reordered extent (8 raw bytes, 12 reordered bytes).
typedef struct
{
    xrif_context m_encoder;
    char   m_image[8];
} fixture;

/// Keep FastLZ input below 16 bytes to use its literal encoder, avoiding unrelated word-alignment UB.
static fixture make_fixture( int codec )
{
    fixture       f;
    const int16_t pixels[] = { 1, 2, 3, 4 };
    memcpy( f.m_image, pixels, sizeof( pixels ) );
    ck_assert_int_eq( xrif_impl_new( &f.m_encoder ), XRIF_NOERROR );
    xrif_context h        = f.m_encoder;
    h->m_compress_on_raw  = 0;
    h->m_calc_performance = 0;
    ck_assert_int_eq( xrif_impl_set_size( h, 2, 1, 1, 2, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_NONE, XRIF_REORDER_BYTEPACK_RENIBBLE, methods[codec] ),
                      XRIF_NOERROR );
    ck_assert( xrif_impl_min_reordered_size( h ) == 12 );
    ck_assert_int_eq( xrif_impl_allocate( h ), XRIF_NOERROR );
    memcpy( h->m_raw_buffer, f.m_image, sizeof( f.m_image ) );
    ck_assert_int_eq( xrif_impl_encode( h ), XRIF_NOERROR );
    ck_assert( h->m_compressed_size >= sizeof( f.m_image ) + 1 );
    return f;
}

/// Configure a decoder, including live inflate/Zstandard contexts, without allocating image buffers.
static xrif_context make_decoder( int codec, int on_raw )
{
    xrif_context h;
    ck_assert_int_eq( xrif_impl_new( &h ), XRIF_NOERROR );
    h->m_compress_on_raw  = on_raw;
    h->m_calc_performance = 0;
    ck_assert_int_eq( xrif_impl_set_size( h, 2, 1, 1, 2, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_NONE, XRIF_REORDER_BYTEPACK_RENIBBLE, methods[codec] ),
                      XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_set_compress_direction( h, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
    return h;
}

/// Invoke a direct adapter, the dispatcher, or the complete pipeline.
static xrif_error_t decode( xrif_context h, int codec, int path )
{
    return path == 0 ? decoders[codec]( h ) : path == 1 ? xrif_impl_decompress( h ) : xrif_impl_decode( h );
}

/// Allocate truthful capacity, retaining a non-null one-byte allocation for zero-capacity checks.
static char *storage( size_t capacity )
{
    char *buffer = malloc( capacity ? capacity : 1 );
    ck_assert_ptr_nonnull( buffer );
    memset( buffer, 0x5a, capacity ? capacity : 1 );
    return buffer;
}

/// Check a sentinel region, including extra destination capacity beyond the expected output.
static void sentinel( const char *buffer, size_t begin, size_t end )
{
    for( size_t i = begin; i < end; ++i )
        ck_assert_int_eq( (unsigned char)buffer[i], 0x5a );
}

enum fault
{
    EXACT,
    EXTRA,
    SOURCE_SHORT,
    SOURCE_ZERO_CAP,
    ZERO_LENGTH,
    NO_SOURCE,
    DEST_SHORT,
    DEST_ZERO_CAP,
    NO_DEST,
    UNUSED_SHORT,
    RAW_SHORT,
    NO_RAW,
    LENGTH_OVER_CAP
};

/// Exercise independent source/destination faults; -1 expected means a bounded parse/size error.
static void exercise( const fixture *f,
                      xrif_context   h,
                      int            codec,
                      int            path,
                      enum fault     fault,
                      size_t         declared,
                      size_t         available,
                      xrif_error_t   expected )
{
    size_t output               = xrif_impl_min_reordered_size( h );
    size_t raw_size             = h->m_raw_size;
    int    on_raw               = h->m_compress_on_raw;
    size_t source_capacity      = available;
    size_t destination_capacity = output;
    if( fault == EXTRA )
    {
        source_capacity += 7;
        destination_capacity += 7;
    }
    if( fault == SOURCE_SHORT )
        --source_capacity;
    if( fault == SOURCE_ZERO_CAP )
        source_capacity = 0;
    if( fault == ZERO_LENGTH )
        declared = 0;
    if( fault == LENGTH_OVER_CAP )
        declared = source_capacity + 1;
    if( fault == DEST_SHORT )
        --destination_capacity;
    if( fault == DEST_ZERO_CAP )
        destination_capacity = 0;
    char  *source = storage( source_capacity );
    size_t copied = source_capacity < available ? source_capacity : available;
    memcpy( source, f->m_encoder->m_compressed_buffer, copied );
    char *reordered             = storage( destination_capacity );
    char *raw                   = on_raw ? source : path == 2 ? storage( raw_size ) : NULL;
    char  unused                = 0x5a;
    h->m_raw_buffer             = raw;
    h->m_raw_buffer_size        = on_raw ? source_capacity : raw ? raw_size : 0;
    h->m_compressed_buffer      = on_raw ? NULL : source;
    h->m_compressed_buffer_size = on_raw ? 0 : source_capacity;
    h->m_reordered_buffer       = reordered;
    h->m_reordered_buffer_size  = destination_capacity;
    h->m_compressed_size        = declared;
    if( fault == NO_SOURCE )
    {
        if( on_raw )
            h->m_raw_buffer = NULL;
        else
            h->m_compressed_buffer = NULL;
    }
    if( fault == NO_DEST )
        h->m_reordered_buffer = NULL;
    if( fault == UNUSED_SHORT )
    {
        if( on_raw )
        {
            h->m_compressed_buffer      = &unused;
            h->m_compressed_buffer_size = 1;
        }
        else
        {
            h->m_raw_buffer      = &unused;
            h->m_raw_buffer_size = 1;
        }
    }
    if( fault == RAW_SHORT )
        h->m_raw_buffer_size = raw_size - 1;
    if( fault == NO_RAW )
        h->m_raw_buffer = NULL;
    xrif_handle  saved  = *h;
    xrif_error_t result = decode( h, codec, path );
    if( expected == -1 )
        ck_assert_msg( result == XRIF_ERROR_LIBERR || result == XRIF_ERROR_INVALID_SIZE,
                       "codec=%d path=%d on_raw=%d length=%zu result=%d",
                       codec,
                       path,
                       on_raw,
                       declared,
                       result );
    else
        ck_assert_msg( result == expected,
                       "codec=%d path=%d on_raw=%d fault=%d: result=%d expected=%d",
                       codec,
                       path,
                       on_raw,
                       fault,
                       result,
                       expected );
    ck_assert_ptr_eq( h->m_raw_buffer, saved.m_raw_buffer );
    ck_assert_ptr_eq( h->m_reordered_buffer, saved.m_reordered_buffer );
    ck_assert_ptr_eq( h->m_compressed_buffer, saved.m_compressed_buffer );
    ck_assert( h->m_raw_buffer_size == saved.m_raw_buffer_size );
    ck_assert( h->m_reordered_buffer_size == saved.m_reordered_buffer_size );
    ck_assert( h->m_compressed_buffer_size == saved.m_compressed_buffer_size );
    ck_assert( h->m_compressed_size == declared );
    ck_assert( !h->m_own_raw && !h->m_own_reordered && !h->m_own_compressed );
    ck_assert_int_eq( unused, 0x5a );
    if( result == XRIF_NOERROR )
    {
        ck_assert_int_eq( memcmp( reordered, f->m_encoder->m_reordered_buffer, output ), 0 );
        if( path == 2 )
            ck_assert_int_eq( memcmp( raw, f->m_image, raw_size ), 0 );
    }
    else if( expected != -1 )
        sentinel( reordered, 0, destination_capacity ? destination_capacity : 1 );
    if( destination_capacity > output )
        sentinel( reordered, output, destination_capacity );
    if( result != XRIF_NOERROR || path != 2 || !on_raw )
        ck_assert_int_eq( memcmp( source, f->m_encoder->m_compressed_buffer, copied ), 0 );
    else
        ck_assert_int_eq( memcmp( source + raw_size, f->m_encoder->m_compressed_buffer + raw_size, copied - raw_size ),
                          0 );
    if( source_capacity > copied )
        sentinel( source, copied, source_capacity );
    if( raw && !on_raw && result != XRIF_NOERROR )
        sentinel( raw, 0, raw_size );
    ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
    free( reordered );
    if( !on_raw )
        free( raw );
    free( source );
}
/// \endcond

/// storage_matrix
/**
 * xrif_decompress_none(), xrif_decompress_lz4(), xrif_decompress_lz4hc(),
 * xrif_decompress_fastlz(), xrif_decompress_zstd(), and xrif_decompress_zlib() check
 * independent source/destination capacities through direct calls, xrif_decompress(), and xrif_decode().
 * \ingroup xrif_test_decoder_bounds
 */
START_TEST( storage_matrix )
{
#ifdef __DOXY_ONLY__
    xrif_decompress_none();
    xrif_decompress_lz4();
    xrif_decompress_lz4hc();
    xrif_decompress_fastlz();
    xrif_decompress_zstd();
    xrif_decompress_zlib();
    xrif_decompress();
    xrif_decode();
#endif
    int     codec  = _i / 6;
    int     on_raw = ( _i / 3 ) % 2;
    int     path   = _i % 3;
    fixture f      = make_fixture( codec );
    for( int fault = EXACT; fault <= LENGTH_OVER_CAP; ++fault )
    {
        if( fault == UNUSED_SHORT && !on_raw && path == 2 )
            continue;
        if( ( fault == RAW_SHORT || fault == NO_RAW ) && ( on_raw || path != 2 ) )
            continue;
        xrif_error_t expected = XRIF_ERROR_INSUFFICIENT_SIZE;
        if( fault == EXACT || fault == EXTRA || fault == UNUSED_SHORT )
            expected = XRIF_NOERROR;
        if( fault == ZERO_LENGTH )
            expected = XRIF_ERROR_INVALID_SIZE;
        if( fault == NO_SOURCE || fault == NO_DEST || fault == NO_RAW )
            expected = XRIF_ERROR_NOT_SETUP;
        exercise( &f,
                  make_decoder( codec, on_raw ),
                  codec,
                  path,
                  fault,
                  f.m_encoder->m_compressed_size,
                  f.m_encoder->m_compressed_size,
                  expected );
    }
    ck_assert_int_eq( xrif_impl_delete( f.m_encoder ), XRIF_NOERROR );
}
END_TEST

/// codec_limits
/**
 * Codec signed-length limits reject before narrowing; representable limits still require real capacity.
 * \ingroup xrif_test_decoder_bounds
 */
START_TEST( codec_limits )
{
    int     codec = _i + 1; /* LZ4, LZ4HC, FastLZ, Zstandard. */
    size_t  limit = codec == 4 ? (size_t)PTRDIFF_MAX : (size_t)INT_MAX;
    fixture f     = make_fixture( codec );
    for( int on_raw = 0; on_raw < 2; ++on_raw )
        for( int path = 0; path < 3; ++path )
            for( int above = 0; above < 2; ++above )
            {
                if( above && limit == SIZE_MAX )
                    continue;
                exercise( &f,
                          make_decoder( codec, on_raw ),
                          codec,
                          path,
                          EXACT,
                          limit + above,
                          f.m_encoder->m_compressed_size,
                          above ? XRIF_ERROR_INVALID_SIZE : XRIF_ERROR_INSUFFICIENT_SIZE );
            }
    ck_assert_int_eq( xrif_impl_delete( f.m_encoder ), XRIF_NOERROR );
}
END_TEST

/// truncated_streams
/**
 * Selected valid-stream truncations fail safely, including exact source allocations for direct adapters.
 * \ingroup xrif_test_decoder_bounds
 */
START_TEST( truncated_streams )
{
    int          codec  = _i;
    fixture      f      = make_fixture( codec );
    size_t       length = f.m_encoder->m_compressed_size;
    const size_t ends[] = { 1, length / 2, length - 1 };
    for( int on_raw = 0; on_raw < 2; ++on_raw )
        for( int path = 0; path < 3; ++path )
            for( size_t i = 0; i < sizeof( ends ) / sizeof( ends[0] ); ++i )
            {
                /* Full on-raw decode also needs raw output space. Leave extra input inaccessible
                   to the decoder by declaring only the truncated length. */
                size_t capacity = on_raw && path == 2 && ends[i] < 8 ? 8 : ends[i];
                exercise( &f, make_decoder( codec, on_raw ), codec, path, EXACT, ends[i], capacity, -1 );
            }
    ck_assert_int_eq( xrif_impl_delete( f.m_encoder ), XRIF_NOERROR );
}
END_TEST

/// original_lz4
/**
 * xrif_decode() rejects the original F04 LZ4 source overclaim before entering the backend.
 * \ingroup xrif_test_decoder_bounds
 */
START_TEST( original_lz4 )
{
#ifdef __DOXY_ONLY__
    xrif_decode();
#endif
    xrif_context h;
    ck_assert_int_eq( xrif_impl_new( &h ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_set_size( h, 4, 1, 1, 1, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_NONE, XRIF_REORDER_BYTEPACK, XRIF_COMPRESS_LZ4 ),
                      XRIF_NOERROR );
    char *source      = malloc( 24 );
    char *destination = storage( 8 );
    ck_assert_ptr_nonnull( source );
    memset( source, 0xff, 24 );
    h->m_raw_buffer            = source;
    h->m_raw_buffer_size       = 24;
    h->m_reordered_buffer      = destination;
    h->m_reordered_buffer_size = 8;
    h->m_compressed_size       = 1000;
    ck_assert_int_eq( xrif_impl_decode( h ), XRIF_ERROR_INSUFFICIENT_SIZE );
    sentinel( destination, 0, 8 );
    for( size_t i = 0; i < 24; ++i )
        ck_assert_int_eq( (unsigned char)source[i], 0xff );
    ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
    free( source );
    free( destination );
}
END_TEST

/// header_lengths
/**
 * xrif_read_header_sized() validates metadata, not the availability of the advertised payload.
 * \ingroup xrif_test_decoder_bounds
 */
START_TEST( header_lengths )
{
#ifdef __DOXY_ONLY__
    xrif_read_header_sized();
#endif
    int     codec = _i;
    fixture f     = make_fixture( codec );
    for( int version = 0; version < 2; ++version )
        for( int wide = 0; wide < 2; ++wide )
        {
            if( wide && ( version == 0 || SIZE_MAX <= UINT32_MAX ) )
                continue;
            uint64_t declared                 = wide ? (uint64_t)UINT32_MAX + 1 : 1000;
            char     header[XRIF_HEADER_SIZE] = { 0 };
            if( version == 1 )
            {
                size_t saved                   = f.m_encoder->m_compressed_size;
                f.m_encoder->m_compressed_size = (size_t)declared;
                ck_assert_int_eq( xrif_impl_write_header( header, f.m_encoder ), XRIF_NOERROR );
                f.m_encoder->m_compressed_size = saved;
            }
            else
            {
                memcpy( header, "xrif", 4 );
                const uint32_t fields[] = { 0, XRIF_HEADER_SIZE_V0, 2, 1, 1, 2 };
                const int16_t  codes[]  = { XRIF_TYPECODE_INT16,
                                            XRIF_DIFFERENCE_NONE,
                                            XRIF_REORDER_BYTEPACK_RENIBBLE,
                                            (int16_t)methods[codec] };
                uint32_t       length   = (uint32_t)declared;
                memcpy( header + 4, fields, sizeof( fields ) );
                memcpy( header + 28, codes, sizeof( codes ) );
                memcpy( header + 36, &length, sizeof( length ) );
                /* Codec options have the same bytes, at different offsets, in these test headers. */
                char current[XRIF_HEADER_SIZE];
                ck_assert_int_eq( xrif_impl_write_header( current, f.m_encoder ), XRIF_NOERROR );
                /* Use native-endian fields for legacy options, including on big-endian hosts. */
                int16_t option = codec == 1   ? f.m_encoder->m_lz4_acceleration
                                 : codec == 2 ? f.m_encoder->m_lz4hc_level
                                              : f.m_encoder->m_fastlz_level;
                if( codec >= 1 && codec <= 3 )
                    memcpy( header + 40, &option, 2 );
                if( codec == 4 )
                {
                    int32_t level = f.m_encoder->m_zstd_level;
                    memcpy( header + 40, &level, 4 );
                }
                if( codec == 5 )
                    memcpy( header + 40, current + 48, 2 );
            }
            for( int on_raw = 0; on_raw < 2; ++on_raw )
                for( int path = 0; path < 3; ++path )
                {
                    xrif_context h;
                    ck_assert_int_eq( xrif_impl_new( &h ), XRIF_NOERROR );
                    h->m_compress_on_raw  = on_raw;
                    h->m_calc_performance = 0;
                    uint32_t header_size  = 0;
                    ck_assert_int_eq( xrif_impl_read_header_sized( h, &header_size, header, sizeof( header ) ),
                                      XRIF_NOERROR );
                    ck_assert( header_size == ( version ? XRIF_HEADER_SIZE : XRIF_HEADER_SIZE_V0 ) );
                    ck_assert( h->m_compressed_size == declared );
                    ck_assert_int_eq( xrif_impl_set_compress_direction( h, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
                    xrif_error_t expected =
                        wide && ( ( codec >= 1 && codec <= 3 ) || ( codec == 4 && declared > PTRDIFF_MAX ) )
                            ? XRIF_ERROR_INVALID_SIZE
                            : XRIF_ERROR_INSUFFICIENT_SIZE;
                    exercise(
                        &f, h, codec, path, EXACT, h->m_compressed_size, f.m_encoder->m_compressed_size, expected );
                }
        }
    ck_assert_int_eq( xrif_impl_delete( f.m_encoder ), XRIF_NOERROR );
}
END_TEST

/// decoder_bounds_none_shortcut
/**
 * The all-NONE xrif_decode() shortcut checks raw/source bounds without requiring reordered storage.
 * \ingroup xrif_test_decoder_bounds
 */
START_TEST( decoder_bounds_none_shortcut )
{
#ifdef __DOXY_ONLY__
    xrif_decode();
#endif
    int on_raw = _i;
    for( int fault = 0; fault < 7; ++fault )
    {
        xrif_context h;
        ck_assert_int_eq( xrif_impl_new( &h ), XRIF_NOERROR );
        h->m_compress_on_raw  = on_raw;
        h->m_calc_performance = 0;
        ck_assert_int_eq( xrif_impl_set_size( h, 8, 1, 1, 1, XRIF_TYPECODE_UINT8 ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, XRIF_COMPRESS_NONE ),
                          XRIF_NOERROR );
        char *raw    = storage( 8 );
        char *source = on_raw ? raw : storage( 8 );
        memset( source, 'A', 8 );
        h->m_raw_buffer             = raw;
        h->m_raw_buffer_size        = 8;
        h->m_compressed_buffer      = on_raw ? NULL : source;
        h->m_compressed_buffer_size = on_raw ? 0 : 8;
        h->m_compressed_size        = 8;
        xrif_error_t expected       = XRIF_NOERROR;
        if( fault >= 1 && fault <= 3 )
        {
            h->m_compressed_size = fault == 1 ? 0 : fault == 2 ? 7 : 9;
            expected             = XRIF_ERROR_INVALID_SIZE;
        }
        if( fault == 4 )
        {
            --h->m_raw_buffer_size;
            expected = XRIF_ERROR_INSUFFICIENT_SIZE;
        }
        if( fault == 5 )
        {
            if( on_raw )
                h->m_raw_buffer = NULL;
            else
                h->m_compressed_buffer = NULL;
            expected = XRIF_ERROR_NOT_SETUP;
        }
        if( fault == 6 )
        {
            if( on_raw )
                h->m_raw_buffer_size = 0;
            else
                h->m_compressed_buffer_size = 0;
            expected = XRIF_ERROR_INSUFFICIENT_SIZE;
        }
        ck_assert_int_eq( xrif_impl_decode( h ), expected );
        for( size_t i = 0; i < 8; ++i )
        {
            ck_assert_int_eq( source[i], 'A' );
            ck_assert_int_eq( (unsigned char)raw[i], expected == XRIF_NOERROR || on_raw ? 'A' : 0x5a );
        }
        ck_assert_ptr_null( h->m_reordered_buffer );
        ck_assert( !h->m_own_raw && !h->m_own_compressed );
        ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
        if( !on_raw )
            free( source );
        free( raw );
    }
}
END_TEST

#if XRIF_HAVE_ZLIB
/// zlib_trailers
/**
 * xrif_decompress_zlib() consumes complete trailers across input/output windows and rejects truncation.
 * \ingroup xrif_test_decoder_bounds
 */
START_TEST( zlib_trailers )
{
#ifdef __DOXY_ONLY__
    xrif_decompress_zlib();
#endif
    int    on_raw = _i;
    xrif_context encoder;
    ck_assert_int_eq( xrif_impl_new( &encoder ), XRIF_NOERROR );
    encoder->m_compress_on_raw = 0;
    ck_assert_int_eq( xrif_impl_set_size( encoder, 256, 1, 1, 1, XRIF_TYPECODE_UINT8 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_configure( encoder, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, XRIF_COMPRESS_ZLIB ),
                      XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_allocate( encoder ), XRIF_NOERROR );
    for( size_t i = 0; i < 256; ++i )
        encoder->m_raw_buffer[i] = (char)i;
    ck_assert_int_eq( xrif_impl_encode( encoder ), XRIF_NOERROR );
    size_t length = encoder->m_compressed_size;
    ck_assert( length > 256 ); /* Both input and output cross many 17-byte windows in the companion target. */
    const size_t cuts[] = { 0, 1, 2, 3, 4, 5, length - 17, length - 18 };
    for( int path = 0; path < 3; ++path )
        for( size_t ci = 0; ci < sizeof( cuts ) / sizeof( cuts[0] ); ++ci )
        {
            size_t end = length - cuts[ci];
            xrif_context h;
            ck_assert_int_eq( xrif_impl_new( &h ), XRIF_NOERROR );
            h->m_compress_on_raw  = on_raw;
            h->m_calc_performance = 0;
            ck_assert_int_eq( xrif_impl_set_size( h, 256, 1, 1, 1, XRIF_TYPECODE_UINT8 ), XRIF_NOERROR );
            ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, XRIF_COMPRESS_ZLIB ),
                              XRIF_NOERROR );
            ck_assert_int_eq( xrif_impl_set_compress_direction( h, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
            size_t capacity = on_raw && path == 2 && end < 256 ? 256 : end;
            char  *source   = storage( capacity );
            memcpy( source, encoder->m_compressed_buffer, end );
            char *raw                   = on_raw ? source : storage( 256 );
            char *output                = storage( 256 );
            h->m_raw_buffer             = raw;
            h->m_raw_buffer_size        = on_raw ? capacity : 256;
            h->m_compressed_buffer      = on_raw ? NULL : source;
            h->m_compressed_buffer_size = on_raw ? 0 : capacity;
            h->m_reordered_buffer       = output;
            h->m_reordered_buffer_size  = 256;
            h->m_compressed_size        = end;
            xrif_error_t result         = decode( h, 5, path );
            ck_assert_int_eq( result, cuts[ci] ? XRIF_ERROR_LIBERR : XRIF_NOERROR );
            if( !cuts[ci] )
                ck_assert_int_eq( memcmp( path == 2 ? raw : output, encoder->m_raw_buffer, 256 ), 0 );
            ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
            free( output );
            if( !on_raw )
                free( raw );
            free( source );
        }
    ck_assert_int_eq( xrif_impl_delete( encoder ), XRIF_NOERROR );
}
END_TEST

#endif

/// Run production-library decoder boundary regressions.
int main( void )
{
    Suite *suite = suite_create( "decoder_bounds" );
    TCase *tests = tcase_create( "bounds" );
    for( int codec = 0; codec < 6; ++codec )
    {
        if( ( codec == 4 && !XRIF_HAVE_ZSTD ) || ( codec == 5 && !XRIF_HAVE_ZLIB ) )
            continue;
        tcase_add_loop_test( tests, storage_matrix, codec * 6, ( codec + 1 ) * 6 );
        tcase_add_loop_test( tests, truncated_streams, codec, codec + 1 );
        tcase_add_loop_test( tests, header_lengths, codec, codec + 1 );
    }
    tcase_add_loop_test( tests, codec_limits, 0, XRIF_HAVE_ZSTD ? 4 : 3 );
    tcase_add_test( tests, original_lz4 );
    tcase_add_loop_test( tests, decoder_bounds_none_shortcut, 0, 2 );
#if XRIF_HAVE_ZLIB
    tcase_add_loop_test( tests, zlib_trailers, 0, 2 );
#endif
    suite_add_tcase( suite, tests );
    SRunner *runner = srunner_create( suite );
    srunner_run_all( runner, CK_NORMAL );
    int failures = srunner_ntests_failed( runner );
    srunner_free( runner );
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
