/** \file xrif.h
  * \brief The eXtreme-ao Reordered Image Format: Declarations
  *
  * \author Jared R. Males (jaredmales@gmail.com)
  *
  * \ingroup xrif_files
  */

/* This file is part of the xrif library.

Copyright (c) 2019, 2020, 2021, The Arizona Board of Regents on behalf of The
University of Arizona

All rights reserved.

Developed by: The Arizona Board of Regents on behalf of the
University of Arizona.

Redistribution and use for noncommercial purposes in source and
binary forms, with or without modification, are permitted provided
that the following conditions are met:

1. The software is used solely for noncommercial purposes.

2. Redistributions of source code must retain the above copyright
notice, terms and conditions specified herein and the disclaimer
specified in Section 4 below.

3. Redistributions in binary form must reproduce the above
copyright notice, this list of conditions and the following
disclaimer in the documentation and/or other materials provided
with the distribution.

4. Neither the name of the Arizona Board of Regents, the University
of Arizona nor the names of other contributors may be used to
endorse or promote products derived from this software without
specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT,
INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT,
STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED
OF THE POSSIBILITY OF SUCH DAMAGE.

Arizona Required Clauses:

1.1. Arbitration. The parties agree that if a dispute arises
between them concerning this Agreement, the parties may be required
to submit the matter to arbitration pursuant to Arizona law.

1.2. Applicable Law and Venue. This Agreement shall be interpreted
pursuant to the laws of the State of Arizona. Any arbitration or
litigation between the Parties shall be conducted in Pima County,
ARIZONA, and LICENSEE hereby submits to venue and jurisdiction in
Pima County, ARIZONA.

1.3. Non-Discrimination. The Parties agree to be bound by state and
federal laws and regulations governing equal opportunity and non-
discrimination and immigration.

1.4. Appropriation of Funds. The Parties recognize that performance
by ARIZONA may depend upon appropriation of funds by the State
Legislature of ARIZONA. If the Legislature fails to appropriate the
necessary funds, or if ARIZONA’S appropriation is reduced during
the fiscal year, ARIZONA may cancel this Agreement without further
duty or obligation. ARIZONA will notify LICENSEE as soon as
reasonably possible after it knows of the loss of funds.

1.5. Conflict of Interest. This Agreement is subject to the
provisions of A.R.S. 38-511 and other conflict of interest
regulations. Within three years of the EFFECTIVE DATE, ARIZONA may
cancel this Agreement if any person significantly involved in
initiating, negotiating, drafting, securing, or creating this
Agreement for or on behalf of ARIZONA becomes an employee or
consultant in any capacity of LICENSEE with respect to the subject
matter of this Agreement.

*/

#ifndef xrif_xrif_h
#define xrif_xrif_h

//Needed for CLOCK_REALTIME:
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 199309L
#endif

#ifdef __cplusplus
extern "C"
{
#endif

   
#ifndef LZ4_MEMORY_USAGE
#define LZ4_MEMORY_USAGE (20)
#endif

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
   
#include <stdio.h> //just for debug
   
   
//#include <complex.h>

#include "lz4/lz4.h"
#include "lz4/lz4hc.h"
#include "fastlz/fastlz.h"
#include "xrif_config.h"
#if XRIF_HAVE_ZLIB
    #include <zlib.h>
#else
/* Preserve pointer types and ABI without requiring disabled codec headers. */
typedef struct z_stream_s z_stream;
#endif
#if XRIF_HAVE_ZSTD
    #include <zstd.h>
#else
typedef struct ZSTD_CCtx_s ZSTD_CCtx;
typedef struct ZSTD_DCtx_s ZSTD_DCtx;
#endif

/// Current wire protocol: version 1 uses a 64-bit compressed payload length.
#define XRIF_VERSION ( 1 )
/// Fixed version-0 header size, retained for reading legacy streams.
#define XRIF_HEADER_SIZE_V0 ( 48 )
/// Size emitted by the current writer; allocate using this macro, not a literal 48.
#define XRIF_HEADER_SIZE ( 56 )

/// The error reporting type. 
/** \ingroup xrif_types 
  */
typedef int xrif_error_t;

/// The type used for general integers.
/** \ingroup xrif_types 
  */
typedef int xrif_int_t;

/// The type used for storing the width and height and depth dimensions of images.
/** \ingroup xrif_types 
  */
typedef uint32_t xrif_dimension_t;



/// No differencing
/** \ingroup diff_methods
  */
#define XRIF_DIFFERENCE_NONE (-1)

/// Previous differencing, where the previous frame is used as the reference but not differenced. [deprecated]
/** \ingroup diff_methods
  */
#define XRIF_DIFFERENCE_PREVIOUS0 (100)

/// Previous differencing, where the previous frame is used as the reference, and is itself left-pixel-differenced.
/** \ingroup diff_methods
  */
#define XRIF_DIFFERENCE_PREVIOUS (101)

/// First differencing, where the first frame is used as a the reference
/** \ingroup diff_methods
  */
#define XRIF_DIFFERENCE_FIRST (200)

/// Pixel differencing, where the previous pixel is used as the reference, ignoring image structure.
/** Each width-by-height plane is a separate vector; its first pixel is unchanged.
  * The scan crosses row boundaries but never depth/frame boundaries. OpenMP work is
  * distributed across planes; operations within each plane remain ordered.
  * \ingroup diff_methods
  */
#define XRIF_DIFFERENCE_PIXEL0 (300)

/// Pixel differencing, where the left pixel is used as the reference.
/** This method uses the image structure, differencing each column to the first row, then differencing along the first row. 
  * \ingroup diff_methods
  */
#define XRIF_DIFFERENCE_PIXELL (310)

/// Default differencing, identical to PREVIOUS
/** \ingroup diff_methods
  */
#define XRIF_DIFFERENCE_DEFAULT (101)



/// No reordering
/** \ingroup reorder_methods
  */
#define XRIF_REORDER_NONE (-1)

/// Bytepack reodering
/** \ingroup reorder_methods
  */
#define XRIF_REORDER_BYTEPACK (100)

/// Bytepack reodering with renibble.
/** \ingroup reorder_methods
  */
#define XRIF_REORDER_BYTEPACK_RENIBBLE (200)

/// Bitpack reoderering.
/** \ingroup reorder_methods
  */
#define XRIF_REORDER_BITPACK (300)

/// Default reordering, equivalent to bytepack
/** \ingroup reorder_methods
  */
#define XRIF_REORDER_DEFAULT (100)



/// Use no compression
/** \ingroup compress_methods
  */
#define XRIF_COMPRESS_NONE (-1)

/// Use the default compression method which is LZ4
/** \ingroup compress_methods
  */
 #define XRIF_COMPRESS_DEFAULT (100)

/// Use LZ4 for compression
/** See \ref lz4_config for options.
  *
  * \ingroup compress_methods
  */
#define XRIF_COMPRESS_LZ4 (100)

/// Use LZ4HC for compression
/** See \ref lz4hc_config for options.
  * 
  * \ingroup compress_methods
  */
#define XRIF_COMPRESS_LZ4HC (102)

/// Use FastLZ for compression
/** See \ref fastlz_config for options.
  * 
  * \ingroup compress_methods
  */
#define XRIF_COMPRESS_FASTLZ (110)

/// Use zstd for compression
/** See \ref zstd_config for options.
  * 
  * \ingroup compress_methods
  */
#define XRIF_COMPRESS_ZSTD (120)

/// Use zlib for compression
/** See \ref zlib_config for options.
  * 
  * \ingroup compress_methods
  */
#define XRIF_COMPRESS_ZLIB (130)



/// The minimum possible acceleration value
/** \ingroup lz4_config
  */
#define XRIF_LZ4_ACCELERATION_MIN (1)

/// The maximum possible acceleration value.
/** \ingroup lz4_config
  */
#define XRIF_LZ4_ACCELERATION_MAX (65537)

/// The default LZ4 acceleration parameter
/** \ingroup lz4_config
  */
#define XRIF_LZ4_ACCELERATION_DEFAULT (1)


/// The default LZ4HC compression level
/** \ingroup lz4hc_config
  */
#define XRIF_LZ4HC_LEVEL_DEFAULT ( LZ4HC_CLEVEL_DEFAULT )

/// The default FastLZ compression level
/** \ingroup fastlz_config
  */ 
#define XRIF_FASTLZ_LEVEL_DEFAULT ( 1 )


/// The default zstd default compression level
/**
  * \ingroup zstd_confg
  */ 
#define XRIF_ZSTD_LEVEL_DEFAULT (-1)



/// Default compression level for zlib
/** Note that this has no impact for the run-length encoding strategy (Z_RLE) which is default.
  *
  * \ingroup zlib_config 
  */
#define XRIF_ZLIB_LEVEL_DEFAULT (6)

/// Default compression strategy for zlib.
/**
  * \ingroup zlib_config
  */
#define XRIF_ZLIB_STRATEGY_DEFAULT ( 3 ) /* zlib Z_RLE; available even without zlib headers. */

/// The window bits parameter for zlib history buffer.
/** Default value for maximum compression.
  *
  * \ingroup zlib_config
  */
#define XRIF_ZLIB_WINDOWBITS (15)

/// The memory level parameter for zlib.
/** Default value for fastest speed and maximum compression.
  *
  * \ingroup zlib_config
  */
#define XRIF_ZLIB_MEMLEVEL (9)


/// Configure for compression
/** \ingroup compress_directions
  */ 
#define XRIF_DIRECTION_COMPRESS (1)

/// Configure for decompression
/** \ingroup compress_directions
  */
#define XRIF_DIRECTION_DECOMPRESS (-1)

/// The default direction
/** \ingroup compress_directions
  */
#define XRIF_COMPRESS_DIRECTION_DEFAULT (1)




/// Return code for success.
/** \ingroup error_codes
  */
#define XRIF_NOERROR (0)

/// Return code indicating that a NULL pointer was passed.
/** \ingroup error_codes
  */
#define XRIF_ERROR_NULLPTR (-5)

/// Return code indicating that the handle was not setup.
/** \ingroup error_codes
  */
#define XRIF_ERROR_NOT_SETUP    (-10)

/// Return code indicating that an invalid size was passed.
/** \ingroup error_codes
  */
#define XRIF_ERROR_INVALID_SIZE (-20)

/// Return code indicating that an invalid type was passed.
/** \ingroup error_codes
  */
#define XRIF_ERROR_INVALID_TYPE (-22)

/// Return code indicating that an insufficient size was given.
/** \ingroup error_codes
  */
#define XRIF_ERROR_INSUFFICIENT_SIZE (-25)

/// Return code indicating a malloc failure.
/** \ingroup error_codes
  */
#define XRIF_ERROR_MALLOC (-30)

/// Return code indicating that the requested feature is not available.
/** \ingroup error_codes
  */
#define XRIF_ERROR_NOTIMPL (-100)

/// Return code indicating that a bad argument was passed.
/** \ingroup error_codes
  */
#define XRIF_ERROR_BADARG (-110)

/// Return code indicating that an invalid configuration was set
/** \ingroup error_codes
  */
#define XRIF_ERROR_INVALIDCONFIG (-115)

/// Return code indicating that a failure occurred, likely in a library call.
/** \ingroup error_codes
  */
#define XRIF_ERROR_FAILURE (-120)

/// Return code indicating that the header is bad.
/** \ingroup error_codes
  */
#define XRIF_ERROR_BADHEADER (-1000)

/// Return code indicating that a wrong version was specified.
/** \ingroup error_codes
  */
#define XRIF_ERROR_WRONGVERSION (-1010)

/// Return code indicating a library returned an error (e.g. LZ4).  The library error code may be added to this.
/** \ingroup error_codes
  */
#define XRIF_ERROR_LIBERR (-10000)

/// Standard error report.
/** \ingroup error_codes
  */
#define XRIF_ERROR_PRINT( function, msg ) fprintf(stderr, "%s: %s\n", function, msg)



/// 8-bit unsigned integer \ingroup typecodes  
#define XRIF_TYPECODE_UINT8          (1)  
/// 8-bit signed integer  \ingroup typecodes
#define XRIF_TYPECODE_INT8           (2)  
/// 16-bit unsigned integer  \ingroup typecodes
#define XRIF_TYPECODE_UINT16         (3) 
/// 16-bit signed integer  \ingroup typecodes
#define XRIF_TYPECODE_INT16          (4)  
/// 32-bit unsigned integer \ingroup typecodes
#define XRIF_TYPECODE_UINT32         (5)  
/// 32-bit signed integer \ingroup typecodes 
#define XRIF_TYPECODE_INT32          (6)  
/// 64-bit unsigned integer \ingroup typecodes
#define XRIF_TYPECODE_UINT64         (7)  
/// 64-bit signed integer \ingroup typecodes 
#define XRIF_TYPECODE_INT64          (8)  
/// IEEE 754 half-precision 16-bit (uses uint16_t for storage)  \ingroup typecodes
#define XRIF_TYPECODE_HALF           (13) 
/// IEEE 754 single-precision binary floating-point format: binary32  \ingroup typecodes
#define XRIF_TYPECODE_FLOAT          (9)  
/// IEEE 754 double-precision binary floating-point format: binary64  \ingroup typecodes
#define XRIF_TYPECODE_DOUBLE         (10) 
/// complex float  \ingroup typecodes
#define XRIF_TYPECODE_COMPLEX_FLOAT  (11) 
/// complex double \ingroup typecodes
#define XRIF_TYPECODE_COMPLEX_DOUBLE (12) 




/// The xrif library configuration structure, organizing various parameters used by the functions.
/** This structure provides for setup and management of memory allocation, though externally allocated
  * buffers can be used when desired.
  *
  * Options related to compression level and speed for the supported compressors are also provided.
  * 
  * It is intended that this structure be interacted with via the xrif_t typedef, which is a pointer
  * to xrif_handle. Values of this structure should generally be changed by one of the xrif_set_*() functions,
  * to allow for error checking and consistency.  Unless you know what you're doing, of course.
  * 
  * \todo need xrif_set_XXXX function unit tests
  * 
  * \todo LZ4 has a max input size, need to check this
  * 
  * \ingroup xrif_hacking
  */ 
typedef struct
{
   /** \name Data Dimensions
     * @{
     */
   
   xrif_dimension_t m_width;     ///< The width of a single image, in pixels
   xrif_dimension_t m_height;    ///< The height of a single image, in pixels
   xrif_dimension_t m_depth;     ///< The depth of a single image, in pixels
   xrif_dimension_t m_frames;    ///< The number of frames in the stream
   
   xrif_int_t  m_type_code;  ///< The code specifying the data type of the pixels
   
   size_t m_data_size;     ///< The size of the pixels, bytes.  This corresponds to `sizeof(type)`.

   size_t m_raw_size;         ///< Size of the stream before compression.  Set dynamically by xrif_set_size or from header.

   /// Payload length in bytes, set by compression, header parsing or \ref xrif_set_compressed_size.
   /** Before decoding, the caller must have read this many bytes into the selected source.
     * This is not allocation capacity; see \ref xrif_decoder_buffers.
     */
   size_t m_compressed_size;

   ///@}

   /** \name xrif sequence configuration 
     * @{
     */
   
   xrif_int_t m_difference_method; ///< The difference method to use.
   
   xrif_int_t m_reorder_method;   ///< The method to use for bit reordering.
   
   xrif_int_t m_compress_method; ///< The compression method used.
   
   xrif_int_t m_compress_direction; ///< The compression direction.

   ///@}
   
   /** \name LZ4 configuration 
     * @{
     */
   
   xrif_int_t m_lz4_acceleration; ///< LZ4 acceleration parameter, >=1, higher is faster with less comporession.  Default is 1.
   
   ///@}
   
   /** \name LZ4 HC configuration 
     * @{
     */
   
   xrif_int_t m_lz4hc_level; ///< LZ4 HC compression level.  1 <= clevel <= 12.  Default is 9.

   ///@}

   /** \name FastLZ configuration 
     * @{
     */
      
   xrif_int_t m_fastlz_level; ///< FastLZ compression level. 
                       /**< According to the docs, 1 = faster, lower compression,  2 = slower, better compression.  
                         *  No other valid values.  xrif default is 2, which seems to be faster for large image cubes.
                         */

   ///@}
                     
   /** \name zlib configuration 
     * @{
     */

   z_stream *m_zlib_stream; ///< zlib stream structure, holds the compression/decompression configuration
                            /**< Is allocated and configured when the compression method is set to zlib.
                         */

   xrif_int_t m_zlib_level; ///< zlib compression level
                            /**< Valid values 0 to 9.  0 is no compression.  1 is fastest, 9 highest compression.
                              * The default level is XRIF_ZLIB_LEVEL_DEFAULT; Z_RLE is the default strategy.
                              */

   xrif_int_t m_zlib_strategy; ///< zlib compression strategy.
                               /**< Possible values
                                 * - Z_DEFAULT_STRATEGY = 0
                                 * - Z_FILTERED  = 1
                                 * - Z_HUFFMAN_ONLY = 2
                                 * - Z_RLE = 3
                                 * - Z_FIXED = 4
                                 * 
                                 * Z_RLE is the default, set by XRIF_ZLIB_DEFAULT_STRATEGY.
                                 */
   ///@}

   /** \name zstd configuration 
     * @{
     */

   ZSTD_CCtx * m_zstd_cctx; ///< zstd compression context.  

   ZSTD_DCtx * m_zstd_dctx; ///< zstd decompression context.

   xrif_int_t m_zstd_level; ///< zstd compression level.  Positive values can only go to +22. This can be negative down to -131072.  

   ///@}

   /** \name OpenMP Configuration
     * @{
     */
   
   xrif_int_t m_omp_parallel;   ///< Flag controlling whether OMP parallelization is used to speed up xrif processing.  
                                /**< This has no effect if XRIF_NO_OMP is defined at compile time, 
                                  *   which completely removes OMP code. Default is 0.
                                  */

   xrif_int_t m_omp_numthreads; ///< Stored thread count, default 1. Current loops use the OpenMP runtime's team size.

   ///@}
   
   /** \name Working Memory
     * @{
     */

   unsigned char m_compress_on_raw; ///< Select raw storage for compressed bytes when true; default true.

   unsigned char m_own_raw; ///< True when the handle owns and releases the raw buffer.
   char *m_raw_buffer;      ///< Image storage; also the compressed source/destination when m_compress_on_raw is true.
   /// Accessible raw allocation capacity in bytes, not payload length.
   /** Full encode/decode requires at least m_raw_size bytes. Compression on raw also requires the
     * configured codec's bound when encoding, or m_compressed_size bytes when decoding. Allocation
     * uses \ref xrif_min_raw_size; see \ref xrif_decoder_buffers.
     */
   size_t m_raw_buffer_size;

   unsigned char m_own_reordered;    ///< True when the handle owns and releases the reordered buffer.
   char         *m_reordered_buffer; ///< Reordered representation, including method padding; decompression destination.
   /// Accessible allocation capacity in bytes; at least \ref xrif_min_reordered_size, including padding.
   size_t m_reordered_buffer_size;

   unsigned char m_own_compressed;    ///< True when the handle owns and releases the separate compressed buffer.
   char         *m_compressed_buffer; ///< Compressed storage used when m_compress_on_raw is false.
   /// Accessible compressed allocation capacity in bytes, not payload length.
   /** Encoding requires the configured codec's \ref xrif_min_compressed_size bound; decoding requires
     * m_compressed_size readable payload bytes. This buffer is unused when m_compress_on_raw is true;
     * see \ref xrif_decoder_buffers.
     */
   size_t m_compressed_buffer_size;
   ///@}

   /** \name Performance Measurements
     * @{ 
     */
   unsigned char m_calc_performance; ///< Cache successful encode and decode measurements. Default is true.

   double m_compression_ratio; ///< The compression ratio, calculated as output-size/input-size
   double m_encode_time;  ///< Time in seconds taken to encode the data
   double m_encode_rate; ///< Rate at which the data was encoded in bytes per second
   double m_difference_time; ///< Time in seconds taken to difference the data
   double m_difference_rate;  ///< Rate at which the data was differenced in bytes per second
   double m_reorder_time; ///< Time in seconds taken to reorder the data
   double m_reorder_rate; ///< Rate at which the data was reordered in bytes per second
   double m_compress_time; ///< Time in seconds taken to compress the data
   double m_compress_rate; ///< Rate at which the data was compressed in bytes per second
   
   struct timespec m_ts_difference_start; ///< Timespec used to mark the beginning of differencing, which is also the beginning of encoding
   struct timespec m_ts_reorder_start; ///< Timespec used to mark the beginning of reordering, which is the end of differencing
   struct timespec m_ts_compress_start; ///< Timespec used to mark the beginning of compression, which is the end of reordering
   struct timespec m_ts_compress_done; ///< Timespec used to mark the end of compression and encoding
   
   struct timespec m_ts_decompress_start; ///< Timespec used to mark the beginning of decompression, which is also the beginning of decoding
   struct timespec m_ts_unreorder_start; ///< Timespec used to mark the beginning of unreordering, which is the end of decompression
   struct timespec m_ts_undifference_start; ///< Timespec used to mark the beginning of undifferencing, which is the end of unreordering
   struct timespec m_ts_undifference_done; ///< Timespec used to mark the end of undifferencing and decoding

   double m_decode_time;       ///< Total seconds for the last measured decode.
   double m_decode_rate;       ///< Decoding rate in raw bytes per second.
   double m_decompress_time;   ///< Seconds spent decompressing during the last measured decode.
   double m_decompress_rate;   ///< Decompression rate in raw bytes per second.
   double m_unreorder_time;    ///< Seconds spent unreordering during the last measured decode.
   double m_unreorder_rate;    ///< Unreordering rate in raw bytes per second.
   double m_undifference_time; ///< Seconds spent undifferencing during the last measured decode.
   double m_undifference_rate; ///< Undifferencing rate in raw bytes per second.

   ///@}
   
} xrif_handle;

/// The xrif handle pointer type.  This provides the main interface to the xrif library.
/** \ingroup xrif_types
  */
typedef xrif_handle* xrif_t;

//==========================================================
//             Initialization and Configuring
//==========================================================

/// Allocate a handle and initialize it.
/** The argument is a pointer to \ref xrif_t, making it the address of an `xrif_handle` pointer.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if a null pointer is passed
  * \returns \ref XRIF_ERROR_MALLOC on an allocation error, with `*handle_ptr` set to NULL
  * \returns \ref XRIF_NOERROR on success
  * 
  * \see xrif_reset, xrif_delete
  * 
  * \ingroup xrif_init
  */
xrif_error_t xrif_new(xrif_t * handle_ptr /**< [out] a pointer to an xrif handle. */);

/// Set the basic parameters of an xrif handle
/** Validates geometry independently of codecs. Buffer allocation/attachment can still fail
  * due to method limits, insufficient capacity, or allocation failure. All products must fit
  * both uint64_t and size_t. Failure preserves metadata and storage; success does not resize
  * existing buffers, whose capacities are checked again before processing.
  *
  * \returns \ref XRIF_ERROR_NULLPTR if `handle` is a NULL pointer
  * \returns \ref XRIF_ERROR_INVALID_SIZE if an axis is zero or a pixel/byte product exceeds UINT64_MAX or SIZE_MAX.
  * \returns \ref XRIF_ERROR_INVALID_TYPE if `c` specifies an invalid type code
  * \returns \ref XRIF_NOERROR on success
  * 
  *  \ingroup xrif_init
  */
xrif_error_t xrif_set_size( xrif_t handle,      ///< [in/out] the xrif handle to be set up
                            xrif_dimension_t w, ///< [in] the width of a single frame of data, in pixels
                            xrif_dimension_t h, ///< [in] the height of a single frame of data, in pixels
                            xrif_dimension_t d, ///< [in] the depth of a single frame of data, in pixels
                            xrif_dimension_t f, ///< [in] the number of frames of data, each frame having w X h x d pixels
                            xrif_int_t  c       ///< [in] the code specifying the data type
                          );

/// Configure the difference, reorder, and compression methods.
/** Sets the difference_method, reorder_method, and compress_method members of handle.
  * The three setters run in order; an error does not roll back successful changes to the other methods.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if `handle` is a NULL pointer
  * \returns \ref XRIF_ERROR_BADARG if any method is invalid. Invalid difference/reorder methods fall back to
  * their defaults; an invalid compression method retains its previous configuration.
  * \returns \ref XRIF_ERROR_NOTIMPL if the compression codec is disabled in this build.
  * \returns \ref XRIF_NOERROR on success.
  * 
  * \todo add direction to \ref xrif_configure
  * 
  * \ingroup xrif_init
  */
xrif_error_t xrif_configure( xrif_t handle,            ///< [in/out] the xrif handle to be configured
                             int    difference_method, ///< [in] the new reorder method
                             int    reorder_method,    ///< [in] the new reorder method
                             int    compress_method    ///< [in] the new compress method
);

/// Allocate all memory buffers according to the configuration specified in the handle.
/** You must call xrif_set_size and xrif_configure prior to calling this function.
  * All required bounds are validated before any allocation. A later malloc failure can leave
  * some buffers replaced, but ownership remains valid and the handle can be reset/deleted.
  * \returns \ref XRIF_ERROR_INVALID_SIZE for overflow or an unsupported method extent
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if \p handle is a null pointer
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle has not been configured
  * \returns \ref XRIF_ERROR_MALLOC on an error from `malloc`
  * \returns \ref XRIF_NOERROR on success. 
  * 
  * \ingroup xrif_init
  */
xrif_error_t xrif_allocate( xrif_t handle   /**< [in/out] the xrif object to be allocated */);


/// Reset a handle, restoring it to the initialized state. De-allocates owned pointers and re-initializes.
/** Free()s the raw and reordered buffers (if owned by this handle) and 
  * calls xrif_initialize_handle().  All defaults will be set.
  *
  * \returns \ref XRIF_ERROR_NULLPTR if \p handle is a null pointer
  * \returns \ref XRIF_NOERROR on success. 
  * 
  * \see xrif_new, xrif_delete
  * 
  * \ingroup xrif_init
  */
xrif_error_t xrif_reset( xrif_t handle /**< [in/out] the xrif handle */);

/// Deallocate a handle, including any memory that it owns.
/**
  * \returns \ref XRIF_ERROR_NULLPTR if a null pointer is passed
  * \returns \ref XRIF_NOERROR on success
  * 
  * \see xrif_new, xrif_reset
  * 
  * \ingroup xrif_init
  */ 
xrif_error_t xrif_delete(xrif_t handle /**< [in] an xrif handle which has been initialized with xrif_new */);

/// Initialize an xrif handle object.
/** Sets all values to defaults, and ensures that 
  * calls to allocate functions or xrif_reset_handle
  * will safely succeed.
  *
  * In general this should not be called independently, rather you should use
  * xrif_new.  If you do, this function must only be called on an xrif handle which does
  * not already have memory allocated -- otherwise memory leaks will occur! 
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if handle is NULL.
  * \returns \ref XRIF_NOERROR on success
  * 
  * \test Verify handle initialization. \ref tests_initialize_handle_noerror "[test doc]"
  * \test Verify xrif_initialize_handle returns error on NULL pointer. \ref tests_initialize_handle_nullptr "[test doc]"
  * 
  * \ingroup xrif_init_fine
  */ 
xrif_error_t xrif_initialize_handle( xrif_t handle /**< [out] the xrif handle to initialize */);

/// Set the difference method.
/** Sets the difference_method member of handle.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if `handle` is a NULL pointer
  * \returns \ref XRIF_ERROR_BADARG if `difference_method` is not a valid difference method. Will set method to XRIF_DIFFERENCE_DEFAULT.
  * \returns \ref XRIF_NOERROR on success.
  * 
  * \ingroup xrif_init_fine
  */ 
xrif_error_t xrif_set_difference_method( xrif_t handle,        ///< [in/out] the xrif handle to be configured
                                         int difference_method ///< [in] the new reorder method
                                       );

/// Set the reorder method.
/** Sets the reorder_method member of handle.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if `handle` is a NULL pointer
  * \returns \ref XRIF_ERROR_BADARG if `reorder_method` is not a valid reorder method.  Will set method to XRIF_REORDER_DEFAULT.
  * \returns \ref XRIF_NOERROR on success.
  * 
  * \ingroup xrif_init_fine
  */ 
xrif_error_t xrif_set_reorder_method( xrif_t handle,     ///< [in/out] the xrif handle to be configured
                                      int reorder_method ///< [in] the new reorder method
                                    );

/// Set the compression method and direction, preparing any required native context.
/** Valid methods are NONE, DEFAULT/LZ4, LZ4HC, FASTLZ, ZLIB, and ZSTD. Valid directions
  * are XRIF_DIRECTION_COMPRESS and XRIF_DIRECTION_DECOMPRESS.
  * Arguments and build availability are checked before changing the handle. Replacement
  * contexts are initialized before releasing existing contexts; initialization failure
  * retains the previous configuration. Image buffers and ownership are retained.
  * Unlike older releases, invalid arguments leave the current configuration unchanged.
  * See \ref xrif_optional_codecs for optional backend behavior.
  *
  * \returns \ref XRIF_ERROR_NULLPTR if handle is NULL
  * \returns \ref XRIF_ERROR_BADARG if method or direction is unrecognized
  * \returns \ref XRIF_ERROR_NOTIMPL if the requested codec is disabled in this build
  * \returns a setup/cleanup error if a native context operation fails
  * \returns \ref XRIF_NOERROR on success
  *
  * \ingroup xrif_init_fine
  */
xrif_error_t xrif_set_compress_method_direction( xrif_t handle,                ///< [in/out] the xrif handle to be configured
                                                 xrif_int_t compress_method,   ///< [in] the new compress method
                                                 xrif_int_t compress_direction ///< [in] the new compression direction
                                               );

/// Set the compress method, and the direction to compression.
/** Sets the compression method and sets up the relevant library interface, and for compression methods with 
  * directionality sets it to compress. Calls \ref xrif_set_compress_method_direction with compress_direction=XRIF_DIRECTION_COMPRESS.
  * For details see \ref xrif_set_compress_method_direction.
  * 
  * \ingroup xrif_init_fine
  */
xrif_error_t xrif_set_compress_method( xrif_t handle,             ///< [in/out] the xrif handle to be configured
                                       xrif_int_t compress_method ///< [in] the new compress method
                                     );

/// Set the compress method, and the direction to decompression.
/** Sets the compression method and sets up the relevant library interface, and for compression methods with 
  * directionality sets it to decompress. Calls \ref xrif_set_compress_method_direction with compress_direction=XRIF_DIRECTION_DECOMPRESS.
  * For details see \ref xrif_set_compress_method_direction.
  * 
  * \ingroup xrif_init_fine
  */   
xrif_error_t xrif_set_decompress_method( xrif_t handle,             ///< [in/out] the xrif handle to be configured
                                         xrif_int_t compress_method ///< [in] the new compress method
                                       );

/// Set the compress direction, leaving the compress method unchanged.
/** Sets the compression direction and sets up the relevant library interface, and for compression methods with 
  * directionality uses the requested direction. Calls \ref xrif_set_compress_method_direction
  * with the current compression method
  * and the direction indicated by \p compress_direction. For details see \ref xrif_set_compress_method_direction.
  * 
  * This can be used to change the direction on an already configured (and used) handle, e.g. to decompress after
  * compression.
  * 
  * \ingroup xrif_init_fine
  */
xrif_error_t xrif_set_compress_direction( xrif_t     handle,            ///< [in/out] the xrif handle to be configured
                                          xrif_int_t compress_direction ///< [in] the new compression direction
);

//==========================================================
//             Allocation
//==========================================================

/// Select storage for the compressed payload.
/** Choose storage before allocation. Changing this flag leaves existing buffers, contents and ownership intact.
 *  The caller must ensure the selected buffer meets the requirements for the next operation.
 *  \returns XRIF_NOERROR on success or XRIF_ERROR_NULLPTR for a null handle.
 *  \ingroup xrif_alloc
 */
xrif_error_t
xrif_set_compress_on_raw( xrif_t        handle /**< [in/out] Initialized handle. */,
                          unsigned char enabled /**< [in] Nonzero for raw storage, zero for separate storage. */ );

/// Get the compressed payload storage selection.
/** \returns Nonzero for raw storage, zero for separate storage or a null handle.
 *  \ingroup xrif_alloc
 */
unsigned char xrif_compress_on_raw( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the minimum size of the raw buffer.
/** Result is based on current connfiguration of the handle.
  * 
  * If m_compress_on_raw = 1, this returns the larger of raw bytes and the valid compression bound.
  * An invalid bound returns zero rather than falling back to raw bytes.
  * 
  * \returns the minimum size of the raw buffer for a valid configuration.
  * \returns 0 for invalid metadata/configuration, overflow, or an unsupported method size.
  * 
  * \ingroup xrif_alloc
  */
size_t xrif_min_raw_size(xrif_t handle /**< [in] the xrif handle */ );

/// Calculate the minimum size of the reordered buffer.
/** Result is based on current connfiguration of the handle.
  * 
  * \returns the minimum size of the reordered buffer for a valid configuration.
  * \returns 0 for invalid metadata/configuration, overflow, or an unsupported method size.
  * 
  * \ingroup xrif_alloc
  */
size_t xrif_min_reordered_size(xrif_t handle /**< [in] the xrif handle */ );

/// Calculate the minimum size of the compressed buffer.
/** Result is based on current connfiguration of the handle.
  * 
  * The basic minimum size is set by xrif_min_reordered_size(xrif_t), since the reordered buffer is
  * what is compressed.
  * 
  * For LZ4, this calls xrif_min_compressed_size_lz4(xrif_t).
  * 
  * For FastLZ, this calls xrif_min_compressed_size_fastlz(xrif_t).
  * 
  * \returns the minimum size of the compressed buffer for a valid configuration.
  * \returns 0 for an invalid configuration or an error. 
  * 
  * \ingroup xrif_alloc
  */
size_t xrif_min_compressed_size(xrif_t handle /**< [in] the xrif handle */ );

/// Set the raw data buffer to a pre-allocated pointer
/** Must only be called after \ref xrif_set_size and \ref xrif_configure have been called.
  * 
  * An owned raw_buffer is released only after validation and successful replacement.
  * Failure preserves the existing pointer, capacity, and ownership.
  * 
  * The buffer must be at least as large as the value returned by \ref xrif_min_raw_size.
  * This will return an error if \p size is too small for the currently set values.
  * 
  * A new caller-owned pointer is not freed by xrif_reset_handle. Passing the existing
  * buffer pointer retains its current ownership; it must still describe the actual allocation.
  *
  * \returns \ref XRIF_ERROR_NULLPTR if \p handle is a NULL pointer
  * \returns \ref XRIF_ERROR_INVALID_SIZE if bad values are passed for raw or size
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if the size of the buffer is too small for the configured parameters
  * \returns \ref XRIF_NOERROR on success
  * 
  * \see xrif_allocate_raw
  * 
  * \ingroup xrif_alloc
  */
xrif_error_t xrif_set_raw( xrif_t handle,  ///< [in/out] the xrif handle
                           void * raw,     ///< [in] the pointer to a pre-allocated block
                           size_t size     ///< [in] the size of the pre-allocated block
                         );

/// Allocate the raw buffer based on the already set stream dimensions.
/** Must only be called after \ref xrif_set_size and \ref xrif_configure have been called. This is
  * called by xrif_allocate(), and does not normally need to be called individually.
  * 
  * An owned raw_buffer is released only after validation and successful replacement.
  * Failure preserves the existing pointer, capacity, and ownership.
  * 
  * The allocated byte capacity is the checked result of \ref xrif_min_raw_size.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if \p handle is a null pointer
  * \returns \ref XRIF_ERROR_NOT_SETUP if the width, heigh, depth, frames, and data_size parameters have not been set
  * \returns \ref XRIF_ERROR_MALLOC if malloc fails; previous storage and ownership are retained.
  * \returns \ref XRIF_NOERROR on success
  * 
  * \see xrif_set_raw
  * 
  * \ingroup xrif_alloc
  */
xrif_error_t xrif_allocate_raw( xrif_t handle /**< [in/out] the xrif object to modify */);

/// Get the current value of the own_raw flag
/** This returns the current value of the own_raw flag, which indicates if the raw_buffer is owned by the handle.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, 0 is returned.  
  * If discrimination is needed you must check handle before calling this function.
  * 
  * \returns the value of the own_raw flag
  * \returns 0 if an error occurs (which could be a valid value)
  * 
  * \ingroup xrif_alloc
  */ 
unsigned char xrif_own_raw( xrif_t handle /**< [in] the xrif handle */);

/// Get the raw_buffer pointer
/** The pointer is borrowed until buffer replacement, reset or deletion.
  * See \ref xrif_raw_buffer_size for capacity in bytes.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, NULL is returned.  
  * If discrimination is needed you must check handle before calling this function.
  * 
  * \returns the raw_buffer pointer
  * \returns NULL if an error occurs (which could be a valid value)
  * 
  * \ingroup xrif_alloc
  */
char * xrif_raw_buffer( xrif_t handle /**< [in] the xrif handle */);

/// Get the allocated size of the raw_buffer
/** This returns the current size allocated for the raw_buffer pointer.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, 0 is returned.  
  * If discrimination is needed you must check handle before calling this function.
  * 
  * \returns the allocated size of the raw_buffer pointer
  * \returns 0 if an error occurs (which could be a valid value)
  * 
  * \ingroup xrif_alloc
  */
size_t xrif_raw_buffer_size( xrif_t handle /**< [in] the xrif handle */);

/// Set the reordered (working) data buffer to a pre-allocated pointer
/** Must only be called after xrif_set_size and xrif_configure have been called. 
  * 
  * An owned reordered_buffer is released only after validation and successful replacement.
  * Failure preserves the existing pointer, capacity, and ownership.
  * 
  * The buffer must be at least as large as the value returned by \ref xrif_min_reordered_size.
  * This will return an error if \p size is too small for the currently set values.
  * 
  * A new caller-owned pointer is not freed by xrif_reset_handle. Passing the existing
  * buffer pointer retains its current ownership; it must still describe the actual allocation.
  *
  * \returns 0 on success
  * \returns < 0 on error, with the appropriate XRIF_ERROR_* code.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if `handle` is a NULL pointer
  * \returns \ref XRIF_ERROR_INVALID_SIZE if bad values are passed for raw or size
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if the size of the buffer is too small for the configured parameters
  * \returns \ref XRIF_NOERROR on success
  * 
  * \ingroup xrif_alloc
  */
xrif_error_t xrif_set_reordered( xrif_t handle,  ///< [in/out] the xrif object to modify
                                 void * reordered, ///< [in] pointer to a pre-allocated block
                                 size_t size       ///< [in] the size of the pre-allocated block
                               );

/// Allocate the reordered buffer based on the already set stream dimensions.
/** Must only be called after xrif_set_size and xrif_configure have been called. This is
  * called by xrif_allocate(), and does not normally need to be called individually.
  * 
  * An owned reordered_buffer is released only after validation and successful replacement.
  * Failure preserves the existing pointer, capacity, and ownership.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if \p handle is a null pointer
  * \returns \ref XRIF_ERROR_NOT_SETUP if the width, heigh, depth, frames, and data_size parameters have not been set
  * \returns \ref XRIF_ERROR_MALLOC if malloc fails; previous storage and ownership are retained.
  * \returns \ref XRIF_NOERROR on success
  * 
  * \ingroup xrif_alloc
  */
xrif_error_t xrif_allocate_reordered( xrif_t handle /**< [in/out] the xrif object to modify */);

/// Get the current value of the own_reordered flag
/** This returns the current value of the own_reordered flag, which indicates if the reordered_buffer is owned by the handle.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, 0 is returned.  
  * If discrimination is needed you must check handle before calling this function.
  * 
  * \returns the value of the own_reordered flag
  * \returns 0 if an error occurs (which could be a valid value)
  * 
  * \ingroup xrif_alloc
  */ 
unsigned char xrif_own_reordered( xrif_t handle /**< [in] the xrif handle */);

/// Get the reordered_buffer pointer
/** The pointer is borrowed until buffer replacement, reset or deletion.
  * See \ref xrif_reordered_buffer_size for capacity in bytes.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, NULL is returned.  
  * If discrimination is needed you must check handle before calling this function.
  * 
  * \returns the reordered_buffer pointer
  * \returns NULL if an error occurs (which could be a valid value)
  * 
  * \ingroup xrif_alloc
  */
char * xrif_reordered_buffer( xrif_t handle /**< [in] the xrif handle */);

/// Get the allocated size of the reordered_buffer
/** This returns the current size allocated for the reordered_buffer pointer.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, 0 is returned.  
  * If discrimination is needed you must check handle before calling this function.
  * 
  * \returns the allocated size of the reordered_buffer pointer
  * \returns 0 if an error occurs (which could be a valid value)
  * 
  * \ingroup xrif_alloc
  */
size_t xrif_reordered_buffer_size( xrif_t handle /**< [in] the xrif handle */);

/// Set the compressed data buffer to a pre-allocated pointer
/** Must only be called after xrif_set_size and xrif_configure have been called. 
  * 
  * An owned compressed_buffer is released only after validation and successful replacement.
  * Failure preserves the existing pointer, capacity, and ownership.
  * 
  * The buffer must be at least as large as the value returned by \ref xrif_min_compressed_size.
  * This will return an error if \p size is too small for the currently set values.
  * 
  * A new caller-owned pointer is not freed by xrif_reset_handle. Passing the existing
  * buffer pointer retains its current ownership; it must still describe the actual allocation.
  *
  * \returns \ref XRIF_ERROR_NULLPTR if `handle` is a NULL pointer
  * \returns \ref XRIF_ERROR_INVALID_SIZE if bad values are passed for raw or size
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if the size of the buffer is too small for the configured parameters
  * \returns \ref XRIF_NOERROR on success
  * 
  * \ingroup xrif_alloc
  */
xrif_error_t xrif_set_compressed( xrif_t handle,  ///< [in/out] the xrif object to modify
                                  void * reordered, ///< [in] pointer to a pre-allocated block
                                  size_t size       ///< [in] the size of the pre-allocated block
                                );

/// Allocate the compressed buffer based on the already set stream dimensions.
/** Must only be called after xrif_set_size and xrif_configure have been called. This is
  * called by xrif_allocate(), and does not normally need to be called individually.
  * 
  * An owned compressed_buffer is released only after validation and successful replacement.
  * Failure preserves the existing pointer, capacity, and ownership.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if \p handle is a null pointer
  * \returns \ref XRIF_ERROR_NOT_SETUP if the width, heigh, depth, frames, and data_size parameters have not been set
  * \returns \ref XRIF_ERROR_MALLOC if malloc fails; previous storage and ownership are retained.
  * \returns \ref XRIF_NOERROR on success
  * 
  * \ingroup xrif_alloc
  */
xrif_error_t xrif_allocate_compressed( xrif_t handle /**< [in/out] the xrif handle */);

/// Get the current value of the own_compressed flag
/** This returns the current value of the own_compressed flag, which indicates if the compressed_buffer is owned by the handle.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, 0 is returned.  
  * If discrimination is needed you must check handle before calling this function.
  * 
  * \returns the value of the own_compressed flag
  * \returns 0 if an error occurs (which could be a valid value)
  * 
  * \ingroup xrif_alloc
  */ 
unsigned char xrif_own_compressed( xrif_t handle /**< [in] the xrif handle */);

/// Get the compressed_buffer pointer
/** Always returns the separate buffer, even when \ref xrif_compress_on_raw is enabled.
  * The pointer is borrowed until buffer replacement, reset or deletion. See \ref xrif_compressed_buffer_size for
  * capacity in bytes and \ref xrif_compressed_size for payload length.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, NULL is returned.  
  * If discrimination is needed you must check handle before calling this function.
  * 
  * \returns the compressed_buffer pointer
  * \returns NULL if an error occurs (which could be a valid value)
  * 
  * \ingroup xrif_alloc
  */
char * xrif_compressed_buffer( xrif_t handle /**< [in] the xrif handle */);

/// Get the allocated size of the compressed_buffer
/** This returns the current size allocated for the compressed_buffer pointer.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, 0 is returned.  
  * If discrimination is needed you must check handle before calling this function.
  * 
  * \returns the allocated size of the compressed_buffer pointer
  * \returns 0 if an error occurs (which could be a valid value)
  * 
  * \ingroup xrif_alloc
  */
size_t xrif_compressed_buffer_size( xrif_t handle /**< [in] the xrif handle */);

//==========================================================
//             Get Current Configuration
//==========================================================

/// Get the current width of the configured handle.
/** This simply returns the current value of handle->m_width.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, 0 is returned.  This result could also indicate
  * an uninitialized handle.  If further discrimination is needed you must check handle before calling this function.
  * 
  * \returns the width unless an error occurs, in which case 0 (which could be a valid value)
  * 
  * \ingroup access
  */ 
xrif_dimension_t xrif_width( xrif_t handle /**< [in] the xrif handle */);

/// Get the current height of the configured handle.
/** This simply returns the current value of handle->m_height.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, 0 is returned.  This result could also indicate
  * an uninitialized handle.  If further discrimination is needed you must check handle before calling this function.
  * 
  * \returns the height unless an error occurs, in which case 0 (which could be a valid value)
  * 
  * \ingroup access
  */
xrif_dimension_t xrif_height( xrif_t handle /**< [in] the xrif handle*/);

/// Get the current depth of the configured handle.
/** This simply returns the current value of handle->m_depth.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, 0 is returned.  This result could also indicate
  * an uninitialized handle.  If further discrimination is needed you must check handle before calling this function.
  * 
  * \returns the depth unless an error occurs, in which case 0 (which could be a valid value)
  * 
  * \ingroup access
  */
xrif_dimension_t xrif_depth( xrif_t handle /**< [in] the xrif handle*/);

/// Get the current number of frames of the configured handle.
/** This simply returns the current value of handle->m_frames.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, 0 is returned.  This result could also indicate
  * an uninitialized handle.  If further discrimination is needed you must check handle before calling this function.
  * 
  * \returns the number of frames unless an error occurs, in which case 0 (which could be a valid value)
  * 
  * \ingroup access
  */
xrif_dimension_t xrif_frames( xrif_t handle /**< [in] the xrif handle*/);
   
/// Get the current type code of the configured handle.
/** This simply returns the current value of handle->m_type_code.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, 0 is returned.  This result could also indicate
  * an uninitialized handle.  If further discrimination is needed you must check handle before calling this function.
  * 
  * \returns the type code unless an error occurs, in which case 0 (which could be a valid value)
  * 
  * \ingroup access
  */
xrif_int_t xrif_type_code( xrif_t handle /**< [in] the xrif handle*/);

/// Get the current data size of the configured handle.
/** This simply returns the current value of handle->m_data_size.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, 0 is returned.  This result could also indicate
  * an uninitialized handle.  If further discrimination is needed you must check handle before calling this function.
  * 
  * \returns the data size unless an error occurs, in which case 0 (which could be a valid value)
  * 
  * \ingroup access
  */
size_t xrif_data_size( xrif_t handle /**< [in] the xrif handle*/);

/// Get the current raw size of the configured handle.
/** This simply returns the current value of handle->m_raw_size.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, 0 is returned.  This result could also indicate
  * an uninitialized handle.  If further discrimination is needed you must check handle before calling this function.
  * 
  * \returns the raw size unless an error occurs, in which case 0 (which could be a valid value)
  * 
  * \ingroup access
  */
size_t xrif_raw_size( xrif_t handle /**< [in] the xrif handle*/);

/// Supply the compressed payload length for decoding without an XRIF header.
/** This sets metadata only, just as reading a header does. Before decoding, the caller must have
 *  loaded the complete payload into the selected buffer. See \ref xrif_decoder_buffers for validation.
 *  \returns XRIF_NOERROR on success or XRIF_ERROR_NULLPTR for a null handle.
 *  \ingroup access
 */
xrif_error_t xrif_set_compressed_size( xrif_t handle /**< [in/out] Initialized handle. */,
                                       size_t bytes /**< [in] Payload length in bytes, or zero to clear it. */ );

/// Get the current compressed size of the configured handle.
/** This simply returns the current value of handle->m_compressed_size.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, 0 is returned.  This result could also indicate
  * an uninitialized handle.  If further discrimination is needed you must check handle before calling this function.
  * 
  * \returns the compressed size unless an error occurs, in which case 0 (which could be a valid value)
  * 
  * \ingroup access
  */
size_t xrif_compressed_size( xrif_t handle /**< [in] the xrif handle*/);

/// Get the difference method of the configured handle.
/** This simply returns the current value of handle->m_difference_method.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, XRIF_ERROR_NULLPTR is returned. 
  * 
  * \returns the difference method unless an error occurs, in which case XRIF_ERROR_NULLPTR (which could be a valid value)
  * 
  * \ingroup access
  */
xrif_int_t xrif_difference_method( xrif_t handle /**< [in] the xrif handle*/);

/// Get the reorder method of the configured handle.
/** This simply returns the current value of handle->m_reorder_method.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, XRIF_ERROR_NULLPTR is returned.
  * 
  * \returns the reorder method unless an error occurs, in which case XRIF_ERROR_NULLPTR.
  * 
  * \ingroup access
  */
xrif_int_t xrif_reorder_method( xrif_t handle /**< [in] the xrif handle*/);

/// Get the compress method of the configured handle.
/** This simply returns the current value of handle->m_compress_method.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, XRIF_ERROR_NULLPTR is returned.
  * 
  * \returns the compress method unless an error occurs, in which case XRIF_ERROR_NULLPTR.
  * 
  * \ingroup access
  */
xrif_int_t  xrif_compress_method( xrif_t handle /**< [in] the xrif handle*/);

/// Get the configured compression direction.
/** \returns XRIF_DIRECTION_COMPRESS or XRIF_DIRECTION_DECOMPRESS, or XRIF_ERROR_NULLPTR for a null handle.
 *  \ingroup access
 */
xrif_int_t xrif_compress_direction( xrif_t handle /**< [in] Initialized handle or NULL. */ );

//==========================================================
//             OpenMP
//==========================================================

/// Enable or disable parallel processing where OpenMP is available.
/** The flag is stored even in builds without OpenMP.
 *  \returns XRIF_NOERROR on success or XRIF_ERROR_NULLPTR for a null handle.
 *  \ingroup access
 */
xrif_error_t xrif_set_omp_parallel( xrif_t     handle /**< [in/out] Initialized handle. */,
                                    xrif_int_t enabled /**< [in] Positive to store 1, otherwise 0. */ );

/// Get the value of the OpenMP parallel flag
/** This returns the current OpenMP parallel flag.  OpenMP multithreading is not used if < 1, used if > 0.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, XRIF_ERROR_NULLPTR is returned.
  * 
  * \returns the value of the OpenMP parallel flag.
  * \returns XRIF_ERROR_NULLPTR if handle is NULL.
  * 
  * \ingroup access
  */
int xrif_omp_parallel( xrif_t handle /**< [in] the xrif handle*/);

/// Store the requested OpenMP thread count on the handle.
/** Current loops leave team size to the OpenMP runtime. This setter does not change runtime settings.
 *  \returns XRIF_NOERROR on success, XRIF_ERROR_NULLPTR for a null handle or XRIF_ERROR_BADARG
 *           for a nonpositive count. Failure leaves the count unchanged.
 *  \ingroup access
 */
xrif_error_t xrif_set_omp_numthreads( xrif_t     handle /**< [in/out] Initialized handle. */,
                                      xrif_int_t count /**< [in] Positive thread count. */ );

/// Get the stored OpenMP thread count.
/** The actual team size is determined by the OpenMP runtime.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, XRIF_ERROR_NULLPTR is returned.
  * 
  * \returns the number of OpenMP threads.
  * \returns XRIF_ERROR_NULLPTR if handle is NULL.
  * 
  * \ingroup access
  */
int xrif_omp_numthreads( xrif_t handle /**< [in] the xrif handle*/);

//==========================================================
//             Header Read/Write
//==========================================================

/// Write a version-1, little-endian header with a 64-bit compressed payload length.
/** The destination must have at least XRIF_HEADER_SIZE bytes. Older readers reject version 1.
  * Dimensions remain uint32_t. See README.md for both wire layouts and codec option fields.
  * No data is written on validation failure. Returns XRIF_NOERROR, XRIF_ERROR_NULLPTR,
  * XRIF_ERROR_NOT_SETUP, XRIF_ERROR_INVALID_SIZE, XRIF_ERROR_INVALID_TYPE, or XRIF_ERROR_INVALIDCONFIG.
  * \ingroup header
  */
xrif_error_t xrif_write_header( char  *header /**< [out] Header destination, at least XRIF_HEADER_SIZE bytes. */,
                                xrif_t handle /**< [in] Initialized handle containing valid stream metadata. */ );

/// Write a version-1 header after checking destination capacity.
/** Same contract as xrif_write_header; additionally returns XRIF_ERROR_INSUFFICIENT_SIZE
  * if capacity is smaller than XRIF_HEADER_SIZE, without modifying the destination.
  * \ingroup header
  */
xrif_error_t xrif_write_header_sized( char  *header /**< [out] Destination buffer. */,
                                      size_t capacity /**< [in] Available destination bytes. */,
                                      xrif_t handle /**< [in] Initialized stream handle. */ );

/// Read a complete version-0 or version-1 header into an existing handle.
/** This compatibility API cannot check the input allocation's length. The caller must supply
  * the complete header (48 bytes for v0, 56 for v1, plus any declared extension).
  * Prefer xrif_read_header_sized for file/network input. See that function for errors and state rules.
  * \ingroup header
  */
xrif_error_t xrif_read_header( xrif_t    handle /**< [in/out] Initialized handle; existing storage is retained. */,
                               uint32_t *header_size /**< [out] Declared header length on success only. */,
                               char     *header /**< [in] Complete header buffer. */ );

/// Read a header with explicit bounds, validating all dimension and byte-size products.
/** Version 0 retains native-endian interpretation; version 1 is little-endian. Values exceeding
  * UINT64_MAX or the host SIZE_MAX are rejected. Success reconstructs raw size and element size.
  * Failure leaves handle and header_size unchanged. No buffers are allocated, and codec contexts
  * and direction are retained; configure XRIF_DIRECTION_DECOMPRESS before decoding with zlib/zstd.
  * Returns XRIF_NOERROR, XRIF_ERROR_NULLPTR, XRIF_ERROR_INSUFFICIENT_SIZE for truncated input,
  * XRIF_ERROR_BADHEADER for invalid magic/declared length, XRIF_ERROR_WRONGVERSION for a newer
  * version, or XRIF_ERROR_INVALID_SIZE / XRIF_ERROR_INVALID_TYPE for invalid stream geometry.
  * Bytes beyond the version's fixed fields are skipped according to the declared header length.
  * \ingroup header
  */
xrif_error_t xrif_read_header_sized( xrif_t      handle /**< [in/out] Initialized stream handle. */,
                                     uint32_t   *header_size /**< [out] Declared header length on success only. */,
                                     const char *header /**< [in] Header bytes; alignment is unrestricted. */,
                                     size_t      available /**< [in] Number of readable bytes in header. */ );

//==========================================================
//             Encode/Decode
//==========================================================

/** \page xrif_transform_buffers Transform buffer requirements
 *
 * Capacities in \ref xrif_handle are byte counts. The caller must provide live, suitably
 * aligned storage covering each declared capacity; XRIF cannot determine the allocation's
 * actual size from its pointer. Successful \ref xrif_set_size changes metadata without
 * resizing existing buffers, so transforms validate the current geometry and capacities.
 *
 * Let R be width * height * depth * frames * element_size, and F be the byte size of one
 * frame (width * height * depth * element_size). Products and padding must fit both
 * uint64_t and size_t. Cached m_raw_size and m_data_size must agree with this geometry.
 *
 * | Operation | Required raw capacity | Required reordered capacity |
 * | --- | --- | --- |
 * | Difference / undifference | R | Not used |
 * | NONE or BYTEPACK reorder / unreorder | R | R |
 * | BYTEPACK_RENIBBLE reorder / unreorder | R | F * (frames + 1) |
 * | BITPACK reorder / unreorder | R | max(F, 16) * (frames + 1) |
 *
 * Method-specific reorder functions check their own method's extent even when the handle
 * selects another reorder method. These requirements include the existing padding; they
 * do not imply that every method/type combination is implemented or lossless.
 *
 * With valid geometry and a supported type, a missing required buffer returns
 * XRIF_ERROR_NOT_SETUP; a non-null buffer with too few declared bytes returns
 * XRIF_ERROR_INSUFFICIENT_SIZE. A null handle returns XRIF_ERROR_NULLPTR. Unset geometry
 * returns XRIF_ERROR_NOT_SETUP, inconsistent cached sizes return XRIF_ERROR_INVALID_SIZE,
 * and typed implementations reject incompatible element widths with XRIF_ERROR_INVALID_TYPE
 * before accessing storage. Geometry/type checks precede capacity checks.
 *
 * Direct difference/reorder calls validate required storage before reading or writing it.
 * A rejected storage/geometry/type preflight leaves buffer contents, pointers, capacities,
 * and ownership unchanged. NONE reorder/unreorder may clear the unused destination capacity
 * on success. The caller retains responsibility for storage lifetime and avoiding unsupported
 * overlap between buffers.
 *
 * \ref xrif_encode and \ref xrif_decode are staged operations. An earlier stage can modify
 * data before a later stage returns an error; timing or codec context state may also change.
 * An error does not promise whole-handle or data rollback. Neither operation reallocates or
 * transfers ownership of the image buffers. Compressed storage must also meet the codec's
 * requirements. When every method is NONE, reordered storage is unused: compression-on-raw
 * uses the raw buffer directly, while separate-buffer mode copies between raw and compressed.
 */

/// Encode data using the xrif format
/** Calls \ref xrif_difference(), \ref xrif_reorder(), and \ref xrif_compress().
  * See \ref xrif_transform_buffers for byte capacities and partial progress on errors.
  * If any of these returns an error, that error is returned.
  * If all methods are NONE, compression-on-raw uses the raw buffer directly; separate-buffer
  * mode copies raw bytes to the compressed buffer. Neither shortcut requires reordered storage.
  * 
  * When \ref xrif_calc_performance is enabled, success updates the saved encode times and rates.
  * Errors and disabled updates preserve saved measurements. Stage timestamps can still change.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if the handle is NULL
  * \returns \ref XRIF_ERROR_NOTIMPL if any of xrif_handle::difference_method, xrif_handle::reorder_method, or xrif_handle::compress_method as set in the handle are not valid
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if a required raw, reordered, or compressed buffer has insufficient byte capacity
  * \returns \ref XRIF_NOERROR on success
  * 
  * \see xrif_decode
  * 
  * \ingroup xrif_encode_decode
  */
xrif_error_t xrif_encode( xrif_t handle /**< [in/out] the xrif handle */);

/// Decode data from the xrif format
/** Calls \ref xrif_decompress, \ref xrif_unreorder, and \ref xrif_undifference.
  * See \ref xrif_decoder_buffers for payload availability, source selection, and codec setup,
  * and \ref xrif_transform_buffers for transform capacities and partial progress on errors.
  * Raw output storage must be present and hold m_raw_size bytes in either source mode.
  * When all three methods are NONE, decoding requires m_compressed_size == m_raw_size
  * and copies separate compressed storage to raw storage, without using a reordered buffer.
  * If any of these returns an error, that error is returned.
  * 
  * When \ref xrif_calc_performance is enabled, success updates the saved decode times and rates.
  * Errors and disabled updates preserve saved measurements. Stage timestamps can still change.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if the handle is NULL
  * \returns \ref XRIF_ERROR_NOTIMPL if any of xrif_handle::difference_method, xrif_handle::reorder_method, or xrif_handle::compress_method as set in the handle are not valid
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if a required raw, reordered, or compressed buffer has insufficient byte capacity
  * \returns \ref XRIF_NOERROR on success
  *
  * \see xrif_encode 
  * 
  * \ingroup xrif_encode_decode
  */
xrif_error_t xrif_decode( xrif_t handle /**< [in/out] the xrif handle */);

//==========================================================
//             Differencing
//==========================================================

/// Difference the image(s)
/** This function calls the method specific difference function for the method specified by
  * handle->difference_method.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if the handle is NULL
  * \returns \ref XRIF_ERROR_NOTIMPL if xrif_handle::difference_method as set in the handle is not valid
  * \returns other error codes from the differencing functions
  * \returns \ref XRIF_NOERROR on success
  * 
  * \ingroup xrif_diff
  */
xrif_error_t xrif_difference( xrif_t handle /**< [in/out] the xrif handle */ );

/// Undifference the image(s)
/** This function calls the method specific undifference function for the method specified by
  * handle->difference_method.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if the handle is NULL
  * \returns \ref XRIF_ERROR_NOTIMPL if xrif_handle::difference_method as set in the handle is not valid
  * \returns other error codes from the differencing functions
  * \returns \ref XRIF_NOERROR on success
  * 
  * \ingroup xrif_diff
  */
xrif_error_t xrif_undifference( xrif_t handle /**< [in/out] the xrif handle */ );

/// Difference the images using the previous image as a reference, but not differencing the first image.
/** This function calls the type specific difference function for the type specified by
  * handle->type_code.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if the handle is NULL
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if m_raw_buffer_size is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if differencing is not implemented for the type specified in xrif_handle::type_code
  * \returns \ref XRIF_NOERROR on success
  * 
  * \test Verify previous differencing for int16_t \ref diff_previous_int16_white "[test doc]"
  * \test Verify previous differencing for uint16_t \ref diff_previous_uint16_white "[test doc]"
  * \test Verify previous differencing for int32_t \ref diff_previous_int32_white "[test doc]"
  * \test Verify previous differencing for uint32_t \ref diff_previous_uint32_white "[test doc]"
  * \test Verify previous differencing for int64_t \ref diff_previous_int64_white "[test doc]"
  * \test Verify previous differencing for uint64_t \ref diff_previous_uint64_white "[test doc]"
  * 
  * \ingroup xrif_diff_previous
  */
xrif_error_t xrif_difference_previous0( xrif_t handle /**< [in/out] the xrif handle */ );

/// Difference the images using the previous image as a reference, but not differencing the first image.
/** This function calls the type specific difference function for the type specified by
  * handle->type_code.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if the handle is NULL
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if m_raw_buffer_size is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if differencing is not implemented for the type specified in xrif_handle::type_code
  * \returns \ref XRIF_NOERROR on success
  * 
  * \test Verify previous differencing for int16_t \ref diff_previous_int16_white "[test doc]"
  * \test Verify previous differencing for uint16_t \ref diff_previous_uint16_white "[test doc]"
  * \test Verify previous differencing for int32_t \ref diff_previous_int32_white "[test doc]"
  * \test Verify previous differencing for uint32_t \ref diff_previous_uint32_white "[test doc]"
  * \test Verify previous differencing for int64_t \ref diff_previous_int64_white "[test doc]"
  * \test Verify previous differencing for uint64_t \ref diff_previous_uint64_white "[test doc]"
  * 
  * \ingroup xrif_diff_previous
  */
xrif_error_t xrif_difference_previous( xrif_t handle /**< [in/out] the xrif handle */ );

/// Difference the images using the first image as a reference.
/** This function calls the type specific difference function for the type specified by
  * handle->type_code.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if the handle is NULL
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if m_raw_buffer_size is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if differencing is not implemented for the type specified in xrif_handle::type_code
  * \returns \ref XRIF_NOERROR on success
  * 
  * \test Verify first differencing for int16_t \ref diff_first_int16_white "[test doc]"
  * \test Verify first differencing for uint16_t \ref diff_first_uint16_white "[test doc]"
  * \test Verify first differencing for int32_t \ref diff_first_int32_white "[test doc]"
  * \test Verify first differencing for uint32_t \ref diff_first_uint32_white "[test doc]"
  * \test Verify first differencing for int64_t \ref diff_first_int64_white "[test doc]"
  * \test Verify first differencing for uint64_t \ref diff_first_uint64_white "[test doc]"
  * 
  * \ingroup xrif_diff_first
  */
xrif_error_t xrif_difference_first( xrif_t handle /**< [in/out] the xrif handle */ );

/// Difference the images using the previous pixel as a reference, ignoring columns.
/**  
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * Each width-by-height plane has its own reference pixel and ordered scan, including across rows.
  * OpenMP distributes independent planes across frames and depth when m_omp_parallel is enabled;
  * a single plane remains serial. Serial and parallel modes use the same differenced representation.
  * This function calls the type specific difference function for the type specified by
  * handle->m_type_code.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if the handle is NULL
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if m_raw_buffer_size is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if differencing is not implemented for the type specified in xrif_handle::type_code
  * \returns \ref XRIF_NOERROR on success
  * 
  * \test Verify pixel differencing for int16_t \ref diff_pixel0_int16_white "[test doc]"
  * \test Verify pixel differencing for uint16_t \ref diff_pixel0_uint16_white "[test doc]"
  * \test Verify pixel differencing for int32_t \ref diff_pixel0_int32_white "[test doc]"
  * \test Verify pixel differencing for uint32_t \ref diff_pixel0_uint32_white "[test doc]"
  * \test Verify pixel differencing for int64_t \ref diff_pixel0_int64_white "[test doc]"
  * \test Verify pixel differencing for uint64_t \ref diff_pixel0_uint64_white "[test doc]"
  * 
  * \test Serial/parallel reference checks: \ref pixel_parallel_references
  *
  * \ingroup xrif_diff_pixel
  */
xrif_error_t xrif_difference_pixel0( xrif_t handle /**< [in/out] the xrif handle */ );

/// Difference the images using the previous pixel as a reference, respecting columns.
/** Each column is differenced to the first row.  The the first row is differenced to the first pixel.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * This function calls the type specific difference function for the type specified by
  * handle->type_code.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if the handle is NULL
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if m_raw_buffer_size is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if differencing is not implemented for the type specified in xrif_handle::type_code
  * \returns \ref XRIF_NOERROR on success
  * 
  * \test Verify pixel differencing for int16_t \ref diff_pixel_int16_white "[test doc]"
  * \test Verify pixel differencing for uint16_t \ref diff_pixel_uint16_white "[test doc]"
  * \test Verify pixel differencing for int32_t \ref diff_pixel_int32_white "[test doc]"
  * \test Verify pixel differencing for uint32_t \ref diff_pixel_uint32_white "[test doc]"
  * \test Verify pixel differencing for int64_t \ref diff_pixel_int64_white "[test doc]"
  * \test Verify pixel differencing for uint64_t \ref diff_pixel_uint64_white "[test doc]"
  * 
  * \ingroup xrif_diff_pixel
  */
xrif_error_t xrif_difference_pixelL( xrif_t handle /**< [in/out] the xrif handle */ );

/// Difference the images using the previous pixel as a reference.
/** This function calls the type specific difference function for the type specified by
  * handle->type_code.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if the handle is NULL
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if m_raw_buffer_size is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if differencing is not implemented for the type specified in xrif_handle::type_code
  * \returns \ref XRIF_NOERROR on success
  * 
  * \ingroup xrif_diff_bayer
  */
xrif_error_t xrif_difference_bayer( xrif_t handle /**< [in/out] the xrif handle */ );

/// Undifference the images using the previous image as a reference, when the first image is not differenced.[deprecated]
/** This function calls the type specific undifference function for the type specified by
  * handle->type_code.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if the handle is NULL
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if m_raw_buffer_size is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if undifferencing is not implemented for the type specified in xrif_handle::type_code
  * \returns \ref XRIF_NOERROR on success
  * 
  * \test Verify previous differencing for int16_t \ref diff_previous_int16_white "[test doc]"
  * \test Verify previous differencing for uint16_t \ref diff_previous_uint16_white "[test doc]"
  * \test Verify previous differencing for int32_t \ref diff_previous_int32_white "[test doc]"
  * \test Verify previous differencing for uint32_t \ref diff_previous_uint32_white "[test doc]"
  * \test Verify previous differencing for int64_t \ref diff_previous_int64_white "[test doc]"
  * \test Verify previous differencing for uint64_t \ref diff_previous_uint64_white "[test doc]"
  * 
  * \ingroup xrif_diff_previous
  */
xrif_error_t xrif_undifference_previous0( xrif_t handle /**< [in/out] the xrif handle */ );

/// Undifference the images using the previous image as a reference.
/** After all other frames are differenced w.r.t. each other, the first frame is differenced using the left-pixel.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  *  
  * This function calls the type specific undifference function for the type specified by
  * handle->type_code.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if the handle is NULL
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if m_raw_buffer_size is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if undifferencing is not implemented for the type specified in xrif_handle::type_code
  * \returns \ref XRIF_NOERROR on success
  * 
  * \test Verify previous differencing for int16_t \ref diff_previous_int16_white "[test doc]"
  * \test Verify previous differencing for uint16_t \ref diff_previous_uint16_white "[test doc]"
  * \test Verify previous differencing for int32_t \ref diff_previous_int32_white "[test doc]"
  * \test Verify previous differencing for uint32_t \ref diff_previous_uint32_white "[test doc]"
  * \test Verify previous differencing for int64_t \ref diff_previous_int64_white "[test doc]"
  * \test Verify previous differencing for uint64_t \ref diff_previous_uint64_white "[test doc]"
  * 
  * \ingroup xrif_diff_previous
  */
xrif_error_t xrif_undifference_previous( xrif_t handle /**< [in/out] the xrif handle */ );

/// Undifference the images using the first image as a reference.
/** This function calls the type specific undifference function for the type specified by
  * handle->type_code.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if the handle is NULL
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if m_raw_buffer_size is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if undifferencing is not implemented for the type specified in xrif_handle::type_code
  * \returns \ref XRIF_NOERROR on success
  * 
  * \test Verify first differencing for int16_t \ref diff_first_int16_white "[test doc]"
  * \test Verify first differencing for uint16_t \ref diff_first_uint16_white "[test doc]"
  * \test Verify first differencing for int32_t \ref diff_first_int32_white "[test doc]"
  * \test Verify first differencing for uint32_t \ref diff_first_uint32_white "[test doc]"
  * \test Verify first differencing for int64_t \ref diff_first_int64_white "[test doc]"
  * \test Verify first differencing for uint64_t \ref diff_first_uint64_white "[test doc]"
  * 
  * \ingroup xrif_diff_first
  */
xrif_error_t xrif_undifference_first( xrif_t handle /**< [in/out] the xrif handle */ );

/// Undifference the images using the previous pixel as a reference.
/** This function calls the type specific undifference function for the type specified by
  * handle->m_type_code.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * Each width-by-height plane has its own reference pixel and ordered scan, including across rows.
  * OpenMP distributes independent planes across frames and depth when m_omp_parallel is enabled;
  * a single plane remains serial. Serial and parallel modes use the same differenced representation.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if the handle is NULL
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if m_raw_buffer_size is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if undifferencing is not implemented for the type specified in xrif_handle::type_code
  * \returns \ref XRIF_NOERROR on success
  * 
  * \test Verify pixel differencing for int16_t \ref diff_pixel0_int16_white "[test doc]"
  * \test Verify pixel differencing for uint16_t \ref diff_pixel0_uint16_white "[test doc]"
  * \test Verify pixel differencing for int32_t \ref diff_pixel0_int32_white "[test doc]"
  * \test Verify pixel differencing for uint32_t \ref diff_pixel0_uint32_white "[test doc]"
  * \test Verify pixel differencing for int64_t \ref diff_pixel0_int64_white "[test doc]"
  * \test Verify pixel differencing for uint64_t \ref diff_pixel0_uint64_white "[test doc]"
  * 
  * \test Serial/parallel reference checks: \ref pixel_parallel_references
  *
  * \ingroup xrif_diff_pixel
  */
xrif_error_t xrif_undifference_pixel0( xrif_t handle /**< [in/out] the xrif handle */ );

/// Undifference the images using the previous pixel as a reference.
/** This function calls the type specific undifference function for the type specified by
  * handle->type_code.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if the handle is NULL
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if m_raw_buffer_size is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if undifferencing is not implemented for the type specified in xrif_handle::type_code
  * \returns \ref XRIF_NOERROR on success
  * 
  * \test Verify pixel differencing for int16_t \ref diff_pixel_int16_white "[test doc]"
  * \test Verify pixel differencing for uint16_t \ref diff_pixel_uint16_white "[test doc]"
  * \test Verify pixel differencing for int32_t \ref diff_pixel_int32_white "[test doc]"
  * \test Verify pixel differencing for uint32_t \ref diff_pixel_uint32_white "[test doc]"
  * \test Verify pixel differencing for int64_t \ref diff_pixel_int64_white "[test doc]"
  * \test Verify pixel differencing for uint64_t \ref diff_pixel_uint64_white "[test doc]"
  * 
  * \ingroup xrif_diff_pixel
  */
xrif_error_t xrif_undifference_pixelL( xrif_t handle /**< [in/out] the xrif handle */ );

//==========================================================
//             Reordering
//==========================================================

/// Reorder the data using the method specified by `reorder_method`
/**
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * \returns \ref XRIF_NOERROR on success
  * \returns an error code on an error.
  * 
  * \ingroup xrif_reorder
  */
xrif_error_t xrif_reorder( xrif_t handle /**< [in/out] the xrif handle */);

/// Un-reorder the data using the method specified by `reorder_method`
/**
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * \returns \ref XRIF_NOERROR on success
  * \returns an error code on an error.
  * 
  * \ingroup xrif_reorder
  */
xrif_error_t xrif_unreorder( xrif_t handle /**< [in/out] the xrif handle */);



/// Perform no re-ordering, simply copy raw to reordered.
/** Also zeroes any excess in xrif_handle::reordered_buffer.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  *
  * \returns \ref XRIF_NOERROR on success
  * \returns \ref XRIF_ERROR_NULLPTR if handle is null.
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if either required buffer has insufficient byte capacity
  * 
  * \ingroup xrif_reorder_none
  */
xrif_error_t xrif_reorder_none( xrif_t handle /**< [in/out] the xrif handle */ );

/// Dispatch bytepack reodering based on type
/** Calls the type appropriate xrif_reorder_bytepack_X function.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  *
  * \returns \ref XRIF_NOERROR on success
  * \returns \ref XRIF_ERROR_NULLPTR if handle is null.
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if either required buffer has insufficient byte capacity, including method padding
  * 
  * \ingroup xrif_reorder_bytepack
  */
xrif_error_t xrif_reorder_bytepack( xrif_t handle /**< [in/out] the xrif handle */ );

/// Perform bytepack_renibble reordering
/** Calls the type appropriate xrif_reorder_bytepack_renibble_X function.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  *
  * \returns \ref XRIF_NOERROR on success
  * \returns \ref XRIF_ERROR_NULLPTR if handle is null.
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if either required buffer has insufficient byte capacity, including method padding
  * 
  * \ingroup xrif_reorder_bytepack_renibble
  */
xrif_error_t xrif_reorder_bytepack_renibble( xrif_t handle /**< [in/out] the xrif handle */ );

/// Perform bitpack reordering
/** \ingroup xrif_reorder_bitpack
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * \todo document
  */
xrif_error_t xrif_reorder_bitpack( xrif_t handle /**< [in/out] the xrif handle */ );

/// Perform no un-re-ordering, simply copy reordered to raw.
/** Also zeroes any excess in xrif_handle::raw_buffer.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  *
  * \returns \ref XRIF_NOERROR on success
  * \returns \ref XRIF_ERROR_NULLPTR if handle is null.
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if either required buffer has insufficient byte capacity
  * 
  * \ingroup xrif_reorder_none
  */
xrif_error_t xrif_unreorder_none( xrif_t handle /**< [in/out] the xrif handle */);

/// Dispatch bytepack unreodering based on type
/** Calls the type appropriate xrif_unreorder_bytepack_X function.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  *
  * \returns \ref XRIF_NOERROR on success
  * \returns \ref XRIF_ERROR_NULLPTR if handle is null.
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if either required buffer has insufficient byte capacity, including method padding
  * 
  * \ingroup xrif_reorder_bytepack
  */
xrif_error_t xrif_unreorder_bytepack( xrif_t handle /**< [in/out] the xrif handle */);

/// Perform bytepack_renibble unreordering
/** Calls the type appropriate xrif_unreorder_bytepack_renibble_X function.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  *
  * \returns \ref XRIF_NOERROR on success
  * \returns \ref XRIF_ERROR_NULLPTR if handle is null.
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if either required buffer has insufficient byte capacity, including method padding
  * 
  * \ingroup xrif_reorder_bytepack_renibble
  */
xrif_error_t xrif_unreorder_bytepack_renibble( xrif_t handle /**< [in/out] the xrif handle */);

/// Perform bitpack unreordering
/** \todo document
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  *
  * \ingroup xrif_reorder_bitpack
  */
xrif_error_t xrif_unreorder_bitpack( xrif_t handle /**< [in/out] the xrif handle */);

//==========================================================
//             Compression
//==========================================================

/** \page xrif_optional_codecs Optional external codecs
  * LZ4, LZ4HC, and FastLZ are bundled and always available. zlib and Zstandard are
  * independently optional. The installed xrif_config.h defines XRIF_HAVE_ZLIB and
  * XRIF_HAVE_ZSTD as 0 or 1 for the library build. Use its matching header/library pair.
  * CMake's XRIF_ENABLE_ZLIB and XRIF_ENABLE_ZSTD settings accept AUTO (enable when found),
  * ON (require headers and library), or OFF. AUTO is the default.
  *
  * Disabled backends retain their method identifiers, exported functions, and public
  * context pointer fields; the native types are opaque and no external headers are needed.
  * Setup, option setters, and direct encode/decode functions return XRIF_ERROR_NOTIMPL
  * for non-null handles, and XRIF_ERROR_NULLPTR for null handles. Compression bounds
  * return zero, native-context getters return NULL, and shutdown succeeds for non-null
  * handles because there is no owned context. Metadata getters still report stored options.
  * Selecting an unavailable codec rejects the request without changing the configuration.
  *
  * Header serialization/parsing can still describe disabled codecs; it does not imply
  * that this build can process their payloads. Keep the loaded method identifier and
  * report the unsupported codec instead of substituting another compression format.
  * Static/shared CMake targets propagate enabled codec and OpenMP dependencies.
  */

/// Dispatch compression based on method
/** Calls the relevant compression function based on the value of handle->compress_method.
  *
  * \returns XRIF_ERROR_NULLPTR if handle is null
  * \returns XRIF_ERROR_NOTIMPL if an unknown compression method is configured in handle
  * \returns error codes from the specific compression methods.
  * \returns XRIF_NOERROR on success
  * 
  * \ingroup xrif_compress
  */ 
xrif_error_t xrif_compress( xrif_t handle /**< [in/out] the xrif handle */);

/** \page xrif_decoder_buffers Decoder buffers and payload availability
  *
  * \ref xrif_decompress and the six direct decompression functions read m_compressed_size
  * bytes from the selected source and write the expected reordered extent to m_reordered_buffer:
  *
  * | m_compress_on_raw | Source pointer | Accessible capacity in bytes |
  * | --- | --- | --- |
  * | true | m_raw_buffer | m_raw_buffer_size |
  * | false | m_compressed_buffer | m_compressed_buffer_size |
  *
  * Capacities must truthfully describe accessible allocations. Independently, callers must
  * verify that the complete declared payload has actually been read into that storage.
  * Header parsing only loads metadata; sufficient capacity does not detect a short file/socket
  * read. Decoders cannot discover the actual allocation size or the number of bytes received.
  *
  * The destination must hold \ref xrif_min_reordered_size bytes, including method padding,
  * even when m_raw_size is smaller. Decoding uses the expected extent, not the entire declared
  * destination capacity. Source and reordered destination regions must not overlap.
  * Direct separate-buffer decompression does not use raw storage; \ref xrif_decode
  * additionally needs m_raw_size bytes of raw output storage and validates that storage first.
  * The all-NONE pipeline shortcut uses no reordered buffer and requires the exact raw length.
  *
  * With valid geometry/configuration and representable codec lengths, a missing required
  * buffer returns XRIF_ERROR_NOT_SETUP; insufficient source or destination capacity returns
  * XRIF_ERROR_INSUFFICIENT_SIZE; zero payload length returns XRIF_ERROR_INVALID_SIZE.
  * NONE also requires payload length equal to the expected reordered extent. LZ4, LZ4HC,
  * and FastLZ require input and output lengths at most INT_MAX; Zstandard uses PTRDIFF_MAX.
  * zlib processes size_t totals in bounded uInt windows, without a UINT32_MAX total-length cap.
  * All codecs require output to match the expected extent. A backend parse failure returns
  * XRIF_ERROR_LIBERR; a decoded size mismatch returns XRIF_ERROR_INVALID_SIZE.
  *
  * For zlib and Zstandard, call \ref xrif_set_compress_direction with XRIF_DIRECTION_DECOMPRESS
  * after configuring the method or loading a header. A missing context or wrong direction
  * returns XRIF_ERROR_INVALIDCONFIG. Context and signed-range checks may precede capacity
  * checks. The all-NONE shortcut checks the exact payload length before separate source capacity.
  *
  * Capacity/length preflight errors leave buffer contents unchanged and do not invoke a codec.
  * Once parsing begins, failure may leave partial reordered output and changed codec state.
  * A full pipeline may also have completed earlier stages before a later error. Buffer pointers,
  * capacities, payload length, and ownership are retained; no output rollback is promised.
  * Neither successful decoding nor these boundary checks provide a universal integrity check:
  * accepted trailing bytes and detection of altered payloads depend on the codec.
  */

/// Dispatch decompression based on method
/** Calls the relevant decompression function based on the value of handle->m_compress_method.
  * See \ref xrif_decoder_buffers for source selection, required capacities, errors, and codec setup.
  *
  * \returns XRIF_ERROR_NULLPTR if handle is null
  * \returns XRIF_ERROR_NOTIMPL if an unknown compression method is configured in handle
  * \returns error codes from the specific decompression methods.
  * \returns XRIF_NOERROR on success
  * 
  * \ingroup xrif_compress
  */
xrif_error_t xrif_decompress(xrif_t handle /**< [in/out] the xrif handle */);

//----------------------------------------------------------
//     No Compression
//----------------------------------------------------------

/// Compress using the no compression method
/** This is simply a memory copy.
  *
  * \returns XRIF_ERROR_NULLPTR if handle is null
  * \returns XRIF_ERROR_INSUFFICIENT_SIZE if the destination buffer is not large enough
  * \returns XRIF_NOERROR on success
  * 
  * \ingroup compress_none
  */
xrif_error_t xrif_compress_none( xrif_t handle /**< [in/out] the xrif handle */);

/// Decompress using the no compression method
/** Copies the selected source to the reordered destination without parsing a codec stream.
  * See \ref xrif_decoder_buffers for source selection and the required padded output extent.
  *
  * \returns XRIF_ERROR_NULLPTR if handle is null
  * \returns XRIF_ERROR_NOT_SETUP if a required buffer is missing
  * \returns XRIF_ERROR_INSUFFICIENT_SIZE if source or reordered destination capacity is insufficient
  * \returns XRIF_ERROR_INVALID_SIZE if geometry is invalid or payload length differs from the expected extent
  * \returns XRIF_NOERROR on success
  * 
  * \ingroup compress_none
  */
xrif_error_t xrif_decompress_none( xrif_t handle /**< [in/out] the xrif handle */);

//----------------------------------------------------------
//     LZ4 Compression
//----------------------------------------------------------

/// Set the LZ4 acceleration parameter
/** The LZ4 acceleration parameter is a number greater than or equal to 1.  Larger values speed up the compression
  * process, but with less size reduction.  The default and minimum value is 1 (XRIF_LZ4_ACCEL_MIN).  
  * The maximum value is 65537 (XRIF_LZ4_ACCEL_MAX).  The LZ4 docs claim a +-3% improvement in speed for each increment.
  *
  * \returns \ref XRIF_ERROR_NULLPTR if `handle` is a NULL pointer
  * \returns \ref XRIF_ERROR_BADARG if `lz4_accel` is out of range.  Will set value to correspondling min or max limit.
  * \returns \ref XRIF_NOERROR on success.
  * 
  * \ingroup compress_lz4
  */ 
xrif_error_t xrif_set_lz4_acceleration( xrif_t handle,    ///< [in/out] the xrif handle to be configured
                                        int32_t lz4_accel ///< [in] LZ4 acceleration parameter
                                      );

/// Get the LZ4 acceleration of the configured handle.
/** This returns the current value of the LZ4 acceleration.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, XRIF_ERROR_NULLPTR is returned.
  * 
  * \returns the LZ4 acceleration unless an error occurs, in which case XRIF_ERROR_NULLPTR.
  * 
  * \ingroup compress_lz4
  */
xrif_int_t xrif_lz4_acceleration( xrif_t handle /**< [in] the xrif handle*/);

/// Calculate the minimum size of the compressed buffer for LZ4 compression
/**
  * This uses lz4::LZ4_compressBound for the minimum reordered buffer size.
  * 
  * \returns the minimum size on success
  * \returns 0 otherwise
  * 
  * \ingroup compress_lz4
  */
size_t xrif_min_compressed_size_lz4(xrif_t handle /**< [in] the xrif handle */);

/// Compress using LZ4
/**
  * \returns XRIF_ERROR_NULLPTR if handle is null
  * \returns XRIF_ERROR_INSUFFICIENT_SIZE if the destination buffer is not large enough
  * \returns XRIF_ERROR_FAILURE if lz4_compress_fast returns 0
  * \returns XRIF_NOERROR on success
  * 
  * Tested by:
  * - \ref encode_previous_bytepack_lz4_int16_inc
  * 
  * \ingroup compress_lz4
  */
xrif_error_t xrif_compress_lz4( xrif_t handle /**< [in/out] the xrif handle */);

/// Decompress using LZ4
/** See \ref xrif_decoder_buffers for source selection, capacities, and partial output on errors.
  * Input length and expected reordered output extent must each fit int (at most INT_MAX).
  *
  * \returns XRIF_ERROR_NULLPTR if handle is null
  * \returns XRIF_ERROR_NOT_SETUP if a required buffer is missing
  * \returns XRIF_ERROR_INSUFFICIENT_SIZE if source or reordered destination capacity is insufficient
  * \returns XRIF_ERROR_LIBERR if LZ4_decompress_safe fails
  * \returns XRIF_ERROR_INVALID_SIZE for invalid geometry, zero/out-of-range lengths, or a decoded size mismatch
  * \returns XRIF_NOERROR on success
  * 
  * \ingroup compress_lz4
  */
xrif_error_t xrif_decompress_lz4( xrif_t handle /**< [in/out] the xrif handle */);

//----------------------------------------------------------
//     LZ4HC Compression
//----------------------------------------------------------

/// Set the LZ4HC compression level
/** The LZ4HC compression level is a number greater than or equal to 1 and less than or equal to 12.  Larger values should result in
  * better  compression, but with slower speeds.  The default value is 9 (XRIF_LZ4HC_CLEVEL_DEFAULT).  
  * The maximum value is 12 (XRIF_LZ4HC_CLEVEL_MAX ).  
  *
  * \returns \ref XRIF_ERROR_NULLPTR if `handle` is a NULL pointer
  * \returns \ref XRIF_ERROR_BADARG if `lz4hc_clevel` is out of range.  Will set value to correspondling min or max limit.
  * \returns \ref XRIF_NOERROR on success.
  * 
  * \ingroup compress_lz4hc
  */ 
xrif_error_t xrif_set_lz4hc_level( xrif_t handle,       ///< [in/out] the xrif handle to be configured
                                   int32_t lz4hc_clevel ///< [in] LZ4HC compression level
                                 );

/// Get the LZ4 HC compression level of the configured handle.
/** This returns the current value of the LZ4 HC compression level.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, XRIF_ERROR_NULLPTR is returned.
  * 
  * \returns the LZ4 HC compression level unless an error occurs, in which case XRIF_ERROR_NULLPTR.
  * 
  * \ingroup compress_lz4hc
  */
xrif_int_t xrif_lz4hc_level( xrif_t handle /**< [in] the xrif handle*/);

/// Calculate the minimum size of the compressed buffer for LZ4HC compression
/**
  * This uses lz4::LZ4_compressBound for the minimum reordered buffer size.
  * 
  * \returns the minimum size on success
  * \returns 0 otherwise
  * 
  * \ingroup compress_lz4hc
  */
size_t xrif_min_compressed_size_lz4hc(xrif_t handle /**< [in] the xrif handle */);

/// Compress using LZ4HC
/**
  * \returns XRIF_ERROR_NULLPTR if handle is null
  * \returns XRIF_ERROR_INSUFFICIENT_SIZE if the destination buffer is not large enough
  * \returns XRIF_ERROR_FAILURE if lz4_compress_fast returns 0
  * \returns XRIF_NOERROR on success
  * 
  * \ingroup compress_lz4hc
  */
xrif_error_t xrif_compress_lz4hc( xrif_t handle /**< [in/out] the xrif handle */);

/// Decompress using LZ4HC
/** See \ref xrif_decoder_buffers for source selection, capacities, and partial output on errors.
  * Input length and expected reordered output extent must each fit int (at most INT_MAX).
  *
  * \returns XRIF_ERROR_NULLPTR if handle is null
  * \returns XRIF_ERROR_NOT_SETUP if a required buffer is missing
  * \returns XRIF_ERROR_INSUFFICIENT_SIZE if source or reordered destination capacity is insufficient
  * \returns XRIF_ERROR_LIBERR if LZ4_decompress_safe fails
  * \returns XRIF_ERROR_INVALID_SIZE for invalid geometry, zero/out-of-range lengths, or a decoded size mismatch
  * \returns XRIF_NOERROR on success
  * 
  * \ingroup compress_lz4hc
  */
xrif_error_t xrif_decompress_lz4hc( xrif_t handle /**< [in/out] the xrif handle */);

//----------------------------------------------------------
//     FastLZ Compression
//----------------------------------------------------------

/// Set the FastLZ compression level
/** The FastLZ compression level can be either 1 or 2. 1 is faster but lower compression, 2 is slower but better compression.  
  * The FastLZ docs say that 1 will be generally useful on short data.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if `handle` is a NULL pointer
  * \returns \ref XRIF_ERROR_BADARG if `fastlz_lev` is out of range.  Will set value to 1.
  * \returns \ref XRIF_NOERROR on success.
  * 
  * \ingroup compress_fastlz
  */ 
xrif_error_t xrif_set_fastlz_level( xrif_t handle,     ///< [in/out] the xrif handle to be configured
                                    int32_t fastlz_lev ///< [in] FastLZ level
                                  );

/// Get the FastLZ compression level of the configured handle.
/** This returns the current value of the FastLZ compression level.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, XRIF_ERROR_NULLPTR is returned.
  * 
  * \returns the FastLZ compression level unless an error occurs, in which case XRIF_ERROR_NULLPTR.
  * 
  * \ingroup compress_fastlz
  */
xrif_int_t xrif_fastlz_level( xrif_t handle /**< [in] the xrif handle*/);

/// Calculate the minimum size of the compressed buffer for FastLZ compression
/**
  * This calculates 1.05 x the minimum reordered buffer size I.A.W. the FastLZ requirement.
  * 
  * \returns the minimum size on success
  * \returns 0 otherwise
  * 
  * \ingroup compress_fastlz
  */
size_t xrif_min_compressed_size_fastlz(xrif_t handle /**< [in] the xrif handle */);

/// Compress using FastLZ
/**
  * \returns XRIF_ERROR_NULLPTR if handle is null
  * \returns XRIF_ERROR_INSUFFICIENT_SIZE if the destination buffer is not large enough
  * \returns XRIF_ERROR_FAILURE if fastlz_compress_level returns 0
  * \returns XRIF_NOERROR on 
  * 
  * \ingroup compress_fastlz
  */
xrif_error_t xrif_compress_fastlz( xrif_t handle /**< [in/out] the xrif handle */);

/// Decompress using FastLZ
/**
  * Reads m_compressed_size bytes from the raw buffer when m_compress_on_raw is true,
  * or from the separate compressed buffer otherwise, into the reordered buffer.
  * Declared capacities must describe accessible storage; callers must also verify
  * that the complete payload was read before decoding. Capacity/length preflight
  * errors leave buffer contents unchanged. Malformed input can leave partial
  * reordered output; buffer ownership is retained on every error.
  * See \ref xrif_decoder_buffers for padding and shared decoder requirements.
  * Input length and expected reordered output extent must each be at most INT_MAX.
  *
  * \returns XRIF_ERROR_NULLPTR if handle is null
  * \returns XRIF_ERROR_NOT_SETUP if a required buffer is missing
  * \returns XRIF_ERROR_INSUFFICIENT_SIZE if the source or reordered destination is too small
  * \returns XRIF_ERROR_INVALID_SIZE for zero/nonrepresentable lengths, invalid geometry,
  * or a decoded length different from the expected reordered extent
  * \returns XRIF_ERROR_LIBERR if FastLZ rejects a malformed or truncated payload
  * \returns XRIF_NOERROR on success
  * 
  * \ingroup compress_fastlz
  */
xrif_error_t xrif_decompress_fastlz( xrif_t handle /**< [in/out] the xrif handle */);

//----------------------------------------------------------
//     zstd Compression
//----------------------------------------------------------

/// Allocate and configure the `zstd` context
/** The `zstd` context structure for the configured direction is allocated and configured.
  * If direction is compression, the compression level is set in the context structure.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if \p handle is a NULL pointer.
  * \returns \ref XRIF_ERROR_INVALIDCONFIG if an invalid direction is specified in handle.
  * \returns \ref XRIF_ERROR_LIBERR + code on an error from `zstd`, where code is the `zstd` error code.
  * \returns \ref XRIF_ERROR_MALLOC if an allocation error occurs.  Check errno in this case.
  * \returns \ref XRIF_NOERROR on success.
  * 
  * \todo move to private
  * 
  * \ingroup compress_zstd
  */
xrif_error_t xrif_setup_zstd(xrif_t handle );

/// De-allocate the `zstd` context
/** The `zstd` context structures owned by handle are free()-ed using the `zstd` library calls.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if \p handle is a NULL pointer.
  * \returns \ref XRIF_ERROR_INVALIDCONFIG if an invalid direction is specified in handle.
  * \returns \ref XRIF_ERROR_LIBERR + code on an error from `zstd`, where code is the `zstd` error code.
  * \returns \ref XRIF_NOERROR on success.
  * 
  * \todo move to private
  * 
  * \ingroup compress_zstd
  */
xrif_error_t xrif_shutdown_zstd(xrif_t handle );

/// Set the zstd compression level
/** The zstd compression level can be any value from ZSTD_minCLevel() (currently -131072) to ZSTD_maxCLevel() (currently 22). 
  * The lower the number the faster but with lower compression.  Setting 0 is equivalent to ZSTD_CLEVEL_DEFAULT (currently 3).
  * Note that the xrif default, XRIF_ZSTD_LEVEL_DEFAULT, is 1. 
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if `handle` is a NULL pointer
  * \returns \ref XRIF_ERROR_BADARG if `zstd_lev` is out of range.  Will set value to 1.
  * \returns \ref XRIF_NOERROR on success.
  * 
  * \ingroup compress_zstd
  */ 
xrif_error_t xrif_set_zstd_level( xrif_t handle,   ///< [in/out] the xrif handle to be configured
                                  int32_t zstd_lev ///< [in] new zstd level
                                );

/// Get the zstd compression context structure of the configured handle.
/** This returns the current pointer to the zstd compression context structure.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, NULL is returned.  This result could also indicate
  * an uninitialized handle.  If further discrimination is needed you must check handle before calling this function.
  * 
  * \returns the zstd context structure pointer;
  * \returns NULL if handle is NULL or uninitialized
  * 
  * \ingroup compress_zstd
  */
ZSTD_CCtx * xrif_zstd_cctx( xrif_t handle /**< [in] the xrif handle*/);

/// Get the zstd decompression context structure of the configured handle.
/** This returns the current pointer to the zstd decompression context structure.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, NULL is returned.  This result could also indicate
  * an uninitialized handle.  If further discrimination is needed you must check handle before calling this function.
  * 
  * \returns the zstd context structure pointer;
  * \returns NULL if handle is NULL or uninitialized
  * 
  * \ingroup compress_zstd
  */
ZSTD_DCtx * xrif_zstd_dctx( xrif_t handle /**< [in] the xrif handle*/);

/// Get the zstd compression level of the configured handle.
/** This returns the current zstd compression level.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, XRIF_ERROR_NULLPTR is returned. 
  * 
  * \returns the zstd compression level unless an error occurs.
  * \returns XRIF_ERROR_NULLPTR if handle is NULL. 
  * 
  * \ingroup compress_zstd
  */
xrif_int_t xrif_zstd_level( xrif_t handle /**< [in] the xrif handle*/);

/// Calculate the minimum size of the compressed buffer for zstd compression
/**
  * This uses zstd::ZSTD_compressBound for the minimum reordered buffer size.
  * 
  * \returns the minimum size on success
  * \returns 0 otherwise
  * 
  * \ingroup compress_zstd
  */
size_t xrif_min_compressed_size_zstd(xrif_t handle /**< [in] the xrif handle */);

/// Compress using zstd deflate
/** \todo document
  *
  * \ingroup compress_zstd
  */
xrif_error_t xrif_compress_zstd( xrif_t handle /**< [in/out] the xrif handle */);

/// Decompress using Zstandard
/** See \ref xrif_decoder_buffers for source selection, capacities, and partial output on errors.
  * Input length and expected reordered output extent must each be at most PTRDIFF_MAX.
  * Requires a live decompression context set up by \ref xrif_set_compress_direction
  * with XRIF_DIRECTION_DECOMPRESS after method configuration or header loading.
  *
  * \returns XRIF_ERROR_NULLPTR if handle is null
  * \returns XRIF_ERROR_INVALIDCONFIG if direction or codec context is not configured for decompression
  * \returns XRIF_ERROR_NOT_SETUP if a required buffer is missing
  * \returns XRIF_ERROR_INSUFFICIENT_SIZE if source or reordered destination capacity is insufficient
  * \returns XRIF_ERROR_INVALID_SIZE for invalid geometry, zero/out-of-range lengths, or a decoded size mismatch
  * \returns XRIF_ERROR_LIBERR if the backend rejects the stream or its processing fails
  * \returns XRIF_NOERROR on success
  *
  * \ingroup compress_zstd
  */
xrif_error_t xrif_decompress_zstd( xrif_t handle /**< [in/out] the xrif handle */);

//----------------------------------------------------------
//     zlib Compression
//----------------------------------------------------------

/// Allocate and configure the `zlib` stream structure
/** The `zlib` stream structure is configured for either compression (deflate) or decompression (inflate)
  * according to the current compression direction.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if \p handle is a NULL pointer.
  * \returns \ref XRIF_ERROR_INVALIDCONFIG if an invalid direction is specified in handle.
  * \returns \ref XRIF_ERROR_LIBERR + code on an error from `zlib`, where code is the `zlib` error code.
  * \returns \ref XRIF_ERROR_MALLOC if an allocation error occurs.  Check errno in this case.
  * \returns \ref XRIF_NOERROR on success.
  * 
  * \todo move to private
  * 
  * \ingroup compress_zlib
  */
xrif_error_t xrif_setup_zlib(xrif_t handle );

/// De-allocate the `zlib` stream structure
/** The `zlib` end function is called and the `z_stream` structure owned by handle is free()-ed.
  * 
  * \returns \ref XRIF_ERROR_NULLPTR if \p handle is a NULL pointer.
  * \returns \ref XRIF_ERROR_INVALIDCONFIG if an invalid direction is specified in handle.
  * \returns \ref XRIF_ERROR_LIBERR + code on an error from `zlib`, where code is the `zlib` error code.
  * \returns \ref XRIF_NOERROR on success.
  * 
  * \todo move to private
  * 
  * \ingroup compress_zlib
  */
xrif_error_t xrif_shutdown_zlib(xrif_t handle );

/// Set the zlib compression level for subsequent encodes.
/** Valid levels are 0 (stored), 1 (fastest) through 9 (highest compression); the default
  * is XRIF_ZLIB_LEVEL_DEFAULT. An active compressor is replaced with a fresh context,
  * so successful changes apply on the next encode even after earlier streams completed.
  * Initialization failure preserves the previous context and options. A decompressor
  * is retained; the new options apply when compression is selected again.
  * XRIF processes whole streams per call. Reconfigure between calls; external pending
  * native-stream work is not preserved by replacing a compressor.
  *
  * \returns \ref XRIF_ERROR_NULLPTR if handle is NULL
  * \returns \ref XRIF_ERROR_NOTIMPL if zlib is disabled; no metadata is changed
  * \returns \ref XRIF_ERROR_BADARG after applying the default for an out-of-range level
  * \returns a setup/cleanup error if native context replacement fails, taking precedence over BADARG
  * \returns \ref XRIF_NOERROR on success
  * \ingroup compress_zlib
  */
xrif_error_t xrif_set_zlib_level( xrif_t     handle /**< [in/out] the xrif handle */,
                                  xrif_int_t zlib_lev /**< [in] level from 0 through 9 */ );

/// Set the zlib strategy for subsequent encodes.
/** Strategies are Z_DEFAULT_STRATEGY (0), Z_FILTERED (1), Z_HUFFMAN_ONLY (2), Z_RLE (3),
  * and Z_FIXED (4). The default is XRIF_ZLIB_STRATEGY_DEFAULT (Z_RLE).
  * Active-context replacement and failure behavior match \ref xrif_set_zlib_level.
  *
  * \returns \ref XRIF_ERROR_NULLPTR if handle is NULL
  * \returns \ref XRIF_ERROR_NOTIMPL if zlib is disabled; no metadata is changed
  * \returns \ref XRIF_ERROR_BADARG after applying the default for an out-of-range strategy
  * \returns a setup/cleanup error if native context replacement fails, taking precedence over BADARG
  * \returns \ref XRIF_NOERROR on success
  * \ingroup compress_zlib
  */
xrif_error_t xrif_set_zlib_strategy( xrif_t     handle /**< [in/out] the xrif handle */,
                                     xrif_int_t zlib_strat /**< [in] strategy from 0 through 4 */ );

/// Get the zlib stream structure of the configured handle.
/** This returns the current pointer to the zlib stream structure.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, NULL is returned.  This result could also indicate
  * an uninitialized handle.  If further discrimination is needed you must check handle before calling this function.
  * 
  * \returns the zlib stream structure pointer
  * \returns NULL if handle is NULL or uninitialized
  * 
  * \ingroup compress_zlib
  */
z_stream * xrif_zlib_stream( xrif_t handle /**< [in] the xrif handle*/);

/// Get the zlib compression level of the configured handle.
/** This returns the current zlib compression level.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, XRIF_ERROR_NULLPTR is returned. 
  * 
  * \returns the zlib compression level unless an error occurs.
  * \returns XRIF_ERROR_NULLPTR if handle is NULL. 
  * 
  * \ingroup compress_zlib
  */
xrif_int_t xrif_zlib_level( xrif_t handle /**< [in] the xrif handle*/);

/// Get the zlib compression strategy of the configured handle.
/** This returns the current zlib compression strategy.
  *
  * Error handling: the only possible error is that \p handle is NULL.  In this case, XRIF_ERROR_NULLPTR is returned.
  * 
  * \returns the zlib compression level unless an error occurs.
  * \returns XRIF_ERROR_NULLPTR if handle is NULL.
  * 
  * \ingroup compress_zlib
  */
xrif_int_t xrif_zlib_strategy( xrif_t handle /**< [in] the xrif handle*/);

/// Calculate the minimum size of the compressed buffer for zlib compression
/**
  * This uses zlib::deflateBound for the minimum reordered buffer size.
  * 
  * \returns the minimum size on success
  * \returns 0 otherwise
  * 
  * \ingroup compress_zlib
  */
size_t xrif_min_compressed_size_zlib(xrif_t handle /**< [in] the xrif handle */);

/// Compress using zlib deflate
/** \todo document
  *
  * \ingroup compress_zlib
  */ 
xrif_error_t xrif_compress_zlib( xrif_t handle /**< [in/out] the xrif handle */);

/// Decompress using zlib inflate
/** See \ref xrif_decoder_buffers for source selection, capacities, and partial output on errors.
  * Uses bounded uInt windows with size_t totals; a complete stream trailer is required.
  * The stream must consume exactly m_compressed_size bytes; trailing input returns XRIF_ERROR_INVALID_SIZE.
  * Requires a live decompression context set up by \ref xrif_set_compress_direction
  * with XRIF_DIRECTION_DECOMPRESS after method configuration or header loading.
  *
  * \returns XRIF_ERROR_NULLPTR if handle is null
  * \returns XRIF_ERROR_INVALIDCONFIG if direction or codec context is not configured for decompression
  * \returns XRIF_ERROR_NOT_SETUP if a required buffer is missing
  * \returns XRIF_ERROR_INSUFFICIENT_SIZE if source or reordered destination capacity is insufficient
  * \returns XRIF_ERROR_INVALID_SIZE for invalid geometry, zero/out-of-range lengths, or a decoded size mismatch
  * \returns XRIF_ERROR_LIBERR if the backend rejects the stream or its processing fails
  * \returns XRIF_NOERROR on success
  *
  * \ingroup compress_zlib
  */
xrif_error_t xrif_decompress_zlib( xrif_t handle /**< [in/out] the xrif handle */);

//==========================================================
//             Performance
//==========================================================

/// Control whether encoding and decoding update their respective cached performance results.
/** Disabling updates preserves the last saved values. Stage timestamps can still change.
 *  Getters such as \ref xrif_encode_time return the last measured result. Use \ref xrif_calc_encode_time
 *  to calculate from the current timestamps. The same distinction applies to \ref xrif_decode_time
 *  and \ref xrif_calc_decode_time. Rates are zero when the measured duration is zero.
 *  \returns XRIF_NOERROR on success or XRIF_ERROR_NULLPTR for a null handle.
 *  \ingroup xrif_performance
 */
xrif_error_t
xrif_set_calc_performance( xrif_t        handle /**< [in/out] Initialized handle. */,
                           unsigned char enabled /**< [in] Nonzero to enable updates, zero to disable. */ );

/// Get the performance calculation flag.
/** \returns Nonzero when enabled, zero when disabled or for a null handle.
 *  \ingroup xrif_performance
 */
unsigned char xrif_calc_performance( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the cached compression ratio (compressed bytes divided by raw bytes).
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for a null handle.
 *  \see xrif_calc_compression_ratio
 *  \ingroup xrif_performance
 */
double xrif_compression_ratio( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the cached encode time in seconds.
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for a null handle.
 *  \see xrif_calc_encode_time
 *  \ingroup xrif_performance
 */
double xrif_encode_time( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the cached encode rate in bytes per second.
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for a null handle.
 *  \see xrif_calc_encode_rate
 *  \ingroup xrif_performance
 */
double xrif_encode_rate( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the cached difference time in seconds.
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for a null handle.
 *  \see xrif_calc_difference_time
 *  \ingroup xrif_performance
 */
double xrif_difference_time( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the cached difference rate in bytes per second.
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for a null handle.
 *  \see xrif_calc_difference_rate
 *  \ingroup xrif_performance
 */
double xrif_difference_rate( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the cached reorder time in seconds.
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for a null handle.
 *  \see xrif_calc_reorder_time
 *  \ingroup xrif_performance
 */
double xrif_reorder_time( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the cached reorder rate in bytes per second.
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for a null handle.
 *  \see xrif_calc_reorder_rate
 *  \ingroup xrif_performance
 */
double xrif_reorder_rate( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the cached compress time in seconds.
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for a null handle.
 *  \see xrif_calc_compress_time
 *  \ingroup xrif_performance
 */
double xrif_compress_time( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the cached compress rate in bytes per second.
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for a null handle.
 *  \see xrif_calc_compress_rate
 *  \ingroup xrif_performance
 */
double xrif_compress_rate( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the cached decoding time in seconds.
/** \returns The last value saved by \ref xrif_decode, or zero before measurement or for a null handle.
 *  \see xrif_calc_decode_time
 *  \ingroup xrif_performance
 */
double xrif_decode_time( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the cached decoding rate in bytes per second.
/** \returns The last value saved by \ref xrif_decode, or zero before measurement or for a null handle.
 *  \see xrif_calc_decode_rate
 *  \ingroup xrif_performance
 */
double xrif_decode_rate( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the cached decompression time in seconds.
/** \returns The last value saved by \ref xrif_decode, or zero before measurement or for a null handle.
 *  \see xrif_calc_decompress_time
 *  \ingroup xrif_performance
 */
double xrif_decompress_time( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the cached decompression rate in bytes per second.
/** \returns The last value saved by \ref xrif_decode, or zero before measurement or for a null handle.
 *  \see xrif_calc_decompress_rate
 *  \ingroup xrif_performance
 */
double xrif_decompress_rate( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the cached unreordering time in seconds.
/** \returns The last value saved by \ref xrif_decode, or zero before measurement or for a null handle.
 *  \see xrif_calc_unreorder_time
 *  \ingroup xrif_performance
 */
double xrif_unreorder_time( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the cached unreordering rate in bytes per second.
/** \returns The last value saved by \ref xrif_decode, or zero before measurement or for a null handle.
 *  \see xrif_calc_unreorder_rate
 *  \ingroup xrif_performance
 */
double xrif_unreorder_rate( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the cached undifferencing time in seconds.
/** \returns The last value saved by \ref xrif_decode, or zero before measurement or for a null handle.
 *  \see xrif_calc_undifference_time
 *  \ingroup xrif_performance
 */
double xrif_undifference_time( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the cached undifferencing rate in bytes per second.
/** \returns The last value saved by \ref xrif_decode, or zero before measurement or for a null handle.
 *  \see xrif_calc_undifference_rate
 *  \ingroup xrif_performance
 */
double xrif_undifference_rate( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the recorded start of differencing.
/** \returns A copy of the timestamp, or a zero timespec before recording or for a null handle.
 *  \ingroup xrif_performance
 */
struct timespec xrif_ts_difference_start( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the recorded start of reordering.
/** \returns A copy of the timestamp, or a zero timespec before recording or for a null handle.
 *  \ingroup xrif_performance
 */
struct timespec xrif_ts_reorder_start( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the recorded start of compression.
/** \returns A copy of the timestamp, or a zero timespec before recording or for a null handle.
 *  \ingroup xrif_performance
 */
struct timespec xrif_ts_compress_start( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the recorded end of compression.
/** \returns A copy of the timestamp, or a zero timespec before recording or for a null handle.
 *  \ingroup xrif_performance
 */
struct timespec xrif_ts_compress_done( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the recorded start of decompression.
/** \returns A copy of the timestamp, or a zero timespec before recording or for a null handle.
 *  \ingroup xrif_performance
 */
struct timespec xrif_ts_decompress_start( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the recorded start of unreordering.
/** \returns A copy of the timestamp, or a zero timespec before recording or for a null handle.
 *  \ingroup xrif_performance
 */
struct timespec xrif_ts_unreorder_start( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the recorded start of undifferencing.
/** \returns A copy of the timestamp, or a zero timespec before recording or for a null handle.
 *  \ingroup xrif_performance
 */
struct timespec xrif_ts_undifference_start( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Get the recorded end of undifferencing.
/** \returns A copy of the timestamp, or a zero timespec before recording or for a null handle.
 *  \ingroup xrif_performance
 */
struct timespec xrif_ts_undifference_done( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the compression ratio from the current sizes.
/** Leaves the saved \ref xrif_compression_ratio unchanged.
 *  \returns Compressed bytes divided by raw bytes, or zero for a null handle or zero raw size.
 *  \ingroup xrif_performance
 */
double xrif_calc_compression_ratio( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the encoding time from the current timestamps.
/** \returns Elapsed seconds from \ref xrif_ts_difference_start to \ref xrif_ts_compress_done.
 *  \returns Zero for a null handle, invalid nanoseconds or a nonpositive interval.
 *  \ingroup xrif_performance
 */
double xrif_calc_encode_time( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the encoding rate from the current raw size and timestamps.
/** \returns Raw bytes per second using \ref xrif_calc_encode_time.
 *  \returns Zero for a null handle, zero raw size or zero elapsed time.
 *  \ingroup xrif_performance
 */
double xrif_calc_encode_rate( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the differencing time from the current timestamps.
/** \returns Elapsed seconds from \ref xrif_ts_difference_start to \ref xrif_ts_reorder_start.
 *  \returns Zero for a null handle, invalid nanoseconds or a nonpositive interval.
 *  \ingroup xrif_performance
 */
double xrif_calc_difference_time( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the differencing rate from the current raw size and timestamps.
/** \returns Raw bytes per second using \ref xrif_calc_difference_time.
 *  \returns Zero for a null handle, zero raw size or zero elapsed time.
 *  \ingroup xrif_performance
 */
double xrif_calc_difference_rate( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the reordering time from the current timestamps.
/** \returns Elapsed seconds from \ref xrif_ts_reorder_start to \ref xrif_ts_compress_start.
 *  \returns Zero for a null handle, invalid nanoseconds or a nonpositive interval.
 *  \ingroup xrif_performance
 */
double xrif_calc_reorder_time( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the reordering rate from the current raw size and timestamps.
/** \returns Raw bytes per second using \ref xrif_calc_reorder_time.
 *  \returns Zero for a null handle, zero raw size or zero elapsed time.
 *  \ingroup xrif_performance
 */
double xrif_calc_reorder_rate( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the compression time from the current timestamps.
/** \returns Elapsed seconds from \ref xrif_ts_compress_start to \ref xrif_ts_compress_done.
 *  \returns Zero for a null handle, invalid nanoseconds or a nonpositive interval.
 *  \ingroup xrif_performance
 */
double xrif_calc_compress_time( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the compression rate from the current raw size and timestamps.
/** \returns Raw bytes per second using \ref xrif_calc_compress_time.
 *  \returns Zero for a null handle, zero raw size or zero elapsed time.
 *  \ingroup xrif_performance
 */
double xrif_calc_compress_rate( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the decoding time from the current timestamps.
/** \returns Elapsed seconds from \ref xrif_ts_decompress_start to \ref xrif_ts_undifference_done.
 *  \returns Zero for a null handle, invalid nanoseconds or a nonpositive interval.
 *  \ingroup xrif_performance
 */
double xrif_calc_decode_time( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the decoding rate from the current raw size and timestamps.
/** \returns Raw bytes per second using \ref xrif_calc_decode_time.
 *  \returns Zero for a null handle, zero raw size or zero elapsed time.
 *  \ingroup xrif_performance
 */
double xrif_calc_decode_rate( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the undifferencing time from the current timestamps.
/** \returns Elapsed seconds from \ref xrif_ts_undifference_start to \ref xrif_ts_undifference_done.
 *  \returns Zero for a null handle, invalid nanoseconds or a nonpositive interval.
 *  \ingroup xrif_performance
 */
double xrif_calc_undifference_time( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the undifferencing rate from the current raw size and timestamps.
/** \returns Raw bytes per second using \ref xrif_calc_undifference_time.
 *  \returns Zero for a null handle, zero raw size or zero elapsed time.
 *  \ingroup xrif_performance
 */
double xrif_calc_undifference_rate( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the unreordering time from the current timestamps.
/** \returns Elapsed seconds from \ref xrif_ts_unreorder_start to \ref xrif_ts_undifference_start.
 *  \returns Zero for a null handle, invalid nanoseconds or a nonpositive interval.
 *  \ingroup xrif_performance
 */
double xrif_calc_unreorder_time( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the unreordering rate from the current raw size and timestamps.
/** \returns Raw bytes per second using \ref xrif_calc_unreorder_time.
 *  \returns Zero for a null handle, zero raw size or zero elapsed time.
 *  \ingroup xrif_performance
 */
double xrif_calc_unreorder_rate( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the decompression time from the current timestamps.
/** \returns Elapsed seconds from \ref xrif_ts_decompress_start to \ref xrif_ts_unreorder_start.
 *  \returns Zero for a null handle, invalid nanoseconds or a nonpositive interval.
 *  \ingroup xrif_performance
 */
double xrif_calc_decompress_time( xrif_t handle /**< [in] Initialized handle or NULL. */ );

/// Calculate the decompression rate from the current raw size and timestamps.
/** \returns Raw bytes per second using \ref xrif_calc_decompress_time.
 *  \returns Zero for a null handle, zero raw size or zero elapsed time.
 *  \ingroup xrif_performance
 */
double xrif_calc_decompress_rate( xrif_t handle /**< [in] Initialized handle or NULL. */ );

//==========================================================
//             Utilities
//==========================================================

/// Return the size of the type specified by the code.
/**
  * \returns the equivalent to `sizeof(type)` for the specified type code.
  * \returns 0 if the `type_code` is invalid
  * 
  * \ingroup xrif_utils
  */  
size_t xrif_typesize( xrif_int_t type_code /**< [in] the type code*/);

/// Calculate the signed difference between two timestamps.
/** \returns The difference in seconds (\p ts1 minus \p ts0), negative when the end precedes the start.
 *  \returns Zero if either pointer is NULL or either nanosecond field is outside [0, 999999999].
 *  \ingroup xrif_utils
 */
double xrif_ts_difference( struct timespec *ts1 /**< [in] End time or NULL. */,
                           struct timespec *ts0 /**< [in] Start time or NULL. */ );

/// Get a string describing the difference method
/** Returns a pointer to a string describing the difference method.
  *
  * \returns a pointer to the string if `diff_method` is valid
  * \returns NULL if `diff_method` is not valid
  * 
  * \ingroup xrif_utils
  */  
const char * xrif_difference_method_string( int diff_method /**< [in] the difference method */);

/// Get a string describing the reordering method
/** Returns a pointer to a string describing the reordering method.
  *
  * \returns a pointer to the string if `reorder_method` is valid
  * \returns NULL if `reorder_method` is not valid
  * 
  * \ingroup xrif_utils
  */  
const char * xrif_reorder_method_string( int reorder_method /**< [in] the reorder method*/);

/// Get a string describing the compression method
/** Returns a pointer to a string describing the compression method.
  *
  * \returns a pointer to the string if `compress_method` is valid
  * \returns NULL if `compress_method` is not valid
  * 
  * \ingroup xrif_utils
  */  
const char * xrif_compress_method_string( int compress_method /**< [in] the compression method*/);

#ifdef __cplusplus
//extern "C"
}
#endif
   
#endif //xrif_xrif_h
