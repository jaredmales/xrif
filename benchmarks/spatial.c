/** \file spatial.c
 * \brief Benchmark causal fixed-window prediction on signed 16-bit planes.
 */
#include "benchmark.h"

/// Average available neighbors in offset binary, truncating toward the lower intensity.
/// Visit 3 neighbors for 2x2 or up to 76 neighbors for 9x9. At the origin predict zero.
static int prediction( const int16_t *plane, size_t w, size_t x, size_t y, unsigned window )
{
    if( !( x || y ) )
        return 0;
    size_t left = window == 2 ? 1 : 4, right = window == 2 ? 0 : 4;
    size_t first = x > left ? x - left : 0;
    size_t end   = w - x > right ? x + right + 1 : w;
    size_t top   = y >= window ? y - window + 1 : 0;
    int    sum = 0, count = 0;
    for( size_t row = top; row <= y; ++row )
        for( size_t col = first; col < ( row == y ? x : end ); ++col )
        {
            sum += plane[row * w + col] + 32768;
            ++count;
        }
    return sum / count - 32768;
}

void bench_spatial( xrif_t id, unsigned window, bool inverse )
{
    int16_t *pixels = (int16_t *)xrif_raw_buffer( id );
    size_t   w = xrif_width( id ), plane = w * xrif_height( id );
    size_t   planes = (size_t)xrif_frames( id ) * xrif_depth( id );
#if BENCH_OPENMP
    int         workers = xrif_omp_numthreads( id );
    #pragma omp parallel for if( workers > 1 ) num_threads( workers ) schedule( static )
#endif
    for( size_t k = 0; k < planes; ++k )
    {
        int16_t *p = pixels + k * plane;
        for( size_t j = 0; j < plane; ++j )
        {
            size_t i             = inverse ? j : plane - 1 - j;
            int    pred          = prediction( p, w, i % w, i / w, window );
            ( (uint16_t *)p )[i] = inverse ? p[i] + pred : p[i] - pred;
        }
    }
}
