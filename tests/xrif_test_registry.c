/** \file xrif_test_registry.c
 * \brief Deterministic lifetime, admission and generation tests for the public API.
 */
#include "../src/xrif_internal.h"
#include <check.h>
#include <stdint.h>
#include <string.h>
#ifdef _WIN32
    #include <windows.h>
#else
    #include <pthread.h>
    #include <sched.h>
    #include <setjmp.h>
    #include <stdlib.h>
    #include <errno.h>
#endif

/// \cond
typedef enum
{
    CREATE,
    WRITE_HEADER,
    ENCODE,
    DECODE,
    DESTROY
} task;
typedef struct
{
    task         m_task;
    xrif_t       m_id;
    xrif_error_t m_result;
    int          m_step; ///< 0 starting, 1 paused at the hook, 2 released, 3 finished.
#ifdef _WIN32
    HANDLE m_thread;
#else
    pthread_t m_thread;
#endif
} worker;

static _Thread_local worker *current;
static int                   fail_new, fail_cleanup;
/// Pause only calls on a worker thread. Other threads can exercise the same ID.
static void pause_worker( void );

/// Intercept construction outside the registry lock to test reservation and rollback.
static xrif_error_t construct( xrif_context *out )
{
    pause_worker();
    return fail_new ? XRIF_ERROR_MALLOC : xrif_impl_new( out );
}

/// Report a cleanup error after freeing the real storage.
static xrif_error_t destroy( xrif_context handle )
{
    xrif_error_t rv = xrif_impl_delete( handle );
    return fail_cleanup ? XRIF_ERROR_LIBERR : rv;
}

/* Substitute only this translation unit. The codec and transform code comes from the library. */
#define XRIF_TEST_REGISTRY
#define test_after_admission( id ) pause_worker()
#define test_after_invalidation( id ) pause_worker()
#define xrif_impl_new construct
#define xrif_impl_delete destroy
#ifndef _WIN32
// Force an unusable mutex without corrupting a real pthread object. Observe the fatal
// path in this test translation unit only, before a registry entry can be touched.
static jmp_buf fatal;
static int     broken_lock;
    #define pthread_mutex_lock( ptr ) ( broken_lock ? EINVAL : pthread_mutex_lock( ptr ) )
    #define pthread_mutex_unlock( ptr ) ( broken_lock ? EINVAL : pthread_mutex_unlock( ptr ) )
    #define abort() ( broken_lock ? longjmp( fatal, 1 ) : abort() )
#endif
#include "../src/xrif_registry.c"
#ifndef _WIN32
    #undef abort
    #undef pthread_mutex_unlock
    #undef pthread_mutex_lock
#endif
#undef xrif_impl_delete
#undef xrif_impl_new
#undef test_after_admission
#undef test_after_invalidation
#undef XRIF_TEST_REGISTRY

/// Publish test progress using the same short mutex as slot transitions.
static void publish( worker *w, int step )
{
    lock_registry();
    w->m_step = step;
    unlock_registry();
}

/// Yield until the expected handshake or early completion. Check enforces a timeout.
static int wait_for( worker *w, int step )
{
    for( ;; )
    {
        lock_registry();
        int observed = w->m_step;
        unlock_registry();
        if( observed >= step )
            return observed;
#ifdef _WIN32
        Sleep( 0 );
#else
        sched_yield();
#endif
    }
}

static void pause_worker( void )
{
    if( current )
    {
        publish( current, 1 );
        wait_for( current, 2 );
    }
}

/// Run one public operation, including its actual cleanup and release.
#ifdef _WIN32
static DWORD WINAPI run_worker( void *arg )
#else
static void *run_worker( void *arg )
#endif
{
    worker *w = arg;
    current   = w;
    char header[XRIF_HEADER_SIZE];
    switch( w->m_task )
    {
    case CREATE:
        w->m_result = xrif_new( &w->m_id );
        break;
    case WRITE_HEADER:
        w->m_result = xrif_write_header( header, w->m_id );
        break;
    case ENCODE:
        w->m_result = xrif_encode( w->m_id );
        break;
    case DECODE:
        w->m_result = xrif_decode( w->m_id );
        break;
    case DESTROY:
        w->m_result = xrif_delete( w->m_id );
        break;
    }
    publish( w, 3 );
    return 0;
}

/// Return only once the worker has admitted the call or changed the slot state.
static void start( worker *w, task operation, xrif_t id )
{
    *w = (worker){ .m_task = operation, .m_id = id };
#ifdef _WIN32
    w->m_thread = CreateThread( NULL, 0, run_worker, w, 0, NULL );
    ck_assert_ptr_nonnull( w->m_thread );
#else
    ck_assert_int_eq( pthread_create( &w->m_thread, NULL, run_worker, w ), 0 );
#endif
    ck_assert_int_eq( wait_for( w, 1 ), 1 );
}

/// Let a paused call complete and verify its return value.
static void finish( worker *w, xrif_error_t expected )
{
    publish( w, 2 );
#ifdef _WIN32
    ck_assert_uint_eq( WaitForSingleObject( w->m_thread, 10000 ), WAIT_OBJECT_0 );
    CloseHandle( w->m_thread );
#else
    ck_assert_int_eq( pthread_join( w->m_thread, NULL ), 0 );
#endif
    ck_assert_int_eq( w->m_result, expected );
}

/// Create an image with a real compression stage.
static xrif_t image( void )
{
    xrif_t id;
    ck_assert_int_eq( xrif_new( &id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_set_size( id, 512, 1, 1, 1, XRIF_TYPECODE_UINT8 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_configure( id, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, XRIF_COMPRESS_LZ4 ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_NOERROR );
    memset( xrif_raw_buffer( id ), 42, xrif_raw_size( id ) );
    return id;
}
/// \endcond

/// registry_capacity
/**
 * xrif_new() reserves a slot, rolls back failure and rejects a second creator at capacity.
 * \ingroup xrif_test_registry
 */
START_TEST( registry_capacity )
{
    xrif_t id = 123;
    ck_assert_int_eq( xrif_new( NULL ), XRIF_ERROR_NULLPTR );
    fail_new = 1;
    ck_assert_int_eq( xrif_new( &id ), XRIF_ERROR_MALLOC );
    ck_assert( id == XRIF_NULL_HANDLE );
    fail_new = 0;
    /* Fill ordinary builds via the API. Simulate reservations in very large builds
       to bound test time while still exercising the highest legal slot index. */
#if XRIF_MAX_HANDLES <= 1024
    xrif_t ids[XRIF_MAX_HANDLES];
    for( size_t i = 0; i + 1 < XRIF_MAX_HANDLES; ++i )
        ck_assert_int_eq( xrif_new( &ids[i] ), XRIF_NOERROR );
#else
    for( size_t i = 0; i + 1 < XRIF_MAX_HANDLES; ++i )
        slots[i].m_state = XRIF_RESERVED;
#endif
    worker w;
    start( &w, CREATE, XRIF_NULL_HANDLE );
    ck_assert_int_eq( xrif_new( &id ), XRIF_ERROR_HANDLE_LIMIT );
    ck_assert( id == XRIF_NULL_HANDLE );
    ck_assert_int_eq( xrif_reset( ( UINT64_C( 1 ) << 16 ) | ( XRIF_MAX_HANDLES - 1 ) ), XRIF_ERROR_INVALID_HANDLE );
    finish( &w, XRIF_NOERROR );
    ck_assert_int_eq( xrif_new( &id ), XRIF_ERROR_HANDLE_LIMIT );
    ck_assert_int_eq( xrif_delete( w.m_id ), XRIF_NOERROR );
    for( size_t i = 0; i + 1 < XRIF_MAX_HANDLES; ++i )
#if XRIF_MAX_HANDLES <= 1024
        ck_assert_int_eq( xrif_delete( ids[i] ), XRIF_NOERROR );
#else
        slots[i].m_state = XRIF_FREE;
#endif
}
END_TEST

/// registry_readers
/**
 * Two concurrent xrif_write_header() calls keep writers and deletion out until both release.
 * \ingroup xrif_test_registry
 */
START_TEST( registry_readers )
{
#ifdef __DOXY_ONLY__
    xrif_write_header();
#endif
    xrif_t id = image();
    worker a, b;
    start( &a, WRITE_HEADER, id );
    start( &b, WRITE_HEADER, id );
    ck_assert_uint_eq( xrif_width( id ), 512 );
    ck_assert( xrif_min_raw_size( id ) >= 512 );
    ck_assert( xrif_min_compressed_size( id ) > 0 );
#if XRIF_HAVE_ZLIB
    ck_assert( xrif_min_compressed_size_zlib( id ) > 0 );
    ck_assert_ptr_null( xrif_zlib_stream( id ) );
    ck_assert_int_eq( xrif_zlib_adaptive( id ), 0 );
    ck_assert_int_eq( xrif_set_zlib_adaptive( id, 1 ), XRIF_ERROR_BUSY );
#endif
    ck_assert_int_eq( xrif_delete( id ), XRIF_ERROR_BUSY );
    ck_assert_int_eq( xrif_set_size( id, 1, 1, 1, 1, XRIF_TYPECODE_INT16 ), XRIF_ERROR_BUSY );
    finish( &a, XRIF_NOERROR );
    ck_assert_int_eq( xrif_encode( id ), XRIF_ERROR_BUSY );
    ck_assert_int_eq( xrif_encode_auto( id ), XRIF_ERROR_BUSY );
    ck_assert_int_eq( xrif_delete( id ), XRIF_ERROR_BUSY );
    finish( &b, XRIF_NOERROR );
    ck_assert_uint_eq( xrif_width( id ), 512 );
    /* The unsupported byte type must return an error and still release the writer. */
    ck_assert_int_eq( xrif_difference_bayer( id ), XRIF_ERROR_NOTIMPL );
    ck_assert_int_eq( xrif_reset( id ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

/// registry_writers
/**
 * xrif_encode() and xrif_decode() exclude all other access, even when a codec will fail.
 * \ingroup xrif_test_registry
 */
START_TEST( registry_writers )
{
    xrif_t stale = image();
    ck_assert_int_eq( xrif_delete( stale ), XRIF_NOERROR );
    xrif_t id = image();
    ck_assert( id != stale );
    if( _i == 1 )
        ck_assert_int_eq( xrif_encode( id ), XRIF_NOERROR );
    if( _i == 2 )
        ck_assert_int_eq( xrif_set_compressed_size( id, 0 ), XRIF_NOERROR );
    worker w;
    start( &w, _i == 0 ? ENCODE : DECODE, id );
    ck_assert_int_eq( xrif_reset( stale ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_delete( stale ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_delete( id ), XRIF_ERROR_BUSY );
    ck_assert_int_eq( xrif_reset( id ), XRIF_ERROR_BUSY );
    ck_assert_int_eq( xrif_allocate( id ), XRIF_ERROR_BUSY );
    ck_assert_int_eq( xrif_set_omp_parallel( id, 1 ), XRIF_ERROR_BUSY );
    ck_assert_int_eq( xrif_compress_lz4( id ), XRIF_ERROR_BUSY );
    ck_assert_int_eq( xrif_reorder_none( id ), XRIF_ERROR_BUSY );
    ck_assert_int_eq( xrif_difference_previous( id ), XRIF_ERROR_BUSY );
    ck_assert_int_eq( xrif_encode( id ), XRIF_ERROR_BUSY );
    ck_assert_int_eq( xrif_encode_auto( id ), XRIF_ERROR_BUSY );
    ck_assert_int_eq( xrif_decode( id ), XRIF_ERROR_BUSY );
    ck_assert_int_eq( xrif_omp_parallel( id ), XRIF_ERROR_BUSY );
    ck_assert_int_eq( xrif_zlib_adaptive( id ), XRIF_ERROR_BUSY );
    ck_assert_int_eq( xrif_set_zlib_adaptive( id, 1 ), XRIF_ERROR_BUSY );
    ck_assert_uint_eq( xrif_width( id ), 0 );
    ck_assert( xrif_min_raw_size( id ) == 0 );
    ck_assert_ptr_null( xrif_raw_buffer( id ) );
    ck_assert_double_eq( xrif_calc_encode_time( id ), 0.0 );
    struct timespec ts = xrif_ts_difference_start( id );
    ck_assert( ts.tv_sec == 0 && ts.tv_nsec == 0 );
    char header[XRIF_HEADER_SIZE] = { 1 }, saved[XRIF_HEADER_SIZE];
    memcpy( saved, header, sizeof( header ) );
    uint32_t size = 77;
    ck_assert_int_eq( xrif_read_header( id, &size, header ), XRIF_ERROR_BUSY );
    ck_assert_uint_eq( size, 77 );
    ck_assert_int_eq( xrif_write_header( header, id ), XRIF_ERROR_BUSY );
    ck_assert_int_eq( memcmp( saved, header, sizeof( header ) ), 0 );
#if XRIF_MAX_HANDLES > 1
    xrif_t other = image();
    ck_assert_int_eq( xrif_encode( other ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_decode( other ), XRIF_NOERROR );
    ck_assert_int_eq( xrif_delete( other ), XRIF_NOERROR );
#endif
    finish( &w, _i == 2 ? XRIF_ERROR_INVALID_SIZE : XRIF_NOERROR );
    ck_assert_uint_eq( xrif_width( id ), 512 );
    ck_assert_int_eq( xrif_omp_parallel( id ), 0 );
    ck_assert_int_eq( xrif_delete( id ), XRIF_NOERROR );
}
END_TEST

/// registry_delete
/**
 * xrif_delete() invalidates aliases before cleanup and never restores them on cleanup failure.
 * \ingroup xrif_test_registry
 */
START_TEST( registry_delete )
{
    xrif_t id = image(), alias = id;
    ck_assert_int_eq( xrif_reset( alias ), XRIF_NOERROR );
    ck_assert_uint_eq( xrif_width( id ), 0 );
    ck_assert_int_eq( xrif_set_calc_performance( id, 1 ), XRIF_NOERROR );
    worker w;
    fail_cleanup = _i;
    start( &w, DESTROY, alias );
    ck_assert_int_eq( xrif_reset( id ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_delete( id ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_compress_method( id ), XRIF_ERROR_INVALID_HANDLE );
    xrif_t other;
#if XRIF_MAX_HANDLES == 1
    ck_assert_int_eq( xrif_new( &other ), XRIF_ERROR_HANDLE_LIMIT );
#else
    ck_assert_int_eq( xrif_new( &other ), XRIF_NOERROR );
    ck_assert( ( other & UINT16_MAX ) != ( id & UINT16_MAX ) );
#endif
    finish( &w, _i ? XRIF_ERROR_LIBERR : XRIF_NOERROR );
    fail_cleanup = 0;
#if XRIF_MAX_HANDLES > 1
    ck_assert_int_eq( xrif_delete( other ), XRIF_NOERROR );
#endif
    xrif_t next = image();
    ck_assert( ( id & UINT16_MAX ) == ( next & UINT16_MAX ) && id != next );
    ck_assert_int_eq( xrif_delete( alias ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_delete( next ), XRIF_NOERROR );
}
END_TEST

/// registry_limits
/**
 * Invalid indices and exhausted counters never wrap into an unintended slot.
 * \ingroup xrif_test_registry
 */
START_TEST( registry_limits )
{
    xrif_t id = image();
    ck_assert_int_eq( xrif_reset( XRIF_NULL_HANDLE ), XRIF_ERROR_INVALID_HANDLE );
    ck_assert_int_eq( xrif_reset( id & UINT16_MAX ), XRIF_ERROR_INVALID_HANDLE );
#if XRIF_MAX_HANDLES < 65536
    ck_assert_int_eq( xrif_reset( id | XRIF_MAX_HANDLES ), XRIF_ERROR_INVALID_HANDLE );
#endif
    xrif_slot *slot = live_slot( id );
    slot->m_readers = UINT_MAX;
    ck_assert_int_eq( xrif_omp_parallel( id ), XRIF_ERROR_BUSY );
    slot->m_readers    = 0;
    slot->m_generation = XRIF_LAST_GENERATION;
    xrif_t last        = ( XRIF_LAST_GENERATION << XRIF_INDEX_BITS ) | ( id & UINT16_MAX );
    ck_assert_int_eq( xrif_delete( last ), XRIF_NOERROR );
    ck_assert_int_eq( slot->m_state, XRIF_RETIRED );
    ck_assert_int_eq( xrif_delete( last ), XRIF_ERROR_INVALID_HANDLE );
}
END_TEST

#ifndef _WIN32
/// registry_lock_failure
/** Verify that registry access cannot continue after a mutex operation fails.
 * \ingroup xrif_test_registry
 */
START_TEST( registry_lock_failure )
{
    broken_lock = 1;
    if( setjmp( fatal ) == 0 )
    {
        if( _i )
            lock_registry();
        else
            unlock_registry();
        ck_abort_msg( "Registry continued with an unusable lock" );
    }
    broken_lock = 0;
}
END_TEST
#endif

/// Run the registry contract against the configured capacity.
int main( void )
{
    Suite *suite = suite_create( "handle registry" );
    TCase *tc    = tcase_create( "access" );
    tcase_set_timeout( tc, 20 );
    tcase_add_test( tc, registry_capacity );
    tcase_add_test( tc, registry_readers );
    tcase_add_loop_test( tc, registry_writers, 0, 3 );
    tcase_add_loop_test( tc, registry_delete, 0, 2 );
    tcase_add_test( tc, registry_limits );
#ifndef _WIN32
    tcase_add_loop_test( tc, registry_lock_failure, 0, 2 );
#endif
    suite_add_tcase( suite, tc );
    SRunner *runner = srunner_create( suite );
    srunner_run_all( runner, CK_NORMAL );
    int failures = srunner_ntests_failed( runner );
    srunner_free( runner );
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
