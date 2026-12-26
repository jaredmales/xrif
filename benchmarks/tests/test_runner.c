/** \file test_runner.c
 * \brief Check benchmark verification and cleanup after a failed round trip.
 */
#include "../benchmark.h"
#include <stdlib.h>

static const bench_adapter *backend;
static size_t               calls;
static size_t               corrupt_at;

/// Corrupt one decoded byte after the real backend calls have succeeded.
static bool corrupt( bench_session *session, bench_sample *sample )
{
    if( !backend->m_roundtrip( session, sample ) )
        return false;
    if( ++calls == corrupt_at )
        session->m_pixels[session->m_bytes - 1] ^= 1;
    return true;
}

/// Reject failed warm-ups and late decode mismatches without publishing earlier samples.
static bool check_verification( bool persistent )
{
    const bench_case cfg    = { .m_persistent = persistent,
                                .m_codec      = backend->m_codec,
                                .m_difference = backend->m_difference,
                                .m_reorder    = backend->m_reorder,
                                .m_pattern    = "ramp-v1",
                                .m_seed       = 7919,
                                .m_width      = 17,
                                .m_height     = 13,
                                .m_depth      = 1,
                                .m_frames     = 3,
                                .m_workers    = 1,
                                .m_warmup     = 1,
                                .m_repeat     = 2 };
    bench_adapter    broken = *backend;
    broken.m_roundtrip      = corrupt;
    FILE *out               = tmpfile();
    if( !out )
        return false;

    bool ok = true;
    for( corrupt_at = 1; corrupt_at <= 3; ++corrupt_at )
    {
        calls = 0;
        if( bench_run( &cfg, &broken, out ) || calls != corrupt_at || ftell( out ) != 0 )
        {
            ok = false;
            break;
        }
    }
    // A fresh case must still work even with XRIF_MAX_HANDLES=1.
    if( !bench_run( &cfg, backend, out ) || ftell( out ) <= 0 )
        ok = false;
    if( fclose( out ) )
        ok = false;
    return ok;
}

/// Exercise the same failure and recovery paths for every enabled backend.
int main( void )
{
    for( size_t i = 0; bench_backends[i]; ++i )
    {
        backend = bench_backends[i];
        if( !check_verification( false ) )
            return EXIT_FAILURE;
        if( XRIF_MAX_HANDLES > 1 && backend == &bench_xrif && !check_verification( true ) )
            return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
