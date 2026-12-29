/** \file hybrid_profile.h
 * \brief Private trace points for the single-worker Hybrid diagnostic build.
 */
#ifndef xrif_benchmarks_hybrid_profile_h
#define xrif_benchmarks_hybrid_profile_h

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/// CPU times in nanoseconds for a single plane. Zlib transfer includes its reset.
typedef struct
{
    size_t   m_stored;
    uint64_t m_total, m_sampler, m_init, m_transfer, m_end;
    bool     m_skipped, m_zlib;
} hybrid_plane_profile;

/// One direction of a verified round trip, including all plane slots and padding assembly.
typedef struct
{
    hybrid_plane_profile m_planes[16];
    uint64_t             m_assembly;
    size_t               m_stride;
} hybrid_direction_profile;

typedef struct
{
    hybrid_direction_profile m_direction[2]; ///< Encode followed by decode.
} hybrid_profile;

/// Validate the single-worker configuration before initializing the case.
bool profile_setup( const char *codec, int workers, size_t warmup );
/// Borrow the zeroed counters for one round trip.
void profile_sample( hybrid_profile *sample );
/// Select the direction and optionally capture the packed planes on the first warm-up.
void profile_begin( int decoding, const char *packed, size_t stride );
/// Start timing one plane.
void profile_plane( int index );
/// Record the literal decision and the time spent sampling the plane.
void profile_sampled( int skipped );
/// Start timing zlib initialization.
void profile_zlib_start( void );
/// Record initialization and start the bounded stream transfer.
void profile_zlib_ready( void );
/// Record the transfer and start timing cleanup.
void profile_zlib_done( void );
/// Close one plane interval and record its on-wire length.
void profile_finish( size_t stored );
/// Start timing the ordered assembly or the prefix and padding copies.
void profile_assembly( void );
/// Finish the current direction.
void profile_end( void );

#endif
