/** \file two_bit_compare.c
 * \brief Compare single-worker packing methods with the standard XRIF benchmark runner.
 */
#include "benchmark.h"
#include "bitpack.h"
#include "two_bit.h"
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/// Select the trial kernel for this single-case process.
static bool vector, one_bit;

/// Reserve stock bitpack storage or use a raw-sized bytepack allocation for two-bit planes.
/** This handle is used only for storage and direct codec calls. No bytepack transform or XRIF header is used. */
static bool setup( const bench_case *cfg, bench_session *s )
{
    if( one_bit )
        return cfg->m_depth == 1 && bench_xrif.m_setup( cfg, s ) &&
               xrif_reordered_buffer_size( s->m_id ) == xrif_min_reordered_size( s->m_id );
    bench_case storage = *cfg;
    storage.m_reorder  = "bytepack";
    if( cfg->m_depth != 1 || s->m_bytes % 8 )
    {
        fprintf( stderr, "The unpadded comparison requires a 2-D series with a multiple of four samples\n" );
        return false;
    }
    return bench_xrif.m_setup( &storage, s ) && xrif_min_reordered_size( s->m_id ) == s->m_bytes;
}

/// Measure a complete trial encode and decode, excluding the same direction changes as the standard adapter.
static bool trial( bench_session *s, bench_sample *sample )
{
    xrif_t         id    = s->m_id;
    size_t         width = xrif_width( id ), frame = width * xrif_height( id ), count = s->m_bytes / 2;
    uint16_t      *raw    = (uint16_t *)s->m_pixels;
    unsigned char *packed = (unsigned char *)xrif_reordered_buffer( id );
    size_t         bytes  = xrif_reordered_buffer_size( id );
    if( xrif_set_compress_direction( id, XRIF_DIRECTION_COMPRESS ) )
        return false;
    uint64_t start = bench_now_ns();
    if( one_bit )
    {
        if( !bitpack( raw, packed, bytes, width, frame, count, false, vector ) )
            return false;
    }
    else
        two_bit( raw, packed, width, frame, count, false, vector );
    uint64_t middle = bench_now_ns();
    if( xrif_compress( id ) )
        return false;
    uint64_t pack;
    if( !bench_elapsed( "encode", start, bench_now_ns(), &sample->m_encode_ns ) ||
        !bench_elapsed( "pack", start, middle, &pack ) )
        return false;
    sample->m_payload_bytes = xrif_compressed_size( id );
    if( !sample->m_payload_bytes || sample->m_payload_bytes > xrif_raw_buffer_size( id ) ||
        xrif_set_compress_direction( id, XRIF_DIRECTION_DECOMPRESS ) )
        return false;
    start = bench_now_ns();
    if( xrif_decompress( id ) )
        return false;
    middle = bench_now_ns();
    if( one_bit )
    {
        if( !bitpack( raw, packed, bytes, width, frame, count, true, vector ) )
            return false;
    }
    else
        two_bit( raw, packed, width, frame, count, true, vector );
    uint64_t end = bench_now_ns(), unpack;
    if( !bench_elapsed( "decode", start, end, &sample->m_decode_ns ) ||
        !bench_elapsed( "unpack", middle, end, &unpack ) )
        return false;
    fprintf( stderr, "%" PRIu64 ",%" PRIu64 "\n", pack, unpack );
    return true;
}

/// Use public XRIF encode and decode for the existing formats and report their combined transform times.
static bool baseline( bench_session *s, bench_sample *sample )
{
    if( !bench_xrif.m_roundtrip( s, sample ) )
        return false;
    xrif_t id = s->m_id;
    fprintf( stderr,
             "%.0f,%.0f\n",
             1e9 * ( xrif_difference_time( id ) + xrif_reorder_time( id ) ),
             1e9 * ( xrif_unreorder_time( id ) + xrif_undifference_time( id ) ) );
    return true;
}

/// Run one warm-up and three verified trials on a full FITS cube or a small synthetic input.
int main( int argc, char **argv )
{
    one_bit = argc == 4 && ( !strcmp( argv[2], "bitpack-fast" ) || !strcmp( argv[2], "bitpack-portable" ) );
    if( argc != 4 || ( strcmp( argv[1], "lz4" ) && strcmp( argv[1], "zstd" ) ) ||
        ( !one_bit && strcmp( argv[2], "renibble" ) && strcmp( argv[2], "bitpack" ) && strcmp( argv[2], "two-bit" ) &&
          strcmp( argv[2], "portable" ) ) )
    {
        fprintf(
            stderr,
            "Usage: %s lz4|zstd renibble|bitpack|bitpack-fast|bitpack-portable|two-bit|portable FILE.fits|noise-v1\n",
            argv[0] );
        return EXIT_FAILURE;
    }
    bench_case cfg = { .m_file       = argv[3],
                       .m_codec      = argv[1],
                       .m_difference = "previous",
                       .m_reorder    = argv[2],
                       .m_workers    = 1,
                       .m_warmup     = 1,
                       .m_repeat     = 3 };
    if( !strcmp( argv[3], "noise-v1" ) )
    {
        cfg.m_file    = NULL;
        cfg.m_pattern = argv[3];
        cfg.m_seed    = 7919;
        cfg.m_width   = 17;
        cfg.m_height  = 13;
        cfg.m_depth   = 1;
        cfg.m_frames  = 4;
    }
    bench_adapter adapter = bench_xrif;
    adapter.m_roundtrip   = baseline;
    if( one_bit || !strcmp( argv[2], "two-bit" ) || !strcmp( argv[2], "portable" ) )
    {
        vector              = have_avx2() && !strcmp( argv[2], one_bit ? "bitpack-fast" : "two-bit" );
        cfg.m_reorder       = one_bit ? "bitpack" : "two-bit";
        adapter.m_name      = one_bit ? ( vector ? "bitpack_avx2" : "bitpack_portable" )
                                      : ( vector ? "two_bit_avx2" : "two_bit_portable" );
        adapter.m_setup     = setup;
        adapter.m_roundtrip = trial;
    }
    fprintf( stderr, "pack_ns,unpack_ns\n" );
    return bench_run( &cfg, &adapter, stdout ) ? EXIT_SUCCESS : EXIT_FAILURE;
}
