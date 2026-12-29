/** \file xrif_operations.h
 * \brief Single access policy for the public entry points and their private counterparts.
 *
 * Intentionally included once per expansion. Define XRIF_ID and XRIF_OPERATION before inclusion.
 * The last two arguments give the public parameters and the internal call arguments.
 * Only the public wrapper resolves id to context.
 */
#define XRIF_GET( type, name, failure ) XRIF_OPERATION( type, name, XRIF_READ, failure, ( XRIF_ID id ), ( context ) )
#define XRIF_UPDATE( name ) XRIF_OPERATION( xrif_error_t, name, XRIF_WRITE, status, ( XRIF_ID id ), ( context ) )
#define XRIF_SET( name, type, arg )                                                                                    \
    XRIF_OPERATION( xrif_error_t, name, XRIF_WRITE, status, ( XRIF_ID id, type arg ), ( context, arg ) )

XRIF_OPERATION(
    xrif_error_t,
    set_size,
    XRIF_WRITE,
    status,
    ( XRIF_ID id, xrif_dimension_t w, xrif_dimension_t h, xrif_dimension_t d, xrif_dimension_t f, xrif_int_t c ),
    ( context, w, h, d, f, c ) )
XRIF_OPERATION( xrif_error_t,
                configure,
                XRIF_WRITE,
                status,
                ( XRIF_ID id, int difference_method, int reorder_method, int compress_method ),
                ( context, difference_method, reorder_method, compress_method ) )
XRIF_OPERATION( xrif_error_t,
                set_timespecs,
                XRIF_WRITE,
                status,
                ( XRIF_ID id, uint32_t column, const struct timespec *values, size_t count ),
                ( context, column, values, count ) )
XRIF_OPERATION( xrif_error_t,
                get_timespecs,
                XRIF_READ,
                status,
                ( XRIF_ID id, uint32_t column, struct timespec *values, size_t count ),
                ( context, column, values, count ) )
XRIF_UPDATE( allocate )
XRIF_UPDATE( reset )
XRIF_SET( set_difference_method, int, difference_method )
XRIF_SET( set_mean_size, xrif_dimension_t, frames )
XRIF_GET( xrif_dimension_t, mean_size, 0 )
XRIF_GET( int, auto_selected, status )
XRIF_SET( set_reorder_method, int, reorder_method )
XRIF_OPERATION( xrif_error_t,
                set_compress_method_direction,
                XRIF_WRITE,
                status,
                ( XRIF_ID id, xrif_int_t compress_method, xrif_int_t compress_direction ),
                ( context, compress_method, compress_direction ) )
XRIF_SET( set_compress_method, xrif_int_t, compress_method )
XRIF_SET( set_decompress_method, xrif_int_t, compress_method )
XRIF_SET( set_compress_direction, xrif_int_t, compress_direction )
XRIF_SET( set_compress_on_raw, unsigned char, enabled )
XRIF_GET( unsigned char, compress_on_raw, 0 )

XRIF_GET( size_t, min_raw_size, 0 )
XRIF_GET( size_t, min_reordered_size, 0 )
XRIF_GET( size_t, min_compressed_size, 0 )
XRIF_OPERATION(
    xrif_error_t, set_raw, XRIF_WRITE, status, ( XRIF_ID id, void *raw, size_t size ), ( context, raw, size ) )
XRIF_UPDATE( allocate_raw )
XRIF_GET( unsigned char, own_raw, 0 )
XRIF_GET( char *, raw_buffer, NULL )
XRIF_GET( size_t, raw_buffer_size, 0 )
XRIF_OPERATION( xrif_error_t,
                set_reordered,
                XRIF_WRITE,
                status,
                ( XRIF_ID id, void *reordered, size_t size ),
                ( context, reordered, size ) )
XRIF_UPDATE( allocate_reordered )
XRIF_GET( unsigned char, own_reordered, 0 )
XRIF_GET( char *, reordered_buffer, NULL )
XRIF_GET( size_t, reordered_buffer_size, 0 )
XRIF_OPERATION( xrif_error_t,
                set_compressed,
                XRIF_WRITE,
                status,
                ( XRIF_ID id, void *compressed, size_t size ),
                ( context, compressed, size ) )
XRIF_UPDATE( allocate_compressed )
XRIF_GET( unsigned char, own_compressed, 0 )
XRIF_GET( char *, compressed_buffer, NULL )
XRIF_GET( size_t, compressed_buffer_size, 0 )

XRIF_GET( xrif_dimension_t, width, 0 )
XRIF_GET( xrif_dimension_t, height, 0 )
XRIF_GET( xrif_dimension_t, depth, 0 )
XRIF_GET( xrif_dimension_t, frames, 0 )
XRIF_GET( xrif_int_t, type_code, 0 )
XRIF_GET( size_t, data_size, 0 )
XRIF_GET( size_t, raw_size, 0 )
XRIF_SET( set_compressed_size, size_t, bytes )
XRIF_GET( size_t, compressed_size, 0 )
XRIF_GET( xrif_int_t, difference_method, status )
XRIF_GET( xrif_int_t, reorder_method, status )
XRIF_GET( xrif_int_t, compress_method, status )
XRIF_GET( xrif_int_t, compress_direction, status )
XRIF_SET( set_omp_parallel, xrif_int_t, enabled )
XRIF_GET( int, omp_parallel, status )
XRIF_SET( set_omp_numthreads, xrif_int_t, count )
XRIF_GET( int, omp_numthreads, status )

XRIF_OPERATION( xrif_error_t, write_header, XRIF_READ, status, ( char *header, XRIF_ID id ), ( header, context ) )
XRIF_OPERATION( xrif_error_t,
                write_header_sized,
                XRIF_READ,
                status,
                ( char *header, size_t capacity, XRIF_ID id ),
                ( header, capacity, context ) )
XRIF_OPERATION( xrif_error_t,
                read_header,
                XRIF_WRITE,
                status,
                ( XRIF_ID id, uint32_t *header_size, char *header ),
                ( context, header_size, header ) )
XRIF_OPERATION( xrif_error_t,
                read_header_sized,
                XRIF_WRITE,
                status,
                ( XRIF_ID id, uint32_t *header_size, const char *header, size_t available ),
                ( context, header_size, header, available ) )

XRIF_UPDATE( encode )
XRIF_UPDATE( encode_auto )
XRIF_UPDATE( decode )
XRIF_UPDATE( difference )
XRIF_UPDATE( undifference )
XRIF_UPDATE( difference_previous0 )
XRIF_UPDATE( difference_previous )
XRIF_UPDATE( difference_first )
XRIF_UPDATE( difference_mean )
XRIF_UPDATE( difference_pixel0 )
XRIF_UPDATE( difference_pixelL )
XRIF_UPDATE( difference_bayer )
XRIF_UPDATE( undifference_previous0 )
XRIF_UPDATE( undifference_previous )
XRIF_UPDATE( undifference_first )
XRIF_UPDATE( undifference_mean )
XRIF_UPDATE( undifference_pixel0 )
XRIF_UPDATE( undifference_pixelL )

XRIF_UPDATE( reorder )
XRIF_UPDATE( unreorder )
XRIF_UPDATE( reorder_none )
XRIF_UPDATE( reorder_bytepack )
XRIF_UPDATE( reorder_bytepack_renibble )
XRIF_UPDATE( reorder_bitpack )
XRIF_UPDATE( unreorder_none )
XRIF_UPDATE( unreorder_bytepack )
XRIF_UPDATE( unreorder_bytepack_renibble )
XRIF_UPDATE( unreorder_bitpack )

XRIF_UPDATE( compress )
XRIF_UPDATE( decompress )
XRIF_UPDATE( compress_none )
XRIF_UPDATE( decompress_none )

XRIF_SET( set_lz4_acceleration, int32_t, lz4_accel )
XRIF_GET( xrif_int_t, lz4_acceleration, status )
XRIF_GET( size_t, min_compressed_size_lz4, 0 )
XRIF_UPDATE( compress_lz4 )
XRIF_UPDATE( decompress_lz4 )
XRIF_SET( set_lz4hc_level, int32_t, lz4hc_clevel )
XRIF_GET( xrif_int_t, lz4hc_level, status )
XRIF_GET( size_t, min_compressed_size_lz4hc, 0 )
XRIF_UPDATE( compress_lz4hc )
XRIF_UPDATE( decompress_lz4hc )
XRIF_SET( set_fastlz_level, int32_t, fastlz_lev )
XRIF_GET( xrif_int_t, fastlz_level, status )
XRIF_GET( size_t, min_compressed_size_fastlz, 0 )
XRIF_UPDATE( compress_fastlz )
XRIF_UPDATE( decompress_fastlz )

XRIF_UPDATE( setup_zstd )
XRIF_UPDATE( shutdown_zstd )
XRIF_SET( set_zstd_level, int32_t, zstd_lev )
XRIF_GET( ZSTD_CCtx *, zstd_cctx, NULL )
XRIF_GET( ZSTD_DCtx *, zstd_dctx, NULL )
XRIF_GET( xrif_int_t, zstd_level, status )
XRIF_GET( size_t, min_compressed_size_zstd, 0 )
XRIF_UPDATE( compress_zstd )
XRIF_UPDATE( decompress_zstd )

XRIF_UPDATE( setup_zlib )
XRIF_UPDATE( shutdown_zlib )
XRIF_SET( set_zlib_adaptive, xrif_int_t, enabled )
XRIF_GET( int, zlib_adaptive, status )
XRIF_SET( set_zlib_level, xrif_int_t, zlib_lev )
XRIF_SET( set_zlib_strategy, xrif_int_t, zlib_strat )
XRIF_GET( z_stream *, zlib_stream, NULL )
XRIF_GET( xrif_int_t, zlib_level, status )
XRIF_GET( xrif_int_t, zlib_strategy, status )
XRIF_GET( size_t, min_compressed_size_zlib, 0 )
XRIF_UPDATE( compress_zlib )
XRIF_UPDATE( decompress_zlib )

XRIF_SET( set_calc_performance, unsigned char, enabled )
XRIF_GET( unsigned char, calc_performance, 0 )
XRIF_GET( double, compression_ratio, 0 )
XRIF_GET( double, encode_time, 0 )
XRIF_GET( double, encode_rate, 0 )
XRIF_GET( double, difference_time, 0 )
XRIF_GET( double, difference_rate, 0 )
XRIF_GET( double, reorder_time, 0 )
XRIF_GET( double, reorder_rate, 0 )
XRIF_GET( double, compress_time, 0 )
XRIF_GET( double, compress_rate, 0 )
XRIF_GET( double, decode_time, 0 )
XRIF_GET( double, decode_rate, 0 )
XRIF_GET( double, decompress_time, 0 )
XRIF_GET( double, decompress_rate, 0 )
XRIF_GET( double, unreorder_time, 0 )
XRIF_GET( double, unreorder_rate, 0 )
XRIF_GET( double, undifference_time, 0 )
XRIF_GET( double, undifference_rate, 0 )

XRIF_GET( struct timespec, ts_difference_start, (struct timespec){ 0 } )
XRIF_GET( struct timespec, ts_reorder_start, (struct timespec){ 0 } )
XRIF_GET( struct timespec, ts_compress_start, (struct timespec){ 0 } )
XRIF_GET( struct timespec, ts_compress_done, (struct timespec){ 0 } )
XRIF_GET( struct timespec, ts_decompress_start, (struct timespec){ 0 } )
XRIF_GET( struct timespec, ts_unreorder_start, (struct timespec){ 0 } )
XRIF_GET( struct timespec, ts_undifference_start, (struct timespec){ 0 } )
XRIF_GET( struct timespec, ts_undifference_done, (struct timespec){ 0 } )

XRIF_GET( double, calc_compression_ratio, 0 )
XRIF_GET( double, calc_encode_time, 0 )
XRIF_GET( double, calc_encode_rate, 0 )
XRIF_GET( double, calc_difference_time, 0 )
XRIF_GET( double, calc_difference_rate, 0 )
XRIF_GET( double, calc_reorder_time, 0 )
XRIF_GET( double, calc_reorder_rate, 0 )
XRIF_GET( double, calc_compress_time, 0 )
XRIF_GET( double, calc_compress_rate, 0 )
XRIF_GET( double, calc_decode_time, 0 )
XRIF_GET( double, calc_decode_rate, 0 )
XRIF_GET( double, calc_undifference_time, 0 )
XRIF_GET( double, calc_undifference_rate, 0 )
XRIF_GET( double, calc_unreorder_time, 0 )
XRIF_GET( double, calc_unreorder_rate, 0 )
XRIF_GET( double, calc_decompress_time, 0 )
XRIF_GET( double, calc_decompress_rate, 0 )

#undef XRIF_GET
#undef XRIF_UPDATE
#undef XRIF_SET
