// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <arm_neon.h>

// The PS Vita uses a Cortex-A9. NEON flushes subnormals, so restrict the
// inputs to zero or [2^-19,2^18] in magnitude. Nonzero position differences
// are then >= 2^-43, their length is < 2^20, and a normalized component
// is either zero or >= 2^-64 in magnitude. The products in N.V are >=
// 2^-83 when nonzero, so even after cancellation N.V is a multiple of
// 2^-106. The final nonzero products with 2*N are at least 2^-124.
// This also keeps the factor .5 exact throughout the final UV conversion.
static inline int R_VitaEnvInput( float v ) {
	uint32_t u;
	__builtin_memcpy( &u, &v, sizeof(u) );
	u &= 0x7fffffffu;
	return !u || ( u >= 0x36000000u && u <= 0x48800000u );
}

static inline void R_VitaEnvRange( float32x4_t v, uint32x4_t *lo, uint32x4_t *hi ) {
	// Strip the sign, retaining the exponent and all mantissa bits. Both
	// signs of zero wrap to UINT32_MAX for the lower-bound check.
	uint32x4_t a = vshlq_n_u32( vreinterpretq_u32_f32(v), 1 );
	*hi = vmaxq_u32( *hi, a );
	*lo = vminq_u32( *lo, vsubq_u32( a, vdupq_n_u32(1) ) );
}

// Only called on the two disjoint stage buffers. If the range check fails,
// the scalar loop overwrites the entire prefix before the stage can use it.
static inline int R_VitaEnvCoords( int count, const vec3_t eye, const vec4_t *xyz,
                                   const vec4_t *normal, float *st ) {
	if ( count < 8 || !R_VitaEnvInput(eye[0]) || !R_VitaEnvInput(eye[1]) ||
	     !R_VitaEnvInput(eye[2]) )
		return 0;

	uint32x4_t lo = vdupq_n_u32(~0u), hi = vdupq_n_u32(0);
	const float32x4_t half = vdupq_n_f32(0.5f);
	int i;
	for ( i = 0; i + 4 <= count; i += 4 ) {
		float32x4x4_t p = vld4q_f32( xyz[i] );
		R_VitaEnvRange( p.val[0], &lo, &hi );
		R_VitaEnvRange( p.val[1], &lo, &hi );
		R_VitaEnvRange( p.val[2], &lo, &hi );
		float32x4_t x = vsubq_f32( vdupq_n_f32(eye[0]), p.val[0] );
		float32x4_t y = vsubq_f32( vdupq_n_f32(eye[1]), p.val[1] );
		float32x4_t z = vsubq_f32( vdupq_n_f32(eye[2]), p.val[2] );
		float32x4_t l = vmulq_f32( x, x );
		l = vmlaq_f32( l, y, y );
		l = vmlaq_f32( l, z, z );

		// Q_rsqrt, including its zero-distance result. On A9 VMLA/VMLS
		// round products separately. Keep the two multiplications by r
		// in the original order, without computing r*r first.
		uint32x4_t bits = vshrq_n_u32( vreinterpretq_u32_f32(l), 1 );
		float32x4_t r = vreinterpretq_f32_u32( vsubq_u32(vdupq_n_u32(0x5f3759dfu), bits) );
		float32x4_t t = vmulq_f32( vmulq_f32(half, l), r );
		r = vmulq_f32( r, vmlsq_f32(vdupq_n_f32(1.5f), t, r) );
		x = vmulq_f32( x, r );
		y = vmulq_f32( y, r );
		z = vmulq_f32( z, r );

		float32x4x4_t n = vld4q_f32( normal[i] );
		R_VitaEnvRange( n.val[0], &lo, &hi );
		R_VitaEnvRange( n.val[1], &lo, &hi );
		R_VitaEnvRange( n.val[2], &lo, &hi );
		float32x4_t d = vmulq_f32( n.val[0], x );
		d = vmlaq_f32( d, n.val[1], y );
		d = vmlaq_f32( d, n.val[2], z );
		float32x4_t ny = vaddq_f32( n.val[1], n.val[1] );
		float32x4_t nz = vaddq_f32( n.val[2], n.val[2] );
		float32x4_t sy = vsubq_f32( vmulq_f32(ny, d), y );
		float32x4_t sz = vsubq_f32( vmulq_f32(nz, d), z );
		float32x4x2_t uv;
		uv.val[0] = vmlaq_f32( half, sy, half );
		uv.val[1] = vmlsq_f32( half, sz, half );
		vst2q_f32( st + 2*i, uv );
	}

	uint32x2_t low = vmin_u32( vget_high_u32(lo), vget_low_u32(lo) );
	uint32x2_t high = vmax_u32( vget_high_u32(hi), vget_low_u32(hi) );
	if ( vget_lane_u32(vpmin_u32(low, low), 0) < 0x6c000000u - 1 ||
	     vget_lane_u32(vpmax_u32(high, high), 0) > 0x91000000u )
		return 0;
	return i;
}
