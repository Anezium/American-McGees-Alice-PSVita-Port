// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <arm_neon.h>

// On [0,1], trunc(float(a * 255)) == trunc(double(a) * 255).
// For every 1 <= k <= 255 the largest binary32 below k/255 is
// k*65793/2^24, exactly representable. Its product k-k/2^24 is
// strictly below the midpoint to k, so rounding cannot cross k.
// Flush-to-zero of subnormals also produces alpha zero.
static int R_VitaFogBlend( int count, const float *alpha, unsigned rgb, unsigned char *dst ) {
	if ( count < 8 ) return 0;
	uint32x4_t extent = vdupq_n_u32(0);
	const uint32x4_t base = vdupq_n_u32(rgb & 0x00ffffffu);
	int i;
	for ( i = 0; i + 4 <= count; i += 4 ) {
		float32x4_t a = vld1q_f32( alpha + i );
		extent = vmaxq_u32( extent, vreinterpretq_u32_f32(a) );
		uint32x4_t byteAlpha = vcvtq_u32_f32( vmulq_n_f32(a, 255.f) );
		uint32x4_t rgba = vorrq_u32( base, vshlq_n_u32(byteAlpha, 24) );
		vst1q_u8( dst + 4*i, vreinterpretq_u8_u32(rgba) );
	}
	// Replay with the original conversion for any negative, >1 or non-finite value.
	uint32x2_t pair = vmax_u32( vget_high_u32(extent), vget_low_u32(extent) );
	return vget_lane_u32(vpmax_u32(pair, pair), 0) <= 0x3f800000u ? i : 0;
}
