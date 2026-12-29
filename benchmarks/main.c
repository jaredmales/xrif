/** \file main.c
 * \brief Select one XRIF benchmark case from the command line.
 */
#include "benchmark.h"
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/// Describe the accepted arguments and defaults.
static void usage( FILE *out )
{
#ifdef XRIF_PROFILE_HYBRID
    fputs( "Usage: xrif_hybrid_profile [--list | --help | options]\n"
           "  Uses xrif_benchmark input and predictor options with Hybrid, BITPACK and one worker.\n"
           "  --input fits --file PATH [--first-frame N] [--frames COUNT]\n"
           "  --input synthetic --pattern ramp-v1|noise-v1 --width W --height H --frames COUNT\n"
           "  --difference mean-100 --handles single|persistent --warmup 1 --repeat 5\n"
           "  Output is a per-plane CPU diagnostic CSV. See benchmarks/README.md.\n",
           out );
#else
    fputs( "Usage: xrif_benchmark [--list | --help | options]\n"
           "  --backend xrif|rice|blosc2|jxl (lossless JPEG XL effort 1)\n"
           "  --input synthetic --pattern ramp-v1|noise-v1 --seed 7919\n"
           "  --width 17 --height 13 --depth 1 --frames 3\n"
           "  --input fits --file PATH [--first-frame N] [--frames COUNT] (zero-based, default entire cube)\n"
           "  XRIF only: --codec lz4|lz4hc|fastlz|zlib|zlib-adaptive|zstd|xz|hybrid|rice\n"
           "  XRIF only: --handles single|persistent (default single, hybrid requires bitpack, Rice uses none/none)\n"
           "  XRIF only: --difference mean|mean-N|mean-paeth|previous|pixell|paeth|auto --reorder "
           "bytepack|renibble|bitpack\n"
           "  XRIF default: mean (100 frames) with bitpack, mean-0 uses all frames\n"
           "  Experiment: --difference fixed2|fixed9|mean-fixed2|mean-fixed9|mean-ema|mean-staged|mean-fused|"
           "mean-tiled|mean-moving|median-moving --reorder bitpack\n"
           "  XRIF only: --difference none --reorder none   (Rice or serial control)\n"
           "  --workers 1 --warmup 1 --repeat 5\n"
           "Use --list to check backend, input, codec and OpenMP availability.\n",
           out );
#endif
}

/// Parse an unsigned decimal value without signs, whitespace, overflow or trailing characters.
static bool number( const char *text, uint32_t min, uint32_t max, uint32_t *value )
{
    if( *text < '0' || *text > '9' )
        return false;
    char *end;
    errno       = 0;
    uintmax_t n = strtoumax( text, &end, 10 );
    if( errno || *end || n < min || n > max )
        return false;
    *value = (uint32_t)n;
    return true;
}

/// Resolve a single case, rejecting unknown or repeated options.
static bool parse( int argc, char **argv, bench_case *cfg, const bench_adapter **adapter )
{
    uint32_t workers = 1, warmup = 1, repeat = 5;
    bool     fits = false, first_given = false, seed_given = false, handles_given = false;
    *adapter = &bench_xrif;
    *cfg     = (bench_case){ .m_seed = 7919 };
    for( int i = 1; i < argc; i += 2 )
    {
        const char *key = argv[i];
        if( i + 1 == argc )
        {
            fprintf( stderr, "Expected a value for %s\n", key );
            return false;
        }
        for( int j = 1; j < i; j += 2 )
        {
            if( !strcmp( key, argv[j] ) )
            {
                fprintf( stderr, "Duplicate option %s\n", key );
                return false;
            }
        }
        const char *value = argv[i + 1];
        bool        ok    = true;
        if( !strcmp( key, "--input" ) )
        {
            fits = !strcmp( value, "fits" );
            ok   = fits || !strcmp( value, "synthetic" );
        }
        else if( !strcmp( key, "--file" ) )
        {
            cfg->m_file = value;
            ok          = *value != '\0';
        }
        else if( !strcmp( key, "--first-frame" ) )
        {
            first_given = true;
            ok          = number( value, 0, UINT32_MAX, &cfg->m_first_frame );
        }
        else if( !strcmp( key, "--backend" ) )
        {
            size_t index = 0;
            while( bench_backends[index] && strcmp( value, bench_backends[index]->m_name ) )
                ++index;
            *adapter = bench_backends[index];
            if( !*adapter )
            {
                fprintf( stderr, "Unknown or unavailable backend %s (see --list)\n", value );
                return false;
            }
        }
        else if( !strcmp( key, "--pattern" ) )
        {
            cfg->m_pattern = value;
            ok             = !strcmp( value, "ramp-v1" ) || !strcmp( value, "noise-v1" );
        }
        else if( !strcmp( key, "--handles" ) )
        {
            handles_given     = true;
            cfg->m_persistent = !strcmp( value, "persistent" );
            ok                = cfg->m_persistent || !strcmp( value, "single" );
        }
        else if( !strcmp( key, "--codec" ) )
            cfg->m_codec = value;
        else if( !strcmp( key, "--difference" ) )
            cfg->m_difference = value;
        else if( !strcmp( key, "--reorder" ) )
            cfg->m_reorder = value;
        else if( !strcmp( key, "--width" ) )
            ok = number( value, 1, UINT32_MAX, &cfg->m_width );
        else if( !strcmp( key, "--height" ) )
            ok = number( value, 1, UINT32_MAX, &cfg->m_height );
        else if( !strcmp( key, "--depth" ) )
            ok = number( value, 1, UINT32_MAX, &cfg->m_depth );
        else if( !strcmp( key, "--frames" ) )
            ok = number( value, 1, UINT32_MAX, &cfg->m_frames );
        else if( !strcmp( key, "--seed" ) )
        {
            seed_given = true;
            ok         = number( value, 0, UINT32_MAX, &cfg->m_seed );
        }
        else if( !strcmp( key, "--workers" ) )
            ok = number( value, 1, INT_MAX, &workers );
        else if( !strcmp( key, "--warmup" ) )
            ok = number( value, 0, UINT32_MAX, &warmup );
        else if( !strcmp( key, "--repeat" ) )
            ok = number( value, 1, UINT32_MAX, &repeat );
        else
        {
            fprintf( stderr, "Unknown option %s\n", key );
            return false;
        }
        if( !ok )
        {
            fprintf( stderr, "Invalid argument %s %s\n", key, value );
            return false;
        }
    }
    if( *adapter != &bench_xrif && ( cfg->m_codec || cfg->m_difference || cfg->m_reorder || handles_given ) )
    {
        fprintf( stderr, "%s uses fixed settings and no XRIF handles\n", ( *adapter )->m_name );
        return false;
    }
    if( workers != 1 && *adapter != &bench_xrif && strcmp( ( *adapter )->m_name, "jxl" ) )
    {
        fprintf( stderr, "%s requires one worker\n", ( *adapter )->m_name );
        return false;
    }
#ifdef XRIF_PROFILE_HYBRID
    if( !cfg->m_codec )
        cfg->m_codec = "hybrid";
    if( !cfg->m_reorder )
        cfg->m_reorder = "bitpack";
#endif
    if( !cfg->m_codec )
        cfg->m_codec = ( *adapter )->m_codec;
    bool rice = *adapter == &bench_xrif && !strcmp( cfg->m_codec, "rice" );
    if( !cfg->m_difference )
        cfg->m_difference = rice ? "none" : ( *adapter )->m_difference;
    if( !cfg->m_reorder )
        cfg->m_reorder =
            rice ? "none"
                 : ( ( bench_mean_method( cfg->m_difference, NULL ) || !strncmp( cfg->m_difference, "fixed", 5 ) )
                         ? "bitpack"
                         : ( *adapter )->m_reorder );
    if( fits )
    {
        if( !cfg->m_file || cfg->m_pattern || seed_given || cfg->m_width || cfg->m_height || cfg->m_depth )
        {
            fprintf( stderr, "FITS requires --file and excludes --pattern, --seed, --width, --height and --depth\n" );
            return false;
        }
    }
    else
    {
        if( cfg->m_file || first_given )
        {
            fprintf( stderr, "--file and --first-frame require --input fits\n" );
            return false;
        }
        if( !cfg->m_pattern )
            cfg->m_pattern = "ramp-v1";
        if( !cfg->m_width )
            cfg->m_width = 17;
        if( !cfg->m_height )
            cfg->m_height = 13;
        if( !cfg->m_depth )
            cfg->m_depth = 1;
        if( !cfg->m_frames )
            cfg->m_frames = 3;
    }
    cfg->m_workers = (int)workers;
    cfg->m_warmup  = warmup;
    cfg->m_repeat  = repeat;
    return true;
}

/// Run the requested case or display the command-line interface.
int main( int argc, char **argv )
{
    if( argc == 2 && ( !strcmp( argv[1], "--list" ) || !strcmp( argv[1], "--help" ) ) )
    {
        if( !strcmp( argv[1], "--list" ) )
        {
            puts( BENCH_HAVE_CFITSIO ? "inputs=synthetic,fits" : "inputs=synthetic" );
            puts( "patterns=ramp-v1,noise-v1\ntypes=int16" );
            printf( "backends=" );
            for( size_t i = 0; bench_backends[i]; ++i )
                printf( "%s%s", i ? "," : "", bench_backends[i]->m_name );
            putchar( '\n' );
#ifdef XRIF_PROFILE_HYBRID
            puts( "codecs=hybrid\nreorder=bitpack\nworkers=1" );
#else
            bench_list_xrif();
#endif
#if BENCH_HAVE_RICE
            puts( "rice=adjacent,block_pixels=32,workers=1" );
#endif
#if BENCH_HAVE_BLOSC2
            puts( "blosc2=zstd,level=9,shuffle,block_size=auto,workers=1" );
#endif
#if BENCH_HAVE_JXL
            puts( "jxl=lossless,effort=1,gray16,independent_planes" );
#endif
        }
        else
            usage( stdout );
        return fflush( stdout ) == 0 && !ferror( stdout ) ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    bench_case           cfg;
    const bench_adapter *adapter;
    if( !parse( argc, argv, &cfg, &adapter ) )
    {
        usage( stderr );
        return EXIT_FAILURE;
    }
    return bench_run( &cfg, adapter, stdout ) ? EXIT_SUCCESS : EXIT_FAILURE;
}
