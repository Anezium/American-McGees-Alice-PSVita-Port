// SPDX-License-Identifier: GPL-2.0-only
// Native-rate-capable windowed PCM mixer for PS Vita Core 2 audio thread.
// Mirrors vita_window.h's span queue protocol while supporting linear-interpolated
// resampling from native WAV rates (e.g. 22050/44100 Hz) to 48000 Hz on the fly,
// cutting resident SFX RAM by ~2.18x with zero 1:1 regression.
#pragma once

#include <stdint.h>
#include <string.h>

enum {
	VITA_PCM_VOICES = 32,
	VITA_PCM_FRAMES = 8192,
	VITA_PCM_TILE   = 512,
	VITA_PCM_SPANS  = 8
};

typedef struct {
	const void *data;
	int         first;
	int         length;
	int         nativeLength;
	uint32_t    nativeRate;
	uint32_t    outRate;
	int         width;
	int         loop;
	int         left, right;
} VitaPcmSource;

typedef struct {
	unsigned      first, done, count, voices;
	VitaPcmSource source[VITA_PCM_VOICES];
} VitaPcmSpan;

typedef struct {
	unsigned    base, length;
	VitaPcmSpan slots[VITA_PCM_SPANS];
} VitaPcmWindow;

static inline VitaPcmSpan *VitaPcmAt( VitaPcmWindow *w, unsigned i ) {
	return &w->slots[( w->base + i ) % VITA_PCM_SPANS];
}

static inline void VitaPcmAdvance( VitaPcmWindow *w ) {
	w->base = ( w->base + 1 ) % VITA_PCM_SPANS;
	--w->length;
}

static inline void VitaPcmAccumulate1to1( int32_t *sums, const VitaPcmSource *v,
                                         const void *data, unsigned m ) {
	unsigned i = 0;
#ifdef __ARM_NEON
	if ( v->width == 1 )
		i = VitaMix8( sums, (const signed char *)data, (int)m, v->left, v->right );
	else
		i = VitaMix16( sums, (const short *)data, (int)m, v->left, v->right );
#endif
	for ( ; i < m; ++i ) {
		int x = v->width == 1 ? ((const int8_t *)data)[i] : ((const int16_t *)data)[i];
		if ( v->width == 1 ) {
			sums[2 * i]     += (int32_t)( (uint32_t)x * (uint32_t)v->left );
			sums[2 * i + 1] += (int32_t)( (uint32_t)x * (uint32_t)v->right );
		} else {
			sums[2 * i]     += (int32_t)( ( (int64_t)x * v->left ) >> 8 );
			sums[2 * i + 1] += (int32_t)( ( (int64_t)x * v->right ) >> 8 );
		}
	}
}

static inline void VitaPcmMixResampled( int32_t *sums, const VitaPcmSource *v,
                                        unsigned offset, unsigned n ) {
	unsigned count = n;
	if ( !v->loop ) {
		unsigned remain = (unsigned)v->length - offset;
		if ( count > remain ) count = remain;
	}
	uint32_t natLen = (uint32_t)v->nativeLength;
	uint64_t phase  = ( ( (uint64_t)offset * (uint64_t)v->nativeRate ) << 16 ) / (uint64_t)v->outRate;
	uint32_t step   = (uint32_t)( ( ( (uint64_t)v->nativeRate << 16 ) + ( v->outRate >> 1 ) ) / (uint64_t)v->outRate );

	if ( v->width == 2 ) {
		const int16_t *src = (const int16_t *)v->data;
		for ( unsigned i = 0; i < count; ++i ) {
			uint32_t idx  = (uint32_t)( phase >> 16 );
			uint32_t frac = (uint32_t)( phase & 0xFFFFu );
			uint32_t idx1;
			if ( v->loop ) {
				if ( idx >= natLen ) idx %= natLen;
				idx1 = ( idx + 1u == natLen ) ? 0u : idx + 1u;
			} else {
				if ( idx >= natLen ) break;
				idx1 = ( idx + 1u < natLen ) ? idx + 1u : idx;
			}
			int s0 = src[idx];
			int s1 = src[idx1];
			int x  = s0 + ( ( ( s1 - s0 ) * (int)frac ) >> 16 );
			sums[2 * i]     += (int32_t)( ( (int64_t)x * v->left ) >> 8 );
			sums[2 * i + 1] += (int32_t)( ( (int64_t)x * v->right ) >> 8 );
			phase += step;
		}
	} else {
		const int8_t *src = (const int8_t *)v->data;
		for ( unsigned i = 0; i < count; ++i ) {
			uint32_t idx  = (uint32_t)( phase >> 16 );
			uint32_t frac = (uint32_t)( phase & 0xFFFFu );
			uint32_t idx1;
			if ( v->loop ) {
				if ( idx >= natLen ) idx %= natLen;
				idx1 = ( idx + 1u == natLen ) ? 0u : idx + 1u;
			} else {
				if ( idx >= natLen ) break;
				idx1 = ( idx + 1u < natLen ) ? idx + 1u : idx;
			}
			int s0 = src[idx];
			int s1 = src[idx1];
			int x  = s0 + ( ( ( s1 - s0 ) * (int)frac ) >> 16 );
			sums[2 * i]     += (int32_t)( (uint32_t)x * (uint32_t)v->left );
			sums[2 * i + 1] += (int32_t)( (uint32_t)x * (uint32_t)v->right );
			phase += step;
		}
	}
}

static inline void VitaPcmMixVoice( int32_t *sums, const VitaPcmSource *v,
                                    unsigned skip, unsigned n ) {
	unsigned length = (unsigned)v->length;
	unsigned offset = (unsigned)v->first + skip;
	if ( offset >= length ) {
		if ( !v->loop ) return;
		offset %= length;
	}
	if ( v->nativeRate && v->nativeRate != v->outRate ) {
		VitaPcmMixResampled( sums, v, offset, n );
		return;
	}
	const uint8_t *base = (const uint8_t *)v->data;
	unsigned width = (unsigned)v->width;
	unsigned m = length - offset;
	if ( m >= n || !v->loop ) {
		VitaPcmAccumulate1to1( sums, v, base + offset * width, m > n ? n : m );
	} else if ( n - m <= length ) {
		VitaPcmAccumulate1to1( sums, v, base + offset * width, m );
		VitaPcmAccumulate1to1( sums + 2 * m, v, base, n - m );
	} else {
		int16_t tile[VITA_PCM_TILE];
		uint8_t *out = (uint8_t *)tile;
		memcpy( out, base + offset * width, m * width );
		memcpy( out + m * width, base, offset * width );
		for ( m = length; m < n; m += m )
			memcpy( out + m * width, out, ( m > n - m ? n - m : m ) * width );
		VitaPcmAccumulate1to1( sums, v, tile, n );
	}
}

static inline void VitaPcmFinish( VitaPcmSpan *s, int16_t *ring, unsigned size, unsigned frames ) {
	int32_t sums[2 * VITA_PCM_TILE];
	unsigned left = s->count - s->done;
	if ( frames > left ) frames = left;
	while ( frames ) {
		unsigned pos = ( s->first + s->done ) & ( size - 1 );
		unsigned n = frames > VITA_PCM_TILE ? VITA_PCM_TILE : frames;
		if ( n > size - pos ) n = size - pos;
		memset( sums, 0, 2 * n * sizeof( *sums ) );
		for ( unsigned j = 0; j < s->voices; ++j )
			VitaPcmMixVoice( sums, &s->source[j], s->done, n );
		int16_t *out = ring + 2 * pos;
		unsigned k = 0;
#ifdef __ARM_NEON
		k = (unsigned)VitaStore16( out, sums, (int)( 2 * n ) );
#endif
		for ( ; k < 2 * n; ++k ) {
			int x = sums[k] >> 8;
			out[k] = x > 32767 ? 32767 : x < -32768 ? -32768 : (int16_t)x;
		}
		s->done += n;
		frames -= n;
	}
}

static inline void VitaPcmFlush( VitaPcmWindow *w, int16_t *ring, unsigned size ) {
	while ( w->length ) {
		VitaPcmFinish( VitaPcmAt( w, 0 ), ring, size, size );
		VitaPcmAdvance( w );
	}
}

static inline void VitaPcmConsume( VitaPcmWindow *w, int16_t *ring, unsigned size,
                                   unsigned pos, unsigned n ) {
	while ( w->length ) {
		VitaPcmSpan *s = VitaPcmAt( w, 0 );
		unsigned gap = ( s->first + s->done - pos ) & ( size - 1 );
		if ( gap >= n ) break;
		VitaPcmFinish( s, ring, size, n - gap );
		if ( s->done != s->count ) break;
		VitaPcmAdvance( w );
	}
}

static inline int VitaPcmReplace( VitaPcmWindow *w, int16_t *ring, unsigned size, unsigned pos,
                                  unsigned first, unsigned count,
                                  const VitaPcmSource *sources, unsigned voices ) {
	unsigned gap = ( first - pos ) & ( size - 1 );
	if ( !count || count > VITA_PCM_FRAMES || count > size - gap || voices > VITA_PCM_VOICES )
		goto immediate;
	for ( unsigned j = 0; j < voices; ++j ) {
		const VitaPcmSource *s = &sources[j];
		if ( !s->data || s->first < 0 || s->first >= s->length ||
		     s->nativeLength <= 0 || !s->outRate ||
		     ( s->width != 1 && s->width != 2 ) )
			goto immediate;
		if ( ( !s->nativeRate || s->nativeRate == s->outRate ) && s->nativeLength != s->length )
			goto immediate;
	}
	while ( w->length ) {
		VitaPcmSpan *s = VitaPcmAt( w, w->length - 1 );
		unsigned start = ( s->first + s->done - pos ) & ( size - 1 );
		unsigned end = start + ( s->count - s->done );
		if ( end > gap + count ) {
			VitaPcmFlush( w, ring, size );
			break;
		}
		if ( start < gap ) {
			if ( end > gap ) s->count = s->done + gap - start;
			break;
		}
		--w->length;
	}
	if ( w->length == VITA_PCM_SPANS ) {
		VitaPcmFinish( VitaPcmAt( w, 0 ), ring, size, size );
		VitaPcmAdvance( w );
	}
	VitaPcmSpan *s = VitaPcmAt( w, w->length++ );
	s->first = first & ( size - 1 );
	s->done = 0;
	s->count = count;
	s->voices = voices;
	if ( voices ) memcpy( s->source, sources, voices * sizeof( *sources ) );
	return 1;
immediate:
	VitaPcmFlush( w, ring, size );
	return 0;
}
