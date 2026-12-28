/** \file xrif_test_init.c
  * \brief Tests of xrif initialization.
  *
  *
  * \ingroup xrif_files
  */

/* This file is part of the xrif library.

Copyright (c) 2019, 2020, The Arizona Board of Regents on behalf of The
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

#include <check.h>
#include <stdlib.h>
#include <stdio.h>

/* Private fixtures exercise deliberately invalid state and allocation boundaries. */
#include "../src/xrif_internal.h"

/// initialize_handle_noerror
/**
 * Verify handle initialization
 * Tests that each member is properly initialized.
 * \anchor tests_initialize_handle_noerror
 * \ingroup xrif_test_init
 */
START_TEST (initialize_handle_noerror)
{
   //Verify that all fields are initialized to their defaults.
   
   xrif_handle hand;

   xrif_error_t rv = xrif_impl_initialize_handle( &hand );

   ck_assert_int_eq( hand.m_width, 0);
   ck_assert_int_eq( hand.m_height, 0);
   ck_assert_int_eq( hand.m_depth, 0);
   ck_assert_int_eq( hand.m_frames, 0);
   ck_assert_int_eq( hand.m_type_code, 0);
   ck_assert_int_eq( hand.m_data_size, 0);
   ck_assert_int_eq( hand.m_compressed_size, 0);
   ck_assert_int_eq( hand.m_difference_method, XRIF_DIFFERENCE_DEFAULT);
   ck_assert_int_eq( hand.m_reorder_method, XRIF_REORDER_DEFAULT);
   ck_assert_int_eq( hand.m_compress_method, XRIF_COMPRESS_DEFAULT);
   ck_assert_int_eq( hand.m_lz4_acceleration, 1);
   ck_assert_int_eq( hand.m_omp_parallel, 0);
   ck_assert_int_eq( hand.m_omp_numthreads, 1);
   ck_assert_int_eq( hand.m_compress_on_raw, 1);
   ck_assert_int_eq( hand.m_own_raw, 0);
   ck_assert( hand.m_raw_buffer == NULL );
   ck_assert_int_eq( hand.m_raw_buffer_size, 0);
   ck_assert_int_eq( hand.m_own_reordered, 0);
   ck_assert( hand.m_reordered_buffer == NULL );
   ck_assert_int_eq( hand.m_reordered_buffer_size, 0);
   ck_assert_int_eq( hand.m_own_compressed, 0);
   ck_assert( hand.m_compressed_buffer == NULL );
   ck_assert_int_eq( hand.m_compressed_buffer_size, 0);
   
   ck_assert( rv == XRIF_NOERROR );
}
END_TEST

/// initialize_handle_nullptr
/**
 * Verify the private initializer rejects missing storage.
 * \anchor tests_initialize_handle_nullptr
 * \ingroup xrif_test_init
 */
START_TEST (initialize_handle_nullptr)
{
   xrif_handle * hand = NULL;

   xrif_error_t rv = xrif_impl_initialize_handle( hand );

   ck_assert( rv == XRIF_ERROR_NULLPTR );
}
END_TEST

/// new_delete_noerror
/**
 * Create and release a handle.
 * \ingroup xrif_test_init
 */
START_TEST (new_delete_noerror)
{
   //Verify that all fields are initialized to their defaults.
   
   xrif_t hand = 0;
   
   xrif_error_t rv = xrif_new(&hand);

   ck_assert( hand != XRIF_NULL_HANDLE );
   ck_assert_int_eq( xrif_width( hand ), 0 );
   ck_assert_int_eq( xrif_height( hand ), 0 );
   ck_assert_int_eq( xrif_depth( hand ), 0 );
   ck_assert_int_eq( xrif_frames( hand ), 0 );
   ck_assert_int_eq( xrif_type_code( hand ), 0 );
   ck_assert_int_eq( xrif_data_size( hand ), 0 );
   ck_assert_int_eq( xrif_compressed_size( hand ), 0 );
   ck_assert_int_eq( xrif_difference_method( hand ), XRIF_DIFFERENCE_DEFAULT );
   ck_assert_int_eq( xrif_reorder_method( hand ), XRIF_REORDER_DEFAULT );
   ck_assert_int_eq( xrif_compress_method( hand ), XRIF_COMPRESS_DEFAULT );
   ck_assert_int_eq( xrif_lz4_acceleration( hand ), 1 );
   ck_assert_int_eq( xrif_omp_parallel( hand ), 0 );
   ck_assert_int_eq( xrif_omp_numthreads( hand ), 1 );
   ck_assert_int_eq( xrif_compress_on_raw( hand ), 1 );
   ck_assert_int_eq( xrif_own_raw( hand ), 0 );
   ck_assert( xrif_raw_buffer( hand ) == NULL );
   ck_assert_int_eq( xrif_raw_buffer_size( hand ), 0 );
   ck_assert_int_eq( xrif_own_reordered( hand ), 0 );
   ck_assert( xrif_reordered_buffer( hand ) == NULL );
   ck_assert_int_eq( xrif_reordered_buffer_size( hand ), 0 );
   ck_assert_int_eq( xrif_own_compressed( hand ), 0 );
   ck_assert( xrif_compressed_buffer( hand ) == NULL );
   ck_assert_int_eq( xrif_compressed_buffer_size( hand ), 0 );

   ck_assert( rv == XRIF_NOERROR );
   
   rv = xrif_delete(hand);
   ck_assert( rv == XRIF_NOERROR );
   
}
END_TEST

/// setup_noerror
/**
 * Check initialization with valid storage.
 * \ingroup xrif_test_init
 */
START_TEST (setup_noerror)
{
   //Verfiy that the setup function sets only the expected members
   
   xrif_handle hand;

   xrif_error_t rv = xrif_impl_initialize_handle( &hand );

   ck_assert( rv == XRIF_NOERROR );

   rv = xrif_impl_set_size( &hand, 1024, 64, 32, 1000, XRIF_TYPECODE_INT16 );

   ck_assert_int_eq( hand.m_width, 1024);
   ck_assert_int_eq( hand.m_height, 64);
   ck_assert_int_eq( hand.m_depth, 32);
   ck_assert_int_eq( hand.m_frames, 1000);
   ck_assert_int_eq( hand.m_type_code, XRIF_TYPECODE_INT16);
   ck_assert_int_eq( hand.m_data_size, sizeof(int16_t));
   
   //And we check that everything else is unaltered
   ck_assert_int_eq( hand.m_compressed_size, 0);
   ck_assert_int_eq( hand.m_difference_method, XRIF_DIFFERENCE_DEFAULT);
   ck_assert_int_eq( hand.m_reorder_method, XRIF_REORDER_DEFAULT);
   ck_assert_int_eq( hand.m_compress_method, XRIF_COMPRESS_DEFAULT);
   ck_assert_int_eq( hand.m_lz4_acceleration, 1);
   ck_assert_int_eq( hand.m_omp_parallel, 0);
   ck_assert_int_eq( hand.m_omp_numthreads, 1);
   ck_assert_int_eq( hand.m_compress_on_raw, 1);
   ck_assert_int_eq( hand.m_own_raw, 0);
   ck_assert( hand.m_raw_buffer == NULL );
   ck_assert_int_eq( hand.m_raw_buffer_size, 0);
   ck_assert_int_eq( hand.m_own_reordered, 0);
   ck_assert( hand.m_reordered_buffer == NULL );
   ck_assert_int_eq( hand.m_reordered_buffer_size, 0);
   ck_assert_int_eq( hand.m_own_compressed, 0);
   ck_assert( hand.m_compressed_buffer == NULL );
   ck_assert_int_eq( hand.m_compressed_buffer_size, 0);
   
   ck_assert( rv == XRIF_NOERROR );
}
END_TEST

/// setup_nullptr
/**
 * Reject missing storage during setup.
 * \ingroup xrif_test_init
 */
START_TEST (setup_nullptr)
{
   //Verfiy that the setup function returns an error on a null ptr

   xrif_error_t rv = xrif_impl_set_size( NULL, 1024, 64, 32, 1000, XRIF_TYPECODE_INT16 );

   ck_assert( rv == XRIF_ERROR_NULLPTR );
   
}
END_TEST

/// set_raw_noerrors
/**
 * Attach caller storage to the raw buffer.
 * \ingroup xrif_test_init
 */
START_TEST (set_raw_noerrors)
{
   //Verfiy that the raw buffer setup works properly
   
   xrif_handle hand;

   xrif_error_t rv = xrif_impl_initialize_handle( &hand );

   ck_assert( rv == XRIF_NOERROR );

   rv = xrif_impl_set_size( &hand, 120, 120, 3, 120, XRIF_TYPECODE_INT16 );

   ck_assert( rv == XRIF_NOERROR );
      
   //First do this with m_compress_on_raw == false
   hand.m_compress_on_raw = 0;
   int16_t buff;

   rv = xrif_impl_set_raw( &hand, &buff, 120 * 120 * 3 * 120 * sizeof( int16_t ) );

   ck_assert( hand.m_own_raw == 0 );
   ck_assert( hand.m_raw_buffer == (char *) &buff );
   ck_assert( hand.m_raw_buffer_size = 120*120*3*120*sizeof(int16_t) );

   ck_assert( rv == XRIF_NOERROR );
   
   //And then do this with m_compress_on_raw == true
   hand.m_compress_on_raw = 1;

   rv = xrif_impl_set_raw( &hand, &buff, LZ4_compressBound( 120 * 120 * 3 * 120 * sizeof( int16_t ) ) );

   ck_assert( hand.m_own_raw == 0 );
   ck_assert( hand.m_raw_buffer == (char *) &buff );
   ck_assert( hand.m_raw_buffer_size = LZ4_compressBound( 120*120*3*120*sizeof(int16_t) ) );
   
   ck_assert( rv == XRIF_NOERROR );
   
}
END_TEST

/// set_raw_errors
/**
 * Rejected xrif_set_raw() attachments preserve owned storage in both buffer modes.
 * \ingroup xrif_test_init
 */
START_TEST( set_raw_errors )
{
#ifdef __DOXY_ONLY__
    xrif_set_raw();
#endif
    ck_assert_int_eq( xrif_impl_set_raw( NULL, NULL, 0 ), XRIF_ERROR_NULLPTR );
    for( int on_raw = 0; on_raw <= 1; ++on_raw )
    {
        xrif_context handle;
        ck_assert_int_eq( xrif_impl_new( &handle ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_impl_set_size( handle, 4, 1, 1, 1, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
        handle->m_compress_on_raw = on_raw;
        ck_assert_int_eq( xrif_impl_allocate_raw( handle ), XRIF_NOERROR );
        char  *buffer   = handle->m_raw_buffer;
        size_t capacity = handle->m_raw_buffer_size;
        char   byte     = 0;
        memset( buffer, 0x5a, capacity );

        void        *candidates[] = { &byte, NULL, NULL, &byte };
        size_t       sizes[]      = { 0, 1, 0, sizeof( byte ) };
        xrif_error_t errors[]     = { XRIF_ERROR_INVALID_SIZE,
                                      XRIF_ERROR_INVALID_SIZE,
                                      XRIF_ERROR_INSUFFICIENT_SIZE,
                                      XRIF_ERROR_INSUFFICIENT_SIZE };
        for( size_t i = 0; i < sizeof( candidates ) / sizeof( candidates[0] ); ++i )
        {
            ck_assert_int_eq( xrif_impl_set_raw( handle, candidates[i], sizes[i] ), errors[i] );
            ck_assert_ptr_eq( handle->m_raw_buffer, buffer );
            ck_assert( handle->m_raw_buffer_size == capacity );
            ck_assert_int_eq( handle->m_own_raw, 1 );
            for( size_t j = 0; j < capacity; ++j )
                ck_assert_int_eq( (unsigned char)buffer[j], 0x5a );
        }
        ck_assert_int_eq( xrif_impl_delete( handle ), XRIF_NOERROR );
    }
}
END_TEST

/// set_reordered_noerrors
/**
 * Attach caller storage to the reordered buffer.
 * \ingroup xrif_test_init
 */
START_TEST (set_reordered_noerrors)
{
   //Verfiy that the reordered buffer setup works properly
   
   xrif_handle hand;

   xrif_error_t rv = xrif_impl_initialize_handle( &hand );

   ck_assert( rv == XRIF_NOERROR );

   rv = xrif_impl_set_size( &hand, 120, 120, 3, 120, XRIF_TYPECODE_INT16 );

   ck_assert( rv == XRIF_NOERROR );
      
   int16_t buff;

   rv = xrif_impl_set_reordered( &hand, &buff, 120 * 120 * 3 * 120 * sizeof( int16_t ) );

   ck_assert( hand.m_own_reordered == 0 );
   ck_assert( hand.m_reordered_buffer == (char *) &buff );
   ck_assert( hand.m_reordered_buffer_size = 120*120*3*120*sizeof(int16_t) );
   
   ck_assert( rv == XRIF_NOERROR );
   
}
END_TEST

/// set_reordered_errors
/**
 * Reject invalid storage for the reordered buffer.
 * \ingroup xrif_test_init
 */
START_TEST (set_reordered_errors)
{
   //Verfiy that the raw buffer returns expected errors.

   xrif_error_t rv = xrif_impl_set_reordered( NULL, 0, 0 );
   ck_assert( rv == XRIF_ERROR_NULLPTR );
   
   xrif_handle hand;

   rv = xrif_impl_initialize_handle( &hand );

   ck_assert( rv == XRIF_NOERROR );

   rv = xrif_impl_set_size( &hand, 120, 120, 3, 120, XRIF_TYPECODE_INT16 );

   ck_assert( rv == XRIF_NOERROR );
 
   // Test case where buffer is not null, but size is 0
   int16_t * buff = (uint16_t *) 10;

   rv = xrif_impl_set_reordered( &hand, buff, 0 );

   ck_assert( rv == XRIF_ERROR_INVALID_SIZE );
   
   buff = NULL;

   rv = xrif_impl_set_reordered( &hand, buff, 10 );

   ck_assert( rv == XRIF_ERROR_INVALID_SIZE );
}
END_TEST

/// set_compressed_noerrors
/**
 * Attach caller storage to the compressed buffer.
 * \ingroup xrif_test_init
 */
START_TEST (set_compressed_noerrors)
{
   //Verfiy that the compress buffer setup works properly
   
   xrif_handle hand;

   xrif_error_t rv = xrif_impl_initialize_handle( &hand );

   ck_assert( rv == XRIF_NOERROR );

   rv = xrif_impl_set_size( &hand, 120, 120, 3, 120, XRIF_TYPECODE_INT16 );

   ck_assert( rv == XRIF_NOERROR );
      
   int16_t buff;
   size_t lz4sz = LZ4_compressBound(120*120*3*120*sizeof(int16_t));

   rv = xrif_impl_set_compressed( &hand, &buff, lz4sz );

   ck_assert( hand.m_own_compressed == 0 );
   ck_assert( hand.m_compressed_buffer == (char *) &buff );
   ck_assert( hand.m_compressed_buffer_size = lz4sz);
   
   ck_assert( rv == XRIF_NOERROR );
   
}
END_TEST

/// set_compressed_errors
/**
 * Reject invalid storage for the compressed buffer.
 * \ingroup xrif_test_init
 */
START_TEST (set_compressed_errors)
{
   //Verfiy that the raw buffer returns expected errors.

   xrif_error_t rv = xrif_impl_set_compressed( NULL, 0, 0 );
   ck_assert( rv == XRIF_ERROR_NULLPTR );
   
   xrif_handle hand;

   rv = xrif_impl_initialize_handle( &hand );

   ck_assert( rv == XRIF_NOERROR );

   rv = xrif_impl_set_size( &hand, 120, 120, 3, 120, XRIF_TYPECODE_INT16 );

   ck_assert( rv == XRIF_NOERROR );
 
   // Test case where buffer is not null, but size is 0
   int16_t * buff = (uint16_t *) 10;

   rv = xrif_impl_set_compressed( &hand, buff, 0 );

   ck_assert( rv == XRIF_ERROR_INVALID_SIZE );
   
   buff = NULL;

   rv = xrif_impl_set_compressed( &hand, buff, 10 );

   ck_assert( rv == XRIF_ERROR_INVALID_SIZE );
   
   //Check that not matching LZ4_compressBound returns error
   buff = (uint16_t *) 10;
   rv   = xrif_impl_set_compressed( &hand, buff, 1024 );
   ck_assert( rv == XRIF_ERROR_INSUFFICIENT_SIZE );
}
END_TEST

/// allocate_raw_noerrors
/**
 * xrif_allocate_raw() sets the raw buffer, capacity and ownership until xrif_reset().
 * \ingroup xrif_test_init
 */
START_TEST( allocate_raw_noerrors )
{
#ifdef __DOXY_ONLY__
    xrif_allocate_raw();
    xrif_reset();
#endif
    xrif_handle hand;
    ck_assert_int_eq( xrif_impl_initialize_handle( &hand ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_set_size( &hand, 120, 120, 3, 120, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_allocate_raw( &hand ), XRIF_NOERROR );
    ck_assert_ptr_nonnull( xrif_impl_raw_buffer( &hand ) );
    ck_assert_uint_eq( xrif_impl_raw_buffer_size( &hand ), xrif_impl_min_raw_size( &hand ) );
    ck_assert_int_eq( xrif_impl_own_raw( &hand ), 1 );

    ck_assert_int_eq( xrif_impl_reset( &hand ), XRIF_NOERROR );
    ck_assert_ptr_null( xrif_impl_raw_buffer( &hand ) );
    ck_assert_uint_eq( xrif_impl_raw_buffer_size( &hand ), 0 );
    ck_assert_int_eq( xrif_impl_own_raw( &hand ), 0 );
}
END_TEST

//-------------------------------------------------------------------

/// Read little-endian fields in assertions without alignment or host-endian assumptions.
static uint64_t header_uint( const char *header, size_t offset, size_t bytes )
{
    uint64_t value = 0;
    for( size_t i = 0; i < bytes; ++i )
        value |= (uint64_t)(unsigned char)header[offset + i] << ( 8 * i );
    return value;
}

/// header_write
/**
 * Write the default compression header.
 * \ingroup xrif_test_init
 */
START_TEST (header_write)
{
   //This test verifies that header fields are correctly populated
   xrif_handle hand;

   xrif_error_t rv = xrif_impl_initialize_handle( &hand );

   ck_assert( rv == XRIF_NOERROR );

   rv = xrif_impl_set_size( &hand, 120, 120, 1, 1000, XRIF_TYPECODE_INT16 );

   ck_assert( rv == XRIF_NOERROR );
   
   hand.m_compressed_size = 256; 
   
   char header[XRIF_HEADER_SIZE];

   rv = xrif_impl_write_header( header, &hand );

   ck_assert( rv == XRIF_NOERROR );
   
   ck_assert( header[0] == 'x' );
   ck_assert( header[1] == 'r' );
   ck_assert( header[2] == 'i' );
   ck_assert( header[3] == 'f' );

   ck_assert( header_uint( header, 4, 4 ) == XRIF_VERSION );
   ck_assert( header_uint( header, 8, 4 ) == XRIF_HEADER_SIZE );
   ck_assert( header_uint( header, 12, 4 ) == (uint64_t)hand.m_width );
   ck_assert( header_uint( header, 16, 4 ) == (uint64_t)hand.m_height );
   ck_assert( header_uint( header, 20, 4 ) == (uint64_t)hand.m_depth );
   ck_assert( header_uint( header, 24, 4 ) == (uint64_t)hand.m_frames );
   ck_assert( header_uint( header, 28, 2 ) == (uint64_t)hand.m_type_code );
   ck_assert( header_uint( header, 30, 2 ) == (uint64_t)hand.m_difference_method );
   ck_assert( header_uint( header, 32, 2 ) == (uint64_t)hand.m_reorder_method );
   ck_assert( header_uint( header, 34, 2 ) == (uint64_t)hand.m_compress_method );
   ck_assert( header_uint( header, 40, 8 ) == (uint64_t)hand.m_compressed_size );
   ck_assert( header_uint( header, 48, 2 ) == (uint64_t)hand.m_lz4_acceleration );
   ck_assert( header_uint( header, 50, 2 ) == 0 );
   ck_assert( header_uint( header, 52, 2 ) == 4 );
   ck_assert( header_uint( header, 54, 2 ) == 0 );
}
END_TEST

/// header_write_lz4hc
/**
 * Check the serialized lz4hc settings.
 * \ingroup xrif_test_init
 */
START_TEST (header_write_lz4hc)
{
   //This test verifies that header fields are correctly populated
   xrif_handle hand;

   xrif_error_t rv = xrif_impl_initialize_handle( &hand );

   ck_assert( rv == XRIF_NOERROR );

   rv = xrif_impl_set_size( &hand, 120, 120, 1, 1000, XRIF_TYPECODE_INT16 );

   ck_assert( rv == XRIF_NOERROR );

   hand.m_compressed_size = 256;

   rv = xrif_impl_set_compress_method( &hand, XRIF_COMPRESS_LZ4HC );

   ck_assert( rv == XRIF_NOERROR );

   rv = xrif_impl_set_lz4hc_level( &hand, 3 );

   ck_assert( rv == XRIF_NOERROR );

   char header[XRIF_HEADER_SIZE];

   rv = xrif_impl_write_header( header, &hand );

   ck_assert( rv == XRIF_NOERROR );
   
   ck_assert( header[0] == 'x' );
   ck_assert( header[1] == 'r' );
   ck_assert( header[2] == 'i' );
   ck_assert( header[3] == 'f' );

   ck_assert( header_uint( header, 4, 4 ) == XRIF_VERSION );
   ck_assert( header_uint( header, 8, 4 ) == XRIF_HEADER_SIZE );
   ck_assert( header_uint( header, 12, 4 ) == (uint64_t)hand.m_width );
   ck_assert( header_uint( header, 16, 4 ) == (uint64_t)hand.m_height );
   ck_assert( header_uint( header, 20, 4 ) == (uint64_t)hand.m_depth );
   ck_assert( header_uint( header, 24, 4 ) == (uint64_t)hand.m_frames );
   ck_assert( header_uint( header, 28, 2 ) == (uint64_t)hand.m_type_code );
   ck_assert( header_uint( header, 30, 2 ) == (uint64_t)hand.m_difference_method );
   ck_assert( header_uint( header, 32, 2 ) == (uint64_t)hand.m_reorder_method );
   ck_assert( header_uint( header, 34, 2 ) == (uint64_t)hand.m_compress_method );
   ck_assert( header_uint( header, 40, 8 ) == (uint64_t)hand.m_compressed_size );
   ck_assert( header_uint( header, 48, 2 ) == (uint64_t)hand.m_lz4hc_level );
   ck_assert( header_uint( header, 50, 2 ) == 0 );
   ck_assert( header_uint( header, 52, 2 ) == 4 );
   ck_assert( header_uint( header, 54, 2 ) == 0 );
}
END_TEST

/// header_write_fastlz
/**
 * Check the serialized fastlz settings.
 * \ingroup xrif_test_init
 */
START_TEST (header_write_fastlz)
{
   //This test verifies that header fields are correctly populated
   xrif_handle hand;

   xrif_error_t rv = xrif_impl_initialize_handle( &hand );

   ck_assert( rv == XRIF_NOERROR );

   rv = xrif_impl_set_size( &hand, 120, 120, 1, 1000, XRIF_TYPECODE_INT16 );

   ck_assert( rv == XRIF_NOERROR );

   hand.m_compressed_size = 256;

   rv = xrif_impl_set_compress_method( &hand, XRIF_COMPRESS_FASTLZ );

   ck_assert( rv == XRIF_NOERROR );

   rv = xrif_impl_set_fastlz_level( &hand, 2 );

   ck_assert( rv == XRIF_NOERROR );

   char header[XRIF_HEADER_SIZE];

   rv = xrif_impl_write_header( header, &hand );

   ck_assert( rv == XRIF_NOERROR );
   
   ck_assert( header[0] == 'x' );
   ck_assert( header[1] == 'r' );
   ck_assert( header[2] == 'i' );
   ck_assert( header[3] == 'f' );

   ck_assert( header_uint( header, 4, 4 ) == XRIF_VERSION );
   ck_assert( header_uint( header, 8, 4 ) == XRIF_HEADER_SIZE );
   ck_assert( header_uint( header, 12, 4 ) == (uint64_t)hand.m_width );
   ck_assert( header_uint( header, 16, 4 ) == (uint64_t)hand.m_height );
   ck_assert( header_uint( header, 20, 4 ) == (uint64_t)hand.m_depth );
   ck_assert( header_uint( header, 24, 4 ) == (uint64_t)hand.m_frames );
   ck_assert( header_uint( header, 28, 2 ) == (uint64_t)hand.m_type_code );
   ck_assert( header_uint( header, 30, 2 ) == (uint64_t)hand.m_difference_method );
   ck_assert( header_uint( header, 32, 2 ) == (uint64_t)hand.m_reorder_method );
   ck_assert( header_uint( header, 34, 2 ) == (uint64_t)hand.m_compress_method );
   ck_assert( header_uint( header, 40, 8 ) == (uint64_t)hand.m_compressed_size );
   ck_assert( header_uint( header, 48, 2 ) == (uint64_t)hand.m_fastlz_level );
   ck_assert( header_uint( header, 50, 2 ) == 0 );
   ck_assert( header_uint( header, 52, 2 ) == 4 );
   ck_assert( header_uint( header, 54, 2 ) == 0 );
}
END_TEST

/// header_write_zstd
/**
 * Check the serialized zstd settings.
 * \ingroup xrif_test_init
 */
START_TEST (header_write_zstd)
{
   //This test verifies that header fields are correctly populated
   xrif_handle hand;

   xrif_error_t rv = xrif_impl_initialize_handle( &hand );

   ck_assert( rv == XRIF_NOERROR );

   rv = xrif_impl_set_size( &hand, 120, 120, 1, 1000, XRIF_TYPECODE_INT16 );

   ck_assert( rv == XRIF_NOERROR );
   
   hand.m_compressed_size = 256;

   /* Header metadata does not require this build to provide the payload codec. */
   hand.m_compress_method = XRIF_COMPRESS_ZSTD;
   hand.m_zstd_level      = -56789;

   char header[XRIF_HEADER_SIZE];

   rv = xrif_impl_write_header( header, &hand );

   ck_assert( rv == XRIF_NOERROR );
   
   ck_assert( header[0] == 'x' );
   ck_assert( header[1] == 'r' );
   ck_assert( header[2] == 'i' );
   ck_assert( header[3] == 'f' );

   ck_assert( header_uint( header, 4, 4 ) == XRIF_VERSION );
   ck_assert( header_uint( header, 8, 4 ) == XRIF_HEADER_SIZE );
   ck_assert( header_uint( header, 12, 4 ) == (uint64_t)hand.m_width );
   ck_assert( header_uint( header, 16, 4 ) == (uint64_t)hand.m_height );
   ck_assert( header_uint( header, 20, 4 ) == (uint64_t)hand.m_depth );
   ck_assert( header_uint( header, 24, 4 ) == (uint64_t)hand.m_frames );
   ck_assert( header_uint( header, 28, 2 ) == (uint64_t)hand.m_type_code );
   ck_assert( header_uint( header, 30, 2 ) == (uint64_t)hand.m_difference_method );
   ck_assert( header_uint( header, 32, 2 ) == (uint64_t)hand.m_reorder_method );
   ck_assert( header_uint( header, 34, 2 ) == (uint64_t)hand.m_compress_method );
   ck_assert( header_uint( header, 40, 8 ) == (uint64_t)hand.m_compressed_size );
   ck_assert( (int32_t)header_uint( header, 48, 4 ) == hand.m_zstd_level );
   ck_assert( header_uint( header, 52, 2 ) == 4 );
   ck_assert( header_uint( header, 54, 2 ) == 0 );
}
END_TEST

/// header_write_zlib
/**
 * Check the serialized zlib settings.
 * \ingroup xrif_test_init
 */
START_TEST (header_write_zlib)
{
   //This test verifies that header fields are correctly populated
   xrif_handle hand;

   xrif_error_t rv = xrif_impl_initialize_handle( &hand );

   ck_assert( rv == XRIF_NOERROR );

   rv = xrif_impl_set_size( &hand, 120, 120, 1, 1000, XRIF_TYPECODE_INT16 );

   ck_assert( rv == XRIF_NOERROR );
   
   hand.m_compressed_size = 256;

   hand.m_compress_method = XRIF_COMPRESS_ZLIB;
   hand.m_zlib_level      = 6;
   hand.m_zlib_strategy   = 3;

   char header[XRIF_HEADER_SIZE];

   rv = xrif_impl_write_header( header, &hand );

   ck_assert( rv == XRIF_NOERROR );
   
   ck_assert( header[0] == 'x' );
   ck_assert( header[1] == 'r' );
   ck_assert( header[2] == 'i' );
   ck_assert( header[3] == 'f' );

   ck_assert( header_uint( header, 4, 4 ) == XRIF_VERSION );
   ck_assert( header_uint( header, 8, 4 ) == XRIF_HEADER_SIZE );
   ck_assert( header_uint( header, 12, 4 ) == (uint64_t)hand.m_width );
   ck_assert( header_uint( header, 16, 4 ) == (uint64_t)hand.m_height );
   ck_assert( header_uint( header, 20, 4 ) == (uint64_t)hand.m_depth );
   ck_assert( header_uint( header, 24, 4 ) == (uint64_t)hand.m_frames );
   ck_assert( header_uint( header, 28, 2 ) == (uint64_t)hand.m_type_code );
   ck_assert( header_uint( header, 30, 2 ) == (uint64_t)hand.m_difference_method );
   ck_assert( header_uint( header, 32, 2 ) == (uint64_t)hand.m_reorder_method );
   ck_assert( header_uint( header, 34, 2 ) == (uint64_t)hand.m_compress_method );
   ck_assert( header_uint( header, 40, 8 ) == (uint64_t)hand.m_compressed_size );
   ck_assert( header_uint( header, 48, 1 ) == (uint64_t)hand.m_zlib_level );
   ck_assert( header_uint( header, 49, 1 ) == (uint64_t)hand.m_zlib_strategy );
   ck_assert( header_uint( header, 50, 2 ) == 0 );
   ck_assert( header_uint( header, 52, 2 ) == 4 );
   ck_assert( header_uint( header, 54, 2 ) == 0 );
}
END_TEST

/// header_read
/**
 * Read the header and check the decoded settings.
 * \ingroup xrif_test_init
 */
START_TEST (header_read)
{
   //This test writes a setup handle to a header
   //Then reads it to a new handle, verifying that members are set properly.
   
   xrif_handle hand;

   xrif_error_t rv = xrif_impl_initialize_handle( &hand );

   ck_assert( rv == XRIF_NOERROR );

   rv = xrif_impl_set_size( &hand, 120, 240, 2, 1000, XRIF_TYPECODE_INT16 );

   ck_assert( rv == XRIF_NOERROR );
   
   hand.m_compressed_size = 1025;
   hand.m_lz4_acceleration = 10; //Change this from init value
   
   char header[XRIF_HEADER_SIZE];

   rv = xrif_impl_write_header( header, &hand );

   ck_assert( rv == XRIF_NOERROR );
   
   //New handle to populate with read from header
   xrif_handle hand2;

   rv = xrif_impl_initialize_handle( &hand2 );

   ck_assert( rv == XRIF_NOERROR );
   
   uint32_t header_size;
   rv = xrif_impl_read_header( &hand2, &header_size, header );

   ck_assert( rv == XRIF_NOERROR );

   ck_assert_int_eq( header_size, XRIF_HEADER_SIZE);
   ck_assert_int_eq( hand2.m_width, 120);
   ck_assert_int_eq( hand2.m_height, 240);
   ck_assert_int_eq( hand2.m_depth, 2);
   ck_assert_int_eq( hand2.m_frames, 1000);
   ck_assert_int_eq( hand2.m_type_code, XRIF_TYPECODE_INT16);
   ck_assert_int_eq( hand2.m_data_size, sizeof(int16_t));
   ck_assert_int_eq( hand2.m_compressed_size, 1025);
   ck_assert_int_eq( hand2.m_lz4_acceleration, 10);
   
   //And we check that everything else is unaltered
   ck_assert_int_eq( hand2.m_difference_method, XRIF_DIFFERENCE_DEFAULT);
   ck_assert_int_eq( hand2.m_reorder_method, XRIF_REORDER_DEFAULT);
   ck_assert_int_eq( hand2.m_compress_method, XRIF_COMPRESS_DEFAULT);
   ck_assert_int_eq( hand2.m_omp_parallel, 0);
   ck_assert_int_eq( hand2.m_omp_numthreads, 1);
   ck_assert_int_eq( hand2.m_compress_on_raw, 1);
   ck_assert_int_eq( hand2.m_own_raw, 0);
   ck_assert( hand2.m_raw_buffer == NULL );
   ck_assert_int_eq( hand2.m_raw_buffer_size, 0);
   ck_assert_int_eq( hand2.m_own_reordered, 0);
   ck_assert( hand2.m_reordered_buffer == NULL );
   ck_assert_int_eq( hand2.m_reordered_buffer_size, 0);
   ck_assert_int_eq( hand2.m_own_compressed, 0);
   ck_assert( hand2.m_compressed_buffer == NULL );
   ck_assert_int_eq( hand2.m_compressed_buffer_size, 0);

}

END_TEST

Suite * initandalloc_suite(void)
{
    Suite *s;
    TCase *tc_core;

    s = suite_create("Initialize and Allocate");

    /* Core test case */
    tc_core = tcase_create("Initial Setups");

    tcase_add_test(tc_core, initialize_handle_noerror);
    tcase_add_test(tc_core, initialize_handle_nullptr);
    tcase_add_test(tc_core, new_delete_noerror);
    tcase_add_test(tc_core, setup_noerror );
    tcase_add_test(tc_core, setup_nullptr );
    tcase_add_test(tc_core, allocate_raw_noerrors);
    tcase_add_test(tc_core, set_raw_noerrors);
    tcase_add_test( tc_core, set_raw_errors );
    tcase_add_test(tc_core, set_reordered_noerrors);
    tcase_add_test(tc_core, set_reordered_errors);
    tcase_add_test(tc_core, set_compressed_noerrors);
    tcase_add_test(tc_core, set_compressed_errors);
    suite_add_tcase(s, tc_core);

    return s;
}

Suite * headerformat_suite(void)
{
    Suite *s;
    TCase *tc_core;

    s = suite_create("Header Formatting");

    /* Core test case */
    tc_core = tcase_create("Write and Read No Errors");

    tcase_add_test(tc_core, header_write );
    tcase_add_test(tc_core, header_write_lz4hc );
    tcase_add_test(tc_core, header_write_fastlz );
    tcase_add_test(tc_core, header_write_zstd );
    tcase_add_test( tc_core, header_write_zlib );
    tcase_add_test(tc_core, header_read );
    suite_add_tcase(s, tc_core);

    return s;
}

/* todo:
 * [] test all possible ways of configuring, e.g. with COMPRESS_NONE which is a -1.
 */ 
int main()
{
   int number_failed;
   Suite *s;
   SRunner *sr;

   s = initandalloc_suite();
   sr = srunner_create(s);

   srunner_run_all(sr, CK_NORMAL);
   number_failed = srunner_ntests_failed(sr);
   srunner_free(sr);
   
   s = headerformat_suite();
   sr = srunner_create(s);

   srunner_run_all(sr, CK_NORMAL);
   number_failed = srunner_ntests_failed(sr);
   srunner_free(sr);
      
   return (number_failed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
   
}

