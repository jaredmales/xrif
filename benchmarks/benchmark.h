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
#ifdef XRIF_PROFILE_HYBRID
    #include "hybrid_profile.h"
#endif

#if defined( _OPENMP ) && !defined( XRIF_NO_OMP )
    #define BENCH_OPENMP 1
#else
    #define BENCH_OPENMP 0
#endif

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
#ifdef XRIF_PROFILE_HYBRID
    hybrid_profile m_profile;
#endif
} bench_sample;

/// Implementation of the temporal mean predictor or a benchmark control.
typedef enum
{
    BENCH_MEAN_OFF,
    BENCH_MEAN_STAGED,
    BENCH_MEAN_EMA,
    BENCH_MEAN_MOVING,
    BENCH_MEDIAN_MOVING,
    BENCH_MEAN_FUSED,
    BENCH_MEAN_TILED,
    BENCH_MEAN_NATIVE
} bench_mean_mode;

/// Backend state and effective settings for the current case.
typedef struct
{
    unsigned                 m_window; ///< Experimental fixed spatial predictor, 2 or 9. Zero selects the native path.
    bench_mean_mode          m_mean;         ///< Effective mean implementation for the checked geometry.
    uint32_t                 m_mean_limit;   ///< Reference sample limit or window length, zero for the full cube.
    bool                     m_auto;         ///< Select the XRIF predictor on each encode.
    xrif_t                   m_id;           ///< Owned XRIF handle, or XRIF_NULL_HANDLE before creation.
    xrif_t                   m_decode_id;    ///< Optional decoder borrowing the encoder buffers.
    xrif_t                   m_mean_id;      ///< Optional PIXELL handle borrowing the appended mean frame.
    size_t                   m_frame_pixels; ///< Samples in one mean frame across all depth planes.
    char                    *m_pixels;       ///< Writable backend buffer for the original input and decoded output.
    unsigned char           *m_payload;      ///< Owned single payload buffer for stock Rice and Blosc2.
    int                      m_capacity;     ///< Writable bytes in m_payload, checked against the codec limit.
    struct blosc2_context_s *m_encoder, *m_decoder; ///< Owned Blosc2 contexts, otherwise NULL.
    struct bench_jxl_state  *m_jxl;                 ///< Owned image buffers and per-worker JPEG XL contexts.
    size_t                   m_bytes;               ///< Uncompressed pixel bytes, excluding any padding.
    int                      m_workers;             ///< Observed team size, or one for serial execution.
    char                     m_versions[96];        ///< Storage for formatted codec versions.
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
#if BENCH_HAVE_JXL
extern const bench_adapter bench_jxl;
#endif

/// Set and probe the OpenMP team before timing, or require a single worker without OpenMP.
bool bench_set_workers( int requested, int *observed );

/// Invalidate all original pixels before decoding from separately stored comparison payloads.
void bench_invalidate_pixels( bench_session *session );

/// Apply or reverse a fixed spatial window on a checked INT16 handle.
void bench_spatial( xrif_t id, unsigned window, bool inverse );

/// Difference or reconstruct a checked INT16 cube with an extra frame of storage at the end.
/** Forward writes the rounded mean to the extra frame. Inverse reads it without recomputing it.
 * The caller applies PIXELL to that frame separately. A zero limit selects all frames.
 * Dimensions and worker count must be positive.
 */
void bench_mean_predict( int16_t *pixels, size_t frame, uint32_t frames, int workers, bool inverse, uint32_t limit );

/// Apply or undo exponential mean prediction on a checked INT16 cube.
/** The last, extra frame stores the rounded mean of the first min(frames, 100) images.
 * On inverse the caller must restore this seed before reconstructing the residuals.
 */
void bench_ema_predict( int16_t *pixels, size_t frame, uint32_t frames, int workers, bool inverse );

/// Apply or undo a trailing 100-frame mean or median on a checked INT16 cube.
/** The extra frame holds the rounded statistic for the first min(frames, 100) images.
 * Restore this seed before calling the inverse. Each later prediction excludes the current image.
 */
void bench_moving_predict( int16_t *pixels, size_t frame, uint32_t frames, int workers, bool inverse, bool median );

/// Resolve native MEAN and its benchmark controls. Optionally return the sample limit (zero for all frames).
bench_mean_mode bench_mean_method( const char *name, uint32_t *limit );

/// Encode or decode a checked mean case, including the appended PIXELL reference.
xrif_error_t bench_mean_transfer( bench_session *s, xrif_t id, bool decode );

/// Print the capabilities compiled into the XRIF adapter.
void bench_list_xrif( void );

/// Fill a checked, even-sized buffer with native 16-bit samples.
void bench_generate( const bench_case *cfg, void *pixels, size_t bytes );

/// Read elapsed nanoseconds (thread CPU time in the profiler), returning zero on failure or overflow.
uint64_t bench_now_ns( void );

/// Reject failed or unresolved clock readings before computing a duration.
bool bench_elapsed( const char *name, uint64_t start, uint64_t end, uint64_t *ns );

#ifdef XRIF_PROFILE_HYBRID
/// Write the diagnostic CSV after all Hybrid round trips and cleanup succeeded.
bool profile_report(
    FILE *out, const bench_case *cfg, const bench_session *session, uint64_t hash, const bench_sample *samples );
#endif

/// Run a validated case and write CSV only after all iterations and cleanup succeed.
bool bench_run( const bench_case *cfg, const bench_adapter *adapter, FILE *output );

#endif
