/** \file xrif_reorder_bytepack.c
  * \brief Implementation of xrif bytepack reordering
  *
  * \author Jared R. Males (jaredmales@gmail.com)
  *
  * \ingroup xrif_files
  */

/* This file is part of the xrif library.

Copyright (c) 2021 The Arizona Board of Regents on behalf of The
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

//--------------------------------------------------------------------
//  bytepack reordering
//--------------------------------------------------------------------

/// Perform bytepack reordering for one 16-bit sample.
/** The two bytes are supplied in native order and use the standalone transform's signed-byte correction. */
static inline void pack_bytes( char *low, char *high, size_t i, char first, char second )
{
    int_fast8_t lo = first;
    int_fast8_t hi = second;
    if( lo < 0 )
    {
        if( hi == -1 )
            hi = 0;
        else if( hi == 0 )
            hi = -1;
    }
    low[i]  = lo;
    high[i] = hi;
}

/// Perform bytepack reordering for one 16-bit difference.
/** Split the modulo-65536 difference in the same byte order as the raw buffer. */
static inline void pack_delta( char *low, char *high, size_t i, uint16_t delta )
{
    const uint16_t one = 1;
    if( *(const unsigned char *)&one )
        pack_bytes( low, high, i, (char)delta, (char)( delta >> 8 ) );
    else
        pack_bytes( low, high, i, (char)( delta >> 8 ), (char)delta );
}

xrif_error_t xrif_pack_previous_bytepack( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  rv = xrif_validate_reorder( handle, &geometry, 2, XRIF_REORDER_BYTEPACK );
    if( rv != XRIF_NOERROR )
        return rv;

    const uint16_t *raw   = (const uint16_t *)handle->m_raw_buffer;
    char           *low   = handle->m_reordered_buffer;
    char           *high  = low + geometry.m_total_pixels;
    const size_t    width = handle->m_width;
    const size_t    frame = geometry.m_frame_pixels;

#ifndef XRIF_NO_OMP
    #pragma omp parallel if( handle->m_omp_parallel > 0 )
#endif
    {
#ifndef XRIF_NO_OMP
    #pragma omp for schedule( static ) nowait
#endif
        // The first pixel of each plane is literal. Row starts use the pixel above.
        for( size_t row = 0; row < frame; row += width )
        {
            uint16_t above = row % geometry.m_plane_pixels ? raw[row - width] : 0;
            pack_delta( low, high, row, raw[row] - above );
            for( size_t i = row + 1; i < row + width; ++i )
                pack_delta( low, high, i, raw[i] - raw[i - 1] );
        }

#ifndef XRIF_NO_OMP
    #pragma omp for schedule( static )
#endif
        for( size_t i = frame; i < geometry.m_total_pixels; ++i )
            pack_delta( low, high, i, raw[i] - raw[i - frame] );
    }

    return XRIF_NOERROR;
}

/// Perform bytepack reordering for signed and unsigned 16-bit integers.
/** Split each sample into two byte planes. FIRST and PREVIOUS0 copy the first frame unchanged.
 * See \ref xrif_transform_buffers for byte capacities.
 *
 * \returns \ref XRIF_NOERROR on success.
 * \returns \ref XRIF_ERROR_NULLPTR if the context is null.
 * \returns \ref XRIF_ERROR_NOT_SETUP if geometry is incomplete or either buffer is missing.
 * \returns \ref XRIF_ERROR_INVALID_TYPE if the sample type is unknown or its width is not two bytes.
 * \returns \ref XRIF_ERROR_INVALID_SIZE if the geometry overflows or disagrees with cached sizes.
 * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if the raw or reordered buffer is too small.
 *
 * \ingroup xrif_reorder_bytepack
 */
xrif_error_t xrif_reorder_bytepack_sint16( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  rv = xrif_validate_reorder( handle, &geometry, 2, XRIF_REORDER_BYTEPACK );
    if( rv != XRIF_NOERROR )
        return rv;

    const int prefix = handle->m_difference_method == XRIF_DIFFERENCE_FIRST ||
                       handle->m_difference_method == XRIF_DIFFERENCE_PREVIOUS0;
    const size_t offset = prefix ? geometry.m_frame_bytes : 0;
    const size_t pixels = geometry.m_total_pixels - ( prefix ? geometry.m_frame_pixels : 0 );
    const char  *raw    = handle->m_raw_buffer + offset;
    char        *low    = handle->m_reordered_buffer + offset;
    char        *high   = low + pixels;
    memcpy( handle->m_reordered_buffer, handle->m_raw_buffer, offset );

#ifndef XRIF_NO_OMP
    #pragma omp parallel for if( handle->m_omp_parallel > 0 ) schedule( static )
#endif
    for( size_t i = 0; i < pixels; ++i )
        pack_bytes( low, high, i, raw[2 * i], raw[2 * i + 1] );

    return XRIF_NOERROR;
}

/// Perform bytepack reodering for signed 32 bit ints
/** 
  * \returns \ref XRIF_NOERROR on success
  * \returns \ref XRIF_ERROR_NULLPTR if handle is null.
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if either raw_buffer or reorderd_buffer aren't big enough
  * 
  * 
  * \ingroup xrif_reorder_bytepack
  */
xrif_error_t xrif_reorder_bytepack_sint32( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  size_rv = xrif_validate_reorder( handle, &geometry, 4, XRIF_REORDER_BYTEPACK );
    if( size_rv != XRIF_NOERROR )
        return size_rv;

    size_t one_frame, npix;

    if( handle == NULL )
    {
        XRIF_ERROR_PRINT( "xrif_reorder_bytepack_sint32", "can not use a null pointer" );
        return XRIF_ERROR_NULLPTR;
    }
   
   if(handle->m_difference_method != XRIF_DIFFERENCE_FIRST && handle->m_difference_method != XRIF_DIFFERENCE_PREVIOUS0)
   {
      one_frame = 0;
      npix      = geometry.m_total_pixels; //pixels not bytes
   }
   else //For the deprecated frame-to-frame methods we don't do the first frame.
   {
       one_frame = geometry.m_frame_bytes;                                //bytes
       npix      = ( geometry.m_total_pixels - geometry.m_frame_pixels ); //pixels not bytes
   }

   if( handle->m_raw_buffer_size < one_frame + npix*handle->m_data_size )
   {
      return XRIF_ERROR_INSUFFICIENT_SIZE;
   }
   
   if( handle->m_reordered_buffer_size < one_frame + npix*handle->m_data_size )
   {
      return XRIF_ERROR_INSUFFICIENT_SIZE;
   }

   char * m_raw_buffer = handle->m_raw_buffer + one_frame ;
   char * m_reordered_buffer = handle->m_reordered_buffer + one_frame;
   char * m_reordered_buffer2 = m_reordered_buffer + npix;
   char * m_reordered_buffer3 = m_reordered_buffer2 + npix;
   char * m_reordered_buffer4 = m_reordered_buffer3 + npix;

   //transfer the reference frame if it's not reordered
   if(one_frame > 0)  memcpy(handle->m_reordered_buffer,handle->m_raw_buffer, one_frame);
   
   #ifndef XRIF_NO_OMP
   #pragma omp parallel if (handle->m_omp_parallel > 0) 
   {
   #pragma omp for
   #endif
   for(size_t pix = 0; pix < npix; ++pix)
   {
      //Note: a lookup table for this was found to be 2x slower than the following algorithm.
      int_fast8_t x4 = m_raw_buffer[2*pix];
      int_fast8_t x3 = m_raw_buffer[2*pix+1];
      int_fast8_t x2 = m_raw_buffer[2*pix+2];
      int_fast8_t x1 = m_raw_buffer[2*pix+3];

      if(x4 < 0)
      {
         if(x1 == -1)  x1 = 0;
         else if(x1 == 0) x1 = -1;
      }
         
      m_reordered_buffer[pix] = x4;
      m_reordered_buffer2[pix] = x3;
      m_reordered_buffer3[pix] = x2; 
      m_reordered_buffer4[pix] = x1;
   }
   
   #ifndef XRIF_NO_OMP
   }
   #endif

   return XRIF_NOERROR;
}

//Dispatch bytepack reordering according to type
xrif_error_t xrif_impl_reorder_bytepack( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  size_rv = xrif_validate_reorder( handle, &geometry, 0, XRIF_REORDER_BYTEPACK );
    if( size_rv != XRIF_NOERROR )
        return size_rv;

    if( handle == NULL )
    {
        XRIF_ERROR_PRINT( "xrif_reorder_bytepack", "can not use a null pointer" );
        return XRIF_ERROR_NULLPTR;
    }
   
   if(handle->m_type_code == XRIF_TYPECODE_INT16 || handle->m_type_code == XRIF_TYPECODE_UINT16)
   {
      return xrif_reorder_bytepack_sint16(handle);
   }
   else if(handle->m_type_code == XRIF_TYPECODE_INT32 || handle->m_type_code == XRIF_TYPECODE_UINT32)
   {
      return xrif_reorder_bytepack_sint32(handle);
   }
   else if(handle->m_type_code == XRIF_TYPECODE_INT64 || handle->m_type_code == XRIF_TYPECODE_UINT64)
   {
      XRIF_ERROR_PRINT("xrif_reorder_bytepack", "bytepack reordering not implemented for 64 bit ints");
      return XRIF_ERROR_NOTIMPL;
   }
   else
   {
      XRIF_ERROR_PRINT("xrif_reorder_bytepack", "bytepack reordering not implemented for type");
      return XRIF_ERROR_NOTIMPL;
   }
   
}



//--------------------------------------------------------------------
//  bytepack unreodering
//--------------------------------------------------------------------


/// Perform bytepack unreodering for signed 16 bit ints
/** 
  * Checks the raw and reordered byte capacities before accessing either buffer.
  * 
  * \returns \ref XRIF_NOERROR on success
  * \returns \ref XRIF_ERROR_NULLPTR if handle is null.
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if either raw_buffer or reorderd_buffer aren't big enough
  * 
  * \ingroup xrif_reorder_bytepack
  */
xrif_error_t xrif_unreorder_bytepack_sint16( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  size_rv = xrif_validate_reorder( handle, &geometry, 2, XRIF_REORDER_BYTEPACK );
    if( size_rv != XRIF_NOERROR )
        return size_rv;

    size_t one_frame, npix;

    if( handle == NULL )
    {
        XRIF_ERROR_PRINT( "xrif_unreorder_bytepack_sint16", "can not use a null pointer" );
        return XRIF_ERROR_NULLPTR;
    }
   
   if(handle->m_difference_method != XRIF_DIFFERENCE_FIRST && handle->m_difference_method != XRIF_DIFFERENCE_PREVIOUS0)
   {
      one_frame = 0;
      npix      = geometry.m_total_pixels;
   }
   else //For the deprecated frame-to-frame methods we don't do the first frame.
   {
       one_frame = geometry.m_frame_bytes;                                //bytes
       npix      = ( geometry.m_total_pixels - geometry.m_frame_pixels ); //pixels not bytes
   }
   
   char * m_raw_buffer = handle->m_raw_buffer + one_frame;
   char * m_reordered_buffer = handle->m_reordered_buffer + one_frame;
      
   for(size_t pix=0; pix<one_frame; ++pix)
   {
      handle->m_raw_buffer[pix] = handle->m_reordered_buffer[pix];
   }
   
   #ifndef XRIF_NO_OMP
   #pragma omp parallel if (handle->m_omp_parallel > 0) 
   {
   #pragma omp for
   #endif
   for(size_t pix = 0; pix < npix; ++pix)
   {
      int_fast8_t x2 = m_reordered_buffer[pix]; 
      int_fast8_t x1 = m_reordered_buffer[npix+pix];
         
      if(x2 < 0)
      {
         if(x1 == -1) x1 = 0;
         else if(x1 == 0) x1 = -1;
      }
         
      m_raw_buffer[2*pix] = x2;
      m_raw_buffer[2*pix+1] = x1;
         
   }
   
   #ifndef XRIF_NO_OMP
   }
   #endif
      
   return XRIF_NOERROR;
}

//Dispatch bytepack unreordering according to type
xrif_error_t xrif_impl_unreorder_bytepack( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  size_rv = xrif_validate_reorder( handle, &geometry, 0, XRIF_REORDER_BYTEPACK );
    if( size_rv != XRIF_NOERROR )
        return size_rv;

    if( handle == NULL )
    {
        XRIF_ERROR_PRINT( "xrif_unreorder_bytepack", "can not use a null pointer" );
        return XRIF_ERROR_NULLPTR;
    }
   
   if(handle->m_type_code == XRIF_TYPECODE_INT16 || handle->m_type_code == XRIF_TYPECODE_UINT16)
   {
      return xrif_unreorder_bytepack_sint16(handle);
   }
   else if(handle->m_type_code == XRIF_TYPECODE_INT32 || handle->m_type_code == XRIF_TYPECODE_UINT32)
   {
      XRIF_ERROR_PRINT("xrif_unreorder_bytepack", "bytepack unreordering not implemented for 32 bit ints");
      return XRIF_ERROR_NOTIMPL;
   }
   else if(handle->m_type_code == XRIF_TYPECODE_INT64 || handle->m_type_code == XRIF_TYPECODE_UINT64)
   {
      XRIF_ERROR_PRINT("xrif_unreorder_bytepack", "bytepack unreordering not implemented for 64 bit ints");
      return XRIF_ERROR_NOTIMPL;
   }
   else
   {
      XRIF_ERROR_PRINT("xrif_unreorder_bytepack", "bytepack unreordering not implemented for type");
      return XRIF_ERROR_NOTIMPL;
   }
   
}//xrif_error_t xrif_unreorder_bytepack( xrif_t handle )

