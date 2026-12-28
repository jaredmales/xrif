/** \file xrif.c
  * \brief The eXtreme-ao Reordered Image Format: Definitions
  *
  * \author Jared R. Males (jaredmales@gmail.com)
  *
  * \ingroup xrif_files
  */

/* This file is part of the xrif library.

Copyright (c) 2019, 2020, 2021 The Arizona Board of Regents on behalf of The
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

#include "xrif_internal.h"
#include "xrif_size_internal.h"

#define BIT15 (32768)
#define BIT14 (16384)
#define BIT13 (8192)
#define BIT12 (4096)
#define BIT11 (2048)
#define BIT10 (1024)
#define BIT09 (512)
#define BIT08 (256)
#define BIT07 (128)
#define BIT06 (64)
#define BIT05 (32)
#define BIT04 (16)
#define BIT03 (8)
#define BIT02 (4)
#define BIT01 (2)
#define BIT00 (1)

// Allocate a private handle
xrif_error_t xrif_impl_new( xrif_context *handle_ptr )
{
    if( handle_ptr == NULL )
    {
        XRIF_ERROR_PRINT( "xrif_new", "can not allocate null pointer" );
        return XRIF_ERROR_NULLPTR;
    }

    *handle_ptr = malloc( sizeof( xrif_handle ) );
    if( *handle_ptr == NULL )
    {
        XRIF_ERROR_PRINT( "xrif_new", "error in malloc" );
        return XRIF_ERROR_MALLOC;
    }

    return xrif_impl_initialize_handle( *handle_ptr );
}

/// Check for signed or unsigned 16-bit integer samples.
static int integer_16( xrif_context handle )
{
    return handle->m_type_code == XRIF_TYPECODE_INT16 || handle->m_type_code == XRIF_TYPECODE_UINT16;
}

/// Distinguish the implicit 16-bit default from an explicit MEAN request before sizing.
enum
{
    fixed_method,
    default_method,
    requested_mean
};

/// Resolve the configured predictor for the current element type.
static int default_difference( xrif_context handle )
{
    return !handle->m_type_code || integer_16( handle ) ||
                   ( handle->m_default_difference == requested_mean && xrif_wide_integer( handle ) )
               ? XRIF_DIFFERENCE_DEFAULT
               : XRIF_DIFFERENCE_PREVIOUS;
}

/// Set dimensions on a live context or staged header without touching any codec state.
static xrif_error_t set_geometry(
    xrif_context handle, xrif_dimension_t w, xrif_dimension_t h, xrif_dimension_t d, xrif_dimension_t f, xrif_int_t c )
{
    if( handle == NULL )
        return XRIF_ERROR_NULLPTR;
    xrif_geometry geometry;
    xrif_error_t  rv = xrif_geometry_make( &geometry, w, h, d, f, c );
    if( rv != XRIF_NOERROR )
        return rv;
    handle->m_width     = w;
    handle->m_height    = h;
    handle->m_depth     = d;
    handle->m_frames    = f;
    handle->m_type_code = c;
    handle->m_data_size = geometry.m_element_bytes;
    handle->m_raw_size  = geometry.m_raw_bytes;
    return XRIF_NOERROR;
}

xrif_error_t xrif_impl_set_size(
    xrif_context handle, xrif_dimension_t w, xrif_dimension_t h, xrif_dimension_t d, xrif_dimension_t f, xrif_int_t c )
{
    xrif_error_t rv = set_geometry( handle, w, h, d, f, c );
    if( rv == XRIF_NOERROR && handle->m_default_difference )
        handle->m_difference_method = default_difference( handle );
#if XRIF_HAVE_ZLIB
    if( rv == XRIF_NOERROR && handle->m_compress_method == XRIF_COMPRESS_ZLIB )
        xrif_refresh_zlib_bound( handle, NULL );
#endif
    return rv;
}

// Configure the difference, reorder, and compression methods.
xrif_error_t xrif_impl_configure( xrif_context handle, int difference_method, int reorder_method, int compress_method )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_configure", "can not configure null pointer");
      return XRIF_ERROR_NULLPTR;
   }

   xrif_error_t rv1 = xrif_impl_set_difference_method( handle, difference_method );

   xrif_error_t rv2 = xrif_impl_set_reorder_method( handle, reorder_method );

   xrif_error_t rv3 = xrif_impl_set_compress_method( handle, compress_method );

   if(rv1 != XRIF_NOERROR) return rv1;
   if(rv2 != XRIF_NOERROR) return rv2;
   if(rv3 != XRIF_NOERROR) return rv3;
   
   return XRIF_NOERROR;
   
}

/// Allocate the configured working buffers, including any reference storage.
static xrif_error_t allocate_buffers( xrif_context handle )
{
   if( handle == NULL) 
   {
      XRIF_ERROR_PRINT("xrif_allocate", "can not configure null pointer");
      return XRIF_ERROR_NULLPTR;
   }

   xrif_geometry geometry;
   xrif_error_t  rv = xrif_geometry_get( handle, &geometry );
   if( rv != XRIF_NOERROR )
       return rv;
   if( xrif_impl_min_raw_size( handle ) == 0 || xrif_impl_min_reordered_size( handle ) == 0 ||
       xrif_impl_min_compressed_size( handle ) == 0 )
       return XRIF_ERROR_INVALID_SIZE;

   rv = xrif_impl_allocate_raw( handle );
   if(rv < 0) 
   {
      XRIF_ERROR_PRINT("xrif_allocate", "error from xrif_allocate_raw");
      return rv;
   }
   rv = xrif_impl_allocate_reordered( handle );
   if(rv < 0) 
   {
      XRIF_ERROR_PRINT("xrif_allocate", "error from xrif_allocate_reordered");
      return rv;
   }
   
   if(handle->m_compress_on_raw == 0)
   {
       rv = xrif_impl_allocate_compressed( handle );
       if( rv < 0 )
       {
           XRIF_ERROR_PRINT( "xrif_allocate", "error from xrif_allocate_compressed" );
           return rv;
       }
   }
   
   return XRIF_NOERROR;

}

/// Reserve the MEAN working extent for automatic BITPACK when the codec can represent it.
xrif_error_t xrif_impl_allocate( xrif_context handle )
{
    if( !handle || !xrif_mean_candidate( handle ) || !xrif_impl_min_compressed_size( handle ) )
        return allocate_buffers( handle );
    int original                = handle->m_difference_method;
    handle->m_difference_method = XRIF_DIFFERENCE_MEAN;
    if( !xrif_impl_min_compressed_size( handle ) )
        handle->m_difference_method = original;
    xrif_error_t rv             = allocate_buffers( handle );
    handle->m_difference_method = original;
    return rv;
}

// Reset a handle, restoring it to the initialized state. De-allocates owned pointers and re-initializes.
xrif_error_t xrif_impl_reset( xrif_context handle )
{
   int rv;

   if( handle == NULL )
   {
       XRIF_ERROR_PRINT( "xrif_reset", "can not reset null pointer" );
       return XRIF_ERROR_NULLPTR;
   }

   if(handle->m_reordered_buffer && handle->m_own_reordered)
   {
      free(handle->m_reordered_buffer);
   }
   
   if(handle->m_raw_buffer && handle->m_own_raw )
   {
      free(handle->m_raw_buffer);
   }
   
   if(handle->m_compressed_buffer && handle->m_own_compressed)
   {
      free(handle->m_compressed_buffer);
   }

   xrif_error_t zlib_status = xrif_impl_shutdown_zlib( handle );
   xrif_error_t zstd_status = xrif_impl_shutdown_zstd( handle );
   rv                       = xrif_impl_initialize_handle( handle );
   if( zlib_status != XRIF_NOERROR )
       return zlib_status;
   return zstd_status != XRIF_NOERROR ? zstd_status : rv;
}

// De-allocate a private handle
xrif_error_t xrif_impl_delete( xrif_context handle )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_delete", "can not delete null pointer.");
      return XRIF_ERROR_NULLPTR;
   }

   xrif_error_t rv = xrif_impl_reset( handle );

   free(handle);
   
   return rv;
}

// Initialize an xrif handle object.
xrif_error_t xrif_impl_initialize_handle( xrif_context handle )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_initialize_handle", "can not initialize null pointer"); 
      return XRIF_ERROR_NULLPTR;
   }
   
   handle->m_width = 0;
   handle->m_height = 0;
   handle->m_depth = 0;
   handle->m_frames = 0;
   
   handle->m_type_code = 0;
   
   handle->m_data_size = 0;

   handle->m_raw_size = 0;
   handle->m_compressed_size = 0;
   
   handle->m_difference_method = XRIF_DIFFERENCE_DEFAULT;
   handle->m_default_difference = default_method;
   handle->m_mean_size = XRIF_MEAN_SIZE_DEFAULT;
   handle->m_auto_selected      = 0;

   handle->m_reorder_method = XRIF_REORDER_DEFAULT;
   
   handle->m_compress_method = XRIF_COMPRESS_DEFAULT;
   
   handle->m_compress_direction = XRIF_COMPRESS_DIRECTION_DEFAULT;

   //LZ4
   handle->m_lz4_acceleration = XRIF_LZ4_ACCELERATION_DEFAULT;

   //LZ4HC
   handle->m_lz4hc_level = XRIF_LZ4HC_LEVEL_DEFAULT;

   //FastLZ
   handle->m_fastlz_level = XRIF_FASTLZ_LEVEL_DEFAULT;

   //zlib
   handle->m_zlib_stream = NULL;
   handle->m_zlib_adaptive = 0;
#if XRIF_HAVE_ZLIB
   handle->m_zlib_bound = (xrif_zlib_bound){ 0 };
#endif
   handle->m_zlib_level = XRIF_ZLIB_LEVEL_DEFAULT;
   handle->m_zlib_strategy = XRIF_ZLIB_STRATEGY_DEFAULT;

   //zstd
   handle->m_zstd_cctx = NULL;
   handle->m_zstd_dctx = NULL;
   handle->m_zstd_level = XRIF_ZSTD_LEVEL_DEFAULT;

   //OpenMP
   handle->m_omp_parallel = 0;
   handle->m_omp_numthreads = 1;
   
   handle->m_compress_on_raw = 1;
   
   handle->m_own_raw = 0;
   handle->m_raw_buffer = 0;
   handle->m_raw_buffer_size = 0;
   
   handle->m_own_reordered = 0;
   handle->m_reordered_buffer = 0;
   handle->m_reordered_buffer_size = 0;
   
   handle->m_own_compressed = 0;
   handle->m_compressed_buffer = 0;
   handle->m_compressed_buffer_size = 0;
   
   handle->m_calc_performance = 1; 
   
   handle->m_compression_ratio = 0;
   handle->m_encode_time = 0;
   handle->m_encode_rate = 0;
   handle->m_difference_time = 0;
   handle->m_difference_rate = 0;
   handle->m_reorder_time = 0;
   handle->m_reorder_rate = 0;
   handle->m_compress_time = 0;
   handle->m_compress_rate = 0;

   handle->m_decode_time       = 0;
   handle->m_decode_rate       = 0;
   handle->m_decompress_time   = 0;
   handle->m_decompress_rate   = 0;
   handle->m_unreorder_time    = 0;
   handle->m_unreorder_rate    = 0;
   handle->m_undifference_time = 0;
   handle->m_undifference_rate = 0;

   handle->m_ts_difference_start   = (struct timespec){ 0 };
   handle->m_ts_reorder_start      = (struct timespec){ 0 };
   handle->m_ts_compress_start     = (struct timespec){ 0 };
   handle->m_ts_compress_done      = (struct timespec){ 0 };
   handle->m_ts_decompress_start   = (struct timespec){ 0 };
   handle->m_ts_unreorder_start    = (struct timespec){ 0 };
   handle->m_ts_undifference_start = (struct timespec){ 0 };
   handle->m_ts_undifference_done  = (struct timespec){ 0 };

   return XRIF_NOERROR;
}

// Set the difference method.
xrif_error_t xrif_impl_set_difference_method( xrif_context handle, int difference_method )
{
    if( handle == NULL )
    {
        XRIF_ERROR_PRINT( "xrif_set_difference_method", "can not configure null pointer." );
        return XRIF_ERROR_NULLPTR;
    }

    handle->m_auto_selected = 0;
    switch( difference_method )
    {
    case XRIF_DIFFERENCE_DEFAULT:
        handle->m_default_difference = requested_mean;
        handle->m_difference_method  = default_difference( handle );
        break;
    case XRIF_DIFFERENCE_NONE:
    case XRIF_DIFFERENCE_PREVIOUS0:
    case XRIF_DIFFERENCE_PREVIOUS:
    case XRIF_DIFFERENCE_FIRST:
    case XRIF_DIFFERENCE_PIXEL0:
    case XRIF_DIFFERENCE_PIXELL:
    case XRIF_DIFFERENCE_PAETH:
    case XRIF_DIFFERENCE_MEAN_PAETH:
    case XRIF_DIFFERENCE_TIMESPEC:
        handle->m_default_difference = fixed_method;
        handle->m_difference_method  = difference_method;
        break;
    default:
        handle->m_default_difference = default_method;
        handle->m_difference_method  = default_difference( handle );
        XRIF_ERROR_PRINT( "xrif_set_difference_method", "unrecognized difference method.  Setting default" );
        return XRIF_ERROR_BADARG;
    }
    return XRIF_NOERROR;
}

/// Report whether automatic prediction selected the current method.
int xrif_impl_auto_selected( xrif_context handle )
{
    return handle ? handle->m_auto_selected : XRIF_ERROR_NULLPTR;
}

/// Set the encoder's sample limit without changing the current payload or its reference.
xrif_error_t xrif_impl_set_mean_size( xrif_context handle, xrif_dimension_t frames )
{
    if( !handle )
        return XRIF_ERROR_NULLPTR;
    handle->m_mean_size = frames;
    return XRIF_NOERROR;
}

/// Return the requested limit before clamping to the current cube.
xrif_dimension_t xrif_impl_mean_size( xrif_context handle )
{
    return handle ? handle->m_mean_size : 0;
}

// Set the reorder method.
xrif_error_t xrif_impl_set_reorder_method( xrif_context handle, int reorder_method )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_set_reorder_method", "can not configure null pointer");
      return XRIF_ERROR_NULLPTR;
   }

   int invalid = reorder_method != XRIF_REORDER_NONE && reorder_method != XRIF_REORDER_DEFAULT &&
                 reorder_method != XRIF_REORDER_BYTEPACK && reorder_method != XRIF_REORDER_BYTEPACK_RENIBBLE &&
                 reorder_method != XRIF_REORDER_BITPACK;
   handle->m_reorder_method = invalid ? XRIF_REORDER_DEFAULT : reorder_method;
#if XRIF_HAVE_ZLIB
   if( handle->m_compress_method == XRIF_COMPRESS_ZLIB )
       xrif_refresh_zlib_bound( handle, NULL );
#endif
   return invalid ? XRIF_ERROR_BADARG : XRIF_NOERROR;
}

// Set the compress method with direction if needed.
xrif_error_t xrif_impl_set_compress_method_direction( xrif_context handle,
                                                      xrif_int_t   compress_method,
                                                      xrif_int_t   compress_direction )
{
    if( handle == NULL )
        return XRIF_ERROR_NULLPTR;
    if( compress_direction != XRIF_DIRECTION_COMPRESS && compress_direction != XRIF_DIRECTION_DECOMPRESS )
        return XRIF_ERROR_BADARG;
    switch( compress_method )
    {
    case XRIF_COMPRESS_NONE:
    case XRIF_COMPRESS_DEFAULT:
    case XRIF_COMPRESS_LZ4HC:
    case XRIF_COMPRESS_FASTLZ:
        break;
    case XRIF_COMPRESS_ZLIB:
        if( !XRIF_HAVE_ZLIB )
            return XRIF_ERROR_NOTIMPL;
        break;
    case XRIF_COMPRESS_RICE:
        if( handle->m_reorder_method != XRIF_REORDER_NONE || handle->m_difference_method != XRIF_DIFFERENCE_NONE )
            return XRIF_ERROR_INVALIDCONFIG;
        break;
    case XRIF_COMPRESS_HYBRID:
        if( !XRIF_HAVE_ZLIB || !XRIF_HAVE_ZSTD )
            return XRIF_ERROR_NOTIMPL;
        if( handle->m_reorder_method != XRIF_REORDER_BITPACK )
            return XRIF_ERROR_INVALIDCONFIG;
        break;
    case XRIF_COMPRESS_XZ:
        if( !XRIF_HAVE_XZ )
            return XRIF_ERROR_NOTIMPL;
        break;
    case XRIF_COMPRESS_ZSTD:
        if( !XRIF_HAVE_ZSTD )
            return XRIF_ERROR_NOTIMPL;
        break;
    default:
        return XRIF_ERROR_BADARG;
    }

    /* Prepare replacement contexts before releasing the current configuration. */
    xrif_handle configured          = *handle;
    configured.m_compress_method    = compress_method;
    configured.m_compress_direction = compress_direction;
    configured.m_zlib_stream        = NULL;
    configured.m_zstd_cctx          = NULL;
    configured.m_zstd_dctx          = NULL;
    xrif_error_t rv                 = XRIF_NOERROR;
    if( compress_method == XRIF_COMPRESS_ZLIB )
        rv = xrif_impl_setup_zlib( &configured );
    if( compress_method == XRIF_COMPRESS_ZSTD )
        rv = xrif_impl_setup_zstd( &configured );
    if( rv != XRIF_NOERROR )
    {
        xrif_impl_shutdown_zlib( &configured );
        xrif_impl_shutdown_zstd( &configured );
        return rv;
    }
    rv = xrif_impl_shutdown_zlib( handle );
    if( rv == XRIF_NOERROR )
        rv = xrif_impl_shutdown_zstd( handle );
    if( rv != XRIF_NOERROR )
    {
        xrif_impl_shutdown_zlib( &configured );
        xrif_impl_shutdown_zstd( &configured );
        return rv;
    }
    handle->m_compress_method    = configured.m_compress_method;
    handle->m_compress_direction = configured.m_compress_direction;
    handle->m_zlib_stream        = configured.m_zlib_stream;
#if XRIF_HAVE_ZLIB
    handle->m_zlib_bound = configured.m_zlib_bound;
#endif
    handle->m_zstd_cctx          = configured.m_zstd_cctx;
    handle->m_zstd_dctx          = configured.m_zstd_dctx;
    return XRIF_NOERROR;
}

// Set the compress method.
xrif_error_t xrif_impl_set_compress_method( xrif_context handle, xrif_int_t compress_method )
{
   int rv;

   rv = xrif_impl_set_compress_method_direction( handle, compress_method, XRIF_DIRECTION_COMPRESS );

   if(rv != XRIF_NOERROR)
   {
      XRIF_ERROR_PRINT("xrif_set_compress_method", "error in xrif_set_compress_method_direction");
   }

   return rv;
}

// Set the decompress method.
xrif_error_t xrif_impl_set_decompress_method( xrif_context handle, xrif_int_t compress_method )
{
   int rv;

   rv = xrif_impl_set_compress_method_direction( handle, compress_method, XRIF_DIRECTION_DECOMPRESS );

   if(rv != XRIF_NOERROR)
   {
      XRIF_ERROR_PRINT("xrif_set_decompress_method", "error in xrif_set_compress_method_direction");
   }

   return rv;
}

// Set the compression direction.
xrif_error_t xrif_impl_set_compress_direction( xrif_context handle, xrif_int_t compress_direction )
{
    if( handle == NULL )
        return XRIF_ERROR_NULLPTR;

    int rv;

    rv = xrif_impl_set_compress_method_direction( handle, handle->m_compress_method, compress_direction );

    if( rv != XRIF_NOERROR )
    {
        XRIF_ERROR_PRINT( "xrif_set_decompress_method", "error in xrif_set_compress_method_direction" );
    }

   return rv;
}

// Calculate the minimum size of the raw buffer.
size_t xrif_impl_min_raw_size( xrif_context handle )
{
    xrif_geometry geometry;
    if( xrif_geometry_get( handle, &geometry ) != XRIF_NOERROR || xrif_expand_mean( handle, &geometry ) != XRIF_NOERROR )
        return 0;
    if( !handle->m_compress_on_raw )
        return geometry.m_raw_bytes;
    size_t compressed = xrif_impl_min_compressed_size( handle );
    if( compressed == 0 )
        return 0;
    return compressed > geometry.m_raw_bytes ? compressed : geometry.m_raw_bytes;
}

// Calculate the minimum size of the reordered buffer.
size_t xrif_impl_min_reordered_size( xrif_context handle )
{
    xrif_geometry geometry;
    if( xrif_geometry_get( handle, &geometry ) != XRIF_NOERROR || xrif_expand_mean( handle, &geometry ) != XRIF_NOERROR )
        return 0;
    if( handle->m_compress_method == XRIF_COMPRESS_RICE )
        return xrif_rice_bound( handle );
    return xrif_reordered_bytes( &geometry, handle->m_frames, handle->m_reorder_method );
}

/// Calculate the minimum size of the compressed buffer.
size_t xrif_impl_min_compressed_size( xrif_context handle )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_min_compressed_size", "can not configure null pointer");
      return 0;
   }

   if(handle->m_compress_method == XRIF_COMPRESS_NONE)
   {
       return xrif_impl_min_reordered_size( handle );
   }
   else if(handle->m_compress_method == XRIF_COMPRESS_LZ4)
   {
       return xrif_impl_min_compressed_size_lz4( handle );
   }
   else if(handle->m_compress_method == XRIF_COMPRESS_LZ4HC)
   {
       return xrif_impl_min_compressed_size_lz4hc( handle );
   }
   else if(handle->m_compress_method == XRIF_COMPRESS_FASTLZ)
   {
       return xrif_impl_min_compressed_size_fastlz( handle );
   }
   else if(handle->m_compress_method == XRIF_COMPRESS_ZLIB)
   {
       return xrif_impl_min_compressed_size_zlib( handle );
   }
#if XRIF_HAVE_XZ
   else if( handle->m_compress_method == XRIF_COMPRESS_XZ )
       return xrif_xz_bound( handle );
#endif
   else if(handle->m_compress_method == XRIF_COMPRESS_ZSTD)
   {
       return xrif_impl_min_compressed_size_zstd( handle );
   }
   else if( handle->m_compress_method == XRIF_COMPRESS_RICE )
   {
       return xrif_rice_bound( handle );
   }
   else if( handle->m_compress_method == XRIF_COMPRESS_HYBRID )
   {
       return xrif_hybrid_bound( handle );
   }

   XRIF_ERROR_PRINT("xrif_min_compressed_size", "unknown compression method");
   return 0;
}

// Set the raw data buffer to a pre-allocated pointer
xrif_error_t xrif_impl_set_raw( xrif_context handle, void *buffer, size_t size )
{
    if( handle == NULL )
        return XRIF_ERROR_NULLPTR;
    if( ( buffer == NULL ) != ( size == 0 ) )
        return XRIF_ERROR_INVALID_SIZE;
    size_t required = xrif_impl_min_raw_size( handle );
    if( required == 0 )
        return XRIF_ERROR_INVALID_SIZE;
    if( size < required )
        return XRIF_ERROR_INSUFFICIENT_SIZE;
    /* Passing the existing buffer back must not free it or lose its ownership. */
    if( buffer != handle->m_raw_buffer )
    {
        if( handle->m_own_raw )
            free( handle->m_raw_buffer );
        handle->m_raw_buffer = buffer;
        handle->m_own_raw    = 0;
    }
    handle->m_raw_buffer_size = size;
    return XRIF_NOERROR;
}

// Allocate the raw buffer based on the already set stream dimensions.
xrif_error_t xrif_impl_allocate_raw( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  rv = xrif_geometry_get( handle, &geometry );
    if( rv != XRIF_NOERROR )
        return rv;
    size_t required = xrif_impl_min_raw_size( handle );
    if( required == 0 )
        return XRIF_ERROR_INVALID_SIZE;
    char *buffer = malloc( required );
    if( buffer == NULL )
        return XRIF_ERROR_MALLOC;
    if( handle->m_own_raw )
        free( handle->m_raw_buffer );
    handle->m_raw_buffer      = buffer;
    handle->m_raw_buffer_size = required;
    handle->m_own_raw         = 1;
    return XRIF_NOERROR;
}

// Set the reordered (working) data buffer to a pre-allocated pointer
xrif_error_t xrif_impl_set_reordered( xrif_context handle, void *buffer, size_t size )
{
    if( handle == NULL )
        return XRIF_ERROR_NULLPTR;
    if( ( buffer == NULL ) != ( size == 0 ) )
        return XRIF_ERROR_INVALID_SIZE;
    size_t required = xrif_impl_min_reordered_size( handle );
    if( required == 0 )
        return XRIF_ERROR_INVALID_SIZE;
    if( size < required )
        return XRIF_ERROR_INSUFFICIENT_SIZE;
    /* Passing the existing buffer back must not free it or lose its ownership. */
    if( buffer != handle->m_reordered_buffer )
    {
        if( handle->m_own_reordered )
            free( handle->m_reordered_buffer );
        handle->m_reordered_buffer = buffer;
        handle->m_own_reordered    = 0;
    }
    handle->m_reordered_buffer_size = size;
    return XRIF_NOERROR;
}

// Allocate the reordered buffer based on the already set stream dimensions.
xrif_error_t xrif_impl_allocate_reordered( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  rv = xrif_geometry_get( handle, &geometry );
    if( rv != XRIF_NOERROR )
        return rv;
    size_t required = xrif_impl_min_reordered_size( handle );
    if( required == 0 )
        return XRIF_ERROR_INVALID_SIZE;
    char *buffer = malloc( required );
    if( buffer == NULL )
        return XRIF_ERROR_MALLOC;
    if( handle->m_own_reordered )
        free( handle->m_reordered_buffer );
    handle->m_reordered_buffer      = buffer;
    handle->m_reordered_buffer_size = required;
    handle->m_own_reordered         = 1;
    return XRIF_NOERROR;
}

xrif_error_t xrif_impl_set_compressed( xrif_context handle, void *buffer, size_t size )
{
    if( handle == NULL )
        return XRIF_ERROR_NULLPTR;
    if( ( buffer == NULL ) != ( size == 0 ) )
        return XRIF_ERROR_INVALID_SIZE;
    size_t required = xrif_impl_min_compressed_size( handle );
    if( required == 0 )
        return XRIF_ERROR_INVALID_SIZE;
    if( size < required )
        return XRIF_ERROR_INSUFFICIENT_SIZE;
    /* Passing the existing buffer back must not free it or lose its ownership. */
    if( buffer != handle->m_compressed_buffer )
    {
        if( handle->m_own_compressed )
            free( handle->m_compressed_buffer );
        handle->m_compressed_buffer = buffer;
        handle->m_own_compressed    = 0;
    }
    handle->m_compressed_buffer_size = size;
    return XRIF_NOERROR;
}

xrif_error_t xrif_impl_allocate_compressed( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  rv = xrif_geometry_get( handle, &geometry );
    if( rv != XRIF_NOERROR )
        return rv;
    size_t required = xrif_impl_min_compressed_size( handle );
    if( required == 0 )
        return XRIF_ERROR_INVALID_SIZE;
    char *buffer = malloc( required );
    if( buffer == NULL )
        return XRIF_ERROR_MALLOC;
    if( handle->m_own_compressed )
        free( handle->m_compressed_buffer );
    handle->m_compressed_buffer      = buffer;
    handle->m_compressed_buffer_size = required;
    handle->m_own_compressed         = 1;
    return XRIF_NOERROR;
}

xrif_error_t xrif_impl_set_compress_on_raw( xrif_context handle, unsigned char enabled )
{
    if( handle == NULL )
        return XRIF_ERROR_NULLPTR;
    handle->m_compress_on_raw = enabled != 0;
    return XRIF_NOERROR;
}

unsigned char xrif_impl_compress_on_raw( xrif_context handle )
{
    return handle ? handle->m_compress_on_raw : 0;
}

unsigned char xrif_impl_own_raw( xrif_context handle )
{
    return handle ? handle->m_own_raw : 0;
}

char *xrif_impl_raw_buffer( xrif_context handle )
{
    return handle ? handle->m_raw_buffer : NULL;
}

size_t xrif_impl_raw_buffer_size( xrif_context handle )
{
    return handle ? handle->m_raw_buffer_size : 0;
}

unsigned char xrif_impl_own_reordered( xrif_context handle )
{
    return handle ? handle->m_own_reordered : 0;
}

char *xrif_impl_reordered_buffer( xrif_context handle )
{
    return handle ? handle->m_reordered_buffer : NULL;
}

size_t xrif_impl_reordered_buffer_size( xrif_context handle )
{
    return handle ? handle->m_reordered_buffer_size : 0;
}

unsigned char xrif_impl_own_compressed( xrif_context handle )
{
    return handle ? handle->m_own_compressed : 0;
}

char *xrif_impl_compressed_buffer( xrif_context handle )
{
    return handle ? handle->m_compressed_buffer : NULL;
}

size_t xrif_impl_compressed_buffer_size( xrif_context handle )
{
    return handle ? handle->m_compressed_buffer_size : 0;
}

xrif_dimension_t xrif_impl_width( xrif_context handle )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_width", "can not access a null pointer");
      return 0;
   }

   return handle->m_width;
}

xrif_dimension_t xrif_impl_height( xrif_context handle )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_height", "can not access a null pointer");
      return 0;
   }
   
   return handle->m_height;
}

xrif_dimension_t xrif_impl_depth( xrif_context handle )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_depth", "can not access a null pointer");
      return 0;
   }
   
   return handle->m_depth;
}

xrif_dimension_t xrif_impl_frames( xrif_context handle )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_frames", "can not access a null pointer");
      return 0;
   }
   
   return handle->m_frames;
}

xrif_int_t xrif_impl_type_code( xrif_context handle )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_type_code", "can not access a null pointer");
      return 0;
   }
   
   return handle->m_type_code;
}

size_t xrif_impl_data_size( xrif_context handle )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_data_size", "can not access a null pointer");
      return 0;
   }
   
   return handle->m_data_size;
}

size_t xrif_impl_raw_size( xrif_context handle )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_raw_size", "can not access a null pointer");
      return 0;
   }
   
   return handle->m_raw_size;
}

xrif_error_t xrif_impl_set_compressed_size( xrif_context handle, size_t bytes )
{
    if( handle == NULL )
        return XRIF_ERROR_NULLPTR;
    handle->m_compressed_size = bytes;
    return XRIF_NOERROR;
}

size_t xrif_impl_compressed_size( xrif_context handle )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_compressed_size", "can not access a null pointer");
      return 0;
   }
   
   return handle->m_compressed_size;
}

xrif_int_t xrif_impl_difference_method( xrif_context handle )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_difference_method", "can not access a null pointer");
      return XRIF_ERROR_NULLPTR;
   }

   if( handle->m_difference_method == XRIF_DIFFERENCE_MEAN_PAETH && handle->m_frames == 1 )
       return XRIF_DIFFERENCE_PAETH;
   return xrif_uses_mean( handle ) && handle->m_frames == 1 ? XRIF_DIFFERENCE_PIXELL : handle->m_difference_method;
}

xrif_int_t xrif_impl_reorder_method( xrif_context handle )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_reorder_method", "can not access a null pointer");
      return XRIF_ERROR_NULLPTR;
   }
   
   return handle->m_reorder_method;
}

xrif_int_t xrif_impl_compress_method( xrif_context handle )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_compress_method", "can not access a null pointer");
      return XRIF_ERROR_NULLPTR;
   }
   
   return handle->m_compress_method;
}

xrif_int_t xrif_impl_compress_direction( xrif_context handle )
{
    return handle ? handle->m_compress_direction : XRIF_ERROR_NULLPTR;
}

/// Set the adaptive zlib encoding preference.
/** The caller holds exclusive context access. No stream setup or buffer changes are required.
 *
 * \returns \ref XRIF_NOERROR on success.
 * \returns \ref XRIF_ERROR_NULLPTR for a null context.
 * \returns \ref XRIF_ERROR_NOTIMPL when zlib is disabled, leaving the context unchanged.
 *
 * \ingroup compress_zlib
 */
xrif_error_t xrif_impl_set_zlib_adaptive( xrif_context handle, xrif_int_t enabled )
{
    if( !handle )
        return XRIF_ERROR_NULLPTR;
#if XRIF_HAVE_ZLIB
    handle->m_zlib_adaptive = enabled > 0;
    return XRIF_NOERROR;
#else
    (void)enabled;
    return XRIF_ERROR_NOTIMPL;
#endif
}

/// Get the adaptive zlib encoding preference.
int xrif_impl_zlib_adaptive( xrif_context handle )
{
    return handle ? handle->m_zlib_adaptive : XRIF_ERROR_NULLPTR;
}

xrif_error_t xrif_impl_set_omp_parallel( xrif_context handle, xrif_int_t enabled )
{
    if( handle == NULL )
        return XRIF_ERROR_NULLPTR;
    handle->m_omp_parallel = enabled > 0;
    return XRIF_NOERROR;
}

xrif_error_t xrif_impl_set_omp_numthreads( xrif_context handle, xrif_int_t count )
{
    if( handle == NULL )
        return XRIF_ERROR_NULLPTR;
    if( count < 1 )
        return XRIF_ERROR_BADARG;
    handle->m_omp_numthreads = count;
    return XRIF_NOERROR;
}

int xrif_impl_omp_parallel( xrif_context handle )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_omp_parallel", "can not access a null pointer");
      return XRIF_ERROR_NULLPTR;
   }
   
   return handle->m_omp_parallel;
}

int xrif_impl_omp_numthreads( xrif_context handle )
{
   if( handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_omp_numthreads", "can not access a null pointer");
      return XRIF_ERROR_NULLPTR;
   }
   
   return handle->m_omp_numthreads;
}

uint64_t xrif_header_get( const char *header, size_t offset, size_t width, int legacy )
{
    if( legacy )
    {
        if( width == 2 )
        {
            uint16_t value;
            memcpy( &value, header + offset, sizeof( value ) );
            return value;
        }
        uint32_t value;
        memcpy( &value, header + offset, sizeof( value ) );
        return value;
    }
    uint64_t value = 0;
    for( size_t i = 0; i < width; ++i )
    {
        value |= (uint64_t)(unsigned char)header[offset + i] << ( 8 * i );
    }
    return value;
}

void xrif_header_put( char *header, size_t offset, size_t width, uint64_t value )
{
    for( size_t i = 0; i < width; ++i )
    {
        header[offset + i] = (char)( value >> ( 8 * i ) );
    }
}

/// Decode a two's-complement method identifier without unsigned-to-signed narrowing.
static int xrif_header_method( const char *header, size_t offset, int legacy )
{
    uint32_t value = (uint32_t)xrif_header_get( header, offset, 2, legacy );
    return value <= INT16_MAX ? (int)value : (int)value - 65536;
}

/// Version-1 encoder metadata flags at byte 52. Zero preserves early v1 semantics.
enum
{
    header_auto        = 1,
    header_adaptive    = 2,
    header_mean_limit  = 4,
    header_single_mean = 8
};

xrif_error_t xrif_impl_write_header_sized( char *header, size_t capacity, xrif_context handle )
{
    if( header == NULL || handle == NULL )
        return XRIF_ERROR_NULLPTR;
    if( capacity < XRIF_HEADER_SIZE )
        return XRIF_ERROR_INSUFFICIENT_SIZE;
    xrif_geometry geometry;
    xrif_error_t  rv = xrif_geometry_get( handle, &geometry );
    if( rv != XRIF_NOERROR )
        return rv;
    if( handle->m_compressed_size > UINT64_MAX )
        return XRIF_ERROR_INVALID_SIZE;
    if( handle->m_difference_method < INT16_MIN || handle->m_difference_method > INT16_MAX ||
        handle->m_reorder_method < INT16_MIN || handle->m_reorder_method > INT16_MAX ||
        handle->m_compress_method < INT16_MIN || handle->m_compress_method > INT16_MAX )
        return XRIF_ERROR_INVALIDCONFIG;

    memset( header, 0, XRIF_HEADER_SIZE );
    memcpy( header, "xrif", 4 );
    xrif_header_put( header, 4, 4, XRIF_VERSION );
    xrif_header_put( header, 8, 4, XRIF_HEADER_SIZE );
    xrif_header_put( header, 12, 4, handle->m_width );
    xrif_header_put( header, 16, 4, handle->m_height );
    xrif_header_put( header, 20, 4, handle->m_depth );
    xrif_header_put( header, 24, 4, handle->m_frames );
    xrif_header_put( header, 28, 2, handle->m_type_code );
    xrif_header_put( header, 30, 2, (uint16_t)xrif_impl_difference_method( handle ) );
    xrif_header_put( header, 32, 2, (uint16_t)handle->m_reorder_method );
    xrif_header_put( header, 34, 2, (uint16_t)handle->m_compress_method );
    unsigned flags = handle->m_auto_selected ? header_auto : 0;
    if( handle->m_zlib_adaptive )
        flags |= header_adaptive;
    if( xrif_uses_mean( handle ) || handle->m_auto_selected || handle->m_mean_size != XRIF_MEAN_SIZE_DEFAULT )
    {
        flags |= header_mean_limit;
        xrif_header_put( header, 36, 4, handle->m_mean_size );
    }
    if( xrif_uses_mean( handle ) && handle->m_frames == 1 )
        flags |= header_single_mean;
    xrif_header_put( header, 52, 1, flags );
    xrif_header_put( header, 40, 8, handle->m_compressed_size );
    if( handle->m_compress_method == XRIF_COMPRESS_LZ4 )
        xrif_header_put( header, 48, 2, handle->m_lz4_acceleration );
    else if( handle->m_compress_method == XRIF_COMPRESS_LZ4HC )
        xrif_header_put( header, 48, 2, handle->m_lz4hc_level );
    else if( handle->m_compress_method == XRIF_COMPRESS_FASTLZ )
        xrif_header_put( header, 48, 2, handle->m_fastlz_level );
    else if( handle->m_compress_method == XRIF_COMPRESS_ZLIB )
    {
        xrif_header_put( header, 48, 1, handle->m_zlib_level );
        xrif_header_put( header, 49, 1, handle->m_zlib_strategy );
    }
    else if( handle->m_compress_method == XRIF_COMPRESS_ZSTD )
        xrif_header_put( header, 48, 4, (uint32_t)handle->m_zstd_level );
    return XRIF_NOERROR;
}

xrif_error_t xrif_impl_write_header( char *header, xrif_context handle )
{
    return xrif_impl_write_header_sized( header, XRIF_HEADER_SIZE, handle );
}

xrif_error_t
xrif_impl_read_header_sized( xrif_context handle, uint32_t *header_size, const char *header, size_t available )
{
    if( handle == NULL || header_size == NULL || header == NULL )
        return XRIF_ERROR_NULLPTR;
    if( available < 12 )
        return XRIF_ERROR_INSUFFICIENT_SIZE;
    if( memcmp( header, "xrif", 4 ) != 0 )
        return XRIF_ERROR_BADHEADER;
    uint64_t version = xrif_header_get( header, 4, 4, 0 );
    if( version > XRIF_VERSION )
        return XRIF_ERROR_WRONGVERSION;
    int      legacy = version == 0;
    uint32_t length = (uint32_t)xrif_header_get( header, 8, 4, legacy );
    if( length < ( legacy ? XRIF_HEADER_SIZE_V0 : XRIF_HEADER_SIZE ) )
        return XRIF_ERROR_BADHEADER;
    if( available < length )
        return XRIF_ERROR_INSUFFICIENT_SIZE;

    /* Stage metadata; failed parsing must not disturb buffers or codec contexts. */
    xrif_handle  parsed = *handle;
    xrif_error_t rv     = set_geometry( &parsed,
                                    (uint32_t)xrif_header_get( header, 12, 4, legacy ),
                                    (uint32_t)xrif_header_get( header, 16, 4, legacy ),
                                    (uint32_t)xrif_header_get( header, 20, 4, legacy ),
                                    (uint32_t)xrif_header_get( header, 24, 4, legacy ),
                                    (int)xrif_header_get( header, 28, 2, legacy ) );
    if( rv != XRIF_NOERROR )
        return rv;
    uint64_t compressed = xrif_header_get( header, legacy ? 36 : 40, legacy ? 4 : 8, legacy );
    if( compressed > SIZE_MAX )
        return XRIF_ERROR_INVALID_SIZE;
    parsed.m_compressed_size    = (size_t)compressed;
    parsed.m_default_difference = fixed_method;
    parsed.m_difference_method  = xrif_header_method( header, 30, legacy );
    parsed.m_reorder_method     = xrif_header_method( header, 32, legacy );
    parsed.m_compress_method    = xrif_header_method( header, 34, legacy );
    unsigned flags              = legacy ? 0 : (unsigned char)header[52];
    parsed.m_auto_selected      = !!( flags & header_auto );
    parsed.m_zlib_adaptive      = !!( flags & header_adaptive );
    parsed.m_mean_size =
        flags & header_mean_limit ? (uint32_t)xrif_header_get( header, 36, 4, 0 ) : XRIF_MEAN_SIZE_DEFAULT;
    if( flags & header_single_mean )
    {
        if( parsed.m_frames != 1 || ( parsed.m_difference_method != XRIF_DIFFERENCE_PIXELL &&
                                      parsed.m_difference_method != XRIF_DIFFERENCE_PAETH ) )
            return XRIF_ERROR_BADHEADER;
        parsed.m_difference_method =
            parsed.m_difference_method == XRIF_DIFFERENCE_PAETH ? XRIF_DIFFERENCE_MEAN_PAETH : XRIF_DIFFERENCE_MEAN;
    }
    size_t options = legacy ? 40 : 48;
    if( parsed.m_compress_method == XRIF_COMPRESS_LZ4 )
        parsed.m_lz4_acceleration = (int)xrif_header_get( header, options, 2, legacy );
    else if( parsed.m_compress_method == XRIF_COMPRESS_LZ4HC )
        parsed.m_lz4hc_level = (int)xrif_header_get( header, options, 2, legacy );
    else if( parsed.m_compress_method == XRIF_COMPRESS_FASTLZ )
        parsed.m_fastlz_level = (int)xrif_header_get( header, options, 2, legacy );
    else if( parsed.m_compress_method == XRIF_COMPRESS_ZLIB )
    {
        parsed.m_zlib_level    = (unsigned char)header[options];
        parsed.m_zlib_strategy = (unsigned char)header[options + 1];
    }
    else if( parsed.m_compress_method == XRIF_COMPRESS_ZSTD )
    {
        uint64_t value      = xrif_header_get( header, options, 4, legacy );
        parsed.m_zstd_level = value <= INT32_MAX ? (int32_t)value : (int32_t)( (int64_t)value - INT64_C( 4294967296 ) );
    }
#if XRIF_HAVE_ZLIB
    parsed.m_zlib_bound = (xrif_zlib_bound){ 0 };
#endif
    *handle      = parsed;
    *header_size = length;
    return XRIF_NOERROR;
}

xrif_error_t xrif_impl_read_header( xrif_context handle, uint32_t *header_size, char *header )
{
    /* The historical API has no capacity; callers must provide a complete header. */
    return xrif_impl_read_header_sized( handle, header_size, header, SIZE_MAX );
}

/// Record wall-clock timestamps on both POSIX and native Windows builds.
static void record_time( struct timespec *timestamp )
{
#if defined( _MSC_VER )
    timespec_get( timestamp, TIME_UTC );
#else
    clock_gettime( CLOCK_REALTIME, timestamp );
#endif
}

/// Check for a temporal series supported by the combined transforms.
static int previous_16( xrif_context handle )
{
    return integer_16( handle ) && handle->m_frames > 1 && handle->m_difference_method == XRIF_DIFFERENCE_PREVIOUS;
}

/// The combined kernel accesses native bitpack words one byte at a time in little-endian order.
static int combined_bitpack( xrif_context handle )
{
    const uint16_t one = 1;
    return handle->m_reorder_method == XRIF_REORDER_BITPACK && *(const unsigned char *)&one &&
           ( ( integer_16( handle ) && xrif_uses_mean( handle ) && handle->m_frames > 1 &&
               ( handle->m_raw_size / handle->m_frames ) % 16 == 0 ) ||
             previous_16( handle ) ||
             ( integer_16( handle ) && ( handle->m_difference_method == XRIF_DIFFERENCE_PIXELL ||
                                         handle->m_difference_method == XRIF_DIFFERENCE_NONE ) ) );
}

/// Encode a cube with the configured predictor or select one from its raw samples.
/** With automatic selection the caller must restore the prior method on failure.
 * \copydetails xrif_impl_encode
 */
static xrif_error_t encode( xrif_context handle, int automatic )
{
    xrif_geometry geometry;
    xrif_error_t  size_rv = xrif_validate_raw( handle, &geometry, 0 );
    if( size_rv != XRIF_NOERROR )
        return size_rv;

    if( handle->m_compress_method == XRIF_COMPRESS_RICE &&
        ( automatic || handle->m_difference_method != XRIF_DIFFERENCE_NONE ||
          handle->m_reorder_method != XRIF_REORDER_NONE ) )
        return XRIF_ERROR_INVALIDCONFIG;
    if( !integer_16( handle ) &&
        ( handle->m_compress_method == XRIF_COMPRESS_RICE || ( automatic && !xrif_wide_integer( handle ) ) ) )
        return XRIF_ERROR_INVALID_TYPE;

    xrif_error_t rv;
    if( xrif_impl_min_compressed_size( handle ) == 0 )
        return XRIF_ERROR_INVALID_SIZE;

    record_time( &handle->m_ts_difference_start );
    if( automatic )
        handle->m_difference_method = xrif_choose_predictor( handle, geometry.m_plane_pixels, geometry.m_frame_pixels );

    if( handle->m_compress_method == XRIF_COMPRESS_RICE )
    {
        handle->m_ts_reorder_start = handle->m_ts_compress_start = handle->m_ts_difference_start;
        rv                                                       = xrif_rice_transfer( handle, 0, 1 );
        if( rv != XRIF_NOERROR )
            return rv;
        record_time( &handle->m_ts_compress_done );
    }
    else if( handle->m_difference_method == XRIF_DIFFERENCE_NONE && handle->m_reorder_method == XRIF_REORDER_NONE &&
             handle->m_compress_method == XRIF_COMPRESS_NONE )
    {
        //Set compressed size.
        if( !handle->m_compress_on_raw )
        {
            if( handle->m_compressed_buffer == NULL )
                return XRIF_ERROR_NOT_SETUP;
            if( handle->m_compressed_buffer_size < geometry.m_raw_bytes )
                return XRIF_ERROR_INSUFFICIENT_SIZE;
            memmove( handle->m_compressed_buffer, handle->m_raw_buffer, geometry.m_raw_bytes );
        }
        handle->m_compressed_size = geometry.m_raw_bytes;

        if( handle->m_calc_performance )
        {
            //So that we have some non-inifinities in the performance metrics.
            record_time( &handle->m_ts_reorder_start );
            record_time( &handle->m_ts_compress_start );
            record_time( &handle->m_ts_compress_done );
        }

        //but otherwise do nothing.
    }
   else
   {
       // Separate output must retain the differenced pixels in the raw buffer.
       const int bytepack = handle->m_reorder_method == XRIF_REORDER_BYTEPACK ||
                            handle->m_reorder_method == XRIF_REORDER_BYTEPACK_RENIBBLE;
       if( handle->m_compress_on_raw && ( combined_bitpack( handle ) || ( bytepack && previous_16( handle ) ) ) )
       {
           // Charge the combined operation to reorder, with no separate difference interval.
           handle->m_ts_reorder_start = handle->m_ts_difference_start;
           if( xrif_uses_mean( handle ) )
               rv = xrif_mean_transform( handle, 0, 1 );
           else if( handle->m_reorder_method == XRIF_REORDER_BITPACK )
               rv = xrif_bitpack_predict( handle, 0 );
           else if( handle->m_reorder_method == XRIF_REORDER_BYTEPACK )
               rv = xrif_pack_previous_bytepack( handle );
           else
               rv = xrif_pack_previous_renibble( handle );
       }
       else
       {
           rv = xrif_impl_difference( handle );
           if( rv != XRIF_NOERROR )
           {
               XRIF_ERROR_PRINT( "xrif_encode", "error in xrif_difference" );
               return rv;
           }
           record_time( &handle->m_ts_reorder_start );
           rv = xrif_impl_reorder( handle );
       }

       if( rv != XRIF_NOERROR )
       {
           XRIF_ERROR_PRINT( "xrif_encode", "error in xrif_reorder" );
           return rv;
       }

       record_time( &handle->m_ts_compress_start );

       rv = xrif_impl_compress( handle );

       if( rv != XRIF_NOERROR )
       {
           XRIF_ERROR_PRINT( "xrif_encode", "error in xrif_compress" );
           return rv;
       }

       record_time( &handle->m_ts_compress_done );
   }
   
   if(handle->m_calc_performance)
   {
       handle->m_compression_ratio = xrif_impl_calc_compression_ratio( handle );
       handle->m_encode_time       = xrif_impl_calc_encode_time( handle );
       handle->m_encode_rate       = xrif_impl_calc_encode_rate( handle );
       handle->m_difference_time   = xrif_impl_calc_difference_time( handle );
       handle->m_difference_rate   = xrif_impl_calc_difference_rate( handle );
       handle->m_reorder_time      = xrif_impl_calc_reorder_time( handle );
       handle->m_reorder_rate      = xrif_impl_calc_reorder_rate( handle );
       handle->m_compress_time     = xrif_impl_calc_compress_time( handle );
       handle->m_compress_rate     = xrif_impl_calc_compress_rate( handle );
   }
   
   return XRIF_NOERROR;
}

/// Encode a cube with the configured transforms.
/** The caller must hold exclusive context access. See \ref xrif_transform_buffers for byte
 * capacities and partial progress on error. No image buffers change ownership.
 *
 * \returns \ref XRIF_NOERROR on success.
 * \returns \ref XRIF_ERROR_NULLPTR if the context is null.
 * \returns \ref XRIF_ERROR_NOT_SETUP for missing dimensions or required buffers.
 * \returns \ref XRIF_ERROR_INVALID_SIZE for inconsistent geometry, overlapping bit planes or a codec size limit.
 * \returns \ref XRIF_ERROR_INVALID_TYPE for an unsupported sample type.
 * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if a required buffer has too few bytes.
 * \returns \ref XRIF_ERROR_NOTIMPL for an unavailable transform or codec.
 * \returns \ref XRIF_ERROR_INVALIDCONFIG for an invalid codec configuration or compression direction.
 * \returns \ref XRIF_ERROR_FAILURE when the compressor fails to produce a payload.
 * \returns \ref XRIF_ERROR_LIBERR if the zlib stream operation fails.
 *
 * \ingroup xrif_encode_decode
 */
xrif_error_t xrif_impl_encode( xrif_context handle )
{
    xrif_error_t rv = encode( handle, 0 );
    if( rv == XRIF_NOERROR )
        handle->m_auto_selected = 0;
    return rv;
}

/// Select a predictor and encode an integer cube.
/** Requires INT16 or UINT16 samples. Restore the configured predictor on failure.
 * \copydetails xrif_impl_encode
 *
 * \ingroup xrif_encode_decode
 */
xrif_error_t xrif_impl_encode_auto( xrif_context handle )
{
    if( !handle )
        return XRIF_ERROR_NULLPTR;
    int          original = handle->m_difference_method;
    xrif_error_t rv       = encode( handle, 1 );
    if( rv != XRIF_NOERROR )
        handle->m_difference_method = original;
    else
    {
        handle->m_default_difference = fixed_method;
        handle->m_auto_selected      = 1;
    }
    return rv;
}

xrif_error_t xrif_impl_decode( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  size_rv = xrif_validate_raw( handle, &geometry, 0 );
    if( size_rv != XRIF_NOERROR )
        return size_rv;

    if( handle == NULL )
    {
        XRIF_ERROR_PRINT( "xrif_encode", "can not use a null pointer" );
        return XRIF_ERROR_NULLPTR;
    }
   
   xrif_error_t rv;

   record_time( &handle->m_ts_decompress_start );

   if( handle->m_compress_method == XRIF_COMPRESS_RICE )
   {
       rv = xrif_rice_transfer( handle, 1, 1 );
       if( rv != XRIF_NOERROR )
           return rv;
       record_time( &handle->m_ts_unreorder_start );
       handle->m_ts_undifference_start = handle->m_ts_undifference_done = handle->m_ts_unreorder_start;
   }
   else if( handle->m_difference_method == XRIF_DIFFERENCE_NONE && handle->m_reorder_method == XRIF_REORDER_NONE &&
            handle->m_compress_method == XRIF_COMPRESS_NONE )
   {
       if( handle->m_compressed_size != geometry.m_raw_bytes )
           return XRIF_ERROR_INVALID_SIZE;
       if( !handle->m_compress_on_raw )
       {
           if( handle->m_compressed_buffer == NULL )
               return XRIF_ERROR_NOT_SETUP;
           if( handle->m_compressed_buffer_size < geometry.m_raw_bytes )
               return XRIF_ERROR_INSUFFICIENT_SIZE;
           memmove( handle->m_raw_buffer, handle->m_compressed_buffer, geometry.m_raw_bytes );
       }

      if(handle->m_calc_performance)
      {
         //So that we have some non-inifinities in the performance metrics.
         record_time( &handle->m_ts_unreorder_start );
         record_time( &handle->m_ts_undifference_start );
         record_time( &handle->m_ts_undifference_done );
      }
      
      //but otherwise do nothing.
   }
   else
   {
       rv = xrif_impl_decompress( handle );

       if( rv != XRIF_NOERROR )
       {
           fprintf( stderr, "xrif_decode: error returned by xrif_decompress\n" );
           return rv;
       }
       record_time( &handle->m_ts_unreorder_start );

       const int combined = combined_bitpack( handle );
       if( combined && xrif_uses_mean( handle ) )
           rv = xrif_mean_transform( handle, 1, 1 );
       else
           rv = combined ? xrif_bitpack_predict( handle, 1 ) : xrif_impl_unreorder( handle );
       if( rv != XRIF_NOERROR )
       {
           fprintf( stderr, "xrif_decode: error returned by xrif_unreorder\n" );
           return rv;
       }
       record_time( &handle->m_ts_undifference_start );
       if( combined )
       {
           // The combined inverse finishes reconstruction during unreordering.
           handle->m_ts_undifference_done = handle->m_ts_undifference_start;
       }
       else
       {
           rv = xrif_impl_undifference( handle );
           if( rv != XRIF_NOERROR )
           {
               fprintf( stderr, "xrif_decode: error returned by xrif_undifference\n" );
               return rv;
           }
           record_time( &handle->m_ts_undifference_done );
       }
   }

   if( handle->m_calc_performance )
   {
       handle->m_decode_time       = xrif_impl_calc_decode_time( handle );
       handle->m_decode_rate       = xrif_impl_calc_decode_rate( handle );
       handle->m_decompress_time   = xrif_impl_calc_decompress_time( handle );
       handle->m_decompress_rate   = xrif_impl_calc_decompress_rate( handle );
       handle->m_unreorder_time    = xrif_impl_calc_unreorder_time( handle );
       handle->m_unreorder_rate    = xrif_impl_calc_unreorder_rate( handle );
       handle->m_undifference_time = xrif_impl_calc_undifference_time( handle );
       handle->m_undifference_rate = xrif_impl_calc_undifference_rate( handle );
   }

   return XRIF_NOERROR;
}

xrif_error_t xrif_impl_difference( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  size_rv = xrif_validate_raw( handle, &geometry, 0 );
    if( size_rv != XRIF_NOERROR )
        return size_rv;

    if( handle == NULL )
    {
        XRIF_ERROR_PRINT( "xrif_difference", "can not use a null pointer" );
        return XRIF_ERROR_NULLPTR;
    }

    switch( handle->m_difference_method )
    {
    case XRIF_DIFFERENCE_NONE:
        return XRIF_NOERROR;
    case XRIF_DIFFERENCE_PREVIOUS0:
        return xrif_impl_difference_previous0( handle );
    case 0: // Historical default in older streams.
    case XRIF_DIFFERENCE_PREVIOUS:
        return xrif_impl_difference_previous( handle );
    case XRIF_DIFFERENCE_PAETH:
        return xrif_paeth_transform( handle, 0 );
    case XRIF_DIFFERENCE_MEAN_PAETH:
    case XRIF_DIFFERENCE_MEAN:
        return xrif_impl_difference_mean( handle );
    case XRIF_DIFFERENCE_FIRST:
        return xrif_impl_difference_first( handle );
    case XRIF_DIFFERENCE_PIXEL0:
        return xrif_impl_difference_pixel0( handle );
    case XRIF_DIFFERENCE_PIXELL:
        return xrif_impl_difference_pixelL( handle );
    case XRIF_DIFFERENCE_TIMESPEC:
        return xrif_timespec_transform( handle, 0 );
    default:
        return XRIF_ERROR_NOTIMPL;
    }
}

xrif_error_t xrif_impl_undifference( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  size_rv = xrif_validate_raw( handle, &geometry, 0 );
    if( size_rv != XRIF_NOERROR )
        return size_rv;

    if( handle == NULL )
    {
        XRIF_ERROR_PRINT( "xrif_undifference", "can not use a null pointer" );
        return XRIF_ERROR_NULLPTR;
    }

    switch( handle->m_difference_method )
    {
    case XRIF_DIFFERENCE_NONE:
        return XRIF_NOERROR;
    case XRIF_DIFFERENCE_PREVIOUS0:
        return xrif_impl_undifference_previous0( handle );
    case 0: // Historical default in older streams.
    case XRIF_DIFFERENCE_PREVIOUS:
        return xrif_impl_undifference_previous( handle );
    case XRIF_DIFFERENCE_PAETH:
        return xrif_paeth_transform( handle, 1 );
    case XRIF_DIFFERENCE_MEAN_PAETH:
    case XRIF_DIFFERENCE_MEAN:
        return xrif_impl_undifference_mean( handle );
    case XRIF_DIFFERENCE_FIRST:
        return xrif_impl_undifference_first( handle );
    case XRIF_DIFFERENCE_PIXEL0:
        return xrif_impl_undifference_pixel0( handle );
    case XRIF_DIFFERENCE_PIXELL:
        return xrif_impl_undifference_pixelL( handle );
    case XRIF_DIFFERENCE_TIMESPEC:
        return xrif_timespec_transform( handle, 1 );
    default:
        return XRIF_ERROR_NOTIMPL;
    }
}

xrif_error_t xrif_impl_reorder( xrif_context handle )
{
    if( handle == NULL )
        return XRIF_ERROR_NULLPTR;

    int method = handle->m_reorder_method;

    if( method == 0 )
        method = XRIF_REORDER_DEFAULT;

    switch( method )
    {
    case XRIF_REORDER_NONE:
        return xrif_impl_reorder_none( handle );
    case XRIF_REORDER_BYTEPACK:
        return xrif_impl_reorder_bytepack( handle );
    case XRIF_REORDER_BYTEPACK_RENIBBLE:
        return xrif_impl_reorder_bytepack_renibble( handle );
    case XRIF_REORDER_BITPACK:
        return xrif_impl_reorder_bitpack( handle );
    default:
        return XRIF_ERROR_NOTIMPL;
    }
}

xrif_error_t xrif_impl_unreorder( xrif_context handle )
{
    if( handle == NULL )
        return XRIF_ERROR_NULLPTR;

    int method = handle->m_reorder_method;

    if( method == 0 )
        method = XRIF_REORDER_DEFAULT;

    switch( method )
    {
    case XRIF_REORDER_NONE:
        return xrif_impl_unreorder_none( handle );
    case XRIF_REORDER_BYTEPACK:
        return xrif_impl_unreorder_bytepack( handle );
    case XRIF_REORDER_BYTEPACK_RENIBBLE:
        return xrif_impl_unreorder_bytepack_renibble( handle );
    case XRIF_REORDER_BITPACK:
        return xrif_impl_unreorder_bitpack( handle );
    default:
        return XRIF_ERROR_NOTIMPL;
    }
}

/// Perform no re-ordering, simply copy raw to reordered.
xrif_error_t xrif_impl_reorder_none( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  rv = xrif_validate_reorder( handle, &geometry, 0, XRIF_REORDER_NONE );
    if( rv != XRIF_NOERROR )
        return rv;
    size_t npix = geometry.m_total_pixels;

    memcpy( handle->m_reordered_buffer, handle->m_raw_buffer, npix * handle->m_data_size );

    //Zero the rest of the reordered buffer.
    if( handle->m_reordered_buffer_size > npix * handle->m_data_size )
    {
        memset( handle->m_reordered_buffer + npix * handle->m_data_size,
                0,
                handle->m_reordered_buffer_size - npix * handle->m_data_size );
    }
   
   return XRIF_NOERROR;
}

//--------------------------------------------------------------------
//  none unreodering
//--------------------------------------------------------------------

/// Perform no unreordering, simply copy reordered to raw.
xrif_error_t xrif_impl_unreorder_none( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  rv = xrif_validate_reorder( handle, &geometry, 0, XRIF_REORDER_NONE );
    if( rv != XRIF_NOERROR )
        return rv;
    size_t npix = geometry.m_total_pixels;

    memcpy( handle->m_raw_buffer, handle->m_reordered_buffer, npix * handle->m_data_size );

    //Zero the rest of the raw buffer.
    if( handle->m_raw_buffer_size > npix * handle->m_data_size )
    {
        memset( handle->m_raw_buffer + npix * handle->m_data_size,
                0,
                handle->m_raw_buffer_size - npix * handle->m_data_size );
    }
   
   return XRIF_NOERROR;

}//xrif_error_t xrif_unreorder_none( xrif_t handle )

//==========================================================
//             Compression
//==========================================================

// Dispatch compression based on method
xrif_error_t xrif_impl_compress( xrif_context handle )
{
   if(handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_compress", "can not use a null pointer");
      return XRIF_ERROR_NULLPTR;
   }

   int method = handle->m_compress_method;
   
   if(method == 0) method = XRIF_COMPRESS_DEFAULT;
   
   switch( method )
   {
      case XRIF_COMPRESS_NONE:
          return xrif_impl_compress_none( handle );
      case XRIF_COMPRESS_LZ4:
          return xrif_impl_compress_lz4( handle );
      case XRIF_COMPRESS_LZ4HC:
          return xrif_impl_compress_lz4hc( handle );
      case XRIF_COMPRESS_FASTLZ:
          return xrif_impl_compress_fastlz( handle );
      case XRIF_COMPRESS_ZLIB:
          return xrif_impl_compress_zlib( handle );
      case XRIF_COMPRESS_ZSTD:
          return xrif_impl_compress_zstd( handle );
      case XRIF_COMPRESS_HYBRID:
          return xrif_hybrid_transfer( handle, 0 );
#if XRIF_HAVE_XZ
      case XRIF_COMPRESS_XZ:
          return xrif_xz_transfer( handle, 0 );
#endif
      case XRIF_COMPRESS_RICE:
          return xrif_rice_transfer( handle, 0, 0 );
      default:
         XRIF_ERROR_PRINT("xrif_compress", "unknown compression method");
         return XRIF_ERROR_NOTIMPL;
   }
      
} //xrif_error_t xrif_compress( xrif_t handle )

// Dispatch decompression based on method
xrif_error_t xrif_impl_decompress( xrif_context handle )
{
   if(handle == NULL)
   {
      XRIF_ERROR_PRINT("xrif_decompress", "can not use a null pointer");
      return XRIF_ERROR_NULLPTR;
   }

   int method = handle->m_compress_method;
   
   if(method == 0) method = XRIF_COMPRESS_DEFAULT;
   
   switch( method )
   {
      case XRIF_COMPRESS_NONE:
          return xrif_impl_decompress_none( handle );
      case XRIF_COMPRESS_LZ4:
          return xrif_impl_decompress_lz4( handle );
      case XRIF_COMPRESS_LZ4HC:
          return xrif_impl_decompress_lz4hc( handle );
      case XRIF_COMPRESS_FASTLZ:
          return xrif_impl_decompress_fastlz( handle );
      case XRIF_COMPRESS_ZLIB:
          return xrif_impl_decompress_zlib( handle );
      case XRIF_COMPRESS_ZSTD:
          return xrif_impl_decompress_zstd( handle );
      case XRIF_COMPRESS_HYBRID:
          return xrif_hybrid_transfer( handle, 1 );
#if XRIF_HAVE_XZ
      case XRIF_COMPRESS_XZ:
          return xrif_xz_transfer( handle, 1 );
#endif
      case XRIF_COMPRESS_RICE:
          return xrif_rice_transfer( handle, 1, 0 );
      default:
         XRIF_ERROR_PRINT("xrif_decompress", "unknown compression method");
         return XRIF_ERROR_NOTIMPL;
   }
      
} //xrif_error_t xrif_decompress( xrif_t handle )

xrif_error_t xrif_impl_compress_none( xrif_context handle )
{
    size_t       bytes = xrif_impl_min_reordered_size( handle );
    xrif_error_t rv    = xrif_validate_codec( handle, bytes, bytes, 0 );
    if( rv != XRIF_NOERROR )
        return rv;
    char *buffer = handle->m_compress_on_raw ? handle->m_raw_buffer : handle->m_compressed_buffer;
    memcpy( buffer, handle->m_reordered_buffer, bytes );
    handle->m_compressed_size = bytes;
    return XRIF_NOERROR;
} //xrif_error_t xrif_compress_none( xrif_t handle )

xrif_error_t xrif_impl_decompress_none( xrif_context handle )
{
    size_t       bytes = xrif_impl_min_reordered_size( handle );
    xrif_error_t rv    = xrif_validate_codec( handle, bytes, 0, 1 );
    if( rv != XRIF_NOERROR )
        return rv;
    if( handle->m_compressed_size != bytes )
        return XRIF_ERROR_INVALID_SIZE;
    char *buffer = handle->m_compress_on_raw ? handle->m_raw_buffer : handle->m_compressed_buffer;
    memcpy( handle->m_reordered_buffer, buffer, bytes );
    return XRIF_NOERROR;
} //xrif_error_t xrif_decompress_none( xrif_t handle )

//==========================================================
//             Performance
//==========================================================

xrif_error_t xrif_impl_set_calc_performance( xrif_context handle, unsigned char enabled )
{
    if( handle == NULL )
        return XRIF_ERROR_NULLPTR;
    handle->m_calc_performance = enabled != 0;
    return XRIF_NOERROR;
}

unsigned char xrif_impl_calc_performance( xrif_context handle )
{
    return handle ? handle->m_calc_performance : 0;
}

double xrif_impl_compression_ratio( xrif_context handle )
{
    return handle ? handle->m_compression_ratio : 0.0;
}

double xrif_impl_encode_time( xrif_context handle )
{
    return handle ? handle->m_encode_time : 0.0;
}

double xrif_impl_encode_rate( xrif_context handle )
{
    return handle ? handle->m_encode_rate : 0.0;
}

double xrif_impl_difference_time( xrif_context handle )
{
    return handle ? handle->m_difference_time : 0.0;
}

double xrif_impl_difference_rate( xrif_context handle )
{
    return handle ? handle->m_difference_rate : 0.0;
}

double xrif_impl_reorder_time( xrif_context handle )
{
    return handle ? handle->m_reorder_time : 0.0;
}

double xrif_impl_reorder_rate( xrif_context handle )
{
    return handle ? handle->m_reorder_rate : 0.0;
}

double xrif_impl_compress_time( xrif_context handle )
{
    return handle ? handle->m_compress_time : 0.0;
}

double xrif_impl_compress_rate( xrif_context handle )
{
    return handle ? handle->m_compress_rate : 0.0;
}

double xrif_impl_decode_time( xrif_context handle )
{
    return handle ? handle->m_decode_time : 0.0;
}

double xrif_impl_decode_rate( xrif_context handle )
{
    return handle ? handle->m_decode_rate : 0.0;
}

double xrif_impl_decompress_time( xrif_context handle )
{
    return handle ? handle->m_decompress_time : 0.0;
}

double xrif_impl_decompress_rate( xrif_context handle )
{
    return handle ? handle->m_decompress_rate : 0.0;
}

double xrif_impl_unreorder_time( xrif_context handle )
{
    return handle ? handle->m_unreorder_time : 0.0;
}

double xrif_impl_unreorder_rate( xrif_context handle )
{
    return handle ? handle->m_unreorder_rate : 0.0;
}

double xrif_impl_undifference_time( xrif_context handle )
{
    return handle ? handle->m_undifference_time : 0.0;
}

double xrif_impl_undifference_rate( xrif_context handle )
{
    return handle ? handle->m_undifference_rate : 0.0;
}

struct timespec xrif_impl_ts_difference_start( xrif_context handle )
{
    return handle ? handle->m_ts_difference_start : (struct timespec){ 0 };
}

struct timespec xrif_impl_ts_reorder_start( xrif_context handle )
{
    return handle ? handle->m_ts_reorder_start : (struct timespec){ 0 };
}

struct timespec xrif_impl_ts_compress_start( xrif_context handle )
{
    return handle ? handle->m_ts_compress_start : (struct timespec){ 0 };
}

struct timespec xrif_impl_ts_compress_done( xrif_context handle )
{
    return handle ? handle->m_ts_compress_done : (struct timespec){ 0 };
}

struct timespec xrif_impl_ts_decompress_start( xrif_context handle )
{
    return handle ? handle->m_ts_decompress_start : (struct timespec){ 0 };
}

struct timespec xrif_impl_ts_unreorder_start( xrif_context handle )
{
    return handle ? handle->m_ts_unreorder_start : (struct timespec){ 0 };
}

struct timespec xrif_impl_ts_undifference_start( xrif_context handle )
{
    return handle ? handle->m_ts_undifference_start : (struct timespec){ 0 };
}

struct timespec xrif_impl_ts_undifference_done( xrif_context handle )
{
    return handle ? handle->m_ts_undifference_done : (struct timespec){ 0 };
}

double xrif_impl_calc_compression_ratio( xrif_context handle )
{
    if( handle == NULL || handle->m_raw_size == 0 )
        return 0.0;
    return (double)handle->m_compressed_size / (double)handle->m_raw_size;
}

/// CLOCK_REALTIME can move backwards. Only positive intervals represent elapsed time.
static double xrif_elapsed( struct timespec *end, struct timespec *start )
{
    double seconds = xrif_ts_difference( end, start );
    return seconds > 0.0 ? seconds : 0.0;
}

/// A stage can start and finish within a single clock tick.
static double xrif_rate( xrif_context handle, double seconds )
{
    if( handle == NULL || seconds <= 0.0 )
        return 0.0;
    return (double)handle->m_raw_size / seconds;
}

double xrif_impl_calc_encode_time( xrif_context handle )
{
    if( handle == NULL )
        return 0.0;
    return xrif_elapsed( &handle->m_ts_compress_done, &handle->m_ts_difference_start );
}

double xrif_impl_calc_encode_rate( xrif_context handle )
{
    return xrif_rate( handle, xrif_impl_calc_encode_time( handle ) );
}

double xrif_impl_calc_difference_time( xrif_context handle )
{
    if( handle == NULL )
        return 0.0;
    return xrif_elapsed( &handle->m_ts_reorder_start, &handle->m_ts_difference_start );
}

double xrif_impl_calc_difference_rate( xrif_context handle )
{
    return xrif_rate( handle, xrif_impl_calc_difference_time( handle ) );
}

double xrif_impl_calc_reorder_time( xrif_context handle )
{
    if( handle == NULL )
        return 0.0;
    return xrif_elapsed( &handle->m_ts_compress_start, &handle->m_ts_reorder_start );
}

double xrif_impl_calc_reorder_rate( xrif_context handle )
{
    return xrif_rate( handle, xrif_impl_calc_reorder_time( handle ) );
}

double xrif_impl_calc_compress_time( xrif_context handle )
{
    if( handle == NULL )
        return 0.0;
    return xrif_elapsed( &handle->m_ts_compress_done, &handle->m_ts_compress_start );
}

double xrif_impl_calc_compress_rate( xrif_context handle )
{
    return xrif_rate( handle, xrif_impl_calc_compress_time( handle ) );
}

double xrif_impl_calc_decode_time( xrif_context handle )
{
    if( handle == NULL )
        return 0.0;
    return xrif_elapsed( &handle->m_ts_undifference_done, &handle->m_ts_decompress_start );
}

double xrif_impl_calc_decode_rate( xrif_context handle )
{
    return xrif_rate( handle, xrif_impl_calc_decode_time( handle ) );
}

double xrif_impl_calc_undifference_time( xrif_context handle )
{
    if( handle == NULL )
        return 0.0;
    return xrif_elapsed( &handle->m_ts_undifference_done, &handle->m_ts_undifference_start );
}

double xrif_impl_calc_undifference_rate( xrif_context handle )
{
    return xrif_rate( handle, xrif_impl_calc_undifference_time( handle ) );
}

double xrif_impl_calc_unreorder_time( xrif_context handle )
{
    if( handle == NULL )
        return 0.0;
    return xrif_elapsed( &handle->m_ts_undifference_start, &handle->m_ts_unreorder_start );
}

double xrif_impl_calc_unreorder_rate( xrif_context handle )
{
    return xrif_rate( handle, xrif_impl_calc_unreorder_time( handle ) );
}

double xrif_impl_calc_decompress_time( xrif_context handle )
{
    if( handle == NULL )
        return 0.0;
    return xrif_elapsed( &handle->m_ts_unreorder_start, &handle->m_ts_decompress_start );
}

double xrif_impl_calc_decompress_rate( xrif_context handle )
{
    return xrif_rate( handle, xrif_impl_calc_decompress_time( handle ) );
}

XRIF_EXPORT size_t xrif_typesize( xrif_int_t type_code )
{
   switch( type_code )
   {
      case XRIF_TYPECODE_UINT8:
         return sizeof(uint8_t);
      case XRIF_TYPECODE_INT8:
         return sizeof(int8_t);
      case XRIF_TYPECODE_UINT16:
         return sizeof(uint16_t);
      case XRIF_TYPECODE_INT16:
         return sizeof(int16_t);
      case XRIF_TYPECODE_UINT32:
         return sizeof(uint32_t);
      case XRIF_TYPECODE_INT32:
         return sizeof(int32_t);
      case XRIF_TYPECODE_UINT64:
         return sizeof(uint64_t);
      case XRIF_TYPECODE_INT64:
         return sizeof(int64_t);
      case XRIF_TYPECODE_HALF:
         return sizeof(uint16_t);
      case XRIF_TYPECODE_FLOAT:
         return sizeof(float);
      case XRIF_TYPECODE_DOUBLE:
         return sizeof(double);
      case XRIF_TYPECODE_COMPLEX_FLOAT:
         return sizeof(float[2]);
      case XRIF_TYPECODE_COMPLEX_DOUBLE:
         return sizeof(double[2]);
      default:
         return 0;
   }
}

XRIF_EXPORT double xrif_ts_difference( struct timespec *ts1, struct timespec *ts0 )
{
    if( ts1 == NULL || ts0 == NULL || ts1->tv_nsec < 0 || ts1->tv_nsec >= 1000000000L || ts0->tv_nsec < 0 ||
        ts0->tv_nsec >= 1000000000L )
        return 0.0;

    /* Adding fractional seconds to epoch seconds first loses short stage durations. */
    return ( (double)ts1->tv_sec - (double)ts0->tv_sec ) + ( (double)ts1->tv_nsec - (double)ts0->tv_nsec ) / 1e9;
}

XRIF_EXPORT const char *xrif_difference_method_string( int diff_method )
{
   switch(diff_method)
   {
      case XRIF_DIFFERENCE_NONE:
         return "none";
      case XRIF_DIFFERENCE_PREVIOUS0:
         return "previous";
      case XRIF_DIFFERENCE_FIRST:
         return "first";
      case XRIF_DIFFERENCE_MEAN:
         return "mean";
      case XRIF_DIFFERENCE_PAETH:
          return "paeth";
      case XRIF_DIFFERENCE_MEAN_PAETH:
          return "mean-paeth";
      case XRIF_DIFFERENCE_TIMESPEC:
          return "timespec";
      case XRIF_DIFFERENCE_PREVIOUS:
         return "previous";
      case XRIF_DIFFERENCE_PIXEL0:
          return "pixel0";
      case XRIF_DIFFERENCE_PIXELL:
         return "pixell";
      default:
         return "unknown";
   }
}

XRIF_EXPORT const char *xrif_reorder_method_string( int reorder_method )
{
   switch(reorder_method)
   {
      case XRIF_REORDER_NONE:
         return "none";
      case XRIF_REORDER_BYTEPACK:
         return "bytepack";
      case XRIF_REORDER_BYTEPACK_RENIBBLE:
         return "bytepack w/ renibble";
      case XRIF_REORDER_BITPACK:
         return "bitpack";
      default:
         return "unknown";
   }
}

XRIF_EXPORT const char *xrif_compress_method_string( int compress_method )
{
   switch(compress_method)
   {
      case XRIF_COMPRESS_NONE:
         return "none";
      case XRIF_COMPRESS_LZ4:
         return "LZ4";
      case XRIF_COMPRESS_LZ4HC:
          return "LZ4HC";
      case XRIF_COMPRESS_FASTLZ:
          return "FastLZ";
      case XRIF_COMPRESS_ZLIB:
          return "zlib";
      case XRIF_COMPRESS_ZSTD:
          return "zstd";
      case XRIF_COMPRESS_HYBRID:
          return "hybrid";
      case XRIF_COMPRESS_RICE:
         return "Rice";
      case XRIF_COMPRESS_XZ:
          return "XZ";
      default:
         return "unknown";
   }
}
