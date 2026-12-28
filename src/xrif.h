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

/// Temporal mean differencing for signed or unsigned 16-, 32- and 64-bit cubes.
/** Store one residual per input pixel followed by the PIXELL-differenced reference.
 * The header retains the original dimensions. Single frames use PIXELL directly.
 * \see xrif_set_mean_size
 * \ingroup diff_methods
 */
#define XRIF_DIFFERENCE_MEAN (210)

/// Temporal mean differencing with a Paeth-predicted reference.
/** Uses the same sample settings and layout as \ref XRIF_DIFFERENCE_MEAN.
 * A single image uses \ref XRIF_DIFFERENCE_PAETH directly.
 * \ingroup diff_methods
 */
#define XRIF_DIFFERENCE_MEAN_PAETH ( 211 )

/// Default maximum number of frames averaged by MEAN.
/** \ingroup diff_methods */
#define XRIF_MEAN_SIZE_DEFAULT (100)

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

/// Paeth differencing within each integer image plane.
/** Use the closest of left, above and upper left to left + above − upper left.
 * Break ties in that order. Use left on the first row, above on the first column
 * and zero at the origin. Signed samples use signed distances.
 * \ingroup diff_methods
 */
#define XRIF_DIFFERENCE_PAETH ( 320 )

/// Predict changes in intervals between timestamp records.
/** Use UINT64 records with height and depth one and one frame per record. Each record
 * contains an optional leading counter followed by one or more seconds/nanoseconds
 * pairs. Set width to twice the number of timestamps plus one if a counter is present.
 * Nanoseconds must be in [0, 1000000000). Invalid nanoseconds return XRIF_ERROR_BADARG.
 * \ingroup diff_methods
 */
#define XRIF_DIFFERENCE_TIMESPEC ( 400 )

/// Default to MEAN for signed and unsigned 16-bit integers.
/** New handles retain PREVIOUS for wider integers. Passing this alias explicitly selects MEAN for them.
 * Select XRIF_DIFFERENCE_PREVIOUS explicitly for readers without MEAN support.
 * \ingroup diff_methods
 */
#define XRIF_DIFFERENCE_DEFAULT XRIF_DIFFERENCE_MEAN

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

/// Use hybrid compression for signed and unsigned 16-bit BITPACK data.
/** Requires both zlib and Zstandard. Planes 0 and 4–9 use zlib, 1–3 are
 * literal and 10–15 use Zstandard. A plane that would expand is stored
 * literally. The method has fixed settings independent of individual codec
 * options. See \ref xrif_header_formats for the payload layout and
 * \ref hybrid_bitpack for round-trip and wire format checks.
 *
 * \ingroup compress_methods
 */
#define XRIF_COMPRESS_HYBRID (140)

/// Use Rice compression for signed and unsigned 16-bit integers.
/** Requires \ref XRIF_DIFFERENCE_NONE and \ref XRIF_REORDER_NONE. Each independent
 * chunk predicts adjacent samples internally. Worker count does not affect the payload.
 * See \ref xrif_header_formats for the layout and \ref rice_chunks for tests.
 *
 * \ingroup compress_methods
 */
#define XRIF_COMPRESS_RICE (150)

/// Compress reordered bytes as one XZ stream using liblzma preset 1 and CRC64.
/** Requires XRIF_HAVE_XZ. See \ref xrif_header_formats for the stream constraints.
 * \ingroup compress_methods
 */
#define XRIF_COMPRESS_XZ ( 160 )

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
#define XRIF_TYPECODE_COMPLEX_DOUBLE ( 12 )

/// An ID is zero, stale, malformed or outside this instance's registry. \ingroup error_codes
#define XRIF_ERROR_INVALID_HANDLE ( -130 )
/// Another operation holds incompatible access. No work was started. \ingroup error_codes
#define XRIF_ERROR_BUSY ( -135 )
/// No handle slot is available in this instance. \ingroup error_codes
#define XRIF_ERROR_HANDLE_LIMIT ( -140 )

/// Opaque ID local to the loaded XRIF library. Obtain it from \ref xrif_new.
/** Copies refer to the same object and do not extend its lifetime. Never persist an ID
 * or pass it to another copy of the library. A successful delete invalidates all copies.
 *
 * \anchor xrif_access_rules
 * \par Access rules for all handle calls
 * Getters, size calculations, live measurements and header writers can share access.
 * All other operations require exclusive access to the handle. On a conflict the call
 * is rejected immediately, without changing the handle or writing to output buffers.
 * Independent handles can run concurrently.
 *
 * Status results and signed getters that report errors return XRIF_ERROR_INVALID_HANDLE
 * for an invalid ID and XRIF_ERROR_BUSY for conflicting access. Other queries return
 * zero, a zero timestamp or NULL as appropriate. These results may also be valid data.
 * A borrowed buffer or codec pointer is protected only during the getter. Coordinate
 * all subsequent use with changes to the object, including reset and deletion. Never
 * change codec settings through a borrowed pointer. Synchronize shared external buffers
 * even when they are attached to different handles.
 * \ingroup xrif_types
 */
typedef uint64_t xrif_t;

/// Reserved invalid ID for initialization and comparison. \ingroup xrif_types
#define XRIF_NULL_HANDLE UINT64_C( 0 )

/// Create a new handle with default settings.
/** \test Private initialization checks cover \ref tests_initialize_handle_noerror "default values"
 * and \ref tests_initialize_handle_nullptr "missing storage".
 *
 * \test Check default predictor selection in \ref mean_defaults.
 * New handles use \ref XRIF_DIFFERENCE_DEFAULT with a limit of \ref XRIF_MEAN_SIZE_DEFAULT frames.
 * No startup call is required. Do not overwrite the only copy of a live ID.
 * \returns XRIF_NOERROR on success, XRIF_ERROR_NULLPTR for a null output pointer,
 * XRIF_ERROR_HANDLE_LIMIT if all slots are in use or XRIF_ERROR_MALLOC on allocation failure.
 * \see xrif_reset, xrif_delete
 * \ingroup xrif_init
 */
xrif_error_t xrif_new( xrif_t *handle_ptr /**< [out] Writable ID storage. Set to XRIF_NULL_HANDLE on failure. */ );

/// Set the basic parameters of an xrif handle
/** Validates geometry independently of codecs. Buffer allocation/attachment can still fail
  * due to method limits, insufficient capacity, or allocation failure. All products must fit
  * both uint64_t and size_t. Failure preserves metadata and storage; success does not resize
  * existing buffers, whose capacities are checked again before processing.
  * The default predictor follows the new sample type and frame count. See \ref XRIF_DIFFERENCE_DEFAULT.
  *
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_BADARG if any method is invalid. Invalid difference/reorder methods fall back to
  * their defaults; an invalid compression method retains its previous configuration.
  * \returns \ref XRIF_ERROR_INVALIDCONFIG if HYBRID lacks BITPACK or RICE has a transform enabled.
  * \returns \ref XRIF_ERROR_NOTIMPL if the compression codec is disabled in this build.
  * \returns \ref XRIF_NOERROR on success.
  * 
  * \todo add direction to \ref xrif_configure
  * 
  * \ingroup xrif_init
  */
xrif_error_t xrif_configure( xrif_t handle,            ///< [in/out] the xrif handle to be configured
                             int    difference_method, ///< [in] the new difference method
                             int    reorder_method,    ///< [in] the new reorder method
                             int    compress_method    ///< [in] the new compress method
);

/// Allocate all memory buffers according to the configuration specified in the handle.
/** You must call xrif_set_size and xrif_configure prior to calling this function.
  * For BITPACK with at least 16 integer frames of 16, 32 or 64 bits, this reserves room for automatic
  * MEAN selection when the codec supports the expanded extent. The individual allocation
  * calls and size queries use the configured method. Configure MEAN before sizing borrowed
  * buffers to reserve room for all three automatic choices.
  * All required bounds are validated before any allocation. A later malloc failure can leave
  * some buffers replaced, but ownership remains valid and the handle can be reset/deleted.
  * \returns \ref XRIF_ERROR_INVALID_SIZE for overflow or an unsupported method extent
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle has not been configured
  * \returns \ref XRIF_ERROR_MALLOC on an error from `malloc`
  * \returns \ref XRIF_NOERROR on success. 
  * 
  * \ingroup xrif_init
  */
xrif_error_t xrif_allocate( xrif_t handle   /**< [in/out] the xrif object to be allocated */);

/// Release owned storage and restore defaults while keeping the same ID.
/** \returns XRIF_NOERROR on success, XRIF_ERROR_INVALID_HANDLE for an invalid ID,
 * XRIF_ERROR_BUSY during another call, or a backend error during cleanup.
 * \ingroup xrif_init
 */
xrif_error_t xrif_reset( xrif_t handle /**< [in/out] Live ID. */ );

/// Invalidate all copies of an ID and synchronously release owned resources.
/** \returns XRIF_NOERROR on success, XRIF_ERROR_INVALID_HANDLE for an invalid ID or
 * XRIF_ERROR_BUSY if another call is active. A busy handle remains live. If backend
 * cleanup reports an error after invalidation, the ID still remains invalid.
 * \ingroup xrif_init
 */
xrif_error_t xrif_delete( xrif_t handle /**< [in] Live ID. Passed by value. */ );

/// Set the difference method.
/** XRIF_DIFFERENCE_MEAN and XRIF_DIFFERENCE_DEFAULT are aliases. Both select
  * MEAN for 16-, 32- or 64-bit integers and PREVIOUS for other sample types.
  * A single image configured with MEAN uses PIXELL.
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_BADARG if `difference_method` is not a valid difference method. Will set method to XRIF_DIFFERENCE_DEFAULT.
  * \returns \ref XRIF_NOERROR on success.
  * 
  * \ingroup xrif_init_fine
  */
xrif_error_t xrif_set_difference_method( xrif_t handle,        ///< [in/out] the xrif handle to be configured
                                         int difference_method ///< [in] the new difference method
                                       );

/// Copy a vector of timestamps into one column of the raw records.
/** Set up and allocate the UINT64 geometry described by \ref XRIF_DIFFERENCE_TIMESPEC first.
 * The caller retains the non-overlapping input. Other columns and counters stay unchanged.
 * \returns \ref XRIF_NOERROR on success. Failure leaves the destination unchanged.
 * \returns \ref XRIF_ERROR_INVALID_HANDLE or \ref XRIF_ERROR_BUSY for an inaccessible ID.
 * \returns \ref XRIF_ERROR_NULLPTR for a null vector or \ref XRIF_ERROR_BADARG for invalid timestamps.
 * \returns \ref XRIF_ERROR_INVALID_SIZE for a bad shape, column or count, or \ref XRIF_ERROR_INVALID_TYPE for other types.
 * \returns \ref XRIF_ERROR_NOT_SETUP or \ref XRIF_ERROR_INSUFFICIENT_SIZE for missing or short storage.
 * \ingroup xrif_init_fine
 */
xrif_error_t xrif_set_timespecs( xrif_t   handle /**< [in/out] Allocated record handle. */,
                                 uint32_t column /**< [in] Zero-based timestamp column, excluding the counter. */,
                                 const struct timespec *values /**< [in] Non-null array of count timestamps. */,
                                 size_t count /**< [in] Number of timestamps, equal to the frame count. */ );

/// Copy one column of decoded records to a vector of timestamps.
/** The caller owns the non-overlapping output. Use after decoding or populating raw records.
 * \returns \ref XRIF_NOERROR on success or the errors of \ref xrif_set_timespecs.
 * A value outside the host time range returns \ref XRIF_ERROR_BADARG. Failure leaves output unchanged.
 * \ingroup access
 */
xrif_error_t xrif_get_timespecs( xrif_t   handle /**< [in] Allocated record handle. */,
                                 uint32_t column /**< [in] Zero-based timestamp column, excluding the counter. */,
                                 struct timespec *values /**< [out] Non-null array of count timestamps. */,
                                 size_t           count /**< [in] Number of timestamps, equal to the frame count. */ );

/// Set the number of frames used to estimate the temporal mean.
/** Zero uses every frame. Otherwise use at most this many evenly spaced frames,
 * taking the center of each equal interval. Shorter stacks use every frame.
 * Average each pixel independently, rounding ties away from zero. The initial
 * limit is \ref XRIF_MEAN_SIZE_DEFAULT. This encoder setting is independent of
 * buffer sizes and is recorded in version 1. Decoders recover the reference from the payload.
 *
 * \returns \ref XRIF_NOERROR on success.
 * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or \ref XRIF_ERROR_BUSY on conflict.
 * \ingroup xrif_init_fine
 */
xrif_error_t xrif_set_mean_size( xrif_t           handle /**< [in/out] Initialized handle. */,
                                 xrif_dimension_t frames /**< [in] Frame limit, or zero for all frames. */ );

/// Get the configured mean frame limit.
/** \returns The requested limit before clamping, or zero for all frames or an invalid or busy handle.
 * \ingroup access
 */
xrif_dimension_t xrif_mean_size( xrif_t handle /**< [in] Initialized handle. */ );

/// Set the reorder method.
/** Sets the reorder_method member of handle.
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_BADARG if `reorder_method` is not a valid reorder method.  Will set method to XRIF_REORDER_DEFAULT.
  * \returns \ref XRIF_NOERROR on success.
  * 
  * \ingroup xrif_init_fine
  */
xrif_error_t xrif_set_reorder_method( xrif_t handle,     ///< [in/out] the xrif handle to be configured
                                      int reorder_method ///< [in] the new reorder method
                                    );

/// Set the compression method and direction, preparing any required native context.
/** Valid methods are NONE, DEFAULT/LZ4, LZ4HC, FASTLZ, ZLIB, ZSTD, XZ, HYBRID and RICE. Valid directions
  * are XRIF_DIRECTION_COMPRESS and XRIF_DIRECTION_DECOMPRESS.
  * Arguments and build availability are checked before changing the handle. Replacement
  * contexts are initialized before releasing existing contexts; initialization failure
  * retains the previous configuration. Image buffers and ownership are retained.
  * Unlike older releases, invalid arguments leave the current configuration unchanged.
  * See \ref xrif_optional_codecs for optional backend behavior.
  *
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_BADARG if method or direction is unrecognized
  * \returns \ref XRIF_ERROR_INVALIDCONFIG if HYBRID lacks BITPACK or RICE has a transform enabled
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
 *  \returns XRIF_NOERROR on success or XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
 *  \ingroup xrif_alloc
 */
xrif_error_t
xrif_set_compress_on_raw( xrif_t        handle /**< [in/out] Initialized handle. */,
                          unsigned char enabled /**< [in] Nonzero for raw storage, zero for separate storage. */ );

/// Get the compressed payload storage selection.
/** \returns Nonzero for raw storage, zero for separate storage or an invalid or busy ID.
 *  \ingroup xrif_alloc
 */
unsigned char xrif_compress_on_raw( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the minimum size of the raw buffer.
/** Result is based on current configuration of the handle.
  * 
  * MEAN needs one additional raw frame for a multi-frame cube, even with separate compressed storage.
  * If xrif_compress_on_raw() returns 1, this returns the larger of that working extent and the compression bound.
  * An invalid bound returns zero rather than falling back to raw bytes.
  * 
  * \returns the minimum size of the raw buffer for a valid configuration.
  * \returns 0 for invalid metadata/configuration, overflow, or an unsupported method size.
  * 
  * \ingroup xrif_alloc
  */
size_t xrif_min_raw_size(xrif_t handle /**< [in] the xrif handle */ );

/// Calculate the minimum size of the reordered buffer.
/** Result is based on current configuration of the handle. RICE reserves the complete
  * compressed bound for scratch space, including the chunk directory.
  * Multi-frame MEAN includes the reference before any reorder padding.
  * 
  * \returns the minimum size of the reordered buffer for a valid configuration.
  * \returns 0 for invalid metadata/configuration, overflow, or an unsupported method size.
  * 
  * \ingroup xrif_alloc
  */
size_t xrif_min_reordered_size(xrif_t handle /**< [in] the xrif handle */ );

/// Calculate the minimum size of the compressed buffer.
/** Result is based on current configuration of the handle.
  * 
  * Most codecs use the reordered extent. For RICE with N samples, the bound is
  * 2*N + ceil(N/64) + 6*ceil(N/65536) bytes, including all chunk lengths.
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
  * A new caller-owned pointer is not freed by xrif_reset. Passing the existing
  * buffer pointer retains its current ownership; it must still describe the actual allocation.
  *
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * See \ref xrif_access_rules for invalid or busy IDs.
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
  * See \ref xrif_access_rules for invalid or busy IDs.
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
  * See \ref xrif_access_rules for invalid or busy IDs.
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
  * A new caller-owned pointer is not freed by xrif_reset. Passing the existing
  * buffer pointer retains its current ownership; it must still describe the actual allocation.
  *
  * \returns 0 on success
  * \returns < 0 on error, with the appropriate XRIF_ERROR_* code.
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * See \ref xrif_access_rules for invalid or busy IDs.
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
  * See \ref xrif_access_rules for invalid or busy IDs.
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
  * See \ref xrif_access_rules for invalid or busy IDs.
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
  * A new caller-owned pointer is not freed by xrif_reset. Passing the existing
  * buffer pointer retains its current ownership; it must still describe the actual allocation.
  *
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * See \ref xrif_access_rules for invalid or busy IDs.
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
  * See \ref xrif_access_rules for invalid or busy IDs.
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
  * See \ref xrif_access_rules for invalid or busy IDs.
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
/** This simply returns the current value of width.
  *
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the width unless an error occurs, in which case 0 (which could be a valid value)
  * 
  * \ingroup access
  */
xrif_dimension_t xrif_width( xrif_t handle /**< [in] the xrif handle */);

/// Get the current height of the configured handle.
/** This simply returns the current value of height.
  *
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the height unless an error occurs, in which case 0 (which could be a valid value)
  * 
  * \ingroup access
  */
xrif_dimension_t xrif_height( xrif_t handle /**< [in] the xrif handle*/);

/// Get the current depth of the configured handle.
/** This simply returns the current value of depth.
  *
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the depth unless an error occurs, in which case 0 (which could be a valid value)
  * 
  * \ingroup access
  */
xrif_dimension_t xrif_depth( xrif_t handle /**< [in] the xrif handle*/);

/// Get the current number of frames of the configured handle.
/** This simply returns the current value of frames.
  *
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the number of frames unless an error occurs, in which case 0 (which could be a valid value)
  * 
  * \ingroup access
  */
xrif_dimension_t xrif_frames( xrif_t handle /**< [in] the xrif handle*/);
   
/// Get the current type code of the configured handle.
/** This simply returns the current value of type code.
  *
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the type code unless an error occurs, in which case 0 (which could be a valid value)
  * 
  * \ingroup access
  */
xrif_int_t xrif_type_code( xrif_t handle /**< [in] the xrif handle*/);

/// Get the current data size of the configured handle.
/** This simply returns the current value of data size.
  *
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the data size unless an error occurs, in which case 0 (which could be a valid value)
  * 
  * \ingroup access
  */
size_t xrif_data_size( xrif_t handle /**< [in] the xrif handle*/);

/// Get the current raw size of the configured handle.
/** This simply returns the current value of raw size.
  *
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the raw size unless an error occurs, in which case 0 (which could be a valid value)
  * 
  * \ingroup access
  */
size_t xrif_raw_size( xrif_t handle /**< [in] the xrif handle*/);

/// Supply the compressed payload length for decoding without an XRIF header.
/** This sets metadata only, just as reading a header does. Before decoding, the caller must have
 *  loaded the complete payload into the selected buffer. See \ref xrif_decoder_buffers for validation.
 *  \returns XRIF_NOERROR on success or XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
 *  \ingroup access
 */
xrif_error_t xrif_set_compressed_size( xrif_t handle /**< [in/out] Initialized handle. */,
                                       size_t bytes /**< [in] Payload length in bytes, or zero to clear it. */ );

/// Get the current compressed size of the configured handle.
/** This simply returns the current value of compressed size.
  *
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the compressed size unless an error occurs, in which case 0 (which could be a valid value)
  * 
  * \ingroup access
  */
size_t xrif_compressed_size( xrif_t handle /**< [in] the xrif handle*/);

/// Get the difference method of the configured handle.
/** Returns the effective method for the current sample type and frame count.
  * A single image configured with MEAN reports PIXELL.
  *
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the difference method unless an error occurs, in which case XRIF_ERROR_INVALID_HANDLE or XRIF_ERROR_BUSY
  * 
  * \ingroup access
  */
xrif_int_t xrif_difference_method( xrif_t handle /**< [in] the xrif handle*/);

/// Check whether AUTO selected the current difference method.
/** A successful fixed encode, reset or explicit method selection clears the flag.
 * Reading a header restores it. Use \ref xrif_difference_method for the actual predictor.
 * \returns 1 for AUTO, 0 for fixed selection or older files without the flag.
 * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or \ref XRIF_ERROR_BUSY on conflict.
 * \ingroup access
 */
int xrif_auto_selected( xrif_t handle /**< [in] Live handle ID. */ );

/// Get the reorder method of the configured handle.
/** This simply returns the current value of reorder method.
  *
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the reorder method unless an error occurs, in which case XRIF_ERROR_INVALID_HANDLE or XRIF_ERROR_BUSY.
  * 
  * \ingroup access
  */
xrif_int_t xrif_reorder_method( xrif_t handle /**< [in] the xrif handle*/);

/// Get the compress method of the configured handle.
/** This simply returns the current value of compress method.
  *
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the compress method unless an error occurs, in which case XRIF_ERROR_INVALID_HANDLE or XRIF_ERROR_BUSY.
  * 
  * \ingroup access
  */
xrif_int_t  xrif_compress_method( xrif_t handle /**< [in] the xrif handle*/);

/// Get the configured compression direction.
/** \returns XRIF_DIRECTION_COMPRESS or XRIF_DIRECTION_DECOMPRESS, or XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
 *  \ingroup access
 */
xrif_int_t xrif_compress_direction( xrif_t handle /**< [in] Handle ID. */ );

//==========================================================
//             OpenMP
//==========================================================

/// Enable or disable parallel processing where OpenMP is available.
/** The flag is stored even in builds without OpenMP.
 *  \returns XRIF_NOERROR on success or XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
 *  \ingroup access
 */
xrif_error_t xrif_set_omp_parallel( xrif_t     handle /**< [in/out] Initialized handle. */,
                                    xrif_int_t enabled /**< [in] Positive to store 1, otherwise 0. */ );

/// Get the value of the OpenMP parallel flag
/** This returns the current OpenMP parallel flag.  OpenMP multithreading is not used if < 1, used if > 0.
  *
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the value of the OpenMP parallel flag.
  * \returns XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
  * 
  * \ingroup access
  */
int xrif_omp_parallel( xrif_t handle /**< [in] the xrif handle*/);

/// Store the requested OpenMP thread count on the handle.
/** Current loops leave team size to the OpenMP runtime. This setter does not change runtime settings.
 *  \returns XRIF_NOERROR on success, XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict or XRIF_ERROR_BADARG
 *           for a nonpositive count. Failure leaves the count unchanged.
 *  \ingroup access
 */
xrif_error_t xrif_set_omp_numthreads( xrif_t     handle /**< [in/out] Initialized handle. */,
                                      xrif_int_t count /**< [in] Positive thread count. */ );

/// Get the stored OpenMP thread count.
/** The actual team size is determined by the OpenMP runtime.
  *
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the number of OpenMP threads.
  * \returns XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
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
  * XRIF_ERROR_INVALID_HANDLE, XRIF_ERROR_BUSY,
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
  * Returns XRIF_NOERROR, XRIF_ERROR_NULLPTR, XRIF_ERROR_INVALID_HANDLE, XRIF_ERROR_BUSY,
  * XRIF_ERROR_INSUFFICIENT_SIZE for truncated input,
  * XRIF_ERROR_BADHEADER for invalid magic/declared length, XRIF_ERROR_WRONGVERSION for a newer
  * version, or XRIF_ERROR_INVALID_SIZE / XRIF_ERROR_INVALID_TYPE for invalid stream geometry.
  * The reader restores the MEAN limit, AUTO selection flag and adaptive zlib preference.
  * Headers without these fields use 100 frames, fixed selection and ordinary zlib.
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
 * Buffer capacities are byte counts. The caller must provide live, suitably
 * aligned storage covering each declared capacity; XRIF cannot determine the allocation's
 * actual size from its pointer. Successful \ref xrif_set_size changes metadata without
 * resizing existing buffers, so transforms validate the current geometry and capacities.
 *
 * Let R be width * height * depth * frames * element_size, and F be the byte size of one
 * frame (width * height * depth * element_size). Products and padding must fit both
 * uint64_t and size_t. Cached xrif_raw_size() and xrif_data_size() must agree with this geometry.
 *
 * For multi-frame MEAN or MEAN_PAETH, use R + F in place of R and frames + 1
 * in place of frames in this table. The extra frame stores the mean with PIXELL differences.
 * MEAN enlarges the BITPACK extent if necessary to fit all complete words in the 16 planes.
 * Public dimensions, raw size and performance ratios always count just the original samples.
 * A single frame uses PIXELL or PAETH without extra storage. \ref xrif_difference_method and the
 * header report the spatial predictor for that shape. Resizing preserves the configured MEAN method.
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
 * For 32- and 64-bit integers replace the last two rows with R plus one element
 * for RENIBBLE or R plus seven elements for BITPACK. This allows a final partial group
 * after a verbatim prefix. Unused bits and tail bytes are zero.
 *
 * For 16-bit samples BITPACK reordering and unreordering require one complete 16-bit word per group of up to
 * 16 pixels in each of 16 bit planes. Exclude the verbatim first frame for FIRST and
 * PREVIOUS0. For some small frames the padded extent above cannot separate the planes.
 * In that case either transform returns XRIF_ERROR_INVALID_SIZE before writing output.
 * The plane stride depends on the padded image extent above. Extra buffer capacity is
 * outside the bitpack layout and does not change the bytes supplied to the codec.
 *
 * With valid geometry and a supported type, a missing required buffer returns
 * XRIF_ERROR_NOT_SETUP; a non-null buffer with too few declared bytes returns
 * XRIF_ERROR_INSUFFICIENT_SIZE. See \ref xrif_access_rules for handle errors. Unset geometry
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
 *
 * RICE skips both transforms. Full encode/decode with compression on raw uses the reordered
 * buffer as scratch. With separate payload storage these operations read or write raw pixels
 * directly and can run without a reordered buffer. If supplied, the reordered buffer can
 * serve as parallel encode scratch. Direct \ref xrif_compress and \ref xrif_decompress always
 * use the reordered buffer for uncompressed data. Only the raw pixel extent is meaningful.
 * All supplied buffers must be disjoint. RICE needs no direction change.
 */

/// Encode data using the xrif format
/** Applies the configured difference, reorder and compression methods.
  * See \ref xrif_transform_buffers for byte capacities and partial progress on errors.
  * If any of these returns an error, that error is returned.
  *
  * For multi-frame INT16 and UINT16 data with PREVIOUS differencing and compression
  * on raw, BYTEPACK and BYTEPACK_RENIBBLE pack differences directly into the reordered
  * buffer. On little-endian hosts BITPACK combines both multi-frame PREVIOUS and
  * single- or multi-frame PIXELL with reordering for 16-bit integers, selecting AVX2 at runtime
  * when available on supported x86-64 builds. NONE uses the same packing kernel with zero prediction.
  * The raw input remains unchanged until compression.
  * Separate compressed storage retains the staged path and its differenced raw pixels.
  * Standalone \ref xrif_difference and \ref xrif_reorder still perform separate operations.
  * \test Compare the combined and staged paths in \ref combined_previous_packing,
  *       \ref combined_pixell_packing and \ref plain_bitpack.
  *
  * If all methods are NONE, compression-on-raw uses the raw buffer directly; separate-buffer
  * mode copies raw bytes to the compressed buffer. Neither shortcut requires reordered storage.
  * 
  * RICE requires both transforms set to NONE and accounts for all work as compression.
  * When \ref xrif_calc_performance is enabled, success updates the saved encode times and rates.
  * Combined packing records the same start timestamp for difference and reorder.
  * Difference time and rate are zero. Reorder time and rate cover both transforms.
  * Errors and disabled updates preserve saved measurements. Stage timestamps can still change.
  * 
  * \returns \ref XRIF_NOERROR on success.
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID.
  * \returns \ref XRIF_ERROR_BUSY if another operation holds conflicting access.
  * \returns \ref XRIF_ERROR_NOT_SETUP for missing dimensions or required buffers.
  * \returns \ref XRIF_ERROR_INVALID_SIZE for inconsistent geometry, overlapping bit planes or a codec size limit.
  * \returns \ref XRIF_ERROR_INVALID_TYPE for an unsupported sample type.
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if a required buffer has too few bytes.
  * \returns \ref XRIF_ERROR_NOTIMPL for an unavailable transform or codec.
  * \returns \ref XRIF_ERROR_INVALIDCONFIG for an invalid codec configuration or compression direction.
  * \returns \ref XRIF_ERROR_MALLOC if Rice chunk offsets cannot be allocated.
  * \returns \ref XRIF_ERROR_FAILURE when the compressor fails to produce a payload.
  * \returns \ref XRIF_ERROR_LIBERR if the zlib stream operation fails.
  *
  * \see xrif_decode
  * 
  * \ingroup xrif_encode_decode
  */
xrif_error_t xrif_encode( xrif_t handle /**< [in/out] the xrif handle */);

/// Select a predictor and encode a signed or unsigned 16-, 32- or 64-bit image series.
/** Compare PREVIOUS and PIXELL by counting varying residual bit planes on sampled pixels.
 * BITPACK also considers MEAN for at least 16 frames if the supplied buffers have room
 * for the reference (see \ref xrif_allocate). In that case sample eight times across
 * the series and charge MEAN for one spatial frame. Selection estimates the reference
 * from at most 100 frames. Encoding uses the configured \ref xrif_mean_size limit.
 * For 16-bit data without MEAN sample up to four frames after the first. Wider integers
 * sample up to eight evenly spaced frames after the first. MEAN must win strictly, and
 * PREVIOUS wins ties with PIXELL. A single frame uses PIXELL. This heuristic does not
 * guarantee the smallest payload. Reordering and compression remain configured.
 * RICE returns \ref XRIF_ERROR_INVALIDCONFIG because it requires both transforms disabled.
 *
 * Each call selects anew. On success \ref xrif_difference_method reports the selected method
 * for \ref xrif_decode, header writing and subsequent fixed \ref xrif_encode calls.
 * Selection time is included in the first transform. On failure the previous method is restored.
 * Buffer ownership, capacity requirements and partial progress follow \ref xrif_transform_buffers.
 *
 * \returns \ref XRIF_NOERROR on success.
 * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID.
 * \returns \ref XRIF_ERROR_BUSY if another operation holds conflicting access.
 * \returns \ref XRIF_ERROR_NOT_SETUP for missing dimensions or required buffers.
 * \returns \ref XRIF_ERROR_INVALID_SIZE for inconsistent geometry, overlapping bit planes or a codec size limit.
 * \returns \ref XRIF_ERROR_INVALID_TYPE for samples other than 16-, 32- or 64-bit integers.
 * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if a required buffer has too few bytes.
 * \returns \ref XRIF_ERROR_NOTIMPL for an unavailable transform or codec.
 * \returns \ref XRIF_ERROR_INVALIDCONFIG for an invalid codec configuration or compression direction.
 * \returns \ref XRIF_ERROR_FAILURE when the compressor fails to produce a payload.
 * \returns \ref XRIF_ERROR_LIBERR if the zlib stream operation fails.
 *
 * \test Verify selection and header round trips in \ref automatic_predictor.
 *
 * \ingroup xrif_encode_decode
 */
xrif_error_t xrif_encode_auto( xrif_t handle /**< [in/out] Configured handle containing the original pixels. */ );

/// Decode data from the xrif format
/** Applies decompression, unreordering and undifferencing.
  * On little-endian hosts BITPACK reconstructs INT16 and UINT16 pixels directly while unpacking
  * with NONE, PIXELL or multi-frame PREVIOUS, in either compressed storage mode.
  * Standalone \ref xrif_unreorder and \ref xrif_undifference remain separate operations.
  * \test Check reconstruction in \ref combined_previous_packing, \ref combined_pixell_packing and \ref plain_bitpack.
  * See \ref xrif_decoder_buffers for payload availability, source selection, and codec setup,
  * and \ref xrif_transform_buffers for transform capacities and partial progress on errors.
  * Raw output storage must be present and hold xrif_raw_size() bytes in either source mode.
  * When all three methods are NONE, decoding requires xrif_compressed_size() == xrif_raw_size()
  * and copies separate compressed storage to raw storage, without using a reordered buffer.
  * If any of these returns an error, that error is returned.
  * 
  * RICE accounts for all work as decompression. See \ref xrif_transform_buffers for scratch storage.
  * When \ref xrif_calc_performance is enabled, success updates the saved decode times and rates.
  * Combined reconstruction records the same timestamp for undifference start and finish.
  * Undifference time and rate are zero. Unreorder time and rate cover both transforms.
  * Errors and disabled updates preserve saved measurements. Stage timestamps can still change.
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_NOTIMPL if any of difference method, reorder method, or compress method as set in the handle are not valid
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if a required raw, reordered, or compressed buffer has insufficient byte capacity
  * \returns \ref XRIF_NOERROR on success
  *
  * \returns \ref XRIF_ERROR_INVALIDCONFIG or \ref XRIF_ERROR_INVALID_TYPE for incompatible Rice settings.
  * \returns \ref XRIF_ERROR_INVALID_SIZE for an invalid Rice directory or \ref XRIF_ERROR_LIBERR for a bad stream.
  * \returns \ref XRIF_ERROR_MALLOC if Rice chunk offsets cannot be allocated.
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
  * difference method.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_NOTIMPL if difference method as set in the handle is not valid
  * \returns other error codes from the differencing functions
  * \returns \ref XRIF_NOERROR on success
  * 
  * \ingroup xrif_diff
  */
xrif_error_t xrif_difference( xrif_t handle /**< [in/out] the xrif handle */ );

/// Undifference the image(s)
/** This function calls the method specific undifference function for the method specified by
  * difference method.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_NOTIMPL if difference method as set in the handle is not valid
  * \returns other error codes from the differencing functions
  * \returns \ref XRIF_NOERROR on success
  * 
  * \ingroup xrif_diff
  */
xrif_error_t xrif_undifference( xrif_t handle /**< [in/out] the xrif handle */ );

/// Difference the images using the previous image as a reference, but not differencing the first image.
/** This function calls the type specific difference function for the type specified by
  * type code.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if xrif_raw_buffer_size() is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if differencing is not implemented for the type specified in type code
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
  * type code.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if xrif_raw_buffer_size() is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if differencing is not implemented for the type specified in type code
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

/// Perform mean differencing for signed or unsigned 16-, 32- or 64-bit integers.
/** Requires \ref XRIF_DIFFERENCE_MEAN or \ref XRIF_DIFFERENCE_MEAN_PAETH. Replace the original frames in place with
 * residuals modulo the sample range and append the spatially differenced mean. A single frame
 * uses the selected spatial method directly. See \ref xrif_transform_buffers for working capacity.
 *
 * \returns \ref XRIF_NOERROR on success.
 * \returns \ref XRIF_ERROR_INVALID_HANDLE or \ref XRIF_ERROR_BUSY for an inaccessible handle.
 * \returns \ref XRIF_ERROR_INVALIDCONFIG if MEAN is not configured.
 * \returns \ref XRIF_ERROR_NOT_SETUP for missing geometry or raw storage.
 * \returns \ref XRIF_ERROR_INVALID_TYPE for an unsupported multi-frame type.
 * \returns \ref XRIF_ERROR_INVALID_SIZE for inconsistent or overflowing geometry.
 * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE for undersized raw storage.
 * \test Verify sampled references and reconstruction in \ref mean_reference.
 * \ingroup xrif_diff
 */
xrif_error_t xrif_difference_mean( xrif_t handle /**< [in/out] Configured handle with original pixels. */ );

/// Difference the images using the first image as a reference.
/** This function calls the type specific difference function for the type specified by
  * type code.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if xrif_raw_buffer_size() is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if differencing is not implemented for the type specified in type code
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
  * OpenMP distributes independent planes across frames and depth when xrif_omp_parallel() is enabled;
  * a single plane remains serial. Serial and parallel modes use the same differenced representation.
  * This function calls the type specific difference function for the type specified by
  * type code.
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if xrif_raw_buffer_size() is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if differencing is not implemented for the type specified in type code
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
  * type code.
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if xrif_raw_buffer_size() is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if differencing is not implemented for the type specified in type code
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
  * type code.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if xrif_raw_buffer_size() is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if differencing is not implemented for the type specified in type code
  * \returns \ref XRIF_NOERROR on success
  * 
  * \ingroup xrif_diff_bayer
  */
xrif_error_t xrif_difference_bayer( xrif_t handle /**< [in/out] the xrif handle */ );

/// Undifference the images using the previous image as a reference, when the first image is not differenced.[deprecated]
/** This function calls the type specific undifference function for the type specified by
  * type code.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if xrif_raw_buffer_size() is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if undifferencing is not implemented for the type specified in type code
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
  * type code.
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if xrif_raw_buffer_size() is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if undifferencing is not implemented for the type specified in type code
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

/// Undo mean differencing for signed or unsigned 16-, 32- or 64-bit integers.
/** Restore the appended reference before adding it to every residual in place.
 * A single frame uses the inverse spatial predictor. The encoder's sample limit is unnecessary.
 * \see xrif_difference_mean for buffer requirements.
 * \returns \ref XRIF_NOERROR on success or the same errors as \ref xrif_difference_mean.
 * \ingroup xrif_diff
 */
xrif_error_t xrif_undifference_mean( xrif_t handle /**< [in/out] Configured handle with differenced pixels. */ );

/// Undifference the images using the first image as a reference.
/** This function calls the type specific undifference function for the type specified by
  * type code.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if xrif_raw_buffer_size() is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if undifferencing is not implemented for the type specified in type code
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
  * type code.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * Each width-by-height plane has its own reference pixel and ordered scan, including across rows.
  * OpenMP distributes independent planes across frames and depth when xrif_omp_parallel() is enabled;
  * a single plane remains serial. Serial and parallel modes use the same differenced representation.
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if xrif_raw_buffer_size() is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if undifferencing is not implemented for the type specified in type code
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
  * type code.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * 
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns \ref XRIF_ERROR_NOT_SETUP if the handle is not configured
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if xrif_raw_buffer_size() is smaller than the required raw byte count
  * \returns \ref XRIF_ERROR_NOTIMPL if undifferencing is not implemented for the type specified in type code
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
/** Also zeroes any excess in reordered buffer.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  *
  * \returns \ref XRIF_NOERROR on success
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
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
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if either required buffer has insufficient byte capacity, including method padding
  * 
  * \ingroup xrif_reorder_bytepack
  */
xrif_error_t xrif_reorder_bytepack( xrif_t handle /**< [in/out] the xrif handle */ );

/// Perform bytepack_renibble reordering
/** Each pair of 16-bit pixels shares two packed bytes. OpenMP workers process whole pairs.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * \test Verify packed bytes and inversion with \ref packed_parallel_references "serial and parallel layouts".
  *
  * \returns \ref XRIF_NOERROR on success
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if either required buffer has insufficient byte capacity, including method padding
  * 
  * \ingroup xrif_reorder_bytepack_renibble
  */
xrif_error_t xrif_reorder_bytepack_renibble( xrif_t handle /**< [in/out] the xrif handle */ );

/// Perform bitpack reordering
/** \ingroup xrif_reorder_bitpack
  * Each OpenMP worker owns whole groups of up to 16 pixels across all bit planes.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  * \returns \ref XRIF_NOERROR on success or a handle, type or buffer error on failure.
  * \returns \ref XRIF_ERROR_INVALID_SIZE if the bit planes would overlap.
  * \test Verify packed bytes and inversion with \ref packed_parallel_references "serial and parallel layouts".
  */
xrif_error_t xrif_reorder_bitpack( xrif_t handle /**< [in/out] the xrif handle */ );

/// Perform no un-re-ordering, simply copy reordered to raw.
/** Also zeroes any excess in raw buffer.
  * See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
  *
  * \returns \ref XRIF_NOERROR on success
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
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
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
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
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if either required buffer has insufficient byte capacity, including method padding
  * 
  * \ingroup xrif_reorder_bytepack_renibble
  */
xrif_error_t xrif_unreorder_bytepack_renibble( xrif_t handle /**< [in/out] the xrif handle */);

/// Perform bitpack unreordering for signed and unsigned 16-, 32- and 64-bit integers.
/** See \ref xrif_transform_buffers for byte capacities and preflight failure guarantees.
 *
 * \returns \ref XRIF_NOERROR on success or a handle, type or buffer error on failure.
 * \returns \ref XRIF_ERROR_INVALID_SIZE if the bit planes would overlap.
 * \test Verify inversion with \ref packed_parallel_references.
 *
 * \ingroup xrif_reorder_bitpack
 */
xrif_error_t xrif_unreorder_bitpack( xrif_t handle /**< [in/out] the xrif handle */);

//==========================================================
//             Compression
//==========================================================

/** \page xrif_optional_codecs Optional external codecs
  * LZ4, LZ4HC, FastLZ and RICE are bundled and always available. zlib, Zstandard and XZ are
  * independently optional. The installed xrif_config.h defines XRIF_HAVE_ZLIB,
  * XRIF_HAVE_ZSTD and XRIF_HAVE_XZ as 0 or 1 for the library build. Use its matching header/library pair.
  * CMake's XRIF_ENABLE_ZLIB, XRIF_ENABLE_ZSTD and XRIF_ENABLE_XZ settings accept AUTO (enable when found),
  * ON (require headers and library), or OFF. AUTO is the default.
  * \ref XRIF_COMPRESS_HYBRID requires zlib, Zstandard and 16-bit integer BITPACK.
  * Its bound is zero for incompatible layouts or unavailable libraries.
  *
  * Disabled backends retain their method identifiers and exported functions.
  * Native pointer types are opaque and no external headers are needed. For valid,
  * available handles, setup, option setters and direct payload operations return
  * XRIF_ERROR_NOTIMPL. Bounds return zero, context getters return NULL, and
  * shutdown succeeds. Metadata getters still report stored options.
  * See \ref xrif_access_rules for invalid and busy IDs.
  * Selecting an unavailable codec rejects the request without changing the configuration.
  *
  * Header serialization/parsing can still describe disabled codecs; it does not imply
  * that this build can process their payloads. Keep the loaded method identifier and
  * report the unsupported codec instead of substituting another compression format.
  * Static/shared CMake targets propagate enabled codec and OpenMP dependencies.
  */

/// Dispatch compression based on method
/** Calls the relevant compression function based on the value of compress method.
  *
  * \returns XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns XRIF_ERROR_NOTIMPL if an unknown compression method is configured in handle
  * \returns error codes from the specific compression methods.
  * \returns XRIF_NOERROR on success
  * 
  * \ingroup xrif_compress
  */
xrif_error_t xrif_compress( xrif_t handle /**< [in/out] the xrif handle */);

/** \page xrif_decoder_buffers Decoder buffers and payload availability
  *
  * \ref xrif_decompress and the six direct decompression functions read xrif_compressed_size()
  * bytes from the selected source and write the expected reordered extent to xrif_reordered_buffer():
  *
  * | xrif_compress_on_raw() | Source pointer | Accessible capacity in bytes |
  * | --- | --- | --- |
  * | true | xrif_raw_buffer() | xrif_raw_buffer_size() |
  * | false | xrif_compressed_buffer() | xrif_compressed_buffer_size() |
  *
  * Capacities must truthfully describe accessible allocations. Independently, callers must
  * verify that the complete declared payload has actually been read into that storage.
  * Header parsing only loads metadata; sufficient capacity does not detect a short file/socket
  * read. Decoders cannot discover the actual allocation size or the number of bytes received.
  *
  * RICE requires the full scratch capacity but writes only raw pixels to the reordered buffer.
  * A malformed chunk directory returns XRIF_ERROR_INVALID_SIZE, a malformed stream returns
  * XRIF_ERROR_LIBERR and offset allocation failure returns XRIF_ERROR_MALLOC.
  * The destination must hold \ref xrif_min_reordered_size bytes, including method padding,
  * even when xrif_raw_size() is smaller. Decoding uses the expected extent, not the entire declared
  * destination capacity. Source and reordered destination regions must not overlap.
  * Direct separate-buffer decompression does not use raw storage; \ref xrif_decode
  * additionally needs xrif_raw_size() bytes of raw output storage and validates that storage first.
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
  * For zlib, Zstandard and HYBRID, call \ref xrif_set_compress_direction with XRIF_DIRECTION_DECOMPRESS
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
/** Calls the relevant decompression function based on the value of compress method.
  * See \ref xrif_decoder_buffers for source selection, required capacities, errors, and codec setup.
  *
  * \returns XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * \returns XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * \returns XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the LZ4 acceleration unless an error occurs, in which case XRIF_ERROR_INVALID_HANDLE or XRIF_ERROR_BUSY.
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
  * \returns XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * \returns XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the LZ4 HC compression level unless an error occurs, in which case XRIF_ERROR_INVALID_HANDLE or XRIF_ERROR_BUSY.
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
  * \returns XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * \returns XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the FastLZ compression level unless an error occurs, in which case XRIF_ERROR_INVALID_HANDLE or XRIF_ERROR_BUSY.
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
  * \returns XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
  * \returns XRIF_ERROR_INSUFFICIENT_SIZE if the destination buffer is not large enough
  * \returns XRIF_ERROR_FAILURE if fastlz_compress_level returns 0
  * \returns XRIF_NOERROR on 
  * 
  * \ingroup compress_fastlz
  */
xrif_error_t xrif_compress_fastlz( xrif_t handle /**< [in/out] the xrif handle */);

/// Decompress using FastLZ
/**
  * Reads xrif_compressed_size() bytes from the raw buffer when xrif_compress_on_raw() is true,
  * or from the separate compressed buffer otherwise, into the reordered buffer.
  * Declared capacities must describe accessible storage; callers must also verify
  * that the complete payload was read before decoding. Capacity/length preflight
  * errors leave buffer contents unchanged. Malformed input can leave partial
  * reordered output; buffer ownership is retained on every error.
  * See \ref xrif_decoder_buffers for padding and shared decoder requirements.
  * Input length and expected reordered output extent must each be at most INT_MAX.
  *
  * \returns XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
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
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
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
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the zstd context structure pointer;
  * \returns NULL if the ID is invalid, busy or has no active context
  * 
  * \ingroup compress_zstd
  */
ZSTD_CCtx * xrif_zstd_cctx( xrif_t handle /**< [in] the xrif handle*/);

/// Get the zstd decompression context structure of the configured handle.
/** This returns the current pointer to the zstd decompression context structure.
  *
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the zstd context structure pointer;
  * \returns NULL if the ID is invalid, busy or has no active context
  * 
  * \ingroup compress_zstd
  */
ZSTD_DCtx * xrif_zstd_dctx( xrif_t handle /**< [in] the xrif handle*/);

/// Get the zstd compression level of the configured handle.
/** This returns the current zstd compression level.
  *
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the zstd compression level unless an error occurs.
  * \returns XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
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
  * \returns XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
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
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
  * \returns \ref XRIF_ERROR_INVALIDCONFIG if an invalid direction is specified in handle.
  * \returns \ref XRIF_ERROR_LIBERR + code on an error from `zlib`, where code is the `zlib` error code.
  * \returns \ref XRIF_NOERROR on success.
  * 
  * \todo move to private
  * 
  * \ingroup compress_zlib
  */
xrif_error_t xrif_shutdown_zlib(xrif_t handle );

/// Enable or disable adaptive block compression for zlib.
/** Disabled by default. At nonzero levels with Z_RLE, reordered inputs of at least 256 KiB
 * are sampled in blocks to choose between stored and run-length encoded DEFLATE data.
 * Parallel compression follows \ref xrif_set_omp_parallel. Other settings and smaller
 * inputs use ordinary zlib. The preference persists across direction changes. Version 1
 * headers restore the preference. Legacy headers and \ref xrif_reset clear it.
 *
 * \returns \ref XRIF_NOERROR on success.
 * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID.
 * \returns \ref XRIF_ERROR_BUSY on conflicting access.
 * \returns \ref XRIF_ERROR_NOTIMPL when zlib is disabled, without changing the handle.
 *
 * \test Verify interoperability in \ref adaptive_zlib_stream.
 *
 * \ingroup compress_zlib
 */
xrif_error_t xrif_set_zlib_adaptive( xrif_t     handle /**< [in/out] Initialized handle. */,
                                     xrif_int_t enabled /**< [in] Positive to enable, otherwise disable. */ );

/// Get the adaptive zlib encoding preference.
/** This reports the configured preference even if the next encode uses ordinary zlib.
 *
 * \returns 1 when enabled or 0 when disabled.
 * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID.
 * \returns \ref XRIF_ERROR_BUSY on conflicting access.
 *
 * \ingroup compress_zlib
 */
int xrif_zlib_adaptive( xrif_t handle /**< [in] Initialized handle. */ );

/// Set the zlib compression level for subsequent encodes.
/** Valid levels are 0 (stored), 1 (fastest) through 9 (highest compression); the default
  * is XRIF_ZLIB_LEVEL_DEFAULT. An active compressor is replaced with a fresh context,
  * so successful changes apply on the next encode even after earlier streams completed.
  * Initialization failure preserves the previous context and options. A decompressor
  * is retained; the new options apply when compression is selected again.
  * XRIF processes whole streams per call. Reconfigure between calls; external pending
  * native-stream work is not preserved by replacing a compressor.
  *
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the zlib stream structure pointer
  * \returns NULL if the ID is invalid, busy or has no active context
  * 
  * \ingroup compress_zlib
  */
z_stream * xrif_zlib_stream( xrif_t handle /**< [in] the xrif handle*/);

/// Get the zlib compression level of the configured handle.
/** This returns the current zlib compression level.
  *
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the zlib compression level unless an error occurs.
  * \returns XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
  * 
  * \ingroup compress_zlib
  */
xrif_int_t xrif_zlib_level( xrif_t handle /**< [in] the xrif handle*/);

/// Get the zlib compression strategy of the configured handle.
/** This returns the current zlib compression strategy.
  *
  * See \ref xrif_access_rules for invalid or busy IDs.
  * 
  * \returns the zlib compression level unless an error occurs.
  * \returns XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
  * 
  * \ingroup compress_zlib
  */
xrif_int_t xrif_zlib_strategy( xrif_t handle /**< [in] the xrif handle*/);

/// Calculate the minimum size of the compressed buffer for zlib compression
/**
  * Uses the cached deflateBound for the reordered byte count. Without a matching
  * configuration, the query may allocate a temporary compressor. The handle is unchanged.
  * 
  * \returns the minimum size on success
  * \returns 0 otherwise
  * 
  * \ingroup compress_zlib
  */
size_t xrif_min_compressed_size_zlib(xrif_t handle /**< [in] the xrif handle */);

/// Compress reordered data with zlib.
/** Requires a live compression stream and disjoint source and destination buffers.
 * Read \ref xrif_min_reordered_size bytes and write at most \ref xrif_min_compressed_size_zlib
 * bytes to the configured output. Success sets \ref xrif_compressed_size. Adaptive encoding
 * produces one ordinary zlib stream and retries with the standard encoder if its workspace
 * or the output bound is insufficient. Validation errors preserve the old size. A stream
 * error sets the size to zero and may leave partial output. Buffer ownership is unchanged.
 *
 * \returns \ref XRIF_NOERROR on success.
 * \returns \ref XRIF_ERROR_INVALID_HANDLE for an invalid ID.
 * \returns \ref XRIF_ERROR_BUSY on conflicting access.
 * \returns \ref XRIF_ERROR_NOTIMPL when zlib is unavailable.
 * \returns \ref XRIF_ERROR_INVALIDCONFIG for a missing or incorrectly directed stream.
 * \returns \ref XRIF_ERROR_INVALID_SIZE for an invalid extent or bound.
 * \returns \ref XRIF_ERROR_NOT_SETUP for missing buffers.
 * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE for insufficient input or output capacity.
 * \returns \ref XRIF_ERROR_LIBERR if the zlib operation fails.
 *
 * \ingroup compress_zlib
 */
xrif_error_t xrif_compress_zlib( xrif_t handle /**< [in/out] Configured handle. */ );

/// Decompress using zlib inflate
/** See \ref xrif_decoder_buffers for source selection, capacities, and partial output on errors.
  * Uses bounded uInt windows with size_t totals; a complete stream trailer is required.
  * The stream must consume exactly xrif_compressed_size() bytes; trailing input returns XRIF_ERROR_INVALID_SIZE.
  * Requires a live decompression context set up by \ref xrif_set_compress_direction
  * with XRIF_DIRECTION_DECOMPRESS after method configuration or header loading.
  *
  * \returns XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict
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
 *  \returns XRIF_NOERROR on success or XRIF_ERROR_INVALID_HANDLE for an invalid ID or XRIF_ERROR_BUSY on conflict.
 *  \ingroup xrif_performance
 */
xrif_error_t
xrif_set_calc_performance( xrif_t        handle /**< [in/out] Initialized handle. */,
                           unsigned char enabled /**< [in] Nonzero to enable updates, zero to disable. */ );

/// Get the performance calculation flag.
/** \returns Nonzero when enabled, zero when disabled or for an invalid or busy ID.
 *  \ingroup xrif_performance
 */
unsigned char xrif_calc_performance( xrif_t handle /**< [in] Handle ID. */ );

/// Get the cached compression ratio (compressed bytes divided by raw bytes).
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for an invalid or busy ID.
 *  \see xrif_calc_compression_ratio
 *  \ingroup xrif_performance
 */
double xrif_compression_ratio( xrif_t handle /**< [in] Handle ID. */ );

/// Get the cached encode time in seconds.
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for an invalid or busy ID.
 *  \see xrif_calc_encode_time
 *  \ingroup xrif_performance
 */
double xrif_encode_time( xrif_t handle /**< [in] Handle ID. */ );

/// Get the cached encode rate in bytes per second.
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for an invalid or busy ID.
 *  \see xrif_calc_encode_rate
 *  \ingroup xrif_performance
 */
double xrif_encode_rate( xrif_t handle /**< [in] Handle ID. */ );

/// Get the cached difference time in seconds.
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for an invalid or busy ID.
 *  Combined packing records zero and includes differencing in \ref xrif_reorder_time.
 *  \see xrif_calc_difference_time
 *  \ingroup xrif_performance
 */
double xrif_difference_time( xrif_t handle /**< [in] Handle ID. */ );

/// Get the cached difference rate in bytes per second.
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for an invalid or busy ID.
 *  Combined packing records zero and reports the combined rate in \ref xrif_reorder_rate.
 *  \see xrif_calc_difference_rate
 *  \ingroup xrif_performance
 */
double xrif_difference_rate( xrif_t handle /**< [in] Handle ID. */ );

/// Get the cached reorder time in seconds.
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for an invalid or busy ID.
 *  Includes differencing when \ref xrif_encode combines the two transforms.
 *  \see xrif_calc_reorder_time
 *  \ingroup xrif_performance
 */
double xrif_reorder_time( xrif_t handle /**< [in] Handle ID. */ );

/// Get the cached reorder rate in bytes per second.
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for an invalid or busy ID.
 *  Includes differencing when \ref xrif_encode combines the two transforms.
 *  \see xrif_calc_reorder_rate
 *  \ingroup xrif_performance
 */
double xrif_reorder_rate( xrif_t handle /**< [in] Handle ID. */ );

/// Get the cached compress time in seconds.
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for an invalid or busy ID.
 *  \see xrif_calc_compress_time
 *  \ingroup xrif_performance
 */
double xrif_compress_time( xrif_t handle /**< [in] Handle ID. */ );

/// Get the cached compress rate in bytes per second.
/** \returns The last value saved by \ref xrif_encode, or zero before measurement or for an invalid or busy ID.
 *  \see xrif_calc_compress_rate
 *  \ingroup xrif_performance
 */
double xrif_compress_rate( xrif_t handle /**< [in] Handle ID. */ );

/// Get the cached decoding time in seconds.
/** \returns The last value saved by \ref xrif_decode, or zero before measurement or for an invalid or busy ID.
 *  \see xrif_calc_decode_time
 *  \ingroup xrif_performance
 */
double xrif_decode_time( xrif_t handle /**< [in] Handle ID. */ );

/// Get the cached decoding rate in bytes per second.
/** \returns The last value saved by \ref xrif_decode, or zero before measurement or for an invalid or busy ID.
 *  \see xrif_calc_decode_rate
 *  \ingroup xrif_performance
 */
double xrif_decode_rate( xrif_t handle /**< [in] Handle ID. */ );

/// Get the cached decompression time in seconds.
/** \returns The last value saved by \ref xrif_decode, or zero before measurement or for an invalid or busy ID.
 *  \see xrif_calc_decompress_time
 *  \ingroup xrif_performance
 */
double xrif_decompress_time( xrif_t handle /**< [in] Handle ID. */ );

/// Get the cached decompression rate in bytes per second.
/** \returns The last value saved by \ref xrif_decode, or zero before measurement or for an invalid or busy ID.
 *  \see xrif_calc_decompress_rate
 *  \ingroup xrif_performance
 */
double xrif_decompress_rate( xrif_t handle /**< [in] Handle ID. */ );

/// Get the cached unreordering time in seconds.
/** \returns The last value saved by \ref xrif_decode, or zero before measurement or for an invalid or busy ID.
 *  Includes pixel reconstruction for combined BITPACK decoding with PREVIOUS or PIXELL.
 *  \see xrif_calc_unreorder_time
 *  \ingroup xrif_performance
 */
double xrif_unreorder_time( xrif_t handle /**< [in] Handle ID. */ );

/// Get the cached unreordering rate in bytes per second.
/** \returns The last value saved by \ref xrif_decode, or zero before measurement or for an invalid or busy ID.
 *  Includes pixel reconstruction for combined BITPACK decoding with PREVIOUS or PIXELL.
 *  \see xrif_calc_unreorder_rate
 *  \ingroup xrif_performance
 */
double xrif_unreorder_rate( xrif_t handle /**< [in] Handle ID. */ );

/// Get the cached undifferencing time in seconds.
/** \returns The last value saved by \ref xrif_decode, or zero before measurement or for an invalid or busy ID.
 *  Combined BITPACK decoding with NONE, PREVIOUS or PIXELL records zero.
 *  \see xrif_calc_undifference_time
 *  \ingroup xrif_performance
 */
double xrif_undifference_time( xrif_t handle /**< [in] Handle ID. */ );

/// Get the cached undifferencing rate in bytes per second.
/** \returns The last value saved by \ref xrif_decode, or zero before measurement or for an invalid or busy ID.
 *  Combined BITPACK decoding with NONE, PREVIOUS or PIXELL records zero.
 *  \see xrif_calc_undifference_rate
 *  \ingroup xrif_performance
 */
double xrif_undifference_rate( xrif_t handle /**< [in] Handle ID. */ );

/// Get the recorded start of differencing.
/** \returns A copy of the timestamp, or a zero timespec before recording or for an invalid or busy ID.
 *  \ingroup xrif_performance
 */
struct timespec xrif_ts_difference_start( xrif_t handle /**< [in] Handle ID. */ );

/// Get the recorded start of reordering.
/** \returns A copy of the timestamp, or a zero timespec before recording or for an invalid or busy ID.
 *  Equal to \ref xrif_ts_difference_start when \ref xrif_encode combines the two transforms.
 *  \ingroup xrif_performance
 */
struct timespec xrif_ts_reorder_start( xrif_t handle /**< [in] Handle ID. */ );

/// Get the recorded start of compression.
/** \returns A copy of the timestamp, or a zero timespec before recording or for an invalid or busy ID.
 *  \ingroup xrif_performance
 */
struct timespec xrif_ts_compress_start( xrif_t handle /**< [in] Handle ID. */ );

/// Get the recorded end of compression.
/** \returns A copy of the timestamp, or a zero timespec before recording or for an invalid or busy ID.
 *  \ingroup xrif_performance
 */
struct timespec xrif_ts_compress_done( xrif_t handle /**< [in] Handle ID. */ );

/// Get the recorded start of decompression.
/** \returns A copy of the timestamp, or a zero timespec before recording or for an invalid or busy ID.
 *  \ingroup xrif_performance
 */
struct timespec xrif_ts_decompress_start( xrif_t handle /**< [in] Handle ID. */ );

/// Get the recorded start of unreordering.
/** \returns A copy of the timestamp, or a zero timespec before recording or for an invalid or busy ID.
 *  \ingroup xrif_performance
 */
struct timespec xrif_ts_unreorder_start( xrif_t handle /**< [in] Handle ID. */ );

/// Get the recorded start of undifferencing.
/** \returns A copy of the timestamp, or a zero timespec before recording or for an invalid or busy ID.
 *  \ingroup xrif_performance
 */
struct timespec xrif_ts_undifference_start( xrif_t handle /**< [in] Handle ID. */ );

/// Get the recorded end of undifferencing.
/** \returns A copy of the timestamp, or a zero timespec before recording or for an invalid or busy ID.
 *  \ingroup xrif_performance
 */
struct timespec xrif_ts_undifference_done( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the compression ratio from the current sizes.
/** Leaves the saved \ref xrif_compression_ratio unchanged.
 *  \returns Compressed bytes divided by raw bytes, or zero for an invalid or busy ID or zero raw size.
 *  \ingroup xrif_performance
 */
double xrif_calc_compression_ratio( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the encoding time from the current timestamps.
/** \returns Elapsed seconds from \ref xrif_ts_difference_start to \ref xrif_ts_compress_done.
 *  \returns Zero for an invalid or busy ID, invalid nanoseconds or a nonpositive interval.
 *  \ingroup xrif_performance
 */
double xrif_calc_encode_time( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the encoding rate from the current raw size and timestamps.
/** \returns Raw bytes per second using \ref xrif_calc_encode_time.
 *  \returns Zero for an invalid or busy ID, zero raw size or zero elapsed time.
 *  \ingroup xrif_performance
 */
double xrif_calc_encode_rate( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the differencing time from the current timestamps.
/** \returns Elapsed seconds from \ref xrif_ts_difference_start to \ref xrif_ts_reorder_start.
 *  \returns Zero for an invalid or busy ID, invalid nanoseconds or a nonpositive interval.
 *  \ingroup xrif_performance
 */
double xrif_calc_difference_time( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the differencing rate from the current raw size and timestamps.
/** \returns Raw bytes per second using \ref xrif_calc_difference_time.
 *  \returns Zero for an invalid or busy ID, zero raw size or zero elapsed time.
 *  \ingroup xrif_performance
 */
double xrif_calc_difference_rate( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the reordering time from the current timestamps.
/** \returns Elapsed seconds from \ref xrif_ts_reorder_start to \ref xrif_ts_compress_start.
 *  \returns Zero for an invalid or busy ID, invalid nanoseconds or a nonpositive interval.
 *  \ingroup xrif_performance
 */
double xrif_calc_reorder_time( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the reordering rate from the current raw size and timestamps.
/** \returns Raw bytes per second using \ref xrif_calc_reorder_time.
 *  \returns Zero for an invalid or busy ID, zero raw size or zero elapsed time.
 *  \ingroup xrif_performance
 */
double xrif_calc_reorder_rate( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the compression time from the current timestamps.
/** \returns Elapsed seconds from \ref xrif_ts_compress_start to \ref xrif_ts_compress_done.
 *  \returns Zero for an invalid or busy ID, invalid nanoseconds or a nonpositive interval.
 *  \ingroup xrif_performance
 */
double xrif_calc_compress_time( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the compression rate from the current raw size and timestamps.
/** \returns Raw bytes per second using \ref xrif_calc_compress_time.
 *  \returns Zero for an invalid or busy ID, zero raw size or zero elapsed time.
 *  \ingroup xrif_performance
 */
double xrif_calc_compress_rate( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the decoding time from the current timestamps.
/** \returns Elapsed seconds from \ref xrif_ts_decompress_start to \ref xrif_ts_undifference_done.
 *  \returns Zero for an invalid or busy ID, invalid nanoseconds or a nonpositive interval.
 *  \ingroup xrif_performance
 */
double xrif_calc_decode_time( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the decoding rate from the current raw size and timestamps.
/** \returns Raw bytes per second using \ref xrif_calc_decode_time.
 *  \returns Zero for an invalid or busy ID, zero raw size or zero elapsed time.
 *  \ingroup xrif_performance
 */
double xrif_calc_decode_rate( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the undifferencing time from the current timestamps.
/** \returns Elapsed seconds from \ref xrif_ts_undifference_start to \ref xrif_ts_undifference_done.
 *  \returns Zero for an invalid or busy ID, invalid nanoseconds or a nonpositive interval.
 *  \ingroup xrif_performance
 */
double xrif_calc_undifference_time( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the undifferencing rate from the current raw size and timestamps.
/** \returns Raw bytes per second using \ref xrif_calc_undifference_time.
 *  \returns Zero for an invalid or busy ID, zero raw size or zero elapsed time.
 *  \ingroup xrif_performance
 */
double xrif_calc_undifference_rate( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the unreordering time from the current timestamps.
/** \returns Elapsed seconds from \ref xrif_ts_unreorder_start to \ref xrif_ts_undifference_start.
 *  \returns Zero for an invalid or busy ID, invalid nanoseconds or a nonpositive interval.
 *  \ingroup xrif_performance
 */
double xrif_calc_unreorder_time( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the unreordering rate from the current raw size and timestamps.
/** \returns Raw bytes per second using \ref xrif_calc_unreorder_time.
 *  \returns Zero for an invalid or busy ID, zero raw size or zero elapsed time.
 *  \ingroup xrif_performance
 */
double xrif_calc_unreorder_rate( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the decompression time from the current timestamps.
/** \returns Elapsed seconds from \ref xrif_ts_decompress_start to \ref xrif_ts_unreorder_start.
 *  \returns Zero for an invalid or busy ID, invalid nanoseconds or a nonpositive interval.
 *  \ingroup xrif_performance
 */
double xrif_calc_decompress_time( xrif_t handle /**< [in] Handle ID. */ );

/// Calculate the decompression rate from the current raw size and timestamps.
/** \returns Raw bytes per second using \ref xrif_calc_decompress_time.
 *  \returns Zero for an invalid or busy ID, zero raw size or zero elapsed time.
 *  \ingroup xrif_performance
 */
double xrif_calc_decompress_rate( xrif_t handle /**< [in] Handle ID. */ );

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
  * \returns the static string "unknown" for an invalid difference method
  * 
  * \ingroup xrif_utils
  */
const char * xrif_difference_method_string( int diff_method /**< [in] the difference method */);

/// Get a string describing the reordering method
/** Returns a pointer to a string describing the reordering method.
  *
  * \returns a pointer to the string if `reorder_method` is valid
  * \returns the static string "unknown" for an invalid reorder method
  * 
  * \ingroup xrif_utils
  */
const char * xrif_reorder_method_string( int reorder_method /**< [in] the reorder method*/);

/// Get a string describing the compression method
/** Returns a pointer to a string describing the compression method.
  *
  * \returns a static method name or "unknown" for an invalid compression method.
  * 
  * \ingroup xrif_utils
  */
const char * xrif_compress_method_string( int compress_method /**< [in] the compression method*/);

#ifdef __cplusplus
//extern "C"
}
#endif
   
#endif //xrif_xrif_h
