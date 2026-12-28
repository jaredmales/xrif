/** \file xrif_wide.c
 * \brief Prediction and packing for signed and unsigned 32-bit and 64-bit integers.
 * \ingroup xrif_files
 */
#include "xrif_size_internal.h"
#include <string.h>

/// Read a native unsigned value, including from caller storage without natural alignment.
static inline uint64_t load_sample( const char *src, size_t width, size_t i )
{
    if( width == 4 )
    {
        uint32_t x;
        memcpy( &x, src + i * width, sizeof x );
        return x;
    }
    uint64_t x;
    memcpy( &x, src + i * width, sizeof x );
    return x;
}

/// Store a native value modulo the sample width.
static inline void save_sample( char *dst, size_t width, size_t i, uint64_t value )
{
    if( width == 4 )
    {
        uint32_t x = (uint32_t)value;
        memcpy( dst + i * width, &x, sizeof x );
    }
    else
        memcpy( dst + i * width, &value, sizeof value );
}

/// Map two's-complement residuals to alternating nonnegative magnitudes.
static inline uint64_t fold( uint64_t value, size_t bits )
{
    uint64_t mask = UINT64_MAX >> ( 64 - bits );
    value &= mask;
    return ( ( value << 1 ) ^ ( 0 - ( value >> ( bits - 1 ) ) ) ) & mask;
}

/// Pack each timing field as one sequence so that timestamp jitter stays separate from counters.
static inline size_t sample_index( xrif_context h, size_t i )
{
    if( h->m_difference_method != XRIF_DIFFERENCE_TIMESPEC )
        return i;
    return ( i % h->m_frames ) * h->m_width * h->m_height * h->m_depth + i / h->m_frames;
}

xrif_error_t xrif_wide_pack( xrif_context h, int method, int inverse )
{
    xrif_geometry g;
    xrif_error_t  rv = xrif_validate_reorder( h, &g, 0, method );
    if( rv )
        return rv;
    if( !xrif_wide_integer( h ) )
        return XRIF_ERROR_INVALID_TYPE;
    const size_t width = g.m_element_bytes;
    const size_t bits  = width * 8;
    const int    prefix =
        h->m_difference_method == XRIF_DIFFERENCE_FIRST || h->m_difference_method == XRIF_DIFFERENCE_PREVIOUS0;
    const size_t   offset = prefix ? g.m_frame_bytes : 0;
    const size_t   n      = g.m_total_pixels - offset / width;
    const size_t   field  = method == XRIF_REORDER_BYTEPACK ? 8 : method == XRIF_REORDER_BITPACK ? 1 : 4;
    const size_t   group  = 8 / field;
    const size_t   stride = n / group + ( n % group != 0 );
    const unsigned mask   = ( 1u << field ) - 1;
    char          *raw    = h->m_raw_buffer + offset;
    unsigned char *packed = (unsigned char *)h->m_reordered_buffer + offset;
    if( inverse )
        memcpy( h->m_raw_buffer, h->m_reordered_buffer, offset );
    else
    {
        memcpy( h->m_reordered_buffer, h->m_raw_buffer, offset );
        size_t end = offset + stride * group * width;
        memset( h->m_reordered_buffer + end, 0, xrif_reordered_bytes( &g, h->m_frames, method ) - end );
    }
#ifndef XRIF_NO_OMP
    #pragma omp parallel for if( h->m_omp_parallel ) schedule( static )
#endif
    for( size_t k = 0; k < stride; ++k )
    {
        uint64_t lanes[8] = { 0 };
        size_t   start    = k * group;
        size_t   count    = n - start < group ? n - start : group;
        if( !inverse )
            for( size_t j = 0; j < count; ++j )
                lanes[j] = fold( load_sample( raw, width, sample_index( h, start + j ) ), bits );
        for( size_t shift = 0, plane = 0; shift < bits; shift += field, ++plane )
        {
            unsigned char *p = packed + plane * stride + k;
            if( inverse )
            {
                for( size_t j = 0; j < count; ++j )
                    lanes[j] |= (uint64_t)( ( *p >> ( field * j ) ) & mask ) << shift;
            }
            else
            {
                unsigned byte = 0;
                for( size_t j = 0; j < count; ++j )
                    byte |= (unsigned)( ( lanes[j] >> shift ) & mask ) << ( field * j );
                *p = (unsigned char)byte;
            }
        }
        if( inverse )
            for( size_t j = 0; j < count; ++j )
                save_sample( raw, width, sample_index( h, start + j ), ( lanes[j] >> 1 ) ^ ( 0 - ( lanes[j] & 1 ) ) );
    }
    return XRIF_NOERROR;
}

/// Average in offset binary. Two 32-bit limbs each sum safely over UINT32_MAX frames.
/// Divide the high limb first, then carry its remainder into the low limb. Ties round away from zero.
static uint64_t average( xrif_context h, size_t frame, size_t i, uint32_t limit )
{
    uint32_t n     = limit && limit < h->m_frames ? limit : h->m_frames;
    size_t   width = h->m_data_size;
    uint64_t bias  = h->m_type_code == XRIF_TYPECODE_INT64 || h->m_type_code == XRIF_TYPECODE_INT32
                         ? UINT64_C( 1 ) << ( width * 8 - 1 )
                         : 0;
    uint64_t high = 0, low = 0;
    for( uint64_t k = 0; k < n; ++k )
    {
        size_t   f = ( k * h->m_frames + h->m_frames / 2 ) / n;
        uint64_t x = load_sample( h->m_raw_buffer, width, f * frame + i ) ^ bias;
        high += x >> 32;
        low += (uint32_t)x;
    }
    high += low >> 32;
    uint64_t rest     = ( ( high % n ) << 32 ) | (uint32_t)low;
    uint64_t quotient = ( ( high / n ) << 32 ) | ( rest / n );
    uint64_t twice    = 2 * ( rest % n );
    return ( quotient + ( twice > n || ( twice == n && quotient >= bias ) ) ) ^ bias;
}

xrif_error_t xrif_wide_mean( xrif_context h, int inverse )
{
    xrif_geometry g;
    xrif_error_t  rv = xrif_validate_raw( h, &g, 0 );
    if( rv || ( rv = xrif_expand_mean( h, &g ) ) )
        return rv;
    if( h->m_raw_buffer_size < g.m_raw_bytes )
        return XRIF_ERROR_INSUFFICIENT_SIZE;
    xrif_handle ref         = *h;
    ref.m_frames            = 1;
    ref.m_difference_method = XRIF_DIFFERENCE_PIXELL;
    ref.m_raw_buffer += h->m_raw_size;
    ref.m_raw_size = ref.m_raw_buffer_size = g.m_frame_bytes;
    ref.m_own_raw                          = 0;
    if( inverse && ( rv = xrif_impl_undifference_pixelL( &ref ) ) )
        return rv;
    size_t frame = g.m_frame_pixels, width = g.m_element_bytes;
#ifndef XRIF_NO_OMP
    #pragma omp parallel for if( h->m_omp_parallel ) schedule( static )
#endif
    for( size_t i = 0; i < frame; ++i )
    {
        uint64_t mean = inverse ? load_sample( ref.m_raw_buffer, width, i ) : average( h, frame, i, h->m_mean_size );
        if( !inverse )
            save_sample( ref.m_raw_buffer, width, i, mean );
        for( size_t j = i; j < g.m_total_pixels - frame; j += frame )
        {
            uint64_t value = load_sample( h->m_raw_buffer, width, j );
            save_sample( h->m_raw_buffer, width, j, inverse ? value + mean : value - mean );
        }
    }
    return inverse ? XRIF_NOERROR : xrif_impl_difference_pixelL( &ref );
}

/// Count varying bits in a group of neighboring residuals.
static unsigned changes( uint64_t x )
{
    unsigned n = 0;
    for( ; x; x &= x - 1 )
        ++n;
    return n;
}

int xrif_wide_predictor( xrif_context h, size_t plane, size_t frame, int consider_mean )
{
    size_t   width = h->m_data_size;
    uint32_t limit = h->m_mean_size;
    if( !limit || limit > XRIF_MEAN_SIZE_DEFAULT )
        limit = XRIF_MEAN_SIZE_DEFAULT;
    size_t   groups    = ( frame + 7 ) / 8;
    size_t   trials    = h->m_frames > 8 ? 8 : h->m_frames - 1;
    uint64_t scores[3] = { 0 };
    for( size_t group = 0; group < groups; group += ( groups + 127 ) / 128 )
    {
        uint64_t refs[8];
        size_t   start = group * 8;
        size_t   count = frame - start < 8 ? frame - start : 8;
        if( consider_mean )
            for( size_t j = 0; j < count; ++j )
                refs[j] = average( h, frame, start + j, limit );
        for( size_t t = 0; t < trials; ++t )
        {
            size_t   f = 1 + ( 2 * t + 1 ) * (uint64_t)( h->m_frames - 1 ) / ( 2 * trials );
            uint64_t first[3], masks[3] = { 0 };
            for( size_t j = 0; j < count; ++j )
            {
                size_t   i            = f * frame + start + j;
                uint64_t x            = load_sample( h->m_raw_buffer, width, i );
                size_t   delta        = i % h->m_width ? 1 : h->m_width;
                uint64_t predictors[] = { load_sample( h->m_raw_buffer, width, i - frame ),
                                          i % plane ? load_sample( h->m_raw_buffer, width, i - delta ) : 0,
                                          consider_mean ? refs[j] : 0 };
                for( size_t k = 0; k < ( consider_mean ? 3u : 2u ); ++k )
                {
                    uint64_t residual = fold( x - predictors[k], width * 8 );
                    if( !j )
                        first[k] = residual;
                    masks[k] |= residual ^ first[k];
                }
            }
            for( size_t k = 0; k < 3; ++k )
                scores[k] += changes( masks[k] );
        }
    }
    uint64_t best = scores[0] < scores[1] ? scores[0] : scores[1];
    if( consider_mean && scores[2] * h->m_frames + scores[1] < best * h->m_frames )
        return XRIF_DIFFERENCE_MEAN;
    return scores[1] < scores[0] ? XRIF_DIFFERENCE_PIXELL : XRIF_DIFFERENCE_PREVIOUS;
}
