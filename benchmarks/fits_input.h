/** \file fits_input.h
 * \brief Read selected frames from a local FITS cube.
 */
#ifndef xrif_benchmarks_fits_input_h
#define xrif_benchmarks_fits_input_h

#include "benchmark.h"
#include <fitsio.h>

/// Open a cube and resolve the selected geometry. Close any returned file even on validation failure.
bool bench_fits_open( fitsfile **file, bench_case *cfg );

/// Read the resolved range into a buffer of the checked raw size, rejecting missing or unrepresentable samples.
bool bench_fits_read( fitsfile *file, const bench_case *cfg, void *pixels, size_t bytes );

/// Close the file and clear the caller's pointer, reporting any close error.
bool bench_fits_close( fitsfile **file );

#endif
