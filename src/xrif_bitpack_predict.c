/** \file xrif_bitpack_predict.c
 * \brief Automatic predictor selection and 16-bit BITPACK reordering.
 * \ingroup xrif_reorder_bitpack
 */

#include "xrif_internal.h"
#include "xrif_size_internal.h"
#include "xrif_mean_kernels.h"

/// Count the bit planes with both zeros and ones in a sampled group.
static inline unsigned mixed_planes( uint16_t mask )
{
    unsigned count = 0;
    while( mask )
    {
        mask &= mask - 1;
        ++count;
    }
    return count;
}

/// Preserve the two-predictor path for legacy buffers without room for a reference frame.
static bool mean_fits( xrif_context handle )
{
    if( !xrif_mean_candidate( handle ) )
        return false;
    xrif_handle trial         = *handle;
    trial.m_difference_method = XRIF_DIFFERENCE_MEAN;
    size_t bound              = xrif_impl_min_compressed_size( &trial );
    return bound && trial.m_reordered_buffer_size >= xrif_impl_min_reordered_size( &trial ) &&
           trial.m_raw_buffer_size >= xrif_impl_min_raw_size( &trial ) &&
           ( trial.m_compress_on_raw || trial.m_compressed_buffer_size >= bound );
}

int xrif_choose_predictor( xrif_context handle, size_t plane, size_t frame )
{
    // PREVIOUS also uses spatial prediction on frame zero.
    if( handle->m_frames == 1 )
        return XRIF_DIFFERENCE_PIXELL;

    if( xrif_wide_integer( handle ) )
        return xrif_wide_predictor( handle, plane, frame, mean_fits( handle ) );

    const uint16_t *raw           = (const uint16_t *)handle->m_raw_buffer;
    const bool      consider_mean = mean_fits( handle );
    const size_t    groups        = ( frame + 7 ) / 8;
    const size_t    budget        = consider_mean ? 128 : 512;
    const size_t    step          = ( groups + budget - 1 ) / budget;
    // Bound the selection cost even for a full-cube mean. The encoder uses the exact requested count.
    uint32_t limit = handle->m_mean_size;
    if( !limit || limit > XRIF_MEAN_SIZE_DEFAULT )
        limit = XRIF_MEAN_SIZE_DEFAULT;
    mean_selection selected = select_frames( handle->m_frames, limit, handle->m_type_code == XRIF_TYPECODE_UINT16 );
    unsigned       temporal = 0, spatial = 0, mean = 0;
    const size_t   trials = consider_mean ? 8 : ( handle->m_frames > 4 ? 4 : handle->m_frames - 1 );
    for( size_t first = 0, k = 0; first < groups; first += step, ++k )
    {
        size_t   span  = groups - first < step ? groups - first : step;
        size_t   start = 8 * ( first + ( 37 * k + 13 ) % span );
        uint16_t reference[8];
        if( consider_mean )
            wide_mean( raw + start, reference, frame, selected, frame - start < 8 ? frame - start : 8 );
        for( size_t t = 0; t < trials; ++t )
        {
            // Compare the same spatial groups at times spread across the stack.
            size_t f = consider_mean ? 1 + ( 2 * t + 1 ) * (uint64_t)( handle->m_frames - 1 ) / ( 2 * trials ) : t + 1;
            if( !consider_mean )
                start = 8 * ( first + ( 37 * k + 13 * f ) % span );
            size_t   n  = frame - start < 8 ? frame - start : 8;
            uint16_t t0 = 0, s0 = 0, m0 = 0, tmask = 0, smask = 0, mmask = 0;
            for( size_t j = 0; j < n; ++j )
            {
                size_t   i     = f * frame + start + j;
                uint16_t prev  = fold_scalar( raw[i] - raw[i - frame] );
                uint16_t pixel = fold_scalar( raw[i] - spatial_prediction( raw, i, handle->m_width, plane ) );
                uint16_t avg   = consider_mean ? fold_scalar( raw[i] - reference[j] ) : 0;
                if( j == 0 )
                {
                    t0 = prev;
                    s0 = pixel;
                    m0 = avg;
                }
                tmask |= prev ^ t0;
                smask |= pixel ^ s0;
                mmask |= avg ^ m0;
            }
            temporal += mixed_planes( tmask );
            spatial += mixed_planes( smask );
            mean += mixed_planes( mmask );
        }
    }
    // Charge one additional spatial frame. Use strict comparisons to keep the old tie break.
    uint64_t frames = handle->m_frames;
    if( consider_mean && mean * frames + spatial < ( temporal < spatial ? temporal : spatial ) * frames )
        return XRIF_DIFFERENCE_MEAN;
    return spatial < temporal ? XRIF_DIFFERENCE_PIXELL : XRIF_DIFFERENCE_PREVIOUS;
}

xrif_error_t xrif_bitpack_predict( xrif_context handle, int unpack )
{
    xrif_geometry       geometry;
    xrif_bitpack_layout layout;
    xrif_error_t        rv = xrif_validate_bitpack( handle, &geometry, &layout );
    if( rv != XRIF_NOERROR )
        return rv;

    const size_t   count  = layout.m_pixels;
    const size_t   frame  = geometry.m_frame_pixels;
    const size_t   stride = sizeof( uint16_t ) * layout.m_stride;
    unsigned char *packed = (unsigned char *)handle->m_reordered_buffer;
    if( !unpack )
        clear_bitpack_padding( packed, count, stride, layout.m_bytes );
    const bitpack_series series = { .m_raw     = (uint16_t *)handle->m_raw_buffer,
                                    .m_packed  = packed,
                                    .m_stride  = stride,
                                    .m_width   = handle->m_width,
                                    .m_plane   = geometry.m_plane_pixels,
                                    .m_frame   = frame,
                                    .m_plain   = handle->m_difference_method == XRIF_DIFFERENCE_NONE,
                                    .m_spatial = handle->m_difference_method == XRIF_DIFFERENCE_PIXELL,
                                    .m_vector  = have_avx2() };

#ifndef XRIF_NO_OMP
    if( handle->m_omp_parallel > 0 && ( !unpack || series.m_plain ) )
    {
        // Each block starts at a word boundary in every plane. Plain decoding has no dependencies.
        const size_t block = 4096;
    #pragma omp parallel for schedule( static )
        for( size_t i = 0; i < count; i += block )
            transform_range( &series, i, count - i < block ? count : i + block, unpack );
        return XRIF_NOERROR;
    }
    if( handle->m_omp_parallel > 0 && unpack && series.m_spatial )
    {
        // Every plane starts with a literal, so its rows can be reconstructed independently of other planes.
        const size_t plane = series.m_plane;
    #pragma omp parallel for schedule( static )
        for( size_t i = 0; i < count; i += plane )
            transform_range( &series, i, i + plane, true );
        return XRIF_NOERROR;
    }
    if( handle->m_omp_parallel > 0 && unpack && frame > 512 )
    {
        // Complete the spatial predictor before any temporal reads. Identical static schedules
        // keep each pixel on the same worker across frames without a barrier per frame.
        transform_range( &series, 0, frame, true );
        const size_t block = 512;
    #pragma omp parallel
        {
            for( size_t offset = frame; offset < count; offset += frame )
            {
    #pragma omp for schedule( static ) nowait
                for( size_t i = 0; i < frame; i += block )
                    transform_range( &series, offset + i, offset + ( frame - i < block ? frame : i + block ), true );
            }
        }
        return XRIF_NOERROR;
    }
#endif
    transform_range( &series, 0, count, unpack );
    return XRIF_NOERROR;
}
