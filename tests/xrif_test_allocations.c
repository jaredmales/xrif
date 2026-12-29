/** \file xrif_test_allocations.c
 * \brief Deterministic core allocation failures and buffer ownership regressions.
 */

/* Include all core prerequisites before substituting allocation calls. */
/* Private fixtures exercise deliberately invalid state and allocation boundaries. */
#include "../src/xrif_internal.h"
#include "../src/xrif_size_internal.h"
#include <check.h>
#include <stdlib.h>
#include <string.h>

/// \cond
/// Track identities independently of addresses, which malloc can reuse after free.
typedef struct
{
    void    *m_pointer;
    size_t   m_size;
    int      m_borrowed;
    unsigned m_releases;
} allocation;

static allocation records[64];
static size_t     record_count;
static size_t     attempts;
static size_t     fail_at;
static size_t     failures;
static size_t     releases;

/// Register a real, small allocation; borrowed blocks remain the test's responsibility.
static void *track_allocation( size_t size, int borrowed )
{
    ck_assert( size > 0 && size <= 4096 );
    ck_assert( record_count < sizeof( records ) / sizeof( records[0] ) );
    void *pointer = malloc( size );
    ck_assert_ptr_nonnull( pointer );
    records[record_count++] = (allocation){ pointer, size, borrowed, 0 };
    return pointer;
}

/// Locate a live allocation; released records never retain dangling pointers.
static size_t allocation_id( const void *pointer )
{
    ck_assert_ptr_nonnull( pointer );
    for( size_t i = 0; i < record_count; ++i )
        if( records[i].m_pointer == pointer )
            return i;
    ck_abort_msg( "Core accessed an untracked or already released allocation" );
    return SIZE_MAX;
}

/// Fail exactly the selected core allocation while continuing to use real malloc otherwise.
static void *core_malloc( size_t size )
{
    ++attempts;
    if( fail_at != 0 && attempts == fail_at )
    {
        ++failures;
        return NULL;
    }
    return track_allocation( size, 0 );
}

/// Reject duplicate/untracked frees and any attempt to free borrowed memory.
static void core_free( void *pointer )
{
    if( pointer == NULL )
        return;
    size_t id = allocation_id( pointer );
    ck_assert_int_eq( records[id].m_borrowed, 0 );
    ck_assert_uint_eq( records[id].m_releases, 0 );
    records[id].m_pointer = NULL;
    ++records[id].m_releases;
    ++releases;
    free( pointer );
}
/// \endcond

/* Only this copy of xrif.c is instrumented. Check, codecs, and test helpers use
 * their normal allocators; xrif-static supplies the other implementation units. */
#define malloc core_malloc
#define free core_free
#include "../src/xrif.c"
#undef free
#undef malloc

/// \cond
enum storage_kind
{
    EMPTY,
    OWNED,
    BORROWED
};
enum buffer_kind
{
    RAW,
    REORDERED,
    COMPRESSED,
    BUFFER_COUNT
};
enum cleanup_kind
{
    DELETE_NOW,
    RESET_TWICE,
    RETRY
};

static xrif_error_t ( *const allocate_buffer[] )( xrif_context ) = {
    xrif_impl_allocate_raw, xrif_impl_allocate_reordered, xrif_impl_allocate_compressed };
static xrif_error_t ( *const attach_buffer[] )( xrif_context, void *, size_t ) = {
    xrif_impl_set_raw, xrif_impl_set_reordered, xrif_impl_set_compressed };
static size_t ( *const minimum_size[] )( xrif_context ) = {
    xrif_impl_min_raw_size, xrif_impl_min_reordered_size, xrif_impl_min_compressed_size };

/// Snapshot only the buffer contract, not unrelated context state or struct padding.
typedef struct
{
    char  *m_pointer;
    size_t m_capacity;
    int    m_owned;
    size_t m_id;
} buffer_state;

/// Read one buffer's current storage and allocation identity.
static buffer_state buffer_snapshot( xrif_context handle, int kind )
{
    buffer_state state;
    if( kind == RAW )
        state = (buffer_state){ handle->m_raw_buffer, handle->m_raw_buffer_size, handle->m_own_raw, SIZE_MAX };
    else if( kind == REORDERED )
        state = (buffer_state){
            handle->m_reordered_buffer, handle->m_reordered_buffer_size, handle->m_own_reordered, SIZE_MAX };
    else
        state = (buffer_state){
            handle->m_compressed_buffer, handle->m_compressed_buffer_size, handle->m_own_compressed, SIZE_MAX };
    if( state.m_pointer != NULL )
        state.m_id = allocation_id( state.m_pointer );
    return state;
}

/// Confirm retained allocation contents without reading an already freed buffer.
static void assert_sentinel( size_t id )
{
    ck_assert_uint_eq( records[id].m_releases, 0 );
    ck_assert_ptr_nonnull( records[id].m_pointer );
    const unsigned char *bytes = records[id].m_pointer;
    for( size_t i = 0; i < records[id].m_size; ++i )
        ck_assert_uint_eq( bytes[i], 0x5a );
}

/// Check storage preservation, including ownership and initialized contents.
static void assert_preserved( xrif_context handle, int kind, buffer_state before )
{
    if( before.m_id != SIZE_MAX )
        assert_sentinel( before.m_id );
    buffer_state after = buffer_snapshot( handle, kind );
    ck_assert_ptr_eq( after.m_pointer, before.m_pointer );
    ck_assert( after.m_capacity == before.m_capacity );
    ck_assert_int_eq( after.m_owned, before.m_owned );
    ck_assert( after.m_id == before.m_id );
}

/// Check replacement using allocation identities, never dereferencing the old allocation.
static void assert_replaced( xrif_context handle, int kind, buffer_state before )
{
    buffer_state after = buffer_snapshot( handle, kind );
    ck_assert_ptr_nonnull( after.m_pointer );
    ck_assert_int_eq( after.m_owned, 1 );
    ck_assert( after.m_capacity == minimum_size[kind]( handle ) );
    ck_assert( after.m_id != before.m_id );
    ck_assert_int_eq( records[after.m_id].m_borrowed, 0 );
    if( before.m_id != SIZE_MAX )
        ck_assert_uint_eq( records[before.m_id].m_releases, before.m_owned ? 1 : 0 );
}

/// Restart instrumentation counters and arm the next operation (zero disables failure).
static void arm_failure( size_t position )
{
    attempts = 0;
    failures = 0;
    fail_at  = position;
}

/// Prove the failure occurred at the requested core call, then disarm it.
static void assert_failure_reached( size_t position )
{
    ck_assert( attempts == position );
    ck_assert( failures == 1 );
    fail_at = 0;
}

/// Set up small NONE-codec storage, also seeding compressed storage in on-raw mode.
static xrif_context make_handle( int storage, int on_raw )
{
    xrif_context handle;
    ck_assert_int_eq( xrif_impl_new( &handle ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_set_size( handle, 4, 3, 1, 2, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_configure( handle, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, XRIF_COMPRESS_NONE ),
                      XRIF_NOERROR );
    handle->m_compress_on_raw = on_raw;
    for( int kind = 0; kind < BUFFER_COUNT; ++kind )
    {
        if( storage == OWNED )
            ck_assert_int_eq( allocate_buffer[kind]( handle ), XRIF_NOERROR );
        else if( storage == BORROWED )
        {
            size_t capacity = minimum_size[kind]( handle );
            void  *buffer   = track_allocation( capacity, 1 );
            ck_assert_int_eq( attach_buffer[kind]( handle, buffer, capacity ), XRIF_NOERROR );
        }
        buffer_state state = buffer_snapshot( handle, kind );
        if( state.m_pointer != NULL )
            memset( state.m_pointer, 0x5a, state.m_capacity );
    }
    return handle;
}

/// Reset twice when requested, delete the handle, then release only caller-owned blocks.
static void finish_handle( xrif_context handle, int cleanup )
{
    if( cleanup == RESET_TWICE )
    {
        for( int repeat = 0; repeat < 2; ++repeat )
        {
            ck_assert_int_eq( xrif_impl_reset( handle ), XRIF_NOERROR );
            for( int kind = 0; kind < BUFFER_COUNT; ++kind )
            {
                buffer_state state = buffer_snapshot( handle, kind );
                ck_assert_ptr_null( state.m_pointer );
                ck_assert( state.m_capacity == 0 );
                ck_assert_int_eq( state.m_owned, 0 );
            }
        }
    }
    ck_assert_int_eq( xrif_impl_delete( handle ), XRIF_NOERROR );
    for( size_t i = 0; i < record_count; ++i )
    {
        if( records[i].m_borrowed )
        {
            assert_sentinel( i );
            free( records[i].m_pointer );
            records[i].m_pointer = NULL;
            ++records[i].m_releases;
        }
        else
            ck_assert_uint_eq( records[i].m_releases, 1 );
    }
}

/// Start each Check case with fresh instrumentation, including in CK_NOFORK mode.
static void allocation_setup( void )
{
    memset( records, 0, sizeof( records ) );
    record_count = 0;
    releases     = 0;
    arm_failure( 0 );
}

/// Detect leaks in all tracked core and borrowed allocations after each case.
static void allocation_teardown( void )
{
    ck_assert( fail_at == 0 );
    for( size_t i = 0; i < record_count; ++i )
    {
        ck_assert_ptr_null( records[i].m_pointer );
        ck_assert_uint_eq( records[i].m_releases, 1 );
    }
}
/// \endcond

/// constructor_failure
/**
 * xrif_new() reports OOM with a null output and remains retryable.
 * \ingroup xrif_test_allocations
 */
START_TEST( constructor_failure )
{
#ifdef __DOXY_ONLY__
    xrif_new();
#endif
    xrif_handle placeholder;
    xrif_context handle = &placeholder;
    arm_failure( 1 );
    ck_assert_int_eq( xrif_impl_new( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert( attempts == 0 );
    ck_assert_int_eq( xrif_impl_new( &handle ), XRIF_ERROR_MALLOC );
    ck_assert_ptr_null( handle );
    assert_failure_reached( 1 );
    ck_assert( record_count == 0 );
    ck_assert_int_eq( xrif_impl_new( &handle ), XRIF_NOERROR );
    finish_handle( handle, DELETE_NOW );
}
END_TEST

/// individual_failures
/**
 * OOM in xrif_allocate_raw(), xrif_allocate_reordered(), and xrif_allocate_compressed().
 * \ingroup xrif_test_allocations
 */
START_TEST( individual_failures )
{
#ifdef __DOXY_ONLY__
    xrif_allocate_raw();
    xrif_allocate_reordered();
    xrif_allocate_compressed();
#endif
    int          kind    = _i % BUFFER_COUNT;
    int          storage = ( _i / BUFFER_COUNT ) % 3;
    int          cleanup = _i / ( BUFFER_COUNT * 3 );
    xrif_context handle  = make_handle( storage, 0 );
    buffer_state before[BUFFER_COUNT];
    for( int i = 0; i < BUFFER_COUNT; ++i )
        before[i] = buffer_snapshot( handle, i );
    ck_assert_int_eq( xrif_impl_set_size( handle, 8, 3, 1, 2, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    size_t released_before = releases;
    for( int repeat = 0; repeat < 2; ++repeat )
    {
        arm_failure( 1 );
        ck_assert_int_eq( allocate_buffer[kind]( handle ), XRIF_ERROR_MALLOC );
        assert_failure_reached( 1 );
        ck_assert( releases == released_before );
        for( int i = 0; i < BUFFER_COUNT; ++i )
            assert_preserved( handle, i, before[i] );
    }
    if( cleanup == RETRY )
    {
        ck_assert_int_eq( allocate_buffer[kind]( handle ), XRIF_NOERROR );
        assert_replaced( handle, kind, before[kind] );
        for( int i = 0; i < BUFFER_COUNT; ++i )
            if( i != kind )
                assert_preserved( handle, i, before[i] );
    }
    finish_handle( handle, cleanup );
}
END_TEST

/// aggregate_failures
/**
 * xrif_allocate() preserves valid ownership after failure at every buffer position.
 * \ingroup xrif_test_allocations
 */
START_TEST( aggregate_failures )
{
#ifdef __DOXY_ONLY__
    xrif_allocate();
#endif
    int          position         = _i % 5;
    int          on_raw           = position < 2;
    size_t       failure_position = on_raw ? position + 1 : position - 1;
    int          storage          = ( _i / 5 ) % 3;
    int          cleanup          = _i / 15;
    xrif_context handle           = make_handle( storage, on_raw );
    buffer_state before[BUFFER_COUNT];
    for( int i = 0; i < BUFFER_COUNT; ++i )
        before[i] = buffer_snapshot( handle, i );
    ck_assert_int_eq( xrif_impl_set_size( handle, 8, 3, 1, 2, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    arm_failure( failure_position );
    ck_assert_int_eq( xrif_impl_allocate( handle ), XRIF_ERROR_MALLOC );
    assert_failure_reached( failure_position );
    for( int i = 0; i < BUFFER_COUNT; ++i )
    {
        if( (size_t)i < failure_position - 1 )
            assert_replaced( handle, i, before[i] );
        else
            assert_preserved( handle, i, before[i] );
    }
    if( cleanup == RETRY )
    {
        buffer_state partial[BUFFER_COUNT];
        for( int i = 0; i < BUFFER_COUNT; ++i )
            partial[i] = buffer_snapshot( handle, i );
        ck_assert_int_eq( xrif_impl_allocate( handle ), XRIF_NOERROR );
        for( int i = 0; i < ( on_raw ? REORDERED + 1 : BUFFER_COUNT ); ++i )
            assert_replaced( handle, i, partial[i] );
        if( on_raw )
            assert_preserved( handle, COMPRESSED, before[COMPRESSED] );
    }
    finish_handle( handle, cleanup );
}
END_TEST

/// setter_lifetimes
/**
 * xrif_set_raw(), xrif_set_reordered(), and xrif_set_compressed() preserve attachment lifetimes.
 * \ingroup xrif_test_allocations
 */
START_TEST( setter_lifetimes )
{
#ifdef __DOXY_ONLY__
    xrif_set_raw();
    xrif_set_reordered();
    xrif_set_compressed();
#endif
    int          kind         = _i % BUFFER_COUNT;
    int          storage      = _i / BUFFER_COUNT == 0 ? OWNED : BORROWED;
    xrif_context handle       = make_handle( storage, 0 );
    buffer_state before       = buffer_snapshot( handle, kind );
    char         byte         = 0;
    void        *candidates[] = { &byte, NULL, NULL, &byte };
    size_t       sizes[]      = { 0, 1, 0, sizeof( byte ) };
    xrif_error_t errors[]     = {
        XRIF_ERROR_INVALID_SIZE, XRIF_ERROR_INVALID_SIZE, XRIF_ERROR_INSUFFICIENT_SIZE, XRIF_ERROR_INSUFFICIENT_SIZE };
    size_t released_before = releases;
    arm_failure( 1 );
    for( size_t i = 0; i < sizeof( candidates ) / sizeof( candidates[0] ); ++i )
    {
        ck_assert_int_eq( attach_buffer[kind]( handle, candidates[i], sizes[i] ), errors[i] );
        assert_preserved( handle, kind, before );
    }
    ck_assert_int_eq( attach_buffer[kind]( handle, before.m_pointer, before.m_capacity ), XRIF_NOERROR );
    assert_preserved( handle, kind, before );
    ck_assert( releases == released_before );

    void *replacement = track_allocation( before.m_capacity, 1 );
    memset( replacement, 0x5a, before.m_capacity );
    ck_assert_int_eq( attach_buffer[kind]( handle, replacement, before.m_capacity ), XRIF_NOERROR );
    buffer_state after = buffer_snapshot( handle, kind );
    ck_assert_ptr_eq( after.m_pointer, replacement );
    ck_assert( after.m_capacity == before.m_capacity );
    ck_assert_int_eq( after.m_owned, 0 );
    ck_assert_uint_eq( records[before.m_id].m_releases, before.m_owned ? 1 : 0 );
    ck_assert( releases == released_before + ( before.m_owned ? 1 : 0 ) );
    ck_assert( attempts == 0 && failures == 0 );
    fail_at = 0;
    finish_handle( handle, RESET_TWICE );
}
END_TEST

/// mean_capacity_fallback
/** Keep the original BITPACK allocation when an extra reference would exceed LZ4's input limit.
 * Stop at the first allocation to avoid reserving gigabytes.
 * \ingroup xrif_test_allocations
 */
START_TEST( mean_capacity_fallback )
{
    xrif_context h;
    ck_assert_int_eq( xrif_impl_new( &h ), 0 );
    ck_assert_int_eq( xrif_impl_set_size( h, 61000000, 1, 1, 16, XRIF_TYPECODE_UINT16 ), 0 );
    ck_assert_int_eq( xrif_impl_configure( h, XRIF_DIFFERENCE_PREVIOUS, XRIF_REORDER_BITPACK, XRIF_COMPRESS_LZ4 ), 0 );
    ck_assert_uint_gt( xrif_impl_min_compressed_size( h ), 0 );
    arm_failure( 1 );
    ck_assert_int_eq( xrif_impl_allocate( h ), XRIF_ERROR_MALLOC );
    assert_failure_reached( 1 );
    ck_assert_int_eq( h->m_difference_method, XRIF_DIFFERENCE_PREVIOUS );
    ck_assert_int_eq( xrif_impl_delete( h ), 0 );
}
END_TEST

/// validation_preflight
/**
 * Unconfigured geometry and unsupported method/codec bounds reject before allocation or release.
 * \ingroup xrif_test_allocations
 */
START_TEST( validation_preflight )
{
    xrif_context handle = make_handle( _i / 2, _i % 2 );
    buffer_state before[BUFFER_COUNT];
    for( int i = 0; i < BUFFER_COUNT; ++i )
        before[i] = buffer_snapshot( handle, i );
    size_t released_before = releases;
    arm_failure( 1 );
    handle->m_width = 0;
    for( int i = 0; i < BUFFER_COUNT; ++i )
    {
        ck_assert_int_eq( allocate_buffer[i]( handle ), XRIF_ERROR_NOT_SETUP );
        char byte = 0;
        ck_assert_int_eq( attach_buffer[i]( handle, &byte, 1 ), XRIF_ERROR_INVALID_SIZE );
    }
    ck_assert_int_eq( xrif_impl_allocate( handle ), XRIF_ERROR_NOT_SETUP );
    handle->m_width          = 4;
    handle->m_reorder_method = -999;
    ck_assert_int_eq( xrif_impl_allocate( handle ), XRIF_ERROR_INVALID_SIZE );
    handle->m_reorder_method = XRIF_REORDER_NONE;
    ck_assert_int_eq( xrif_impl_set_compress_method( handle, XRIF_COMPRESS_LZ4 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_set_size( handle, 1073741824, 1, 1, 1, XRIF_TYPECODE_INT16 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_impl_allocate( handle ), XRIF_ERROR_INVALID_SIZE );
    ck_assert_int_eq( xrif_impl_allocate_compressed( handle ), XRIF_ERROR_INVALID_SIZE );
    ck_assert( attempts == 0 && failures == 0 );
    ck_assert( releases == released_before );
    for( int i = 0; i < BUFFER_COUNT; ++i )
        assert_preserved( handle, i, before[i] );
    fail_at = 0;
    finish_handle( handle, DELETE_NOW );
}
END_TEST

/// null_arguments
/**
 * Null handles are rejected by buffer allocators/setters and xrif_allocate() without allocation.
 * \ingroup xrif_test_allocations
 */
START_TEST( null_arguments )
{
#ifdef __DOXY_ONLY__
    xrif_allocate();
#endif
    arm_failure( 1 );
    for( int i = 0; i < BUFFER_COUNT; ++i )
    {
        ck_assert_int_eq( allocate_buffer[i]( NULL ), XRIF_ERROR_NULLPTR );
        ck_assert_int_eq( attach_buffer[i]( NULL, NULL, 0 ), XRIF_ERROR_NULLPTR );
    }
    ck_assert_int_eq( xrif_impl_allocate( NULL ), XRIF_ERROR_NULLPTR );
    ck_assert( attempts == 0 && failures == 0 && releases == 0 );
    fail_at = 0;
}
END_TEST

/// Run the allocation failure and ownership matrix with isolated fixtures.
int main( void )
{
    Suite *suite = suite_create( "allocation_failures" );
    TCase *tests = tcase_create( "ownership" );
    tcase_add_checked_fixture( tests, allocation_setup, allocation_teardown );
    tcase_add_test( tests, constructor_failure );
    tcase_add_test( tests, mean_capacity_fallback );
    tcase_add_loop_test( tests, individual_failures, 0, 27 );
    tcase_add_loop_test( tests, aggregate_failures, 0, 45 );
    tcase_add_loop_test( tests, setter_lifetimes, 0, 6 );
    tcase_add_loop_test( tests, validation_preflight, 0, 6 );
    tcase_add_test( tests, null_arguments );
    suite_add_tcase( suite, tests );
    SRunner *runner = srunner_create( suite );
    srunner_run_all( runner, CK_NORMAL );
    int failed = srunner_ntests_failed( runner );
    srunner_free( runner );
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
