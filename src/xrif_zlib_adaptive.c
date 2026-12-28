/** \file xrif_zlib_adaptive.c
 * \brief Adaptive block compression for zlib streams.
 * \ingroup compress_zlib
 */

#include "xrif_internal.h"
#include <stddef.h>
#include <zlib.h>
#include <stdlib.h>
#include <string.h>
#ifndef XRIF_NO_OMP
    #include <omp.h>
#endif

enum
{
    block_bytes = 256 * 1024,
    // An exhausted workspace triggers a retry with the ordinary encoder.
    scratch_bytes = block_bytes + block_bytes / 8,
    pair_limit    = 32760 * 102 / 100
};

/// Estimate whether a block is better stored than run-length encoded.
/** Sample 256 short spans. Among 4096 uniformly distributed bytes the expected
 * number of equal pairs is 4096 * 4095 / (2 * 256) = 32760. Allow 2% excess.
 * Also check for runs, since repeated strings can have a uniform histogram.
 */
static int store_block( const Bytef *input, size_t bytes )
{
    if( bytes < 8192 )
        return 0;
    unsigned     counts[256] = { 0 };
    unsigned     pairs       = 0;
    const size_t step        = bytes / 256;
    for( unsigned i = 0; i < 256; ++i )
    {
        const Bytef *span = input + i * step + ( 37 * i ) % ( step - 15 );
        unsigned     run  = 1;
        for( unsigned j = 0; j < 16; ++j )
        {
            run = j && span[j] == span[j - 1] ? run + 1 : 1;
            pairs += counts[span[j]]++;
            if( run >= 4 || pairs > pair_limit )
                return 0;
        }
    }
    return 1;
}

/// Encode one independent, byte-aligned DEFLATE fragment, returning zero on failure.
/** The caller supplies a zero-initialized or previously used worker stream.
 * Nonfinal fragments end with an empty stored block. Only the last sets BFINAL.
 */
static size_t deflate_block( z_stream *stream, int level, const Bytef *input, uInt bytes, Bytef *output, int last )
{
    if( !stream->state )
    {
        if( deflateInit2( stream, level, Z_DEFLATED, -XRIF_ZLIB_WINDOWBITS, XRIF_ZLIB_MEMLEVEL, Z_RLE ) != Z_OK )
            return 0;
    }
    else if( deflateReset( stream ) != Z_OK )
        return 0;
    stream->next_in   = (Bytef *)input;
    stream->avail_in  = bytes;
    stream->next_out  = output;
    stream->avail_out = scratch_bytes;
    int rv            = deflate( stream, last ? Z_FINISH : Z_SYNC_FLUSH );
    if( rv != ( last ? Z_STREAM_END : Z_OK ) || stream->avail_in || !stream->avail_out )
        return 0;
    return scratch_bytes - stream->avail_out;
}

size_t xrif_zlib_adaptive_encode( xrif_context handle, size_t bytes, unsigned char *output, size_t capacity )
{
    if( bytes < block_bytes || !handle->m_zlib_level || handle->m_zlib_strategy != Z_RLE || capacity < 6 )
        return 0;

    const Bytef *input   = (const Bytef *)handle->m_reordered_buffer;
    const size_t blocks  = 1 + ( bytes - 1 ) / block_bytes;
    size_t       written = 2;
    uLong        sum     = 1;
    int          failed  = 0;
    // RFC 1950, DEFLATE with a 32 KiB window, no dictionary, fastest compression.
    output[0] = 0x78;
    output[1] = 0x01;

#ifndef XRIF_NO_OMP
    int workers = handle->m_omp_parallel ? omp_get_max_threads() : 1;
    if( (size_t)workers > blocks )
        workers = (int)blocks;
    #pragma omp parallel if( workers > 1 ) num_threads( workers )
#endif
    {
        z_stream streams[2] = { 0 };
        Bytef   *scratch    = malloc( scratch_bytes );
#ifndef XRIF_NO_OMP
    #pragma omp for ordered schedule( dynamic, 1 )
#endif
        for( size_t i = 0; i < blocks; ++i )
        {
            const size_t offset = i * block_bytes;
            const Bytef *src    = input + offset;
            uInt         n      = bytes - offset < block_bytes ? (uInt)( bytes - offset ) : block_bytes;
            int          store  = store_block( src, n );
            size_t       size =
                scratch ? deflate_block(
                              &streams[store], store ? 0 : handle->m_zlib_level, src, n, scratch, i + 1 == blocks )
                              : 0;
            uLong check = adler32( 1, src, n );

            // Only the assembly step shares state. Reserve four bytes for the combined Adler-32.
#ifndef XRIF_NO_OMP
    #pragma omp ordered
#endif
            {
                if( !size || size > capacity - 4 - written )
                    failed = 1;
                if( !failed )
                {
                    memcpy( output + written, scratch, size );
                    written += size;
                    sum = adler32_combine( sum, check, n );
                }
            }
        }
        for( unsigned j = 0; j < 2; ++j )
        {
            if( streams[j].state )
            {
                // Discard the unfinished stream following a nonfinal sync flush.
                deflateReset( &streams[j] );
                deflateEnd( &streams[j] );
            }
        }
        free( scratch );
    }
    if( failed )
        return 0;
    for( int shift = 24; shift >= 0; shift -= 8 )
        output[written++] = (Bytef)( sum >> shift );
    return written;
}
