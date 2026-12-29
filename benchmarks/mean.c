/** \file mean.c
 * \brief Experimental mean and median prediction for signed 16-bit benchmark inputs.
 */
#include "benchmark.h"
#include <string.h>
#include "../src/xrif_mean_kernels.h"

enum
{
    temporal_window = 100, ///< Seed length, moving window length and reciprocal EMA weight.
    moving_tile     = 64   ///< Keep the sample history and sorted values within 25 KiB per worker.
};

/// Compute the original staged predictor's reference in bounded tiles.
static void mean_image( const int16_t *pixels, int16_t *mean, size_t frame, mean_selection selected, int workers )
{
#if BENCH_OPENMP
    #pragma omp parallel for if( workers > 1 ) num_threads( workers ) schedule( static )
#else
    (void)workers;
#endif
    for( size_t start = 0; start < frame; start += wide_tile )
        wide_mean( (const uint16_t *)pixels + start,
                   (uint16_t *)mean + start,
                   frame,
                   selected,
                   frame - start < wide_tile ? frame - start : wide_tile );
}

void bench_mean_predict( int16_t *pixels, size_t frame, uint32_t frames, int workers, bool inverse, uint32_t limit )
{
    int16_t *mean = pixels + frame * frames;
    if( !inverse )
    {
        mean_image( pixels, mean, frame, select_frames( frames, limit, false ), workers );
    }

    // Residuals can span the signed range. Use the corresponding unsigned type for modulo 65536.
    const uint16_t *reference = (const uint16_t *)mean;
#if BENCH_OPENMP
    #pragma omp parallel for if( workers > 1 ) num_threads( workers ) schedule( static )
#endif
    for( size_t f = 0; f < frames; ++f )
    {
        uint16_t *dst = (uint16_t *)pixels + f * frame;
        if( inverse )
            for( size_t i = 0; i < frame; ++i )
                dst[i] += reference[i];
        else
            for( size_t i = 0; i < frame; ++i )
                dst[i] -= reference[i];
    }
}

void bench_ema_predict( int16_t *pixels, size_t frame, uint32_t frames, int workers, bool inverse )
{
    enum
    {
        scale = 1 << 15
    };
    const uint32_t initial = frames < temporal_window ? frames : temporal_window;
    int16_t       *seed    = pixels + frame * frames;
    if( !inverse )
        mean_image( pixels, seed, frame, select_frames( initial, 0, false ), workers );

    // Each worker follows the entire time series for its pixels. Only the seed is serialized.
#if BENCH_OPENMP
    #pragma omp parallel for if( workers > 1 ) num_threads( workers ) schedule( static )
#endif
    for( size_t start = 0; start < frame; start += fast_tile )
    {
        const size_t n = frame - start < fast_tile ? frame - start : fast_tile;
        int32_t      state[fast_tile];
        for( size_t i = 0; i < n; ++i )
            state[i] = seed[start + i] * scale;
        for( size_t f = 0; f < frames; ++f )
        {
            uint16_t *row = (uint16_t *)pixels + f * frame + start;
            for( size_t i = 0; i < n; ++i )
            {
                int32_t  avg        = state[i];
                int32_t  prediction = ( avg + ( avg < 0 ? -scale / 2 : scale / 2 ) ) / scale;
                uint16_t sample     = inverse ? row[i] + prediction : row[i];
                row[i]              = inverse ? sample : sample - prediction;
                if( f >= initial )
                {
                    // The largest difference is 65535 * 32768, leaving room for the rounding bias.
                    int32_t delta = (int16_t)sample * scale - avg;
                    state[i] =
                        avg + ( delta + ( delta < 0 ? -temporal_window / 2 : temporal_window / 2 ) ) / temporal_window;
                }
            }
        }
    }
}

/// Replace one occurrence of an existing sample in a sorted window, allowing ties.
static inline void replace_sorted( int16_t *values, size_t n, int16_t outgoing, int16_t incoming )
{
    if( outgoing == incoming )
        return;
    // Count both ranks in one vectorizable pass. Insertion follows removal.
    unsigned from = 0, to = 0;
    for( size_t j = 0; j < n; ++j )
    {
        from += values[j] < outgoing;
        to += values[j] < incoming;
    }
    if( outgoing < incoming )
    {
        --to;
        memmove( values + from, values + from + 1, ( to - from ) * sizeof( *values ) );
    }
    else
        memmove( values + to + 1, values + to, ( from - to ) * sizeof( *values ) );
    values[to] = incoming;
}

/// Round the midpoint of the two central values, coincident for an odd-length window.
static inline uint16_t window_median( const int16_t *values, size_t n )
{
    return rounded_mean( (int32_t)values[( n - 1 ) / 2] + values[n / 2], 2 );
}

void bench_moving_predict( int16_t *pixels, size_t frame, uint32_t frames, int workers, bool inverse, bool median )
{
    const uint32_t count = frames < temporal_window ? frames : temporal_window;
    uint16_t      *seed  = (uint16_t *)pixels + frame * frames;
#if BENCH_OPENMP
    #pragma omp parallel for if( workers > 1 ) num_threads( workers ) schedule( static )
#else
    (void)workers;
#endif
    for( size_t start = 0; start < frame; start += moving_tile )
    {
        const size_t n = frame - start < moving_tile ? frame - start : moving_tile;
        int16_t      history[temporal_window][moving_tile];
        int16_t      sorted[moving_tile][temporal_window] = { 0 };
        int32_t      sums[moving_tile]                    = { 0 };

        // Rebuild the exact window from the first images, not from the rounded seed.
        for( size_t f = 0; f < count; ++f )
        {
            uint16_t *row = (uint16_t *)pixels + f * frame + start;
            for( size_t i = 0; i < n; ++i )
            {
                if( inverse )
                    row[i] += seed[start + i];
                history[f][i] = (int16_t)row[i];
                if( median )
                    replace_sorted( sorted[i], count, 0, history[f][i] );
                else
                    sums[i] += history[f][i];
            }
        }
        if( !inverse )
        {
            for( size_t i = 0; i < n; ++i )
                seed[start + i] = median ? window_median( sorted[i], count ) : rounded_mean( sums[i], count );
            for( size_t f = 0; f < count; ++f )
            {
                uint16_t *row = (uint16_t *)pixels + f * frame + start;
                for( size_t i = 0; i < n; ++i )
                    row[i] -= seed[start + i];
            }
        }

        // Each slot holds the original sample from exactly one window ago.
        for( size_t f = count; f < frames; ++f )
        {
            uint16_t *row = (uint16_t *)pixels + f * frame + start;
            int16_t  *old = history[f % temporal_window];
            for( size_t i = 0; i < n; ++i )
            {
                uint16_t prediction =
                    median ? window_median( sorted[i], temporal_window ) : rounded_mean( sums[i], temporal_window );
                uint16_t sample = inverse ? row[i] + prediction : row[i];
                row[i]          = inverse ? sample : sample - prediction;
                if( median )
                    replace_sorted( sorted[i], temporal_window, old[i], (int16_t)sample );
                else
                    sums[i] += (int16_t)sample - old[i];
                old[i] = (int16_t)sample;
            }
        }
    }
}

bench_mean_mode bench_mean_method( const char *name, uint32_t *limit )
{
    if( limit )
        *limit = 0;
    if( !strcmp( name, "mean" ) || !strcmp( name, "mean-paeth" ) )
    {
        if( limit )
            *limit = XRIF_MEAN_SIZE_DEFAULT;
        return BENCH_MEAN_NATIVE;
    }
    if( !strncmp( name, "mean-", 5 ) && name[5] >= '0' && name[5] <= '9' )
    {
        uint32_t value = 0;
        for( const char *p = name + 5; *p; ++p )
        {
            if( *p < '0' || *p > '9' || value > ( UINT32_MAX - ( *p - '0' ) ) / 10 )
                return BENCH_MEAN_OFF;
            value = 10 * value + ( *p - '0' );
        }
        if( limit )
            *limit = value;
        return BENCH_MEAN_NATIVE;
    }
    if( !strcmp( name, "mean-fixed2" ) || !strcmp( name, "mean-fixed9" ) )
    {
        if( limit )
            *limit = XRIF_MEAN_SIZE_DEFAULT;
        return BENCH_MEAN_STAGED;
    }
    if( !strcmp( name, "mean-ema" ) || !strcmp( name, "mean-moving" ) || !strcmp( name, "median-moving" ) )
    {
        if( limit )
            *limit = temporal_window;
        if( !strcmp( name, "mean-ema" ) )
            return BENCH_MEAN_EMA;
        return !strcmp( name, "mean-moving" ) ? BENCH_MEAN_MOVING : BENCH_MEDIAN_MOVING;
    }
    if( !strcmp( name, "mean-staged" ) )
        return BENCH_MEAN_STAGED;
    if( !strcmp( name, "mean-tiled" ) )
        return BENCH_MEAN_TILED;
    if( !strcmp( name, "mean-fused" ) )
        return BENCH_MEAN_FUSED;
    return BENCH_MEAN_OFF;
}

/// Apply the selected staged predictor around the common reference and codec steps.
static void staged_predict( bench_session *s, uint32_t frames, bool inverse )
{
    int16_t *pixels = (int16_t *)s->m_pixels;
    if( s->m_mean == BENCH_MEAN_EMA )
        bench_ema_predict( pixels, s->m_frame_pixels, frames, s->m_workers, inverse );
    else if( s->m_mean == BENCH_MEAN_MOVING || s->m_mean == BENCH_MEDIAN_MOVING )
        bench_moving_predict(
            pixels, s->m_frame_pixels, frames, s->m_workers, inverse, s->m_mean == BENCH_MEDIAN_MOVING );
    else
        bench_mean_predict( pixels, s->m_frame_pixels, frames, s->m_workers, inverse, s->m_mean_limit );
}

xrif_error_t bench_mean_transfer( bench_session *s, xrif_t id, bool decode )
{
    if( s->m_mean == BENCH_MEAN_NATIVE )
        return decode ? xrif_decode( id ) : xrif_encode( id );

    const size_t   frame  = s->m_frame_pixels;
    const uint32_t frames = xrif_frames( id ) - 1;
    int16_t       *pixels = (int16_t *)s->m_pixels;
    xrif_error_t   status;
    if( s->m_mean != BENCH_MEAN_FUSED && s->m_mean != BENCH_MEAN_TILED )
    {
        if( !decode )
        {
            staged_predict( s, frames, false );
            if( s->m_window )
            {
                bench_spatial( s->m_mean_id, s->m_window, false );
                return xrif_encode( id );
            }
            status = xrif_difference_pixelL( s->m_mean_id );
            return status ? status : xrif_encode( id );
        }
        status = xrif_decode( id );
        if( !status && s->m_window )
            bench_spatial( s->m_mean_id, s->m_window, true );
        else if( !status )
            status = xrif_undifference_pixelL( s->m_mean_id );
        if( !status )
            staged_predict( s, frames, true );
        return status;
    }

    // XRIF uses a whole number of 16-bit words per plane, even for odd byte strides.
    const size_t   bytes  = xrif_min_reordered_size( id );
    const size_t   count  = frame * ( (size_t)frames + 1 );
    const size_t   stride = bytes / 32 * 2;
    bitpack_series series = { .m_raw    = (uint16_t *)pixels,
                              .m_packed = (unsigned char *)xrif_reordered_buffer( id ),
                              .m_frame  = frame,
                              .m_stride = stride,
                              .m_plain  = true,
                              .m_vector = have_avx2() };
    if( !series.m_packed || stride < count / 8 || bytes > xrif_reordered_buffer_size( id ) )
        return XRIF_ERROR_INVALID_SIZE;

    if( decode )
    {
        status = xrif_decompress( id );
        if( status )
            return status;
        // The reference is last on the wire but must be restored before any residuals.
        mean_range( series, frame * frames, 0, frame, true );
        status = xrif_undifference_pixelL( s->m_mean_id );
        if( !status )
            mean_frames( series, frames, s->m_workers, true );
        return status;
    }

    mean_selection selected = select_frames( frames, s->m_mean_limit, false );
    clear_bitpack_padding( series.m_packed, count, stride, bytes );
    if( s->m_mean == BENCH_MEAN_TILED )
        mean_tiles( series, frames, s->m_workers, true, selected );
    else
    {
        mean_image( pixels, pixels + frame * frames, frame, selected, s->m_workers );
        mean_frames( series, frames, s->m_workers, false );
    }
    status = xrif_difference_pixelL( s->m_mean_id );
    if( status )
        return status;
    mean_range( series, frame * frames, 0, frame, false );
    return xrif_compress( id );
}
