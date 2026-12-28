/** \file xrif_paeth.c
 * \brief Paeth prediction for integer images and temporal reference planes.
 * \ingroup xrif_files
 */
#include "xrif_size_internal.h"
#include <stdlib.h>

/// Compare distances to left + above - corner without constructing that sum.
/// Opposite sides of the corner cancel. Otherwise the corner cannot win.
/// Ties favor left, then above, then the corner.
static inline uint64_t paeth( uint64_t left, uint64_t above, uint64_t corner )
{
    uint64_t dl = above > corner ? above - corner : corner - above;
    uint64_t da = left > corner ? left - corner : corner - left;
    if( ( left < corner ) != ( above < corner ) )
    {
        uint64_t dc = dl > da ? dl - da : da - dl;
        if( dc < dl && dc < da )
            return corner;
    }
    return dl <= da ? left : above;
}

/// Read native integer bits in the selected width.
static inline uint64_t get( const void *pixels, size_t i, size_t width )
{
    switch( width )
    {
    case 1:
        return ( (const uint8_t *)pixels )[i];
    case 2:
        return ( (const uint16_t *)pixels )[i];
    case 4:
        return ( (const uint32_t *)pixels )[i];
    default:
        return ( (const uint64_t *)pixels )[i];
    }
}

/// Write a residual or reconstructed sample modulo its width.
static inline void put( void *pixels, size_t i, size_t width, uint64_t value )
{
    switch( width )
    {
    case 1:
        ( (uint8_t *)pixels )[i] = (uint8_t)value;
        break;
    case 2:
        ( (uint16_t *)pixels )[i] = (uint16_t)value;
        break;
    case 4:
        ( (uint32_t *)pixels )[i] = (uint32_t)value;
        break;
    default:
        ( (uint64_t *)pixels )[i] = value;
    }
}

/// Process a 16-bit plane by rows. Widening to int permits direct distance calculations.
static void paeth16( uint16_t *p, size_t w, size_t height, int bias, int inverse )
{
    for( size_t row = 0; row < height; ++row )
    {
        size_t    y     = inverse ? row : height - 1 - row;
        uint16_t *line  = p + y * w;
        uint16_t *above = y ? line - w : NULL;
        if( inverse && above )
            line[0] += above[0];
        for( size_t col = 1; col < w; ++col )
        {
            size_t x    = inverse ? col : w - col;
            int    a    = line[x - 1] ^ bias;
            int    pred = a;
            if( above )
            {
                int b  = above[x] ^ bias;
                int c  = above[x - 1] ^ bias;
                int dl = abs( b - c ), da = abs( a - c ), dc = abs( a + b - 2 * c );
                pred = dl <= da && dl <= dc ? a : da <= dc ? b : c;
            }
            line[x] = inverse ? line[x] + ( pred ^ bias ) : line[x] - ( pred ^ bias );
        }
        if( !inverse && above )
            line[0] -= above[0];
    }
}

xrif_error_t xrif_paeth_transform( xrif_context h, int inverse )
{
    xrif_geometry g;
    xrif_error_t  rv = xrif_validate_raw( h, &g, 0 );
    if( rv )
        return rv;
    if( h->m_type_code < XRIF_TYPECODE_UINT8 || h->m_type_code > XRIF_TYPECODE_INT64 )
        return XRIF_ERROR_INVALID_TYPE;
    const size_t w = h->m_width, bytes = g.m_element_bytes;
    // Offset binary preserves distances within signed samples, including the extrema.
    const uint64_t bias = h->m_type_code % 2 ? 0 : UINT64_C( 1 ) << ( 8 * bytes - 1 );
#ifndef XRIF_NO_OMP
    #pragma omp parallel for if( h->m_omp_parallel ) schedule( static )
#endif
    for( size_t plane = 0; plane < g.m_total_pixels / g.m_plane_pixels; ++plane )
    {
        void *p = h->m_raw_buffer + plane * g.m_plane_pixels * bytes;
        if( bytes == 2 )
        {
            paeth16( p, w, h->m_height, (int)bias, inverse );
            continue;
        }
        for( size_t k = 1; k < g.m_plane_pixels; ++k )
        {
            size_t   i = inverse ? k : g.m_plane_pixels - k;
            uint64_t pred;
            if( i < w )
                pred = get( p, i - 1, bytes );
            else if( i % w == 0 )
                pred = get( p, i - w, bytes );
            else
                pred = paeth( get( p, i - 1, bytes ) ^ bias,
                              get( p, i - w, bytes ) ^ bias,
                              get( p, i - w - 1, bytes ) ^ bias ) ^
                       bias;
            uint64_t x = get( p, i, bytes );
            put( p, i, bytes, inverse ? x + pred : x - pred );
        }
    }
    return XRIF_NOERROR;
}

xrif_error_t xrif_reference_transform( xrif_context h, int inverse )
{
    if( h->m_difference_method == XRIF_DIFFERENCE_MEAN_PAETH )
        return xrif_paeth_transform( h, inverse );
    return inverse ? xrif_impl_undifference_pixelL( h ) : xrif_impl_difference_pixelL( h );
}
