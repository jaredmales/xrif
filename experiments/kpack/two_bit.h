/** \file two_bit.h
 * \brief Experimental two-bit packing for 16-bit PREVIOUS differences.
 */
#ifndef xrif_experiments_kpack_two_bit_h
#define xrif_experiments_kpack_two_bit_h

#include "previous.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/// Transpose four bytes of four two-bit fields, reversing both axes.
/** Sample zero supplies the most significant pair in each output byte.
 * Exchanges across the anti-diagonal span 8 + 2 bits, then twice that.
 * Applying the same permutation again recovers the four samples.
 */
static inline uint32_t transpose( uint32_t x )
{
    uint32_t t = ( x ^ ( x >> 10 ) ) & 0x00330033u;
    x ^= t ^ ( t << 10 );
    t = ( x ^ ( x >> 20 ) ) & 0x00000f0fu;
    return x ^ t ^ ( t << 20 );
}

#ifdef KPACK_AVX2
/// Transpose eight groups of four bytes in parallel.
static KPACK_AVX2 inline __m256i transpose8( __m256i x )
{
    __m256i t = _mm256_and_si256( _mm256_xor_si256( x, _mm256_srli_epi32( x, 10 ) ), _mm256_set1_epi32( 0x00330033 ) );
    x         = _mm256_xor_si256( x, _mm256_xor_si256( t, _mm256_slli_epi32( t, 10 ) ) );
    t         = _mm256_and_si256( _mm256_xor_si256( x, _mm256_srli_epi32( x, 20 ) ), _mm256_set1_epi32( 0x00000f0f ) );
    return _mm256_xor_si256( x, _mm256_xor_si256( t, _mm256_slli_epi32( t, 20 ) ) );
}

/// Store four two-bit planes from the low or high bytes of 32 codes.
static KPACK_AVX2 inline void scatter( unsigned char *out, size_t stride, __m256i a, __m256i b )
{
    // Undo the 128-bit lane interleaving of packus, then group bytes by plane.
    __m256i       x     = _mm256_permute4x64_epi64( _mm256_packus_epi16( a, b ), 0xd8 );
    const __m128i order = _mm_setr_epi8( 3, 7, 11, 15, 2, 6, 10, 14, 1, 5, 9, 13, 0, 4, 8, 12 );
    x                   = _mm256_shuffle_epi8( transpose8( x ), _mm256_broadcastsi128_si256( order ) );
    x                   = _mm256_permutevar8x32_epi32( x, _mm256_setr_epi32( 0, 4, 1, 5, 2, 6, 3, 7 ) );
    for( unsigned j = 0; j < 4; ++j )
        memcpy( out + j * stride, (const unsigned char *)&x + 8 * j, 8 );
}

/// Load and interleave four two-bit planes for 32 codes.
static KPACK_AVX2 inline __m256i gather( const unsigned char *in, size_t stride )
{
    __m256i x;
    for( unsigned j = 0; j < 4; ++j )
        memcpy( (unsigned char *)&x + 8 * j, in + j * stride, 8 );
    x                   = _mm256_permutevar8x32_epi32( x, _mm256_setr_epi32( 0, 2, 4, 6, 1, 3, 5, 7 ) );
    const __m128i order = _mm_setr_epi8( 12, 8, 4, 0, 13, 9, 5, 1, 14, 10, 6, 2, 15, 11, 7, 3 );
    x                   = transpose8( _mm256_shuffle_epi8( x, _mm256_broadcastsi128_si256( order ) ) );
    return _mm256_permute4x64_epi64( x, 0xd8 );
}

/// Pack complete temporal blocks and return the first unconsumed sample index.
static KPACK_AVX2 size_t pack_blocks( const uint16_t *raw, unsigned char *out, size_t frame, size_t count, size_t i )
{
    size_t        stride = ( count + 3 ) / 4;
    const __m256i mask   = _mm256_set1_epi16( 255 );
    for( ; count - i >= 32; i += 32 )
    {
        __m256i a = differences( raw + i, frame );
        __m256i b = differences( raw + i + 16, frame );
        scatter( out + i / 4, stride, _mm256_and_si256( a, mask ), _mm256_and_si256( b, mask ) );
        scatter( out + i / 4 + 4 * stride, stride, _mm256_srli_epi16( a, 8 ), _mm256_srli_epi16( b, 8 ) );
    }
    return i;
}

/// Unpack complete temporal blocks. The preceding 32 samples must already be reconstructed.
static KPACK_AVX2 size_t unpack_blocks( uint16_t *raw, const unsigned char *in, size_t frame, size_t count, size_t i )
{
    size_t stride = ( count + 3 ) / 4;
    for( ; count - i >= 32; i += 32 )
    {
        __m256i low  = gather( in + i / 4, stride );
        __m256i high = gather( in + i / 4 + 4 * stride, stride );
        restore( raw + i, frame, _mm256_unpacklo_epi8( low, high ) );
        restore( raw + i + 16, frame, _mm256_unpackhi_epi8( low, high ) );
    }
    return i;
}
#endif

/// Pack or unpack one validated 16-bit cube with one image plane per frame.
/** The disjoint buffers hold count samples and 8 * ceil(count / 4) bytes, respectively.
 * The scalar loop owns frame zero, any group spanning its end, and the final partial group.
 * Pass vector only after have_avx2() succeeds. Unpacking is sequential across frames.
 */
static void
two_bit( uint16_t *raw, unsigned char *packed, size_t width, size_t frame, size_t count, bool unpack, bool vector )
{
    const size_t stride = ( count + 3 ) / 4;
    for( size_t i = 0; i < count; i += 4 )
    {
#ifdef KPACK_AVX2
        if( vector && i >= frame && frame >= 32 )
        {
            i = unpack ? unpack_blocks( raw, packed, frame, count, i ) : pack_blocks( raw, packed, frame, count, i );
            if( i == count )
                break;
            vector = false;
        }
#else
        (void)vector;
#endif
        unsigned char *p   = packed + i / 4;
        uint32_t       low = 0, high = 0;
        if( !unpack )
        {
            for( unsigned j = 0; j < 4 && i + j < count; ++j )
            {
                uint16_t v    = raw[i + j] - prediction( raw, i + j, frame, width );
                uint16_t code = v & 0x8000 ? 1u - 2u * v : 2u * v;
                low |= ( code & 255u ) << ( 8 * j );
                high |= (uint32_t)( code >> 8 ) << ( 8 * j );
            }
            low  = transpose( low );
            high = transpose( high );
            for( unsigned j = 0; j < 4; ++j )
            {
                p[j * stride]         = (unsigned char)( low >> ( 24 - 8 * j ) );
                p[( j + 4 ) * stride] = (unsigned char)( high >> ( 24 - 8 * j ) );
            }
        }
        else
        {
            for( unsigned j = 0; j < 4; ++j )
            {
                low  = ( low << 8 ) | p[j * stride];
                high = ( high << 8 ) | p[( j + 4 ) * stride];
            }
            low  = transpose( low );
            high = transpose( high );
            for( unsigned j = 0; j < 4 && i + j < count; ++j )
            {
                uint16_t code  = ( low & 255u ) | ( ( high & 255u ) << 8 );
                int      mag   = code >> 1;
                int      delta = code == 1 ? INT16_MIN : ( code & 1 ? -mag : mag );
                raw[i + j]     = prediction( raw, i + j, frame, width ) + delta;
                low >>= 8;
                high >>= 8;
            }
        }
    }
}
#endif
