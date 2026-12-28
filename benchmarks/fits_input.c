/** \file fits_input.c
 * \brief Load signed 16-bit benchmark samples from FITS camera cubes.
 */
#include "fits_input.h"
#include <limits.h>

_Static_assert( SHRT_MIN == INT16_MIN && SHRT_MAX == INT16_MAX && sizeof( short ) == sizeof( int16_t ),
                "CFITSIO TSHORT requires a 16-bit short for XRIF benchmarks" );

/// Supply the FITS default only for a missing keyword.
static bool scaling_key( fitsfile *file, const char *key, double fallback, double *value )
{
    int status = 0;
    fits_read_key( file, TDOUBLE, key, value, NULL, &status );
    if( status == KEY_NO_EXIST )
    {
        *value = fallback;
        return true;
    }
    if( status )
        fits_report_error( stderr, status );
    return !status;
}

bool bench_fits_open( fitsfile **file, bench_case *cfg )
{
    int       status = 0, bitpix, naxis;
    LONGLONG  axes[3];
    fitsfile *input = NULL;
    if( fits_open_diskfile( &input, cfg->m_file, READONLY, &status ) )
    {
        fits_report_error( stderr, status );
        return false;
    }
    *file = input;
    if( fits_get_img_paramll( input, 3, &bitpix, &naxis, axes, &status ) )
    {
        fits_report_error( stderr, status );
        return false;
    }
    if( naxis != 3 || bitpix != SHORT_IMG )
    {
        fprintf( stderr, "Expected a three-axis primary FITS image with BITPIX=16\n" );
        return false;
    }
    double scale, zero;
    if( !scaling_key( input, "BSCALE", 1, &scale ) || !scaling_key( input, "BZERO", 0, &zero ) )
        return false;
    if( scale != 1 || ( zero != 0 && zero != 32768 ) )
    {
        fprintf( stderr, "Expected FITS BSCALE=1 and BZERO=0 or 32768\n" );
        return false;
    }

    // CFITSIO uses one-based signed 64-bit pixel indices.
    LONGLONG count = 1;
    for( int i = 0; i < 3; ++i )
    {
        if( axes[i] < 1 || axes[i] > UINT32_MAX || count > LLONG_MAX / axes[i] )
        {
            fprintf( stderr, "Invalid or overflowing FITS dimensions\n" );
            return false;
        }
        count *= axes[i];
    }
    if( cfg->m_first_frame >= axes[2] || cfg->m_frames > axes[2] - cfg->m_first_frame )
    {
        fprintf( stderr, "Frame range outside FITS cube\n" );
        return false;
    }
    cfg->m_width  = (uint32_t)axes[0];
    cfg->m_height = (uint32_t)axes[1];
    cfg->m_depth  = 1;
    if( !cfg->m_frames )
        cfg->m_frames = (uint32_t)axes[2] - cfg->m_first_frame;
    return true;
}

bool bench_fits_read( fitsfile *file, const bench_case *cfg, void *pixels, size_t bytes )
{
    const LONGLONG start = (LONGLONG)cfg->m_first_frame * cfg->m_width * cfg->m_height;
    short         *dest  = pixels;
    const size_t   count = bytes / sizeof( *dest );
    char           nulls[65536];
    for( size_t i = 0; i < count; )
    {
        size_t n      = count - i < sizeof( nulls ) ? count - i : sizeof( nulls );
        int    status = 0, any_null = 0;
        // TSHORT applies BZERO and reports NUM_OVERFLOW for physical values above INT16_MAX.
        if( fits_read_imgnull(
                file, TSHORT, start + (LONGLONG)i + 1, (LONGLONG)n, dest + i, nulls, &any_null, &status ) )
        {
            fits_report_error( stderr, status );
            return false;
        }
        if( any_null )
        {
            fprintf( stderr, "Undefined pixel in selected FITS frames\n" );
            return false;
        }
        i += n;
    }
    return true;
}

bool bench_fits_close( fitsfile **file )
{
    int status = 0;
    fits_close_file( *file, &status );
    *file = NULL;
    if( status )
        fits_report_error( stderr, status );
    return !status;
}
