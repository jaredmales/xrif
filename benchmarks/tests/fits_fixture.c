/** \file fits_fixture.c
 * \brief Create small FITS inputs for the benchmark command-line tests.
 */
#include <fitsio.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

/// Write a cube whose last three frames contain physical sample values 6 through 23.
static bool fixture( const char *name, int type, int dimensions, const char *keyword, long value )
{
    long axes[]      = { 3, 2, 4 };
    long samples[24] = { -32768, -3, -2, -1, 0, 32767 };
    for( int i = 6; i < 24; ++i )
        samples[i] = i;
    if( type == USHORT_IMG )
    {
        for( int i = 0; i < 6; ++i )
            samples[i] = i;
        samples[0] = 32768;
    }

    fitsfile *file   = NULL;
    int       status = 0;
    if( !fits_create_file( &file, name, &status ) )
    {
        fits_create_img( file, type, dimensions, axes, &status );
        fits_write_img( file, TLONG, 1, dimensions == 3 ? 24 : 6, samples, &status );
        if( keyword )
            fits_update_key( file, TLONG, keyword, &value, NULL, &status );
        fits_close_file( file, &status );
    }
    if( status )
        fits_report_error( stderr, status );
    return !status;
}

/// Generate valid and malformed inputs in the test working directory.
int main( void )
{
    if( !fixture( "xrif-test-signed.fits", SHORT_IMG, 3, NULL, 0 ) ||
        !fixture( "xrif-test-unsigned.fits", USHORT_IMG, 3, NULL, 0 ) ||
        !fixture( "xrif-test-null.fits", SHORT_IMG, 3, "BLANK", -32768 ) ||
        !fixture( "xrif-test-scale.fits", SHORT_IMG, 3, "BSCALE", 2 ) ||
        !fixture( "xrif-test-offset.fits", SHORT_IMG, 3, "BZERO", 1 ) ||
        !fixture( "xrif-test-plane.fits", SHORT_IMG, 2, NULL, 0 ) ||
        !fixture( "xrif-test-float.fits", FLOAT_IMG, 3, NULL, 0 ) )
        return EXIT_FAILURE;
    return EXIT_SUCCESS;
}
