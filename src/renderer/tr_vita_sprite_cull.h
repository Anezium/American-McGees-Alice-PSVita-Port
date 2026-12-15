// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <arm_neon.h>
#include <stddef.h>

typedef struct {
	float32x4_t nx, ny, nz, dist;
} vitaSpritePlanes_t;

// Side planes may come from a portal or the sky. Use the current view,
// never a frustum retained from an earlier BSP walk. With each operand
// either zero or in [2^-32, 2^32] in magnitude, all rounded products are
// multiples of 2^-87. Neither cancellation nor a subtract can produce a
// subnormal that would be flushed by NEON.
static inline uint32x4_t R_VitaSpriteRange( float32x4_t input ) {
	uint32x4_t bits = vandq_u32( vreinterpretq_u32_f32(input), vdupq_n_u32(0x7fffffff) );
	uint32x4_t span = vsubq_u32( bits, vdupq_n_u32(0x2f800000) );
	return vandq_u32( vtstq_u32(bits, bits), vcgtq_u32(span, vdupq_n_u32(0x20000000)) );
}

static inline unsigned R_VitaSpriteMax( uint32x4_t lanes ) {
	uint32x2_t pair = vmax_u32( vget_high_u32(lanes), vget_low_u32(lanes) );
	return vget_lane_u32( vpmax_u32(pair, pair), 0 );
}

static inline int R_VitaSpritePlanes( vitaSpritePlanes_t *s, const cplane_t *p ) {
	s->nx = (float32x4_t) {p[0].normal[0], p[1].normal[0], p[2].normal[0], p[3].normal[0]};
	s->ny = (float32x4_t) {p[0].normal[1], p[1].normal[1], p[2].normal[1], p[3].normal[1]};
	s->nz = (float32x4_t) {p[0].normal[2], p[1].normal[2], p[2].normal[2], p[3].normal[2]};
	s->dist = (float32x4_t) {p[0].dist, p[1].dist, p[2].dist, p[3].dist};
	uint32x4_t xy = vorrq_u32( R_VitaSpriteRange(s->nx), R_VitaSpriteRange(s->ny) );
	uint32x4_t zd = vorrq_u32( R_VitaSpriteRange(s->nz), R_VitaSpriteRange(s->dist) );
	return !R_VitaSpriteMax( vorrq_u32(xy, zd) );
}

static inline int R_VitaSpriteRejected( const vitaSpritePlanes_t *s, refSprite_t *spr, float radius ) {
	_Static_assert( offsetof(refSprite_t, scale) == offsetof(refSprite_t, origin) + 12,
	                "The fourth word of the sprite load must be its scale" );
	float32x4_t o = vreinterpretq_f32_u8( vld1q_u8((const uint8_t *)spr + offsetof(refSprite_t, origin)) );
	float32x4_t d = vmulq_lane_f32( s->nx, vget_low_f32(o), 0 );
	d = vmlaq_lane_f32( d, s->ny, vget_low_f32(o), 1 );
	d = vmlaq_lane_f32( d, s->nz, vget_high_f32(o), 0 );
	d = vsubq_f32( d, s->dist );

	// For nonnegative radius, a failing distance must be negative.
	// As unsigned words, negative finite floats sort above every positive
	// float and increase with magnitude. The strict test retains equality
	// and both zeros. A failed range check forces the original path.
	unsigned largest = R_VitaSpriteMax( vorrq_u32(vreinterpretq_u32_f32(d), R_VitaSpriteRange(o)) );
	unsigned r;
	__builtin_memcpy( &r, &radius, sizeof(r) );
	if ( largest == 0xffffffffu || r > 0x7f800000u )
		return R_CullPointAndRadius( spr->origin, radius ) == CULL_OUT;
	if ( largest > (r | 0x80000000u) ) return 1;
	for ( int i = 4; i < tr.viewParms.extraFrustumPlanes + 4; ++i ) {
		const cplane_t *p = &tr.viewParms.frustum[i];
		float dist = DotProduct( spr->origin, p->normal ) - p->dist;
		if ( dist < -radius ) return 1;
	}
	return 0;
}
