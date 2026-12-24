/** \file xrif_compress_optional.c
 * \brief Preserve codec APIs when optional external backends are disabled.
 */

#include "xrif_internal.h"

#if !XRIF_HAVE_ZLIB
/// Report the unavailable zlib backend without touching handle state.
xrif_error_t xrif_impl_setup_zlib( xrif_context handle )
{
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Report the unavailable zlib backend without touching handle state.
xrif_error_t xrif_impl_compress_zlib( xrif_context handle )
{
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Report the unavailable zlib backend without touching handle state.
xrif_error_t xrif_impl_decompress_zlib( xrif_context handle )
{
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Disabled codecs have no library-owned native context to release.
xrif_error_t xrif_impl_shutdown_zlib( xrif_context handle )
{
    return handle ? XRIF_NOERROR : XRIF_ERROR_NULLPTR;
}

/// No compression bound is available for a disabled codec.
size_t xrif_impl_min_compressed_size_zlib( xrif_context handle )
{
    (void)handle;
    return 0;
}

/// Disabled-backend setters reject requests without changing metadata.
xrif_error_t xrif_impl_set_zlib_level( xrif_context handle, xrif_int_t value )
{
    (void)value;
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Metadata remains readable even when the corresponding backend is disabled.
xrif_int_t xrif_impl_zlib_level( xrif_context handle )
{
    return handle ? handle->m_zlib_level : XRIF_ERROR_NULLPTR;
}

/// Disabled-backend setters reject requests without changing metadata.
xrif_error_t xrif_impl_set_zlib_strategy( xrif_context handle, xrif_int_t value )
{
    (void)value;
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Metadata remains readable even when the corresponding backend is disabled.
xrif_int_t xrif_impl_zlib_strategy( xrif_context handle )
{
    return handle ? handle->m_zlib_strategy : XRIF_ERROR_NULLPTR;
}

/// A disabled backend never creates a native context.
z_stream *xrif_impl_zlib_stream( xrif_context handle )
{
    (void)handle;
    return NULL;
}

#endif

#if !XRIF_HAVE_ZSTD
/// Report the unavailable zstd backend without touching handle state.
xrif_error_t xrif_impl_setup_zstd( xrif_context handle )
{
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Report the unavailable zstd backend without touching handle state.
xrif_error_t xrif_impl_compress_zstd( xrif_context handle )
{
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Report the unavailable zstd backend without touching handle state.
xrif_error_t xrif_impl_decompress_zstd( xrif_context handle )
{
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Disabled codecs have no library-owned native context to release.
xrif_error_t xrif_impl_shutdown_zstd( xrif_context handle )
{
    return handle ? XRIF_NOERROR : XRIF_ERROR_NULLPTR;
}

/// No compression bound is available for a disabled codec.
size_t xrif_impl_min_compressed_size_zstd( xrif_context handle )
{
    (void)handle;
    return 0;
}

/// Disabled-backend setters reject requests without changing metadata.
xrif_error_t xrif_impl_set_zstd_level( xrif_context handle, int32_t value )
{
    (void)value;
    return handle ? XRIF_ERROR_NOTIMPL : XRIF_ERROR_NULLPTR;
}

/// Metadata remains readable even when the corresponding backend is disabled.
xrif_int_t xrif_impl_zstd_level( xrif_context handle )
{
    return handle ? handle->m_zstd_level : XRIF_ERROR_NULLPTR;
}

/// A disabled backend never creates a native context.
ZSTD_CCtx *xrif_impl_zstd_cctx( xrif_context handle )
{
    (void)handle;
    return NULL;
}

/// A disabled backend never creates a native context.
ZSTD_DCtx *xrif_impl_zstd_dctx( xrif_context handle )
{
    (void)handle;
    return NULL;
}

#endif
