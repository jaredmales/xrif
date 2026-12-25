/** \file sweep.c
 * \brief Compare k-bit packing layouts for 16-bit XRIF residuals.
 */
#include "fits_input.h"
#include <lz4/lz4.h>
#include <zstd.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum
{
    UNIFORM, ///< Compress all k-bit planes together.
    SPLIT,   ///< Store k low bits verbatim and compress one dense upper plane.
    ALIGNED, ///< Split control with the lowest eight quotient bits in their own byte plane.
    LAYOUT_COUNT
} layout;

static const char *const names[] = { "uniform", "split", "aligned" };

/// Use the renibble sign mapping throughout, including its reserved code for INT16_MIN.
static uint16_t fold( int16_t value )
{
    return (uint16_t)( value < 0 ? 1 - 2 * value : 2 * value );
}

/// Restore a signed residual from its renibble code.
static int16_t unfold( uint16_t code )
{
    if( code == 1 )
        return INT16_MIN;
    int magnitude = code >> 1;
    return (int16_t)( code & 1 ? -magnitude : magnitude );
}

/// Pack or unpack a plane of 1 to 15 bits per sample, most significant bit first.
/** Each plane starts on a byte boundary. There are at most seven pending bits between samples.
 * Unpacking assigns the first plane and merges subsequent planes into the same array.
 */
static size_t plane( unsigned char *data, uint16_t *codes, size_t count, unsigned shift, unsigned width, bool unpack )
{
    const uint32_t mask    = ( 1u << width ) - 1;
    uint32_t       bits    = 0;
    unsigned       pending = 0;
    size_t         pos     = 0;
    if( unpack )
    {
        for( size_t i = 0; i < count; ++i )
        {
            while( pending < width )
            {
                bits = ( bits << 8 ) | data[pos++];
                pending += 8;
            }
            pending -= width;
            uint16_t part = ( ( bits >> pending ) & mask ) << shift;
            codes[i]      = shift ? codes[i] | part : part;
        }
    }
    else
    {
        for( size_t i = 0; i < count; ++i )
        {
            bits = ( bits << width ) | ( ( codes[i] >> shift ) & mask );
            pending += width;
            while( pending >= 8 )
            {
                pending -= 8;
                data[pos++] = (unsigned char)( bits >> pending );
            }
        }
        if( pending )
            data[pos++] = (unsigned char)( bits << ( 8 - pending ) );
    }
    return pos;
}

/// Transform all 16 bits, starting at the least significant plane.
/** Use k in [1,8]. Return the total bytes and raw prefix length.
 * A buffer of 2 * count + 16 bytes accommodates all partial final bytes.
 */
static size_t
transform( unsigned char *data, uint16_t *codes, size_t count, unsigned k, layout mode, bool unpack, size_t *prefix )
{
    size_t bytes         = plane( data, codes, count, 0, k, unpack );
    *prefix              = mode == UNIFORM ? 0 : bytes;
    const unsigned group = mode == UNIFORM ? k : ( mode == ALIGNED ? 8 : 16 - k );
    for( unsigned shift = k; shift < 16; )
    {
        unsigned width = group > 16 - shift ? 16 - shift : group;
        bytes += plane( data + bytes, codes, count, shift, width, unpack );
        shift += width;
    }
    return bytes;
}

/// Bound the allocations and all int-sized LZ4 calls before multiplying the dimensions.
static size_t sample_count( const bench_case *cfg )
{
    size_t limit = ( LZ4_MAX_INPUT_SIZE - 16 ) / 2;
    size_t count = cfg->m_width;
    if( !count || !cfg->m_height || !cfg->m_frames || count > limit / cfg->m_height )
        return 0;
    count *= cfg->m_height;
    return count > limit / cfg->m_frames ? 0 : count * cfg->m_frames;
}

/// Return the combined size of the verbatim prefix and compressed suffix, or zero on codec failure.
static size_t roundtrip( bool                 zstd,
                         const unsigned char *packed,
                         size_t               bytes,
                         size_t               prefix,
                         unsigned char       *payload,
                         size_t               bound,
                         unsigned char       *decoded )
{
    size_t length = bytes - prefix;
    size_t size;
    memcpy( payload, packed, prefix );
    if( zstd )
    {
        size = ZSTD_compress( payload + prefix, bound - prefix, packed + prefix, length, XRIF_ZSTD_LEVEL_DEFAULT );
        if( ZSTD_isError( size ) || ZSTD_decompress( decoded + prefix, length, payload + prefix, size ) != length )
            return 0;
    }
    else
    {
        int result = LZ4_compress_fast( (const char *)packed + prefix,
                                        (char *)payload + prefix,
                                        (int)length,
                                        LZ4_compressBound( (int)length ),
                                        XRIF_LZ4_ACCELERATION_DEFAULT );
        if( result <= 0 ||
            LZ4_decompress_safe( (const char *)payload + prefix, (char *)decoded + prefix, result, (int)length ) !=
                (int)length )
            return 0;
        size = (size_t)result;
    }
    memcpy( decoded, payload, prefix );
    return prefix + size;
}

/// Sweep all layouts on one cube. Both codec outputs must recover the identical packed representation.
static bool sweep( const bench_case *cfg, const int16_t *original, size_t count, FILE *out )
{
    xrif_t id;
    if( xrif_new( &id ) != XRIF_NOERROR )
        return false;

    const size_t raw      = 2 * count;
    const size_t capacity = raw + 16;
    size_t       bound    = ZSTD_compressBound( capacity );
    size_t       lz4      = (size_t)LZ4_compressBound( (int)capacity );
    if( bound < lz4 )
        bound = lz4;
    unsigned char *packed  = malloc( capacity );
    unsigned char *payload = malloc( bound );
    unsigned char *decoded = malloc( capacity );
    uint16_t      *codes   = malloc( raw );
    bool           ok      = false;
    if( !packed || !payload || !decoded || !codes ||
        xrif_set_size( id, cfg->m_width, cfg->m_height, 1, cfg->m_frames, XRIF_TYPECODE_INT16 ) ||
        xrif_configure( id, XRIF_DIFFERENCE_PREVIOUS, XRIF_REORDER_BYTEPACK_RENIBBLE, XRIF_COMPRESS_LZ4 ) ||
        xrif_set_omp_parallel( id, 0 ) || xrif_allocate_raw( id ) )
        goto done;

    int16_t *pixels = (int16_t *)xrif_raw_buffer( id );
    if( !pixels || xrif_raw_size( id ) != raw )
        goto done;
    memcpy( pixels, original, raw );
    if( xrif_difference( id ) )
        goto done;
    for( size_t i = 0; i < count; ++i )
        codes[i] = fold( pixels[i] );

    for( layout mode = UNIFORM; mode < LAYOUT_COUNT; ++mode )
    {
        for( unsigned k = 1; k <= 8; ++k )
        {
            size_t prefix, read_prefix;
            size_t bytes = transform( packed, codes, count, k, mode, false, &prefix );
            size_t sizes[2];
            for( int codec = 0; codec < 2; ++codec )
            {
                sizes[codec] = roundtrip( codec, packed, bytes, prefix, payload, bound, decoded );
                if( !sizes[codec] || memcmp( decoded, packed, bytes ) )
                    goto done;
            }

            // Both decompressions match, so one inverse checks both. Overwrite the codes for the next iteration.
            if( transform( decoded, codes, count, k, mode, true, &read_prefix ) != bytes || read_prefix != prefix )
                goto done;
            for( size_t i = 0; i < count; ++i )
                pixels[i] = unfold( codes[i] );
            if( xrif_undifference( id ) || memcmp( pixels, original, raw ) )
                goto done;
            if( out && fprintf( out,
                                "%u,%u,%u,%zu,%s,%u,%zu,%zu,%zu,%zu\n",
                                cfg->m_width,
                                cfg->m_height,
                                cfg->m_frames,
                                raw,
                                names[mode],
                                k,
                                bytes,
                                prefix,
                                sizes[0],
                                sizes[1] ) < 0 )
                goto done;
        }
    }
    ok = true;
done:
    free( codes );
    free( decoded );
    free( payload );
    free( packed );
    return xrif_delete( id ) == XRIF_NOERROR && ok;
}

/// Read one full benchmark cube with the same scaling and pixel checks as the XRIF runner.
static bool camera( const char *path )
{
    fitsfile  *f        = NULL;
    bench_case cfg      = { .m_file = path };
    bool       ok       = bench_fits_open( &f, &cfg );
    size_t     count    = ok ? sample_count( &cfg ) : 0;
    int16_t   *original = count ? malloc( count * sizeof( *original ) ) : NULL;
    ok                  = original && bench_fits_read( f, &cfg, original, count * sizeof( *original ) );
    if( f && !bench_fits_close( &f ) )
        ok = false;
    if( ok )
        ok = sweep( &cfg, original, count, stdout );
    free( original );
    return ok;
}

/// Check the bit order and padding of three five-bit layouts, then exercise all widths and signed codes.
static bool check( void )
{
    uint16_t            codes[]                   = { 0x1234, 0xabcd, 0x5678 };
    const unsigned char expected[LAYOUT_COUNT][7] = { { 0xa3, 0x70, 0x8f, 0xa6, 0x22, 0xaa, 0x40 },
                                                      { 0xa3, 0x70, 0x12, 0x35, 0x79, 0x59, 0x80 },
                                                      { 0xa3, 0x70, 0x91, 0x5e, 0xb3, 0x15, 0x00 } };
    for( layout mode = UNIFORM; mode < LAYOUT_COUNT; ++mode )
    {
        unsigned char data[22];
        size_t        prefix;
        size_t        bytes = transform( data, codes, 3, 5, mode, false, &prefix );
        if( bytes != 7 || prefix != ( mode == UNIFORM ? 0 : 2 ) || memcmp( data, expected[mode], bytes ) )
            return false;
    }
    for( int value = INT16_MIN; value <= INT16_MAX; ++value )
        if( unfold( fold( (int16_t)value ) ) != value )
            return false;

    bench_case cfg = { .m_width = UINT32_MAX, .m_height = UINT32_MAX, .m_frames = 3 };
    if( sample_count( &cfg ) )
        return false;
    int16_t samples[17 * 13 * 3];
    cfg.m_height = 1;
    for( uint32_t width = 1; width <= 17; ++width )
    {
        cfg.m_width = width;
        if( width == 17 )
            cfg.m_height = 13;
        size_t count = sample_count( &cfg );
        for( size_t i = 0; i < count; ++i )
            samples[i] = (int16_t)( (int)( i * 7919 % 65536 ) - 32768 );
        if( !sweep( &cfg, samples, count, NULL ) )
            return false;
    }
    return true;
}

/// Run the requested full-cube comparisons.
int main( int argc, char **argv )
{
    if( argc < 2 )
    {
        fprintf( stderr, "Usage: %s --check | cube.fits [cube.fits ...]\n", argv[0] );
        return EXIT_FAILURE;
    }
    if( argc == 2 && !strcmp( argv[1], "--check" ) )
        return check() ? EXIT_SUCCESS : EXIT_FAILURE;
    fprintf( stderr,
             "LZ4 %s acceleration %d, Zstd %s level %d\n",
             LZ4_versionString(),
             XRIF_LZ4_ACCELERATION_DEFAULT,
             ZSTD_versionString(),
             XRIF_ZSTD_LEVEL_DEFAULT );
    setvbuf( stdout, NULL, _IOLBF, 0 );
    puts( "width,height,frames,raw_bytes,layout,k,packed_bytes,verbatim_bytes,lz4_bytes,zstd_bytes" );
    for( int i = 1; i < argc; ++i )
    {
        if( !camera( argv[i] ) )
        {
            fprintf( stderr, "Sweep failed for %s\n", argv[i] );
            return EXIT_FAILURE;
        }
    }
    return fflush( stdout ) == 0 && !ferror( stdout ) ? EXIT_SUCCESS : EXIT_FAILURE;
}
