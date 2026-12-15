// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <arm_neon.h>

// The ambient part is identical in RB_Light_Sphere and its dynamic
// variant. Accumulate X, then Y, then Z in each lane. At most one of
// the two terms per axis is nonzero, including for mirrored normals.
static inline void R_VitaSphereAxis( bool first, float32x4_t n, float32x2x3_t axes,
                                     float32x4_t *r, float32x4_t *g, float32x4_t *blue ) {
	float32x4_t pos = vmaxq_f32( n, vdupq_n_f32(0.f) );
	float32x4_t neg = vmaxq_f32( vnegq_f32(n), vdupq_n_f32(0.f) );
	if ( first ) {
		*r = vmulq_lane_f32( pos, axes.val[0], 0 );
		*g = vmulq_lane_f32( pos, axes.val[1], 0 );
		*blue = vmulq_lane_f32( pos, axes.val[2], 0 );
	} else {
		*r = vmlaq_lane_f32( *r, pos, axes.val[0], 0 );
		*g = vmlaq_lane_f32( *g, pos, axes.val[1], 0 );
		*blue = vmlaq_lane_f32( *blue, pos, axes.val[2], 0 );
	}
	*r = vmlaq_lane_f32( *r, neg, axes.val[0], 1 );
	*g = vmlaq_lane_f32( *g, neg, axes.val[1], 1 );
	*blue = vmlaq_lane_f32( *blue, neg, axes.val[2], 1 );
	// Finish each axis before queuing the next one. Without the register
	// constraint GCC schedules the whole red channel first and spills.
	__asm__("" : "+w"(*r), "+w"(*g), "+w"(*blue));
}

// All six RGB triples are nonnegative. Clamp before adding 1.5 * 2^23
// so the low byte gets the scalar myftol ties-to-even result. The next
// byte is zero even for 255, allowing two shift-and-inserts to pack RGBA.
static inline uint32x4_t R_VitaSphereByte( float32x4_t v ) {
	float32x4_t capped = vminq_f32( v, vdupq_n_f32(255.f) );
	return vreinterpretq_u32_f32( vaddq_f32(capped, vdupq_n_f32(12582912.f)) );
}

static int R_VitaSpherePrefix( unsigned char *colors, const vec4_t *normals,
                                const vec3_t *ambient, int count ) {
	// Keep the original loop for tiny batches and unusual lighting.
	// We only accept finite, nonnegative coefficients up to 256.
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
		// Bit 30 also catches infinity and NaNs, regardless of sign.
		extent = vorrq_u32( extent, vreinterpretq_u32_f32(n.val[0]) );
		extent = vorrq_u32( extent, vreinterpretq_u32_f32(n.val[1]) );
		extent = vorrq_u32( extent, vreinterpretq_u32_f32(n.val[2]) );
		R_VitaSphereAxis( true, n.val[0], x, &r, &g, &b );
		R_VitaSphereAxis( false, n.val[1], y, &r, &g, &b );
		R_VitaSphereAxis( false, n.val[2], z, &r, &g, &b );
		uint32x4_t rg = vsliq_n_u32( R_VitaSphereByte(r), R_VitaSphereByte(g), 8 );
		uint32x4_t rgb = vsliq_n_u32( rg, R_VitaSphereByte(b), 16 );
		vst1q_u8( colors + 4*i, vreinterpretq_u8_u32(vorrq_u32(rgb, vdupq_n_u32(0xff000000u))) );
	}

	// Overwrite all provisional bytes in the original loop if |n| >= 2.
	// A flushed subnormal component or product contributes less than 2^-117.
	// With three nonnegative terms there is no cancellation. At the first
	// addition large enough to affect a byte, the tiny prefix rounds away
	// even at a half-integer. A tiny suffix cannot change that sum either.
	uint32x2_t bound = vorr_u32( vget_high_u32(extent), vget_low_u32(extent) );
	return ((vget_lane_u32(bound, 0) | vget_lane_u32(bound, 1)) & 0x40000000u) ? 0 : i;
}

static inline int R_VitaSphereAmbient( unsigned char *colors, const vec4_t *normals,
                                       const vec3_t *ambient, int count ) {
	int n = R_VitaSpherePrefix( colors, normals, ambient, count );
#ifdef ALICE_VITA_VERIFY_AMBIENT
	// Validate the quantized input to both lighting variants, before
	// dynamic lights or later stages can mask a one-byte discrepancy.
	static unsigned total, consumed;
	for ( int i = 0; i < n; ++i ) {
		for ( int j = 0; j < 3; ++j ) {
			const vec_t *v = normals[i];
			float a = q_fabs(v[0]) * ambient[IsNegative(v[0])][j];
			a += q_fabs(v[1]) * ambient[2+IsNegative(v[1])][j];
			a += q_fabs(v[2]) * ambient[4+IsNegative(v[2])][j];
			int expect = a > 255.f ? 255 : myftol(a);
			if ( expect != colors[4*i+j] || colors[4*i+3] != 255 )
				ri.Error( ERR_FATAL, "Ambient byte mismatch at %d/%d", i, j );
		}
	}
	total += count;
	consumed += n;
	if ( (total & 0x7ffff) < (unsigned)count )
		ri.Printf( PRINT_ALL, "AMBIENT PROOF: prefix=%u total=%u\n", consumed, total );
#endif
	return n;
}
