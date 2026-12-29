/** \file test_runner.c
 * \brief Check benchmark verification and cleanup after a failed round trip.
 */
#include "../benchmark.h"
#include <stdlib.h>
#include <string.h>

static const bench_adapter *backend;
static size_t               calls;
static size_t               corrupt_at;

/// Corrupt one decoded byte after the real backend calls have succeeded.
static bool corrupt( bench_session *session, bench_sample *sample )
{
    if( !backend->m_roundtrip( session, sample ) )
        return false;
    if( ++calls == corrupt_at )
        session->m_pixels[session->m_bytes - 1] ^= 1;
    return true;
}

/// Reject failed warm-ups and late decode mismatches without publishing earlier samples.
static bool check_verification( bool persistent )
{
    const bench_case cfg    = { .m_persistent = persistent,
                                .m_codec      = backend->m_codec,
                                .m_difference = backend->m_difference,
                                .m_reorder    = backend->m_reorder,
                                .m_pattern    = "ramp-v1",
                                .m_seed       = 7919,
                                .m_width      = 17,
                                .m_height     = 13,
                                .m_depth      = 1,
                                .m_frames     = 3,
                                .m_workers    = 1,
                                .m_warmup     = 1,
                                .m_repeat     = 2 };
    bench_adapter    broken = *backend;
    broken.m_roundtrip      = corrupt;
    FILE *out               = tmpfile();
    if( !out )
        return false;

    bool ok = true;
    for( corrupt_at = 1; corrupt_at <= 3; ++corrupt_at )
    {
        calls = 0;
        if( bench_run( &cfg, &broken, out ) || calls != corrupt_at || ftell( out ) != 0 )
        {
            ok = false;
            break;
        }
    }
    // A fresh case must still work even with XRIF_MAX_HANDLES=1.
    if( !bench_run( &cfg, backend, out ) || ftell( out ) <= 0 )
        ok = false;
    if( fclose( out ) )
        ok = false;
    return ok;
}

/// Inspect the decoded BITPACK stream before undoing either predictor, including signed ties and wraparound.
static bool check_mean_stream( void )
{
    const int16_t    input[]    = { INT16_MIN, 0, -2, 3, 10, 11, 12, 13, INT16_MAX, 1, -3, 7, 20, 21, 22, 23 };
    const int16_t    expected[] = { -32767, -1, 1, -2, -5, -5, -5, -5, INT16_MIN, 0, 0, 2,
                                    5,      5,  5, 5,  -1, 2,  -2, 8,  15,        1, 2, 1 };
    const bench_case cfg        = { .m_codec      = "lz4",
                                    .m_difference = "mean",
                                    .m_reorder    = "bitpack",
                                    .m_width      = 2,
                                    .m_height     = 2,
                                    .m_depth      = 2,
                                    .m_frames     = 2,
                                    .m_workers    = 1 };
    bench_session    s          = { .m_bytes = sizeof( input ) };
    bench_sample     sample     = { 0 };
    bool             ok         = bench_xrif.m_setup( &cfg, &s );
    if( ok )
    {
        memcpy( s.m_pixels, input, sizeof( input ) );
        ok = bench_xrif.m_roundtrip( &s, &sample ) && !memcmp( s.m_pixels, input, sizeof( input ) ) &&
             xrif_raw_size( s.m_id ) == sizeof( input ) && sample.m_payload_bytes == xrif_compressed_size( s.m_id ) &&
             xrif_unreorder( s.m_id ) == XRIF_NOERROR && !memcmp( s.m_pixels, expected, sizeof( expected ) );
    }
    return bench_xrif.m_close( &s ) && ok;
}

/// Check the decoded reference independently of the round trip, including the staged fallback.
/** Of the 257 alternating frames, the 64 centers are all even and 44 of the 100 centers are odd.
 * A second signal with period 31 checks sampling across the whole interval and signed rounding.
 */
static bool check_sampled_mean( const char *method, uint32_t width, int workers, int16_t odd, int16_t periodic )
{
    const bench_case cfg = { .m_codec      = "lz4",
                             .m_difference = method,
                             .m_reorder    = "bitpack",
                             .m_width      = width,
                             .m_height     = 1,
                             .m_depth      = 1,
                             .m_frames     = 257,
                             .m_workers    = workers };
    int16_t          input[257 * 8];
    for( size_t f = 0; f < cfg.m_frames; ++f )
    {
        int16_t *row = input + f * width;
        row[0]       = 100 * ( f % 2 );
        row[1]       = 100 * ( f % 31 );
        row[2]       = -row[1];
        for( size_t i = 3; i < width; ++i )
            row[i] = (int16_t)f;
    }
    bench_session s      = { .m_bytes = cfg.m_frames * width * sizeof( *input ) };
    bench_sample  sample = { 0 };
    bool          ok     = bench_xrif.m_setup( &cfg, &s );
    if( ok )
    {
        memcpy( s.m_pixels, input, s.m_bytes );
        const int16_t *mean = (const int16_t *)( s.m_pixels + s.m_bytes );
        ok = bench_xrif.m_roundtrip( &s, &sample ) && !memcmp( input, s.m_pixels, s.m_bytes ) && mean[0] == odd &&
             mean[1] == periodic && mean[2] == -periodic && mean[width - 1] == 128;
    }
    return bench_xrif.m_close( &s ) && ok;
}

/// Check the EMA seed, causal updates, fractional accumulation and signed wraparound.
static bool check_exponential_mean( void )
{
    enum
    {
        frames = 170,
        width  = 6
    };
    int16_t input[frames][width], pixels[frames + 1][width];
    for( int f = 0; f < frames; ++f )
    {
        input[f][0] = f < 100 ? 0 : 100;
        input[f][1] = f < 100 ? 0 : 1;
        input[f][2] = -input[f][1];
        input[f][3] = f < 100 ? INT16_MIN : INT16_MAX;
        input[f][4] = f < 100 ? INT16_MAX : INT16_MIN;
        input[f][5] = f;
    }
    memcpy( pixels, input, sizeof( input ) );
    bench_ema_predict( pixels[0], width, frames, 1, false );
    // A one-count step crosses half a count after 69 updates in either direction.
    if( pixels[frames][0] != 0 || pixels[frames][5] != 50 || pixels[0][5] != -50 || pixels[99][5] != 49 ||
        pixels[100][0] != 100 || pixels[101][0] != 99 || pixels[102][0] != 98 || pixels[168][1] != 1 ||
        pixels[169][1] != 0 || pixels[168][2] != -1 || pixels[169][2] != 0 || pixels[100][3] != -1 ||
        pixels[100][4] != 1 )
        return false;
    bench_ema_predict( pixels[0], width, frames, 1, true );
    return !memcmp( pixels, input, sizeof( input ) );
}

/// Compare signed values for the independent moving-median check.
static int compare_samples( const void *a, const void *b )
{
    return (int)*(const int16_t *)a - *(const int16_t *)b;
}

/// Recompute each trailing window from scratch across tile boundaries and ring wraparounds.
static bool check_moving( uint32_t frames, bool median )
{
    enum
    {
        width    = 67,
        capacity = 217
    };
    int16_t  input[width * capacity], expected[width * ( capacity + 1 )], actual[width * ( capacity + 1 )];
    uint32_t state = 7919;
    for( size_t f = 0; f < frames; ++f )
    {
        int16_t *row = input + f * width;
        row[0]       = f < 100 ? INT16_MIN : INT16_MAX;
        row[1]       = f < 100 ? INT16_MAX : INT16_MIN;
        row[2]       = f;
        row[3]       = -(int)f;
        for( size_t i = 4; i < width; ++i )
        {
            state  = 1664525u * state + 1013904223u;
            row[i] = i % 2 ? (int16_t)( state >> 16 ) : (int)( state % 7 ) - 3;
        }
    }

    const int count = frames < 100 ? (int)frames : 100;
    for( size_t f = 0; f < frames; ++f )
        for( size_t i = 0; i < width; ++i )
        {
            int16_t samples[100];
            int32_t sum = 0;
            for( int j = 0; j < count; ++j )
            {
                samples[j] = input[( ( f > 100 ? f - 100 : 0 ) + j ) * width + i];
                sum += samples[j];
            }
            if( median )
            {
                qsort( samples, count, sizeof( *samples ), compare_samples );
                sum = (int32_t)samples[( count - 1 ) / 2] + samples[count / 2];
            }
            double value      = (double)sum / ( median ? 2 : count );
            int    prediction = (int)( value + ( value < 0 ? -0.5 : 0.5 ) );
            if( !f )
                expected[frames * width + i] = (int16_t)prediction;
            expected[f * width + i] = (int16_t)( input[f * width + i] - prediction );
        }
    const size_t bytes = frames * width * sizeof( *actual );
    for( int workers = 1; workers <= ( BENCH_OPENMP ? 4 : 1 ); workers *= 4 )
    {
        memcpy( actual, input, bytes );
        bench_moving_predict( actual, width, frames, workers, false, median );
        if( memcmp( actual, expected, bytes + width * sizeof( *actual ) ) )
            return false;
        bench_moving_predict( actual, width, frames, workers, true, median );
        if( memcmp( actual, input, bytes ) )
            return false;
    }
    return true;
}

/// Sum more than 32 bits in both directions and verify the residuals for a constant sequence.
static bool check_long_mean( void )
{
    enum
    {
        frames = 65539
    };
    int16_t *pixels = malloc( 2 * ( frames + 1 ) * sizeof( *pixels ) );
    if( !pixels )
        return false;
    for( size_t i = 0; i < frames; ++i )
    {
        pixels[2 * i]     = INT16_MIN;
        pixels[2 * i + 1] = INT16_MAX;
    }
    bench_mean_predict( pixels, 2, frames, 1, false, 0 );
    bool ok = pixels[2 * frames] == INT16_MIN && pixels[2 * frames + 1] == INT16_MAX;
    for( size_t i = 0; i < 2 * frames; ++i )
        ok = ok && pixels[i] == 0;
    free( pixels );
    return ok;
}

/// Compare every packed and compressed byte with the serial, staged implementation.
/** Clear all non-payload storage before decoding to catch reuse of the uncompressed reference. */
static bool check_mean_bytes( uint32_t width, uint32_t depth, uint32_t frames )
{
    const char  *methods[] = { "mean-staged", "mean-fused", "mean-tiled", "mean-0", "mean-64", "mean-100", "mean-ema" };
    const size_t frame     = (size_t)width * depth;
    const size_t raw       = frame * frames * sizeof( int16_t );
    int16_t     *input     = malloc( raw );
    void        *packed = NULL, *payload = NULL;
    size_t       packed_bytes = 0, compressed = 0;
    if( !input )
        return false;
    // Both accumulation limits, sign crossings and odd half ties in the same frame.
    for( size_t f = 0; f < frames; ++f )
    {
        int16_t *row = input + f * frame;
        row[0]       = INT16_MIN;
        row[1]       = INT16_MAX;
        row[2]       = f % 2 ? INT16_MIN : INT16_MAX;
        row[3]       = f % 2 ? -100 : -101;
        for( size_t i = 4; i < frame; ++i )
            row[i] = (int16_t)( (int)( ( i * 571u + f * 16913u ) & 65535u ) - 32768 );
    }

    bool ok = true;
    for( size_t m = 0; ok && m < sizeof( methods ) / sizeof( methods[0] ); ++m )
    {
        // A cube within the seed or sample budget uses the full mean. Single images use PIXELL.
        uint32_t        limit;
        bench_mean_mode mode = bench_mean_method( methods[m], &limit );
        if( ( limit && frames > limit ) || ( ( mode == BENCH_MEAN_NATIVE || mode == BENCH_MEAN_EMA ) && frames == 1 ) )
            continue;
        for( int workers = 1; ok && workers <= ( BENCH_OPENMP && m ? 4 : 1 ); workers *= 4 )
        {
            const bench_case cfg = { .m_codec      = "lz4",
                                     .m_difference = methods[m],
                                     .m_reorder    = "bitpack",
                                     .m_width      = width,
                                     .m_height     = 1,
                                     .m_depth      = depth,
                                     .m_frames     = frames,
                                     .m_workers    = workers };
            bench_session    s   = { .m_bytes = raw };
            ok                   = bench_xrif.m_setup( &cfg, &s );
            if( ok )
            {
                memcpy( s.m_pixels, input, raw );
                char  *scratch = xrif_reordered_buffer( s.m_id );
                size_t bytes   = xrif_min_reordered_size( s.m_id );
                memset( scratch, m ? 0xa5 : 0x5a, bytes );
                ok              = s.m_mean == mode && bench_mean_transfer( &s, s.m_id, false ) == XRIF_NOERROR;
                size_t length   = xrif_compressed_size( s.m_id );
                size_t capacity = xrif_raw_buffer_size( s.m_id );
                ok              = ok && length && length <= capacity;
                if( ok && m == 0 )
                {
                    packed  = malloc( bytes );
                    payload = malloc( length );
                    ok      = packed && payload;
                    if( ok )
                    {
                        packed_bytes = bytes;
                        compressed   = length;
                        memcpy( packed, scratch, bytes );
                        memcpy( payload, s.m_pixels, length );
                    }
                }
                if( ok )
                {
                    ok = length == compressed && bytes == packed_bytes && !memcmp( packed, scratch, bytes ) &&
                         !memcmp( payload, s.m_pixels, length );
                    memset( scratch, 0x3c, bytes );
                    memset( s.m_pixels + length, 0xc3, capacity - length );
                    ok = ok && xrif_set_compress_direction( s.m_id, XRIF_DIRECTION_DECOMPRESS ) == XRIF_NOERROR &&
                         bench_mean_transfer( &s, s.m_id, true ) == XRIF_NOERROR && !memcmp( input, s.m_pixels, raw );
                }
            }
            ok = bench_xrif.m_close( &s ) && ok;
            if( !ok )
                fprintf( stderr,
                         "Mean mismatch: %s %u x %u x %u with %d worker(s)\n",
                         methods[m],
                         width,
                         depth,
                         frames,
                         workers );
        }
    }
    free( input );
    free( packed );
    free( payload );
    return ok;
}

/// Exercise the same failure and recovery paths for every enabled backend.
int main( void )
{
    for( int median = 0; median <= 1; ++median )
        if( !check_moving( 3, median ) || !check_moving( 100, median ) || !check_moving( 217, median ) )
            return EXIT_FAILURE;
    if( !check_long_mean() || !check_exponential_mean() || ( XRIF_MAX_HANDLES > 1 && !check_mean_stream() ) )
        return EXIT_FAILURE;
    if( XRIF_MAX_HANDLES > 1 )
    {
        for( uint32_t width = 7; width <= 8; ++width )
            for( int workers = 1; workers <= ( BENCH_OPENMP ? 4 : 1 ); workers *= 4 )
                if( !check_sampled_mean( "mean-64", width, workers, 0, 1466 ) ||
                    !check_sampled_mean( "mean-100", width, workers, 44, 1392 ) )
                    return EXIT_FAILURE;
    }
    const uint16_t one = 1;
    if( XRIF_MAX_HANDLES > 1 && *(const unsigned char *)&one )
    {
        // Partial vector, 4096-byte plane stride, partial tile crossing depth planes, and signed sum limits.
        if( !check_mean_bytes( 40, 1, 1 ) || !check_mean_bytes( 8192, 1, 2 ) || !check_mean_bytes( 4104, 3, 7 ) ||
            !check_mean_bytes( 8, 1, 64 ) || !check_mean_bytes( 8, 1, 100 ) || !check_mean_bytes( 8, 1, 65535 ) ||
            !check_mean_bytes( 8, 1, 65536 ) || !check_mean_bytes( 8, 1, 65537 ) )
            return EXIT_FAILURE;
    }
    for( size_t i = 0; bench_backends[i]; ++i )
    {
        backend = bench_backends[i];
        if( !check_verification( false ) )
            return EXIT_FAILURE;
        if( XRIF_MAX_HANDLES > 1 && backend == &bench_xrif && !check_verification( true ) )
            return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
