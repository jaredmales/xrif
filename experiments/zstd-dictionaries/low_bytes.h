/** \file low_bytes.h
 * \brief Single-threaded benchmark of raw bytepack prefixes in ordinary Zstandard frames.
 */
#ifndef xrif_experiment_low_bytes_h
#define xrif_experiment_low_bytes_h

/// The linker's --wrap option redirects XRIF's call here, leaving the library sources unchanged.
size_t __real_ZSTD_compress2( ZSTD_CCtx *ctx, void *dst, size_t capacity, const void *src, size_t bytes );

static size_t raw_prefix;
static double copy_seconds, zstd_seconds;

/// Write an unsigned little-endian field, failing if this input needs a wider field.
static void put_le( unsigned char *out, size_t value, size_t width )
{
    while( width-- )
    {
        *out++ = (unsigned char)value;
        value >>= 8;
    }
    CHECK( !value );
}

/// Emit raw prefix blocks followed by an independently compressed suffix, retaining one frame.
/** Only for the benchmark's single-pass, disjoint buffers, no checksum or dictionary.
 * The raw blocks leave initial repeat offsets and entropy tables unchanged. No suffix
 * match can depend on the prefix. Keep the suffix window and check the size field fits.
 */
size_t __wrap_ZSTD_compress2( ZSTD_CCtx *ctx, void *dst, size_t capacity, const void *src, size_t bytes )
{
    const size_t         block  = 128 * 1024;
    const unsigned char *in     = src;
    unsigned char       *out    = dst;
    size_t               prefix = raw_prefix;
    CHECK( prefix <= bytes / 2 );
    size_t offset = prefix + 3 * ( ( prefix + block - 1 ) / block );
    CHECK( offset < capacity && ZSTD_compressBound( bytes - prefix ) <= capacity - offset );
    double start = now();
    size_t size  = __real_ZSTD_compress2( ctx, out + offset, capacity - offset, in + prefix, bytes - prefix );
    double mid   = now();
    zstd_seconds += mid - start;
    CHECK( !ZSTD_isError( size ) && size <= capacity - offset );
    if( !prefix )
        return size;
    ZSTD_FrameHeader h;
    CHECK( !ZSTD_getFrameHeader( &h, out + offset, size ) );
    CHECK( h.frameType == ZSTD_frame && h.frameContentSize == bytes - prefix && !h.checksumFlag && !h.dictID );
    CHECK( h.headerSize <= offset && h.headerSize <= size );
    memcpy( out, out + offset, h.headerSize );
    const size_t widths[] = { 1, 2, 4, 8 };
    size_t       width    = widths[out[4] >> 6];
    CHECK( !( out[4] & 3 ) && h.headerSize == 5 + !( out[4] & 32 ) + width );
    CHECK( width != 2 || bytes >= 256 );
    put_le( out + h.headerSize - width, width == 2 ? bytes - 256 : bytes, width );
    size_t pos = h.headerSize;
    for( size_t i = 0; i < prefix; )
    {
        size_t n = prefix - i < block ? prefix - i : block;
        CHECK( n <= h.blockSizeMax );
        put_le( out + pos, n << 3, 3 ); // Raw block, not the final block.
        memcpy( out + pos + 3, in + i, n );
        pos += 3 + n;
        i += n;
    }
    CHECK( pos == offset + h.headerSize );
    copy_seconds += now() - mid;
    return offset + size;
}

/// Validate the standard frame and read the ordinary v1 header on the decoding handle.
static void check_frame( xrif_t enc, xrif_t dec, const char *src, size_t n )
{
    CHECK( ZSTD_getFrameContentSize( src, n ) == xrif_raw_size( enc ) );
    CHECK( ZSTD_findFrameCompressedSize( src, n ) == n );
    char     header[XRIF_HEADER_SIZE];
    uint32_t length = 0;
    CHECK( !xrif_write_header_sized( header, sizeof( header ), enc ) );
    CHECK( !xrif_read_header_sized( dec, &length, header, sizeof( header ) ) && length == sizeof( header ) );
    CHECK( xrif_compressed_size( dec ) == n );
}
#endif
