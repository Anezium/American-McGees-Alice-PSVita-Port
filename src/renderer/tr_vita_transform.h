// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <arm_neon.h>

// Both the engine and GXM adapter use row-by-column products in this order.
// Load all of b first. The orthographic UI transform overwrites that matrix.
static inline void R_VitaMatrix4( const float *a, const float *b, float *out ) {
	const float32x4_t b0 = vld1q_f32( b ), b1 = vld1q_f32( b + 4 );
	const float32x4_t b2 = vld1q_f32( b + 8 ), b3 = vld1q_f32( b + 12 );
	for ( int i = 0; i < 16; i += 4 ) {
		float32x4_t m = vld1q_f32( a + i );
		float32x4_t v = vmulq_lane_f32( b0, vget_low_f32( m ), 0 );
		v = vmlaq_lane_f32( v, b1, vget_low_f32( m ), 1 );
		v = vmlaq_lane_f32( v, b2, vget_high_f32( m ), 0 );
		v = vmlaq_lane_f32( v, b3, vget_high_f32( m ), 1 );
		vst1q_f32( out + i, v );
	}
}
