/** \file xrif_test_cpp.cpp
 * \brief Test the C++17 owner and the return values of the C interface.
 */
#include "xrif.hpp"
#include <cstdio>
#include <cstring>
#include <type_traits>
#include <utility>
#include <vector>

static_assert( !std::is_copy_constructible_v<xrif> && !std::is_copy_assignable_v<xrif> );
static_assert( std::is_nothrow_move_constructible_v<xrif> && std::is_nothrow_move_assignable_v<xrif> );
static_assert( std::is_nothrow_default_constructible_v<xrif> && std::is_nothrow_destructible_v<xrif> );

/// \cond
#define VERIFY( condition )                                                                                            \
    do                                                                                                                 \
    {                                                                                                                  \
        if( !( condition ) )                                                                                           \
        {                                                                                                              \
            std::fprintf( stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition );                                     \
            return false;                                                                                              \
        }                                                                                                              \
    } while( false )

/// Compare empty-owner error and sentinel results, including timestamps without comparing padding.
template <class T>
bool equal_result( T a, T b )
{
    if constexpr( std::is_same_v<T, timespec> )
        return a.tv_sec == b.tv_sec && a.tv_nsec == b.tv_nsec;
    else
        return a == b;
}

/// Default arguments supply a zero ID in either position of the C signature.
template <class R, class... A, class... B>
bool check_empty( xrif &owner, R ( xrif::*method )( A... ) noexcept, R ( *api )( B... ) )
{
    static_assert( sizeof...( A ) + 1 == sizeof...( B ) );
    return equal_result( ( owner.*method )( A{}... ), api( B{}... ) );
}

template <class R, class... A, class... B>
bool check_empty( const xrif &owner, R ( xrif::*method )( A... ) const noexcept, R ( *api )( B... ) )
{
    static_assert( sizeof...( A ) + 1 == sizeof...( B ) );
    return equal_result( ( owner.*method )( A{}... ), api( B{}... ) );
}
/// \endcond

/// cpp_ownership
/** Verify slot exhaustion, cleanup, failed construction, move assignment and invalid IDs.
 * \ingroup xrif_test_cpp
 */
bool cpp_ownership()
{
    xrif image;
    VERIFY( image.status() == XRIF_NOERROR );
    VERIFY( image.set_size( 11, 2, 1, 3, XRIF_TYPECODE_INT16 ) == 0 );
    xrif active( std::move( image ) );
    VERIFY( active.width() == 11 && image.status() == XRIF_ERROR_INVALID_HANDLE );
    // Every operation must exist and preserve the C API's invalid-handle result.
#ifndef __DOXY_ONLY__
    #define XRIF_OPERATION( type, name, access, failure, params, args )                                                \
        VERIFY( check_empty( image, &xrif::name, &xrif_##name ) );
    #include "xrif_operations.h"
    #undef XRIF_OPERATION
#endif
    image = std::move( active );
    VERIFY( image.width() == 11 && active.status() == XRIF_ERROR_INVALID_HANDLE );
    xrif *alias = &image;
    image       = std::move( *alias );
    VERIFY( image.width() == 11 );
    {
        std::vector<xrif> others( XRIF_MAX_HANDLES - 1 );
        for( const auto &entry : others )
            VERIFY( entry.status() == 0 );
        xrif failed;
        VERIFY( failed.status() == XRIF_ERROR_HANDLE_LIMIT );
        VERIFY( failed.reset() == XRIF_ERROR_INVALID_HANDLE );
        if( !others.empty() )
        {
            others.front() = std::move( image );
            VERIFY( others.front().width() == 11 );
            xrif reused;
            VERIFY( reused.status() == 0 );
            image = std::move( others.front() );
        }
    }
    VERIFY( image.close() == 0 );
    VERIFY( image.close() == XRIF_ERROR_INVALID_HANDLE );
    VERIFY( image.status() == XRIF_ERROR_INVALID_HANDLE );
    std::vector<xrif> all( XRIF_MAX_HANDLES );
    for( const auto &entry : all )
        VERIFY( entry.status() == 0 );
    return true;
}

/// cpp_roundtrip
/** Check live operations, buffer lifetimes, header argument order and error propagation.
 * \ingroup xrif_test_cpp
 */
bool cpp_roundtrip()
{
    xrif image;
    VERIFY( image.status() == 0 );
    VERIFY( image.set_size( 0, 1, 1, 4, XRIF_TYPECODE_UINT64 ) == XRIF_ERROR_INVALID_SIZE );
    VERIFY( image.set_size( 2, 1, 1, 4, XRIF_TYPECODE_UINT64 ) == 0 );
    VERIFY( image.configure( XRIF_DIFFERENCE_TIMESPEC, XRIF_REORDER_BYTEPACK, XRIF_COMPRESS_LZ4 ) == 0 );
    VERIFY( image.allocate() == 0 );
    const timespec input[] = { { 1, 10 }, { 1, 500 }, { 2, 700 }, { 2, 889 } };
    VERIFY( image.set_timespecs( 0, input, 4 ) == 0 );
    VERIFY( image.encode() == 0 );
    char header[XRIF_HEADER_SIZE];
    VERIFY( image.write_header_sized( header, sizeof( header ) - 1 ) != 0 );
    VERIFY( image.write_header_sized( header, sizeof( header ) ) == 0 );
    const auto        length = image.compressed_size();
    std::vector<char> payload( image.raw_buffer(), image.raw_buffer() + length );
    VERIFY( image.reset() == 0 );
    uint32_t size = 0;
    VERIFY( image.read_header_sized( &size, header, sizeof( header ) ) == 0 );
    VERIFY( image.compressed_size() == length && size == sizeof( header ) );
    VERIFY( image.set_compress_direction( XRIF_DIRECTION_DECOMPRESS ) == 0 );
    std::vector<char> storage( image.min_raw_size() );
    VERIFY( image.set_raw( storage.data(), storage.size() ) == 0 );
    VERIFY( image.allocate_reordered() == 0 );
    std::memcpy( image.raw_buffer(), payload.data(), length );
    VERIFY( image.decode() == 0 );
    timespec output[4];
    VERIFY( image.get_timespecs( 0, output, 4 ) == 0 );
    for( size_t i = 0; i < 4; ++i )
        VERIFY( equal_result( input[i], output[i] ) );
    VERIFY( xrif::ts_difference( output + 1, output ) > 0 );
    VERIFY( xrif::typesize( image.type_code() ) == sizeof( uint64_t ) );
    VERIFY( std::strcmp( xrif::difference_method_string( image.difference_method() ), "timespec" ) == 0 );
    VERIFY( std::strcmp( xrif::reorder_method_string( image.reorder_method() ), "bytepack" ) == 0 );
    VERIFY( std::strcmp( xrif::compress_method_string( image.compress_method() ), "LZ4" ) == 0 );
    VERIFY( image.close() == 0 );
    return true;
}

/// Run the C++ tests with assertions enabled in all build types.
int main()
{
    return cpp_ownership() && cpp_roundtrip() ? 0 : 1;
}
