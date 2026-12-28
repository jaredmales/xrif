/** \file xrif_compress_rice.c
 * \brief Perform Rice compression and decompression for signed and unsigned 16-bit integers.
 */
#include "xrif_size_internal.h"
#include "optimized_ricecomp.h"
#include <stdlib.h>
#include <string.h>
#ifndef XRIF_NO_OMP
    #include <omp.h>
#endif

enum
{
    chunk_pixels = 65536,
    slot_bytes   = 2 + 2 * chunk_pixels + chunk_pixels / 64
};

/// Check the configuration and derive the maximum payload including four bytes per chunk.
static xrif_error_t layout( xrif_context handle, xrif_geometry *geometry, size_t *chunks, size_t *bound )
{
    xrif_error_t rv = xrif_geometry_get( handle, geometry );
    if( rv != XRIF_NOERROR )
        return rv;
    if( handle->m_difference_method != XRIF_DIFFERENCE_NONE || handle->m_reorder_method != XRIF_REORDER_NONE )
        return XRIF_ERROR_INVALIDCONFIG;
    if( handle->m_type_code != XRIF_TYPECODE_INT16 && handle->m_type_code != XRIF_TYPECODE_UINT16 )
        return XRIF_ERROR_INVALID_TYPE;

    size_t n = geometry->m_total_pixels;
    *chunks  = 1 + ( n - 1 ) / chunk_pixels;
    // A chunk contains a multiple of 64 samples except possibly the last one.
    size_t overhead = 6 * *chunks + 1 + ( n - 1 ) / 64;
    if( !xrif_size_add( geometry->m_raw_bytes, overhead, bound ) || *bound > PTRDIFF_MAX )
        return XRIF_ERROR_INVALID_SIZE;
    return XRIF_NOERROR;
}

size_t xrif_rice_bound( xrif_context handle )
{
    xrif_geometry geometry;
    size_t        chunks, bound;
    return layout( handle, &geometry, &chunks, &bound ) == XRIF_NOERROR ? bound : 0;
}

/// Return the number of samples in a valid chunk, including a possible short tail.
static inline int count( size_t pixels, size_t i )
{
    size_t left = pixels - i * chunk_pixels;
    return left < chunk_pixels ? (int)left : chunk_pixels;
}

/// Return the maximum stream length for one chunk.
static inline int capacity( int n )
{
    return 2 + 2 * n + ( n + 63 ) / 64;
}

/// Encode into disjoint slots before compacting in input order. The scratch buffer may be the payload
/// only when the input occupies separate storage, in which case compaction must run from left to right.
static size_t
encode( const char *input, size_t pixels, char *payload, char *scratch, size_t chunks, size_t *offset, int workers )
{
    size_t directory = 4 * chunks;
    size_t cursor    = directory;
    if( workers == 1 )
    {
        char *dst = input == payload ? scratch : payload;
        for( size_t i = 0; i < chunks; ++i )
        {
            int n = count( pixels, i );
            int len =
                xrif_rice16_encode( input + i * ( 2 * chunk_pixels ), n, (unsigned char *)dst + cursor, capacity( n ) );
            if( len <= 0 )
                return 0;
            xrif_header_put( dst, 4 * i, 4, len );
            cursor += len;
        }
        if( dst != payload )
            memcpy( payload, dst, cursor );
        return cursor;
    }

#ifndef XRIF_NO_OMP
    #pragma omp parallel for num_threads( workers ) schedule( static )
#endif
    for( size_t i = 0; i < chunks; ++i )
    {
        int            n    = count( pixels, i );
        unsigned char *slot = (unsigned char *)scratch + directory + i * slot_bytes;
        int            len  = xrif_rice16_encode( input + i * ( 2 * chunk_pixels ), n, slot, capacity( n ) );
        offset[i]           = len > 0 ? (size_t)len : 0;
    }
    // All reads of the input must finish before the directory can overwrite raw pixels.
    for( size_t i = 0; i < chunks; ++i )
    {
        size_t len = offset[i];
        if( !len )
            return 0;
        xrif_header_put( payload, 4 * i, 4, len );
        offset[i] = cursor;
        cursor += len;
    }
    offset[chunks] = cursor;
#ifndef XRIF_NO_OMP
    #pragma omp parallel for if( payload != scratch ) num_threads( workers ) schedule( static )
#endif
    for( size_t i = 0; i < chunks; ++i )
        memmove( payload + offset[i], scratch + directory + i * slot_bytes, offset[i + 1] - offset[i] );
    return cursor;
}

/// Validate every length before dispatching independent bounded decoders.
static xrif_error_t
decode( const char *payload, size_t bytes, char *output, size_t pixels, size_t chunks, size_t *offset, int workers )
{
    size_t cursor = 4 * chunks;
    if( bytes < cursor )
        return XRIF_ERROR_INVALID_SIZE;
    for( size_t i = 0; i < chunks; ++i )
    {
        size_t len = xrif_header_get( payload, 4 * i, 4, 0 );
        int    n   = count( pixels, i );
        if( len < (size_t)( 2 + ( n + 63 ) / 64 ) || len > (size_t)capacity( n ) || len > bytes - cursor )
            return XRIF_ERROR_INVALID_SIZE;
        offset[i] = cursor;
        cursor += len;
    }
    if( cursor != bytes )
        return XRIF_ERROR_INVALID_SIZE;
    offset[chunks] = cursor;
    int failed     = 0;
#ifndef XRIF_NO_OMP
    #pragma omp parallel for if( workers > 1 ) num_threads( workers ) schedule( static ) reduction( | : failed )
#else
    (void)workers;
#endif
    for( size_t i = 0; i < chunks; ++i )
        failed |= xrif_rice16_decode( (const unsigned char *)payload + offset[i],
                                      (int)( offset[i + 1] - offset[i] ),
                                      output + i * ( 2 * chunk_pixels ),
                                      count( pixels, i ) );
    return failed ? XRIF_ERROR_LIBERR : XRIF_NOERROR;
}

xrif_error_t xrif_rice_transfer( xrif_context handle, int decoding, int full )
{
    xrif_geometry geometry;
    size_t        chunks, bound;
    xrif_error_t  rv = layout( handle, &geometry, &chunks, &bound );
    if( rv != XRIF_NOERROR )
        return rv;
    const int on_raw  = handle->m_compress_on_raw;
    char     *payload = on_raw ? handle->m_raw_buffer : handle->m_compressed_buffer;
    char     *work    = handle->m_reordered_buffer;
    if( full && !on_raw )
        rv = xrif_validate_payload( handle, bound, decoding );
    else
        rv = xrif_validate_codec( handle, bound, bound, decoding );
    if( rv != XRIF_NOERROR )
        return rv;
    if( decoding && handle->m_compressed_size > bound )
        return XRIF_ERROR_INVALID_SIZE;

    int workers = 1;
#ifndef XRIF_NO_OMP
    if( handle->m_omp_parallel )
        workers = omp_get_max_threads();
    if( (size_t)workers > chunks )
        workers = (int)chunks;
#endif
    // The number of chunks is bounded by the checked byte extent divided by 131072, rounded up.
    size_t  small[65];
    size_t *offset = chunks <= 64 ? small : malloc( ( chunks + 1 ) * sizeof( *offset ) );
    if( !offset )
        return XRIF_ERROR_MALLOC;
    if( decoding )
    {
        char *output = full && !on_raw ? handle->m_raw_buffer : work;
        rv = decode( payload, handle->m_compressed_size, output, geometry.m_total_pixels, chunks, offset, workers );
        if( rv == XRIF_NOERROR && full && on_raw )
        {
#ifndef XRIF_NO_OMP
    #pragma omp parallel for if( workers > 1 ) num_threads( workers ) schedule( static )
#endif
            for( size_t i = 0; i < chunks; ++i )
            {
                size_t pos = i * ( 2 * chunk_pixels );
                memcpy( payload + pos, work + pos, 2 * count( geometry.m_total_pixels, i ) );
            }
        }
    }
    else
    {
        const char *input         = full ? handle->m_raw_buffer : work;
        char       *scratch       = full && work && handle->m_reordered_buffer_size >= bound ? work : payload;
        handle->m_compressed_size = encode( input, geometry.m_total_pixels, payload, scratch, chunks, offset, workers );
        if( !handle->m_compressed_size )
            rv = XRIF_ERROR_FAILURE;
    }
    if( offset != small )
        free( offset );
    return rv;
}
