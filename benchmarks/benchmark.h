/** \file benchmark.h
 * \brief Private interface for running and verifying one benchmark case.
 */
#ifndef xrif_benchmarks_benchmark_h
#define xrif_benchmarks_benchmark_h

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <xrif.h>

/// Requested settings for one invocation. Strings are borrowed until the run ends.
typedef struct
{
    const char *m_codec;
    const char *m_difference;
    const char *m_reorder;
    const char *m_pattern;
    const char *m_file;        ///< Local FITS path, or NULL for synthetic data.
    uint32_t    m_first_frame; ///< Zero-based starting frame in the FITS cube.
    uint32_t    m_seed;
    uint32_t    m_width, m_height, m_depth, m_frames; ///< Zero frames selects the remainder on FITS input.
    bool        m_persistent;                         ///< Use separate persistent XRIF encoder and decoder handles.
    int         m_workers;
    size_t      m_warmup, m_repeat;
} bench_case;

/// Measurements from a single verified round trip.
typedef struct
{
    const char *m_difference; ///< Selected predictor label for automatic cases, otherwise NULL.
    size_t      m_payload_bytes;
    uint64_t    m_encode_ns, m_decode_ns;
} bench_sample;

/// Backend state and effective settings for the current case.
typedef struct
{
    bool                     m_auto;      ///< Select the XRIF predictor on each encode.
    xrif_t                   m_id;        ///< Owned XRIF handle, or XRIF_NULL_HANDLE before creation.
    xrif_t                   m_decode_id; ///< Optional decoder borrowing the encoder buffers.
    char                    *m_pixels;    ///< Writable backend buffer for the original input and decoded output.
    unsigned char           *m_payload;   ///< Owned compressed buffer for the comparison backends.
    int                      m_capacity;  ///< Writable comparison payload bytes, checked against the codec limit.
    struct blosc2_context_s *m_encoder, *m_decoder; ///< Owned Blosc2 contexts, otherwise NULL.
    size_t                   m_bytes;               ///< Uncompressed pixel bytes, excluding any padding.
    int                      m_workers;             ///< Observed team size, or one for serial execution.
    char                     m_versions[96];        ///< Combined version label for hybrid compression.
    const char              *m_version;             ///< Codec version string valid through reporting.
    char                     m_acceleration[16], m_level[16], m_strategy[16]; ///< Empty when inapplicable.
} bench_session;

/// Backend operations. The runner calls close even after a partially completed setup.
typedef struct
{
    const char *m_name;
    const char *m_timing_mode;
    const char *m_codec, *m_difference, *m_reorder; ///< Default settings, fixed for comparison backends.
    bool ( *m_setup )( const bench_case *cfg, bench_session *session );
    bool ( *m_roundtrip )( bench_session *session, bench_sample *sample );
    bool ( *m_close )( bench_session *session );
} bench_adapter;

/// Null-terminated list of compiled backends, with the default first.
extern const bench_adapter *const bench_backends[];
extern const bench_adapter        bench_xrif;
#if BENCH_HAVE_RICE
extern const bench_adapter bench_rice;
#endif
#if BENCH_HAVE_BLOSC2
extern const bench_adapter bench_blosc2;
#endif

/// Print the capabilities compiled into the XRIF adapter.
void bench_list_xrif( void );

/// Fill a checked, even-sized buffer with native 16-bit samples.
void bench_generate( const bench_case *cfg, void *pixels, size_t bytes );

/// Read monotonic nanoseconds, returning zero on clock failure or overflow.
uint64_t bench_now_ns( void );

/// Reject failed or unresolved clock readings before computing a duration.
bool bench_elapsed( const char *name, uint64_t start, uint64_t end, uint64_t *ns );

/// Run a validated case and write CSV only after all iterations and cleanup succeed.
bool bench_run( const bench_case *cfg, const bench_adapter *adapter, FILE *output );

#endif
