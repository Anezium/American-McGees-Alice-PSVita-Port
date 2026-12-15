// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <arm_neon.h>

// The engine uses interleaved pairs of signed 32-bit accumulators.
// Accumulate the same integer products and shifts as snd_mix.c. In
// particular, do not round or saturate until the final DMA conversion.
static inline void VitaMixFour( int *dst, int32x4_t mono, int left, int right, int wide ) {
	int32x4x2_t pair = vld2q_s32( dst );
	if ( wide ) {
		pair.val[0] = vsraq_n_s32( pair.val[0], vmulq_n_s32( mono, left ), 8 );
		pair.val[1] = vsraq_n_s32( pair.val[1], vmulq_n_s32( mono, right ), 8 );
	} else {
		pair.val[0] = vmlaq_n_s32( pair.val[0], mono, left );
		pair.val[1] = vmlaq_n_s32( pair.val[1], mono, right );
	}
	vst2q_s32( dst, pair );
}

static inline int VitaMix8( int *dst, const signed char *samples, int count,
                            int left, int right ) {
	int i = 0;
	for ( ; i + 8 <= count; i += 8 ) {
		int16x8_t v = vmovl_s8( vld1_s8( samples+i ) );
		VitaMixFour( dst+2*i,   vmovl_s16( vget_low_s16(v) ), left, right, 0 );
		VitaMixFour( dst+2*i+8, vmovl_s16( vget_high_s16(v) ), left, right, 0 );
	}
	return i;
}

static inline int VitaMix16( int *dst, const short *samples, int count,
                             int left, int right ) {
	int i = 0;
	for ( ; i + 4 <= count; i += 4 )
		VitaMixFour( dst+2*i, vmovl_s16( vld1_s16(samples+i) ), left, right, 1 );
	return i;
}

static inline int VitaStore16( short *out, const int *pairs, int count ) {
	int i = 0;
	for ( ; i + 8 <= count; i += 8 ) {
		int16x4_t a = vqshrn_n_s32( vld1q_s32( pairs+i ), 8 );
		int16x4_t b = vqshrn_n_s32( vld1q_s32( pairs+i+4 ), 8 );
		vst1q_s16( out+i, vcombine_s16(a,b) );
	}
	return i;
}
