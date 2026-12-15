// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <arm_neon.h>

// The ambient part is identical in RB_Light_Sphere and its dynamic
// variant. Accumulate X, then Y, then Z in each lane. At most one of
// the two terms per axis is nonzero, including for mirrored normals.
static inline void R_VitaSphereAxis( float32x4_t n, float32x2x3_t axes,
                                     float32x4_t *r, float32x4_t *g, float32x4_t *blue ) {
	float32x4_t pos = vmaxq_f32( n, vdupq_n_f32(0.f) );
	float32x4_t neg = vmaxq_f32( vnegq_f32(n), vdupq_n_f32(0.f) );
	*r = vmlaq_lane_f32( *r, pos, axes.val[0], 0 );
	*g = vmlaq_lane_f32( *g, pos, axes.val[1], 0 );
	*blue = vmlaq_lane_f32( *blue, pos, axes.val[2], 0 );
	*r = vmlaq_lane_f32( *r, neg, axes.val[0], 1 );
	*g = vmlaq_lane_f32( *g, neg, axes.val[1], 1 );
	*blue = vmlaq_lane_f32( *blue, neg, axes.val[2], 1 );
}

static inline uint32x4_t R_VitaSphereByte( float32x4_t v ) {
	// Here 0 <= v <= 3072, so the scalar SetHighestFloat subtracts the
	// representable excess exactly. The bias reproduces myftol ties to even.
	float32x4_t capped = vminq_f32( v, vdupq_n_f32(255.f) );
	uint32x4_t biased = vreinterpretq_u32_f32( vaddq_f32(capped, vdupq_n_f32(12582912.f)) );
	return vandq_u32( biased, vdupq_n_u32(255) );
}

static inline uint32x4_t R_VitaSphereExtent( uint32x4_t largest, float32x4_t n ) {
	uint32x4_t bits = vandq_u32( vreinterpretq_u32_f32(n), vdupq_n_u32(0x7fffffffu) );
	uint32x4_t span = vsubq_u32( bits, vdupq_n_u32(0x21800000u) );
	return vmaxq_u32( largest, vandq_u32(span, vtstq_u32(bits, bits)) );
}

static int R_VitaSphereAmbient( unsigned char *colors, const vec4_t *normals,
                                const vec3_t *ambient, int count ) {
	// Use the original loop for tiny or unusual inputs. With both factors
	// either zero or at least 2^-60, no product can become subnormal.
	if ( count < 12 ) return 0;
	for ( int i = 0; i < 6; ++i ) {
		for ( int j = 0; j < 3; ++j ) {
			uint32_t bits;
			__builtin_memcpy( &bits, &ambient[i][j], sizeof(bits) );
			if ( bits && ( bits < 0x21800000u || bits > 0x43800000u ) ) return 0;
		}
	}
	// Each row pair is (+axis RGB, -axis RGB). Retain the six values
	// as three pairs of coefficients for lane multiply-add.
	float32x2x3_t x = vld3_f32( ambient[0] );
	float32x2x3_t y = vld3_f32( ambient[2] );
	float32x2x3_t z = vld3_f32( ambient[4] );
	uint32x4_t extent = vdupq_n_u32(0);
	int i;
	for ( i = 0; i + 4 <= count; i += 4 ) {
		float32x4x4_t n = vld4q_f32( normals[i] );
		float32x4_t r = vdupq_n_f32(0.f), g = r, b = r;
		extent = R_VitaSphereExtent( extent, n.val[0] );
		extent = R_VitaSphereExtent( extent, n.val[1] );
		extent = R_VitaSphereExtent( extent, n.val[2] );
		R_VitaSphereAxis( n.val[0], x, &r, &g, &b );
		R_VitaSphereAxis( n.val[1], y, &r, &g, &b );
		R_VitaSphereAxis( n.val[2], z, &r, &g, &b );
		uint32x4_t rg = vorrq_u32( R_VitaSphereByte(r), vshlq_n_u32(R_VitaSphereByte(g), 8) );
		uint32x4_t ba = vorrq_u32( vshlq_n_u32(R_VitaSphereByte(b), 16), vdupq_n_u32(0xff000000u) );
		vst1q_u8( colors + 4*i, vreinterpretq_u8_u32(vorrq_u32(rg, ba)) );
	}

	// Nonzero magnitudes must lie in [2^-60, 4]. Otherwise the caller
	// replaces every provisional color with the original scalar result.
	uint32x2_t bound = vmax_u32( vget_high_u32(extent), vget_low_u32(extent) );
	return vget_lane_u32(vpmax_u32(bound, bound), 0) <= 0x40800000u - 0x21800000u ? i : 0;
}
