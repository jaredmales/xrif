/** \file xrif_difference_mean.c
 * \brief Temporal mean differencing for signed and unsigned 16-bit image series.
 * \ingroup xrif_files
 */
#include "xrif_size_internal.h"
#include "xrif_mean_kernels.h"

#ifndef XRIF_NO_OMP
    #include <omp.h>
#endif

/// Subtract or restore the reference in unsigned arithmetic, including signed wraparound.
static void apply_reference( uint16_t *pixels, size_t frame, uint32_t frames, int parallel, int inverse )
{
    const uint16_t *reference = pixels + frame * frames;
#ifndef XRIF_NO_OMP
    #pragma omp parallel for if( parallel ) schedule( static )
#else
    (void)parallel;
#endif
    for( size_t f = 0; f < frames; ++f )
    {
        uint16_t *row = pixels + f * frame;
        for( size_t i = 0; i < frame; ++i )
            row[i] = inverse ? row[i] + reference[i] : row[i] - reference[i];
    }
}

xrif_error_t xrif_mean_transform( xrif_context handle, int inverse, int packed )
{
    if( !handle )
        return XRIF_ERROR_NULLPTR;
    if( handle->m_difference_method != XRIF_DIFFERENCE_MEAN )
        return XRIF_ERROR_INVALIDCONFIG;
    if( handle->m_frames == 1 )
        return inverse ? xrif_impl_undifference_pixelL( handle ) : xrif_impl_difference_pixelL( handle );

    if( xrif_wide_integer( handle ) )
        return xrif_wide_mean( handle, inverse );

    xrif_geometry       geometry;
    xrif_bitpack_layout layout;
    xrif_error_t        rv;
    if( packed )
        rv = xrif_validate_bitpack( handle, &geometry, &layout );
    else
    {
        rv = xrif_validate_raw( handle, &geometry, 2 );
        if( !rv )
            rv = xrif_expand_mean( handle, &geometry );
    }
    if( rv )
        return rv;
    if( handle->m_raw_buffer_size < geometry.m_raw_bytes )
        return XRIF_ERROR_INSUFFICIENT_SIZE;

    // A local view borrows just the last frame. No registry slot or codec ownership is transferred.
    xrif_handle ref         = *handle;
    ref.m_frames            = 1;
    ref.m_difference_method = XRIF_DIFFERENCE_PIXELL;
    ref.m_raw_buffer += handle->m_raw_size;
    ref.m_raw_buffer_size = ref.m_raw_size = geometry.m_frame_bytes;
    ref.m_own_raw                          = 0;
    const size_t   frame                   = geometry.m_frame_pixels;
    const uint32_t frames                  = handle->m_frames;
    int            workers                 = 1;
#ifndef XRIF_NO_OMP
    if( handle->m_omp_parallel )
        workers = omp_get_max_threads();
#endif
    bitpack_series series = {
        .m_raw = (uint16_t *)handle->m_raw_buffer, .m_frame = frame, .m_plain = true, .m_vector = have_avx2() };
    if( packed )
    {
        series.m_packed = (unsigned char *)handle->m_reordered_buffer;
        series.m_stride = sizeof( uint16_t ) * layout.m_stride;
        if( inverse )
            mean_range( series, frame * frames, 0, frame, true );
        else
            clear_bitpack_padding( series.m_packed, layout.m_pixels, series.m_stride, layout.m_bytes );
    }

    if( inverse )
    {
        rv = xrif_impl_undifference_pixelL( &ref );
        if( rv )
            return rv;
        if( packed )
            mean_frames( series, frames, workers, true );
        else
            apply_reference( series.m_raw, frame, frames, handle->m_omp_parallel, 1 );
        return XRIF_NOERROR;
    }

    mean_selection selected = select_frames( frames, handle->m_mean_size, handle->m_type_code == XRIF_TYPECODE_UINT16 );
    mean_tiles( series, frames, workers, false, selected );
    if( !packed )
        apply_reference( series.m_raw, frame, frames, handle->m_omp_parallel, 0 );
    rv = xrif_impl_difference_pixelL( &ref );
    if( !rv && packed )
        mean_range( series, frame * frames, 0, frame, false );
    return rv;
}

/// Perform mean differencing on a configured 16-bit cube.
xrif_error_t xrif_impl_difference_mean( xrif_context handle )
{
    return xrif_mean_transform( handle, 0, 0 );
}

/// Undo mean differencing on a configured 16-bit cube.
xrif_error_t xrif_impl_undifference_mean( xrif_context handle )
{
    return xrif_mean_transform( handle, 1, 0 );
}
