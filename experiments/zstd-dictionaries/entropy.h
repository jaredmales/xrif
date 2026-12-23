/** \file entropy.h
 * \brief Single-threaded encoder experiment for measure.c and Zstandard 1.5.7.
 */
#ifndef xrif_experiment_entropy_h
#define xrif_experiment_entropy_h

/// Controls read by the instrumented static encoder only.
const ZSTD_CDict *xrif_seed;
int               xrif_prefer_huffman;
int               xrif_prefer_fse;

/// Finalize statistics from complete transformed messages split on Zstandard block boundaries.
static size_t
tables( fitsfile *fp, const config *cfg, long training, long frames, unsigned id, unsigned char *dict, size_t capacity )
{
    CHECK( training % frames == 0 );
    xrif_t  h      = setup( cfg, frames, XRIF_DIRECTION_COMPRESS );
    size_t  bytes  = xrif_min_reordered_size( h );
    size_t  groups = training / frames, block = 128 * 1024, parts = ( bytes + block - 1 ) / block;
    size_t *sizes   = malloc( groups * parts * sizeof( *sizes ) );
    char   *samples = malloc( groups * bytes );
    CHECK( sizes && samples );
    for( size_t i = 0; i < groups; i++ )
    {
        char *input = read_frames( fp, cfg, i * frames, frames );
        memcpy( xrif_raw_buffer( h ), input, xrif_raw_size( h ) );
        free( input );
        CHECK( !xrif_difference( h ) && !xrif_reorder( h ) );
        memcpy( samples + i * bytes, xrif_reordered_buffer( h ), bytes );
        for( size_t j = 0; j < parts; j++ )
            sizes[i * parts + j] = j + 1 == parts ? bytes - j * block : block;
    }
    CHECK( !xrif_delete( h ) );
    ZDICT_params_t      params = { cfg->m_level, 0, id };
    const unsigned char empty  = 0;
    size_t n = ZDICT_finalizeDictionary( dict, capacity, &empty, 0, samples, sizes, groups * parts, params );
    free( samples );
    free( sizes );
    CHECK( !ZDICT_isError( n ) && n <= capacity && n > 20 && ZDICT_getDictHeaderSize( dict, n ) == n - 8 );
    // A decoder must start with the same repeat offsets as an ordinary encoder.
    const unsigned char tail[20] = { 1, 0, 0, 0, 4, 0, 0, 0, 8 };
    CHECK( !memcmp( dict + n - sizeof( tail ), tail, sizeof( tail ) ) && ZDICT_getDictID( dict, n ) == id );
    FILE *f = fopen( "tables.zdict", "wbx" );
    CHECK( f && fwrite( dict, 1, n, f ) == n && !fclose( f ) );
    return n;
}

/// Rotate the order of the modes on the same two handles. Capture one untimed batch per mode.
static void entropy( fitsfile *fp, const config *cfg, long frames, unsigned id, int rounds )
{
    CHECK( cfg->m_width == 120 && cfg->m_count >= 512 && 256 % frames == 0 );
    unsigned char dict[1024];
    size_t        n  = tables( fp, cfg, 256, frames, id, dict, sizeof( dict ) );
    ZSTD_CDict   *cd = ZSTD_createCDict( dict, n, cfg->m_level );
    ZSTD_DDict   *dd = ZSTD_createDDict( dict, n );
    CHECK( cd && dd );
    char  *input = read_frames( fp, cfg, cfg->m_count - 256, 256 );
    xrif_t enc = setup( cfg, frames, XRIF_DIRECTION_COMPRESS ), dec = setup( cfg, frames, XRIF_DIRECTION_DECOMPRESS );
#ifdef XRIF_FIXED_BLOCKS
    CHECK( !ZSTD_isError( ZSTD_CCtx_setParameter( xrif_zstd_cctx( enc ), ZSTD_c_blockSplitterLevel, 1 ) ) );
#endif
#if defined( XRIF_STOCK ) && defined( ZSTD_STATIC_LINKING_ONLY )
    const char *names[] = { "plain", "unsplit" };
#else
    const char *names[] = { "plain", "minimal", "seed", "huf", "fse", "both", "within", "fast_fse", "fast_both" };
#endif
#ifdef XRIF_STOCK
    const int count = 2;
#else
    const int count = sizeof( names ) / sizeof( *names );
#endif
    puts( "mode,pair,id,id_bytes,raw,compressed,cctx,dctx,encode,decode,compress,decompress" );
    for( int r = 0; r <= rounds; r++ )
    {
        for( int i = 0; i < count; i++ )
        {
            int m = ( r + ( r % 2 ? i : count - i ) ) % count;
#if defined( XRIF_STOCK ) && defined( ZSTD_STATIC_LINKING_ONLY )
            int external = 0;
            CHECK( !ZSTD_isError( ZSTD_CCtx_setParameter( xrif_zstd_cctx( enc ), ZSTD_c_blockSplitterLevel, m ) ) );
#else
            int external        = m != 0 && m != 6;
            xrif_seed           = ( external && m != 1 ) ? cd : NULL;
            xrif_prefer_huffman = m == 3 || m == 5 || m == 6 || m == 8;
            xrif_prefer_fse     = m >= 7 ? 2 : ( m == 4 || m == 5 );
            attach( enc, dec, m == 1 ? cd : NULL, external ? dd : NULL );
#endif
            if( !r )
            {
                char path[32];
                snprintf( path, sizeof( path ), "%s.zst", names[m] );
                capture = fopen( path, "wbx" );
                CHECK( capture );
            }
            printf( "%s,", names[m] );
            measure( enc, dec, input, 256 / frames, r, external ? id : 0 );
            if( capture )
            {
                CHECK( !fclose( capture ) );
                capture = NULL;
            }
        }
    }
    xrif_seed = NULL;
    CHECK( !xrif_delete( enc ) && !xrif_delete( dec ) );
    CHECK( !ZSTD_freeCDict( cd ) && !ZSTD_freeDDict( dd ) );
    free( input );
}
#endif
