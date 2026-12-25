/** \file compare.c
 * \brief Compare the experimental and reference 16-bit Rice codecs in alternating order.
 */
#include "../../benchmarks/benchmark.h"
#include "../../benchmarks/cfitsio/optimized_ricecomp.h"
#include <stdlib.h>
#include <string.h>

enum
{
    pairs = 6
};

static bench_sample   reference[pairs + 1];
static size_t         iteration;
static unsigned char *expected;

/// Allocate one additional buffer to check the encoded stream after both runs.
static bool setup( const bench_case *cfg, bench_session *s )
{
    if( !bench_rice.m_setup( cfg, s ) )
        return false;
    s->m_version = "experimental";
    expected     = malloc( (size_t)s->m_capacity );
    return expected != NULL;
}

/// Time the prototype with the same buffer invalidation as the reference adapter.
static bool trial( bench_session *s, bench_sample *sample )
{
    int      n     = (int)( s->m_bytes / sizeof( short ) );
    uint64_t start = bench_now_ns();
    int      bytes = rice16_encode( (const short *)s->m_pixels, n, s->m_payload, s->m_capacity );
    uint64_t end   = bench_now_ns();
    if( bytes <= 0 || bytes > s->m_capacity || !bench_elapsed( "trial encode", start, end, &sample->m_encode_ns ) )
        return false;
    sample->m_payload_bytes = (size_t)bytes;
    for( size_t i = 0; i < s->m_bytes; ++i )
        s->m_pixels[i] = (char)~s->m_pixels[i];
    start      = bench_now_ns();
    int status = rice16_decode( s->m_payload, bytes, (unsigned short *)s->m_pixels, n );
    end        = bench_now_ns();
    return status == 0 && bench_elapsed( "trial decode", start, end, &sample->m_decode_ns );
}

/// Check the first decode here. The common runner verifies the second against its immutable input.
static bool compare( bench_session *s, bench_sample *sample )
{
    bench_sample *ref         = &reference[iteration];
    bool          trial_first = iteration++ % 2 == 0;
    // The reference capacity covers both the raw and the encoded bytes.
    memcpy( expected, s->m_pixels, s->m_bytes );
    bool ok = trial_first ? trial( s, sample ) : bench_rice.m_roundtrip( s, ref );
    if( !ok || memcmp( expected, s->m_pixels, s->m_bytes ) )
        return false;

    size_t size = trial_first ? sample->m_payload_bytes : ref->m_payload_bytes;
    memcpy( expected, s->m_payload, size );
    ok = trial_first ? bench_rice.m_roundtrip( s, ref ) : trial( s, sample );
    if( !ok || sample->m_payload_bytes != ref->m_payload_bytes || memcmp( expected, s->m_payload, size ) )
    {
        fprintf( stderr, "Rice streams differ or second round trip failed\n" );
        return false;
    }
    return true;
}

/// Release storage even if a comparison failed.
static bool release( bench_session *s )
{
    free( expected );
    return bench_rice.m_close( s );
}

/// Run one warm-up and six measured pairs on a full FITS cube or a camera-sized synthetic input.
int main( int argc, char **argv )
{
    if( argc != 2 )
    {
        fprintf( stderr, "Usage: rice_compare FILE.fits|ramp-v1|noise-v1\n" );
        return EXIT_FAILURE;
    }
    bench_case cfg = { .m_codec      = bench_rice.m_codec,
                       .m_difference = bench_rice.m_difference,
                       .m_reorder    = bench_rice.m_reorder,
                       .m_warmup     = 1,
                       .m_repeat     = pairs,
                       .m_workers    = 1 };
    if( !strcmp( argv[1], "ramp-v1" ) || !strcmp( argv[1], "noise-v1" ) )
    {
        cfg.m_pattern = argv[1];
        cfg.m_width = cfg.m_height = 120;
        cfg.m_depth                = 1;
        cfg.m_frames               = 512;
        cfg.m_seed                 = 7919;
    }
    else
        cfg.m_file = argv[1];

    bench_adapter adapter = bench_rice;
    adapter.m_name        = "rice16_trial";
    adapter.m_timing_mode = "paired_trial";
    adapter.m_setup       = setup;
    adapter.m_roundtrip   = compare;
    adapter.m_close       = release;
    if( !bench_run( &cfg, &adapter, stdout ) )
        return EXIT_FAILURE;

    fprintf( stderr, "iteration,reference_encode_ns,reference_decode_ns\n" );
    for( size_t i = 1; i <= pairs; ++i )
        fprintf( stderr,
                 "%zu,%llu,%llu\n",
                 i,
                 (unsigned long long)reference[i].m_encode_ns,
                 (unsigned long long)reference[i].m_decode_ns );
    return EXIT_SUCCESS;
}
