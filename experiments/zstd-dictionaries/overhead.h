/** \file overhead.h
 * \brief Account for bytes in ordinary XRIF/Zstandard records produced by measure.c.
 */
#ifndef xrif_experiment_overhead_h
#define xrif_experiment_overhead_h

#include <common/huf.h>
#include <common/fse.h>

/// Serialized byte counts. Stream end bits are a subset of the literal and sequence bytes.
typedef struct
{
    size_t m_frame, m_block, m_literal_header, m_jump, m_sequence_header;
    size_t m_huffman, m_fse[3], m_single_symbol;
    size_t m_raw, m_literals, m_sequences, m_end_bits;
    size_t m_prefix; ///< Consecutive raw bytes at the start, already included in m_raw.
} wire_bytes;

/// Read a little-endian field from a known-length section.
static uint64_t field( const unsigned char *p, size_t available, size_t n )
{
    CHECK( n <= available && n <= sizeof( uint64_t ) );
    uint64_t value = 0;
    for( size_t i = 0; i < n; i++ )
        value |= (uint64_t)p[i] << ( 8 * i );
    return value;
}

/// Count the stop bit and unused high bits in a backward-read entropy stream.
static unsigned end_bits( unsigned char last )
{
    CHECK( last );
    unsigned bits = 1;
    while( !( last & 128 ) )
    {
        last <<= 1;
        ++bits;
    }
    return bits;
}

/// Count a Huffman tree, optional four-stream jump table and coded literals.
static void huffman( wire_bytes *b, const unsigned char *p, size_t n, int fresh, int four )
{
    if( fresh )
    {
        unsigned char weights[256];
        unsigned      ranks[HUF_TABLELOG_MAX + 1], symbols, log;
        size_t        tree = HUF_readStats( weights, sizeof( weights ), ranks, &symbols, &log, p, n );
        CHECK( !HUF_isError( tree ) && tree > 0 && tree < n );
        b->m_huffman += tree;
        p += tree;
        n -= tree;
    }
    if( four )
    {
        CHECK( n > 6 );
        size_t pos = 6;
        for( unsigned i = 0; i < 3; i++ )
        {
            size_t stream = field( p + 2 * i, n - 2 * i, 2 );
            CHECK( stream > 0 && stream < n - pos );
            pos += stream;
            b->m_end_bits += end_bits( p[pos - 1] );
        }
        b->m_jump += 6;
        b->m_literals += n - 6;
    }
    else
        b->m_literals += n;
    CHECK( n > 0 );
    b->m_end_bits += end_bits( p[n - 1] );
}

/// Follow the sequence modes in wire order, measuring only tables actually transmitted.
static void sequences( wire_bytes *b, const unsigned char *p, size_t n )
{
    CHECK( n );
    size_t pos = p[0] < 128 ? 1 : p[0] == 255 ? 3 : 2;
    CHECK( pos <= n );
    b->m_sequence_header += pos;
    if( !p[0] || ( p[0] == 128 && p[1] == 0 ) )
    {
        CHECK( pos == n );
        return;
    }
    CHECK( pos < n );
    unsigned modes = p[pos++];
    CHECK( !( modes & 3 ) );
    ++b->m_sequence_header;
    for( unsigned i = 0; i < 3; i++ )
    {
        unsigned mode = ( modes >> ( 6 - 2 * i ) ) & 3;
        CHECK( pos < n );
        if( mode == 1 )
        {
            ++pos;
            ++b->m_single_symbol;
        }
        else if( mode == 2 )
        {
            short    counts[256];
            unsigned max   = 255, log;
            size_t   bytes = FSE_readNCount( counts, &max, &log, p + pos, n - pos );
            CHECK( !FSE_isError( bytes ) && bytes > 0 && bytes < n - pos );
            pos += bytes;
            b->m_fse[i] += bytes;
        }
        // Predefined and repeated tables have no serialized description.
    }
    CHECK( pos < n );
    b->m_sequences += n - pos;
    b->m_end_bits += end_bits( p[n - 1] );
}

/// Separate the literal and sequence sections of a compressed block.
static void compressed_block( wire_bytes *b, const unsigned char *p, size_t n )
{
    CHECK( n );
    unsigned kind = p[0] & 3, form = ( p[0] >> 2 ) & 3;
    size_t   header, length;
    if( kind < 2 )
    {
        header = form == 3 ? 3 : form == 1 ? 2 : 1;
        length = field( p, n, header ) >> ( header == 1 ? 3 : 4 );
        if( kind == 1 )
            length = 1;
        CHECK( length < n - header );
        b->m_literals += length;
    }
    else
    {
        header        = form < 2 ? 3 : form + 2;
        unsigned bits = 4 * header - 2;
        length        = field( p, n, header ) >> ( 4 + bits );
        CHECK( length && length < n - header );
        huffman( b, p + header, length, kind == 2, form != 0 );
    }
    b->m_literal_header += header;
    sequences( b, p + header + length, n - header - length );
}

/// Walk exactly one frame and reconcile the classified bytes with the XRIF payload size.
static wire_bytes inspect_frame( const unsigned char *p, size_t n, const char *reordered, size_t expected )
{
    wire_bytes       b = { 0 };
    ZSTD_FrameHeader h;
    CHECK( !ZSTD_getFrameHeader( &h, p, n ) && h.frameType == ZSTD_frame && h.frameContentSize == expected );
    CHECK( h.dictID == 0 && n >= 5 && !( p[4] & 3 ) && ZSTD_findFrameCompressedSize( p, n ) == n );
    size_t pos = h.headerSize;
    b.m_frame  = pos + 4 * h.checksumFlag;
    int prefix = 1;
    for( ;; )
    {
        size_t tag = field( p + pos, n - pos, 3 );
        b.m_block += 3;
        pos += 3;
        unsigned kind   = ( tag >> 1 ) & 3;
        size_t   length = kind == 1 ? 1 : tag >> 3;
        CHECK( kind != 3 && length <= n - pos );
        if( kind != 0 )
            prefix = 0;
        if( prefix )
        {
            CHECK( length <= expected - b.m_prefix && !memcmp( p + pos, reordered + b.m_prefix, length ) );
            b.m_prefix += length;
        }
        if( kind == 2 )
            compressed_block( &b, p + pos, length );
        else
            b.m_raw += length;
        pos += length;
        if( tag & 1 )
            break;
    }
    CHECK( pos + 4 * h.checksumFlag == n );
    size_t tables  = b.m_huffman + b.m_fse[0] + b.m_fse[1] + b.m_fse[2] + b.m_single_symbol;
    size_t framing = b.m_frame + b.m_block + b.m_literal_header + b.m_jump + b.m_sequence_header;
    CHECK( tables + framing + b.m_raw + b.m_literals + b.m_sequences == n );
    return b;
}

/// Serialize each independent record header and verify both metadata and decoded image bytes.
static void overhead( fitsfile *fp, const config *cfg, long frames )
{
    CHECK( cfg->m_count % frames == 0 );
    xrif_t enc = setup( cfg, frames, XRIF_DIRECTION_COMPRESS ), dec = setup( cfg, frames, XRIF_DIRECTION_DECOMPRESS );
    puts( "first,raw,xrif,payload,frame,blocks,literal_headers,jump_tables,sequence_headers,huffman,fse_ll,fse_of,fse_"
          "ml,single_symbol,raw_blocks,literals,sequences,end_bits,raw_prefix" );
    for( long first = 0; first < cfg->m_count; first += frames )
    {
        char  *image  = read_frames( fp, cfg, first, frames );
        size_t raw    = xrif_raw_size( enc );
        char  *buffer = xrif_raw_buffer( enc );
        memcpy( buffer, image, raw );
        CHECK( !xrif_encode( enc ) );
        char     header[XRIF_HEADER_SIZE];
        uint32_t written = 0;
        CHECK( !xrif_write_header_sized( header, sizeof( header ), enc ) );
        CHECK( !xrif_read_header_sized( dec, &written, header, sizeof( header ) ) && written == sizeof( header ) );
        size_t n = xrif_compressed_size( enc );
        CHECK( n && n == xrif_compressed_size( dec ) && n <= xrif_raw_buffer_size( dec ) );
        wire_bytes b = inspect_frame(
            (const unsigned char *)buffer, n, xrif_reordered_buffer( enc ), xrif_min_reordered_size( enc ) );
        memcpy( xrif_raw_buffer( dec ), buffer, n );
        CHECK( !xrif_decode( dec ) && !memcmp( xrif_raw_buffer( dec ), image, raw ) );
        free( image );
        printf( "%ld,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu,%zu\n",
                first,
                raw,
                sizeof( header ),
                n,
                b.m_frame,
                b.m_block,
                b.m_literal_header,
                b.m_jump,
                b.m_sequence_header,
                b.m_huffman,
                b.m_fse[0],
                b.m_fse[1],
                b.m_fse[2],
                b.m_single_symbol,
                b.m_raw,
                b.m_literals,
                b.m_sequences,
                b.m_end_bits,
                b.m_prefix );
    }
    CHECK( !xrif_delete( enc ) && !xrif_delete( dec ) );
}

#endif
