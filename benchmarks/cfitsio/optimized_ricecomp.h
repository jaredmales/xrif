/** \file optimized_ricecomp.h
 * \brief Experimental CFITSIO-compatible 16-bit Rice coding with 32-pixel blocks.
 */
#ifndef xrif_benchmarks_cfitsio_optimized_ricecomp_h
#define xrif_benchmarks_cfitsio_optimized_ricecomp_h

/// Encode count samples, requiring at least 2 + 2*count + ceil(count/64) nonoverlapping bytes. Return bytes or -1.
int rice16_encode( const short *pixels, int count, unsigned char *stream, int capacity );

/// Decode exactly count samples from benchmark data. Return zero on success or one on a detected error.
int rice16_decode( const unsigned char *stream, int bytes, unsigned short *pixels, int count );

#endif
