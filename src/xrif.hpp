/** \file xrif.hpp
 * \brief C++17 interface to the XRIF library.
 */
#ifndef xrif_xrif_hpp
#define xrif_xrif_hpp

#include "xrif.h"
#include <utility>

/// Own an XRIF handle for the lifetime of a C++ object.
/** Check status() after construction. Operations preserve the C return values,
 * buffer lifetimes, sizes in bytes and concurrency rules. A failed, closed or
 * moved-from object passes XRIF_NULL_HANDLE to the C API. Finish all calls before
 * moving or destroying the owner. Use close() to observe cleanup errors.
 *
 * \ingroup xrif_interface
 */
class xrif
{
    /** \name Handle - Data
     * @{
     */
    xrif_t       m_id = XRIF_NULL_HANDLE; ///< Exclusively owned registry ID.
    xrif_error_t m_status; ///< Construction status or XRIF_ERROR_INVALID_HANDLE after transfer or release.
                           /// @}

  public:
    /** \name Handle
     * @{
     */
    /// Create a default handle and retain the result of xrif_new() for status().
    xrif() noexcept;

    /// Release the owned handle, if any, ignoring cleanup errors.
    ~xrif() noexcept;

    /// Transfer ownership and leave the source empty.
    xrif( xrif &&other /**< [in/out] Quiescent source object. */ ) noexcept;

    /// Release this object's handle and transfer ownership from another object.
    /** \returns This object. Self-assignment leaves ownership unchanged. */
    xrif &operator=( xrif &&other /**< [in/out] Quiescent source object. */ ) noexcept;

    xrif( const xrif & )            = delete;
    xrif &operator=( const xrif & ) = delete;

    /// Check whether this object owns a handle.
    /** \returns XRIF_NOERROR on success, the creation error from xrif_new() on failure,
     * or XRIF_ERROR_INVALID_HANDLE after transfer or release. Operation errors are returned directly.
     */
    xrif_error_t status() const noexcept
    {
        return m_status;
    }

    /// Release the handle explicitly.
    /** \returns The result of xrif_delete(). XRIF_ERROR_BUSY retains ownership.
     * An empty object returns XRIF_ERROR_INVALID_HANDLE.
     */
    xrif_error_t close() noexcept;
    /// @}

    /** \name Configuration
     * @{
     */
    /// \copybrief xrif_set_size
    /** \returns As documented by \ref xrif_set_size. */
    xrif_error_t set_size( xrif_dimension_t w /**< [in] Width in samples. */,
                           xrif_dimension_t h /**< [in] Height in rows. */,
                           xrif_dimension_t d /**< [in] Planes per frame. */,
                           xrif_dimension_t f /**< [in] Frame count. */,
                           xrif_int_t       c /**< [in] XRIF sample type. */ ) noexcept
    {
        return xrif_set_size( m_id, w, h, d, f, c );
    }

    /// \copybrief xrif_configure
    /** \returns As documented by \ref xrif_configure. */
    xrif_error_t configure( int difference_method /**< [in] Difference method. */,
                            int reorder_method /**< [in] Reorder method. */,
                            int compress_method /**< [in] Compression method. */ ) noexcept
    {
        return xrif_configure( m_id, difference_method, reorder_method, compress_method );
    }

    /// \copybrief xrif_set_timespecs
    /** \returns As documented by \ref xrif_set_timespecs. */
    xrif_error_t set_timespecs( uint32_t               column /**< [in] Zero-based clock column. */,
                                const struct timespec *values /**< [in] Clock vector with count entries. */,
                                size_t                 count /**< [in] Number of elements. */ ) noexcept
    {
        return xrif_set_timespecs( m_id, column, values, count );
    }

    /// \copybrief xrif_get_timespecs
    /** \returns As documented by \ref xrif_get_timespecs. */
    xrif_error_t get_timespecs( uint32_t         column /**< [in] Zero-based clock column. */,
                                struct timespec *values /**< [out] Clock vector with count entries. */,
                                size_t           count /**< [in] Number of elements. */ ) const noexcept
    {
        return xrif_get_timespecs( m_id, column, values, count );
    }

    /// \copybrief xrif_allocate
    /** \returns As documented by \ref xrif_allocate. */
    xrif_error_t allocate() noexcept
    {
        return xrif_allocate( m_id );
    }

    /// \copybrief xrif_reset
    /** \returns As documented by \ref xrif_reset. */
    xrif_error_t reset() noexcept
    {
        return xrif_reset( m_id );
    }

    /// \copybrief xrif_set_difference_method
    /** \returns As documented by \ref xrif_set_difference_method. */
    xrif_error_t set_difference_method( int difference_method /**< [in] Difference method. */ ) noexcept
    {
        return xrif_set_difference_method( m_id, difference_method );
    }

    /// \copybrief xrif_set_mean_size
    /** \returns As documented by \ref xrif_set_mean_size. */
    xrif_error_t
    set_mean_size( xrif_dimension_t frames /**< [in] Maximum samples per mean, zero for all frames. */ ) noexcept
    {
        return xrif_set_mean_size( m_id, frames );
    }

    /// \copybrief xrif_mean_size
    /** \returns As documented by \ref xrif_mean_size. */
    xrif_dimension_t mean_size() const noexcept
    {
        return xrif_mean_size( m_id );
    }

    /// \copybrief xrif_auto_selected
    /** \returns As documented by \ref xrif_auto_selected. */
    int auto_selected() const noexcept
    {
        return xrif_auto_selected( m_id );
    }

    /// \copybrief xrif_set_reorder_method
    /** \returns As documented by \ref xrif_set_reorder_method. */
    xrif_error_t set_reorder_method( int reorder_method /**< [in] Reorder method. */ ) noexcept
    {
        return xrif_set_reorder_method( m_id, reorder_method );
    }

    /// \copybrief xrif_set_compress_method_direction
    /** \returns As documented by \ref xrif_set_compress_method_direction. */
    xrif_error_t set_compress_method_direction( xrif_int_t compress_method /**< [in] Compression method. */,
                                                xrif_int_t compress_direction /**< [in] Codec direction. */ ) noexcept
    {
        return xrif_set_compress_method_direction( m_id, compress_method, compress_direction );
    }

    /// \copybrief xrif_set_compress_method
    /** \returns As documented by \ref xrif_set_compress_method. */
    xrif_error_t set_compress_method( xrif_int_t compress_method /**< [in] Compression method. */ ) noexcept
    {
        return xrif_set_compress_method( m_id, compress_method );
    }

    /// \copybrief xrif_set_decompress_method
    /** \returns As documented by \ref xrif_set_decompress_method. */
    xrif_error_t set_decompress_method( xrif_int_t compress_method /**< [in] Compression method. */ ) noexcept
    {
        return xrif_set_decompress_method( m_id, compress_method );
    }

    /// \copybrief xrif_set_compress_direction
    /** \returns As documented by \ref xrif_set_compress_direction. */
    xrif_error_t set_compress_direction( xrif_int_t compress_direction /**< [in] Codec direction. */ ) noexcept
    {
        return xrif_set_compress_direction( m_id, compress_direction );
    }

    /// \copybrief xrif_set_compress_on_raw
    /** \returns As documented by \ref xrif_set_compress_on_raw. */
    xrif_error_t set_compress_on_raw( unsigned char enabled /**< [in] Nonzero to enable. */ ) noexcept
    {
        return xrif_set_compress_on_raw( m_id, enabled );
    }

    /// \copybrief xrif_compress_on_raw
    /** \returns As documented by \ref xrif_compress_on_raw. */
    unsigned char compress_on_raw() const noexcept
    {
        return xrif_compress_on_raw( m_id );
    }

    /// @}

    /** \name Buffers
     * @{
     */
    /// \copybrief xrif_min_raw_size
    /** \returns As documented by \ref xrif_min_raw_size. */
    size_t min_raw_size() const noexcept
    {
        return xrif_min_raw_size( m_id );
    }

    /// \copybrief xrif_min_reordered_size
    /** \returns As documented by \ref xrif_min_reordered_size. */
    size_t min_reordered_size() const noexcept
    {
        return xrif_min_reordered_size( m_id );
    }

    /// \copybrief xrif_min_compressed_size
    /** \returns As documented by \ref xrif_min_compressed_size. */
    size_t min_compressed_size() const noexcept
    {
        return xrif_min_compressed_size( m_id );
    }

    /// \copybrief xrif_set_raw
    /** \returns As documented by \ref xrif_set_raw. */
    xrif_error_t set_raw( void  *raw /**< [in/out] Caller-owned raw storage. */,
                          size_t size /**< [in] Buffer capacity in bytes. */ ) noexcept
    {
        return xrif_set_raw( m_id, raw, size );
    }

    /// \copybrief xrif_allocate_raw
    /** \returns As documented by \ref xrif_allocate_raw. */
    xrif_error_t allocate_raw() noexcept
    {
        return xrif_allocate_raw( m_id );
    }

    /// \copybrief xrif_own_raw
    /** \returns As documented by \ref xrif_own_raw. */
    unsigned char own_raw() const noexcept
    {
        return xrif_own_raw( m_id );
    }

    /// \copybrief xrif_raw_buffer
    /** \returns As documented by \ref xrif_raw_buffer. */
    char *raw_buffer() const noexcept
    {
        return xrif_raw_buffer( m_id );
    }

    /// \copybrief xrif_raw_buffer_size
    /** \returns As documented by \ref xrif_raw_buffer_size. */
    size_t raw_buffer_size() const noexcept
    {
        return xrif_raw_buffer_size( m_id );
    }

    /// \copybrief xrif_set_reordered
    /** \returns As documented by \ref xrif_set_reordered. */
    xrif_error_t set_reordered( void  *reordered /**< [in/out] Caller-owned reordered storage. */,
                                size_t size /**< [in] Buffer capacity in bytes. */ ) noexcept
    {
        return xrif_set_reordered( m_id, reordered, size );
    }

    /// \copybrief xrif_allocate_reordered
    /** \returns As documented by \ref xrif_allocate_reordered. */
    xrif_error_t allocate_reordered() noexcept
    {
        return xrif_allocate_reordered( m_id );
    }

    /// \copybrief xrif_own_reordered
    /** \returns As documented by \ref xrif_own_reordered. */
    unsigned char own_reordered() const noexcept
    {
        return xrif_own_reordered( m_id );
    }

    /// \copybrief xrif_reordered_buffer
    /** \returns As documented by \ref xrif_reordered_buffer. */
    char *reordered_buffer() const noexcept
    {
        return xrif_reordered_buffer( m_id );
    }

    /// \copybrief xrif_reordered_buffer_size
    /** \returns As documented by \ref xrif_reordered_buffer_size. */
    size_t reordered_buffer_size() const noexcept
    {
        return xrif_reordered_buffer_size( m_id );
    }

    /// \copybrief xrif_set_compressed
    /** \returns As documented by \ref xrif_set_compressed. */
    xrif_error_t set_compressed( void  *compressed /**< [in/out] Caller-owned payload storage. */,
                                 size_t size /**< [in] Buffer capacity in bytes. */ ) noexcept
    {
        return xrif_set_compressed( m_id, compressed, size );
    }

    /// \copybrief xrif_allocate_compressed
    /** \returns As documented by \ref xrif_allocate_compressed. */
    xrif_error_t allocate_compressed() noexcept
    {
        return xrif_allocate_compressed( m_id );
    }

    /// \copybrief xrif_own_compressed
    /** \returns As documented by \ref xrif_own_compressed. */
    unsigned char own_compressed() const noexcept
    {
        return xrif_own_compressed( m_id );
    }

    /// \copybrief xrif_compressed_buffer
    /** \returns As documented by \ref xrif_compressed_buffer. */
    char *compressed_buffer() const noexcept
    {
        return xrif_compressed_buffer( m_id );
    }

    /// \copybrief xrif_compressed_buffer_size
    /** \returns As documented by \ref xrif_compressed_buffer_size. */
    size_t compressed_buffer_size() const noexcept
    {
        return xrif_compressed_buffer_size( m_id );
    }

    /// @}

    /** \name Image properties and options
     * @{
     */
    /// \copybrief xrif_width
    /** \returns As documented by \ref xrif_width. */
    xrif_dimension_t width() const noexcept
    {
        return xrif_width( m_id );
    }

    /// \copybrief xrif_height
    /** \returns As documented by \ref xrif_height. */
    xrif_dimension_t height() const noexcept
    {
        return xrif_height( m_id );
    }

    /// \copybrief xrif_depth
    /** \returns As documented by \ref xrif_depth. */
    xrif_dimension_t depth() const noexcept
    {
        return xrif_depth( m_id );
    }

    /// \copybrief xrif_frames
    /** \returns As documented by \ref xrif_frames. */
    xrif_dimension_t frames() const noexcept
    {
        return xrif_frames( m_id );
    }

    /// \copybrief xrif_type_code
    /** \returns As documented by \ref xrif_type_code. */
    xrif_int_t type_code() const noexcept
    {
        return xrif_type_code( m_id );
    }

    /// \copybrief xrif_data_size
    /** \returns As documented by \ref xrif_data_size. */
    size_t data_size() const noexcept
    {
        return xrif_data_size( m_id );
    }

    /// \copybrief xrif_raw_size
    /** \returns As documented by \ref xrif_raw_size. */
    size_t raw_size() const noexcept
    {
        return xrif_raw_size( m_id );
    }

    /// \copybrief xrif_set_compressed_size
    /** \returns As documented by \ref xrif_set_compressed_size. */
    xrif_error_t set_compressed_size( size_t bytes /**< [in] Encoded payload length in bytes. */ ) noexcept
    {
        return xrif_set_compressed_size( m_id, bytes );
    }

    /// \copybrief xrif_compressed_size
    /** \returns As documented by \ref xrif_compressed_size. */
    size_t compressed_size() const noexcept
    {
        return xrif_compressed_size( m_id );
    }

    /// \copybrief xrif_difference_method
    /** \returns As documented by \ref xrif_difference_method. */
    xrif_int_t difference_method() const noexcept
    {
        return xrif_difference_method( m_id );
    }

    /// \copybrief xrif_reorder_method
    /** \returns As documented by \ref xrif_reorder_method. */
    xrif_int_t reorder_method() const noexcept
    {
        return xrif_reorder_method( m_id );
    }

    /// \copybrief xrif_compress_method
    /** \returns As documented by \ref xrif_compress_method. */
    xrif_int_t compress_method() const noexcept
    {
        return xrif_compress_method( m_id );
    }

    /// \copybrief xrif_compress_direction
    /** \returns As documented by \ref xrif_compress_direction. */
    xrif_int_t compress_direction() const noexcept
    {
        return xrif_compress_direction( m_id );
    }

    /// \copybrief xrif_set_omp_parallel
    /** \returns As documented by \ref xrif_set_omp_parallel. */
    xrif_error_t set_omp_parallel( xrif_int_t enabled /**< [in] Nonzero to enable. */ ) noexcept
    {
        return xrif_set_omp_parallel( m_id, enabled );
    }

    /// \copybrief xrif_omp_parallel
    /** \returns As documented by \ref xrif_omp_parallel. */
    int omp_parallel() const noexcept
    {
        return xrif_omp_parallel( m_id );
    }

    /// \copybrief xrif_set_omp_numthreads
    /** \returns As documented by \ref xrif_set_omp_numthreads. */
    xrif_error_t set_omp_numthreads( xrif_int_t count /**< [in] Requested number of workers. */ ) noexcept
    {
        return xrif_set_omp_numthreads( m_id, count );
    }

    /// \copybrief xrif_omp_numthreads
    /** \returns As documented by \ref xrif_omp_numthreads. */
    int omp_numthreads() const noexcept
    {
        return xrif_omp_numthreads( m_id );
    }

    /// @}

    /** \name Headers
     * @{
     */
    /// \copybrief xrif_write_header
    /** \returns As documented by \ref xrif_write_header. */
    xrif_error_t write_header( char *header /**< [out] Header buffer. */ ) const noexcept
    {
        return xrif_write_header( header, m_id );
    }

    /// \copybrief xrif_write_header_sized
    /** \returns As documented by \ref xrif_write_header_sized. */
    xrif_error_t write_header_sized( char  *header /**< [out] Header buffer. */,
                                     size_t capacity /**< [in] Writable header capacity in bytes. */ ) const noexcept
    {
        return xrif_write_header_sized( header, capacity, m_id );
    }

    /// \copybrief xrif_read_header
    /** \returns As documented by \ref xrif_read_header. */
    xrif_error_t read_header( uint32_t *header_size /**< [out] Header length in bytes. */,
                              char     *header /**< [in] Header buffer. */ ) noexcept
    {
        return xrif_read_header( m_id, header_size, header );
    }

    /// \copybrief xrif_read_header_sized
    /** \returns As documented by \ref xrif_read_header_sized. */
    xrif_error_t read_header_sized( uint32_t   *header_size /**< [out] Header length in bytes. */,
                                    const char *header /**< [in] Header buffer. */,
                                    size_t      available /**< [in] Readable header length in bytes. */ ) noexcept
    {
        return xrif_read_header_sized( m_id, header_size, header, available );
    }

    /// @}

    /** \name Encoding and decoding
     * @{
     */
    /// \copybrief xrif_encode
    /** \returns As documented by \ref xrif_encode. */
    xrif_error_t encode() noexcept
    {
        return xrif_encode( m_id );
    }

    /// \copybrief xrif_encode_auto
    /** \returns As documented by \ref xrif_encode_auto. */
    xrif_error_t encode_auto() noexcept
    {
        return xrif_encode_auto( m_id );
    }

    /// \copybrief xrif_decode
    /** \returns As documented by \ref xrif_decode. */
    xrif_error_t decode() noexcept
    {
        return xrif_decode( m_id );
    }

    /// \copybrief xrif_difference
    /** \returns As documented by \ref xrif_difference. */
    xrif_error_t difference() noexcept
    {
        return xrif_difference( m_id );
    }

    /// \copybrief xrif_undifference
    /** \returns As documented by \ref xrif_undifference. */
    xrif_error_t undifference() noexcept
    {
        return xrif_undifference( m_id );
    }

    /// \copybrief xrif_difference_previous0
    /** \returns As documented by \ref xrif_difference_previous0. */
    xrif_error_t difference_previous0() noexcept
    {
        return xrif_difference_previous0( m_id );
    }

    /// \copybrief xrif_difference_previous
    /** \returns As documented by \ref xrif_difference_previous. */
    xrif_error_t difference_previous() noexcept
    {
        return xrif_difference_previous( m_id );
    }

    /// \copybrief xrif_difference_first
    /** \returns As documented by \ref xrif_difference_first. */
    xrif_error_t difference_first() noexcept
    {
        return xrif_difference_first( m_id );
    }

    /// \copybrief xrif_difference_mean
    /** \returns As documented by \ref xrif_difference_mean. */
    xrif_error_t difference_mean() noexcept
    {
        return xrif_difference_mean( m_id );
    }

    /// \copybrief xrif_difference_pixel0
    /** \returns As documented by \ref xrif_difference_pixel0. */
    xrif_error_t difference_pixel0() noexcept
    {
        return xrif_difference_pixel0( m_id );
    }

    /// \copybrief xrif_difference_pixelL
    /** \returns As documented by \ref xrif_difference_pixelL. */
    xrif_error_t difference_pixelL() noexcept
    {
        return xrif_difference_pixelL( m_id );
    }

    /// \copybrief xrif_difference_bayer
    /** \returns As documented by \ref xrif_difference_bayer. */
    xrif_error_t difference_bayer() noexcept
    {
        return xrif_difference_bayer( m_id );
    }

    /// \copybrief xrif_undifference_previous0
    /** \returns As documented by \ref xrif_undifference_previous0. */
    xrif_error_t undifference_previous0() noexcept
    {
        return xrif_undifference_previous0( m_id );
    }

    /// \copybrief xrif_undifference_previous
    /** \returns As documented by \ref xrif_undifference_previous. */
    xrif_error_t undifference_previous() noexcept
    {
        return xrif_undifference_previous( m_id );
    }

    /// \copybrief xrif_undifference_first
    /** \returns As documented by \ref xrif_undifference_first. */
    xrif_error_t undifference_first() noexcept
    {
        return xrif_undifference_first( m_id );
    }

    /// \copybrief xrif_undifference_mean
    /** \returns As documented by \ref xrif_undifference_mean. */
    xrif_error_t undifference_mean() noexcept
    {
        return xrif_undifference_mean( m_id );
    }

    /// \copybrief xrif_undifference_pixel0
    /** \returns As documented by \ref xrif_undifference_pixel0. */
    xrif_error_t undifference_pixel0() noexcept
    {
        return xrif_undifference_pixel0( m_id );
    }

    /// \copybrief xrif_undifference_pixelL
    /** \returns As documented by \ref xrif_undifference_pixelL. */
    xrif_error_t undifference_pixelL() noexcept
    {
        return xrif_undifference_pixelL( m_id );
    }

    /// @}

    /** \name Reordering
     * @{
     */
    /// \copybrief xrif_reorder(xrif_t)
    /** \returns As documented by \ref xrif_reorder(xrif_t). */
    xrif_error_t reorder() noexcept
    {
        return xrif_reorder( m_id );
    }

    /// \copybrief xrif_unreorder
    /** \returns As documented by \ref xrif_unreorder. */
    xrif_error_t unreorder() noexcept
    {
        return xrif_unreorder( m_id );
    }

    /// \copybrief xrif_reorder_none(xrif_t)
    /** \returns As documented by \ref xrif_reorder_none(xrif_t). */
    xrif_error_t reorder_none() noexcept
    {
        return xrif_reorder_none( m_id );
    }

    /// \copybrief xrif_reorder_bytepack(xrif_t)
    /** \returns As documented by \ref xrif_reorder_bytepack(xrif_t). */
    xrif_error_t reorder_bytepack() noexcept
    {
        return xrif_reorder_bytepack( m_id );
    }

    /// \copybrief xrif_reorder_bytepack_renibble(xrif_t)
    /** \returns As documented by \ref xrif_reorder_bytepack_renibble(xrif_t). */
    xrif_error_t reorder_bytepack_renibble() noexcept
    {
        return xrif_reorder_bytepack_renibble( m_id );
    }

    /// \copybrief xrif_reorder_bitpack(xrif_t)
    /** \returns As documented by \ref xrif_reorder_bitpack(xrif_t). */
    xrif_error_t reorder_bitpack() noexcept
    {
        return xrif_reorder_bitpack( m_id );
    }

    /// \copybrief xrif_unreorder_none
    /** \returns As documented by \ref xrif_unreorder_none. */
    xrif_error_t unreorder_none() noexcept
    {
        return xrif_unreorder_none( m_id );
    }

    /// \copybrief xrif_unreorder_bytepack
    /** \returns As documented by \ref xrif_unreorder_bytepack. */
    xrif_error_t unreorder_bytepack() noexcept
    {
        return xrif_unreorder_bytepack( m_id );
    }

    /// \copybrief xrif_unreorder_bytepack_renibble
    /** \returns As documented by \ref xrif_unreorder_bytepack_renibble. */
    xrif_error_t unreorder_bytepack_renibble() noexcept
    {
        return xrif_unreorder_bytepack_renibble( m_id );
    }

    /// \copybrief xrif_unreorder_bitpack
    /** \returns As documented by \ref xrif_unreorder_bitpack. */
    xrif_error_t unreorder_bitpack() noexcept
    {
        return xrif_unreorder_bitpack( m_id );
    }

    /// @}

    /** \name Compression
     * @{
     */
    /// \copybrief xrif_compress(xrif_t)
    /** \returns As documented by \ref xrif_compress(xrif_t). */
    xrif_error_t compress() noexcept
    {
        return xrif_compress( m_id );
    }

    /// \copybrief xrif_decompress
    /** \returns As documented by \ref xrif_decompress. */
    xrif_error_t decompress() noexcept
    {
        return xrif_decompress( m_id );
    }

    /// \copybrief xrif_compress_none
    /** \returns As documented by \ref xrif_compress_none. */
    xrif_error_t compress_none() noexcept
    {
        return xrif_compress_none( m_id );
    }

    /// \copybrief xrif_decompress_none
    /** \returns As documented by \ref xrif_decompress_none. */
    xrif_error_t decompress_none() noexcept
    {
        return xrif_decompress_none( m_id );
    }

    /// \copybrief xrif_set_lz4_acceleration
    /** \returns As documented by \ref xrif_set_lz4_acceleration. */
    xrif_error_t set_lz4_acceleration( int32_t lz4_accel /**< [in] LZ4 acceleration. */ ) noexcept
    {
        return xrif_set_lz4_acceleration( m_id, lz4_accel );
    }

    /// \copybrief xrif_lz4_acceleration
    /** \returns As documented by \ref xrif_lz4_acceleration. */
    xrif_int_t lz4_acceleration() const noexcept
    {
        return xrif_lz4_acceleration( m_id );
    }

    /// \copybrief xrif_min_compressed_size_lz4
    /** \returns As documented by \ref xrif_min_compressed_size_lz4. */
    size_t min_compressed_size_lz4() const noexcept
    {
        return xrif_min_compressed_size_lz4( m_id );
    }

    /// \copybrief xrif_compress_lz4
    /** \returns As documented by \ref xrif_compress_lz4. */
    xrif_error_t compress_lz4() noexcept
    {
        return xrif_compress_lz4( m_id );
    }

    /// \copybrief xrif_decompress_lz4
    /** \returns As documented by \ref xrif_decompress_lz4. */
    xrif_error_t decompress_lz4() noexcept
    {
        return xrif_decompress_lz4( m_id );
    }

    /// \copybrief xrif_set_lz4hc_level
    /** \returns As documented by \ref xrif_set_lz4hc_level. */
    xrif_error_t set_lz4hc_level( int32_t lz4hc_clevel /**< [in] LZ4HC level. */ ) noexcept
    {
        return xrif_set_lz4hc_level( m_id, lz4hc_clevel );
    }

    /// \copybrief xrif_lz4hc_level
    /** \returns As documented by \ref xrif_lz4hc_level. */
    xrif_int_t lz4hc_level() const noexcept
    {
        return xrif_lz4hc_level( m_id );
    }

    /// \copybrief xrif_min_compressed_size_lz4hc
    /** \returns As documented by \ref xrif_min_compressed_size_lz4hc. */
    size_t min_compressed_size_lz4hc() const noexcept
    {
        return xrif_min_compressed_size_lz4hc( m_id );
    }

    /// \copybrief xrif_compress_lz4hc
    /** \returns As documented by \ref xrif_compress_lz4hc. */
    xrif_error_t compress_lz4hc() noexcept
    {
        return xrif_compress_lz4hc( m_id );
    }

    /// \copybrief xrif_decompress_lz4hc
    /** \returns As documented by \ref xrif_decompress_lz4hc. */
    xrif_error_t decompress_lz4hc() noexcept
    {
        return xrif_decompress_lz4hc( m_id );
    }

    /// \copybrief xrif_set_fastlz_level
    /** \returns As documented by \ref xrif_set_fastlz_level. */
    xrif_error_t set_fastlz_level( int32_t fastlz_lev /**< [in] FastLZ level. */ ) noexcept
    {
        return xrif_set_fastlz_level( m_id, fastlz_lev );
    }

    /// \copybrief xrif_fastlz_level
    /** \returns As documented by \ref xrif_fastlz_level. */
    xrif_int_t fastlz_level() const noexcept
    {
        return xrif_fastlz_level( m_id );
    }

    /// \copybrief xrif_min_compressed_size_fastlz
    /** \returns As documented by \ref xrif_min_compressed_size_fastlz. */
    size_t min_compressed_size_fastlz() const noexcept
    {
        return xrif_min_compressed_size_fastlz( m_id );
    }

    /// \copybrief xrif_compress_fastlz
    /** \returns As documented by \ref xrif_compress_fastlz. */
    xrif_error_t compress_fastlz() noexcept
    {
        return xrif_compress_fastlz( m_id );
    }

    /// \copybrief xrif_decompress_fastlz
    /** \returns As documented by \ref xrif_decompress_fastlz. */
    xrif_error_t decompress_fastlz() noexcept
    {
        return xrif_decompress_fastlz( m_id );
    }

    /// \copybrief xrif_setup_zstd
    /** \returns As documented by \ref xrif_setup_zstd. */
    xrif_error_t setup_zstd() noexcept
    {
        return xrif_setup_zstd( m_id );
    }

    /// \copybrief xrif_shutdown_zstd
    /** \returns As documented by \ref xrif_shutdown_zstd. */
    xrif_error_t shutdown_zstd() noexcept
    {
        return xrif_shutdown_zstd( m_id );
    }

    /// \copybrief xrif_set_zstd_level
    /** \returns As documented by \ref xrif_set_zstd_level. */
    xrif_error_t set_zstd_level( int32_t zstd_lev /**< [in] Zstandard level. */ ) noexcept
    {
        return xrif_set_zstd_level( m_id, zstd_lev );
    }

    /// \copybrief xrif_zstd_cctx
    /** \returns As documented by \ref xrif_zstd_cctx. */
    ZSTD_CCtx *zstd_cctx() const noexcept
    {
        return xrif_zstd_cctx( m_id );
    }

    /// \copybrief xrif_zstd_dctx
    /** \returns As documented by \ref xrif_zstd_dctx. */
    ZSTD_DCtx *zstd_dctx() const noexcept
    {
        return xrif_zstd_dctx( m_id );
    }

    /// \copybrief xrif_zstd_level
    /** \returns As documented by \ref xrif_zstd_level. */
    xrif_int_t zstd_level() const noexcept
    {
        return xrif_zstd_level( m_id );
    }

    /// \copybrief xrif_min_compressed_size_zstd
    /** \returns As documented by \ref xrif_min_compressed_size_zstd. */
    size_t min_compressed_size_zstd() const noexcept
    {
        return xrif_min_compressed_size_zstd( m_id );
    }

    /// \copybrief xrif_compress_zstd
    /** \returns As documented by \ref xrif_compress_zstd. */
    xrif_error_t compress_zstd() noexcept
    {
        return xrif_compress_zstd( m_id );
    }

    /// \copybrief xrif_decompress_zstd
    /** \returns As documented by \ref xrif_decompress_zstd. */
    xrif_error_t decompress_zstd() noexcept
    {
        return xrif_decompress_zstd( m_id );
    }

    /// \copybrief xrif_setup_zlib
    /** \returns As documented by \ref xrif_setup_zlib. */
    xrif_error_t setup_zlib() noexcept
    {
        return xrif_setup_zlib( m_id );
    }

    /// \copybrief xrif_shutdown_zlib
    /** \returns As documented by \ref xrif_shutdown_zlib. */
    xrif_error_t shutdown_zlib() noexcept
    {
        return xrif_shutdown_zlib( m_id );
    }

    /// \copybrief xrif_set_zlib_adaptive
    /** \returns As documented by \ref xrif_set_zlib_adaptive. */
    xrif_error_t set_zlib_adaptive( xrif_int_t enabled /**< [in] Nonzero to enable. */ ) noexcept
    {
        return xrif_set_zlib_adaptive( m_id, enabled );
    }

    /// \copybrief xrif_zlib_adaptive
    /** \returns As documented by \ref xrif_zlib_adaptive. */
    int zlib_adaptive() const noexcept
    {
        return xrif_zlib_adaptive( m_id );
    }

    /// \copybrief xrif_set_zlib_level
    /** \returns As documented by \ref xrif_set_zlib_level. */
    xrif_error_t set_zlib_level( xrif_int_t zlib_lev /**< [in] zlib level. */ ) noexcept
    {
        return xrif_set_zlib_level( m_id, zlib_lev );
    }

    /// \copybrief xrif_set_zlib_strategy
    /** \returns As documented by \ref xrif_set_zlib_strategy. */
    xrif_error_t set_zlib_strategy( xrif_int_t zlib_strat /**< [in] zlib strategy. */ ) noexcept
    {
        return xrif_set_zlib_strategy( m_id, zlib_strat );
    }

    /// \copybrief xrif_zlib_stream
    /** \returns As documented by \ref xrif_zlib_stream. */
    z_stream *zlib_stream() const noexcept
    {
        return xrif_zlib_stream( m_id );
    }

    /// \copybrief xrif_zlib_level
    /** \returns As documented by \ref xrif_zlib_level. */
    xrif_int_t zlib_level() const noexcept
    {
        return xrif_zlib_level( m_id );
    }

    /// \copybrief xrif_zlib_strategy
    /** \returns As documented by \ref xrif_zlib_strategy. */
    xrif_int_t zlib_strategy() const noexcept
    {
        return xrif_zlib_strategy( m_id );
    }

    /// \copybrief xrif_min_compressed_size_zlib
    /** \returns As documented by \ref xrif_min_compressed_size_zlib. */
    size_t min_compressed_size_zlib() const noexcept
    {
        return xrif_min_compressed_size_zlib( m_id );
    }

    /// \copybrief xrif_compress_zlib
    /** \returns As documented by \ref xrif_compress_zlib. */
    xrif_error_t compress_zlib() noexcept
    {
        return xrif_compress_zlib( m_id );
    }

    /// \copybrief xrif_decompress_zlib
    /** \returns As documented by \ref xrif_decompress_zlib. */
    xrif_error_t decompress_zlib() noexcept
    {
        return xrif_decompress_zlib( m_id );
    }

    /// @}

    /** \name Performance
     * @{
     */
    /// \copybrief xrif_set_calc_performance
    /** \returns As documented by \ref xrif_set_calc_performance. */
    xrif_error_t set_calc_performance( unsigned char enabled /**< [in] Nonzero to enable. */ ) noexcept
    {
        return xrif_set_calc_performance( m_id, enabled );
    }

    /// \copybrief xrif_calc_performance
    /** \returns As documented by \ref xrif_calc_performance. */
    unsigned char calc_performance() const noexcept
    {
        return xrif_calc_performance( m_id );
    }

    /// \copybrief xrif_compression_ratio
    /** \returns As documented by \ref xrif_compression_ratio. */
    double compression_ratio() const noexcept
    {
        return xrif_compression_ratio( m_id );
    }

    /// \copybrief xrif_encode_time
    /** \returns As documented by \ref xrif_encode_time. */
    double encode_time() const noexcept
    {
        return xrif_encode_time( m_id );
    }

    /// \copybrief xrif_encode_rate
    /** \returns As documented by \ref xrif_encode_rate. */
    double encode_rate() const noexcept
    {
        return xrif_encode_rate( m_id );
    }

    /// \copybrief xrif_difference_time
    /** \returns As documented by \ref xrif_difference_time. */
    double difference_time() const noexcept
    {
        return xrif_difference_time( m_id );
    }

    /// \copybrief xrif_difference_rate
    /** \returns As documented by \ref xrif_difference_rate. */
    double difference_rate() const noexcept
    {
        return xrif_difference_rate( m_id );
    }

    /// \copybrief xrif_reorder_time
    /** \returns As documented by \ref xrif_reorder_time. */
    double reorder_time() const noexcept
    {
        return xrif_reorder_time( m_id );
    }

    /// \copybrief xrif_reorder_rate
    /** \returns As documented by \ref xrif_reorder_rate. */
    double reorder_rate() const noexcept
    {
        return xrif_reorder_rate( m_id );
    }

    /// \copybrief xrif_compress_time
    /** \returns As documented by \ref xrif_compress_time. */
    double compress_time() const noexcept
    {
        return xrif_compress_time( m_id );
    }

    /// \copybrief xrif_compress_rate
    /** \returns As documented by \ref xrif_compress_rate. */
    double compress_rate() const noexcept
    {
        return xrif_compress_rate( m_id );
    }

    /// \copybrief xrif_decode_time
    /** \returns As documented by \ref xrif_decode_time. */
    double decode_time() const noexcept
    {
        return xrif_decode_time( m_id );
    }

    /// \copybrief xrif_decode_rate
    /** \returns As documented by \ref xrif_decode_rate. */
    double decode_rate() const noexcept
    {
        return xrif_decode_rate( m_id );
    }

    /// \copybrief xrif_decompress_time
    /** \returns As documented by \ref xrif_decompress_time. */
    double decompress_time() const noexcept
    {
        return xrif_decompress_time( m_id );
    }

    /// \copybrief xrif_decompress_rate
    /** \returns As documented by \ref xrif_decompress_rate. */
    double decompress_rate() const noexcept
    {
        return xrif_decompress_rate( m_id );
    }

    /// \copybrief xrif_unreorder_time
    /** \returns As documented by \ref xrif_unreorder_time. */
    double unreorder_time() const noexcept
    {
        return xrif_unreorder_time( m_id );
    }

    /// \copybrief xrif_unreorder_rate
    /** \returns As documented by \ref xrif_unreorder_rate. */
    double unreorder_rate() const noexcept
    {
        return xrif_unreorder_rate( m_id );
    }

    /// \copybrief xrif_undifference_time
    /** \returns As documented by \ref xrif_undifference_time. */
    double undifference_time() const noexcept
    {
        return xrif_undifference_time( m_id );
    }

    /// \copybrief xrif_undifference_rate
    /** \returns As documented by \ref xrif_undifference_rate. */
    double undifference_rate() const noexcept
    {
        return xrif_undifference_rate( m_id );
    }

    /// \copybrief xrif_ts_difference_start
    /** \returns As documented by \ref xrif_ts_difference_start. */
    struct timespec ts_difference_start() const noexcept
    {
        return xrif_ts_difference_start( m_id );
    }

    /// \copybrief xrif_ts_reorder_start
    /** \returns As documented by \ref xrif_ts_reorder_start. */
    struct timespec ts_reorder_start() const noexcept
    {
        return xrif_ts_reorder_start( m_id );
    }

    /// \copybrief xrif_ts_compress_start
    /** \returns As documented by \ref xrif_ts_compress_start. */
    struct timespec ts_compress_start() const noexcept
    {
        return xrif_ts_compress_start( m_id );
    }

    /// \copybrief xrif_ts_compress_done
    /** \returns As documented by \ref xrif_ts_compress_done. */
    struct timespec ts_compress_done() const noexcept
    {
        return xrif_ts_compress_done( m_id );
    }

    /// \copybrief xrif_ts_decompress_start
    /** \returns As documented by \ref xrif_ts_decompress_start. */
    struct timespec ts_decompress_start() const noexcept
    {
        return xrif_ts_decompress_start( m_id );
    }

    /// \copybrief xrif_ts_unreorder_start
    /** \returns As documented by \ref xrif_ts_unreorder_start. */
    struct timespec ts_unreorder_start() const noexcept
    {
        return xrif_ts_unreorder_start( m_id );
    }

    /// \copybrief xrif_ts_undifference_start
    /** \returns As documented by \ref xrif_ts_undifference_start. */
    struct timespec ts_undifference_start() const noexcept
    {
        return xrif_ts_undifference_start( m_id );
    }

    /// \copybrief xrif_ts_undifference_done
    /** \returns As documented by \ref xrif_ts_undifference_done. */
    struct timespec ts_undifference_done() const noexcept
    {
        return xrif_ts_undifference_done( m_id );
    }

    /// \copybrief xrif_calc_compression_ratio
    /** \returns As documented by \ref xrif_calc_compression_ratio. */
    double calc_compression_ratio() const noexcept
    {
        return xrif_calc_compression_ratio( m_id );
    }

    /// \copybrief xrif_calc_encode_time
    /** \returns As documented by \ref xrif_calc_encode_time. */
    double calc_encode_time() const noexcept
    {
        return xrif_calc_encode_time( m_id );
    }

    /// \copybrief xrif_calc_encode_rate
    /** \returns As documented by \ref xrif_calc_encode_rate. */
    double calc_encode_rate() const noexcept
    {
        return xrif_calc_encode_rate( m_id );
    }

    /// \copybrief xrif_calc_difference_time
    /** \returns As documented by \ref xrif_calc_difference_time. */
    double calc_difference_time() const noexcept
    {
        return xrif_calc_difference_time( m_id );
    }

    /// \copybrief xrif_calc_difference_rate
    /** \returns As documented by \ref xrif_calc_difference_rate. */
    double calc_difference_rate() const noexcept
    {
        return xrif_calc_difference_rate( m_id );
    }

    /// \copybrief xrif_calc_reorder_time
    /** \returns As documented by \ref xrif_calc_reorder_time. */
    double calc_reorder_time() const noexcept
    {
        return xrif_calc_reorder_time( m_id );
    }

    /// \copybrief xrif_calc_reorder_rate
    /** \returns As documented by \ref xrif_calc_reorder_rate. */
    double calc_reorder_rate() const noexcept
    {
        return xrif_calc_reorder_rate( m_id );
    }

    /// \copybrief xrif_calc_compress_time
    /** \returns As documented by \ref xrif_calc_compress_time. */
    double calc_compress_time() const noexcept
    {
        return xrif_calc_compress_time( m_id );
    }

    /// \copybrief xrif_calc_compress_rate
    /** \returns As documented by \ref xrif_calc_compress_rate. */
    double calc_compress_rate() const noexcept
    {
        return xrif_calc_compress_rate( m_id );
    }

    /// \copybrief xrif_calc_decode_time
    /** \returns As documented by \ref xrif_calc_decode_time. */
    double calc_decode_time() const noexcept
    {
        return xrif_calc_decode_time( m_id );
    }

    /// \copybrief xrif_calc_decode_rate
    /** \returns As documented by \ref xrif_calc_decode_rate. */
    double calc_decode_rate() const noexcept
    {
        return xrif_calc_decode_rate( m_id );
    }

    /// \copybrief xrif_calc_undifference_time
    /** \returns As documented by \ref xrif_calc_undifference_time. */
    double calc_undifference_time() const noexcept
    {
        return xrif_calc_undifference_time( m_id );
    }

    /// \copybrief xrif_calc_undifference_rate
    /** \returns As documented by \ref xrif_calc_undifference_rate. */
    double calc_undifference_rate() const noexcept
    {
        return xrif_calc_undifference_rate( m_id );
    }

    /// \copybrief xrif_calc_unreorder_time
    /** \returns As documented by \ref xrif_calc_unreorder_time. */
    double calc_unreorder_time() const noexcept
    {
        return xrif_calc_unreorder_time( m_id );
    }

    /// \copybrief xrif_calc_unreorder_rate
    /** \returns As documented by \ref xrif_calc_unreorder_rate. */
    double calc_unreorder_rate() const noexcept
    {
        return xrif_calc_unreorder_rate( m_id );
    }

    /// \copybrief xrif_calc_decompress_time
    /** \returns As documented by \ref xrif_calc_decompress_time. */
    double calc_decompress_time() const noexcept
    {
        return xrif_calc_decompress_time( m_id );
    }

    /// \copybrief xrif_calc_decompress_rate
    /** \returns As documented by \ref xrif_calc_decompress_rate. */
    double calc_decompress_rate() const noexcept
    {
        return xrif_calc_decompress_rate( m_id );
    }

    /// @}

    /** \name Utilities
     * @{
     */
    /// \copybrief xrif_typesize
    /** \returns As documented by \ref xrif_typesize. */
    static size_t typesize( xrif_int_t type_code /**< [in] Sample type. */ ) noexcept
    {
        return xrif_typesize( type_code );
    }

    /// \copybrief xrif_ts_difference
    /** \returns As documented by \ref xrif_ts_difference. */
    static double ts_difference( struct timespec *ts1 /**< [in] End time or nullptr. */,
                                 struct timespec *ts0 /**< [in] Start time or nullptr. */ ) noexcept
    {
        return xrif_ts_difference( ts1, ts0 );
    }

    /// \copybrief xrif_difference_method_string
    /** \returns As documented by \ref xrif_difference_method_string. */
    static const char *difference_method_string( int method /**< [in] Method identifier. */ ) noexcept
    {
        return xrif_difference_method_string( method );
    }

    /// \copybrief xrif_reorder_method_string
    /** \returns As documented by \ref xrif_reorder_method_string. */
    static const char *reorder_method_string( int method /**< [in] Method identifier. */ ) noexcept
    {
        return xrif_reorder_method_string( method );
    }

    /// \copybrief xrif_compress_method_string
    /** \returns As documented by \ref xrif_compress_method_string. */
    static const char *compress_method_string( int method /**< [in] Method identifier. */ ) noexcept
    {
        return xrif_compress_method_string( method );
    }

    /// @}
};

inline xrif::xrif() noexcept : m_status( xrif_new( &m_id ) )
{
}

inline xrif::~xrif() noexcept
{
    if( m_id )
        close();
}

inline xrif::xrif( xrif &&other ) noexcept
    : m_id( std::exchange( other.m_id, XRIF_NULL_HANDLE ) ),
      m_status( std::exchange( other.m_status, XRIF_ERROR_INVALID_HANDLE ) )
{
}

inline xrif &xrif::operator=( xrif &&other ) noexcept
{
    if( this != &other )
    {
        if( m_id )
            close();
        m_id     = std::exchange( other.m_id, XRIF_NULL_HANDLE );
        m_status = std::exchange( other.m_status, XRIF_ERROR_INVALID_HANDLE );
    }
    return *this;
}

inline xrif_error_t xrif::close() noexcept
{
    xrif_error_t result = xrif_delete( m_id );
    if( result != XRIF_ERROR_BUSY )
    {
        m_id     = XRIF_NULL_HANDLE;
        m_status = XRIF_ERROR_INVALID_HANDLE;
    }
    return result;
}

#endif
