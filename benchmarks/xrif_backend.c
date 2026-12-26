/** \file xrif_backend.c
 * \brief Benchmark public XRIF encode and decode calls using one handle.
 */
#include "benchmark.h"
#include <string.h>
#include <lz4/lz4.h>
#include <fastlz/fastlz.h>
#if XRIF_HAVE_ZLIB
    #include <zlib.h>
#endif
#if XRIF_HAVE_ZSTD
    #include <zstd.h>
#endif
#if defined( _OPENMP ) && !defined( XRIF_NO_OMP )
    #include <omp.h>
    #define BENCH_OPENMP 1
#else
    #define BENCH_OPENMP 0
#endif

/// CLI names and their XRIF method identifiers.
typedef struct
{
    const char *m_name;
    int         m_method;
} method;

static const method codecs[] = { { "lz4", XRIF_COMPRESS_LZ4 },
                                 { "lz4hc", XRIF_COMPRESS_LZ4HC },
                                 { "fastlz", XRIF_COMPRESS_FASTLZ },
                                 { "rice", XRIF_COMPRESS_RICE },
#if XRIF_HAVE_ZLIB
                                 { "zlib", XRIF_COMPRESS_ZLIB },
#endif
#if XRIF_HAVE_ZSTD
                                 { "zstd", XRIF_COMPRESS_ZSTD },
#endif
#if XRIF_HAVE_ZLIB
                                 { "zlib-adaptive", XRIF_COMPRESS_ZLIB },
#endif
#if XRIF_HAVE_ZLIB && XRIF_HAVE_ZSTD
                                 { "hybrid", XRIF_COMPRESS_HYBRID },
#endif
                                 { NULL, 0 } };

static const method predictors[] = { { "previous", XRIF_DIFFERENCE_PREVIOUS },
                                     { "pixell", XRIF_DIFFERENCE_PIXELL },
                                     { "auto", XRIF_DIFFERENCE_PREVIOUS },
                                     { NULL, 0 } };

static const method reorders[] = { { "none", XRIF_REORDER_NONE },
                                   { "bytepack", XRIF_REORDER_BYTEPACK },
                                   { "renibble", XRIF_REORDER_BYTEPACK_RENIBBLE },
                                   { "bitpack", XRIF_REORDER_BITPACK },
                                   { NULL, 0 } };

void bench_list_xrif( void )
{
    printf( "openmp=%d\ncodecs=", BENCH_OPENMP );
    for( const method *p = codecs; p->m_name; ++p )
        printf( "%s%s", p == codecs ? "" : ",", p->m_name );
    puts( XRIF_MAX_HANDLES > 1 ? "\nhandles=single,persistent" : "\nhandles=single" );
    printf( "transforms=none/none" );
    for( const method *d = predictors; d->m_name; ++d )
        for( const method *p = reorders + 1; p->m_name; ++p )
            printf( ",%s/%s", d->m_name, p->m_name );
    putchar( '\n' );
}

/// Look up an enabled method without falling back to the XRIF default.
static int lookup( const method *methods, const char *name )
{
    for( const method *p = methods; p->m_name; ++p )
        if( !strcmp( p->m_name, name ) )
            return p->m_method;
    return 0;
}

/// Set and probe the OpenMP runtime before timing. XRIF's stored count alone cannot set the team size.
static bool set_workers( int requested, int *observed )
{
    *observed = 1;
    if( requested == 1 )
        return true;
#if BENCH_OPENMP
    omp_set_dynamic( 0 );
    omp_set_num_threads( requested );
    #pragma omp parallel
    {
    #pragma omp single
        *observed = omp_get_num_threads();
    }
    if( *observed == requested )
        return true;
    fprintf( stderr, "Requested %d OpenMP workers, observed %d\n", requested, *observed );
#else
    fprintf( stderr, "Multiple workers require OpenMP support\n" );
#endif
    return false;
}

/// Check a status from the public API and identify the failing operation.
static bool success( const char *operation, xrif_error_t status )
{
    if( status == XRIF_NOERROR )
        return true;
    fprintf( stderr, "%s failed with XRIF status %d\n", operation, status );
    return false;
}

/// Read back the default codec settings from the configured handle.
static bool codec_settings( bench_session *s, int codec )
{
    switch( codec )
    {
#if XRIF_HAVE_ZLIB && XRIF_HAVE_ZSTD
    case XRIF_COMPRESS_HYBRID:
    {
        int n =
            snprintf( s->m_versions, sizeof( s->m_versions ), "zlib-%s+zstd-%s", zlibVersion(), ZSTD_versionString() );
        s->m_version = s->m_versions;
        return n > 0 && (size_t)n < sizeof( s->m_versions );
    }
#endif
    case XRIF_COMPRESS_RICE:
        s->m_version = "xrif-rice-150";
        return true;
    case XRIF_COMPRESS_LZ4HC:
    case XRIF_COMPRESS_FASTLZ:
    {
        bool hc      = codec == XRIF_COMPRESS_LZ4HC;
        int  level   = hc ? xrif_lz4hc_level( s->m_id ) : xrif_fastlz_level( s->m_id );
        s->m_version = hc ? LZ4_VERSION_STRING : FASTLZ_VERSION_STRING;
        snprintf( s->m_level, sizeof( s->m_level ), "%d", level );
        return level == ( hc ? XRIF_LZ4HC_LEVEL_DEFAULT : XRIF_FASTLZ_LEVEL_DEFAULT );
    }
    case XRIF_COMPRESS_LZ4:
    {
        int acceleration = xrif_lz4_acceleration( s->m_id );
        s->m_version     = LZ4_VERSION_STRING;
        snprintf( s->m_acceleration, sizeof( s->m_acceleration ), "%d", acceleration );
        return acceleration == XRIF_LZ4_ACCELERATION_DEFAULT;
    }
#if XRIF_HAVE_ZLIB
    case XRIF_COMPRESS_ZLIB:
    {
        int strategy = xrif_zlib_strategy( s->m_id );
        int level    = xrif_zlib_level( s->m_id );
        s->m_version = zlibVersion();
        snprintf( s->m_level, sizeof( s->m_level ), "%d", level );
        snprintf( s->m_strategy, sizeof( s->m_strategy ), "%d", strategy );
        return level == XRIF_ZLIB_LEVEL_DEFAULT && strategy == XRIF_ZLIB_STRATEGY_DEFAULT;
    }
#endif
#if XRIF_HAVE_ZSTD
    case XRIF_COMPRESS_ZSTD:
    {
        int level    = xrif_zstd_level( s->m_id );
        s->m_version = ZSTD_versionString();
        snprintf( s->m_level, sizeof( s->m_level ), "%d", level );
        return level == XRIF_ZSTD_LEVEL_DEFAULT;
    }
#endif
    default:
        return false;
    }
}

/// Prepare a decoder once. Calls are sequential, so the decoder can borrow both encoder buffers.
static bool setup_decoder( const bench_case *cfg, bench_session *s )
{
    xrif_t encoder = s->m_id;
    if( !success( "create decoder", xrif_new( &s->m_decode_id ) ) )
        return false;
    xrif_t id = s->m_decode_id;
    return success(
               "decoder size",
               xrif_set_size( id, cfg->m_width, cfg->m_height, cfg->m_depth, cfg->m_frames, XRIF_TYPECODE_INT16 ) ) &&
           success( "decoder difference", xrif_set_difference_method( id, xrif_difference_method( encoder ) ) ) &&
           success( "decoder reorder", xrif_set_reorder_method( id, xrif_reorder_method( encoder ) ) ) &&
           success( "decoder codec", xrif_set_decompress_method( id, xrif_compress_method( encoder ) ) ) &&
           success( "decoder parallelism", xrif_set_omp_parallel( id, cfg->m_workers > 1 ) ) &&
           success( "decoder workers", xrif_set_omp_numthreads( id, cfg->m_workers ) ) &&
           success( "decoder raw", xrif_set_raw( id, s->m_pixels, xrif_raw_buffer_size( encoder ) ) ) &&
           success( "decoder scratch",
                    xrif_set_reordered( id, xrif_reordered_buffer( encoder ), xrif_reordered_buffer_size( encoder ) ) );
}

/// Configure one fully specified XRIF case and verify its effective settings and capacities.
static bool setup( const bench_case *cfg, bench_session *s )
{
    int codec   = lookup( codecs, cfg->m_codec );
    int reorder = lookup( reorders, cfg->m_reorder );
    int difference =
        !strcmp( cfg->m_difference, "none" ) ? XRIF_DIFFERENCE_NONE : lookup( predictors, cfg->m_difference );
    s->m_auto = !strcmp( cfg->m_difference, "auto" );
    if( !codec )
    {
        fprintf( stderr, "Unknown or unavailable codec %s (see --list)\n", cfg->m_codec );
        return false;
    }
    if( codec == XRIF_COMPRESS_HYBRID && reorder != XRIF_REORDER_BITPACK )
    {
        fprintf( stderr, "Hybrid compression requires --reorder bitpack\n" );
        return false;
    }
    if( codec == XRIF_COMPRESS_RICE && ( reorder != XRIF_REORDER_NONE || difference != XRIF_DIFFERENCE_NONE ) )
    {
        fprintf( stderr, "Rice compression requires --difference none --reorder none\n" );
        return false;
    }
    if( !reorder || !difference || ( ( reorder == XRIF_REORDER_NONE ) != ( difference == XRIF_DIFFERENCE_NONE ) ) ||
        ( codec != XRIF_COMPRESS_RICE && reorder == XRIF_REORDER_NONE && cfg->m_workers != 1 ) )
    {
        fprintf( stderr, "Use serial none/none or previous, pixell or auto with bytepack, renibble or bitpack\n" );
        return false;
    }

    if( !success( "xrif_new", xrif_new( &s->m_id ) ) )
        return false;
    xrif_t id = s->m_id;
    if( !success(
            "xrif_set_size",
            xrif_set_size( id, cfg->m_width, cfg->m_height, cfg->m_depth, cfg->m_frames, XRIF_TYPECODE_INT16 ) ) ||
        !success( "xrif_configure", xrif_configure( id, difference, reorder, codec ) ) ||
        !success( "xrif_set_omp_parallel", xrif_set_omp_parallel( id, cfg->m_workers > 1 ) ) ||
        !success( "xrif_set_omp_numthreads", xrif_set_omp_numthreads( id, cfg->m_workers ) ) )
        return false;

#if XRIF_HAVE_ZLIB
    if( codec == XRIF_COMPRESS_ZLIB )
    {
        int adaptive = !strcmp( cfg->m_codec, "zlib-adaptive" );
        if( !success( "xrif_set_zlib_adaptive", xrif_set_zlib_adaptive( id, adaptive ) ) ||
            xrif_zlib_adaptive( id ) != adaptive )
            return false;
    }
#endif

    if( xrif_width( id ) != cfg->m_width || xrif_height( id ) != cfg->m_height || xrif_depth( id ) != cfg->m_depth ||
        xrif_frames( id ) != cfg->m_frames || xrif_type_code( id ) != XRIF_TYPECODE_INT16 ||
        xrif_raw_size( id ) != s->m_bytes || xrif_difference_method( id ) != difference ||
        xrif_reorder_method( id ) != reorder || xrif_compress_method( id ) != codec || !xrif_compress_on_raw( id ) ||
        !xrif_calc_performance( id ) || xrif_omp_parallel( id ) != ( cfg->m_workers > 1 ) ||
        xrif_omp_numthreads( id ) != cfg->m_workers || !codec_settings( s, codec ) )
    {
        fprintf( stderr, "Effective XRIF settings differ from the requested case\n" );
        return false;
    }

    size_t raw       = xrif_min_raw_size( id );
    size_t reordered = xrif_min_reordered_size( id );
    if( raw < s->m_bytes || raw > PTRDIFF_MAX || !reordered || reordered > PTRDIFF_MAX ||
        !xrif_min_compressed_size( id ) )
    {
        fprintf( stderr, "Image exceeds XRIF buffer or codec limits\n" );
        return false;
    }
    if( !set_workers( cfg->m_workers, &s->m_workers ) || !success( "xrif_allocate", xrif_allocate( id ) ) )
        return false;

    s->m_pixels = xrif_raw_buffer( id );
    if( !s->m_pixels || xrif_raw_buffer_size( id ) < raw || !xrif_reordered_buffer( id ) ||
        xrif_reordered_buffer_size( id ) < reordered )
    {
        fprintf( stderr, "Missing or undersized XRIF buffers\n" );
        return false;
    }
    return !cfg->m_persistent || setup_decoder( cfg, s );
}

/// Time one public operation, excluding direction changes and all verification.
static bool measure( xrif_t id, const char *name, xrif_error_t ( *operation )( xrif_t ), uint64_t *ns )
{
    uint64_t     start  = bench_now_ns();
    xrif_error_t status = operation( id );
    uint64_t     end    = bench_now_ns();
    if( !success( name, status ) )
        return false;
    return bench_elapsed( name, start, end, ns );
}

/// Encode, check the XRIF payload and decode into the same raw buffer.
static bool roundtrip( bench_session *s, bench_sample *sample )
{
    xrif_t id         = s->m_id;
    bool   persistent = s->m_decode_id != XRIF_NULL_HANDLE;
    if( ( !persistent &&
          !success( "select compression", xrif_set_compress_direction( id, XRIF_DIRECTION_COMPRESS ) ) ) ||
        !measure( id,
                  s->m_auto ? "xrif_encode_auto" : "xrif_encode",
                  s->m_auto ? xrif_encode_auto : xrif_encode,
                  &sample->m_encode_ns ) )
        return false;
    if( s->m_auto )
    {
        int selected = xrif_difference_method( id );
        if( selected != XRIF_DIFFERENCE_PREVIOUS && selected != XRIF_DIFFERENCE_PIXELL )
        {
            fprintf( stderr, "Invalid predictor selection\n" );
            return false;
        }
        sample->m_difference = selected == XRIF_DIFFERENCE_PIXELL ? "auto-pixell" : "auto-previous";
    }
    size_t size = xrif_compressed_size( id );
    if( !size || size > xrif_raw_buffer_size( id ) ||
        xrif_compression_ratio( id ) != (double)size / (double)s->m_bytes )
    {
        fprintf( stderr, "Invalid XRIF payload size or compression ratio\n" );
        return false;
    }
    sample->m_payload_bytes = size;
    if( persistent )
    {
        xrif_t decoder = s->m_decode_id;
        if( !success( "decoder length", xrif_set_compressed_size( decoder, size ) ) ||
            ( s->m_auto &&
              !success( "decoder predictor", xrif_set_difference_method( decoder, xrif_difference_method( id ) ) ) ) )
            return false;
        id = decoder;
    }
    else if( !success( "select decompression", xrif_set_compress_direction( id, XRIF_DIRECTION_DECOMPRESS ) ) )
        return false;
    return measure( id, "xrif_decode", xrif_decode, &sample->m_decode_ns );
}

/// Release the case handle, including partially configured handles.
static bool release( bench_session *s )
{
    bool ok = s->m_decode_id == XRIF_NULL_HANDLE || success( "delete decoder", xrif_delete( s->m_decode_id ) );
    return ( s->m_id == XRIF_NULL_HANDLE || success( "xrif_delete", xrif_delete( s->m_id ) ) ) && ok;
}

const bench_adapter bench_xrif = {
    "xrif", "single_handle_switch", "lz4", "previous", "bytepack", setup, roundtrip, release };
