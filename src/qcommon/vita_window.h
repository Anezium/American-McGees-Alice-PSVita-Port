// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stdint.h>
#include <string.h>

// The game paints 50..200 ms ahead on each update. Only the prefix up to
// the next update's start survives. Snapshot the input samples, so a map
// change or a released sound cannot invalidate a delayed read. The mixer
// lock serializes replace, consume, clear and the immediate fallback.
// A dense effect can mix all 32 channels. Keep headroom for every source
// so the 17th voice cannot force a full repaint of the lookahead window.
enum { PCM_VOICES = 32, PCM_FRAMES = 8192, PCM_TILE = 512 };

typedef struct {
	const void *data;
	int first, length, width, loop;
	int left, right;
} PcmSource;

typedef struct {
	int left, right, count, width;
	union {
		int16_t wide[PCM_FRAMES];
		int8_t narrow[PCM_FRAMES];
	} samples;
} PcmVoice;

typedef struct {
	unsigned first, done, count, voices;
	PcmVoice voice[PCM_VOICES];
} PcmWindow;

static void PcmCapture( PcmVoice *dst, const PcmSource *src, unsigned count ) {
	unsigned n = src->length - src->first;
	if ( n > count ) n = count;
	unsigned width = src->width;
	const uint8_t *base = src->data;
	uint8_t *out = (uint8_t *)&dst->samples;
	dst->left = src->left;
	dst->right = src->right;
	dst->width = width;
	memcpy( out, base + src->first * width, n * width );
	if ( src->loop && n < count ) {
		unsigned m = count - n;
		if ( m > (unsigned)src->first ) m = src->first;
		memcpy( out + n * width, base, m * width );
		n += m;
		// One full, rotated cycle is available. Double the prefix for
		// short loops without a memcpy per repetition.
		while ( n < count ) {
			m = count - n < n ? count - n : n;
			memcpy( out + n * width, out, m * width );
			n += m;
		}
	}
	dst->count = n;
}

static void PcmFinish( PcmWindow *w, int16_t *ring, unsigned size, unsigned frames ) {
	int32_t sums[2 * PCM_TILE];
	unsigned left = w->count - w->done;
	if ( frames > left ) frames = left;
	while ( frames ) {
		unsigned pos = (w->first + w->done) & (size - 1);
		unsigned n = frames > PCM_TILE ? PCM_TILE : frames;
		if ( n > size - pos ) n = size - pos;
		memset( sums, 0, 2 * n * sizeof(*sums) );
		for ( unsigned j = 0; j < w->voices; ++j ) {
			const PcmVoice *v = &w->voice[j];
			if ( (unsigned)v->count <= w->done ) continue;
			unsigned m = v->count - w->done;
			if ( m > n ) m = n;
			unsigned i = 0;
#ifdef __ARM_NEON
			if ( v->width == 1 )
				i = VitaMix8( sums, v->samples.narrow + w->done, m, v->left, v->right );
			else
				i = VitaMix16( sums, v->samples.wide + w->done, m, v->left, v->right );
#endif
			for ( ; i < m; ++i ) {
				unsigned k = i + w->done;
				int x = v->width == 1 ? v->samples.narrow[k] : v->samples.wide[k];
				int shift = v->width == 1 ? 0 : 8;
				// Match the low-word product and arithmetic shift of the
				// vector path, including wrapping sums for loud channels.
				sums[2*i] += (uint32_t)((int32_t)((uint32_t)x * v->left) >> shift);
				sums[2*i+1] += (uint32_t)((int32_t)((uint32_t)x * v->right) >> shift);
			}
		}
		int16_t *out = ring + 2 * pos;
		unsigned k = 0;
#ifdef __ARM_NEON
		k = VitaStore16( out, sums, 2 * n );
#endif
		for ( ; k < 2 * n; ++k ) {
			int x = sums[k] >> 8;
			out[k] = x > 32767 ? 32767 : x < -32768 ? -32768 : x;
		}
		w->done += n;
		frames -= n;
	}
}

// All pending frames lie in the next circuit of the ring. A late game
// update can't starve the device: materialize any part it is about to read.
static void PcmConsume( PcmWindow *w, int16_t *ring, unsigned size, unsigned pos, unsigned n ) {
	if ( w->done == w->count ) return;
	unsigned gap = (w->first + w->done - pos) & (size - 1);
	if ( gap < n ) PcmFinish( w, ring, size, n - gap );
}

// The caller paints immediately if this returns zero. Always materialize
// the previous tail before switching implementations.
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
	if ( w->done < w->count ) {
		unsigned start = (w->first + w->done - pos) & (size - 1);
		unsigned end = start + w->count - w->done;
		if ( end > gap + count ) PcmFinish( w, ring, size, w->count );
		else if ( start < gap ) PcmFinish( w, ring, size, gap - start );
	}
	w->first = first & (size - 1);
	w->done = 0;
	w->count = count;
	w->voices = voices;
	for ( unsigned j = 0; j < voices; ++j ) PcmCapture( &w->voice[j], &sources[j], count );
	return 1;
immediate:
	PcmFinish( w, ring, size, w->count );
	return 0;
}
