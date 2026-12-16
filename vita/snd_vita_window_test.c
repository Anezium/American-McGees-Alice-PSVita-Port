// SPDX-License-Identifier: GPL-2.0-only
// Host unit test for src/qcommon/snd_vita_window.h:
// Verifies 1:1 bit-exact parity, 22050->48000 and 44100->48000 linear-interpolated
// resampling accuracy, seamless loop wrap (including 1-sample loops), non-loop
// end clamping, 8-bit and 16-bit voices, ring wrapping, and overflow flush.
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snd_vita_window.h"

enum { RING_FRAMES = 16384, BLOCK = 512 };
static int16_t ring_buf[RING_FRAMES * 2];
static int16_t ref_buf[RING_FRAMES * 2];
static VitaPcmWindow win;

static int16_t clamp16( int32_t x ) {
	x >>= 8;
	return x < -32768 ? -32768 : x > 32767 ? 32767 : (int16_t)x;
}

static void test_1to1_parity( void ) {
	int16_t pcm16[1024];
	int8_t  pcm8[1024];
	unsigned seed = 0x1234567u;
	for ( int i = 0; i < 1024; ++i ) {
		seed = seed * 1664525u + 1013904223u;
		pcm16[i] = (int16_t)( seed >> 16 );
		pcm8[i]  = (int8_t)( seed >> 8 );
	}
	VitaPcmSource srcs[2] = {
		{ pcm16, 17, 1024, 1024, 48000, 48000, 2, 1, 32000, 18000 },
		{ pcm8,  53,  300,  300,     0, 48000, 1, 0, 12000, 44000 }
	};
	memset( ring_buf, 0, sizeof( ring_buf ) );
	memset( ref_buf, 0, sizeof( ref_buf ) );
	memset( &win, 0, sizeof( win ) );

	unsigned first = RING_FRAMES - 123;
	unsigned count = 2048;
	assert( VitaPcmReplace( &win, ring_buf, RING_FRAMES, first - 256, first, count, srcs, 2 ) == 1 );
	VitaPcmFlush( &win, ring_buf, RING_FRAMES );

	for ( unsigned i = 0; i < count; ++i ) {
		int32_t l = 0, r = 0;
		for ( int v = 0; v < 2; ++v ) {
			unsigned k = (unsigned)srcs[v].first + i;
			if ( srcs[v].loop ) k %= (unsigned)srcs[v].length;
			else if ( k >= (unsigned)srcs[v].length ) continue;
			int val = srcs[v].width == 1 ? pcm8[k] : pcm16[k];
			if ( srcs[v].width == 1 ) {
				l += val * srcs[v].left;
				r += val * srcs[v].right;
			} else {
				l += (int32_t)( ( (int64_t)val * srcs[v].left ) >> 8 );
				r += (int32_t)( ( (int64_t)val * srcs[v].right ) >> 8 );
			}
		}
		unsigned dst = 2 * ( ( first + i ) & ( RING_FRAMES - 1 ) );
		ref_buf[dst]     = clamp16( l );
		ref_buf[dst + 1] = clamp16( r );
	}
	assert( memcmp( ring_buf, ref_buf, sizeof( ring_buf ) ) == 0 );
}

static void test_resample_sine_22050_to_48000( void ) {
	// Generate a 440 Hz pure sine wave at 22050 Hz (1.0 second = 22050 samples).
	const int natLen = 22050;
	const int outLen = (int)( ( (int64_t)natLen * 48000 + 22050 / 2 ) / 22050 );
	int16_t *nat = (int16_t *)malloc( (size_t)natLen * sizeof( int16_t ) );
	assert( nat != NULL );
	for ( int i = 0; i < natLen; ++i ) {
		double t = (double)i / 22050.0;
		nat[i] = (int16_t)llround( sin( 2.0 * 3.14159265358979323846 * 440.0 * t ) * 24000.0 );
	}

	memset( ring_buf, 0, sizeof( ring_buf ) );
	memset( &win, 0, sizeof( win ) );
	// Unity gain: left = right = 256 * 256 = 65536 -> (x * 65536 >> 8) >> 8 == x!
	VitaPcmSource src = { nat, 0, outLen, natLen, 22050, 48000, 2, 0, 65536, 65536 };

	// Render 4096 frames across 8 tiles (512 frames each) using VitaPcmConsume.
	assert( VitaPcmReplace( &win, ring_buf, RING_FRAMES, 0, 0, 4096, &src, 1 ) == 1 );
	for ( unsigned p = 0; p < 4096; p += BLOCK ) {
		VitaPcmConsume( &win, ring_buf, RING_FRAMES, p, BLOCK );
	}
	assert( win.length == 0 );

	double maxErr = 0.0;
	for ( int i = 0; i < 4096; ++i ) {
		double t = (double)i / 48000.0;
		double ideal = sin( 2.0 * 3.14159265358979323846 * 440.0 * t ) * 24000.0;
		int16_t gotL = ring_buf[2 * i];
		int16_t gotR = ring_buf[2 * i + 1];
		assert( gotL == gotR );
		double err = fabs( (double)gotL - ideal );
		if ( err > maxErr ) maxErr = err;
	}
	// Linear interpolation of 440 Hz @ 22050 Hz has theoretical error <= ~0.2% (~50 LSB)
	assert( maxErr < 80.0 );

	// Verify non-loop end clamping: start near the very end and ensure silence after outLen!
	memset( ring_buf, 0, sizeof( ring_buf ) );
	src.first = outLen - 200;
	assert( VitaPcmReplace( &win, ring_buf, RING_FRAMES, 0, 0, 600, &src, 1 ) == 1 );
	VitaPcmFlush( &win, ring_buf, RING_FRAMES );
	for ( int i = 205; i < 600; ++i ) {
		assert( ring_buf[2 * i] == 0 && ring_buf[2 * i + 1] == 0 );
	}

	free( nat );
}

static void test_resample_loop_and_44100( void ) {
	// Constant DC loop (1 sample and 7 samples) must reproduce constant DC without clicks/OOB.
	int16_t dc1[1] = { 12345 };
	int16_t dc7[7] = { -7777, -7777, -7777, -7777, -7777, -7777, -7777 };
	int8_t  dc8[5] = { 64, 64, 64, 64, 64 };
	VitaPcmSource srcs[3] = {
		{ dc1, 0, 2, 1, 22050, 48000, 2, 1, 65536, 0 },
		{ dc7, 1, 15, 7, 22050, 48000, 2, 1, 0, 65536 },
		{ dc8, 0, 5, 5, 44100, 48000, 1, 1, 256, 256 }
	};
	memset( ring_buf, 0, sizeof( ring_buf ) );
	memset( &win, 0, sizeof( win ) );
	assert( VitaPcmReplace( &win, ring_buf, RING_FRAMES, 0, 0, 2048, srcs, 3 ) == 1 );
	VitaPcmFlush( &win, ring_buf, RING_FRAMES );
	for ( int i = 0; i < 2048; ++i ) {
		assert( ring_buf[2 * i]     == 12345 + 64 );
		assert( ring_buf[2 * i + 1] == -7777 + 64 );
	}
}

int main( void ) {
	test_1to1_parity();
	test_resample_sine_22050_to_48000();
	test_resample_loop_and_44100();
	puts( "Vita native-rate PCM window OK: 1:1 parity, 22.05k/44.1k resampling, loops & end-clamp verified" );
	return 0;
}
