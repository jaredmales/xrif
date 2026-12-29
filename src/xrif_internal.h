/** \file xrif_internal.h
 * \brief Private handle and implementations called with registry access already held.
 */
#ifndef xrif_xrif_internal_h
#define xrif_xrif_internal_h

#include "xrif.h"

#if defined( _WIN32 )
    #define XRIF_EXPORT __declspec( dllexport )
#elif defined( __GNUC__ )
    #define XRIF_EXPORT __attribute__( ( visibility( "default" ) ) )
#else
    #define XRIF_EXPORT
#endif

#if XRIF_HAVE_ZLIB
/// Cached output capacity and the configuration that produced it.
typedef struct
{
    size_t m_bytes; ///< Zero means no cached bound.
    size_t m_input;
    int    m_level;
    int    m_strategy;
} xrif_zlib_bound;
#endif

/// Per-handle configuration and owned resources. Synchronization belongs to the registry.
typedef struct
{
    /** \name Data Dimensions
     * @{
     */

    xrif_dimension_t m_width;  ///< The width of a single image, in pixels
    xrif_dimension_t m_height; ///< The height of a single image, in pixels
    xrif_dimension_t m_depth;  ///< The depth of a single image, in pixels
    xrif_dimension_t m_frames; ///< The number of frames in the stream

    xrif_int_t m_type_code; ///< The code specifying the data type of the pixels

    size_t m_data_size; ///< The size of the pixels, bytes.  This corresponds to `sizeof(type)`.

    size_t m_raw_size; ///< Size of the stream before compression.  Set dynamically by xrif_set_size or from header.

    /// Payload length in bytes, set by compression, header parsing or \ref xrif_set_compressed_size.
    /** Before decoding, the caller must have read this many bytes into the selected source.
     * This is not allocation capacity; see \ref xrif_decoder_buffers.
     */
    size_t m_compressed_size;

    ///@}

    /** \name xrif sequence configuration Data
     * @{
     */

    xrif_int_t       m_difference_method;  ///< The difference method to use.
    int              m_auto_selected;      ///< Last successful encoding or parsed header used AUTO.
    int              m_default_difference; ///< 0 fixed, 1 implicit default, 2 explicit MEAN including wide integers.
    xrif_dimension_t m_mean_size;          ///< Encoder sample limit, or zero for all frames.

    xrif_int_t m_reorder_method; ///< The method to use for bit reordering.

    xrif_int_t m_compress_method; ///< The compression method used.

    xrif_int_t m_compress_direction; ///< The compression direction.

    ///@}

    /** \name LZ4 configuration Data
     * @{
     */

    xrif_int_t
        m_lz4_acceleration; ///< LZ4 acceleration parameter, >=1, higher is faster with less comporession.  Default is 1.

    ///@}

    /** \name LZ4 HC configuration Data
     * @{
     */

    xrif_int_t m_lz4hc_level; ///< LZ4 HC compression level.  1 <= clevel <= 12.  Default is 9.

    ///@}

    /** \name FastLZ configuration Data
     * @{
     */

    xrif_int_t m_fastlz_level; ///< FastLZ compression level.
    /**< According to the docs, 1 = faster, lower compression,  2 = slower, better compression.
                         *  No other valid values.  xrif default is 2, which seems to be faster for large image cubes.
                         */

    ///@}

    /** \name zlib configuration Data
     * @{
     */

    z_stream *m_zlib_stream; ///< zlib stream structure, holds the compression/decompression configuration
                             /**< Is allocated and configured when the compression method is set to zlib.
                         */

    int m_zlib_adaptive; ///< Adaptive RLE encoding preference stored in version 1.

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
                                 * Z_RLE is the default, set by XRIF_ZLIB_STRATEGY_DEFAULT.
                                 */
    ///@}

    /** \name zstd configuration Data
     * @{
     */

    ZSTD_CCtx *m_zstd_cctx; ///< zstd compression context.

    ZSTD_DCtx *m_zstd_dctx; ///< zstd decompression context.

    xrif_int_t
        m_zstd_level; ///< zstd compression level.  Positive values can only go to +22. This can be negative down to -131072.

    ///@}

    /** \name OpenMP Configuration Data
     * @{
     */

    xrif_int_t m_omp_parallel; ///< Flag controlling whether OMP parallelization is used to speed up xrif processing.
                               /**< This has no effect if XRIF_NO_OMP is defined at compile time,
                                  *   which completely removes OMP code. Default is 0.
                                  */

    xrif_int_t m_omp_numthreads; ///< Stored thread count, default 1. Current loops use the OpenMP runtime's team size.

    ///@}

    /** \name Working Memory Data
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

    unsigned char m_own_reordered; ///< True when the handle owns and releases the reordered buffer.
    char *m_reordered_buffer;      ///< Reordered representation, including method padding; decompression destination.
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

    /** \name Performance Measurements Data
     * @{
     */
    unsigned char m_calc_performance; ///< Cache successful encode and decode measurements. Default is true.

    double m_compression_ratio; ///< The compression ratio, calculated as output-size/input-size
    double m_encode_time;       ///< Time in seconds taken to encode the data
    double m_encode_rate;       ///< Rate at which the data was encoded in bytes per second
    double m_difference_time;   ///< Time in seconds taken to difference the data
    double m_difference_rate;   ///< Rate at which the data was differenced in bytes per second
    double m_reorder_time;      ///< Time in seconds taken to reorder the data
    double m_reorder_rate;      ///< Rate at which the data was reordered in bytes per second
    double m_compress_time;     ///< Time in seconds taken to compress the data
    double m_compress_rate;     ///< Rate at which the data was compressed in bytes per second

    struct timespec
        m_ts_difference_start; ///< Timespec used to mark the beginning of differencing, which is also the beginning of encoding
    struct timespec
        m_ts_reorder_start; ///< Timespec used to mark the beginning of reordering, which is the end of differencing
    struct timespec
        m_ts_compress_start; ///< Timespec used to mark the beginning of compression, which is the end of reordering
    struct timespec m_ts_compress_done; ///< Timespec used to mark the end of compression and encoding

    struct timespec
        m_ts_decompress_start; ///< Timespec used to mark the beginning of decompression, which is also the beginning of decoding
    struct timespec
        m_ts_unreorder_start; ///< Timespec used to mark the beginning of unreordering, which is the end of decompression
    struct timespec
        m_ts_undifference_start; ///< Timespec used to mark the beginning of undifferencing, which is the end of unreordering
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

#if XRIF_HAVE_ZLIB
    xrif_zlib_bound m_zlib_bound; ///< Updated only during exclusive configuration.
#endif
} xrif_handle;

/// An internal pointer usable only while the corresponding public call holds access.
typedef xrif_handle *xrif_context;

/// Read an unsigned wire integer. Legacy version 0 used native byte order for 2 or 4 bytes.
uint64_t xrif_header_get( const char *header, size_t offset, size_t width, int legacy );
/// Store an unsigned version-1 integer in little-endian order without alignment assumptions.
void xrif_header_put( char *header, size_t offset, size_t width, uint64_t value );

/// Return the maximum chunked Rice payload size in bytes or zero for invalid geometry or settings.
size_t xrif_rice_bound( xrif_context handle );

/// Perform Rice compression or decompression for signed and unsigned 16-bit integers.
/** Full encode/decode calls validate raw storage before entry. Staged calls use reordered pixels.
 * Requires NONE for both transforms. The caller retains buffer ownership. Errors can leave partial output.
 *
 * \returns \ref XRIF_NOERROR on success.
 * \returns \ref XRIF_ERROR_NULLPTR or \ref XRIF_ERROR_NOT_SETUP for a missing context, geometry or buffer.
 * \returns \ref XRIF_ERROR_INVALIDCONFIG or \ref XRIF_ERROR_INVALID_TYPE for incompatible transforms or samples.
 * \returns \ref XRIF_ERROR_INVALID_SIZE for invalid extents or chunk lengths.
 * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE for insufficient buffer capacity.
 * \returns \ref XRIF_ERROR_MALLOC for a failed offset allocation.
 * \returns \ref XRIF_ERROR_FAILURE on encode failure or \ref XRIF_ERROR_LIBERR for a malformed stream.
 *
 * \ingroup xrif_compress
 */
xrif_error_t xrif_rice_transfer( xrif_context handle, int decoding, int full );

#if XRIF_HAVE_XZ
/// Return the XZ output capacity in bytes, or zero for an invalid size.
size_t xrif_xz_bound( xrif_context handle );

/// Transfer a single XZ stream with exclusive access to the configured buffers.
xrif_error_t xrif_xz_transfer( xrif_context handle, int decoding );
#endif

/// Return the maximum hybrid payload size, or zero for unavailable codecs or an incompatible layout.
size_t xrif_hybrid_bound( xrif_context handle );

/// Compress or decompress hybrid BITPACK data for signed and unsigned 16-bit integers.
/** The caller holds exclusive access. See \ref xrif_decoder_buffers for buffer selection.
 * Compression requires the full bound and reports zero bytes if a plane encoder fails.
 * After a codec failure, discard partial output. The input and buffer ownership are unchanged.
 *
 * \returns \ref XRIF_NOERROR on success.
 * \returns \ref XRIF_ERROR_NOTIMPL if either library is unavailable.
 * \returns \ref XRIF_ERROR_NULLPTR if the context is null in an enabled build.
 * \returns \ref XRIF_ERROR_INVALIDCONFIG for the wrong direction, type or reorder method.
 * \returns \ref XRIF_ERROR_NOT_SETUP for missing geometry or buffers.
 * \returns \ref XRIF_ERROR_INVALID_TYPE for an unknown type.
 * \returns \ref XRIF_ERROR_INVALID_SIZE for invalid geometry, payload lengths or decoded sizes.
 * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE for undersized buffers.
 * \returns \ref XRIF_ERROR_LIBERR if a plane codec fails.
 *
 * \ingroup xrif_compress
 */
xrif_error_t xrif_hybrid_transfer( xrif_context handle, int decoding );

/// Allocate and initialize a private context before publishing its slot.
xrif_error_t xrif_impl_new( xrif_context *handle_ptr );
/// Destroy an unpublished context, including any owned buffers.
xrif_error_t xrif_impl_delete( xrif_context handle );
/// Set initial values on fresh storage or after releasing all resources.
xrif_error_t xrif_impl_initialize_handle( xrif_context handle );

#if XRIF_HAVE_ZLIB
/// Process one zlib stream in bounded API windows, retaining size_t totals across calls.
/** Each call offers at most UINT_MAX bytes. The wire representation remains a single
 * zlib stream; no XRIF framing or chunks are added. A one-byte scratch destination
 * lets inflate consume a trailer after filling the expected output exactly.
 * Supply initialized stream storage and disjoint buffers. Discard partial output on failure.
 *
 * \returns \ref XRIF_NOERROR when the complete stream was transferred.
 * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE for a full compression destination.
 * \returns \ref XRIF_ERROR_INVALID_SIZE for leftover input or incorrect decoded size.
 * \returns \ref XRIF_ERROR_LIBERR for a zlib error or lack of progress.
 *
 * \ingroup compress_zlib
 */
xrif_error_t xrif_zlib_transfer( z_stream   *stream,
                                 const char *input,
                                 size_t      input_bytes,
                                 char       *output,
                                 size_t      output_bytes,
                                 int         decoding,
                                 size_t     *produced );

/// Update the bound during exclusive configuration. A missing geometry invalidates it.
void xrif_refresh_zlib_bound( xrif_context handle, z_stream *fresh_deflater );

/// Estimate whether to store a byte range literally instead of using zlib RLE.
/** Sample 256 spans of 16 bytes. Return zero for ranges below 8192 bytes, sampled
 * runs of four identical bytes or too many equal pairs. Among 4096 independent
 * uniform bytes the expected pair count is 4096 * 4095 / (2 * 256) = 32760.
 * Allow excess_percent (0 to 100) above that count.
 */
int xrif_zlib_store_sample( const unsigned char *input, size_t bytes, unsigned excess_percent );

/// Compress validated, disjoint buffers with adaptive zlib blocks.
/** The caller holds exclusive access. Read bytes from the reordered buffer and write at most
 * capacity bytes. Return the stream length or zero to retry with the ordinary encoder.
 * Partial output on retry must be discarded. The reordered source is unchanged.
 */
size_t xrif_zlib_adaptive_encode( xrif_context handle, size_t bytes, unsigned char *output, size_t capacity );
#endif

/// Perform previous-frame differencing and bytepack reordering for signed and unsigned 16-bit integers.
/** The caller must hold exclusive handle access and supply at least two frames.
 * Write the differences directly into byte planes, leaving the raw input unchanged.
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
xrif_error_t xrif_pack_previous_bytepack( xrif_context handle );

/// Perform previous-frame differencing and bytepack-renibble reordering for signed and unsigned 16-bit integers.
/** The caller must hold exclusive handle access and supply at least two frames.
 * Pack the differences directly into byte and nibble planes, leaving the raw input unchanged.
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
xrif_error_t xrif_pack_previous_renibble( xrif_context handle );

/// Difference or reconstruct the complete integer MEAN stream, optionally fused with BITPACK.
xrif_error_t xrif_mean_transform( xrif_context handle, int inverse, int packed );

/// Choose PREVIOUS, PIXELL or MEAN for validated integer raw data using plane and frame sizes in samples.
int xrif_choose_predictor( xrif_context handle, size_t plane, size_t frame );
/// Predict or reconstruct each integer plane independently with Paeth.
xrif_error_t xrif_paeth_transform( xrif_context handle, int inverse );

/// Apply the spatial predictor selected by the MEAN variant to a single-frame view.
xrif_error_t xrif_reference_transform( xrif_context handle, int inverse );

/// Apply or undo second differences on columns of normalized timestamps.
xrif_error_t xrif_timespec_transform( xrif_context handle, int inverse );

/// Pack or unpack signed and unsigned 32-bit and 64-bit integers in independent groups.
xrif_error_t xrif_wide_pack( xrif_context handle, int method, int inverse );

/// Apply or reverse the temporal reference for wide integer samples.
xrif_error_t xrif_wide_mean( xrif_context handle, int inverse );

/// Select a wide integer predictor using sampled folded residuals.
int xrif_wide_predictor( xrif_context handle, size_t plane, size_t frame, int consider_mean );

/// Pack or unpack 16-bit integers with optional PREVIOUS or PIXELL differencing.
/** The caller holds exclusive access to a little-endian INT16 or UINT16 series with NONE, PREVIOUS or PIXELL.
 * Packing reads the original pixels without modifying them. Unpacking reconstructs the raw pixels directly.
 * See \ref xrif_transform_buffers for byte capacities.
 *
 * \returns \ref XRIF_NOERROR on success.
 * \returns \ref XRIF_ERROR_NULLPTR if the context is null.
 * \returns \ref XRIF_ERROR_NOT_SETUP for incomplete geometry or missing buffers.
 * \returns \ref XRIF_ERROR_INVALID_TYPE for an unknown type or a sample width other than two bytes.
 * \returns \ref XRIF_ERROR_INVALID_SIZE for inconsistent sizes, overflow or overlapping planes.
 * \returns \ref XRIF_ERROR_INSUFFICIENT_SIZE for insufficient raw or reordered capacity.
 *
 * \ingroup xrif_reorder_bitpack
 */
xrif_error_t xrif_bitpack_predict( xrif_context handle, /**< [in/out] Context with disjoint transform buffers. */
                                   int unpack /**< [in] Nonzero to unpack and reconstruct the original pixels. */ );

/// Private counterparts of the public operations use pointers and never reacquire the registry.
#define XRIF_ID xrif_context
#define XRIF_OPERATION( type, name, access, failure, params, args ) type xrif_impl_##name params;
#include "xrif_operations.h"
#undef XRIF_OPERATION
#undef XRIF_ID

#endif
