/** \file mean.c
 * \brief Experimental mean-image prediction for signed 16-bit benchmark inputs.
 */
#include "benchmark.h"
#include <string.h>
#include "../src/xrif_mean_kernels.h"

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
    if( !strcmp( name, "mean-staged" ) )
        return BENCH_MEAN_STAGED;
    if( !strcmp( name, "mean-tiled" ) )
        return BENCH_MEAN_TILED;
    if( !strcmp( name, "mean-fused" ) )
        return BENCH_MEAN_FUSED;
    return BENCH_MEAN_OFF;
}

xrif_error_t bench_mean_transfer( bench_session *s, xrif_t id, bool decode )
{
    if( s->m_mean == BENCH_MEAN_NATIVE )
        return decode ? xrif_decode( id ) : xrif_encode( id );

    const size_t   frame  = s->m_frame_pixels;
    const uint32_t frames = xrif_frames( id ) - 1;
    int16_t       *pixels = (int16_t *)s->m_pixels;
    xrif_error_t   status;
    if( s->m_mean == BENCH_MEAN_STAGED )
    {
        if( !decode )
        {
            bench_mean_predict( pixels, frame, frames, s->m_workers, false, s->m_mean_limit );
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
            bench_mean_predict( pixels, frame, frames, s->m_workers, true, 0 );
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
