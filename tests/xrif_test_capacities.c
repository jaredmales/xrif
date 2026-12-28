/** \file xrif_test_capacities.c
 * \brief Independent byte-capacity boundaries for direct transforms and encode/decode.
 */

/* Private fixtures exercise deliberately invalid state and allocation boundaries. */
#include "../src/xrif_internal.h"
#include <check.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#ifdef _OPENMP
    #include <omp.h>
#endif

/* Compiled typed entry points are tested without changing the installed API. */
/// Capacity coverage for \ref xrif_difference_bayer_sint16.
xrif_error_t xrif_difference_bayer_sint16( xrif_context handle );
/// Capacity coverage for \ref xrif_difference_first_sint16.
xrif_error_t xrif_difference_first_sint16( xrif_context handle );
/// Capacity coverage for \ref xrif_difference_first_sint32.
xrif_error_t xrif_difference_first_sint32( xrif_context handle );
/// Capacity coverage for \ref xrif_difference_first_sint64.
xrif_error_t xrif_difference_first_sint64( xrif_context handle );
/// Capacity coverage for \ref xrif_difference_pixel0_sint16.
xrif_error_t xrif_difference_pixel0_sint16( xrif_context handle );
/// Capacity coverage for \ref xrif_difference_pixel0_sint32.
xrif_error_t xrif_difference_pixel0_sint32( xrif_context handle );
/// Capacity coverage for \ref xrif_difference_pixel0_sint64.
xrif_error_t xrif_difference_pixel0_sint64( xrif_context handle );
/// Capacity coverage for \ref xrif_difference_pixel0_sint8.
xrif_error_t xrif_difference_pixel0_sint8( xrif_context handle );
/// Capacity coverage for \ref xrif_difference_pixelL_sint16.
xrif_error_t xrif_difference_pixelL_sint16( xrif_context handle );
/// Capacity coverage for \ref xrif_difference_pixelL_sint32.
xrif_error_t xrif_difference_pixelL_sint32( xrif_context handle );
/// Capacity coverage for \ref xrif_difference_pixelL_sint64.
xrif_error_t xrif_difference_pixelL_sint64( xrif_context handle );
/// Capacity coverage for \ref xrif_difference_pixelL_sint8.
xrif_error_t xrif_difference_pixelL_sint8( xrif_context handle );
/// Capacity coverage for \ref xrif_difference_previous0_sint16.
xrif_error_t xrif_difference_previous0_sint16( xrif_context handle );
/// Capacity coverage for \ref xrif_difference_previous0_sint32.
xrif_error_t xrif_difference_previous0_sint32( xrif_context handle );
/// Capacity coverage for \ref xrif_difference_previous0_sint64.
xrif_error_t xrif_difference_previous0_sint64( xrif_context handle );
/// Capacity coverage for \ref xrif_difference_previous_sint16.
xrif_error_t xrif_difference_previous_sint16( xrif_context handle );
/// Capacity coverage for \ref xrif_difference_previous_sint32.
xrif_error_t xrif_difference_previous_sint32( xrif_context handle );
/// Capacity coverage for \ref xrif_difference_previous_sint64.
xrif_error_t xrif_difference_previous_sint64( xrif_context handle );
/// Capacity coverage for \ref xrif_reorder_bitpack_sint16.
xrif_error_t xrif_reorder_bitpack_sint16( xrif_context handle );
/// Capacity coverage for \ref xrif_reorder_bytepack_renibble_sint16.
xrif_error_t xrif_reorder_bytepack_renibble_sint16( xrif_context handle );
/// Capacity coverage for \ref xrif_reorder_bytepack_sint16.
xrif_error_t xrif_reorder_bytepack_sint16( xrif_context handle );
/// Capacity coverage for \ref xrif_reorder_bytepack_sint32.
xrif_error_t xrif_reorder_bytepack_sint32( xrif_context handle );
/// Capacity coverage for \ref xrif_undifference_first_sint16.
xrif_error_t xrif_undifference_first_sint16( xrif_context handle );
/// Capacity coverage for \ref xrif_undifference_first_sint32.
xrif_error_t xrif_undifference_first_sint32( xrif_context handle );
/// Capacity coverage for \ref xrif_undifference_first_sint64.
xrif_error_t xrif_undifference_first_sint64( xrif_context handle );
/// Capacity coverage for \ref xrif_undifference_pixel0_sint16.
xrif_error_t xrif_undifference_pixel0_sint16( xrif_context handle );
/// Capacity coverage for \ref xrif_undifference_pixel0_sint32.
xrif_error_t xrif_undifference_pixel0_sint32( xrif_context handle );
/// Capacity coverage for \ref xrif_undifference_pixel0_sint64.
xrif_error_t xrif_undifference_pixel0_sint64( xrif_context handle );
/// Capacity coverage for \ref xrif_undifference_pixel0_sint8.
xrif_error_t xrif_undifference_pixel0_sint8( xrif_context handle );
/// Capacity coverage for \ref xrif_undifference_pixelL_sint16.
xrif_error_t xrif_undifference_pixelL_sint16( xrif_context handle );
/// Capacity coverage for \ref xrif_undifference_pixelL_sint32.
xrif_error_t xrif_undifference_pixelL_sint32( xrif_context handle );
/// Capacity coverage for \ref xrif_undifference_pixelL_sint64.
xrif_error_t xrif_undifference_pixelL_sint64( xrif_context handle );
/// Capacity coverage for \ref xrif_undifference_pixelL_sint8.
xrif_error_t xrif_undifference_pixelL_sint8( xrif_context handle );
/// Capacity coverage for \ref xrif_undifference_previous0_sint16.
xrif_error_t xrif_undifference_previous0_sint16( xrif_context handle );
/// Capacity coverage for \ref xrif_undifference_previous0_sint32.
xrif_error_t xrif_undifference_previous0_sint32( xrif_context handle );
/// Capacity coverage for \ref xrif_undifference_previous0_sint64.
xrif_error_t xrif_undifference_previous0_sint64( xrif_context handle );
/// Capacity coverage for \ref xrif_undifference_previous_sint16.
xrif_error_t xrif_undifference_previous_sint16( xrif_context handle );
/// Capacity coverage for \ref xrif_undifference_previous_sint32.
xrif_error_t xrif_undifference_previous_sint32( xrif_context handle );
/// Capacity coverage for \ref xrif_undifference_previous_sint64.
xrif_error_t xrif_undifference_previous_sint64( xrif_context handle );
/// Capacity coverage for \ref xrif_unreorder_bitpack_sint16.
xrif_error_t xrif_unreorder_bitpack_sint16( xrif_context handle );
/// Capacity coverage for \ref xrif_unreorder_bytepack_renibble_sint16.
xrif_error_t xrif_unreorder_bytepack_renibble_sint16( xrif_context handle );
/// Capacity coverage for \ref xrif_unreorder_bytepack_sint16.
xrif_error_t xrif_unreorder_bytepack_sint16( xrif_context handle );

/// \cond
typedef xrif_error_t ( *transform_fn )( xrif_context );

/// A forward/inverse pair and its valid test configuration; zero reorder means raw-only.
typedef struct
{
    const char  *m_name;
    transform_fn m_forward;
    transform_fn m_inverse;
    int          m_difference;
    int          m_reorder;
    size_t       m_width;
    int          m_typed;
    int          m_positive;
    int          m_bayer;
} transform_pair;

static const transform_pair pairs[] = {
    { "dispatch NONE 8", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_NONE, 0, 1, 0, 1, 0 },
    { "dispatch NONE 16", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_NONE, 0, 2, 0, 1, 0 },
    { "dispatch NONE 32", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_NONE, 0, 4, 0, 1, 0 },
    { "dispatch NONE 64", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_NONE, 0, 8, 0, 1, 0 },
    { "dispatch previous0 16", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_PREVIOUS0, 0, 2, 0, 1, 0 },
    { "previous0 16",
      xrif_impl_difference_previous0,
      xrif_impl_undifference_previous0,
      XRIF_DIFFERENCE_PREVIOUS0,
      0,
      2,
      0,
      1,
      0 },
    { "previous0 typed 16",
      xrif_difference_previous0_sint16,
      xrif_undifference_previous0_sint16,
      XRIF_DIFFERENCE_PREVIOUS0,
      0,
      2,
      1,
      1,
      0 },
    { "dispatch previous0 32", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_PREVIOUS0, 0, 4, 0, 1, 0 },
    { "previous0 32",
      xrif_impl_difference_previous0,
      xrif_impl_undifference_previous0,
      XRIF_DIFFERENCE_PREVIOUS0,
      0,
      4,
      0,
      1,
      0 },
    { "previous0 typed 32",
      xrif_difference_previous0_sint32,
      xrif_undifference_previous0_sint32,
      XRIF_DIFFERENCE_PREVIOUS0,
      0,
      4,
      1,
      1,
      0 },
    { "dispatch previous0 64", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_PREVIOUS0, 0, 8, 0, 1, 0 },
    { "previous0 64",
      xrif_impl_difference_previous0,
      xrif_impl_undifference_previous0,
      XRIF_DIFFERENCE_PREVIOUS0,
      0,
      8,
      0,
      1,
      0 },
    { "previous0 typed 64",
      xrif_difference_previous0_sint64,
      xrif_undifference_previous0_sint64,
      XRIF_DIFFERENCE_PREVIOUS0,
      0,
      8,
      1,
      1,
      0 },
    { "dispatch previous 16", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_PREVIOUS, 0, 2, 0, 1, 0 },
    { "previous 16",
      xrif_impl_difference_previous,
      xrif_impl_undifference_previous,
      XRIF_DIFFERENCE_PREVIOUS,
      0,
      2,
      0,
      1,
      0 },
    { "previous typed 16",
      xrif_difference_previous_sint16,
      xrif_undifference_previous_sint16,
      XRIF_DIFFERENCE_PREVIOUS,
      0,
      2,
      1,
      1,
      0 },
    { "dispatch previous 32", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_PREVIOUS, 0, 4, 0, 1, 0 },
    { "previous 32",
      xrif_impl_difference_previous,
      xrif_impl_undifference_previous,
      XRIF_DIFFERENCE_PREVIOUS,
      0,
      4,
      0,
      1,
      0 },
    { "previous typed 32",
      xrif_difference_previous_sint32,
      xrif_undifference_previous_sint32,
      XRIF_DIFFERENCE_PREVIOUS,
      0,
      4,
      1,
      1,
      0 },
    { "dispatch previous 64", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_PREVIOUS, 0, 8, 0, 1, 0 },
    { "previous 64",
      xrif_impl_difference_previous,
      xrif_impl_undifference_previous,
      XRIF_DIFFERENCE_PREVIOUS,
      0,
      8,
      0,
      1,
      0 },
    { "previous typed 64",
      xrif_difference_previous_sint64,
      xrif_undifference_previous_sint64,
      XRIF_DIFFERENCE_PREVIOUS,
      0,
      8,
      1,
      1,
      0 },
    { "dispatch first 16", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_FIRST, 0, 2, 0, 1, 0 },
    { "first 16", xrif_impl_difference_first, xrif_impl_undifference_first, XRIF_DIFFERENCE_FIRST, 0, 2, 0, 1, 0 },
    { "first typed 16",
      xrif_difference_first_sint16,
      xrif_undifference_first_sint16,
      XRIF_DIFFERENCE_FIRST,
      0,
      2,
      1,
      1,
      0 },
    { "dispatch first 32", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_FIRST, 0, 4, 0, 1, 0 },
    { "first 32", xrif_impl_difference_first, xrif_impl_undifference_first, XRIF_DIFFERENCE_FIRST, 0, 4, 0, 1, 0 },
    { "first typed 32",
      xrif_difference_first_sint32,
      xrif_undifference_first_sint32,
      XRIF_DIFFERENCE_FIRST,
      0,
      4,
      1,
      1,
      0 },
    { "dispatch first 64", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_FIRST, 0, 8, 0, 1, 0 },
    { "first 64", xrif_impl_difference_first, xrif_impl_undifference_first, XRIF_DIFFERENCE_FIRST, 0, 8, 0, 1, 0 },
    { "first typed 64",
      xrif_difference_first_sint64,
      xrif_undifference_first_sint64,
      XRIF_DIFFERENCE_FIRST,
      0,
      8,
      1,
      1,
      0 },
    { "dispatch pixel0 8", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_PIXEL0, 0, 1, 0, 1, 0 },
    { "pixel0 8", xrif_impl_difference_pixel0, xrif_impl_undifference_pixel0, XRIF_DIFFERENCE_PIXEL0, 0, 1, 0, 1, 0 },
    { "pixel0 typed 8",
      xrif_difference_pixel0_sint8,
      xrif_undifference_pixel0_sint8,
      XRIF_DIFFERENCE_PIXEL0,
      0,
      1,
      1,
      1,
      0 },
    { "dispatch pixel0 16", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_PIXEL0, 0, 2, 0, 1, 0 },
    { "pixel0 16", xrif_impl_difference_pixel0, xrif_impl_undifference_pixel0, XRIF_DIFFERENCE_PIXEL0, 0, 2, 0, 1, 0 },
    { "pixel0 typed 16",
      xrif_difference_pixel0_sint16,
      xrif_undifference_pixel0_sint16,
      XRIF_DIFFERENCE_PIXEL0,
      0,
      2,
      1,
      1,
      0 },
    { "dispatch pixel0 32", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_PIXEL0, 0, 4, 0, 1, 0 },
    { "pixel0 32", xrif_impl_difference_pixel0, xrif_impl_undifference_pixel0, XRIF_DIFFERENCE_PIXEL0, 0, 4, 0, 1, 0 },
    { "pixel0 typed 32",
      xrif_difference_pixel0_sint32,
      xrif_undifference_pixel0_sint32,
      XRIF_DIFFERENCE_PIXEL0,
      0,
      4,
      1,
      1,
      0 },
    { "dispatch pixel0 64", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_PIXEL0, 0, 8, 0, 1, 0 },
    { "pixel0 64", xrif_impl_difference_pixel0, xrif_impl_undifference_pixel0, XRIF_DIFFERENCE_PIXEL0, 0, 8, 0, 1, 0 },
    { "pixel0 typed 64",
      xrif_difference_pixel0_sint64,
      xrif_undifference_pixel0_sint64,
      XRIF_DIFFERENCE_PIXEL0,
      0,
      8,
      1,
      1,
      0 },
    { "dispatch pixelL 8", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_PIXELL, 0, 1, 0, 1, 0 },
    { "pixelL 8", xrif_impl_difference_pixelL, xrif_impl_undifference_pixelL, XRIF_DIFFERENCE_PIXELL, 0, 1, 0, 1, 0 },
    { "pixelL typed 8",
      xrif_difference_pixelL_sint8,
      xrif_undifference_pixelL_sint8,
      XRIF_DIFFERENCE_PIXELL,
      0,
      1,
      1,
      1,
      0 },
    { "dispatch pixelL 16", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_PIXELL, 0, 2, 0, 1, 0 },
    { "pixelL 16", xrif_impl_difference_pixelL, xrif_impl_undifference_pixelL, XRIF_DIFFERENCE_PIXELL, 0, 2, 0, 1, 0 },
    { "pixelL typed 16",
      xrif_difference_pixelL_sint16,
      xrif_undifference_pixelL_sint16,
      XRIF_DIFFERENCE_PIXELL,
      0,
      2,
      1,
      1,
      0 },
    { "dispatch pixelL 32", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_PIXELL, 0, 4, 0, 1, 0 },
    { "pixelL 32", xrif_impl_difference_pixelL, xrif_impl_undifference_pixelL, XRIF_DIFFERENCE_PIXELL, 0, 4, 0, 1, 0 },
    { "pixelL typed 32",
      xrif_difference_pixelL_sint32,
      xrif_undifference_pixelL_sint32,
      XRIF_DIFFERENCE_PIXELL,
      0,
      4,
      1,
      1,
      0 },
    { "dispatch pixelL 64", xrif_impl_difference, xrif_impl_undifference, XRIF_DIFFERENCE_PIXELL, 0, 8, 0, 1, 0 },
    { "pixelL 64", xrif_impl_difference_pixelL, xrif_impl_undifference_pixelL, XRIF_DIFFERENCE_PIXELL, 0, 8, 0, 1, 0 },
    { "pixelL typed 64",
      xrif_difference_pixelL_sint64,
      xrif_undifference_pixelL_sint64,
      XRIF_DIFFERENCE_PIXELL,
      0,
      8,
      1,
      1,
      0 },
    { "bayer 16", xrif_impl_difference_bayer, NULL, XRIF_DIFFERENCE_NONE, 0, 2, 0, 0, 1 },
    { "bayer 16", xrif_difference_bayer_sint16, NULL, XRIF_DIFFERENCE_NONE, 0, 2, 1, 0, 1 },
    { "dispatch none 8", xrif_impl_reorder, xrif_impl_unreorder, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, 1, 0, 1, 0 },
    { "direct none 8",
      xrif_impl_reorder_none,
      xrif_impl_unreorder_none,
      XRIF_DIFFERENCE_NONE,
      XRIF_REORDER_NONE,
      1,
      0,
      1,
      0 },
    { "dispatch none 16", xrif_impl_reorder, xrif_impl_unreorder, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, 2, 0, 1, 0 },
    { "direct none 16",
      xrif_impl_reorder_none,
      xrif_impl_unreorder_none,
      XRIF_DIFFERENCE_NONE,
      XRIF_REORDER_NONE,
      2,
      0,
      1,
      0 },
    { "dispatch none 32", xrif_impl_reorder, xrif_impl_unreorder, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, 4, 0, 1, 0 },
    { "direct none 32",
      xrif_impl_reorder_none,
      xrif_impl_unreorder_none,
      XRIF_DIFFERENCE_NONE,
      XRIF_REORDER_NONE,
      4,
      0,
      1,
      0 },
    { "dispatch none 64", xrif_impl_reorder, xrif_impl_unreorder, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, 8, 0, 1, 0 },
    { "direct none 64",
      xrif_impl_reorder_none,
      xrif_impl_unreorder_none,
      XRIF_DIFFERENCE_NONE,
      XRIF_REORDER_NONE,
      8,
      0,
      1,
      0 },
    { "dispatch bytepack 16",
      xrif_impl_reorder,
      xrif_impl_unreorder,
      XRIF_DIFFERENCE_NONE,
      XRIF_REORDER_BYTEPACK,
      2,
      0,
      1,
      0 },
    { "direct bytepack 16",
      xrif_impl_reorder_bytepack,
      xrif_impl_unreorder_bytepack,
      XRIF_DIFFERENCE_NONE,
      XRIF_REORDER_BYTEPACK,
      2,
      0,
      1,
      0 },
    { "typed bytepack 16",
      xrif_reorder_bytepack_sint16,
      xrif_unreorder_bytepack_sint16,
      XRIF_DIFFERENCE_NONE,
      XRIF_REORDER_BYTEPACK,
      2,
      1,
      1,
      0 },
    { "dispatch bytepack 32",
      xrif_impl_reorder,
      xrif_impl_unreorder,
      XRIF_DIFFERENCE_NONE,
      XRIF_REORDER_BYTEPACK,
      4,
      0,
      0,
      0 },
    { "direct bytepack 32",
      xrif_impl_reorder_bytepack,
      xrif_impl_unreorder_bytepack,
      XRIF_DIFFERENCE_NONE,
      XRIF_REORDER_BYTEPACK,
      4,
      0,
      0,
      0 },
    { "typed bytepack 32",
      xrif_reorder_bytepack_sint32,
      NULL,
      XRIF_DIFFERENCE_NONE,
      XRIF_REORDER_BYTEPACK,
      4,
      1,
      0,
      0 },
    { "dispatch bytepack_renibble 16",
      xrif_impl_reorder,
      xrif_impl_unreorder,
      XRIF_DIFFERENCE_NONE,
      XRIF_REORDER_BYTEPACK_RENIBBLE,
      2,
      0,
      1,
      0 },
    { "direct bytepack_renibble 16",
      xrif_impl_reorder_bytepack_renibble,
      xrif_impl_unreorder_bytepack_renibble,
      XRIF_DIFFERENCE_NONE,
      XRIF_REORDER_BYTEPACK_RENIBBLE,
      2,
      0,
      1,
      0 },
    { "typed bytepack_renibble 16",
      xrif_reorder_bytepack_renibble_sint16,
      xrif_unreorder_bytepack_renibble_sint16,
      XRIF_DIFFERENCE_NONE,
      XRIF_REORDER_BYTEPACK_RENIBBLE,
      2,
      1,
      1,
      0 },
    { "dispatch bitpack 16",
      xrif_impl_reorder,
      xrif_impl_unreorder,
      XRIF_DIFFERENCE_NONE,
      XRIF_REORDER_BITPACK,
      2,
      0,
      0,
      0 },
    { "direct bitpack 16",
      xrif_impl_reorder_bitpack,
      xrif_impl_unreorder_bitpack,
      XRIF_DIFFERENCE_NONE,
      XRIF_REORDER_BITPACK,
      2,
      0,
      0,
      0 },
    { "typed bitpack 16",
      xrif_reorder_bitpack_sint16,
      xrif_unreorder_bitpack_sint16,
      XRIF_DIFFERENCE_NONE,
      XRIF_REORDER_BITPACK,
      2,
      1,
      0,
      0 },
};

/// Shapes exercise planes, multiple frames, odd pixel counts, and single-frame no-ops.
typedef struct
{
    xrif_dimension_t m_w, m_h, m_d, m_f;
} shape;

static const shape shapes[] = { { 4, 3, 2, 3 }, { 3, 1, 1, 3 }, { 4, 1, 1, 1 }, { 1, 1, 1, 1 } };

/// Byte storage is malloc-aligned; guards surround only the advertised capacity.
typedef struct
{
    unsigned char *m_base;
    unsigned char *m_data;
    unsigned char *m_before;
    size_t         m_capacity;
    size_t         m_prefix;
    size_t         m_allocated;
} test_buffer;

/// A handle borrows test storage so malformed capacity cases need no lying setter call.
typedef struct
{
    xrif_context m_handle;
    test_buffer m_raw;
    test_buffer m_reordered;
} fixture;

/// Capture storage identity independently of unrelated metadata and padding.
typedef struct
{
    char  *m_raw, *m_reordered, *m_compressed;
    size_t m_raw_capacity, m_reordered_capacity, m_compressed_capacity;
    int    m_own_raw, m_own_reordered, m_own_compressed;
} storage_state;

/// Read the pointer/capacity/ownership contract for every buffer.
static storage_state storage_snapshot( xrif_context h )
{
    return (storage_state){ h->m_raw_buffer,
                            h->m_reordered_buffer,
                            h->m_compressed_buffer,
                            h->m_raw_buffer_size,
                            h->m_reordered_buffer_size,
                            h->m_compressed_buffer_size,
                            h->m_own_raw,
                            h->m_own_reordered,
                            h->m_own_compressed };
}

/// Check operations never replace or reclassify buffers.
static void assert_storage( xrif_context h, storage_state before )
{
    ck_assert_ptr_eq( h->m_raw_buffer, before.m_raw );
    ck_assert_ptr_eq( h->m_reordered_buffer, before.m_reordered );
    ck_assert_ptr_eq( h->m_compressed_buffer, before.m_compressed );
    ck_assert( h->m_raw_buffer_size == before.m_raw_capacity );
    ck_assert( h->m_reordered_buffer_size == before.m_reordered_capacity );
    ck_assert( h->m_compressed_buffer_size == before.m_compressed_capacity );
    ck_assert_int_eq( h->m_own_raw, before.m_own_raw );
    ck_assert_int_eq( h->m_own_reordered, before.m_own_reordered );
    ck_assert_int_eq( h->m_own_compressed, before.m_own_compressed );
}

/// Allocate either an actual short ASan-visible block or a guarded logical extent.
static test_buffer make_buffer( size_t capacity, int guarded )
{
    size_t      prefix    = guarded ? sizeof( max_align_t ) : 0;
    size_t      allocated = prefix + capacity + ( guarded ? 16 : ( capacity == 0 ) );
    test_buffer b         = { malloc( allocated ), NULL, malloc( allocated ), capacity, prefix, allocated };
    ck_assert_ptr_nonnull( b.m_base );
    ck_assert_ptr_nonnull( b.m_before );
    b.m_data = b.m_base + prefix;
    memset( b.m_base, 0x5a, allocated );
    memcpy( b.m_before, b.m_base, allocated );
    return b;
}

/// Check physical guards, allowing changes only within the declared capacity.
static void assert_guards( const test_buffer *b )
{
    ck_assert_int_eq( memcmp( b->m_base, b->m_before, b->m_prefix ), 0 );
    size_t end = b->m_prefix + b->m_capacity;
    ck_assert_int_eq( memcmp( b->m_base + end, b->m_before + end, b->m_allocated - end ), 0 );
}

/// Release backing storage after XRIF has relinquished the borrowed pointers.
static void free_buffer( test_buffer *b )
{
    free( b->m_before );
    free( b->m_base );
}

/// Map widths explicitly, independently of the library's geometry helpers.
static int type_for_width( size_t width )
{
    switch( width )
    {
    case 1:
        return XRIF_TYPECODE_INT8;
    case 2:
        return XRIF_TYPECODE_INT16;
    case 4:
        return XRIF_TYPECODE_INT32;
    default:
        return XRIF_TYPECODE_INT64;
    }
}

/// Calculate the tiny fixture's expected byte extents independently of XRIF sizing.
static void extents( const transform_pair *pair, shape s, size_t *raw, size_t *reordered )
{
    size_t frame = (size_t)s.m_w * s.m_h * s.m_d * pair->m_width;
    *raw         = frame * s.m_f;
    if( pair->m_reorder == XRIF_REORDER_BITPACK )
        *reordered = ( frame < 16 ? 16 : frame ) * ( s.m_f + 1 );
    else if( pair->m_reorder == XRIF_REORDER_BYTEPACK_RENIBBLE )
        *reordered = frame * ( s.m_f + 1 );
    else
        *reordered = *raw;
}

/// Create a valid configured handle with deliberately chosen borrowed capacities.
static fixture
make_fixture( const transform_pair *pair, shape s, size_t raw, size_t reordered, int guarded, int difference )
{
    fixture f;
    ck_assert_int_eq( xrif_impl_new( &f.m_handle ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_set_size( f.m_handle, s.m_w, s.m_h, s.m_d, s.m_f, type_for_width( pair->m_width ) ),
                      XRIF_NOERROR );
    ck_assert_int_eq(
        xrif_impl_configure(
            f.m_handle, difference, pair->m_reorder ? pair->m_reorder : XRIF_REORDER_NONE, XRIF_COMPRESS_NONE ),
        XRIF_NOERROR );
    f.m_handle->m_compress_on_raw       = 0;
    f.m_handle->m_calc_performance      = 0;
    f.m_raw                             = make_buffer( raw, guarded );
    f.m_reordered                       = make_buffer( reordered, guarded );
    f.m_handle->m_raw_buffer            = (char *)f.m_raw.m_data;
    f.m_handle->m_raw_buffer_size       = raw;
    f.m_handle->m_reordered_buffer      = (char *)f.m_reordered.m_data;
    f.m_handle->m_reordered_buffer_size = reordered;
    return f;
}

/// Keep all typed positive-control values small, aligned, and representable.
static void fill_samples( test_buffer *b, size_t width, size_t bytes )
{
    for( size_t i = 0; i < bytes / width; ++i )
    {
        int value = (int)( i % 13 );
        switch( width )
        {
        case 1:
        {
            int8_t v = value;
            memcpy( b->m_data + i * width, &v, width );
            break;
        }
        case 2:
        {
            int16_t v = value;
            memcpy( b->m_data + i * width, &v, width );
            break;
        }
        case 4:
        {
            int32_t v = value;
            memcpy( b->m_data + i * width, &v, width );
            break;
        }
        default:
        {
            int64_t v = value;
            memcpy( b->m_data + i * width, &v, width );
            break;
        }
        }
    }
    memcpy( b->m_before, b->m_base, b->m_allocated );
}

/// Safely delete a borrowed-storage fixture even when a pointer was set to NULL for a test.
static void destroy_fixture( fixture *f )
{
    ck_assert_int_eq( xrif_impl_delete( f->m_handle ), XRIF_NOERROR );
    free_buffer( &f->m_raw );
    free_buffer( &f->m_reordered );
}

/// Require a precise error and no data/ownership changes from a rejected direct call.
static void rejected( fixture *f, transform_fn fn, xrif_error_t expected, const char *name )
{
    storage_state before = storage_snapshot( f->m_handle );
    xrif_error_t  rv     = fn( f->m_handle );
    ck_assert_msg( rv == expected,
                   "%s: expected %d, got %d (raw=%zu, reordered=%zu)",
                   name,
                   expected,
                   rv,
                   before.m_raw_capacity,
                   before.m_reordered_capacity );
    assert_storage( f->m_handle, before );
    ck_assert_int_eq( memcmp( f->m_raw.m_base, f->m_raw.m_before, f->m_raw.m_allocated ), 0 );
    ck_assert_int_eq( memcmp( f->m_reordered.m_base, f->m_reordered.m_before, f->m_reordered.m_allocated ), 0 );
}
/// \endcond

/// original_reproductions
/**
 * Original F03 boundaries through xrif_difference_previous(), xrif_difference(),
 * xrif_unreorder_bytepack(), and xrif_unreorder(), including the independently short source.
 * \ingroup xrif_test_capacities
 */
START_TEST( original_reproductions )
{
#ifdef __DOXY_ONLY__
    xrif_difference_previous();
    xrif_difference();
    xrif_unreorder_bytepack();
    xrif_unreorder();
#endif
    transform_fn operations[] = { xrif_impl_difference_previous,
                                  xrif_impl_difference,
                                  xrif_impl_unreorder_bytepack,
                                  xrif_impl_unreorder,
                                  xrif_impl_unreorder_bytepack,
                                  xrif_impl_unreorder };
    xrif_context h;
    ck_assert_int_eq( xrif_impl_new( &h ), XRIF_NOERROR );
    h->m_compress_on_raw = 0;
    ck_assert_int_eq( xrif_impl_set_size( h, 2, 1, 1, 1, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_PREVIOUS, XRIF_REORDER_BYTEPACK, XRIF_COMPRESS_NONE ),
                      XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_allocate( h ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_set_size( h, 4, 1, 1, 1, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    if( _i < 4 )
        ck_assert_int_eq( xrif_impl_allocate_reordered( h ), XRIF_NOERROR );
    else
        ck_assert_int_eq( xrif_impl_allocate_raw( h ), XRIF_NOERROR );
    storage_state before = storage_snapshot( h );
    ck_assert( before.m_raw_capacity == ( _i < 4 ? 4 : 8 ) );
    ck_assert( before.m_reordered_capacity == ( _i < 4 ? 8 : 4 ) );
    memset( h->m_raw_buffer, 0x5a, h->m_raw_buffer_size );
    memset( h->m_reordered_buffer, 0x5a, h->m_reordered_buffer_size );
    ck_assert_int_eq( operations[_i]( h ), XRIF_ERROR_INSUFFICIENT_SIZE );
    assert_storage( h, before );
    for( size_t i = 0; i < before.m_raw_capacity; ++i )
        ck_assert_int_eq( (unsigned char)h->m_raw_buffer[i], 0x5a );
    for( size_t i = 0; i < before.m_reordered_capacity; ++i )
        ck_assert_int_eq( (unsigned char)h->m_reordered_buffer[i], 0x5a );
    ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
}
END_TEST

/// rejection_matrix
/**
 * Byte boundaries for xrif_difference(), xrif_undifference(), and every active
 * method/typed entry in pairs; reorder coverage includes xrif_reorder(), xrif_unreorder(),
 * xrif_reorder_none(), xrif_unreorder_none(), xrif_reorder_bytepack(),
 * xrif_unreorder_bytepack(), xrif_reorder_bytepack_renibble(),
 * xrif_unreorder_bytepack_renibble(), xrif_reorder_bitpack(), and xrif_unreorder_bitpack().
 * \ingroup xrif_test_capacities
 */
START_TEST( rejection_matrix )
{
#ifdef __DOXY_ONLY__
    xrif_difference();
    xrif_undifference();
    xrif_reorder();
    xrif_unreorder();
    xrif_reorder_none();
    xrif_unreorder_none();
    xrif_reorder_bytepack();
    xrif_unreorder_bytepack();
    xrif_reorder_bytepack_renibble();
    xrif_unreorder_bytepack_renibble();
    xrif_reorder_bitpack();
    xrif_unreorder_bitpack();
#endif
    const transform_pair *pair         = &pairs[_i];
    transform_fn          operations[] = { pair->m_forward, pair->m_inverse };
    int                   prefixes[]   = { pair->m_difference, XRIF_DIFFERENCE_FIRST, XRIF_DIFFERENCE_PREVIOUS0 };
    for( size_t si = 0; si < sizeof( shapes ) / sizeof( shapes[0] ); ++si )
    {
        shape s = shapes[si];
        if( pair->m_bayer && s.m_w % 2 )
            ++s.m_w;
        size_t raw, reordered;
        extents( pair, s, &raw, &reordered );
        for( int slot = 0; slot < ( pair->m_reorder ? 2 : 1 ); ++slot )
        {
            size_t required      = slot ? reordered : raw;
            size_t short_sizes[] = { 0, raw / pair->m_width, required - 1, required - pair->m_width, raw };
            for( size_t ci = 0; ci < sizeof( short_sizes ) / sizeof( short_sizes[0] ); ++ci )
            {
                size_t capacity = short_sizes[ci];
                if( capacity >= required )
                    continue;
                for( int guarded = 0; guarded <= 1; ++guarded )
                    for( int prefix = 0; prefix < ( pair->m_reorder ? 3 : 1 ); ++prefix )
                        for( int direction = 0; direction < 2; ++direction )
                        {
                            transform_fn fn = operations[direction];
                            if( fn == NULL )
                                continue;
                            fixture f = make_fixture( pair,
                                                      s,
                                                      slot ? raw : capacity,
                                                      slot ? capacity : reordered,
                                                      guarded,
                                                      prefixes[prefix] );
                            /* A direct method validates its own extent even if another is configured. */
                            if( slot && reordered > raw && fn != xrif_impl_reorder && fn != xrif_impl_unreorder )
                                f.m_handle->m_reorder_method = XRIF_REORDER_NONE;
                            /* Representative rejection must precede any parallel region. */
                            f.m_handle->m_omp_parallel = guarded;
                            rejected( &f, fn, XRIF_ERROR_INSUFFICIENT_SIZE, pair->m_name );
                            destroy_fixture( &f );
                        }
            }
        }
    }
}
END_TEST

/// invalid_prerequisites
/**
 * The same direct entries reject null storage, stale cached geometry, and typed-width mismatches.
 * \ingroup xrif_test_capacities
 */
START_TEST( invalid_prerequisites )
{
    const transform_pair *pair         = &pairs[_i];
    transform_fn          operations[] = { pair->m_forward, pair->m_inverse };
    shape                 s            = shapes[0];
    size_t                raw, reordered;
    extents( pair, s, &raw, &reordered );
    for( int direction = 0; direction < 2; ++direction )
    {
        transform_fn fn = operations[direction];
        if( fn == NULL )
            continue;
        ck_assert_int_eq( fn( NULL ), XRIF_ERROR_NULLPTR );
        for( int condition = 0; condition < 5; ++condition )
        {
            if( condition == 1 && !pair->m_reorder )
                continue;
            if( condition == 4 && !pair->m_typed )
                continue;
            fixture      f        = make_fixture( pair, s, raw * 2, reordered * 2, 1, pair->m_difference );
            xrif_error_t expected = XRIF_ERROR_NOT_SETUP;
            if( condition == 0 )
                f.m_handle->m_raw_buffer = NULL;
            if( condition == 1 )
                f.m_handle->m_reordered_buffer = NULL;
            if( condition == 2 )
                f.m_handle->m_width = 0;
            if( condition == 3 )
            {
                --f.m_handle->m_raw_size;
                expected = XRIF_ERROR_INVALID_SIZE;
            }
            if( condition == 4 )
            {
                size_t wrong_width = pair->m_width == 1 ? 2 : 1;
                ck_assert_int_eq(
                    xrif_impl_set_size( f.m_handle, s.m_w, s.m_h, s.m_d, s.m_f, type_for_width( wrong_width ) ),
                    XRIF_NOERROR );
                expected = XRIF_ERROR_INVALID_TYPE;
            }
            rejected( &f, fn, expected, pair->m_name );
            destroy_fixture( &f );
        }
    }
}
END_TEST

/// \cond
/// Select only supported positive controls; unsupported paths still receive rejection tests.
static const transform_pair *positive_pair( int index )
{
    for( size_t i = 0; i < sizeof( pairs ) / sizeof( pairs[0] ); ++i )
        if( pairs[i].m_positive && index-- == 0 )
            return &pairs[i];
    ck_abort_msg( "Positive-control index out of range" );
    return NULL;
}
/// \endcond

/// exact_and_oversized
/**
 * Exact and oversized buffers round-trip the supported difference/NONE/BYTEPACK/RENIBBLE pairs.
 * \ingroup xrif_test_capacities
 */
START_TEST( exact_and_oversized )
{
    const transform_pair *pair       = positive_pair( _i );
    int                   prefixes[] = { pair->m_difference, XRIF_DIFFERENCE_FIRST, XRIF_DIFFERENCE_PREVIOUS0 };
    for( size_t si = 0; si < sizeof( shapes ) / sizeof( shapes[0] ); ++si )
        for( int extra = 0; extra <= 16; extra += 16 )
            for( int prefix = 0; prefix < ( pair->m_reorder ? 3 : 1 ); ++prefix )
            {
                size_t raw, reordered;
                extents( pair, shapes[si], &raw, &reordered );
                fixture f = make_fixture( pair, shapes[si], raw + extra, reordered + extra, 1, prefixes[prefix] );
                fill_samples( &f.m_raw, pair->m_width, raw );
                storage_state before = storage_snapshot( f.m_handle );
                ck_assert_msg( pair->m_forward( f.m_handle ) == XRIF_NOERROR, "%s forward", pair->m_name );
                assert_guards( &f.m_raw );
                assert_guards( &f.m_reordered );
                if( pair->m_reorder )
                    memset( f.m_raw.m_data, 0, raw );
                ck_assert_msg( pair->m_inverse( f.m_handle ) == XRIF_NOERROR, "%s inverse", pair->m_name );
                ck_assert_msg( memcmp( f.m_raw.m_data, f.m_raw.m_before + f.m_raw.m_prefix, raw ) == 0,
                               "%s round trip, shape=%zu prefix=%d",
                               pair->m_name,
                               si,
                               prefixes[prefix] );
                assert_guards( &f.m_raw );
                assert_guards( &f.m_reordered );
                assert_storage( f.m_handle, before );
                destroy_fixture( &f );
            }
}
END_TEST

/// pipeline_capacities
/**
 * xrif_encode() and xrif_decode() check raw and reordered capacities independently.
 * \ingroup xrif_test_capacities
 */
START_TEST( pipeline_capacities )
{
#ifdef __DOXY_ONLY__
    xrif_encode();
    xrif_decode();
#endif
    int codec    = _i / 8 ? XRIF_COMPRESS_LZ4 : XRIF_COMPRESS_NONE;
    int on_raw   = ( _i / 4 ) % 2;
    int decoding = ( _i / 2 ) % 2;
    int slot     = _i % 2;
    /* Reference encoder provides a real payload and a successful pipeline control. */
    xrif_context reference;
    ck_assert_int_eq( xrif_impl_new( &reference ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_set_size( reference, 16, 4, 2, 3, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_configure( reference, XRIF_DIFFERENCE_PREVIOUS, XRIF_REORDER_BYTEPACK, codec ),
                      XRIF_NOERROR );
    reference->m_compress_on_raw = on_raw;
    ck_assert_int_eq( xrif_impl_allocate( reference ), XRIF_NOERROR );
    unsigned char original[768];
    for( size_t i = 0; i < sizeof( original ) / 2; ++i )
    {
        int16_t sample = i % 13;
        memcpy( original + i * 2, &sample, 2 );
    }
    memcpy( reference->m_raw_buffer, original, sizeof( original ) );
    ck_assert_int_eq( xrif_impl_encode( reference ), XRIF_NOERROR );
    size_t payload_size = reference->m_compressed_size;
    char  *payload      = malloc( payload_size );
    ck_assert_ptr_nonnull( payload );
    memcpy( payload, on_raw ? reference->m_raw_buffer : reference->m_compressed_buffer, payload_size );
    size_t raw_capacity        = reference->m_raw_buffer_size;
    size_t compressed_capacity = xrif_impl_min_compressed_size( reference );
    ck_assert_int_eq( xrif_impl_set_compress_direction( reference, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_decode( reference ), XRIF_NOERROR );
    ck_assert_int_eq( memcmp( reference->m_raw_buffer, original, sizeof( original ) ), 0 );
    ck_assert_int_eq( xrif_impl_delete( reference ), XRIF_NOERROR );

    transform_pair pair = { "pipeline", NULL, NULL, XRIF_DIFFERENCE_PREVIOUS, XRIF_REORDER_BYTEPACK, 2, 0, 1, 0 };
    fixture f = make_fixture( &pair, (shape){ 16, 4, 2, 3 }, raw_capacity, sizeof( original ), 1, pair.m_difference );
    test_buffer compressed               = make_buffer( compressed_capacity, 1 );
    f.m_handle->m_compressed_buffer      = (char *)compressed.m_data;
    f.m_handle->m_compressed_buffer_size = compressed_capacity;
    f.m_handle->m_compress_on_raw        = on_raw;
    ck_assert_int_eq( xrif_impl_set_compress_method( f.m_handle, codec ), XRIF_NOERROR );
    if( decoding )
    {
        memcpy( on_raw ? f.m_raw.m_data : compressed.m_data, payload, payload_size );
        f.m_handle->m_compressed_size = payload_size;
        ck_assert_int_eq( xrif_impl_set_compress_direction( f.m_handle, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
        /* NONE on raw necessarily shares the short source/destination; LZ4 isolates the destination. */
        if( on_raw && codec == XRIF_COMPRESS_LZ4 )
            ck_assert( payload_size <= sizeof( original ) - 1 );
    }
    else
        memcpy( f.m_raw.m_data, original, sizeof( original ) );
    free( payload );
    memcpy( f.m_raw.m_before, f.m_raw.m_base, f.m_raw.m_allocated );
    memcpy( compressed.m_before, compressed.m_base, compressed.m_allocated );
    if( slot )
    {
        --f.m_handle->m_reordered_buffer_size;
        --f.m_reordered.m_capacity;
    }
    else
    {
        f.m_handle->m_raw_buffer_size = sizeof( original ) - 1;
        f.m_raw.m_capacity            = sizeof( original ) - 1;
    }
    storage_state before = storage_snapshot( f.m_handle );
    ck_assert_int_eq( ( decoding ? xrif_impl_decode : xrif_impl_encode )( f.m_handle ), XRIF_ERROR_INSUFFICIENT_SIZE );
    assert_storage( f.m_handle, before );
    assert_guards( &f.m_raw );
    assert_guards( &f.m_reordered );
    assert_guards( &compressed );
    destroy_fixture( &f );
    free_buffer( &compressed );
}
END_TEST

/// capacities_none_shortcut
/**
 * All-NONE xrif_encode() / xrif_decode() need no reordered buffer in either storage mode.
 * \ingroup xrif_test_capacities
 */
START_TEST( capacities_none_shortcut )
{
#ifdef __DOXY_ONLY__
    xrif_encode();
    xrif_decode();
#endif
    int    on_raw = _i % 2;
    int    fault  = _i / 2;
    xrif_context h;
    ck_assert_int_eq( xrif_impl_new( &h ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_set_size( h, 4, 1, 1, 1, XRIF_TYPECODE_UINT8 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, XRIF_COMPRESS_NONE ),
                      XRIF_NOERROR );
    h->m_compress_on_raw = on_raw;
    ck_assert_int_eq( xrif_impl_allocate_raw( h ), XRIF_NOERROR );
    if( !on_raw )
        ck_assert_int_eq( xrif_impl_allocate_compressed( h ), XRIF_NOERROR );
    ck_assert_ptr_null( h->m_reordered_buffer );
    memcpy( h->m_raw_buffer, "data", 4 );
    ck_assert_int_eq( xrif_impl_encode( h ), XRIF_NOERROR );
    if( !on_raw )
        memset( h->m_raw_buffer, 0, 4 );
    ck_assert_int_eq( xrif_impl_decode( h ), XRIF_NOERROR );
    ck_assert_int_eq( memcmp( h->m_raw_buffer, "data", 4 ), 0 );
    if( fault )
    {
        if( on_raw )
            h->m_raw_buffer_size = 3;
        else
            h->m_compressed_buffer_size = 3;
        storage_state before = storage_snapshot( h );
        ck_assert_int_eq( xrif_impl_encode( h ), XRIF_ERROR_INSUFFICIENT_SIZE );
        ck_assert_int_eq( xrif_impl_decode( h ), XRIF_ERROR_INSUFFICIENT_SIZE );
        assert_storage( h, before );
        ck_assert_int_eq( memcmp( h->m_raw_buffer, "data", 4 ), 0 );
    }
    ck_assert_int_eq( xrif_impl_delete( h ), XRIF_NOERROR );
}
END_TEST

/// Run production-library capacity regressions without allocating large images.
int main( void )
{
#ifdef _OPENMP
    omp_set_dynamic( 0 );
    omp_set_num_threads( 4 );
#endif
    Suite *suite = suite_create( "transform_capacities" );
    TCase *tests = tcase_create( "boundaries" );
    tcase_set_timeout( tests, 30 );
    int count     = sizeof( pairs ) / sizeof( pairs[0] );
    int positives = 0;
    for( int i = 0; i < count; ++i )
        positives += pairs[i].m_positive;
    tcase_add_loop_test( tests, original_reproductions, 0, 6 );
    tcase_add_loop_test( tests, rejection_matrix, 0, count );
    tcase_add_loop_test( tests, invalid_prerequisites, 0, count );
    tcase_add_loop_test( tests, exact_and_oversized, 0, positives );
    tcase_add_loop_test( tests, pipeline_capacities, 0, 16 );
    tcase_add_loop_test( tests, capacities_none_shortcut, 0, 4 );
    suite_add_tcase( suite, tests );
    SRunner *runner = srunner_create( suite );
    srunner_run_all( runner, CK_NORMAL );
    int failures = srunner_ntests_failed( runner );
    srunner_free( runner );
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
