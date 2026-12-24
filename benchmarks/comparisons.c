/** \file comparisons.c
 * \brief Benchmark the Rice and Blosc2 camera compression workloads.
 */
#include "benchmark.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#if BENCH_HAVE_BLOSC2
    #include <blosc2.h>
#endif
#if BENCH_HAVE_RICE
    #include "rice_codec.h"
#endif

/// Allocate separate raw and compressed buffers after checking the backend's size limit.
static bool allocate_buffers( bench_session *s, int capacity )
{
    s->m_workers  = 1;
    s->m_capacity = capacity;
    s->m_pixels   = malloc( s->m_bytes );
    s->m_payload  = malloc( (size_t)capacity );
    if( !s->m_pixels || !s->m_payload )
    {
        fprintf( stderr, "Cannot allocate comparison buffers\n" );
        return false;
    }
    return true;
}

/// Release comparison resources even if setup stopped after a partial allocation.
static bool release( bench_session *s )
{
#if BENCH_HAVE_BLOSC2
    if( s->m_encoder )
        blosc2_free_ctx( s->m_encoder );
    if( s->m_decoder )
        blosc2_free_ctx( s->m_decoder );
#endif
    free( s->m_pixels );
    free( s->m_payload );
    return true;
}

/// Check the encoded extent and invalidate every original byte before decoding.
static bool prepare_decode( bench_session *s, bench_sample *sample, int size )
{
    if( size <= 0 || size > s->m_capacity )
    {
        fprintf( stderr, "Invalid comparison encode length %d (capacity %d)\n", size, s->m_capacity );
        return false;
    }
    sample->m_payload_bytes = (size_t)size;
    for( size_t i = 0; i < s->m_bytes; ++i )
        s->m_pixels[i] = (char)~s->m_pixels[i];
    return true;
}

#if BENCH_HAVE_RICE
_Static_assert( SHRT_MIN == INT16_MIN && SHRT_MAX == INT16_MAX && sizeof( short ) == sizeof( int16_t ),
                "Rice requires 16-bit short samples" );

enum
{
    rice_block = 32
};

/// Bound the entire Rice stream, including the initial pixel and final partial block.
static bool rice_setup( const bench_case *cfg, bench_session *s )
{
    (void)cfg;
    // Each block needs a four-bit selector and at most 16 bits per pixel.
    // At split f <= 13 the sum of unary quotients is at most 2*n + floor(n/2)/2^f
    // for n <= 32 pixels. At f=13 this is at most 2*n. Larger splits use direct coding.
    size_t pixels   = s->m_bytes / sizeof( short );
    size_t overhead = 2 + ( pixels + 2 * rice_block - 1 ) / ( 2 * rice_block );
    if( s->m_bytes > INT_MAX || overhead > INT_MAX - s->m_bytes )
    {
        fprintf( stderr, "Image exceeds Rice stream limit\n" );
        return false;
    }
    s->m_version = "CFITSIO-4.8.0";
    return allocate_buffers( s, (int)( s->m_bytes + overhead ) );
}

/// Encode a single Rice stream and check the decoder's status separately from its output bytes.
static bool rice_roundtrip( bench_session *s, bench_sample *sample )
{
    int      pixels = (int)( s->m_bytes / sizeof( short ) );
    uint64_t start  = bench_now_ns();
    int      size   = bench_rcomp_short( (short *)s->m_pixels, pixels, s->m_payload, s->m_capacity, rice_block );
    uint64_t end    = bench_now_ns();
    if( !bench_elapsed( "Rice encode", start, end, &sample->m_encode_ns ) || !prepare_decode( s, sample, size ) )
        return false;

    start      = bench_now_ns();
    int status = bench_rdecomp_short( s->m_payload, size, (unsigned short *)s->m_pixels, pixels, rice_block );
    end        = bench_now_ns();
    if( status != 0 )
    {
        fprintf( stderr, "Rice decode failed with status %d\n", status );
        return false;
    }
    return bench_elapsed( "Rice decode", start, end, &sample->m_decode_ns );
}

const bench_adapter bench_rice = {
    "rice", "rice_stream", "rice", "adjacent", "none", rice_setup, rice_roundtrip, release };
#endif

#if BENCH_HAVE_BLOSC2
/// Configure one pair of reusable Blosc2 contexts for the historical shuffle/Zstd comparison.
static bool blosc_setup( const bench_case *cfg, bench_session *s )
{
    (void)cfg;
    if( s->m_bytes > BLOSC2_MAX_BUFFERSIZE )
    {
        fprintf( stderr, "Image exceeds Blosc2 buffer limit\n" );
        return false;
    }

    blosc2_cparams cp = BLOSC2_CPARAMS_DEFAULTS;
    blosc2_dparams dp = BLOSC2_DPARAMS_DEFAULTS;
    cp.compcode       = BLOSC_ZSTD;
    cp.clevel         = 9;
    cp.typesize       = sizeof( int16_t );
    cp.blocksize      = 0;
    cp.nthreads = dp.nthreads          = 1;
    cp.filters[BLOSC2_MAX_FILTERS - 1] = BLOSC_SHUFFLE;
    s->m_encoder                       = blosc2_create_cctx( cp );
    s->m_decoder                       = blosc2_create_dctx( dp );
    blosc2_cparams actual;
    blosc2_dparams decoded;
    if( !s->m_encoder || !s->m_decoder || blosc2_compname_to_compcode( "zstd" ) != BLOSC_ZSTD ||
        blosc2_ctx_get_cparams( s->m_encoder, &actual ) != 0 || blosc2_ctx_get_dparams( s->m_decoder, &decoded ) != 0 ||
        actual.compcode != cp.compcode || actual.clevel != cp.clevel || actual.typesize != cp.typesize ||
        actual.blocksize != cp.blocksize || actual.nthreads != 1 || decoded.nthreads != 1 ||
        memcmp( actual.filters, cp.filters, sizeof( cp.filters ) ) )
    {
        fprintf( stderr, "Cannot configure Blosc2 with Zstd, shuffle and one worker\n" );
        return false;
    }
    s->m_version = blosc2_get_version_string();
    snprintf( s->m_level, sizeof( s->m_level ), "%d", actual.clevel );
    return allocate_buffers( s, (int)s->m_bytes + BLOSC2_MAX_OVERHEAD );
}

/// Measure one complete Blosc2 chunk and require the original decoded byte count.
static bool blosc_roundtrip( bench_session *s, bench_sample *sample )
{
    int32_t  bytes = (int32_t)s->m_bytes;
    uint64_t start = bench_now_ns();
    int      size  = blosc2_compress_ctx( s->m_encoder, s->m_pixels, bytes, s->m_payload, s->m_capacity );
    uint64_t end   = bench_now_ns();
    if( !bench_elapsed( "Blosc2 encode", start, end, &sample->m_encode_ns ) || !prepare_decode( s, sample, size ) )
        return false;

    start       = bench_now_ns();
    int decoded = blosc2_decompress_ctx( s->m_decoder, s->m_payload, size, s->m_pixels, bytes );
    end         = bench_now_ns();
    if( decoded != bytes )
    {
        fprintf( stderr, "Blosc2 decode returned %d, expected %d bytes\n", decoded, (int)bytes );
        return false;
    }
    return bench_elapsed( "Blosc2 decode", start, end, &sample->m_decode_ns );
}

const bench_adapter bench_blosc2 = {
    "blosc2", "blosc2_context", "zstd", "none", "shuffle", blosc_setup, blosc_roundtrip, release };
#endif
