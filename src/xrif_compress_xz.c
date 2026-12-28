/** \file xrif_compress_xz.c
 * \brief Compress and decompress XRIF data with liblzma.
 */
#include "xrif_internal.h"
#include "xrif_size_internal.h"
#include <lzma.h>

size_t xrif_xz_bound( xrif_context handle )
{
    size_t bytes = xrif_impl_min_reordered_size( handle );
    return bytes ? lzma_stream_buffer_bound( bytes ) : 0;
}

xrif_error_t xrif_xz_transfer( xrif_context handle, int decoding )
{
    size_t       bytes  = xrif_impl_min_reordered_size( handle );
    size_t       bound  = decoding ? 0 : xrif_xz_bound( handle );
    xrif_error_t status = xrif_validate_codec( handle, bytes, bound, decoding );
    if( status )
        return status;

    uint8_t *payload = (uint8_t *)( handle->m_compress_on_raw ? handle->m_raw_buffer : handle->m_compressed_buffer );
    uint8_t *pixels  = (uint8_t *)handle->m_reordered_buffer;
    size_t   out     = 0;
    if( !decoding )
    {
        lzma_ret result = lzma_easy_buffer_encode( 1, LZMA_CHECK_CRC64, NULL, pixels, bytes, payload, &out, bound );
        handle->m_compressed_size = result == LZMA_OK ? out : 0;
        return result == LZMA_OK ? XRIF_NOERROR : XRIF_ERROR_LIBERR;
    }

    // Bound the dictionary independently of the output size declared by an untrusted file.
    uint64_t limit = 64u * 1024 * 1024;
    size_t   in    = 0;
    if( lzma_stream_buffer_decode( &limit, 0, NULL, payload, &in, handle->m_compressed_size, pixels, &out, bytes ) !=
        LZMA_OK )
        return XRIF_ERROR_LIBERR;
    return in == handle->m_compressed_size && out == bytes ? XRIF_NOERROR : XRIF_ERROR_INVALID_SIZE;
}
