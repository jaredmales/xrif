/** \file xrif_reorder_bytepack_renibble.c
  * \brief Implementation of xrif bytepack_renibble reordering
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
//  bytepack_renibble reordering
//--------------------------------------------------------------------

/// Encode a signed 16-bit sample for renibble packing.
/** Bit zero holds the sign. The value −32768 maps to code 1. */
static inline uint16_t sign_magnitude( uint16_t value )
{
    return value & 0x8000 ? 1u - 2u * value : 2u * value;
}

/// Perform renibble packing for a pair of 16-bit samples.
/** Store the low bytes separately and interleave the high nibbles. */
static inline void pack_pair( unsigned char *low, size_t pixels, size_t pair, uint16_t a, uint16_t b )
{
    uint16_t even              = sign_magnitude( a );
    uint16_t odd               = sign_magnitude( b );
    size_t   pairs             = pixels / 2 + pixels % 2;
    low[2 * pair]              = (unsigned char)even;
    low[2 * pair + 1]          = (unsigned char)odd;
    low[pixels + pair]         = ( ( even >> 4 ) & 0xf0 ) | ( ( odd >> 8 ) & 0x0f );
    low[pixels + pairs + pair] = ( ( even >> 8 ) & 0xf0 ) | ( odd >> 12 );
}

/// Perform renibble packing for an unpaired final sample.
/** The sample occupies the high nibble of the last byte in each nibble plane. */
static inline void pack_tail( unsigned char *low, size_t pixels, uint16_t value )
{
    uint16_t code            = sign_magnitude( value );
    low[pixels - 1]          = (unsigned char)code;
    low[pixels + pixels / 2] = ( code >> 4 ) & 0xf0;
    low[2 * pixels]          = ( code >> 8 ) & 0xf0;
}

/// Clear the trailing padding in the renibble buffer.
/** An odd pixel count requires one extra byte for the two partial nibble planes. */
static void clear_padding( unsigned char *low, size_t pixels, size_t frame_bytes )
{
    size_t tail = pixels % 2;
    memset( low + 2 * pixels + tail, 0, frame_bytes - tail );
}

/// Compute the spatial difference for a first-frame sample.
/** Predict the first sample in each plane from zero, subsequent row starts from above and other samples from the left. */
static inline uint16_t spatial_delta( const uint16_t *raw, size_t i, size_t width, size_t plane )
{
    if( i % plane == 0 )
        return raw[i];
    return raw[i] - raw[i - ( i % width ? 1 : width )];
}

xrif_error_t xrif_pack_previous_renibble( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  rv = xrif_validate_reorder( handle, &geometry, 2, XRIF_REORDER_BYTEPACK_RENIBBLE );
    if( rv != XRIF_NOERROR )
        return rv;

    const uint16_t *raw    = (const uint16_t *)handle->m_raw_buffer;
    unsigned char  *low    = (unsigned char *)handle->m_reordered_buffer;
    const size_t    pixels = geometry.m_total_pixels;
    const size_t    frame  = geometry.m_frame_pixels;
    const size_t    width  = handle->m_width;
    clear_padding( low, pixels, geometry.m_frame_bytes );

    // One pair can straddle the spatial and temporal predictors.
    if( frame % 2 )
    {
        uint16_t last = spatial_delta( raw, frame - 1, width, geometry.m_plane_pixels );
        pack_pair( low, pixels, frame / 2, last, raw[frame] - raw[0] );
    }

#ifndef XRIF_NO_OMP
    #pragma omp parallel if( handle->m_omp_parallel > 0 )
#endif
    {
#ifndef XRIF_NO_OMP
    #pragma omp for schedule( static ) nowait
#endif
        for( size_t row = 0; row < frame; row += width )
        {
            // Each row owns the pairs ending in it. The first can start in the preceding row.
            size_t pair = row / 2;
            size_t end  = ( row + width ) / 2;
            if( pair < end )
            {
                uint16_t a = spatial_delta( raw, 2 * pair, width, geometry.m_plane_pixels );
                uint16_t b = spatial_delta( raw, 2 * pair + 1, width, geometry.m_plane_pixels );
                pack_pair( low, pixels, pair, a, b );
            }
            for( size_t p = pair + 1; p < end; ++p )
            {
                size_t i = 2 * p;
                pack_pair( low, pixels, p, raw[i] - raw[i - 1], raw[i + 1] - raw[i] );
            }
        }

#ifndef XRIF_NO_OMP
    #pragma omp for schedule( static )
#endif
        for( size_t pair = frame / 2 + frame % 2; pair < pixels / 2; ++pair )
        {
            size_t   i = 2 * pair;
            uint16_t a = raw[i] - raw[i - frame];
            uint16_t b = raw[i + 1] - raw[i + 1 - frame];
            pack_pair( low, pixels, pair, a, b );
        }
    }
    if( pixels % 2 )
        pack_tail( low, pixels, raw[pixels - 1] - raw[pixels - 1 - frame] );
    return XRIF_NOERROR;
}

/// Perform bytepack-renibble reordering for signed and unsigned 16-bit integers.
/** Store the low bytes followed by two planes of paired nibbles.
 * An unpaired sample uses the high nibble of each final packed byte. The unused low nibbles
 * and trailing padding are zero. See \ref xrif_transform_buffers for byte capacities.
 *
 * \returns \ref XRIF_NOERROR on success.
 * \returns \ref XRIF_ERROR_NULLPTR if the context is null.
 * \returns \ref XRIF_ERROR_NOT_SETUP if geometry is incomplete or either buffer is missing.
 * \returns \ref XRIF_ERROR_INVALID_TYPE if the sample type is unknown or its width is not two bytes.
 * \returns \ref XRIF_ERROR_INVALID_SIZE if the geometry or padded extent overflows, or cached sizes disagree.
 * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if the raw or padded reordered buffer is too small.
 *
 * \ingroup xrif_reorder_bytepack_renibble
 */
xrif_error_t xrif_reorder_bytepack_renibble_sint16( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  size_rv = xrif_validate_reorder( handle, &geometry, 2, XRIF_REORDER_BYTEPACK_RENIBBLE );
    if( size_rv != XRIF_NOERROR )
        return size_rv;

    // FIRST and PREVIOUS0 store the first frame verbatim.
    const int prefix = handle->m_difference_method == XRIF_DIFFERENCE_FIRST ||
                       handle->m_difference_method == XRIF_DIFFERENCE_PREVIOUS0;
    const size_t    one_frame = prefix ? geometry.m_frame_bytes : 0;
    const size_t    npix      = geometry.m_total_pixels - ( prefix ? geometry.m_frame_pixels : 0 );
    const uint16_t *raw       = (const uint16_t *)( handle->m_raw_buffer + one_frame );
    unsigned char  *low       = (unsigned char *)handle->m_reordered_buffer + one_frame;
    const size_t    pairs     = npix / 2;

    memcpy( handle->m_reordered_buffer, handle->m_raw_buffer, one_frame );
    clear_padding( low, npix, geometry.m_frame_bytes );

#ifndef XRIF_NO_OMP
    #pragma omp parallel for if( handle->m_omp_parallel > 0 ) schedule( static )
#endif
    for( size_t pair = 0; pair < pairs; ++pair )
    {
        size_t i = 2 * pair;
        pack_pair( low, npix, pair, raw[i], raw[i + 1] );
    }
    if( npix % 2 )
        pack_tail( low, npix, raw[npix - 1] );
    return XRIF_NOERROR;
}

//Dispatch bytepack_renibble reordering according to type
xrif_error_t xrif_impl_reorder_bytepack_renibble( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  size_rv = xrif_validate_reorder( handle, &geometry, 0, XRIF_REORDER_BYTEPACK_RENIBBLE );
    if( size_rv != XRIF_NOERROR )
        return size_rv;

    if( handle == NULL )
    {
        XRIF_ERROR_PRINT( "xrif_reorder_bytepack_renibble", "can not use a null pointer" );
        return XRIF_ERROR_NULLPTR;
    }
   
   if(handle->m_type_code == XRIF_TYPECODE_INT16 || handle->m_type_code == XRIF_TYPECODE_UINT16)
   {
      return xrif_reorder_bytepack_renibble_sint16(handle);
   }
   else if(handle->m_type_code == XRIF_TYPECODE_INT32 || handle->m_type_code == XRIF_TYPECODE_UINT32)
   {
      XRIF_ERROR_PRINT("xrif_reorder_bytepack_renibble", "bytepack_renibble reordering not implemented for 64 bit ints");
      return XRIF_ERROR_NOTIMPL;
   }
   else if(handle->m_type_code == XRIF_TYPECODE_INT64 || handle->m_type_code == XRIF_TYPECODE_UINT64)
   {
      XRIF_ERROR_PRINT("xrif_reorder_bytepack_renibble", "bytepack_renibble reordering not implemented for 64 bit ints");
      return XRIF_ERROR_NOTIMPL;
   }
   else
   {
      XRIF_ERROR_PRINT("xrif_reorder_bytepack_renibble", "bytepack_renibble reordering not implemented for type");
      return XRIF_ERROR_NOTIMPL;
   }
   
}



//--------------------------------------------------------------------
//  bytepack_renibble unreordering
//--------------------------------------------------------------------

/// Decode a renibble code as a signed 16-bit integer.
/** Bit zero holds the sign. Code 1 represents −32768. */
static inline int16_t restore_sign( uint16_t code )
{
    if( code == 1 )
        return INT16_MIN;
    int16_t magnitude = code >> 1;
    return ( code & 1 ) ? -magnitude : magnitude;
}

/// Decode the even-indexed sample of a renibble pair.
/** Use the high nibble of each packed plane. */
static inline int16_t unpack_even( uint16_t low, uint16_t middle, uint16_t high )
{
    return restore_sign( low | ( ( middle & 0xf0 ) << 4 ) | ( ( high & 0xf0 ) << 8 ) );
}

/// Undo bytepack-renibble reordering for signed and unsigned 16-bit integers.
/** Validate both buffers before writing raw samples. Preserve any verbatim reference frame.
 * Restore samples in pairs and ignore unused low nibbles for an odd sample count.
 * See \ref xrif_transform_buffers for byte capacities.
 *
 * \returns \ref XRIF_NOERROR on success.
 * \returns \ref XRIF_ERROR_NULLPTR if the context is null.
 * \returns \ref XRIF_ERROR_NOT_SETUP if geometry is incomplete or either buffer is missing.
 * \returns \ref XRIF_ERROR_INVALID_TYPE if the sample type is unknown or its width is not two bytes.
 * \returns \ref XRIF_ERROR_INVALID_SIZE if the geometry or padded extent overflows, or cached sizes disagree.
 * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE if the raw or padded reordered buffer is too small.
 *
 * \ingroup xrif_reorder_bytepack_renibble
 */
xrif_error_t xrif_unreorder_bytepack_renibble_sint16( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  size_rv = xrif_validate_reorder( handle, &geometry, 2, XRIF_REORDER_BYTEPACK_RENIBBLE );
    if( size_rv != XRIF_NOERROR )
        return size_rv;

    const int prefix = handle->m_difference_method == XRIF_DIFFERENCE_FIRST ||
                       handle->m_difference_method == XRIF_DIFFERENCE_PREVIOUS0;
    const size_t         offset = prefix ? geometry.m_frame_bytes : 0;
    const size_t         pixels = geometry.m_total_pixels - ( prefix ? geometry.m_frame_pixels : 0 );
    const size_t         pairs  = pixels / 2;
    const unsigned char *low    = (const unsigned char *)handle->m_reordered_buffer + offset;
    const unsigned char *middle = low + pixels;
    const unsigned char *high   = middle + pairs + pixels % 2;
    int16_t             *raw    = (int16_t *)( handle->m_raw_buffer + offset );
    memcpy( handle->m_raw_buffer, handle->m_reordered_buffer, offset );

#ifndef XRIF_NO_OMP
    #pragma omp parallel for if( handle->m_omp_parallel > 0 ) schedule( static )
#endif
    for( size_t pair = 0; pair < pairs; ++pair )
    {
        uint16_t mid      = middle[pair];
        uint16_t hi       = high[pair];
        raw[2 * pair]     = unpack_even( low[2 * pair], mid, hi );
        raw[2 * pair + 1] = restore_sign( low[2 * pair + 1] | ( ( mid & 0x0f ) << 8 ) | ( ( hi & 0x0f ) << 12 ) );
    }
    if( pixels % 2 )
        raw[pixels - 1] = unpack_even( low[pixels - 1], middle[pairs], high[pairs] );

    return XRIF_NOERROR;
}

//Dispatch bytepack_renibble unreordering according to type
xrif_error_t xrif_impl_unreorder_bytepack_renibble( xrif_context handle )
{
    xrif_geometry geometry;
    xrif_error_t  size_rv = xrif_validate_reorder( handle, &geometry, 0, XRIF_REORDER_BYTEPACK_RENIBBLE );
    if( size_rv != XRIF_NOERROR )
        return size_rv;

    if( handle == NULL )
    {
        XRIF_ERROR_PRINT( "xrif_unreorder_bytepack_renibble", "can not use a null pointer" );
        return XRIF_ERROR_NULLPTR;
    }
   
   if(handle->m_type_code == XRIF_TYPECODE_INT16 || handle->m_type_code == XRIF_TYPECODE_UINT16)
   {
      return xrif_unreorder_bytepack_renibble_sint16(handle);
   }
   else if(handle->m_type_code == XRIF_TYPECODE_INT32 || handle->m_type_code == XRIF_TYPECODE_UINT32)
   {
      XRIF_ERROR_PRINT("xrif_unreorder_bytepack_renibble", "bytepack_renibble unreordering not implemented for 32 bit ints");
      return XRIF_ERROR_NOTIMPL;
   }
   else if(handle->m_type_code == XRIF_TYPECODE_INT64 || handle->m_type_code == XRIF_TYPECODE_UINT64)
   {
      XRIF_ERROR_PRINT("xrif_unreorder_bytepack_renibble", "bytepack_renibble unreordering not implemented for 64 bit ints");
      return XRIF_ERROR_NOTIMPL;
   }
   else
   {
      XRIF_ERROR_PRINT("xrif_unreorder_bytepack", "bytepack unreordering not implemented for type");
      return XRIF_ERROR_NOTIMPL;
   }
   
}//xrif_error_t xrif_unreorder_bytepack_renibble( xrif_t handle )

