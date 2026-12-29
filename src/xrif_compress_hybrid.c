/** \file xrif_compress_hybrid.c
 * \brief Hybrid compression of signed and unsigned 16-bit BITPACK data.
 */
#include "xrif_size_internal.h"

#if XRIF_HAVE_ZLIB && XRIF_HAVE_ZSTD
    #include <string.h>
    #include <zlib.h>
    #include <zstd.h>
    #include <zstd_errors.h>
    #ifdef XRIF_PROFILE_HYBRID
        #include "hybrid_profile.h"
        #define HYBRID_TRACE( call ) call
    #else
        #define HYBRID_TRACE( call ) ( (void)0 )
    #endif
    #ifndef XRIF_NO_OMP
        #include <omp.h>
    #endif

enum
{
    planes    = 16,
    directory = planes * sizeof( uint64_t )
};

/// Check the BITPACK geometry before allocation or access to the length directory.
static int hybrid_layout( xrif_context handle, xrif_bitpack_layout *layout, size_t *bound )
{
    xrif_geometry geometry;
    int           rv = xrif_geometry_get( handle, &geometry );
    if( rv != XRIF_NOERROR )
        return rv;
    if( handle->m_reorder_method != XRIF_REORDER_BITPACK ||
        ( handle->m_type_code != XRIF_TYPECODE_INT16 && handle->m_type_code != XRIF_TYPECODE_UINT16 ) )
        return XRIF_ERROR_INVALIDCONFIG;
    rv = xrif_expand_mean( handle, &geometry );
    if( rv != XRIF_NOERROR )
        return rv;
    rv = xrif_bitpack_geometry( handle, &geometry, layout );
    if( rv != XRIF_NOERROR || !xrif_size_add( layout->m_prefix + layout->m_bytes, directory, bound ) ||
        *bound > PTRDIFF_MAX )
        return XRIF_ERROR_INVALID_SIZE;
    return XRIF_NOERROR;
}

size_t xrif_hybrid_bound( xrif_context handle )
{
    xrif_bitpack_layout layout;
    size_t              bound;
    return hybrid_layout( handle, &layout, &bound ) == XRIF_NOERROR ? bound : 0;
}

/// Encode or decode one independent zlib stream. A full encode slot signals literal storage.
static int zlib_plane( int decoding, const char *input, size_t bytes, char *output, size_t stride, size_t *written )
{
    z_stream stream = { 0 };
    HYBRID_TRACE( profile_zlib_start() );
    int      init   = decoding ? inflateInit( &stream )
                               : deflateInit2( &stream, 6, Z_DEFLATED, XRIF_ZLIB_WINDOWBITS, XRIF_ZLIB_MEMLEVEL, Z_RLE );
    if( init != Z_OK )
        return XRIF_ERROR_LIBERR;
    HYBRID_TRACE( profile_zlib_ready() );
    int rv = xrif_zlib_transfer( &stream, input, bytes, output, stride, decoding, written );
    HYBRID_TRACE( profile_zlib_done() );
    if( decoding )
        inflateEnd( &stream );
    else
    {
        deflateEnd( &stream );
        if( rv == XRIF_ERROR_INSUFFICIENT_SIZE )
        {
            *written = stride;
            return XRIF_NOERROR;
        }
    }
    return rv;
}

/// Check for a noisy plane before spending a full zlib pass on it.
/** Require agreement across local histograms because a whole-plane histogram
 * can hide structure. Keep compressing when padding alone could save appreciable space.
 */
static int store_plane( const char *input, size_t stride, size_t pixels )
{
    enum
    {
        samples        = 8,
        window         = 32 * 1024,
        excess_percent = 18
    };
    if( stride < samples * window || stride - pixels / 8 > stride / 128 )
        return 0;
    const size_t         step  = stride / samples;
    const unsigned char *start = (const unsigned char *)input + ( step - window ) / 2;
    for( int i = 0; i < samples; ++i )
        if( !xrif_zlib_store_sample( start + i * step, window, excess_percent ) )
            return 0;
    return 1;
}

/// Write into an independent stride-sized slot. Literal planes are copied once during compaction.
static int encode_plane( int plane, const char *input, size_t stride, size_t pixels, char *output, size_t *size )
{
    *size = stride;
    if( !stride || ( plane >= 1 && plane <= 3 ) )
        return XRIF_NOERROR;
    if( plane < 10 )
    {
        int store = store_plane( input, stride, pixels );
        HYBRID_TRACE( profile_sampled( store ) );
        if( store )
            return XRIF_NOERROR;
        return zlib_plane( 0, input, stride, output, stride, size );
    }
    size_t n = ZSTD_compress( output, stride, input, stride, -1 );
    if( ZSTD_isError( n ) )
        return ZSTD_getErrorCode( n ) == ZSTD_error_dstSize_tooSmall ? XRIF_NOERROR : XRIF_ERROR_LIBERR;
    *size = n;
    return XRIF_NOERROR;
}

/// Decode one validated slice, requiring exact input consumption and output length.
static int decode_plane( int plane, const char *input, size_t size, char *output, size_t stride )
{
    if( size == stride )
    {
        memcpy( output, input, stride );
        return XRIF_NOERROR;
    }
    size_t n;
    if( plane < 10 )
        return zlib_plane( 1, input, size, output, stride, &n );
    if( ZSTD_findFrameCompressedSize( input, size ) != size )
        return XRIF_ERROR_LIBERR;
    n = ZSTD_decompress( output, stride, input, size );
    if( ZSTD_isError( n ) )
        return XRIF_ERROR_LIBERR;
    return n == stride ? XRIF_NOERROR : XRIF_ERROR_INVALID_SIZE;
}

xrif_error_t xrif_hybrid_transfer( xrif_context handle, int decoding )
{
    xrif_bitpack_layout layout;
    size_t              bound;
    int                 rv = hybrid_layout( handle, &layout, &bound );
    if( rv != XRIF_NOERROR )
        return rv;
    if( handle->m_compress_direction != ( decoding ? XRIF_DIRECTION_DECOMPRESS : XRIF_DIRECTION_COMPRESS ) )
        return XRIF_ERROR_INVALIDCONFIG;
    rv = xrif_validate_codec( handle, bound - directory, bound, decoding );
    if( rv != XRIF_NOERROR )
        return rv;

    char        *payload = handle->m_compress_on_raw ? handle->m_raw_buffer : handle->m_compressed_buffer;
    char        *packed  = handle->m_reordered_buffer;
    const size_t stride  = layout.m_stride * sizeof( uint16_t );
    const size_t tail    = layout.m_bytes - planes * stride;
    HYBRID_TRACE( profile_begin( decoding, packed + layout.m_prefix, stride ) );
    size_t       offset[planes], size[planes];
    size_t       cursor = directory + layout.m_prefix;
    if( decoding )
    {
        // Leave the verbatim prefix and trailing padding outside the variable-length region.
        if( handle->m_compressed_size < cursor + tail || handle->m_compressed_size > bound )
            return XRIF_ERROR_INVALID_SIZE;
        const size_t end = handle->m_compressed_size - tail;
        for( int i = 0; i < planes; ++i )
        {
            uint64_t n = xrif_header_get( payload, i * 8, 8, 0 );
            if( n > stride || n > end - cursor || ( stride && !n ) || ( i >= 1 && i <= 3 && n != stride ) )
                return XRIF_ERROR_INVALID_SIZE;
            offset[i] = cursor;
            size[i]   = (size_t)n;
            cursor += size[i];
        }
        if( cursor != end )
            return XRIF_ERROR_INVALID_SIZE;
    }
    else
        handle->m_compressed_size = 0;

    // Start the expensive middle planes early. Each job still owns its wire-order slot.
    static const int order[planes] = { 6, 7, 5, 0, 8, 4, 9, 1, 2, 3, 10, 11, 12, 13, 14, 15 };
    int              status[planes];
    int              workers = 1;
    #ifndef XRIF_NO_OMP
    if( handle->m_omp_parallel )
        workers = omp_get_max_threads();
    if( workers > planes )
        workers = planes;
        #pragma omp parallel for if( workers > 1 ) num_threads( workers ) schedule( dynamic, 1 )
    #endif
    for( int job = 0; job < planes; ++job )
    {
        int   i     = workers > 1 ? order[job] : job;
        char *plane = packed + layout.m_prefix + i * stride;
        HYBRID_TRACE( profile_plane( i ) );
        if( decoding )
            status[i] = decode_plane( i, payload + offset[i], size[i], plane, stride );
        else
            status[i] = encode_plane( i, plane, stride, layout.m_pixels, payload + cursor + i * stride, &size[i] );
        HYBRID_TRACE( profile_finish( size[i] ) );
    }
    for( int i = 0; i < planes; ++i )
        if( status[i] != XRIF_NOERROR )
            return status[i];

    HYBRID_TRACE( profile_assembly() );
    char *padding = packed + layout.m_prefix + planes * stride;
    if( decoding )
    {
        memcpy( packed, payload + directory, layout.m_prefix );
        memcpy( padding, payload + cursor, tail );
    }
    else
    {
        memcpy( payload + directory, packed, layout.m_prefix );
        // No plane expands, so moving a slot left cannot overwrite a later slot.
        for( int i = 0; i < planes; ++i )
        {
            xrif_header_put( payload, i * 8, 8, size[i] );
            size_t position = layout.m_prefix + i * stride;
            if( size[i] == stride )
                memcpy( payload + cursor, packed + position, stride );
            else
                memmove( payload + cursor, payload + directory + position, size[i] );
            cursor += size[i];
        }
        memcpy( payload + cursor, padding, tail );
        handle->m_compressed_size = cursor + tail;
    }
    HYBRID_TRACE( profile_end() );
    return XRIF_NOERROR;
}
#else
size_t xrif_hybrid_bound( xrif_context handle )
{
    (void)handle;
    return 0;
}

xrif_error_t xrif_hybrid_transfer( xrif_context handle, int decoding )
{
    (void)handle;
    (void)decoding;
    return XRIF_ERROR_NOTIMPL;
}
#endif
