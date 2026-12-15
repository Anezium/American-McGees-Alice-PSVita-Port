// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <arm_neon.h>

// A single scale on the base UV can read the interleaved tessellator
// directly. Keep each product at float precision and preserve both
// signed zeros. Only complete groups are written here.
static __attribute__((noinline)) int R_VitaScaledDetails( int count, const vec2_t (*src)[2], const vec2_t scale,
                                 vec2_t *dst ) {
	if ( count < 8 || !(scale[0] >= 1.f && scale[0] <= 16.f &&
	                     scale[1] >= 1.f && scale[1] <= 16.f) ) return 0;
	float32x2_t mult = vld1_f32( scale );
	uint32x4_t extent = vdupq_n_u32(0);
	int i;
	for ( i = 0; i + 4 <= count; i += 4 ) {
		float32x4x4_t uv = vld4q_f32( src[i][0] );
		float32x4x2_t out;
		out.val[0] = vmulq_lane_f32( uv.val[0], mult, 0 );
		out.val[1] = vmulq_lane_f32( uv.val[1], mult, 1 );
		vst2q_f32( dst[i], out );
		for ( int k = 0; k < 2; ++k ) {
			uint32x4_t bits = vandq_u32( vreinterpretq_u32_f32(uv.val[k]), vdupq_n_u32(0x7fffffffu) );
			uint32x4_t span = vsubq_u32( bits, vdupq_n_u32(0x00800000u) );
			extent = vmaxq_u32( extent, vandq_u32(span, vtstq_u32(bits, bits)) );
		}
	}
	// Replay all coordinates with VFP if an input could flush or overflow.
	uint32x2_t pair = vmax_u32( vget_high_u32(extent), vget_low_u32(extent) );
	return vget_lane_u32(vpmax_u32(pair, pair), 0) <= 0x7c800000u - 0x00800000u ? i : 0;
}
