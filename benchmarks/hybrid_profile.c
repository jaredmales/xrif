/** \file hybrid_profile.c
 * \brief Collect per-plane CPU costs in a private single-worker Hybrid runner.
 */
#include "benchmark.h"
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

#ifdef XRIF_PROFILE_GPROF
// glibc provides this gprof control without a public prototype.
extern void moncontrol( int enabled );
static int  sampled_direction = -1;
#endif

// Only the profiling executable uses these counters. It rejects parallel cases.
static hybrid_profile           *trial;
static hybrid_direction_profile *direction;
static hybrid_plane_profile     *plane;
static const char               *capture;
static bool                      capture_failed;
static uint64_t                  start, mark;

bool profile_setup( const char *codec, int workers, size_t warmup )
{
    if( workers != 1 || strcmp( codec, "hybrid" ) )
    {
        fprintf( stderr, "Hybrid profiling requires --codec hybrid --workers 1\n" );
        return false;
    }
    capture_failed = false;
    capture        = getenv( "XRIF_PROFILE_CAPTURE" );
    if( capture && !warmup )
    {
        fprintf( stderr, "Plane capture requires at least one warm-up\n" );
        return false;
    }
    const char *mode = getenv( "XRIF_PROFILE_SAMPLE" );
#ifdef XRIF_PROFILE_GPROF
    moncontrol( 0 );
    sampled_direction = -1;
    if( mode && ( !strcmp( mode, "encode" ) || !strcmp( mode, "decode" ) ) )
    {
        sampled_direction = !strcmp( mode, "decode" );
        return true;
    }
#endif
    if( mode )
    {
        fprintf( stderr, "XRIF_PROFILE_SAMPLE requires a gprof build and either encode or decode\n" );
        return false;
    }
    return true;
}

void profile_sample( hybrid_profile *sample )
{
    trial = sample;
}

void profile_begin( int decoding, const char *packed, size_t stride )
{
    direction           = &trial->m_direction[decoding];
    direction->m_stride = stride;
    if( !decoding && capture )
    {
        FILE *out = fopen( capture, "wbx" );
        bool  ok  = out && ( !stride || fwrite( packed, stride, 16, out ) == 16 );
        if( out && fclose( out ) )
            ok = false;
        if( !ok )
        {
            fprintf( stderr, "Cannot write new plane capture %s\n", capture );
            capture_failed = true;
        }
        capture = NULL;
    }
#ifdef XRIF_PROFILE_GPROF
    if( sampled_direction == decoding )
        moncontrol( 1 );
#endif
}

void profile_plane( int index )
{
    plane = &direction->m_planes[index];
    start = bench_now_ns();
}

void profile_sampled( int skipped )
{
    plane->m_sampler = bench_now_ns() - start;
    plane->m_skipped = skipped;
}

void profile_zlib_start( void )
{
    plane->m_zlib = true;
    mark          = bench_now_ns();
}

void profile_zlib_ready( void )
{
    uint64_t now  = bench_now_ns();
    plane->m_init = now - mark;
    mark          = now;
}

void profile_zlib_done( void )
{
    uint64_t now      = bench_now_ns();
    plane->m_transfer = now - mark;
    mark              = now;
}

void profile_finish( size_t stored )
{
    uint64_t now    = bench_now_ns();
    plane->m_total  = now - start;
    plane->m_stored = stored;
    if( plane->m_zlib )
        plane->m_end = now - mark;
}

void profile_assembly( void )
{
    mark = bench_now_ns();
}

void profile_end( void )
{
    direction->m_assembly = bench_now_ns() - mark;
#ifdef XRIF_PROFILE_GPROF
    if( sampled_direction >= 0 && direction == &trial->m_direction[sampled_direction] )
        moncontrol( 0 );
#endif
}

/// Identify the work actually attempted, including unsuccessful compression attempts.
static const char *operation( const hybrid_plane_profile *p, size_t stride, int index, int decoding )
{
    if( p->m_zlib )
        return "zlib";
    if( p->m_skipped )
        return "sampled_literal";
    if( !stride || ( decoding && p->m_stored == stride ) || ( index >= 1 && index <= 3 ) )
        return "literal";
    return "zstd";
}

bool profile_report(
    FILE *out, const bench_case *cfg, const bench_session *session, uint64_t hash, const bench_sample *samples )
{
    if( capture_failed || capture )
        return false;
    fputs( "revision,codec_version,input_fnv1a64,frames,difference,iteration,payload_bytes,direction,stage,plane,"
           "stride_bytes,stored_bytes,saved_bytes,cpu_ns,sampler_ns,init_ns,transfer_ns,end_ns,verified\n",
           out );
    for( size_t i = 0; i < cfg->m_repeat; ++i )
    {
        const bench_sample *sample = &samples[i];
        for( int dec = 0; dec < 2; ++dec )
        {
            const hybrid_direction_profile *trace     = &sample->m_profile.m_direction[dec];
            size_t                          stride    = trace->m_stride;
            uint64_t                        remaining = dec ? sample->m_decode_ns : sample->m_encode_ns;
            for( int j = 0; j < 18; ++j )
            {
                fprintf( out,
                         "%s,%s,%016" PRIx64 ",%" PRIu32 ",%s,%zu,%zu,%s,",
                         BENCH_REVISION,
                         session->m_version,
                         hash,
                         cfg->m_frames,
                         sample->m_difference ? sample->m_difference : cfg->m_difference,
                         i + 1,
                         sample->m_payload_bytes,
                         dec ? "decode" : "encode" );
                if( j >= 16 )
                {
                    uint64_t elapsed = j == 16 ? trace->m_assembly : remaining;
                    if( elapsed > remaining )
                        return false;
                    remaining -= elapsed;
                    fprintf( out, "%s,,,,,%" PRIu64 ",,,,,1\n", j == 16 ? "assembly" : "other", elapsed );
                    continue;
                }
                const hybrid_plane_profile *p = &trace->m_planes[j];
                if( p->m_total > remaining || p->m_stored > stride )
                    return false;
                remaining -= p->m_total;
                fprintf( out,
                         "%s,%d,%zu,%zu,%zu,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",1\n",
                         operation( p, stride, j, dec ),
                         j,
                         stride,
                         p->m_stored,
                         stride - p->m_stored,
                         p->m_total,
                         p->m_sampler,
                         p->m_init,
                         p->m_transfer,
                         p->m_end );
            }
        }
    }
    return fflush( out ) == 0 && !ferror( out );
}
