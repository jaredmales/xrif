/** \file xrif_size_internal.h
 * \brief Private checked geometry and buffer validation for the C implementation.
 */

#ifndef xrif_xrif_size_internal_h
#define xrif_xrif_size_internal_h

#include "xrif_internal.h"
#include <limits.h>
#include <stdint.h>

/// Derived counts in pixels and bytes, all representable by both uint64_t and size_t.
typedef struct
{
    size_t m_storage_frames; ///< Includes the reference only in the expanded transform geometry.
    size_t m_element_bytes;
    size_t m_plane_pixels;
    size_t m_frame_pixels;
    size_t m_total_pixels;
    size_t m_frame_bytes;
    size_t m_raw_bytes;
} xrif_geometry;

/// Multiply without exceeding the format's 64-bit or the host's addressable size.
/// Return zero without writing on overflow or a null result pointer.
static inline int xrif_size_multiply( size_t a, size_t b, size_t *result )
{
    if( result == NULL || a > UINT64_MAX || b > UINT64_MAX || ( b != 0 && ( a > SIZE_MAX / b || a > UINT64_MAX / b ) ) )
    {
        return 0;
    }
    *result = a * b;
    return 1;
}

/// Add without exceeding the format's 64-bit or the host's addressable size.
/// Return zero without writing on overflow or a null result pointer.
static inline int xrif_size_add( size_t a, size_t b, size_t *result )
{
    if( result == NULL || a > UINT64_MAX || b > UINT64_MAX || a > SIZE_MAX - b || a > UINT64_MAX - b )
    {
        return 0;
    }
    *result = a + b;
    return 1;
}

/// Validate a shape without allocating or depending on the chosen codec.
static inline xrif_error_t xrif_geometry_make( xrif_geometry   *geometry,
                                               xrif_dimension_t width,
                                               xrif_dimension_t height,
                                               xrif_dimension_t depth,
                                               xrif_dimension_t frames,
                                               xrif_int_t       type )
{
    if( geometry == NULL )
    {
        return XRIF_ERROR_NULLPTR;
    }
    if( width == 0 || height == 0 || depth == 0 || frames == 0 )
    {
        return XRIF_ERROR_INVALID_SIZE;
    }
    geometry->m_storage_frames = frames;
    geometry->m_element_bytes  = xrif_typesize( type );
    if( geometry->m_element_bytes == 0 )
    {
        return XRIF_ERROR_INVALID_TYPE;
    }
    if( !xrif_size_multiply( width, height, &geometry->m_plane_pixels ) ||
        !xrif_size_multiply( geometry->m_plane_pixels, depth, &geometry->m_frame_pixels ) ||
        !xrif_size_multiply( geometry->m_frame_pixels, frames, &geometry->m_total_pixels ) ||
        !xrif_size_multiply( geometry->m_frame_pixels, geometry->m_element_bytes, &geometry->m_frame_bytes ) ||
        !xrif_size_multiply( geometry->m_total_pixels, geometry->m_element_bytes, &geometry->m_raw_bytes ) )
    {
        return XRIF_ERROR_INVALID_SIZE;
    }
    return XRIF_NOERROR;
}

/// Validate current public metadata, including cached sizes used by transforms.
static inline xrif_error_t xrif_geometry_get( xrif_context handle, xrif_geometry *geometry )
{
    if( handle == NULL || geometry == NULL )
    {
        return XRIF_ERROR_NULLPTR;
    }
    if( !handle->m_width || !handle->m_height || !handle->m_depth || !handle->m_frames || !handle->m_type_code )
    {
        return XRIF_ERROR_NOT_SETUP;
    }
    xrif_error_t rv = xrif_geometry_make(
        geometry, handle->m_width, handle->m_height, handle->m_depth, handle->m_frames, handle->m_type_code );
    if( rv != XRIF_NOERROR )
    {
        return rv;
    }
    if( handle->m_data_size != geometry->m_element_bytes || handle->m_raw_size != geometry->m_raw_bytes )
    {
        return XRIF_ERROR_INVALID_SIZE;
    }
    return XRIF_NOERROR;
}

/// Identify the wider integer types without accepting floats of the same size.
static inline int xrif_wide_integer( xrif_context handle )
{
    return handle->m_type_code == XRIF_TYPECODE_INT32 || handle->m_type_code == XRIF_TYPECODE_UINT32 ||
           handle->m_type_code == XRIF_TYPECODE_INT64 || handle->m_type_code == XRIF_TYPECODE_UINT64;
}

/// Shorter stacks usually spend more bytes on the reference than they save in residuals.
static inline int xrif_mean_candidate( xrif_context handle )
{
    return handle->m_frames >= 16 && handle->m_reorder_method == XRIF_REORDER_BITPACK &&
           ( handle->m_type_code == XRIF_TYPECODE_INT16 || handle->m_type_code == XRIF_TYPECODE_UINT16 ||
             xrif_wide_integer( handle ) );
}

/// Both mean variants use exactly one additional frame for a series.
static inline int xrif_uses_mean( xrif_context handle )
{
    return handle->m_difference_method == XRIF_DIFFERENCE_MEAN ||
           handle->m_difference_method == XRIF_DIFFERENCE_MEAN_PAETH;
}

/// Include the stored reference in the working extent, leaving public dimensions unchanged.
static inline xrif_error_t xrif_expand_mean( xrif_context handle, xrif_geometry *geometry )
{
    if( !xrif_uses_mean( handle ) || handle->m_frames == 1 )
        return XRIF_NOERROR;
    if( handle->m_type_code != XRIF_TYPECODE_INT16 && handle->m_type_code != XRIF_TYPECODE_UINT16 &&
        !xrif_wide_integer( handle ) )
        return XRIF_ERROR_INVALID_TYPE;
    if( !xrif_size_add( geometry->m_storage_frames, 1, &geometry->m_storage_frames ) ||
        !xrif_size_add( geometry->m_total_pixels, geometry->m_frame_pixels, &geometry->m_total_pixels ) ||
        !xrif_size_add( geometry->m_raw_bytes, geometry->m_frame_bytes, &geometry->m_raw_bytes ) )
        return XRIF_ERROR_INVALID_SIZE;
    return XRIF_NOERROR;
}

/// Compute a particular reorder method's extent independently of the configured method.
/// Return zero for missing geometry, an unknown method or overflow.
static inline size_t xrif_reordered_bytes( const xrif_geometry *geometry, size_t frames, int method )
{
    if( geometry == NULL )
    {
        return 0;
    }
    if( method == XRIF_REORDER_NONE || method == XRIF_REORDER_BYTEPACK )
    {
        return geometry->m_raw_bytes;
    }
    if( method == XRIF_REORDER_BYTEPACK_RENIBBLE || method == XRIF_REORDER_BITPACK )
    {
        // Allow a final partial group after any verbatim reference frame.
        if( geometry->m_element_bytes == 4 || geometry->m_element_bytes == 8 )
        {
            size_t bytes;
            size_t tail = method == XRIF_REORDER_BITPACK ? 7 : 1;
            return xrif_size_add( geometry->m_raw_bytes, tail * geometry->m_element_bytes, &bytes ) ? bytes : 0;
        }
        size_t frame_bytes = geometry->m_frame_bytes;
        size_t padded_frames, bytes;
        if( method == XRIF_REORDER_BITPACK && frame_bytes < 16 )
        {
            frame_bytes = 16;
        }
        if( xrif_size_add( geometry->m_storage_frames, 1, &padded_frames ) &&
            xrif_size_multiply( frame_bytes, padded_frames, &bytes ) )
        {
            // The existing padding can leave a partial word on tiny frames. Only the new
            // MEAN format can enlarge that extent without changing historical layouts.
            if( method == XRIF_REORDER_BITPACK && geometry->m_storage_frames != frames )
            {
                size_t words = geometry->m_total_pixels / 16 + ( geometry->m_total_pixels % 16 != 0 );
                if( bytes / 32 < words && !xrif_size_multiply( words, 32, &bytes ) )
                    return 0;
            }
            return bytes;
        }
    }
    return 0;
}

/// Validate the byte extent before a raw-data transform; zero expected width accepts any type.
static inline xrif_error_t xrif_validate_raw( xrif_context handle, xrif_geometry *geometry, size_t element_bytes )
{
    xrif_error_t rv = xrif_geometry_get( handle, geometry );
    if( rv != XRIF_NOERROR )
    {
        return rv;
    }
    if( element_bytes != 0 && geometry->m_element_bytes != element_bytes )
    {
        return XRIF_ERROR_INVALID_TYPE;
    }
    if( handle->m_raw_buffer == NULL )
    {
        return XRIF_ERROR_NOT_SETUP;
    }
    return handle->m_raw_buffer_size < geometry->m_raw_bytes ? XRIF_ERROR_INSUFFICIENT_SIZE : XRIF_NOERROR;
}

/// Validate both transform buffers, including method padding, before forming pointers.
static inline xrif_error_t
xrif_validate_reorder( xrif_context handle, xrif_geometry *geometry, size_t element_bytes, int method )
{
    xrif_error_t rv = xrif_validate_raw( handle, geometry, element_bytes );
    if( rv != XRIF_NOERROR )
    {
        return rv;
    }
    rv = xrif_expand_mean( handle, geometry );
    if( rv != XRIF_NOERROR )
        return rv;
    if( handle->m_raw_buffer_size < geometry->m_raw_bytes )
        return XRIF_ERROR_INSUFFICIENT_SIZE;
    size_t bytes = xrif_reordered_bytes( geometry, handle->m_frames, method );
    if( bytes == 0 )
    {
        return XRIF_ERROR_INVALID_SIZE;
    }
    if( handle->m_reordered_buffer == NULL )
    {
        return XRIF_ERROR_NOT_SETUP;
    }
    return handle->m_reordered_buffer_size < bytes ? XRIF_ERROR_INSUFFICIENT_SIZE : XRIF_NOERROR;
}

/// Native bitpack layout after excluding any verbatim first frame.
typedef struct
{
    size_t m_prefix; ///< Bytes copied without packing.
    size_t m_pixels; ///< Samples in each bit plane.
    size_t m_bytes;  ///< Padded bytes following the prefix.
    size_t m_stride; ///< Distance between planes in 16-bit words.
} xrif_bitpack_layout;

/// Derive the BITPACK layout for 16-bit integer data.
/** Use a non-null context and its checked geometry. The serialized extent determines
 * the stride even when the actual buffers are larger. Discard the layout on error.
 *
 * \returns \ref XRIF_NOERROR for disjoint bit planes.
 * \returns \ref XRIF_ERROR_INVALID_SIZE for extent overflow or overlapping planes.
 *
 * \ingroup xrif_reorder_bitpack
 */
static inline xrif_error_t
xrif_bitpack_geometry( xrif_context handle, const xrif_geometry *geometry, xrif_bitpack_layout *layout )
{
    size_t bytes = xrif_reordered_bytes( geometry, handle->m_frames, XRIF_REORDER_BITPACK );
    if( !bytes )
        return XRIF_ERROR_INVALID_SIZE;
    const int prefix = handle->m_difference_method == XRIF_DIFFERENCE_FIRST ||
                       handle->m_difference_method == XRIF_DIFFERENCE_PREVIOUS0;
    layout->m_prefix   = prefix ? geometry->m_frame_bytes : 0;
    layout->m_pixels   = geometry->m_total_pixels - ( prefix ? geometry->m_frame_pixels : 0 );
    layout->m_bytes    = bytes - layout->m_prefix;
    layout->m_stride   = layout->m_bytes / 16 / sizeof( uint16_t );
    const size_t words = layout->m_pixels / 16 + ( layout->m_pixels % 16 != 0 );
    return layout->m_stride < words ? XRIF_ERROR_INVALID_SIZE : XRIF_NOERROR;
}

/// Validate both buffers and derive disjoint bit planes within the extent used by the codec.
/** The caller's allocation can be larger than the serialized image. Using that capacity
 * for the stride would place some high bits beyond the bytes supplied to the compressor.
 */
static inline xrif_error_t
xrif_validate_bitpack( xrif_context handle, xrif_geometry *geometry, xrif_bitpack_layout *layout )
{
    xrif_error_t rv = xrif_validate_reorder( handle, geometry, 2, XRIF_REORDER_BITPACK );
    if( rv != XRIF_NOERROR )
        return rv;
    return xrif_bitpack_geometry( handle, geometry, layout );
}

/// Validate the selected compressed buffer after checking the context and codec bound.
static inline xrif_error_t xrif_validate_payload( xrif_context handle, size_t bound, int decoding )
{
    char  *buffer   = handle->m_compress_on_raw ? handle->m_raw_buffer : handle->m_compressed_buffer;
    size_t capacity = handle->m_compress_on_raw ? handle->m_raw_buffer_size : handle->m_compressed_buffer_size;
    if( buffer == NULL )
    {
        return XRIF_ERROR_NOT_SETUP;
    }
    if( capacity < ( decoding ? handle->m_compressed_size : bound ) )
    {
        return XRIF_ERROR_INSUFFICIENT_SIZE;
    }
    if( decoding && handle->m_compressed_size == 0 )
    {
        return XRIF_ERROR_INVALID_SIZE;
    }
    return XRIF_NOERROR;
}

/// Validate source/destination storage for a codec using an already checked method bound.
static inline xrif_error_t
xrif_validate_codec( xrif_context handle, size_t reordered_bytes, size_t bound, int decoding )
{
    if( handle == NULL )
    {
        return XRIF_ERROR_NULLPTR;
    }
    if( reordered_bytes == 0 || ( !decoding && bound == 0 ) )
    {
        return XRIF_ERROR_INVALID_SIZE;
    }
    if( handle->m_reordered_buffer == NULL )
        return XRIF_ERROR_NOT_SETUP;
    xrif_error_t rv = xrif_validate_payload( handle, bound, decoding );
    if( rv == XRIF_ERROR_NOT_SETUP )
        return rv;
    return handle->m_reordered_buffer_size < reordered_bytes ? XRIF_ERROR_INSUFFICIENT_SIZE : rv;
}

#endif
