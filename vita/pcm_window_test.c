// SPDX-License-Identifier: GPL-2.0-only
#include "../src/qcommon/vita_window.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

enum { SIZE = 16384, BLOCK = 512 };
static int16_t device[SIZE*2], expected[SIZE*2];
static PcmWindow queued;
static int borrowed;
static int16_t samples[PCM_VOICES + 1][9000];
static PcmSource inputs[PCM_VOICES + 1];
static unsigned seed = 0x7531201, captured, fallback, played;

static unsigned random_u( unsigned n ) {
	seed = seed * 1664525u + 1013904223u;
	return (seed >> 8) % n;
}

static int16_t clamp( int32_t x ) {
	x >>= 8;
	return x < -32768 ? -32768 : x > 32767 ? 32767 : (int16_t)x;
}

// Eager reference: build each final stereo pair directly from the live
// channels. Independent of tile boundaries, loop unfolding and the queue.
static void reference( unsigned first, unsigned count, unsigned voices ) {
	for ( unsigned i = 0; i < count; ++i ) {
		uint32_t l = 0, r = 0;
		for ( unsigned j = 0; j < voices; ++j ) {
			const PcmSource *s = &inputs[j];
			unsigned k = s->first + i;
			if ( s->loop ) k %= s->length;
			else if ( k >= (unsigned)s->length ) continue;
			int val = s->width == 1 ? ((const int8_t *)s->data)[k] : ((const int16_t *)s->data)[k];
			int shift = s->width == 1 ? 0 : 8;
			l += (uint32_t)((int32_t)((int64_t)val * s->left) >> shift);
			r += (uint32_t)((int32_t)((int64_t)val * s->right) >> shift);
		}
		unsigned dst = 2 * ((first+i) & (SIZE-1));
		expected[dst] = clamp((int32_t)l);
		expected[dst+1] = clamp((int32_t)r);
	}
}

static void update( unsigned pos, unsigned first, unsigned count, unsigned voices ) {
	for ( unsigned j = 0; j < voices; ++j ) {
		int length = random_u(6) ? 1 + (int)random_u(9000) : 1;
		unsigned x = random_u(length);
		inputs[j] = (PcmSource){samples[j], (int)x, length, 1 + (int)random_u(2),
		                          (int)random_u(2), (int)random_u(65281), (int)random_u(65281)};
		if ( !borrowed )
			for ( int i = 0; i < length; ++i ) samples[j][i] = (int16_t)random_u(65536);
	}
	reference(first, count, voices);
	int ok = PcmReplace(&queued, device, SIZE, pos, first, count, inputs, voices);
	int wanted = count && count <= PCM_FRAMES && voices <= PCM_VOICES &&
	             ((first-pos) & (SIZE-1)) + count <= SIZE;
	assert(ok == wanted);
	if ( ok ) ++captured;
	else {
		++fallback;
		// In the engine the immediate renderer writes the requested span.
		for ( unsigned i = 0; i < count; ++i ) {
			unsigned dst = 2 * ((first+i) & (SIZE-1));
			device[dst] = expected[dst];
			device[dst+1] = expected[dst+1];
		}
	}
	if ( !borrowed ) {
		// Invalidate every source as in S_EndRegistration.
		PcmFlush(&queued, device, SIZE);
		memset(samples, 0x7d, sizeof samples);
	}
	memset(inputs, 0x5d, sizeof inputs);
}

static void consume( unsigned *cursor ) {
	unsigned pos = *cursor;
	PcmConsume(&queued, device, SIZE, pos, BLOCK);
	assert(!memcmp(device + 2*pos, expected + 2*pos, 2 * BLOCK * sizeof(int16_t)));
	memset(device + 2*pos, 0, 2 * BLOCK * sizeof(int16_t));
	memset(expected + 2*pos, 0, 2 * BLOCK * sizeof(int16_t));
	*cursor = (pos + BLOCK) % SIZE;
	played += BLOCK;
}

static void circuit(void) {
	unsigned cursor = 0;
	for ( unsigned i = 0; i < 3000; ++i ) {
		unsigned first = cursor + (i % 7 ? 2400 : random_u(SIZE));
		unsigned count = i % 5 ? 7200 : random_u(9001);
		unsigned voices = i % 17 ? random_u(10) : PCM_VOICES + 1;
		if ( i % 29 == 0 ) voices = PCM_VOICES;
		if ( i % 31 == 0 ) voices = 17;
		update(cursor, first, count, voices);
		unsigned steps = i % 31 ? random_u(6) : 40;
		for ( unsigned j = 0; j < steps; ++j ) consume(&cursor);
		if ( i % 79 == 0 ) {
			queued.length = 0;
			memset(expected, 0, sizeof expected);
			memset(device, 0, sizeof device);
		}
	}
	for ( unsigned j = 0; j < SIZE / BLOCK; ++j ) consume(&cursor);
	assert(captured > 2200 && fallback > 120 && played > 4000000);
}

// Frequent cursor wrapping, frequent channel changes and real pre-step.
// When one or two device buffers elapse between updates, the submitting
// thread must not write even the prefix of the stereo ring.
static void schedule(void) {
	static int16_t prev[SIZE * 2];
	unsigned cursor = 0;
	for ( unsigned i = 0; i < 1000; ++i ) {
		memcpy(prev, device, sizeof prev);
		update(cursor, cursor + 2400, 7200, (i & 1) ? 32 : 4);
		assert(!memcmp(prev, device, sizeof prev));
		consume(&cursor);
		if ( i % 3 ) consume(&cursor);
	}
	for ( unsigned i = 0; i < SIZE / BLOCK; ++i ) consume(&cursor);
}

// Fill beyond the bounded descriptor queue. No older prefix may be lost.
static void overflow(void) {
	unsigned cursor = 0;
	for ( unsigned i = 0; i < PCM_SPANS + 7; ++i )
		update(0, 3 + i * 87, 6900, 17);
	assert(queued.length == PCM_SPANS);
	for ( unsigned i = 0; i < SIZE / BLOCK; ++i ) consume(&cursor);
}

int main(void) {
	circuit();
	borrowed = 1;
	for ( unsigned j = 0; j < PCM_VOICES + 1; ++j )
		for ( int i = 0; i < 9000; ++i ) samples[j][i] = (int16_t)random_u(65536);
	circuit();
	schedule();
	overflow();
	printf("PCM window matched %u stereo pairs, %u snapshots, %u fallbacks\n",
	       played, captured, fallback);
}
