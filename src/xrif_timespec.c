/** \file xrif_timespec.c
 * \brief Transfer and predict sequences of timestamp records.
 * \ingroup xrif_files
 */
#include "xrif_size_internal.h"

enum
{
    billion = 1000000000
};

/// Require complete uint64_t records with one or more seconds/nanoseconds pairs.
static xrif_error_t records( xrif_context h )
{
    xrif_geometry g;
    xrif_error_t  rv = xrif_validate_raw( h, &g, sizeof( uint64_t ) );
    if( rv )
        return rv;
    if( h->m_type_code != XRIF_TYPECODE_UINT64 )
        return XRIF_ERROR_INVALID_TYPE;
    return h->m_width >= 2 && h->m_height == 1 && h->m_depth == 1 ? XRIF_NOERROR : XRIF_ERROR_INVALID_SIZE;
}

/// Parse a two's-complement seconds field without converting out-of-range unsigned values to int64_t.
static int64_t seconds( uint64_t word )
{
    return word <= INT64_MAX ? (int64_t)word : -1 - (int64_t)~word;
}

/// Convert one timestamp column after validating the entire input sequence.
static xrif_error_t
transfer( xrif_context h, uint32_t column, const struct timespec *in, struct timespec *out, size_t count )
{
    if( !in && !out )
        return XRIF_ERROR_NULLPTR;
    xrif_error_t rv = records( h );
    if( rv )
        return rv;
    if( count != h->m_frames || column >= h->m_width / 2 || count > SIZE_MAX / sizeof( struct timespec ) )
        return XRIF_ERROR_INVALID_SIZE;
    size_t    start = h->m_width % 2 + column * 2;
    uint64_t *data  = (uint64_t *)h->m_raw_buffer;
    for( size_t i = 0; i < count; ++i )
    {
        size_t j = i * h->m_width + start;
        if( in )
        {
            if( (uint64_t)in[i].tv_nsec >= billion || ( (time_t)-1 > 0 && (uint64_t)in[i].tv_sec > INT64_MAX ) )
                return XRIF_ERROR_BADARG;
        }
        else
        {
            int64_t sec = seconds( data[j] );
            if( data[j + 1] >= billion || ( (time_t)-1 > 0 && sec < 0 ) || (int64_t)(time_t)sec != sec )
                return XRIF_ERROR_BADARG;
        }
    }
    for( size_t i = 0; i < count; ++i )
    {
        size_t j = i * h->m_width + start;
        if( in )
        {
            data[j]     = (uint64_t)in[i].tv_sec;
            data[j + 1] = (uint64_t)in[i].tv_nsec;
        }
        else
        {
            out[i].tv_sec  = (time_t)seconds( data[j] );
            out[i].tv_nsec = (long)data[j + 1];
        }
    }
    return XRIF_NOERROR;
}

xrif_error_t xrif_impl_set_timespecs( xrif_context h, uint32_t column, const struct timespec *values, size_t count )
{
    return transfer( h, column, values, NULL, count );
}

xrif_error_t xrif_impl_get_timespecs( xrif_context h, uint32_t column, struct timespec *values, size_t count )
{
    return transfer( h, column, NULL, values, count );
}

/// Subtract or add two records. Carry and borrow in base 10^9 so an interval spanning a
/// second boundary has the same encoding as one within a second. Seconds wrap modulo 2^64.
static void update( uint64_t *dst, const uint64_t *prev, size_t width, int inverse )
{
    if( width % 2 )
        dst[0] = inverse ? dst[0] + prev[0] : dst[0] - prev[0];
    for( size_t i = width % 2; i < width; i += 2 )
    {
        uint64_t n = dst[i + 1], p = prev[i + 1];
        if( inverse )
        {
            dst[i] += prev[i] + ( n + p >= billion );
            dst[i + 1] = ( n + p ) % billion;
        }
        else
        {
            dst[i] -= prev[i] + ( n < p );
            dst[i + 1] = n < p ? n + billion - p : n - p;
        }
    }
}

/// Use centered fractional seconds in the payload so negative jitter stays near zero.
static void center( uint64_t *raw, size_t width, size_t frames, int inverse )
{
    for( size_t f = 1; f < frames; ++f )
        for( size_t i = width % 2 + 1; i < width; i += 2 )
        {
            uint64_t *ns = raw + f * width + i;
            if( inverse && *ns > INT64_MAX )
            {
                --ns[-1];
                *ns += billion;
            }
            else if( !inverse && *ns >= billion / 2 )
            {
                ++ns[-1];
                *ns -= billion;
            }
        }
}

xrif_error_t xrif_timespec_transform( xrif_context h, int inverse )
{
    xrif_error_t rv = records( h );
    if( rv )
        return rv;
    size_t    width = h->m_width;
    uint64_t *raw   = (uint64_t *)h->m_raw_buffer;
    for( size_t f = 0; f < h->m_frames; ++f )
        for( size_t i = width % 2 + 1; i < width; i += 2 )
            if( raw[f * width + i] + ( inverse && f ? billion / 2 : 0 ) >= billion )
                return XRIF_ERROR_BADARG;

    if( inverse )
        center( raw, width, h->m_frames, 1 );
    // Keep the first record and first interval, then store changes in the interval.
    for( size_t pass = 1; pass <= 2; ++pass )
    {
        size_t start = inverse ? 3 - pass : pass;
        for( size_t f = start; f < h->m_frames; ++f )
        {
            size_t k = inverse ? f : h->m_frames - ( f - start ) - 1;
            update( raw + k * width, raw + ( k - 1 ) * width, width, inverse );
        }
    }
    if( !inverse )
        center( raw, width, h->m_frames, 0 );
    return XRIF_NOERROR;
}
