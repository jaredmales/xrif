/** \file bitpack.h
 * \brief Experimental fused PREVIOUS and bitpack transforms for 16-bit samples.
 */
#ifndef xrif_experiments_kpack_bitpack_h
#define xrif_experiments_kpack_bitpack_h

#include "previous.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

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

#ifdef KPACK_AVX2
/// Extract the same bit from 32 consecutive codes into each of eight planes.
static KPACK_AVX2 inline void store_planes( unsigned char *out, size_t stride, __m256i a, __m256i b )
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
static KPACK_AVX2 inline __m256i load_planes( const unsigned char *in, size_t stride )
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

/// Process complete groups past the spatial frame. The caller guarantees at least 32 samples per frame.
static KPACK_AVX2 inline size_t
bit_blocks( uint16_t *raw, unsigned char *packed, size_t stride, size_t frame, size_t count, size_t i, bool unpack )
{
    const __m256i mask = _mm256_set1_epi16( 255 );
    for( ; count - i >= 32; i += 32 )
    {
        unsigned char *p = packed + i / 8;
        if( unpack )
        {
            __m256i low  = load_planes( p, stride );
            __m256i high = load_planes( p + 8 * stride, stride );
            restore( raw + i, frame, _mm256_unpacklo_epi8( low, high ) );
            restore( raw + i + 16, frame, _mm256_unpackhi_epi8( low, high ) );
        }
        else
        {
            __m256i a = differences( raw + i, frame );
            __m256i b = differences( raw + i + 16, frame );
            store_planes( p, stride, _mm256_and_si256( a, mask ), _mm256_and_si256( b, mask ) );
            store_planes( p + 8 * stride, stride, _mm256_srli_epi16( a, 8 ), _mm256_srli_epi16( b, 8 ) );
        }
    }
    return i;
}

/// Stage one cache line per plane when all sixteen streams would hit the same L1 set.
static KPACK_AVX2 size_t
bit_series( uint16_t *raw, unsigned char *packed, size_t stride, size_t frame, size_t count, size_t i, bool unpack )
{
    if( stride % 4096 == 0 )
    {
        _Alignas( 64 ) unsigned char tile[16 * 64];
        for( ; count - i >= 512; i += 512 )
        {
            unsigned char *p = packed + i / 8;
            if( unpack )
                for( unsigned j = 0; j < 16; ++j )
                    memcpy( tile + 64 * j, p + stride * j, 64 );
            bit_blocks( raw + i, tile, 64, frame, 512, 0, unpack );
            if( !unpack )
                for( unsigned j = 0; j < 16; ++j )
                    memcpy( p + stride * j, tile + 64 * j, 64 );
        }
    }
    return bit_blocks( raw, packed, stride, frame, count, i, unpack );
}
#endif

/// Pack or unpack a validated 16-bit image series using XRIF's little-endian bitpack layout.
/** Raw and packed buffers must be disjoint and hold count samples and the full reordered allocation respectively.
 * Pass vector only after have_avx2() succeeds. Reject overlapping word planes before writing.
 */
static bool bitpack( uint16_t      *raw,
                     unsigned char *packed,
                     size_t         bytes,
                     size_t         width,
                     size_t         frame,
                     size_t         count,
                     bool           unpack,
                     bool           vector )
{
    const uint16_t one    = 1;
    const size_t   stride = 2 * ( bytes / 32 );
    if( !*(const unsigned char *)&one || stride / 2 < count / 16 + ( count % 16 != 0 ) )
        return false;
    if( !unpack )
    {
        // Every used byte is assigned exactly once. Clear only the gaps and trailing padding.
        size_t used = ( count + 7 ) / 8;
        for( unsigned j = 0; j < 16; ++j )
            memset( packed + j * stride + used, 0, stride - used );
        memset( packed + 16 * stride, 0, bytes - 16 * stride );
    }
    for( size_t i = 0; i < count; i += 8 )
    {
#ifdef KPACK_AVX2
        if( vector && i >= frame && frame >= 32 )
        {
            i = bit_series( raw, packed, stride, frame, count, i, unpack );
            if( i == count )
                break;
            vector = false;
        }
#else
        (void)vector;
#endif
        unsigned char *p   = packed + i / 8;
        uint64_t       low = 0, high = 0;
        if( unpack )
        {
            for( unsigned j = 0; j < 8; ++j )
            {
                low |= (uint64_t)p[j * stride] << ( 8 * j );
                high |= (uint64_t)p[( 8 + j ) * stride] << ( 8 * j );
            }
            low  = transpose_bits( low );
            high = transpose_bits( high );
            for( unsigned j = 0; j < 8 && i + j < count; ++j )
            {
                uint16_t code  = ( low & 255u ) | ( ( high & 255u ) << 8 );
                int      mag   = code >> 1;
                int      delta = code == 1 ? INT16_MIN : ( code & 1 ? -mag : mag );
                raw[i + j]     = prediction( raw, i + j, frame, width ) + delta;
                low >>= 8;
                high >>= 8;
            }
        }
        else
        {
            for( unsigned j = 0; j < 8 && i + j < count; ++j )
            {
                uint16_t v    = raw[i + j] - prediction( raw, i + j, frame, width );
                uint16_t code = v & 0x8000 ? 1u - 2u * v : 2u * v;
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
    }
    return true;
}
#endif
