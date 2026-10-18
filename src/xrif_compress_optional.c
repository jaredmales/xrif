/** \file xrif_compress_optional.c
 * \brief Preserve codec APIs when optional external backends are disabled.
 */

#include "xrif.h"

#if !XRIF_HAVE_ZLIB
/// Report the unavailable zlib backend without touching handle state.
xrif_error_t xrif_setup_zlib( xrif_t handle )
{
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Report the unavailable zlib backend without touching handle state.
xrif_error_t xrif_compress_zlib( xrif_t handle )
{
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Report the unavailable zlib backend without touching handle state.
xrif_error_t xrif_decompress_zlib( xrif_t handle )
{
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Disabled codecs have no library-owned native context to release.
xrif_error_t xrif_shutdown_zlib( xrif_t handle )
{
    return handle ? XRIF_NOERROR : XRIF_ERROR_NULLPTR;
}

/// No compression bound is available for a disabled codec.
size_t xrif_min_compressed_size_zlib( xrif_t handle )
{
    (void)handle;
    return 0;
}

/// Disabled-backend setters reject requests without changing metadata.
xrif_error_t xrif_set_zlib_level( xrif_t handle, xrif_int_t value )
{
    (void)value;
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Metadata remains readable even when the corresponding backend is disabled.
xrif_int_t xrif_zlib_level( xrif_t handle )
{
    return handle ? handle->m_zlib_level : XRIF_ERROR_NULLPTR;
}

/// Disabled-backend setters reject requests without changing metadata.
xrif_error_t xrif_set_zlib_strategy( xrif_t handle, xrif_int_t value )
{
    (void)value;
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Metadata remains readable even when the corresponding backend is disabled.
xrif_int_t xrif_zlib_strategy( xrif_t handle )
{
    return handle ? handle->m_zlib_strategy : XRIF_ERROR_NULLPTR;
}

/// A disabled backend never creates a native context.
z_stream *xrif_zlib_stream( xrif_t handle )
{
    (void)handle;
    return NULL;
}

#endif

#if !XRIF_HAVE_ZSTD
/// Report the unavailable zstd backend without touching handle state.
xrif_error_t xrif_setup_zstd( xrif_t handle )
{
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Report the unavailable zstd backend without touching handle state.
xrif_error_t xrif_compress_zstd( xrif_t handle )
{
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Report the unavailable zstd backend without touching handle state.
xrif_error_t xrif_decompress_zstd( xrif_t handle )
{
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Disabled codecs have no library-owned native context to release.
xrif_error_t xrif_shutdown_zstd( xrif_t handle )
{
    return handle ? XRIF_NOERROR : XRIF_ERROR_NULLPTR;
}

/// No compression bound is available for a disabled codec.
size_t xrif_min_compressed_size_zstd( xrif_t handle )
{
    (void)handle;
    return 0;
}

/// Disabled-backend setters reject requests without changing metadata.
xrif_error_t xrif_set_zstd_level( xrif_t handle, int32_t value )
{
    (void)value;
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Metadata remains readable even when the corresponding backend is disabled.
xrif_int_t xrif_zstd_level( xrif_t handle )
{
    return handle ? handle->m_zstd_level : XRIF_ERROR_NULLPTR;
}

/// A disabled backend never creates a native context.
ZSTD_CCtx *xrif_zstd_cctx( xrif_t handle )
{
    (void)handle;
    return NULL;
}

/// A disabled backend never creates a native context.
ZSTD_DCtx *xrif_zstd_dctx( xrif_t handle )
{
    (void)handle;
    return NULL;
}

#endif
