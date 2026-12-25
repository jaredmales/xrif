/** \file xrif_bitpack_predict.c
 * \brief Combined PREVIOUS or PIXELL differencing and bitpack reordering for 16-bit samples.
 * \ingroup xrif_reorder_bitpack
 */

#include "xrif_internal.h"
#include "xrif_size_internal.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if !defined( XRIF_NO_AVX2 ) && defined( __x86_64__ ) && ( defined( __GNUC__ ) || defined( __clang__ ) )
    #include <immintrin.h>
    #define XRIF_AVX2 __attribute__( ( target( "avx2" ) ) )
#endif

/// Return whether the optional 32-sample implementation is available.
static bool have_avx2( void )
{
#ifdef XRIF_AVX2
    return __builtin_cpu_supports( "avx2" );
#else
    return false;
#endif
}

#ifdef XRIF_AVX2
/// Fold sixteen differences, including the wrap to code 1 for −32768.
static XRIF_AVX2 inline __m256i fold( __m256i v )
{
    return _mm256_or_si256( _mm256_slli_epi16( _mm256_abs_epi16( v ), 1 ), _mm256_srli_epi16( v, 15 ) );
}

/// Restore sixteen differences modulo 65536.
static XRIF_AVX2 inline __m256i unfold( __m256i code )
{
    __m256i one   = _mm256_set1_epi16( 1 );
    __m256i sign  = _mm256_or_si256( one, _mm256_slli_epi16( code, 15 ) );
    __m256i delta = _mm256_sign_epi16( _mm256_srli_epi16( code, 1 ), sign );
    return _mm256_or_si256( delta, _mm256_slli_epi16( _mm256_cmpeq_epi16( code, one ), 15 ) );
}

/// Difference one spatial vector without reading before the row or its allocation.
static XRIF_AVX2 inline __m256i spatial_delta( __m256i pixels, uint16_t seed )
{
    __m256i previous = _mm256_permute2x128_si256( _mm256_set1_epi16( seed ), pixels, 0x21 );
    return _mm256_sub_epi16( pixels, _mm256_alignr_epi8( pixels, previous, 14 ) );
}

/// Reconstruct sixteen pixels from a known left or above predictor and return the final pixel.
static XRIF_AVX2 inline uint16_t spatial_sum( uint16_t *raw, __m256i delta, uint16_t seed )
{
    // Prefix sums within each 128-bit lane, then carry the lower lane's sum into the upper lane.
    delta          = _mm256_add_epi16( delta, _mm256_slli_si256( delta, 2 ) );
    delta          = _mm256_add_epi16( delta, _mm256_slli_si256( delta, 4 ) );
    delta          = _mm256_add_epi16( delta, _mm256_slli_si256( delta, 8 ) );
    __m256i carry  = _mm256_permute2x128_si256( delta, delta, 0x08 );
    carry          = _mm256_shuffle_epi8( carry, _mm256_set1_epi16( 0x0f0e ) );
    __m256i result = _mm256_add_epi16( delta, _mm256_add_epi16( carry, _mm256_set1_epi16( seed ) ) );
    _mm256_storeu_si256( (__m256i *)raw, result );
    return (uint16_t)_mm256_extract_epi16( result, 15 );
}
#endif

/// Transpose eight bytes into eight one-bit planes, or invert the same permutation.
/** Swap fields across the diagonal, starting with individual bits and finishing with nibbles. */
static inline uint64_t transpose_bits( uint64_t x )
{
    uint64_t t = ( x ^ ( x >> 7 ) ) & UINT64_C( 0x00aa00aa00aa00aa );
    x ^= t ^ ( t << 7 );
    t = ( x ^ ( x >> 14 ) ) & UINT64_C( 0x0000cccc0000cccc );
    x ^= t ^ ( t << 14 );
    t = ( x ^ ( x >> 28 ) ) & UINT64_C( 0x00000000f0f0f0f0 );
    return x ^ t ^ ( t << 28 );
}

#ifdef XRIF_AVX2
/// Extract the same bit from 32 consecutive codes into each of eight planes.
static XRIF_AVX2 inline void store_planes( unsigned char *out, size_t stride, __m256i a, __m256i b )
{
    __m256i v = _mm256_permute4x64_epi64( _mm256_packus_epi16( a, b ), 0xd8 );
    for( int plane = 7; plane >= 0; --plane )
    {
        uint32_t word = (uint32_t)_mm256_movemask_epi8( v );
        memcpy( out + plane * stride, &word, sizeof( word ) );
        v = _mm256_add_epi8( v, v );
    }
}

/// Convert eight planes into the low or high bytes of 32 samples.
static XRIF_AVX2 inline __m256i load_planes( const unsigned char *in, size_t stride )
{
    __m256i x;
    for( unsigned j = 0; j < 8; ++j )
        memcpy( (unsigned char *)&x + 4 * j, in + j * stride, 4 );

    // Collect eight plane bytes per lane. Order lanes for unpacklo/unpackhi below.
    const __m128i order = _mm_setr_epi8( 0, 4, 8, 12, 1, 5, 9, 13, 2, 6, 10, 14, 3, 7, 11, 15 );
    x                   = _mm256_shuffle_epi8( x, _mm256_broadcastsi128_si256( order ) );
    x                   = _mm256_permutevar8x32_epi32( x, _mm256_setr_epi32( 0, 4, 2, 6, 1, 5, 3, 7 ) );

    // Four simultaneous 8x8 transposes.
    __m256i t =
        _mm256_and_si256( _mm256_xor_si256( x, _mm256_srli_epi64( x, 7 ) ), _mm256_set1_epi64x( 0x00aa00aa00aa00aa ) );
    x = _mm256_xor_si256( x, _mm256_xor_si256( t, _mm256_slli_epi64( t, 7 ) ) );
    t = _mm256_and_si256( _mm256_xor_si256( x, _mm256_srli_epi64( x, 14 ) ), _mm256_set1_epi64x( 0x0000cccc0000cccc ) );
    x = _mm256_xor_si256( x, _mm256_xor_si256( t, _mm256_slli_epi64( t, 14 ) ) );
    t = _mm256_and_si256( _mm256_xor_si256( x, _mm256_srli_epi64( x, 28 ) ), _mm256_set1_epi64x( 0x00000000f0f0f0f0 ) );
    return _mm256_xor_si256( x, _mm256_xor_si256( t, _mm256_slli_epi64( t, 28 ) ) );
}

/// Process complete 32-pixel blocks, returning the seed for the next spatial block.
/** A zero lag selects one PIXELL row. A positive lag is the size of a fully available
 * preceding frame, in samples. Each plane starts on a byte boundary.
 */
static XRIF_AVX2 inline uint16_t
bit_blocks( uint16_t *raw, unsigned char *packed, size_t stride, size_t lag, size_t count, bool unpack, uint16_t seed )
{
    const __m256i mask = _mm256_set1_epi16( 255 );
    for( size_t i = 0; i < count; i += 32 )
    {
        unsigned char *p      = packed + i / 8;
        uint16_t      *pixels = raw + i;
        if( unpack )
        {
            __m256i low  = load_planes( p, stride );
            __m256i high = load_planes( p + 8 * stride, stride );
            __m256i a    = unfold( _mm256_unpacklo_epi8( low, high ) );
            __m256i b    = unfold( _mm256_unpackhi_epi8( low, high ) );
            if( lag )
            {
                const uint16_t *prev = pixels - lag;
                a                    = _mm256_add_epi16( a, _mm256_loadu_si256( (const __m256i *)prev ) );
                b                    = _mm256_add_epi16( b, _mm256_loadu_si256( (const __m256i *)( prev + 16 ) ) );
                _mm256_storeu_si256( (__m256i *)pixels, a );
                _mm256_storeu_si256( (__m256i *)( pixels + 16 ), b );
            }
            else
            {
                seed = spatial_sum( pixels, a, seed );
                seed = spatial_sum( pixels + 16, b, seed );
            }
        }
        else
        {
            __m256i a = _mm256_loadu_si256( (const __m256i *)pixels );
            __m256i b = _mm256_loadu_si256( (const __m256i *)( pixels + 16 ) );
            if( lag )
            {
                const uint16_t *prev = pixels - lag;
                a                    = _mm256_sub_epi16( a, _mm256_loadu_si256( (const __m256i *)prev ) );
                b                    = _mm256_sub_epi16( b, _mm256_loadu_si256( (const __m256i *)( prev + 16 ) ) );
            }
            else
            {
                a    = spatial_delta( a, seed );
                b    = spatial_delta( b, pixels[15] );
                seed = pixels[31];
            }
            a = fold( a );
            b = fold( b );
            store_planes( p, stride, _mm256_and_si256( a, mask ), _mm256_and_si256( b, mask ) );
            store_planes( p + 8 * stride, stride, _mm256_srli_epi16( a, 8 ), _mm256_srli_epi16( b, 8 ) );
        }
    }
    return seed;
}

/// Stage one cache line per plane when all sixteen streams would hit the same L1 set.
static XRIF_AVX2 void
bit_series( uint16_t *raw, unsigned char *packed, size_t stride, size_t lag, size_t count, bool unpack, uint16_t seed )
{
    size_t i = 0;
    if( stride % 4096 == 0 )
    {
        _Alignas( 64 ) unsigned char tile[16 * 64];
        for( ; count - i >= 512; i += 512 )
        {
            unsigned char *p = packed + i / 8;
            if( unpack )
                for( unsigned j = 0; j < 16; ++j )
                    memcpy( tile + 64 * j, p + stride * j, 64 );
            seed = bit_blocks( raw + i, tile, 64, lag, 512, unpack, seed );
            if( !unpack )
                for( unsigned j = 0; j < 16; ++j )
                    memcpy( p + stride * j, tile + 64 * j, 64 );
        }
    }
    bit_blocks( raw + i, packed + i / 8, stride, lag, count - i, unpack, seed );
}
#endif

/// Validated buffers and sample geometry shared across disjoint worker ranges.
typedef struct
{
    uint16_t      *m_raw;    ///< Original pixels on encode and reconstructed pixels on decode.
    unsigned char *m_packed; ///< First plane of the padded bitpack buffer.
    size_t         m_stride; ///< Byte distance between planes.
    size_t         m_width;
    size_t         m_plane;   ///< Pixels in one spatial image.
    size_t         m_frame;   ///< Pixels across all depth planes of one frame.
    bool           m_spatial; ///< Use spatial prediction on every frame.
    bool           m_vector;  ///< Runtime AVX2 support.
} bitpack_series;

/// Predict a spatial pixel from its left neighbor or the pixel above a row start.
static inline uint16_t spatial_prediction( const uint16_t *raw, size_t i, size_t width, size_t plane )
{
    if( i % width )
        return raw[i - 1];
    return i % plane ? raw[i - width] : 0;
}

/// Predict a sample using the configured spatial or temporal method.
static inline uint16_t prediction( const bitpack_series *series, size_t i )
{
    if( !series->m_spatial && i >= series->m_frame )
        return series->m_raw[i - series->m_frame];
    return spatial_prediction( series->m_raw, i, series->m_width, series->m_plane );
}

/// Fold one 16-bit residual using the bitpack sign convention.
static inline uint16_t fold_scalar( uint16_t v )
{
    return v & 0x8000 ? 1u - 2u * v : 2u * v;
}

/// Count the bit planes with both zeros and ones in a sampled group.
static inline unsigned mixed_planes( uint16_t mask )
{
    unsigned count = 0;
    while( mask )
    {
        mask &= mask - 1;
        ++count;
    }
    return count;
}

int xrif_choose_predictor( xrif_context handle, size_t plane, size_t frame )
{
    // PREVIOUS also uses spatial prediction on frame zero.
    if( handle->m_frames == 1 )
        return XRIF_DIFFERENCE_PIXELL;

    const uint16_t *raw      = (const uint16_t *)handle->m_raw_buffer;
    const size_t    groups   = ( frame + 7 ) / 8;
    const size_t    step     = ( groups + 511 ) / 512;
    unsigned        temporal = 0, spatial = 0;
    for( size_t f = 1; f < handle->m_frames && f <= 4; ++f )
    {
        // Vary the offset within each stratum to avoid sampling the same columns in every row.
        for( size_t first = 0, k = 0; first < groups; first += step, ++k )
        {
            size_t   span  = groups - first < step ? groups - first : step;
            size_t   start = 8 * ( first + ( 37 * k + 13 * f ) % span );
            size_t   n     = frame - start < 8 ? frame - start : 8;
            uint16_t t0 = 0, s0 = 0, tmask = 0, smask = 0;
            for( size_t j = 0; j < n; ++j )
            {
                size_t   i = f * frame + start + j;
                uint16_t t = fold_scalar( raw[i] - raw[i - frame] );
                uint16_t s = fold_scalar( raw[i] - spatial_prediction( raw, i, handle->m_width, plane ) );
                if( j == 0 )
                {
                    t0 = t;
                    s0 = s;
                }
                tmask |= t ^ t0;
                smask |= s ^ s0;
            }
            temporal += mixed_planes( tmask );
            spatial += mixed_planes( smask );
        }
    }
    return spatial < temporal ? XRIF_DIFFERENCE_PIXELL : XRIF_DIFFERENCE_PREVIOUS;
}

/// Pack or unpack samples in [first, end).
/** Writers own complete plane bytes except at the end of the series. Readers can share a
 * plane byte at a frame or worker boundary, but reconstruct only their own samples.
 */
static void transform_range( const bitpack_series *series, size_t first, size_t end, bool unpack )
{
    uint16_t    *raw    = series->m_raw;
    const size_t stride = series->m_stride;
    for( size_t i = first; i < end; )
    {
#ifdef XRIF_AVX2
        if( series->m_vector && i % 8 == 0 && end - i >= 32 )
        {
            const bool spatial = series->m_spatial || i < series->m_frame;
            size_t     n       = end - i;
            if( spatial )
            {
                // Do not let a prefix sum cross a row. A scalar group can straddle a boundary.
                size_t remaining = series->m_width - i % series->m_width;
                if( n > remaining )
                    n = remaining;
            }
            // Finish a spatial row with an overlapping vector if at least one full byte remains.
            // The overlap stays within this worker's row segment and recomputes identical pixels.
            const size_t tail = spatial ? ( n % 32 ) & ~(size_t)7 : 0;
            n -= n % 32;
            if( n && ( spatial || series->m_frame >= 32 ) )
            {
                bit_series( raw + i,
                            series->m_packed + i / 8,
                            stride,
                            spatial ? 0 : series->m_frame,
                            n,
                            unpack,
                            spatial ? prediction( series, i ) : 0 );
                i += n;
                if( tail )
                {
                    i += tail;
                    size_t last = i - 32;
                    bit_series(
                        raw + last, series->m_packed + last / 8, stride, 0, 32, unpack, prediction( series, last ) );
                }
                continue;
            }
        }
#endif
        unsigned char *p    = series->m_packed + i / 8;
        const unsigned skip = i % 8;
        size_t         n    = end - i < 8 - skip ? end - i : 8 - skip;
        uint64_t       low = 0, high = 0;
        if( unpack )
        {
            for( unsigned j = 0; j < 8; ++j )
            {
                low |= (uint64_t)p[j * stride] << ( 8 * j );
                high |= (uint64_t)p[( 8 + j ) * stride] << ( 8 * j );
            }
            low  = transpose_bits( low ) >> ( 8 * skip );
            high = transpose_bits( high ) >> ( 8 * skip );
            for( unsigned j = 0; j < n; ++j )
            {
                uint16_t code  = ( low & 255u ) | ( ( high & 255u ) << 8 );
                int      mag   = code >> 1;
                int      delta = code == 1 ? INT16_MIN : ( code & 1 ? -mag : mag );
                raw[i + j]     = prediction( series, i + j ) + delta;
                low >>= 8;
                high >>= 8;
            }
        }
        else
        {
            for( unsigned j = 0; j < n; ++j )
            {
                uint16_t v    = raw[i + j] - prediction( series, i + j );
                uint16_t code = fold_scalar( v );
                low |= (uint64_t)( code & 255u ) << ( 8 * j );
                high |= (uint64_t)( code >> 8 ) << ( 8 * j );
            }
            low  = transpose_bits( low );
            high = transpose_bits( high );
            for( unsigned j = 0; j < 8; ++j )
            {
                p[j * stride]         = (unsigned char)( low >> ( 8 * j ) );
                p[( 8 + j ) * stride] = (unsigned char)( high >> ( 8 * j ) );
            }
        }
        i += n;
    }
}

xrif_error_t xrif_bitpack_predict( xrif_context handle, int unpack )
{
    xrif_geometry       geometry;
    xrif_bitpack_layout layout;
    xrif_error_t        rv = xrif_validate_bitpack( handle, &geometry, &layout );
    if( rv != XRIF_NOERROR )
        return rv;

    const size_t   count  = layout.m_pixels;
    const size_t   frame  = geometry.m_frame_pixels;
    const size_t   stride = sizeof( uint16_t ) * layout.m_stride;
    unsigned char *packed = (unsigned char *)handle->m_reordered_buffer;
    if( !unpack )
    {
        // The kernels overwrite every used byte, including zero bits in the final byte.
        const size_t used = ( count + 7 ) / 8;
        for( unsigned j = 0; j < 16; ++j )
            memset( packed + j * stride + used, 0, stride - used );
        memset( packed + 16 * stride, 0, layout.m_bytes - 16 * stride );
    }
    const bitpack_series series = { .m_raw     = (uint16_t *)handle->m_raw_buffer,
                                    .m_packed  = packed,
                                    .m_stride  = stride,
                                    .m_width   = handle->m_width,
                                    .m_plane   = geometry.m_plane_pixels,
                                    .m_frame   = frame,
                                    .m_spatial = handle->m_difference_method == XRIF_DIFFERENCE_PIXELL,
                                    .m_vector  = have_avx2() };

#ifndef XRIF_NO_OMP
    if( handle->m_omp_parallel > 0 && !unpack )
    {
        // Each block starts at a word boundary in every plane. Input pixels are read-only.
        const size_t block = 4096;
    #pragma omp parallel for schedule( static )
        for( size_t i = 0; i < count; i += block )
            transform_range( &series, i, count - i < block ? count : i + block, false );
        return XRIF_NOERROR;
    }
    if( handle->m_omp_parallel > 0 && unpack && series.m_spatial )
    {
        // Every plane starts with a literal, so its rows can be reconstructed independently of other planes.
        const size_t plane = series.m_plane;
    #pragma omp parallel for schedule( static )
        for( size_t i = 0; i < count; i += plane )
            transform_range( &series, i, i + plane, true );
        return XRIF_NOERROR;
    }
    if( handle->m_omp_parallel > 0 && unpack && frame > 512 )
    {
        // Complete the spatial predictor before any temporal reads. Identical static schedules
        // keep each pixel on the same worker across frames without a barrier per frame.
        transform_range( &series, 0, frame, true );
        const size_t block = 512;
    #pragma omp parallel
        {
            for( size_t offset = frame; offset < count; offset += frame )
            {
    #pragma omp for schedule( static ) nowait
                for( size_t i = 0; i < frame; i += block )
                    transform_range( &series, offset + i, offset + ( frame - i < block ? frame : i + block ), true );
            }
        }
        return XRIF_NOERROR;
    }
#endif
    transform_range( &series, 0, count, unpack );
    return XRIF_NOERROR;
}
