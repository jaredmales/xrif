/** \file measure.c
 * \brief Measure saved Zstandard dictionaries on the local XRIF FITS benchmarks.
 */
#define _POSIX_C_SOURCE 200809L
#include <xrif.h>
#include <fitsio.h>
#include <zdict.h>
#include <zstd.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK( expr )                                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        if( !( expr ) )                                                                                                \
        {                                                                                                              \
            fprintf( stderr, "line %d failed: %s\n", __LINE__, #expr );                                                \
            exit( EXIT_FAILURE );                                                                                      \
        }                                                                                                              \
    } while( 0 )

typedef struct
{
    long m_width, m_height, m_count; ///< FITS cube dimensions.
    int  m_reorder, m_level;         ///< Transform and Zstandard compression level.
    int  m_whole;                    ///< Use a whole training image as one sample in the single-image control.
    int  m_shared;                   ///< Reuse one pair of contexts for the timing control.
} config;

/// Return monotonic elapsed seconds from a fixed origin.
static double now( void )
{
    struct timespec ts;
    CHECK( clock_gettime( CLOCK_MONOTONIC, &ts ) == 0 );
    return ts.tv_sec + 1e-9 * ts.tv_nsec;
}

/// Read a contiguous range of physical unsigned 16-bit samples from a benchmark cube.
static char *read_frames( fitsfile *fp, const config *cfg, long first, long count )
{
    long  pixels = cfg->m_width * cfg->m_height;
    int   status = 0;
    char *data   = malloc( 2 * pixels * count );
    CHECK( data && sizeof( unsigned short ) == 2 );
    CHECK( !fits_read_img( fp, TUSHORT, 1 + first * pixels, count * pixels, NULL, data, NULL, &status ) );
    return data;
}

/// Use a distinct persistent handle for each direction and each benchmark arm.
static xrif_t setup( const config *cfg, long frames, int direction )
{
    xrif_t id;
    int    diff = cfg->m_reorder == XRIF_REORDER_NONE ? XRIF_DIFFERENCE_NONE : XRIF_DIFFERENCE_PREVIOUS;
    CHECK( !xrif_new( &id ) );
    CHECK( !xrif_set_size( id, cfg->m_width, cfg->m_height, 1, frames, XRIF_TYPECODE_INT16 ) );
    CHECK( !xrif_configure( id, diff, cfg->m_reorder, XRIF_COMPRESS_ZSTD ) );
    CHECK( !xrif_set_zstd_level( id, cfg->m_level ) );
    if( direction == XRIF_DIRECTION_DECOMPRESS )
        CHECK( !xrif_set_compress_direction( id, direction ) );
    CHECK( !xrif_allocate( id ) );
    CHECK( xrif_calc_performance( id ) && !xrif_omp_parallel( id ) && xrif_zstd_level( id ) == cfg->m_level );
    return id;
}

#ifdef XRIF_ENTROPY
/// Concatenated warm-up frames for independent block inspection.
static FILE *capture;
#endif

#ifdef XRIF_LOW_BYTES
    #include "low_bytes.h"
#endif

/// Time a batch of independent Zstandard frames and verify each decoded message.
static void measure( xrif_t enc, xrif_t dec, const char *data, long groups, int pair, unsigned id )
{
    size_t   raw = xrif_raw_size( enc ), out = 0;
    char    *src = xrif_raw_buffer( enc ), *dst = xrif_raw_buffer( dec );
    double   encode = 0, decode = 0, compress = 0, decompress = 0;
    unsigned id_bytes = 0;
    for( long i = 0; i < groups; i++ )
    {
        const char *image = data + i * raw;
        memcpy( src, image, raw );
        double start = now();
        CHECK( !xrif_encode( enc ) );
        encode += now() - start;
        compress += xrif_compress_time( enc );
        size_t n = xrif_compressed_size( enc );
        CHECK( n >= 5 && n <= xrif_raw_buffer_size( dec ) );
        CHECK( ZSTD_getDictID_fromFrame( src, n ) == id );
#ifdef XRIF_LOW_BYTES
        check_frame( enc, dec, src, n );
#endif
        // The low two bits of the frame header descriptor select the ID field width.
        static const unsigned widths[] = { 0, 1, 2, 4 };
        unsigned              width    = widths[src[4] & 3];
        CHECK( ( id != 0 ) == ( width != 0 ) );
        id_bytes += width;
        out += n;
#ifdef XRIF_ENTROPY
        if( capture )
            CHECK( fwrite( src, 1, n, capture ) == n );
#endif
        if( id && pair == 0 && i == 0 )
        {
            CHECK( ZSTD_isError(
                ZSTD_decompress( xrif_reordered_buffer( dec ), xrif_min_reordered_size( dec ), src, n ) ) );
        }
        memcpy( dst, src, n );
        CHECK( !xrif_set_compressed_size( dec, n ) );
        start = now();
        CHECK( !xrif_decode( dec ) );
        decode += now() - start;
        decompress += xrif_decompress_time( dec );
        CHECK( !memcmp( dst, image, raw ) );
    }
    printf( "%d,%u,%u,%zu,%zu,%zu,%zu,%.9f,%.9f,%.9f,%.9f\n",
            pair,
            id,
            id_bytes,
            groups * raw,
            out,
            ZSTD_sizeof_CCtx( xrif_zstd_cctx( enc ) ),
            ZSTD_sizeof_DCtx( xrif_zstd_dctx( dec ) ),
            encode,
            decode,
            compress,
            decompress );
    fflush( stdout );
}

/// Concatenate transformed training messages, splitting large buffers into roughly 8 KiB samples.
static size_t train( fitsfile *fp, const config *cfg, long training, long frames, void *dict, size_t capacity )
{
    long batch = frames < training ? frames : training;
    CHECK( training % batch == 0 );
    xrif_t  id      = setup( cfg, batch, XRIF_DIRECTION_COMPRESS );
    size_t  bytes   = xrif_min_reordered_size( id );
    size_t  total   = bytes * ( training / batch );
    size_t  parts   = cfg->m_whole ? 1 : ( bytes + 8191 ) / 8192;
    size_t  count   = parts * ( training / batch );
    size_t *sizes   = malloc( count * sizeof( *sizes ) );
    char   *samples = malloc( total );
    CHECK( samples && sizes );
    for( long i = 0; i < training / batch; i++ )
    {
        char *data = read_frames( fp, cfg, i * batch, batch );
        memcpy( xrif_raw_buffer( id ), data, xrif_raw_size( id ) );
        free( data );
        CHECK( !xrif_difference( id ) && !xrif_reorder( id ) );
        memcpy( samples + i * bytes, xrif_reordered_buffer( id ), bytes );
        for( size_t j = 0; j < parts; j++ )
            sizes[i * parts + j] = bytes / parts + ( j < bytes % parts );
    }
    CHECK( !xrif_delete( id ) );
    double start = now();
    size_t n     = ZDICT_trainFromBuffer( dict, capacity, samples, sizes, count );
    double secs  = now() - start;
    if( ZDICT_isError( n ) )
        fprintf( stderr, "%s\n", ZDICT_getErrorName( n ) );
    CHECK( !ZDICT_isError( n ) && n > 0 && n <= capacity );
    free( samples );
    free( sizes );
    fprintf( stderr, "%zu,%zu,%.9f,", total, count, secs );
    return n;
}

/// Switch both references outside the timed calls. The caller owns the prepared dictionaries.
static void attach( xrif_t enc, xrif_t dec, const ZSTD_CDict *cd, const ZSTD_DDict *dd )
{
    CHECK( !ZSTD_isError( ZSTD_CCtx_refCDict( xrif_zstd_cctx( enc ), cd ) ) );
    CHECK( !ZSTD_isError( ZSTD_DCtx_refDDict( xrif_zstd_dctx( dec ), dd ) ) );
}

/// Check whether the only change is the four-byte dictionary ID and its two descriptor bits.
static int only_id_changed( xrif_t plain, xrif_t trained )
{
    const unsigned char *a     = (const unsigned char *)xrif_raw_buffer( plain );
    const unsigned char *b     = (const unsigned char *)xrif_raw_buffer( trained );
    size_t               bytes = xrif_compressed_size( plain );
    if( bytes < 6 || xrif_compressed_size( trained ) != bytes + 4 || ( a[4] & 3 ) || ( a[4] | 3 ) != b[4] )
        return 0;
    size_t offset = ( a[4] & 32 ) ? 5 : 6; // A non-single-segment frame includes a window descriptor.
    return !memcmp( a, b, 4 ) && ( offset == 5 || a[5] == b[5] ) &&
           !memcmp( a + offset, b + offset + 4, bytes - offset );
}

/// Save the portable bytes, reload from disk and prepare both reusable objects before timing.
static void compare( fitsfile     *fp,
                     const config *cfg,
                     long          training,
                     long          frames,
                     long          groups,
                     size_t        capacity,
                     int           pairs,
                     const char   *data,
                     xrif_t        enc,
                     xrif_t        dec )
{
    void *dict = malloc( capacity );
    CHECK( dict );
    size_t n    = train( fp, cfg, training, frames, dict, capacity );
    FILE  *file = fopen( "saved.zdict", "wbx" );
    CHECK( file && fwrite( dict, 1, n, file ) == n && !fclose( file ) );
    memset( dict, 0, n );
    file = fopen( "saved.zdict", "rb" );
    CHECK( file && fread( dict, 1, n, file ) == n && fgetc( file ) == EOF && !ferror( file ) && !fclose( file ) );
    unsigned id     = ZSTD_getDictID_fromDict( dict, n );
    size_t   header = ZDICT_getDictHeaderSize( dict, n );
    CHECK( id && !ZDICT_isError( header ) && header <= n );
    double      start = now();
    ZSTD_CDict *cd    = ZSTD_createCDict( dict, n, cfg->m_level );
    double      mid   = now();
    ZSTD_DDict *dd    = ZSTD_createDDict( dict, n );
    double      end   = now();
    CHECK( cd && dd );
    free( dict );
    fprintf( stderr,
             "%zu,%zu,%u,%zu,%zu,%.9f,%.9f\n",
             n,
             header,
             id,
             ZSTD_sizeof_CDict( cd ),
             ZSTD_sizeof_DDict( dd ),
             mid - start,
             end - mid );
    xrif_t ce = setup( cfg, frames, XRIF_DIRECTION_COMPRESS ), de = setup( cfg, frames, XRIF_DIRECTION_DECOMPRESS );
    attach( ce, de, cd, dd );
    measure( ce, de, data, groups, 0, id );
    if( cfg->m_shared && groups == 1 )
    {
        FILE *check = fopen( "only_id_changed.txt", "wx" );
        CHECK( check && fprintf( check, "%d\n", only_id_changed( enc, ce ) ) > 0 && !fclose( check ) );
    }
    for( int pair = 1; pair <= pairs; pair++ )
    {
        for( int turn = 0; turn < 2; turn++ )
        {
            int trained = ( pair + turn ) % 2 == 0;
            if( cfg->m_shared )
                attach( enc, dec, trained ? cd : NULL, trained ? dd : NULL );
            int separate = trained && !cfg->m_shared;
            measure( separate ? ce : enc, separate ? de : dec, data, groups, pair, trained ? id : 0 );
        }
    }
    if( cfg->m_shared )
        attach( enc, dec, NULL, NULL );
    CHECK( !xrif_delete( ce ) && !xrif_delete( de ) );
    CHECK( !ZSTD_freeCDict( cd ) && !ZSTD_freeDDict( dd ) );
}

/// Try both ways of swapping the two equal-ID dictionaries from the single-image control.
/// Compare final pixel bytes even when XRIF reports success.
static void check_identity( const char *source, const char *split, const char *whole )
{
    const char   *paths[] = { split, whole };
    unsigned char dicts[2][8192];
    unsigned      ids[2];
    for( int i = 0; i < 2; i++ )
    {
        FILE *f = fopen( paths[i], "rb" );
        CHECK( f && fread( dicts[i], 1, sizeof( dicts[i] ), f ) == sizeof( dicts[i] ) && fgetc( f ) == EOF &&
               !ferror( f ) && !fclose( f ) );
        ids[i] = ZSTD_getDictID_fromDict( dicts[i], sizeof( dicts[i] ) );
    }
    CHECK( ids[0] && ids[0] == ids[1] && memcmp( dicts[0], dicts[1], sizeof( dicts[0] ) ) );
    fitsfile *fp;
    int       status = 0;
    config    cfg    = { 120, 120, 512, XRIF_REORDER_BYTEPACK, -1, 0, 0 };
    CHECK( !fits_open_file( &fp, source, READONLY, &status ) );
    char *images = read_frames( fp, &cfg, 256, 256 );
    CHECK( !fits_close_file( fp, &status ) );
    puts( "encoder,id,errors,wrong_success,correct_success" );
    for( int i = 0; i < 2; i++ )
    {
        xrif_t      enc = setup( &cfg, 1, XRIF_DIRECTION_COMPRESS ), dec = setup( &cfg, 1, XRIF_DIRECTION_DECOMPRESS );
        ZSTD_CDict *cd = ZSTD_createCDict( dicts[i], sizeof( dicts[i] ), cfg.m_level );
        ZSTD_DDict *dd = ZSTD_createDDict( dicts[1 - i], sizeof( dicts[1 - i] ) );
        CHECK( cd && dd );
        attach( enc, dec, cd, dd );
        int    errors = 0, wrong = 0, correct = 0;
        size_t bytes = xrif_raw_size( enc );
        for( int j = 0; j < 256; j++ )
        {
            const char *image = images + j * bytes;
            memcpy( xrif_raw_buffer( enc ), image, bytes );
            CHECK( !xrif_encode( enc ) );
            size_t n = xrif_compressed_size( enc );
            CHECK( n <= xrif_raw_buffer_size( dec ) &&
                   ZSTD_getDictID_fromFrame( xrif_raw_buffer( enc ), n ) == ids[i] );
            memcpy( xrif_raw_buffer( dec ), xrif_raw_buffer( enc ), n );
            CHECK( !xrif_set_compressed_size( dec, n ) );
            if( xrif_decode( dec ) != XRIF_NOERROR )
                ++errors;
            else if( memcmp( xrif_raw_buffer( dec ), image, bytes ) )
                ++wrong;
            else
                ++correct;
        }
        printf( "%s,%u,%d,%d,%d\n", i ? "whole" : "split", ids[i], errors, wrong, correct );
        CHECK( !xrif_delete( enc ) && !xrif_delete( dec ) );
        CHECK( !ZSTD_freeCDict( cd ) && !ZSTD_freeDDict( dd ) );
    }
    free( images );
}

#ifdef ZSTD_STATIC_LINKING_ONLY
/// Compare automatic, copied and in-place dictionary tables for 256 one-image messages.
static void probe( const char *source, const char *path )
{
    config    cfg = { 120, 120, 512, XRIF_REORDER_BYTEPACK, -1, 0, 0 };
    fitsfile *fp;
    int       status = 0;
    CHECK( !fits_open_file( &fp, source, READONLY, &status ) );
    char *images = read_frames( fp, &cfg, 256, 256 );
    CHECK( !fits_close_file( fp, &status ) );
    unsigned char dict[32768];
    FILE         *f = fopen( path, "rb" );
    CHECK( f && fread( dict, 1, sizeof( dict ), f ) == sizeof( dict ) && fgetc( f ) == EOF && !fclose( f ) );
    ZSTD_compressionParameters p = ZSTD_getCParams( -1, 28800, 0 );
    fprintf( stderr, "Zstd %s\n", ZSTD_versionString() );
    puts( "mode,pair,id,id_bytes,raw,compressed,cctx,dctx,encode,decode,compress,decompress" );
    ZSTD_CDict *normal = ZSTD_createCDict( dict, sizeof( dict ), -1 );
    ZSTD_CDict *fixed =
        ZSTD_createCDict_advanced( dict, sizeof( dict ), ZSTD_dlm_byCopy, ZSTD_dct_fullDict, p, ZSTD_defaultCMem );
    ZSTD_DDict *dd = ZSTD_createDDict( dict, sizeof( dict ) );
    CHECK( normal && fixed && dd && ZSTD_getDictID_fromDict( dict, sizeof( dict ) ) );
    ZSTD_CDict           *modes[] = { NULL, normal, normal, normal, fixed, fixed };
    ZSTD_dictAttachPref_e prefs[] = { ZSTD_dictDefaultAttach,
                                      ZSTD_dictDefaultAttach,
                                      ZSTD_dictForceCopy,
                                      ZSTD_dictForceAttach,
                                      ZSTD_dictForceCopy,
                                      ZSTD_dictForceAttach };
    xrif_t enc = setup( &cfg, 1, XRIF_DIRECTION_COMPRESS ), dec = setup( &cfg, 1, XRIF_DIRECTION_DECOMPRESS );
    for( int round = 0; round <= 24; round++ )
    {
        for( int i = 0; i < 6; i++ )
        {
            int mode = round % 2 ? ( round + i ) % 6 : ( round + 6 - i ) % 6;
            CHECK(
                !ZSTD_isError( ZSTD_CCtx_setParameter( xrif_zstd_cctx( enc ), ZSTD_c_forceAttachDict, prefs[mode] ) ) );
            attach( enc, dec, modes[mode], mode ? dd : NULL );
            printf( "%d,", mode );
            measure( enc, dec, images, 256, round, mode ? ZSTD_getDictID_fromDict( dict, sizeof( dict ) ) : 0 );
        }
    }
    CHECK( !xrif_delete( enc ) && !xrif_delete( dec ) );
    CHECK( !ZSTD_freeCDict( normal ) && !ZSTD_freeCDict( fixed ) && !ZSTD_freeDDict( dd ) );
    free( images );
}
#endif

#ifdef XRIF_ENTROPY
    #include "entropy.h"
#endif

#ifdef XRIF_OVERHEAD
    #include "overhead.h"
#endif

#ifdef XRIF_LOW_BYTES
/// Rotate and reverse the order to balance time and buffer warmup over six rounds.
static void low_bytes( fitsfile *fp, const config *cfg, long frames, int rounds, int fixed, int aligned )
{
    CHECK( cfg->m_reorder == XRIF_REORDER_BYTEPACK && cfg->m_count % frames == 0 );
    char  *input = read_frames( fp, cfg, 0, cfg->m_count );
    xrif_t enc = setup( cfg, frames, XRIF_DIRECTION_COMPRESS ), dec = setup( cfg, frames, XRIF_DIRECTION_DECOMPRESS );
    if( fixed )
        CHECK( !ZSTD_isError( ZSTD_CCtx_setParameter( xrif_zstd_cctx( enc ), ZSTD_c_blockSplitterLevel, 1 ) ) );
    size_t       plane      = xrif_raw_size( enc ) / 2;
    const size_t block      = 128 * 1024;
    const size_t prefixes[] = { 0, plane, plane / block * block };
    const char  *names[]    = { "ordinary", "plane", "aligned" };
    int          count      = aligned && prefixes[2] && prefixes[2] != plane ? 3 : 2;
    puts( "mode,prefix,pair,id,id_bytes,raw,compressed,cctx,dctx,encode,decode,compress,decompress" );
    for( int r = 0; r <= rounds; r++ )
    {
        for( int i = 0; i < count; i++ )
        {
            int m        = ( r + ( r % 2 ? i : count - i ) ) % count;
            raw_prefix   = prefixes[m];
            copy_seconds = zstd_seconds = 0;
            printf( "%s,%zu,", names[m], raw_prefix );
            measure( enc, dec, input, cfg->m_count / frames, r, 0 );
            CHECK( zstd_seconds > 0 );
            fprintf( stderr, "%s,%d,%.9f,%.9f\n", names[m], r, copy_seconds, zstd_seconds );
        }
    }
    CHECK( !xrif_delete( enc ) && !xrif_delete( dec ) );
    free( input );
}
#endif

/// Accept a bounded integer from the experiment runner.
static long number( const char *s, long min, long max )
{
    char *end;
    long  value = strtol( s, &end, 10 );
    CHECK( end != s && !*end && value >= min && value <= max );
    return value;
}

/// Inspect a full cube or compare its held-out suffix using a dictionary learned from the prefix.
int main( int argc, char **argv )
{
#ifdef ZSTD_STATIC_LINKING_ONLY
    if( argc == 4 && !strcmp( argv[1], "--probe" ) )
    {
        probe( argv[2], argv[3] );
        return 0;
    }
#endif
    if( argc == 5 && !strcmp( argv[1], "--swap" ) )
    {
        check_identity( argv[2], argv[3], argv[4] );
        return 0;
    }
    int whole      = argc == 10 && !strcmp( argv[9], "whole" );
    int shared     = argc == 10 && !strcmp( argv[9], "shared" );
    int table_test = 0;
#ifdef XRIF_ENTROPY
    table_test = argc == 8 && !strcmp( argv[5], "entropy" );
#endif
    int size_test = 0;
#ifdef XRIF_OVERHEAD
    size_test = argc == 6 && !strcmp( argv[5], "overhead" );
#endif
    int low_test = 0;
#ifdef XRIF_LOW_BYTES
    low_test = ( argc == 7 || ( argc == 8 && !strcmp( argv[7], "plane" ) ) ) &&
               ( !strcmp( argv[5], "low" ) || !strcmp( argv[5], "fixed" ) );
#endif
    CHECK( argc == 9 || whole || shared || table_test || size_test || low_test );
    int       status = 0, ndim = 0;
    long      dims[3];
    fitsfile *fp;
    CHECK( !fits_open_file( &fp, argv[1], READONLY, &status ) );
    CHECK( !fits_get_img_dim( fp, &ndim, &status ) && ndim == 3 && !fits_get_img_size( fp, 3, dims, &status ) );
    CHECK( dims[0] == dims[1] &&
           ( ( dims[0] == 120 && ( dims[2] == 512 || dims[2] == 30000 ) ) || ( dims[0] == 1024 && dims[2] == 512 ) ) );
    config cfg = { dims[0],
                   dims[1],
                   dims[2],
                   number( argv[2], -1, 300 ),
                   number( argv[3], -1, ( low_test || size_test ) ? ZSTD_maxCLevel() : 3 ),
                   whole,
                   shared };
#ifdef XRIF_ENTROPY
    if( table_test )
    {
        entropy( fp, &cfg, number( argv[4], 1, 256 ), number( argv[6], 65536, 2147483647 ), number( argv[7], 1, 100 ) );
        CHECK( !fits_close_file( fp, &status ) );
        return 0;
    }
#endif
#ifdef XRIF_OVERHEAD
    if( size_test )
    {
        overhead( fp, &cfg, number( argv[4], 1, cfg.m_count ) );
        CHECK( !fits_close_file( fp, &status ) );
        return 0;
    }
#endif
#ifdef XRIF_LOW_BYTES
    if( low_test )
    {
        low_bytes( fp,
                   &cfg,
                   number( argv[4], 1, cfg.m_count ),
                   number( argv[6], 1, 100 ),
                   !strcmp( argv[5], "fixed" ),
                   argc == 7 );
        CHECK( !fits_close_file( fp, &status ) );
        return 0;
    }
#endif
    long   frames = number( argv[4], 1, cfg.m_count ), groups = number( argv[5], 1, cfg.m_count / frames );
    long   training = number( argv[6], 0, cfg.m_count - frames * groups );
    size_t capacity = number( argv[7], 0, 64 ) * 1024;
    int    pairs    = number( argv[8], 0, 100 );
    CHECK( !cfg.m_whole || frames == 1 );
    CHECK( ( training && capacity && pairs ) || ( !training && !capacity && !pairs ) );
    char  *data = read_frames( fp, &cfg, cfg.m_count - frames * groups, frames * groups );
    xrif_t enc = setup( &cfg, frames, XRIF_DIRECTION_COMPRESS ), dec = setup( &cfg, frames, XRIF_DIRECTION_DECOMPRESS );
    puts( "pair,id,id_bytes,raw,compressed,cctx,dctx,encode,decode,compress,decompress" );
    measure( enc, dec, data, groups, 0, 0 );
    if( training )
        compare( fp, &cfg, training, frames, groups, capacity, pairs, data, enc, dec );
    CHECK( !fits_close_file( fp, &status ) );
    CHECK( !xrif_delete( enc ) && !xrif_delete( dec ) );
    free( data );
    return 0;
}
