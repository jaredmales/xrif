/** \file xrif_registry.c
 * \brief Handle lifetime, access control and the public entry points.
 */
#include "xrif_internal.h"
#include <limits.h>
#include <stdbool.h>

#ifdef _WIN32
    #include <windows.h>
static SRWLOCK registry_lock = SRWLOCK_INIT;
/// Serialize slot transitions only.
static void lock_registry( void )
{
    AcquireSRWLockExclusive( &registry_lock );
}
/// Allow other calls to change slot state.
static void unlock_registry( void )
{
    ReleaseSRWLockExclusive( &registry_lock );
}
#else
    #include <pthread.h>
static pthread_mutex_t registry_lock = PTHREAD_MUTEX_INITIALIZER;
/// Serialize slot transitions only. An unusable static lock cannot protect the registry.
static void lock_registry( void )
{
    if( pthread_mutex_lock( &registry_lock ) != 0 )
        abort();
}
/// Allow other calls to change slot state.
static void unlock_registry( void )
{
    if( pthread_mutex_unlock( &registry_lock ) != 0 )
        abort();
}
#endif

#define XRIF_INDEX_BITS 16
#define XRIF_LAST_GENERATION ( UINT64_MAX >> XRIF_INDEX_BITS )
_Static_assert( XRIF_MAX_HANDLES > 0 && XRIF_MAX_HANDLES <= 65536, "Invalid XRIF registry capacity" );

typedef enum
{
    XRIF_FREE,
    XRIF_RESERVED,
    XRIF_LIVE,
    XRIF_CLOSING,
    XRIF_RETIRED
} slot_state;
typedef enum
{
    XRIF_READ,
    XRIF_WRITE
} access_mode;

/// Registry Data. Only a live slot exposes its context to admitted calls.
typedef struct
{
    xrif_context m_context;    ///< Owned from publication until invalidation.
    uint64_t     m_generation; ///< Zero until first reservation. Never wraps.
    slot_state   m_state;
    unsigned     m_readers; ///< Number of active, shared calls.
    bool         m_writer;  ///< One active modifying call excludes all other access.
} xrif_slot;

static xrif_slot slots[XRIF_MAX_HANDLES];

/// Validate the ID with the registry locked before testing the current occupants.
static xrif_slot *live_slot( xrif_t id )
{
    size_t index = id & UINT16_MAX;
    if( index >= XRIF_MAX_HANDLES )
        return NULL;
    xrif_slot *slot = &slots[index];
    if( slot->m_state != XRIF_LIVE || slot->m_generation != ( id >> XRIF_INDEX_BITS ) )
        return NULL;
    return slot;
}

/// Acquire lifetime and read or write access in a single critical section.
static xrif_error_t acquire( xrif_t id, access_mode mode, xrif_context *context )
{
    xrif_error_t status = XRIF_NOERROR;
    lock_registry();
    xrif_slot *slot = live_slot( id );
    if( !slot )
        status = XRIF_ERROR_INVALID_HANDLE;
    else if( slot->m_writer || ( mode == XRIF_WRITE ? slot->m_readers != 0 : slot->m_readers == UINT_MAX ) )
        status = XRIF_ERROR_BUSY;
    else
    {
        if( mode == XRIF_WRITE )
            slot->m_writer = true;
        else
            ++slot->m_readers;
        *context = slot->m_context;
    }
    unlock_registry();
    return status;
}

/// An admitted call prevents both deletion and slot reuse until this release.
static void release( xrif_t id, access_mode mode )
{
    lock_registry();
    xrif_slot *slot = &slots[id & UINT16_MAX];
    if( mode == XRIF_WRITE )
        slot->m_writer = false;
    else
        --slot->m_readers;
    unlock_registry();
}

XRIF_EXPORT xrif_error_t xrif_new( xrif_t *handle_ptr )
{
    if( !handle_ptr )
        return XRIF_ERROR_NULLPTR;
    *handle_ptr = XRIF_NULL_HANDLE;

    lock_registry();
    size_t index = 0;
    while( index < XRIF_MAX_HANDLES && slots[index].m_state != XRIF_FREE )
        ++index;
    if( index == XRIF_MAX_HANDLES )
    {
        unlock_registry();
        return XRIF_ERROR_HANDLE_LIMIT;
    }
    xrif_slot *slot = &slots[index];
    slot->m_state   = XRIF_RESERVED;
    unlock_registry();

    xrif_context context;
    xrif_error_t status = xrif_impl_new( &context );
    lock_registry();
    if( status == XRIF_NOERROR )
    {
        if( !slot->m_generation )
            slot->m_generation = 1;
        slot->m_context = context;
        slot->m_state   = XRIF_LIVE;
        *handle_ptr     = ( slot->m_generation << XRIF_INDEX_BITS ) | index;
    }
    else
        slot->m_state = XRIF_FREE;
    unlock_registry();
    return status;
}

XRIF_EXPORT xrif_error_t xrif_delete( xrif_t handle )
{
    lock_registry();
    xrif_slot *slot = live_slot( handle );
    if( !slot || slot->m_readers || slot->m_writer )
    {
        unlock_registry();
        return slot ? XRIF_ERROR_BUSY : XRIF_ERROR_INVALID_HANDLE;
    }
    xrif_context context = slot->m_context;
    slot->m_state        = XRIF_CLOSING;
    slot->m_context      = NULL;
    unlock_registry();

#ifdef XRIF_TEST_REGISTRY
    test_after_invalidation( handle );
#endif
    xrif_error_t status = xrif_impl_delete( context );

    lock_registry();
    if( slot->m_generation == XRIF_LAST_GENERATION )
        slot->m_state = XRIF_RETIRED;
    else
    {
        ++slot->m_generation;
        slot->m_state = XRIF_FREE;
    }
    unlock_registry();
    return status;
}

#ifdef XRIF_TEST_REGISTRY
    #define XRIF_ADMITTED( id ) test_after_admission( id )
#else
    #define XRIF_ADMITTED( id ) ( (void)0 )
#endif

/* All successful acquisitions have a single release, including backend failures.
 * Nested operations call the private implementations directly. */
#define XRIF_ID xrif_t
#define XRIF_OPERATION( type, name, access, failure, params, args )                                                    \
    XRIF_EXPORT type xrif_##name params                                                                                \
    {                                                                                                                  \
        xrif_context context;                                                                                          \
        xrif_error_t status = acquire( id, access, &context );                                                         \
        if( status != XRIF_NOERROR )                                                                                   \
            return failure;                                                                                            \
        XRIF_ADMITTED( id );                                                                                           \
        type result = xrif_impl_##name args;                                                                           \
        release( id, access );                                                                                         \
        return result;                                                                                                 \
    }
#include "xrif_operations.h"
#undef XRIF_OPERATION
#undef XRIF_ID
#undef XRIF_ADMITTED
