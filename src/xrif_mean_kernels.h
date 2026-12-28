/** \file xrif_mean_kernels.h
 * \brief Temporal averaging and BITPACK kernels shared by XRIF and the benchmark controls.
 */
#ifndef xrif_xrif_mean_kernels_h
#define xrif_xrif_mean_kernels_h

#include "xrif_bitpack_kernels.h"

enum
{
    wide_tile         = 2048, ///< Either accumulator width uses at most 16 KiB of scratch per worker.
    fast_tile         = 4096,
    max_narrow_frames = 65536
};

/// Temporal selection for the averaging pass. Residuals always cover every frame.
typedef struct
{
    uint32_t m_frames;
    uint32_t m_count;
    bool     m_unsigned; ///< Average unsigned samples without signed reinterpretation.
} mean_selection;

/// Use every frame when the cube fits within the sample budget.
static mean_selection select_frames( uint32_t frames, uint32_t limit, bool is_unsigned )
{
    return (mean_selection){ frames, limit && limit < frames ? limit : frames, is_unsigned };
}

/// Pick the center of each equal time interval. Widen before multiplying for long cubes.
static inline size_t sample_frame( mean_selection selected, size_t i )
{
    if( selected.m_count == selected.m_frames )
        return i;
    return ( (uint64_t)i * selected.m_frames + selected.m_frames / 2 ) / selected.m_count;
}

/// Round to nearest, breaking ties away from zero. Always add the bias in 64 bits.
static inline uint16_t rounded_mean( int64_t sum, uint32_t frames )
{
    int64_t bias = frames / 2;
    return (uint16_t)( ( sum + ( sum < 0 ? -bias : bias ) ) / frames );
}

/// Sum up to UINT32_MAX signed or unsigned 16-bit samples per pixel without overflow.
static void
wide_mean( const uint16_t *restrict pixels, uint16_t *restrict mean, size_t frame, mean_selection selected, size_t n )
{
    int64_t sums[wide_tile];
    memset( sums, 0, n * sizeof( *sums ) );
    for( size_t f = 0; f < selected.m_count; ++f )
    {
        const uint16_t *src = pixels + sample_frame( selected, f ) * frame;
        for( size_t i = 0; i < n; ++i )
            sums[i] += selected.m_unsigned ? (int)src[i] : (int16_t)src[i];
    }
    for( size_t i = 0; i < n; ++i )
        mean[i] = rounded_mean( sums[i], selected.m_count );
}

/// Pack or reconstruct matching positions in a single frame using the fixed mean as predictor.
static inline void mean_range( bitpack_series series, size_t offset, size_t first, size_t end, bool decode )
{
    series.m_raw += offset;
    series.m_packed += offset / 8;
    transform_range( &series, first, end, decode );
}

/// Pack or unpack the residuals in independent, byte-aligned frame ranges.
static void mean_frames( bitpack_series series, uint32_t frames, int workers, bool decode )
{
    const size_t frame = series.m_frame;
    series.m_reference = series.m_raw + frame * frames;
#if defined( _OPENMP ) && !defined( XRIF_NO_OMP )
    #pragma omp parallel for if( workers > 1 ) num_threads( workers ) schedule( static )
#else
    (void)workers;
#endif
    for( size_t f = 0; f < frames; ++f )
        mean_range( series, f * frame, 0, frame, decode );
}

#ifdef XRIF_AVX2
/// Accumulate a multiple of eight pixels per row into 32-bit lanes.
static XRIF_AVX2 void
sum_vectors( int32_t *restrict sums, const uint16_t *restrict pixels, size_t frame, mean_selection selected, size_t n )
{
    for( size_t f = 0; f < selected.m_count; ++f )
    {
        const uint16_t *src = pixels + sample_frame( selected, f ) * frame;
        for( size_t i = 0; i < n; i += 8 )
        {
            __m128i samples = _mm_loadu_si128( (const __m128i *)( src + i ) );
            __m256i values  = selected.m_unsigned ? _mm256_cvtepu16_epi32( samples ) : _mm256_cvtepi16_epi32( samples );
            __m256i sum     = _mm256_loadu_si256( (const __m256i *)( sums + i ) );
            _mm256_storeu_si256( (__m256i *)( sums + i ), _mm256_add_epi32( sum, values ) );
        }
    }
}
#endif

/// Compute a mean tile for at most 65,536 frames, widening before adding the rounding bias.
/** At 65,536 signed samples INT16_MIN sums to exactly INT32_MIN. Limit unsigned samples to 32,768. */
static void mean_tile( const uint16_t *restrict pixels,
                       uint16_t *restrict mean,
                       size_t         frame,
                       mean_selection selected,
                       size_t         n,
                       bool           vector )
{
    int32_t sums[fast_tile] = { 0 };
#ifdef XRIF_AVX2
    if( vector && n % 8 == 0 )
        sum_vectors( sums, pixels, frame, selected, n );
    else
#else
    (void)vector;
#endif
    {
        for( size_t f = 0; f < selected.m_count; ++f )
        {
            const uint16_t *src = pixels + sample_frame( selected, f ) * frame;
            for( size_t i = 0; i < n; ++i )
                sums[i] += selected.m_unsigned ? (int)src[i] : (int16_t)src[i];
        }
    }
    for( size_t i = 0; i < n; ++i )
        mean[i] = rounded_mean( sums[i], selected.m_count );
}

/// Assign spatial tiles to workers. Pack immediately or stream whole frames after averaging.
/** A null packed buffer requests only the mean. Whole-frame packing writes the bit planes sequentially.
 * Immediate packing revisits all frames for each tile. Both paths must finish using the reference before PIXELL modifies it.
 */
static inline void
mean_tiles( bitpack_series series, uint32_t frames, int workers, bool immediate, mean_selection selected )
{
    const size_t tile = selected.m_count <= ( selected.m_unsigned ? 32768 : max_narrow_frames ) ? fast_tile : wide_tile;
    const size_t frame  = series.m_frame;
    uint16_t    *pixels = series.m_raw;
    uint16_t    *mean   = pixels + frame * frames;
    series.m_reference  = (const uint16_t *)mean;
#if defined( _OPENMP ) && !defined( XRIF_NO_OMP )
    #pragma omp parallel for if( workers > 1 ) num_threads( workers ) schedule( static )
#endif
    for( size_t start = 0; start < frame; start += tile )
    {
        size_t n = frame - start < tile ? frame - start : tile;
        if( tile == fast_tile )
            mean_tile( pixels + start, mean + start, frame, selected, n, series.m_vector );
        else
            wide_mean( pixels + start, mean + start, frame, selected, n );
        if( immediate )
            for( size_t f = 0; f < frames; ++f )
                mean_range( series, f * frame, start, start + n, false );
    }
    if( !immediate && series.m_packed )
        mean_frames( series, frames, workers, false );
}

#endif
