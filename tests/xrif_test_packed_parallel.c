/** \file xrif_test_packed_parallel.c
 * \brief Check packed bytes and lossless decoding across OpenMP partitions.
 */
#include <xrif.h>
#include <check.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#if defined( _OPENMP ) && !defined( XRIF_NO_OMP )
    #include <omp.h>
#endif

/// \cond
/// Verify the runtime team rather than relying on the stored XRIF thread count.
static void workers( int requested )
{
#if defined( _OPENMP ) && !defined( XRIF_NO_OMP )
    omp_set_dynamic( 0 );
    omp_set_num_threads( requested );
    int                  actual = 0;
    #pragma omp parallel reduction( max : actual )
    actual = omp_get_num_threads();
    ck_assert_int_eq( actual, requested );
#else
    (void)requested;
#endif
}

/// Construct the padded layout directly from sign and magnitude, without the production lookup tables.
static void
reference( unsigned char *out, size_t bytes, const int16_t *input, size_t prefix, size_t pixels, int method )
{
    size_t offset = prefix * sizeof( *input );
    memcpy( out, input, offset );
    out += offset;
    bytes -= offset;
    memset( out, 0, bytes );
    for( size_t i = 0; i < pixels; ++i )
    {
        int      value = input[prefix + i];
        uint16_t code  = value < 0 ? -2 * value + 1 : 2 * value;
        if( method == XRIF_REORDER_BYTEPACK_RENIBBLE )
        {
            size_t pos   = pixels + i / 2;
            int    shift = i % 2 ? 0 : 4;
            out[i]       = (unsigned char)code;
            out[pos] |= ( ( code >> 8 ) & 15 ) << shift;
            out[pos + ( pixels + 1 ) / 2] |= ( code >> 12 ) << shift;
        }
        else
        {
            uint16_t *planes = (uint16_t *)out;
            size_t    stride = bytes / 32;
            for( size_t b = 0; b < 16; ++b )
                if( code & ( 1u << b ) )
                    planes[b * stride + i / 16] |= 1u << ( i % 16 );
        }
    }
}

/// Check the entire reordered buffer, including untouched first frames and zero padding.
static void check_layout( int method, int difference, int type, size_t width, size_t frames )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( id, width, 1, 1, frames, type ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_configure( id, difference, method, XRIF_COMPRESS_LZ4 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );

    size_t         prefix   = difference == XRIF_DIFFERENCE_NONE ? 0 : width;
    size_t         count    = width * frames;
    size_t         bytes    = xrif_min_reordered_size( id );
    int16_t       *input    = malloc( count * sizeof( *input ) );
    unsigned char *expected = malloc( bytes );
    ck_assert_ptr_nonnull( input );
    ck_assert_ptr_nonnull( expected );
    const int16_t values[] = { INT16_MIN, INT16_MAX, 0, -1, 1, -256, 4095, -12345, 22222 };
    for( size_t i = 0; i < count; ++i )
    {
        // Exercise every 16-bit pattern in both positions of a pair, in opposite orders.
        if( count == 2 * 65536 )
            input[i] = (int16_t)( i % 2 ? UINT16_MAX - i / 2 : i / 2 );
        else
            input[i] = values[i % ( sizeof( values ) / sizeof( values[0] ) )];
    }
    reference( expected, bytes, input, prefix, count - prefix, method );

    char          *raw   = xrif_raw_buffer( id );
    unsigned char *extra = NULL;
    for( int parallel = 0; parallel <= 1; ++parallel )
    {
        ck_assert_int_eq( xrif_set_omp_parallel( id, parallel ), XRIF_NOERROR );
        if( parallel && method == XRIF_REORDER_BITPACK )
        {
            // Reuse an oversized working buffer, including for layouts with a verbatim first frame.
            extra = malloc( bytes + 128 );
            ck_assert_ptr_nonnull( extra );
            memset( extra, 0xa5, bytes + 128 );
            ck_assert_int_eq( xrif_set_reordered( id, extra, bytes + 128 ), XRIF_NOERROR );
        }
        char *packed = xrif_reordered_buffer( id );
        memcpy( raw, input, count * sizeof( *input ) );
        memset( packed, 0xa5, bytes );
        ck_assert_int_eq( xrif_reorder( id ), XRIF_NOERROR );
        ck_assert_msg( !memcmp( packed, expected, bytes ),
                       "method=%d width=%zu frames=%zu difference=%d parallel=%d",
                       method,
                       width,
                       frames,
                       difference,
                       parallel );
        if( method == XRIF_REORDER_BYTEPACK_RENIBBLE && ( count - prefix ) % 2 )
        {
            // The decoder must ignore the unused low nibbles of the final pair.
            size_t pixels = count - prefix;
            packed[2 * prefix + pixels + pixels / 2] |= 0x0f;
            packed[2 * count] |= 0x0f;
        }
        memset( raw, 0x5a, count * sizeof( *input ) );
        ck_assert_int_eq( xrif_unreorder( id ), XRIF_NOERROR );
        ck_assert_int_eq( memcmp( raw, input, count * sizeof( *input ) ), 0 );
    }
    free( expected );
    free( input );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
    free( extra );
}
/// Use the individual operations with separate output as the serial reference for every intermediate buffer.
static void check_predictor( int difference, int method, int type, int width, int height, int depth, int frames )
{
    xrif_t staged, encoded;
    ck_assert_int_eq( xrif_new( &staged ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( staged, width, height, depth, frames, type ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_configure( staged, difference, method, XRIF_COMPRESS_LZ4 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_compress_on_raw( staged, 0 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_omp_parallel( staged, 0 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( staged ), XRIF_NOERROR );

    size_t    bytes  = xrif_raw_size( staged );
    size_t    packed = xrif_min_reordered_size( staged );
    uint16_t *input  = malloc( bytes );
    ck_assert_ptr_nonnull( input );
    const uint16_t edges[] = { 0x8000, 0xffff, 0, 0x7fff, 0xff80, 0x0080 };
    for( size_t i = 0; i < bytes / sizeof( *input ); ++i )
        input[i] = i < sizeof( edges ) / sizeof( edges[0] ) ? edges[i] : (uint16_t)( i * i * 7919u + i * 173u );
    if( width == 65536 && frames >= 2 )
    {
        // Every 16-bit delta, including the negative-zero code for INT16_MIN, in vector blocks.
        for( size_t i = 0; i < 65536; ++i )
        {
            uint16_t prev    = difference == XRIF_DIFFERENCE_PREVIOUS ? input[i] : ( i ? input[i + 65535] : 0 );
            input[i + 65536] = difference == XRIF_DIFFERENCE_NONE ? i : prev + i;
        }
    }
    memcpy( xrif_raw_buffer( staged ), input, bytes );
    ck_assert_int_eq( xrif_difference( staged ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_reorder( staged ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_compress( staged ), XRIF_NOERROR );
    size_t size = xrif_compressed_size( staged );
    ck_assert( size > 0 && size <= xrif_compressed_buffer_size( staged ) );

    const uint16_t one   = 1;
    const int      fused = ( frames > 1 || difference != XRIF_DIFFERENCE_PREVIOUS ) &&
                      ( method != XRIF_REORDER_BITPACK || *(const unsigned char *)&one );
    for( int on_raw = 0; on_raw <= 1; ++on_raw )
    {
        ck_assert_int_eq( xrif_new( &encoded ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_set_size( encoded, width, height, depth, frames, type ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_configure( encoded, difference, method, XRIF_COMPRESS_LZ4 ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_set_compress_on_raw( encoded, on_raw ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_allocate( encoded ), XRIF_NOERROR );
        // Extra working capacity must never move plane bytes beyond the codec input.
        unsigned char *extra = NULL;
        if( method == XRIF_REORDER_BITPACK )
        {
            extra = malloc( packed + 128 );
            ck_assert_ptr_nonnull( extra );
            memset( extra, 0xa5, packed + 128 );
            ck_assert_int_eq( xrif_set_reordered( encoded, extra, packed + 128 ), XRIF_NOERROR );
        }
        char *raw     = xrif_raw_buffer( encoded );
        char *payload = on_raw ? raw : xrif_compressed_buffer( encoded );
        for( int threads = 1; threads <= 4; threads *= 2 )
        {
            workers( threads );
            ck_assert_int_eq( xrif_set_omp_parallel( encoded, threads > 1 ), XRIF_NOERROR );
            memcpy( raw, input, bytes );
            memset( xrif_reordered_buffer( encoded ), 0xa5, packed );
            ck_assert_int_eq( xrif_set_compress_direction( encoded, XRIF_DIRECTION_COMPRESS ), XRIF_NOERROR );
            ck_assert_int_eq( xrif_encode( encoded ), XRIF_NOERROR );
            ck_assert_int_eq( memcmp( xrif_reordered_buffer( encoded ), xrif_reordered_buffer( staged ), packed ), 0 );
            ck_assert( xrif_compressed_size( encoded ) == size );
            ck_assert_int_eq( memcmp( payload, xrif_compressed_buffer( staged ), size ), 0 );
            if( !on_raw )
                ck_assert_int_eq( memcmp( raw, xrif_raw_buffer( staged ), bytes ), 0 );
            else if( fused )
            {
                struct timespec a = xrif_ts_difference_start( encoded );
                struct timespec b = xrif_ts_reorder_start( encoded );
                ck_assert( a.tv_sec == b.tv_sec && a.tv_nsec == b.tv_nsec );
                ck_assert( xrif_difference_time( encoded ) == 0 && xrif_difference_rate( encoded ) == 0 );
                ck_assert( xrif_reorder_time( encoded ) == xrif_calc_reorder_time( encoded ) );
            }
            if( extra )
            {
                for( size_t i = packed; i < packed + 128; ++i )
                    ck_assert_uint_eq( extra[i], 0xa5 );
                memset( extra, 0x5a, packed );
            }
            ck_assert_int_eq( xrif_set_compress_direction( encoded, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
            ck_assert_int_eq( xrif_decode( encoded ), XRIF_NOERROR );
            ck_assert_int_eq( memcmp( raw, input, bytes ), 0 );
            if( method == XRIF_REORDER_BITPACK && fused )
            {
                struct timespec a = xrif_ts_undifference_start( encoded );
                struct timespec b = xrif_ts_undifference_done( encoded );
                ck_assert( a.tv_sec == b.tv_sec && a.tv_nsec == b.tv_nsec );
                ck_assert( xrif_undifference_time( encoded ) == 0 && xrif_undifference_rate( encoded ) == 0 );
                ck_assert( xrif_unreorder_time( encoded ) == xrif_calc_unreorder_time( encoded ) );
            }
        }
        ck_assert_int_eq( xrif_delete( encoded ), XRIF_NOERROR );
        free( extra );
    }
    free( input );
    ck_assert_int_eq( xrif_delete( staged ), XRIF_NOERROR );
}
/// \endcond

/// previous_packing
/**
 * \anchor combined_previous_packing
 * Compare xrif_encode() with xrif_difference(), xrif_reorder() and xrif_compress().
 * Exercise groups spanning row, plane and frame boundaries, then verify xrif_decode().
 * \ingroup xrif_test_packed_parallel
 */
START_TEST( previous_packing )
{
#ifdef __DOXY_ONLY__
    xrif_encode();
    xrif_difference();
    xrif_reorder();
    xrif_compress();
    xrif_decode();
#endif
    const int methods[] = { XRIF_REORDER_BYTEPACK, XRIF_REORDER_BYTEPACK_RENIBBLE, XRIF_REORDER_BITPACK };
    int       method    = methods[_i % 3];
    int       type      = _i / 3 ? XRIF_TYPECODE_INT16 : XRIF_TYPECODE_UINT16;
    if( method == XRIF_REORDER_BITPACK )
    {
        // An exact tile stride, a stride with partial words and an uneven multi-worker series.
        check_predictor( XRIF_DIFFERENCE_PREVIOUS, method, type, 65536, 1, 1, 2 );
        check_predictor( XRIF_DIFFERENCE_PREVIOUS, method, type, 32, 32, 1, 31 );
        check_predictor( XRIF_DIFFERENCE_PREVIOUS, method, type, 11, 3, 1, 992 );
        check_predictor( XRIF_DIFFERENCE_PREVIOUS, method, type, 17, 43, 3, 37 );
        check_predictor( XRIF_DIFFERENCE_PREVIOUS, method, type, 31, 1, 1, 11 );
    }
    check_predictor( XRIF_DIFFERENCE_PREVIOUS, method, type, 3, 5, 1, 1 );
    check_predictor( XRIF_DIFFERENCE_PREVIOUS, method, type, 1, 1, 1, 2 );
    check_predictor( XRIF_DIFFERENCE_PREVIOUS, method, type, 1, 5, 3, 3 );
    check_predictor( XRIF_DIFFERENCE_PREVIOUS, method, type, 2, 1, 1, 2 );
    check_predictor( XRIF_DIFFERENCE_PREVIOUS, method, type, 3, 5, 3, 2 );
    check_predictor( XRIF_DIFFERENCE_PREVIOUS, method, type, 17, 13, 3, 3 );
    check_predictor( XRIF_DIFFERENCE_PREVIOUS, method, type, 120, 120, 2, 4 );
}
END_TEST

/// pixell_packing
/**
 * \anchor combined_pixell_packing
 * Compare PIXELL and BITPACK in xrif_encode() and xrif_decode() with the staged transforms.
 * \ingroup xrif_test_packed_parallel
 */
START_TEST( pixell_packing )
{
#ifdef __DOXY_ONLY__
    xrif_encode();
    xrif_decode();
#endif
    int       type     = _i ? XRIF_TYPECODE_INT16 : XRIF_TYPECODE_UINT16;
    const int widths[] = { 1, 7, 31, 32, 33, 48, 65, 120 };
    for( size_t i = 0; i < sizeof( widths ) / sizeof( widths[0] ); ++i )
        check_predictor( XRIF_DIFFERENCE_PIXELL, XRIF_REORDER_BITPACK, type, widths[i], 13, 3, 5 );
    check_predictor( XRIF_DIFFERENCE_PIXELL, XRIF_REORDER_BITPACK, type, 65, 5, 1, 1 );
    check_predictor( XRIF_DIFFERENCE_PIXELL, XRIF_REORDER_BITPACK, type, 1024, 1, 1, 31 );
    check_predictor( XRIF_DIFFERENCE_PIXELL, XRIF_REORDER_BITPACK, type, 65536, 1, 1, 2 );
}
END_TEST

/// plain_packing
/**
 * \anchor plain_bitpack
 * Compare BITPACK of precomputed residuals in xrif_encode() and xrif_decode() with the staged path.
 * \ingroup xrif_test_packed_parallel
 */
START_TEST( plain_packing )
{
#ifdef __DOXY_ONLY__
    xrif_encode();
    xrif_decode();
#endif
    int type = _i ? XRIF_TYPECODE_INT16 : XRIF_TYPECODE_UINT16;
    check_predictor( XRIF_DIFFERENCE_NONE, XRIF_REORDER_BITPACK, type, 65536, 1, 1, 2 );
    check_predictor( XRIF_DIFFERENCE_NONE, XRIF_REORDER_BITPACK, type, 1024, 1, 1, 31 );
    check_predictor( XRIF_DIFFERENCE_NONE, XRIF_REORDER_BITPACK, type, 17, 13, 3, 11 );
    check_predictor( XRIF_DIFFERENCE_NONE, XRIF_REORDER_BITPACK, type, 65, 5, 1, 1 );
    check_predictor( XRIF_DIFFERENCE_NONE, XRIF_REORDER_BITPACK, type, 1, 1, 1, 2 );
}
END_TEST

/// auto_selection
/**
 * \anchor automatic_predictor
 * Check xrif_encode_auto() on reused handles and decode each header on a fresh handle.
 * \ingroup xrif_test_packed_parallel
 */
START_TEST( auto_selection )
{
    const int on_raw = _i % 2;
    const int type   = _i < 2 ? XRIF_TYPECODE_INT16 : XRIF_TYPECODE_UINT16;
    xrif_t    id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( id, 65, 37, 2, 6, type ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_NONE, XRIF_REORDER_BITPACK, XRIF_COMPRESS_LZ4 ),
                      XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_compress_on_raw( id, on_raw ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_encode_auto( id ), XRIF_ERROR_NOT_SETUP );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );
    uint16_t     input[65 * 37 * 2 * 6];
    const size_t frame = 65 * 37 * 2;
    for( int trial = 0; trial < 3; ++trial )
    {
        // Repeated texture, then a textured reference followed by flat images, then a tie.
        int expected = trial == 1 ? XRIF_DIFFERENCE_PIXELL : XRIF_DIFFERENCE_PREVIOUS;
        for( size_t i = 0; i < 6 * frame; ++i )
        {
            size_t k = i % frame;
            input[i] = trial == 2 || ( trial == 1 && i >= frame ) ? 0 : (uint16_t)( k * k * 7919u + k * 173u );
        }
        memcpy( xrif_raw_buffer( id ), input, sizeof( input ) );
        ck_assert_int_eq( xrif_encode_auto( id ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_difference_method( id ), expected );
        char header[XRIF_HEADER_SIZE];
        ck_assert_int_eq( xrif_write_header_sized( header, sizeof( header ), id ), XRIF_NOERROR );
        xrif_t   reader;
        uint32_t length;
        ck_assert_int_eq( xrif_new( &reader ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_read_header_sized( reader, &length, header, sizeof( header ) ), XRIF_NOERROR );
        ck_assert_uint_eq( length, sizeof( header ) );
        ck_assert_int_eq( xrif_difference_method( reader ), expected );
        ck_assert_int_eq( xrif_set_compress_on_raw( reader, 1 ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_set_compress_direction( reader, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_allocate( reader ), XRIF_NOERROR );
        ck_assert_uint_eq( xrif_compressed_size( reader ), xrif_compressed_size( id ) );
        memcpy( xrif_raw_buffer( reader ),
                on_raw ? xrif_raw_buffer( id ) : xrif_compressed_buffer( id ),
                xrif_compressed_size( id ) );
        ck_assert_int_eq( xrif_decode( reader ), XRIF_NOERROR );
        ck_assert_int_eq( memcmp( xrif_raw_buffer( reader ), input, sizeof( input ) ), 0 );
        ck_assert_int_eq( xrif_delete( reader ), XRIF_NOERROR );
        memset( xrif_raw_buffer( id ), 0, sizeof( input ) );
        ck_assert_int_eq( xrif_encode( id ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_difference_method( id ), expected );
    }
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

/// auto_inputs
/**
 * Check xrif_encode_auto() with a single image, unsupported samples and invalid handles.
 * \ingroup xrif_test_packed_parallel
 */
START_TEST( auto_inputs )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( id, 32, 17, 1, 1, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_PREVIOUS, XRIF_REORDER_BYTEPACK, XRIF_COMPRESS_LZ4 ),
                      XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );
    memset( xrif_raw_buffer( id ), 0, xrif_raw_size( id ) );
    ck_assert_int_eq( xrif_encode_auto( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_PIXELL );
    ck_assert_int_eq( xrif_reset( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( id, 32, 17, 1, 2, XRIF_TYPECODE_FLOAT ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, XRIF_COMPRESS_LZ4 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_encode_auto( id ), XRIF_ERROR_INVALID_TYPE );
    ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_NONE );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_encode_auto( id ), XRIF_ERROR_INVALID_HANDLE );
}
END_TEST

/// previous_capacity
/**
 * Combined xrif_encode() must check reordered storage before accessing either buffer.
 * \ingroup xrif_test_packed_parallel
 */
START_TEST( previous_capacity )
{
    const int methods[] = { XRIF_REORDER_BYTEPACK, XRIF_REORDER_BYTEPACK_RENIBBLE, XRIF_REORDER_BITPACK };
    int       method    = methods[_i];
    xrif_t    id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( id, 1, 1, 1, 2, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_PREVIOUS, method, XRIF_COMPRESS_LZ4 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( id, 17, 1, 1, 2, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate_raw( id ), XRIF_NOERROR );
    uint16_t input[34];
    memset( input, 0xa5, sizeof( input ) );
    memcpy( xrif_raw_buffer( id ), input, sizeof( input ) );
    ck_assert_int_eq( xrif_encode( id ), XRIF_ERROR_INSUFFICIENT_SIZE );
    ck_assert_int_eq( memcmp( xrif_raw_buffer( id ), input, sizeof( input ) ), 0 );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

/// packed_layout
/**
 * \anchor packed_parallel_references
 * Compare xrif_reorder_bytepack_renibble() and xrif_reorder_bitpack() through xrif_reorder()
 * with independent layouts, then check xrif_unreorder() with complete and partial groups.
 * \ingroup xrif_test_packed_parallel
 */
START_TEST( packed_layout )
{
#ifdef __DOXY_ONLY__
    xrif_reorder_bytepack_renibble();
    xrif_reorder_bitpack();
    xrif_reorder();
    xrif_unreorder();
#endif
    int method = _i ? XRIF_REORDER_BITPACK : XRIF_REORDER_BYTEPACK_RENIBBLE;
    workers( 4 );
    check_layout( method, XRIF_DIFFERENCE_NONE, XRIF_TYPECODE_INT16, 2 * 65536, 1 );
    const size_t widths[] = { 1, 2, 15, 16, 17, 31, 32, 33, 221, 120 * 120 };
    for( int threads = 1; threads <= 4; threads *= 2 )
    {
        workers( threads );
        for( size_t i = 0; i < sizeof( widths ) / sizeof( widths[0] ); ++i )
        {
            check_layout( method, XRIF_DIFFERENCE_NONE, XRIF_TYPECODE_INT16, widths[i], 1 );
            check_layout( method, XRIF_DIFFERENCE_FIRST, XRIF_TYPECODE_UINT16, widths[i], 1 );
            check_layout( method, XRIF_DIFFERENCE_FIRST, XRIF_TYPECODE_UINT16, widths[i], 2 );
            check_layout( method, XRIF_DIFFERENCE_PREVIOUS0, XRIF_TYPECODE_INT16, widths[i], 2 );
        }
    }
}
END_TEST

/// previous_decode
/**
 * Check xrif_undifference_previous() directly on a long sequence with uneven worker partitions.
 * The first frame is a spatial ramp in each plane. Each pixel then has its own constant increment.
 * \ingroup xrif_test_packed_parallel
 */
START_TEST( previous_decode )
{
    enum
    {
        width  = 7,
        height = 5,
        plane  = width * height,
        depth  = 3,
        frame  = plane * depth,
        frames = 257
    };
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    ck_assert_int_eq(
        xrif_set_size( id, width, height, depth, frames, _i ? XRIF_TYPECODE_INT16 : XRIF_TYPECODE_UINT16 ),
        XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate_raw( id ), XRIF_NOERROR );
    uint16_t *raw = (uint16_t *)xrif_raw_buffer( id );
    uint16_t  expected[frame * frames];
    uint16_t  delta[frame * frames];
    for( size_t i = 0; i < frame; ++i )
    {
        uint16_t start = 0x7ff0 + ( i / plane ) * 0x4000;
        uint16_t step  = 0x8000 + 7919 * i;
        uint16_t first = start + ( i % plane ) / width + i % width;
        for( size_t t = 0; t < frames; ++t )
        {
            delta[t * frame + i]    = t ? step : ( i % plane ? 1 : start );
            expected[t * frame + i] = first + t * step;
        }
    }
    for( int threads = 1; threads <= 4; ++threads )
    {
        workers( threads );
        ck_assert_int_eq( xrif_set_omp_parallel( id, threads > 1 ), XRIF_NOERROR );
        for( int trial = 0; trial < 10; ++trial )
        {
            memcpy( raw, delta, sizeof( delta ) );
            ck_assert_int_eq( xrif_undifference_previous( id ), XRIF_NOERROR );
            ck_assert_int_eq( memcmp( raw, expected, sizeof( expected ) ), 0 );
        }
    }
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

/// packed_pipeline
/**
 * Repeated xrif_encode() and xrif_decode() on uneven partitions must match a serial LZ4 payload.
 * \ingroup xrif_test_packed_parallel
 */
START_TEST( packed_pipeline )
{
    int     method = _i % 2 ? XRIF_REORDER_BITPACK : XRIF_REORDER_BYTEPACK_RENIBBLE;
    int     frames = 2 + _i / 2;
    int16_t original[17 * 13 * 3];
    size_t  count = 17 * 13 * frames;
    for( size_t i = 0; i < count; ++i )
        original[i] = ( 173 * i + 7919 ) % 16384;

    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( id, 17, 13, 1, frames, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_PREVIOUS, method, XRIF_COMPRESS_LZ4 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );
    char  *raw   = xrif_raw_buffer( id );
    size_t bytes = count * sizeof( *original );
    memcpy( raw, original, bytes );
    ck_assert_int_eq( xrif_encode( id ), XRIF_NOERROR );
    size_t size = xrif_compressed_size( id );
    ck_assert( size && size <= xrif_raw_buffer_size( id ) );
    char *serial = malloc( size );
    ck_assert_ptr_nonnull( serial );
    memcpy( serial, raw, size );

    ck_assert_int_eq( xrif_set_omp_parallel( id, 1 ), XRIF_NOERROR );
    for( int threads = 1; threads <= 4; threads *= 2 )
    {
        workers( threads );
        for( int trial = 0; trial < 500; ++trial )
        {
            memcpy( raw, original, bytes );
            ck_assert_int_eq( xrif_set_compress_direction( id, XRIF_DIRECTION_COMPRESS ), XRIF_NOERROR );
            ck_assert_int_eq( xrif_encode( id ), XRIF_NOERROR );
            ck_assert_msg( xrif_compressed_size( id ) == size && !memcmp( raw, serial, size ),
                           "method=%d frames=%d workers=%d trial=%d",
                           method,
                           frames,
                           threads,
                           trial );
            ck_assert_int_eq( xrif_set_compress_direction( id, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
            ck_assert_int_eq( xrif_decode( id ), XRIF_NOERROR );
            ck_assert_int_eq( memcmp( raw, original, bytes ), 0 );
        }
    }
    free( serial );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

/// overlapping_planes
/**
 * xrif_reorder_bitpack() rejects overlapping bit planes before touching the destination.
 * \ingroup xrif_test_packed_parallel
 */
START_TEST( overlapping_planes )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( id, 9, 1, 1, 2, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_PREVIOUS, XRIF_REORDER_BITPACK, XRIF_COMPRESS_LZ4 ),
                      XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );
    char sentinel[54];
    ck_assert( xrif_reordered_buffer_size( id ) == sizeof( sentinel ) );
    memset( sentinel, 0xa5, sizeof( sentinel ) );
    memcpy( xrif_reordered_buffer( id ), sentinel, sizeof( sentinel ) );
    memset( xrif_raw_buffer( id ), 0, xrif_raw_size( id ) );
    for( int parallel = 0; parallel <= 1; ++parallel )
    {
        ck_assert_int_eq( xrif_set_omp_parallel( id, parallel ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_set_compress_direction( id, XRIF_DIRECTION_COMPRESS ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_reorder_bitpack( id ), XRIF_ERROR_INVALID_SIZE );
        ck_assert_int_eq( xrif_unreorder_bitpack( id ), XRIF_ERROR_INVALID_SIZE );
        ck_assert_int_eq( xrif_encode( id ), XRIF_ERROR_INVALID_SIZE );
        ck_assert_int_eq( memcmp( xrif_reordered_buffer( id ), sentinel, sizeof( sentinel ) ), 0 );
        ck_assert_int_eq( xrif_set_difference_method( id, XRIF_DIFFERENCE_PIXELL ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_encode_auto( id ), XRIF_ERROR_INVALID_SIZE );
        ck_assert_int_eq( xrif_difference_method( id ), XRIF_DIFFERENCE_PIXELL );
        ck_assert_int_eq( xrif_set_difference_method( id, XRIF_DIFFERENCE_PREVIOUS ), XRIF_NOERROR );
        // A valid LZ4 payload with the invalid plane geometry must also be rejected on decode.
        ck_assert_int_eq( xrif_compress( id ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_set_compress_direction( id, XRIF_DIRECTION_DECOMPRESS ), XRIF_NOERROR );
        ck_assert_int_eq( xrif_decode( id ), XRIF_ERROR_INVALID_SIZE );
    }
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

/// Run packed layout and pipeline checks.
int main( void )
{
    Suite *suite = suite_create( "packed_parallel" );
    TCase *tests = tcase_create( "packing" );
    tcase_set_timeout( tests, 60 );
    tcase_add_loop_test( tests, packed_layout, 0, 2 );
    tcase_add_loop_test( tests, packed_pipeline, 0, 4 );
    tcase_add_loop_test( tests, previous_packing, 0, 6 );
    tcase_add_loop_test( tests, previous_decode, 0, 2 );
    tcase_add_loop_test( tests, previous_capacity, 0, 3 );
    tcase_add_loop_test( tests, plain_packing, 0, 2 );
    tcase_add_loop_test( tests, pixell_packing, 0, 2 );
    tcase_add_loop_test( tests, auto_selection, 0, 4 );
    tcase_add_test( tests, auto_inputs );
    tcase_add_test( tests, overlapping_planes );
    suite_add_tcase( suite, tests );
    SRunner *runner = srunner_create( suite );
    srunner_run_all( runner, CK_NORMAL );
    int failures = srunner_ntests_failed( runner );
    srunner_free( runner );
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
