/** \file rice_codec.h
 * \brief Private interface to the vendored CFITSIO Rice codec.
 */
#ifndef xrif_benchmarks_rice_codec_h
#define xrif_benchmarks_rice_codec_h

#include <stdio.h>

// Keep all six definitions distinct from the symbols in a linked CFITSIO library.
#define fits_rcomp bench_rcomp
#define fits_rcomp_short bench_rcomp_short
#define fits_rcomp_byte bench_rcomp_byte
#define fits_rdecomp bench_rdecomp
#define fits_rdecomp_short bench_rdecomp_short
#define fits_rdecomp_byte bench_rdecomp_byte

/// Send upstream diagnostics to stderr without depending on CFITSIO's message stack.
static inline void ffpmsg( const char *message )
{
    fprintf( stderr, "Rice: %s\n", message );
}

/// Encode count pixels and return the number of bytes written or a negative error.
int bench_rcomp_short( short *pixels, int count, unsigned char *stream, int capacity, int block );

/// Decode count pixels and return zero on success.
int bench_rdecomp_short( unsigned char *stream, int bytes, unsigned short *pixels, int count, int block );

#endif
