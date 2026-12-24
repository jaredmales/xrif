/** \file xrif_reorder_bitpack.c
  * \brief Implementation of xrif bitpack reordering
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
//  bitpack reordering
//--------------------------------------------------------------------

/// Perform bitpack reordering for signed and unsigned 16-bit integers.
/** Each plane needs one word per group of up to 16 pixels after any verbatim first frame.
 * Reject overlapping bit planes before writing any output.
 * See \ref xrif_transform_buffers for the required capacities.
 *
 * \returns \ref XRIF_NOERROR on success.
 * \returns \ref XRIF_ERROR_NULLPTR if the context is null.
 * \returns \ref XRIF_ERROR_NOT_SETUP if geometry is incomplete or either buffer is missing.
 * \returns \ref XRIF_ERROR_INVALID_TYPE if the sample type is unknown or its width is not two bytes.
 * \returns \ref XRIF_ERROR_INVALID_SIZE if the geometry or padded extent overflows, cached sizes disagree,
 *          or the bit-plane stride is too small to keep the planes disjoint.
 * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if the raw or padded reordered buffer is too small.
 *
 * \ingroup xrif_reorder_bitpack
 */
xrif_error_t xrif_reorder_bitpack_sint16( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  size_rv = xrif_validate_reorder( handle, &geometry, 2, XRIF_REORDER_BITPACK );
    if( size_rv != XRIF_NOERROR )
        return size_rv;

#include "bit_to_position.inc"
#include "set_bits.inc"

    // FIRST and PREVIOUS0 store the first frame verbatim.
    const int prefix = handle->m_difference_method == XRIF_DIFFERENCE_FIRST ||
                       handle->m_difference_method == XRIF_DIFFERENCE_PREVIOUS0;
    const size_t one_frame = prefix ? geometry.m_frame_bytes : 0;
    const size_t npix      = geometry.m_total_pixels - ( prefix ? geometry.m_frame_pixels : 0 );
    const size_t words     = npix / 16 + ( npix % 16 != 0 );
    const size_t bytes     = handle->m_reordered_buffer_size - one_frame;
    const size_t stride    = bytes / 16 / sizeof( uint16_t );
    // A partial last word must not overlap the next plane's first word.
    if( stride < words )
        return XRIF_ERROR_INVALID_SIZE;

    const int16_t *raw    = (const int16_t *)( handle->m_raw_buffer + one_frame );
    uint16_t      *packed = (uint16_t *)( handle->m_reordered_buffer + one_frame );
    memcpy( handle->m_reordered_buffer, handle->m_raw_buffer, one_frame );
    memset( packed, 0, bytes );

    // Give each worker complete words across all 16 planes, including the partial final group.
#ifndef XRIF_NO_OMP
    #pragma omp parallel for if( handle->m_omp_parallel > 0 ) schedule( static )
#endif
    for( size_t word = 0; word < words; ++word )
    {
        size_t first = 16 * word;
        size_t count = npix - first < 16 ? npix - first : 16;
        for( size_t bit = 0; bit < count; ++bit )
        {
            int                  value   = raw[first + bit];
            int                  sign    = value < 0;
            uint16_t             encoded = 2 * value * ( 1 - 2 * sign ) + sign;
            const unsigned char *octets  = (const unsigned char *)&encoded;
            size_t               low     = octets[0] * 16 * 8 + bit * 8;
            for( size_t b = 0; b < 8; ++b )
                packed[word + b * stride] |= bit_to_position[low + b];

            // The high byte is often zero. Visit only its set bits.
            if( octets[1] == 0 )
                continue;
            size_t               high = octets[1] * 16 * 8 + bit * 8;
            const unsigned char *bits = &set_bits[octets[1] * 9];
            for( size_t i = 1; i <= bits[0]; ++i )
            {
                size_t b = bits[i];
                packed[word + ( 8 + b ) * stride] |= bit_to_position[high + b];
            }
        }
    }

    return XRIF_NOERROR;
}

//Dispatch bitpack reordering according to type
xrif_error_t xrif_impl_reorder_bitpack( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  size_rv = xrif_validate_reorder( handle, &geometry, 0, XRIF_REORDER_BITPACK );
    if( size_rv != XRIF_NOERROR )
        return size_rv;

    if( handle == NULL )
    {
        XRIF_ERROR_PRINT( "xrif_reorder_bitpack", "can not use a null pointer" );
        return XRIF_ERROR_NULLPTR;
    }
   
   if(handle->m_type_code == XRIF_TYPECODE_INT16 || handle->m_type_code == XRIF_TYPECODE_UINT16)
   {
      return xrif_reorder_bitpack_sint16(handle);
   }
   else if(handle->m_type_code == XRIF_TYPECODE_INT32 || handle->m_type_code == XRIF_TYPECODE_UINT32)
   {
      XRIF_ERROR_PRINT("xrif_reorder_bitpack", "bitpack reordering not implemented for 64 bit ints");
      return XRIF_ERROR_NOTIMPL;
   }
   else if(handle->m_type_code == XRIF_TYPECODE_INT64 || handle->m_type_code == XRIF_TYPECODE_UINT64)
   {
      XRIF_ERROR_PRINT("xrif_reorder_bitpack", "bitpack reordering not implemented for 64 bit ints");
      return XRIF_ERROR_NOTIMPL;
   }
   else
   {
      XRIF_ERROR_PRINT("xrif_reorder_bitpack", "bitpack reordering not implemented for type");
      return XRIF_ERROR_NOTIMPL;
   }
   
}



//--------------------------------------------------------------------
//  bitpack unreodering
//--------------------------------------------------------------------


/// Perform bitpack unreodering for signed 16 bit ints
/** 
  * Checks the raw and reordered byte capacities before accessing either buffer.
  * 
  * \returns \ref XRIF_NOERROR on success
  * \returns \ref XRIF_ERROR_NULLPTR if handle is null.
  * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if either raw_buffer or reorderd_buffer aren't big enough
  * 
  * \ingroup xrif_reorder_bitpack
  */
xrif_error_t xrif_unreorder_bitpack_sint16( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  size_rv = xrif_validate_reorder( handle, &geometry, 2, XRIF_REORDER_BITPACK );
    if( size_rv != XRIF_NOERROR )
        return size_rv;

    if( handle == NULL )
    {
        XRIF_ERROR_PRINT( "xrif_unreorder_bitpack_sint16", "can not use a null pointer" );
        return XRIF_ERROR_NULLPTR;
    }

    size_t one_frame, npix;

    if( handle->m_difference_method != XRIF_DIFFERENCE_FIRST &&
        handle->m_difference_method != XRIF_DIFFERENCE_PREVIOUS0 )
    {
        one_frame = 0;
        npix      = geometry.m_total_pixels;
    }
    else //For the deprecated frame-to-frame methods we don't do the first frame.
    {
        one_frame = geometry.m_frame_bytes;                                //bytes
        npix      = ( geometry.m_total_pixels - geometry.m_frame_pixels ); //pixels not bytes
    }

    for( size_t pix = 0; pix < one_frame; ++pix )
    {
        handle->m_raw_buffer[pix] = handle->m_reordered_buffer[pix];
    }

    int16_t  *m_raw_buffer       = (int16_t *)( handle->m_raw_buffer + one_frame );
    uint16_t *m_reordered_buffer = (uint16_t *)( handle->m_reordered_buffer + one_frame );

    memset( m_raw_buffer, 0, npix * 2 );

    //size_t stride = npix/16;
    size_t stride = ( handle->m_reordered_buffer_size - one_frame ) / 16 / 2;
    //printf("strides: %ld %ld\n", npix/16, stride);

#ifndef XRIF_NO_OMP
    #pragma omp parallel if( handle->m_omp_parallel > 0 )
    {
    #pragma omp for
#endif
        for( size_t pix = 0; pix < npix; ++pix )
        {

            size_t sbyte = pix / 16;
            size_t bit   = pix % 16;

            char sbit = ( m_reordered_buffer[sbyte] >> bit ) & 1;

            for( int_fast8_t b = 1; b < 16; ++b )
            {
                m_raw_buffer[pix] |= ( ( m_reordered_buffer[sbyte + b * stride] >> bit ) & 1 ) << ( b - 1 );
            }

            //Check if sign change needed
            if( sbit == 1 )
            {
                //Check for -0, which is actually -32768
                if( m_raw_buffer[pix] == 0 )
                    m_raw_buffer[pix] = -32768;
                else
                    m_raw_buffer[pix] *= -1;
            }
        }
   
   #ifndef XRIF_NO_OMP
   }
   #endif

   return XRIF_NOERROR;
}

//Dispatch bitpack unreordering according to type
xrif_error_t xrif_impl_unreorder_bitpack( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  size_rv = xrif_validate_reorder( handle, &geometry, 0, XRIF_REORDER_BITPACK );
    if( size_rv != XRIF_NOERROR )
        return size_rv;

    if( handle == NULL )
    {
        XRIF_ERROR_PRINT( "xrif_unreorder_bitpack", "can not use a null pointer" );
        return XRIF_ERROR_NULLPTR;
    }
   
   if(handle->m_type_code == XRIF_TYPECODE_INT16 || handle->m_type_code == XRIF_TYPECODE_UINT16)
   {
      return xrif_unreorder_bitpack_sint16(handle);
   }
   else if(handle->m_type_code == XRIF_TYPECODE_INT32 || handle->m_type_code == XRIF_TYPECODE_UINT32)
   {
      XRIF_ERROR_PRINT("xrif_unreorder_bitpack", "bitpack unreordering not implemented for 32 bit ints");
      return XRIF_ERROR_NOTIMPL;
   }
   else if(handle->m_type_code == XRIF_TYPECODE_INT64 || handle->m_type_code == XRIF_TYPECODE_UINT64)
   {
      XRIF_ERROR_PRINT("xrif_unreorder_bitpack", "bitpack unreordering not implemented for 64 bit ints");
      return XRIF_ERROR_NOTIMPL;
   }
   else
   {
      XRIF_ERROR_PRINT("xrif_unreorder_bytepack", "bytepack unreordering not implemented for type");
      return XRIF_ERROR_NOTIMPL;
   }
   
}//xrif_error_t xrif_unreorder_bitpack( xrif_t handle )

