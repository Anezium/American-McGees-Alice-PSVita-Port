// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <arm_neon.h>

// NEON flushes subnormals. In this range the smallest nonzero subtraction
// has magnitude >= 2^-59, so even half its square remains normal. Keep
// the scalar path for exceptional inputs, including tiny nonzero coordinates.
static inline int R_VitaFarInput( float v ) {
	uint32_t bits;
	__builtin_memcpy( &bits, &v, sizeof(bits) );
	bits &= 0x7fffffffu;
	return !bits || ( bits >= 0x2e000000u && bits <= 0x53800000u ); // 2^-35 to 2^40
}

static inline uint32x4_t R_VitaFarRange( uint32x4_t largest, float32x4_t v ) {
	uint32x4_t bits = vandq_u32( vreinterpretq_u32_f32(v), vdupq_n_u32(0x7fffffffu) );
	uint32x4_t shifted = vsubq_u32( bits, vdupq_n_u32(0x2e000000u) );
	// Unsigned underflow marks a value below 2^-35, except for exact zero.
	return vmaxq_u32( largest, vandq_u32(shifted, vtstq_u32(bits, bits)) );
}

static inline int R_VitaFarplane( int count, float inv, const vec3_t eye, const vec4_t *xyz,
                                 float *densities, int *fogged ) {
	if ( count < 8 || !R_VitaFarInput(inv) || !R_VitaFarInput(eye[0]) ||
	     !R_VitaFarInput(eye[1]) || !R_VitaFarInput(eye[2]) )
		return 0;

	uint32x4_t range = vdupq_n_u32(0), full = vdupq_n_u32(0);
	const float32x4_t one = vdupq_n_f32(1.f);
	int i;
	for ( i = 0; i + 4 <= count; i += 4 ) {
		float32x4x4_t pos = vld4q_f32( xyz[i] );
		range = R_VitaFarRange( range, pos.val[0] );
		range = R_VitaFarRange( range, pos.val[1] );
		range = R_VitaFarRange( range, pos.val[2] );
		float32x4_t x = vsubq_f32( pos.val[0], vdupq_n_f32(eye[0]) );
		float32x4_t y = vsubq_f32( pos.val[1], vdupq_n_f32(eye[1]) );
		float32x4_t z = vsubq_f32( pos.val[2], vdupq_n_f32(eye[2]) );
		float32x4_t d = vmulq_f32( x, x );
		d = vmlaq_f32( d, y, y );
		d = vmlaq_f32( d, z, z );

		// Copy the engine's Q_rsqrt steps. Cortex-A9 VMLA and VMLS round
		// their products separately, unlike fused multiply-add.
		uint32x4_t raw = vshrq_n_u32( vreinterpretq_u32_f32(d), 1 );
		float32x4_t r = vreinterpretq_f32_u32( vsubq_u32(vdupq_n_u32(0x5f3759dfu), raw) );
		float32x4_t half = vmulq_n_f32( d, .5f );
		r = vmulq_f32( r, vmlsq_f32(vdupq_n_f32(1.5f), vmulq_f32(half, r), r) );
		float32x4_t a = vmulq_n_f32( vmulq_f32(d, r), inv );
		// Inputs outside the finite range are replayed below. Compare the
		// encoding to 1.0 to keep all four lanes in NEON under strict FP.
		uint32x4_t outside = vcgeq_s32( vreinterpretq_s32_f32(a), vdupq_n_s32(0x3f800000) );
		full = vsubq_u32( full, outside );
		// Preserve SetHighestFloat's actual subtraction at large distances.
		float32x4_t excess = vbslq_f32( outside, vsubq_f32(a, one), vdupq_n_f32(0) );
		vst1q_f32( densities + i, vsubq_f32(a, excess) );
	}

	uint32x2_t extent = vmax_u32( vget_high_u32(range), vget_low_u32(range) );
	if ( vget_lane_u32(vpmax_u32(extent, extent), 0) > 0x53800000u - 0x2e000000u )
		return 0; // Recompute the entire prefix before anybody reads it.
	uint32x2_t sum = vadd_u32( vget_high_u32(full), vget_low_u32(full) );
	*fogged = (int)vget_lane_u32( vpadd_u32(sum, sum), 0 );
	return i;
}
