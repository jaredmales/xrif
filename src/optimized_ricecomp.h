/** \file optimized_ricecomp.h
 * \brief CFITSIO-compatible 16-bit Rice coding with 32-pixel blocks.
 */
#ifndef xrif_optimized_ricecomp_h
#define xrif_optimized_ricecomp_h

/// Encode count samples, requiring at least 2 + 2*count + ceil(count/64) nonoverlapping bytes. Return bytes or -1.
int xrif_rice16_encode( const void *pixels, int count, unsigned char *stream, int capacity );

/// Decode a complete stream into 2*count nonoverlapping native bytes. Return 1 on error with possible partial output, else 0.
int xrif_rice16_decode( const unsigned char *stream, int bytes, void *pixels, int count );

#endif
