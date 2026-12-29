/** \file runner.c
 * \brief Measure and verify one benchmark case and report individual samples.
 */
#ifndef _WIN32
    #define _POSIX_C_SOURCE 200809L
#endif
#include "benchmark.h"
#if BENCH_HAVE_CFITSIO
    #include "fits_input.h"
#endif
#if BENCH_OPENMP
    #include <omp.h>
#endif
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
    #include <windows.h>
#else
    #include <time.h>
#endif

const bench_adapter *const bench_backends[] = {
    &bench_xrif,
#if BENCH_HAVE_RICE
    &bench_rice,
#endif
#if BENCH_HAVE_BLOSC2
    &bench_blosc2,
#endif
#if BENCH_HAVE_JXL
    &bench_jxl,
#endif
    NULL,
};

bool bench_set_workers( int requested, int *observed )
{
    *observed = 1;
    if( requested == 1 )
        return true;
#if BENCH_OPENMP
    omp_set_dynamic( 0 );
    omp_set_num_threads( requested );
    #pragma omp parallel
    {
    #pragma omp single
        *observed = omp_get_num_threads();
    }
    if( *observed == requested )
        return true;
    fprintf( stderr, "Requested %d OpenMP workers, observed %d\n", requested, *observed );
#else
    fprintf( stderr, "Multiple workers require OpenMP support\n" );
#endif
    return false;
}

void bench_invalidate_pixels( bench_session *s )
{
    for( size_t i = 0; i < s->m_bytes; ++i )
        s->m_pixels[i] = (char)~s->m_pixels[i];
}

uint64_t bench_now_ns( void )
{
    const uint64_t billion = UINT64_C( 1000000000 );
#ifdef _WIN32
    LARGE_INTEGER ticks, frequency;
    if( !QueryPerformanceFrequency( &frequency ) || frequency.QuadPart <= 0 || !QueryPerformanceCounter( &ticks ) ||
        ticks.QuadPart < 0 )
        return 0;
    uint64_t seconds = ticks.QuadPart / frequency.QuadPart;
    uint64_t rest    = ticks.QuadPart % frequency.QuadPart;
    if( rest > UINT64_MAX / billion )
        return 0;
    uint64_t fraction = rest * billion / frequency.QuadPart;
#else
    struct timespec now;
    #ifdef XRIF_PROFILE_HYBRID
    const clockid_t clock_id = CLOCK_THREAD_CPUTIME_ID;
    #else
    const clockid_t clock_id = CLOCK_MONOTONIC;
    #endif
    if( clock_gettime( clock_id, &now ) != 0 )
        return 0;
    uint64_t seconds  = (uint64_t)now.tv_sec;
    uint64_t fraction = (uint64_t)now.tv_nsec;
#endif
    if( seconds > ( UINT64_MAX - fraction ) / billion )
        return 0;
    return seconds * billion + fraction;
}

bool bench_elapsed( const char *name, uint64_t start, uint64_t end, uint64_t *ns )
{
    if( !start || end <= start )
    {
        fprintf( stderr, "Unresolved monotonic clock interval for %s\n", name );
        return false;
    }
    *ns = end - start;
    return true;
}

/// Fingerprint the exact native-order bytes supplied to the backend.
static uint64_t fingerprint( const void *pixels, size_t bytes )
{
    const unsigned char *data = pixels;
    uint64_t             hash = UINT64_C( 14695981039346656037 );
    for( size_t i = 0; i < bytes; ++i )
        hash = ( hash ^ data[i] ) * UINT64_C( 1099511628211 );
    return hash;
}

#ifndef XRIF_PROFILE_HYBRID
/// Write a CSV field for a build or library string, doubling any embedded quotes.
static void write_text( FILE *out, const char *value )
{
    fputc( '"', out );
    for( ; *value; ++value )
    {
        if( *value == '"' )
            fputc( '"', out );
        fputc( *value, out );
    }
    fputc( '"', out );
}

/// Publish schema v1 only after the backend has released all resources.
static bool report( FILE                *out,
                    const bench_case    *cfg,
                    const bench_adapter *adapter,
                    const bench_session *session,
                    uint64_t             hash,
                    const bench_sample  *samples )
{
    const uint16_t one   = 1;
    const char    *order = *(const unsigned char *)&one ? "little" : "big";
    fputs( "schema_version,revision,build_type,codec_version,timing_mode,"
           "input,pattern,seed,width,height,depth,frames,type,byte_order,input_fnv1a64,"
           "backend,codec,difference,reorder,acceleration,level,strategy,workers_requested,workers_observed,"
           "warmup,repeat,iteration,raw_bytes,payload_bytes,encode_ns,decode_ns,verified\n",
           out );
    for( size_t i = 0; i < cfg->m_repeat && !ferror( out ); ++i )
    {
        const bench_sample *sample = &samples[i];
        fprintf( out, "1,%s,", BENCH_REVISION );
        write_text( out, BENCH_BUILD_TYPE );
        fputc( ',', out );
        write_text( out, session->m_version );
        fprintf( out, ",%s,", cfg->m_persistent ? "persistent_handles" : adapter->m_timing_mode );
        if( cfg->m_file )
            fputs( "fits,,,", out );
        else
            fprintf( out, "synthetic,%s,%" PRIu32 ",", cfg->m_pattern, cfg->m_seed );
        fprintf( out,
                 "%" PRIu32 ",%" PRIu32 ",%" PRIu32 ",%" PRIu32 ",int16,%s,%016" PRIx64
                 ",%s,%s,%s,%s,%s,%s,%s,%d,%d,%zu,%zu,%zu,%zu,%zu,%" PRIu64 ",%" PRIu64 ",1\n",
                 cfg->m_width,
                 cfg->m_height,
                 cfg->m_depth,
                 cfg->m_frames,
                 order,
                 hash,
                 adapter->m_name,
                 cfg->m_codec,
                 sample->m_difference ? sample->m_difference : cfg->m_difference,
                 cfg->m_reorder,
                 session->m_acceleration,
                 session->m_level,
                 session->m_strategy,
                 cfg->m_workers,
                 session->m_workers,
                 cfg->m_warmup,
                 cfg->m_repeat,
                 i + 1,
                 session->m_bytes,
                 sample->m_payload_bytes,
                 sample->m_encode_ns,
                 sample->m_decode_ns );
    }
    return fflush( out ) == 0 && !ferror( out );
}
#endif

/// Check the input extent independently of the backend's buffer size calculations.
static bool raw_size( const bench_case *cfg, size_t *bytes )
{
    const uint32_t axes[] = { cfg->m_width, cfg->m_height, cfg->m_depth, cfg->m_frames };
    *bytes                = sizeof( int16_t );
    for( size_t i = 0; i < sizeof( axes ) / sizeof( axes[0] ); ++i )
    {
        if( !axes[i] || *bytes > SIZE_MAX / axes[i] )
            return false;
        *bytes *= axes[i];
    }
    return true;
}

bool bench_run( const bench_case *request, const bench_adapter *adapter, FILE *output )
{
    bench_case        resolved = *request;
    const bench_case *cfg      = &resolved;
    bench_session     session  = { 0 };
    bench_sample     *samples  = NULL;
    void             *original = NULL;
    uint64_t          hash     = 0;
    bool              ok       = false;
#ifdef XRIF_PROFILE_HYBRID
    if( !profile_setup( cfg->m_codec, cfg->m_workers, cfg->m_warmup ) )
        return false;
#endif
#if BENCH_HAVE_CFITSIO
    fitsfile *file = NULL;
    if( cfg->m_file && !bench_fits_open( &file, &resolved ) )
        goto cleanup;
#else
    if( cfg->m_file )
    {
        fprintf( stderr, "FITS input unavailable. Build with XRIF_BENCHMARK_CFITSIO=ON.\n" );
        return false;
    }
#endif
    if( !raw_size( cfg, &session.m_bytes ) || !cfg->m_repeat || cfg->m_repeat > SIZE_MAX / sizeof( *samples ) ||
        cfg->m_warmup > SIZE_MAX - cfg->m_repeat )
    {
        fprintf( stderr, "Invalid or overflowing case dimensions or iteration count\n" );
        goto cleanup;
    }
    if( !adapter->m_setup( cfg, &session ) )
        goto cleanup;

    samples  = malloc( cfg->m_repeat * sizeof( *samples ) );
    original = malloc( session.m_bytes );
    if( !original || !samples )
    {
        fprintf( stderr, "Cannot allocate input or results\n" );
        goto cleanup;
    }

    if( !cfg->m_file )
        bench_generate( cfg, original, session.m_bytes );
#if BENCH_HAVE_CFITSIO
    else if( !bench_fits_read( file, cfg, original, session.m_bytes ) || !bench_fits_close( &file ) )
        goto cleanup;
#endif
    hash = fingerprint( original, session.m_bytes );
    for( size_t i = 0; i < cfg->m_warmup + cfg->m_repeat; ++i )
    {
        bench_sample sample = { 0 };
        memcpy( session.m_pixels, original, session.m_bytes );
#ifdef XRIF_PROFILE_HYBRID
        profile_sample( &sample.m_profile );
#endif
        bool valid = adapter->m_roundtrip( &session, &sample );
        if( valid && memcmp( original, session.m_pixels, session.m_bytes ) != 0 )
        {
            fprintf( stderr, "Decoded bytes differ from input\n" );
            valid = false;
        }
        if( !valid || !sample.m_payload_bytes || !sample.m_encode_ns || !sample.m_decode_ns )
        {
            bool warmup = i < cfg->m_warmup;
            fprintf( stderr, "%s %zu failed\n", warmup ? "Warm-up" : "Sample", warmup ? i + 1 : i - cfg->m_warmup + 1 );
            goto cleanup;
        }
        if( i >= cfg->m_warmup )
            samples[i - cfg->m_warmup] = sample;
    }
    ok = true;

cleanup:
#if BENCH_HAVE_CFITSIO
    if( file )
        bench_fits_close( &file );
#endif
    free( original );
    if( !adapter->m_close( &session ) )
        ok = false;
#ifdef XRIF_PROFILE_HYBRID
    if( ok && !profile_report( output, cfg, &session, hash, samples ) )
#else
    if( ok && !report( output, cfg, adapter, &session, hash, samples ) )
#endif
    {
        fprintf( stderr, "Cannot write benchmark CSV\n" );
        ok = false;
    }
    if( !ok )
        fprintf( stderr,
                 "Failed %s/%s %s/%s with %d worker(s)\n",
                 adapter->m_name,
                 cfg->m_codec,
                 cfg->m_difference,
                 cfg->m_reorder,
                 cfg->m_workers );
    free( samples );
    return ok;
}
