/** \file previous.h
 * \brief Shared PREVIOUS predictors for the one-bit and two-bit experiments.
 */
#ifndef xrif_experiments_kpack_previous_h
#define xrif_experiments_kpack_previous_h

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#if defined( __x86_64__ ) && ( defined( __GNUC__ ) || defined( __clang__ ) )
    #include <immintrin.h>
    #define KPACK_AVX2 __attribute__( ( target( "avx2" ) ) )
#endif

/// Return whether the optional 32-sample implementation is available.
static bool have_avx2( void )
{
#ifdef KPACK_AVX2
    return __builtin_cpu_supports( "avx2" );
#else
    return false;
#endif
}

#ifdef KPACK_AVX2
/// Fold sixteen temporal differences, including the wrap to code 1 for −32768.
static KPACK_AVX2 inline __m256i differences( const uint16_t *raw, size_t frame )
{
    __m256i v = _mm256_sub_epi16( _mm256_loadu_si256( (const __m256i *)raw ),
                                  _mm256_loadu_si256( (const __m256i *)( raw - frame ) ) );
    return _mm256_or_si256( _mm256_slli_epi16( _mm256_abs_epi16( v ), 1 ), _mm256_srli_epi16( v, 15 ) );
}

/// Restore sixteen temporal differences and add the preceding frame modulo 65536.
static KPACK_AVX2 inline void restore( uint16_t *raw, size_t frame, __m256i code )
{
    __m256i one   = _mm256_set1_epi16( 1 );
    __m256i sign  = _mm256_or_si256( one, _mm256_slli_epi16( code, 15 ) );
    __m256i delta = _mm256_sign_epi16( _mm256_srli_epi16( code, 1 ), sign );
    delta         = _mm256_or_si256( delta, _mm256_slli_epi16( _mm256_cmpeq_epi16( code, one ), 15 ) );
    __m256i prev  = _mm256_loadu_si256( (const __m256i *)( raw - frame ) );
    _mm256_storeu_si256( (__m256i *)raw, _mm256_add_epi16( prev, delta ) );
}

#endif

/// Predict each pixel of a 2-D frame as in XRIF PREVIOUS.
static inline uint16_t prediction( const uint16_t *raw, size_t i, size_t frame, size_t width )
{
    if( i >= frame )
        return raw[i - frame];
    return i ? raw[i - ( i % width ? 1 : width )] : 0;
}

#endif
