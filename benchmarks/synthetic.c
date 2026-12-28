/** \file synthetic.c
 * \brief Generate reproducible 16-bit benchmark inputs.
 */
#include "benchmark.h"
#include <string.h>

void bench_generate( const bench_case *cfg, void *pixels, size_t bytes )
{
    uint16_t *samples = pixels;
    uint32_t  state   = cfg->m_seed;
    if( strcmp( cfg->m_pattern, "ramp-v1" ) == 0 )
    {
        for( size_t i = 0; i < bytes / sizeof( *samples ); ++i )
            samples[i] = ( 173u * i + state ) % 16384u;
    }
    else
    {
        // noise-v1 uses the high half of each successive 32-bit LCG state.
        for( size_t i = 0; i < bytes / sizeof( *samples ); ++i )
        {
            state      = 1664525u * state + 1013904223u;
            samples[i] = (uint16_t)( state >> 16 );
        }
    }
}
