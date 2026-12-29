/** \file optimized_ricecomp.c
 * \brief Encode and decode 16-bit Rice streams with a word-sized bit buffer.
 */
#include "optimized_ricecomp.h"
#include <limits.h>
#include <stdint.h>
#include <string.h>

_Static_assert( CHAR_BIT == 8 && UINT_MAX == UINT32_MAX && ULLONG_MAX == UINT64_MAX,
                "Expected 8-bit bytes, 32-bit int and 64-bit long long" );

/// Output cursor and pending bits for one Rice stream.
typedef struct
{
    uint64_t       m_bits; ///< Pending output occupies the low m_used bits.
    unsigned       m_used;
    unsigned char *m_next;
} writer;

/// Append 1 to 32 bits, keeping fewer than 32 bits pending between calls.
static inline void put( writer *w, unsigned value, unsigned width )
{
    w->m_bits = ( w->m_bits << width ) | value;
    w->m_used += width;
    if( w->m_used >= 32 )
    {
        w->m_used -= 32;
        uint32_t word = (uint32_t)( w->m_bits >> w->m_used );
        w->m_next[0]  = word >> 24;
        w->m_next[1]  = word >> 16;
        w->m_next[2]  = word >> 8;
        w->m_next[3]  = word;
        w->m_next += 4;
    }
}

/// Fold a wrapped 16-bit difference without a signed left shift.
static inline uint16_t fold( uint16_t delta )
{
    return (uint16_t)( ( delta << 1 ) ^ -( delta >> 15 ) );
}

/// Read a native sample, including from unaligned caller storage.
static inline uint16_t sample( const unsigned char *pixels, int i )
{
    uint16_t value;
    memcpy( &value, pixels + 2 * i, sizeof( value ) );
    return value;
}

/// Store a reconstructed native sample without requiring aligned storage.
static inline void store( unsigned char *pixels, int i, uint16_t value )
{
    memcpy( pixels + 2 * i, &value, sizeof( value ) );
}

/// Return the number of bits in a nonnegative split estimate.
static inline unsigned bit_length( unsigned t )
{
#if defined( __GNUC__ ) || defined( __clang__ )
    return t ? 32 - __builtin_clz( t ) : 0;
#else
    unsigned length = 0;
    for( ; t; t >>= 1 )
        ++length;
    return length;
#endif
}

int xrif_rice16_encode( const void *input, int count, unsigned char *stream, int capacity )
{
    const unsigned char *pixels = input;
    // Allow two predictor bytes, two bytes per sample and four selector bits per 32 samples.
    if( !pixels || !stream || count <= 0 || capacity < 2 + 2LL * count + ( count + 63LL ) / 64 )
        return -1;
    writer w = { 0, 0, stream };
    put( &w, sample( pixels, 0 ), 16 );
    for( int pos = 0; pos < count; pos += 32 )
    {
        int      n = count - pos < 32 ? count - pos : 32;
        uint16_t codes[32];
        unsigned sum = 0;
        if( pos && n == 32 )
        {
            // Adjacent loads let the compiler vectorize differences and reduction together.
            for( int i = 0; i < 32; ++i )
            {
                codes[i] = fold( sample( pixels, pos + i ) - sample( pixels, pos + i - 1 ) );
                sum += codes[i];
            }
        }
        else
        {
            for( int i = 0; i < n; ++i )
            {
                codes[i] = fold( pos + i ? sample( pixels, pos + i ) - sample( pixels, pos + i - 1 ) : 0 );
                sum += codes[i];
            }
        }
        if( !sum )
        {
            put( &w, 0, 4 );
            continue;
        }
        unsigned bias     = (unsigned)n / 2 + 1;
        unsigned adjusted = sum > bias ? sum - bias : 0;
        unsigned t        = n == 32 ? adjusted >> 6 : adjusted / ( 2 * n );
        unsigned k        = bit_length( t );
        if( k >= 14 )
        {
            put( &w, 15, 4 );
            for( int i = 0; i < n; ++i )
                put( &w, codes[i], 16 );
        }
        else
        {
            put( &w, k + 1, 4 );
            unsigned stop = 1u << k;
            for( int i = 0; i < n; ++i )
            {
                unsigned value = codes[i];
                unsigned width = ( value >> k ) + 1 + k;
                // At most 14 bits are stop and remainder. These groups are entirely zeros.
                while( width > 32 )
                {
                    put( &w, 0, 16 );
                    width -= 16;
                }
                put( &w, stop | ( value & ( stop - 1 ) ), width );
            }
        }
    }
    while( w.m_used >= 8 )
    {
        w.m_used -= 8;
        *w.m_next++ = w.m_bits >> w.m_used;
    }
    if( w.m_used )
        *w.m_next++ = w.m_bits << ( 8 - w.m_used );
    return (int)( w.m_next - stream );
}

/// Bounded input cursor and buffered bits for one Rice stream.
typedef struct
{
    uint64_t             m_bits; ///< Unconsumed bits occupy the high end. All unused low bits are zero.
    unsigned             m_left;
    const unsigned char *m_next, *m_end;
} reader;

/// Refill with a big-endian word, reading only available bytes at the tail.
static inline void refill( reader *r )
{
    if( r->m_left >= 32 )
        return;
    if( r->m_end - r->m_next >= 4 )
    {
        const unsigned char *p    = r->m_next;
        uint32_t             word = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
        r->m_next += 4;
        r->m_bits |= (uint64_t)word << ( 32 - r->m_left );
        r->m_left += 32;
    }
    else
    {
        while( r->m_next < r->m_end )
        {
            r->m_bits |= (uint64_t)*r->m_next++ << ( 56 - r->m_left );
            r->m_left += 8;
        }
    }
}

/// Consume 1 to 32 bits after the caller has verified availability.
static inline unsigned take( reader *r, unsigned width )
{
    unsigned value = r->m_bits >> ( 64 - width );
    r->m_left -= width;
    r->m_bits <<= width;
    return value;
}

/// Count up to 63 leading zeros. The sentinel lies beyond every valid bit.
static inline unsigned zeros( const reader *r )
{
#if defined( __GNUC__ ) || defined( __clang__ )
    return __builtin_clzll( r->m_bits | 1ull );
#else
    unsigned count = 0;
    for( uint64_t value = r->m_bits | 1; !( value >> 63 ); value <<= 1 )
        ++count;
    return count;
#endif
}

/// Handle codes spanning more than a word, including a split inside the unary prefix.
static int long_code( reader *r, unsigned k, unsigned *value )
{
    unsigned skipped = 0;
    unsigned q       = zeros( r );
    while( q >= 32 && r->m_left >= 32 )
    {
        take( r, 32 );
        skipped += 32;
        if( skipped > ( 65535u >> k ) )
            return 1;
        refill( r );
        q = zeros( r );
    }
    // This also catches a truncated unary prefix with fewer than 32 remaining zero bits.
    if( q >= r->m_left )
        return 1;
    take( r, q + 1 );
    refill( r );
    if( r->m_left < k || skipped + q > ( 65535u >> k ) )
        return 1;
    *value = ( ( skipped + q ) << k ) | ( k ? take( r, k ) : 0u );
    return 0;
}

/// Add the unfolded difference. Only the low 16 bits of the running sum are emitted.
static inline unsigned advance( unsigned last, unsigned code )
{
    return last + ( ( code >> 1 ) ^ -( code & 1u ) );
}

int xrif_rice16_decode( const unsigned char *stream, int bytes, void *output, int count )
{
    unsigned char *pixels = output;
    if( !stream || !pixels || count <= 0 || count > INT_MAX / 2 || bytes < 3 )
        return 1;
    reader   r    = { 0, 0, stream + 2, stream + bytes };
    unsigned last = ( stream[0] << 8 ) | stream[1];
    for( int pos = 0; pos < count; )
    {
        int n = count - pos < 32 ? count - pos : 32;
        refill( &r );
        if( r.m_left < 4 )
            return 1;
        unsigned tag = take( &r, 4 );
        if( !tag )
        {
            for( int i = 0; i < n; ++i )
                store( pixels, pos++, last );
        }
        else if( tag == 15 )
        {
            for( int i = 0; i < n; ++i )
            {
                refill( &r );
                if( r.m_left < 16 )
                    return 1;
                last = advance( last, take( &r, 16 ) );
                store( pixels, pos++, last );
            }
        }
        else
        {
            unsigned k = tag - 1, mask = ( 1u << k ) - 1;
            for( int i = 0; i < n; ++i )
            {
                refill( &r );
                unsigned q     = zeros( &r );
                unsigned width = q + tag;
                unsigned value;
                if( width > 32 )
                {
                    if( long_code( &r, k, &value ) )
                        return 1;
                }
                else
                {
                    if( width > r.m_left )
                        return 1;
                    value = ( q << k ) | ( take( &r, width ) & mask );
                    if( value > UINT16_MAX )
                        return 1;
                }
                last = advance( last, value );
                store( pixels, pos++, last );
            }
        }
    }
    // The first difference is zero. A complete stream ends with at most seven zero pad bits.
    return sample( pixels, 0 ) != ( ( stream[0] << 8 ) | stream[1] ) || r.m_next != r.m_end || r.m_left >= 8 ||
           r.m_bits != 0;
}
