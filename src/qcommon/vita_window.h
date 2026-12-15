// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stdint.h>
#include <string.h>

// The game paints 50..200 ms ahead and repeatedly replaces the tail.
// Keep non-overlapping intervals in playback order. Only the audio thread
// normally materializes them. Registered sample buffers remain immutable
// until VitaFlushWindow at registration end or shutdown of the consumer.
// The mixer lock serializes replace, consume, flush and clear.
enum { PCM_VOICES = 32, PCM_FRAMES = 8192, PCM_TILE = 512, PCM_SPANS = 8 };

typedef struct {
	const void *data;
	int first, length, width, loop;
	int left, right;
} PcmSource;

typedef struct {
	unsigned first, done, count, voices;
	PcmSource source[PCM_VOICES];
} PcmSpan;

typedef struct {
	unsigned base, length;
	PcmSpan slots[PCM_SPANS];
} PcmWindow;

static PcmSpan *PcmAt( PcmWindow *w, unsigned i ) {
	return &w->slots[(w->base + i) % PCM_SPANS];
}

static void PcmAdvance( PcmWindow *w ) {
	w->base = (w->base + 1) % PCM_SPANS;
	--w->length;
}

static void PcmAccumulate( int32_t *sums, const PcmSource *v, const void *data, unsigned m ) {
	unsigned i = 0;
#ifdef __ARM_NEON
	if ( v->width == 1 )
		i = VitaMix8( sums, (const int8_t *)data, m, v->left, v->right );
	else
		i = VitaMix16( sums, (const int16_t *)data, m, v->left, v->right );
#endif
	for ( ; i < m; ++i ) {
		int x = v->width == 1 ? ((const int8_t *)data)[i] : ((const int16_t *)data)[i];
		int shift = v->width == 1 ? 0 : 8;
		sums[2*i] += (uint32_t)((int32_t)((uint32_t)x * v->left) >> shift);
		sums[2*i+1] += (uint32_t)((int32_t)((uint32_t)x * v->right) >> shift);
	}
}

static void PcmMixVoice( int32_t *sums, const PcmSource *v, unsigned skip, unsigned n ) {
	const uint8_t *base = v->data;
	unsigned width = v->width, length = v->length;
	unsigned offset = (unsigned)v->first + skip;
	if ( offset >= length ) {
		if ( !v->loop ) return;
		offset %= length;
	}
	unsigned m = length - offset;
	if ( m >= n || !v->loop ) {
		PcmAccumulate( sums, v, base + offset * width, m > n ? n : m );
	} else if ( n - m <= length ) {
		PcmAccumulate( sums, v, base + offset * width, m );
		PcmAccumulate( sums + 2 * m, v, base, n - m );
	} else {
		// Very short loops can cross the same boundary hundreds of times.
		// Expand just the current tile, doubling one full rotated cycle.
		int16_t tile[PCM_TILE];
		uint8_t *out = (uint8_t *)tile;
		memcpy( out, base + offset * width, m * width );
		memcpy( out + m * width, base, offset * width );
		for ( m = length; m < n; m += m )
			memcpy( out + m * width, out, (m > n - m ? n - m : m) * width );
		PcmAccumulate( sums, v, tile, n );
	}
}

static void PcmFinish( PcmSpan *s, int16_t *ring, unsigned size, unsigned frames ) {
	int32_t sums[2 * PCM_TILE];
	unsigned left = s->count - s->done;
	if ( frames > left ) frames = left;
	while ( frames ) {
		unsigned pos = (s->first + s->done) & (size - 1);
		unsigned n = frames > PCM_TILE ? PCM_TILE : frames;
		if ( n > size - pos ) n = size - pos;
		memset( sums, 0, 2 * n * sizeof(*sums) );
		for ( unsigned j = 0; j < s->voices; ++j )
			PcmMixVoice( sums, &s->source[j], s->done, n );
		int16_t *out = ring + 2 * pos;
		unsigned k = 0;
#ifdef __ARM_NEON
		k = VitaStore16( out, sums, 2 * n );
#endif
		for ( ; k < 2 * n; ++k ) {
			int x = sums[k] >> 8;
			out[k] = x > 32767 ? 32767 : x < -32768 ? -32768 : x;
		}
		s->done += n;
		frames -= n;
	}
}

static void PcmFlush( PcmWindow *w, int16_t *ring, unsigned size ) {
	while ( w->length ) {
		PcmFinish( PcmAt( w, 0 ), ring, size, size );
		PcmAdvance( w );
	}
}

static void PcmConsume( PcmWindow *w, int16_t *ring, unsigned size, unsigned pos, unsigned n ) {
	while ( w->length ) {
		PcmSpan *s = PcmAt( w, 0 );
		unsigned gap = (s->first + s->done - pos) & (size - 1);
		if ( gap >= n ) break;
		PcmFinish( s, ring, size, n - gap );
		if ( s->done != s->count ) break;
		PcmAdvance( w );
	}
}

static int PcmReplace( PcmWindow *w, int16_t *ring, unsigned size, unsigned pos,
                       unsigned first, unsigned count, const PcmSource *sources, unsigned voices ) {
	unsigned gap = (first - pos) & (size - 1);
	if ( !count || count > PCM_FRAMES || count > size - gap || voices > PCM_VOICES )
		goto immediate;
	for ( unsigned j = 0; j < voices; ++j ) {
		const PcmSource *s = &sources[j];
		if ( !s->data || s->first < 0 || s->first >= s->length ||
		     (s->width != 1 && s->width != 2) ) goto immediate;
	}
	// All queued segments lie in the next circuit of the ring. An update
	// with a shorter horizon must preserve the uncovered tail as well.
	while ( w->length ) {
		PcmSpan *s = PcmAt( w, w->length - 1 );
		unsigned start = (s->first + s->done - pos) & (size - 1);
		unsigned end = start + (s->count - s->done);
		if ( end > gap + count ) {
			PcmFlush( w, ring, size );
			break;
		}
		if ( start < gap ) {
			if ( end > gap ) s->count = s->done + gap - start;
			break;
		}
		--w->length;
	}
	if ( w->length == PCM_SPANS ) {
		PcmFinish( PcmAt( w, 0 ), ring, size, size );
		PcmAdvance( w );
	}
	PcmSpan *s = PcmAt( w, w->length++ );
	s->first = first & (size - 1);
	s->done = 0;
	s->count = count;
	s->voices = voices;
	if ( voices ) memcpy( s->source, sources, voices * sizeof(*sources) );
	return 1;
immediate:
	PcmFlush( w, ring, size );
	return 0;
}
