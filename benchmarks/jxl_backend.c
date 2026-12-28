/** \file jxl_backend.c
 * \brief Benchmark lossless JPEG XL on independent 16-bit grayscale images.
 */
#include "benchmark.h"
#include <inttypes.h>
#include <stdlib.h>
#include <jxl/decode.h>
#include <jxl/encode.h>
#if BENCH_OPENMP
    #include <omp.h>
#endif

/// Reuse output storage across iterations, retaining one complete file per plane.
typedef struct
{
    uint8_t *m_data;
    size_t   m_capacity;
    size_t   m_used;
} jxl_image;

/// Each OpenMP worker owns a serial encoder and decoder.
typedef struct
{
    JxlEncoder *m_encoder;
    JxlDecoder *m_decoder;
} jxl_worker;

typedef struct bench_jxl_state
{
    JxlBasicInfo     m_info;
    JxlColorEncoding m_color;
    size_t           m_count; ///< Number of independent width-by-height planes.
    size_t           m_plane_bytes;
    jxl_image       *m_images;
    jxl_worker      *m_workers;
} jxl_state;

static const JxlPixelFormat gray16 = { 1, JXL_TYPE_UINT16, JXL_NATIVE_ENDIAN, 0 };
enum
{
    jxl_effort = 1
};

/// Release all contexts and files, including partially initialized arrays.
static bool jxl_close( bench_session *s )
{
    jxl_state *state = s->m_jxl;
    if( state )
    {
        if( state->m_workers )
        {
            for( int i = 0; i < s->m_workers; ++i )
            {
                jxl_worker *w = &state->m_workers[i];
                if( w->m_encoder )
                    JxlEncoderDestroy( w->m_encoder );
                if( w->m_decoder )
                    JxlDecoderDestroy( w->m_decoder );
            }
        }
        if( state->m_images )
            for( size_t i = 0; i < state->m_count; ++i )
                free( state->m_images[i].m_data );
        free( state->m_workers );
        free( state->m_images );
        free( state );
    }
    free( s->m_pixels );
    return true;
}

/// Keep the native INT16 bit patterns, without scaling, sign conversion or temporal prediction.
static bool jxl_setup( const bench_case *cfg, bench_session *s )
{
    // The runner has already checked the product of all axes and the sample size.
    size_t planes = (size_t)cfg->m_depth * cfg->m_frames;
    size_t bytes  = s->m_bytes / planes;
    if( cfg->m_width > 262144 || cfg->m_height > 262144 || bytes / 2 > 268435456 || s->m_bytes > PTRDIFF_MAX ||
        planes > PTRDIFF_MAX / sizeof( jxl_image ) || (size_t)cfg->m_workers > planes )
    {
        fprintf( stderr, "JPEG XL requires level 5 image dimensions and at least one plane per worker\n" );
        return false;
    }
    if( !bench_set_workers( cfg->m_workers, &s->m_workers ) )
        return false;
    uint32_t version = JxlEncoderVersion();
    if( version != JxlDecoderVersion() )
    {
        fprintf( stderr, "JPEG XL encoder and decoder versions differ\n" );
        return false;
    }
    snprintf( s->m_versions,
              sizeof( s->m_versions ),
              "%" PRIu32 ".%" PRIu32 ".%" PRIu32,
              version / 1000000,
              version / 1000 % 1000,
              version % 1000 );
    s->m_version = s->m_versions;
    snprintf( s->m_level, sizeof( s->m_level ), "%d", jxl_effort );

    jxl_state *state = s->m_jxl = calloc( 1, sizeof( *state ) );
    if( !state )
        return false;
    state->m_plane_bytes = bytes;
    state->m_count       = planes;
    JxlEncoderInitBasicInfo( &state->m_info );
    state->m_info.xsize                 = cfg->m_width;
    state->m_info.ysize                 = cfg->m_height;
    state->m_info.num_color_channels    = 1;
    state->m_info.bits_per_sample       = 16;
    state->m_info.uses_original_profile = JXL_TRUE;
    JxlColorEncodingSetToSRGB( &state->m_color, JXL_TRUE );

    s->m_pixels      = malloc( s->m_bytes );
    state->m_workers = calloc( (size_t)s->m_workers, sizeof( jxl_worker ) );
    state->m_images  = calloc( planes, sizeof( jxl_image ) );
    if( !s->m_pixels || !state->m_workers || !state->m_images )
        return false;
    for( int i = 0; i < s->m_workers; ++i )
    {
        jxl_worker *w = &state->m_workers[i];
        w->m_encoder  = JxlEncoderCreate( NULL );
        w->m_decoder  = JxlDecoderCreate( NULL );
        if( !w->m_encoder || !w->m_decoder )
            return false;
    }
    for( size_t i = 0; i < planes; ++i )
    {
        jxl_image *image  = &state->m_images[i];
        image->m_capacity = bytes + 256;
        image->m_data     = malloc( image->m_capacity );
        if( !image->m_data )
            return false;
    }
    return true;
}

/// Encode one still image. Grow the buffer if the file exceeds the initial estimate.
static bool encode_plane( const jxl_state *state, JxlEncoder *enc, jxl_image *image, const char *pixels )
{
    JxlEncoderReset( enc );
    if( JxlEncoderSetBasicInfo( enc, &state->m_info ) != JXL_ENC_SUCCESS ||
        JxlEncoderSetColorEncoding( enc, &state->m_color ) != JXL_ENC_SUCCESS )
        return false;
    JxlEncoderFrameSettings *frame = JxlEncoderFrameSettingsCreate( enc, NULL );
    if( !frame || JxlEncoderSetFrameLossless( frame, JXL_TRUE ) != JXL_ENC_SUCCESS ||
        JxlEncoderFrameSettingsSetOption( frame, JXL_ENC_FRAME_SETTING_EFFORT, jxl_effort ) != JXL_ENC_SUCCESS ||
        JxlEncoderAddImageFrame( frame, &gray16, pixels, state->m_plane_bytes ) != JXL_ENC_SUCCESS )
        return false;
    JxlEncoderCloseInput( enc );
    image->m_used = 0;
    for( ;; )
    {
        uint8_t         *next      = image->m_data + image->m_used;
        size_t           available = image->m_capacity - image->m_used;
        JxlEncoderStatus rc        = JxlEncoderProcessOutput( enc, &next, &available );
        image->m_used              = image->m_capacity - available;
        if( rc == JXL_ENC_SUCCESS )
            return image->m_used > 0;
        if( rc != JXL_ENC_NEED_MORE_OUTPUT || image->m_capacity > PTRDIFF_MAX / 2 )
            return false;
        uint8_t *larger = realloc( image->m_data, 2 * image->m_capacity );
        if( !larger )
            return false;
        image->m_data = larger;
        image->m_capacity *= 2;
    }
}

/// Require one complete 16-bit grayscale image with exactly the expected geometry and byte count.
static bool decode_plane( const jxl_state *state, JxlDecoder *dec, const jxl_image *image, char *pixels )
{
    JxlDecoderReset( dec );
    if( JxlDecoderSubscribeEvents( dec, JXL_DEC_BASIC_INFO | JXL_DEC_FULL_IMAGE ) != JXL_DEC_SUCCESS ||
        JxlDecoderSetInput( dec, image->m_data, image->m_used ) != JXL_DEC_SUCCESS )
        return false;
    JxlDecoderCloseInput( dec );
    JxlBasicInfo info;
    size_t       size;
    if( JxlDecoderProcessInput( dec ) != JXL_DEC_BASIC_INFO ||
        JxlDecoderGetBasicInfo( dec, &info ) != JXL_DEC_SUCCESS || info.xsize != state->m_info.xsize ||
        info.ysize != state->m_info.ysize || info.bits_per_sample != 16 || info.exponent_bits_per_sample ||
        info.num_color_channels != 1 || info.num_extra_channels || info.have_animation ||
        JxlDecoderProcessInput( dec ) != JXL_DEC_NEED_IMAGE_OUT_BUFFER ||
        JxlDecoderImageOutBufferSize( dec, &gray16, &size ) != JXL_DEC_SUCCESS || size != state->m_plane_bytes ||
        JxlDecoderSetImageOutBuffer( dec, &gray16, pixels, size ) != JXL_DEC_SUCCESS )
        return false;
    return JxlDecoderProcessInput( dec ) == JXL_DEC_FULL_IMAGE && JxlDecoderProcessInput( dec ) == JXL_DEC_SUCCESS &&
           JxlDecoderReleaseInput( dec ) == 0;
}

/// Time a whole cube in one direction, with independent files and no nested codec workers.
static bool process_planes( bench_session *s, bool encode, uint64_t *elapsed )
{
    jxl_state *state  = s->m_jxl;
    int        failed = 0;
    uint64_t   start  = bench_now_ns();
#if BENCH_OPENMP
    #pragma omp parallel for if( s->m_workers > 1 ) num_threads( s->m_workers ) schedule( static )                     \
        reduction( | : failed )
#endif
    for( size_t i = 0; i < state->m_count; ++i )
    {
        int tid = 0;
#if BENCH_OPENMP
        tid = omp_get_thread_num();
#endif
        jxl_worker *w      = &state->m_workers[tid];
        jxl_image  *image  = &state->m_images[i];
        char       *pixels = s->m_pixels + i * state->m_plane_bytes;
        failed |= !( encode ? encode_plane( state, w->m_encoder, image, pixels )
                            : decode_plane( state, w->m_decoder, image, pixels ) );
    }
    uint64_t    end       = bench_now_ns();
    const char *operation = encode ? "JPEG XL encode" : "JPEG XL decode";
    if( failed )
    {
        fprintf( stderr, "%s failed\n", operation );
        return false;
    }
    return bench_elapsed( operation, start, end, elapsed );
}

/// Sum the file lengths including headers and invalidate every input byte before decoding.
static bool jxl_roundtrip( bench_session *s, bench_sample *sample )
{
    if( !process_planes( s, true, &sample->m_encode_ns ) )
        return false;
    size_t total = 0;
    for( size_t i = 0; i < s->m_jxl->m_count; ++i )
    {
        size_t size = s->m_jxl->m_images[i].m_used;
        if( size > SIZE_MAX - total )
            return false;
        total += size;
    }
    sample->m_payload_bytes = total;
    bench_invalidate_pixels( s );
    return process_planes( s, false, &sample->m_decode_ns );
}

const bench_adapter bench_jxl = { "jxl", "jxl_planes", "jxl", "none", "none", jxl_setup, jxl_roundtrip, jxl_close };
