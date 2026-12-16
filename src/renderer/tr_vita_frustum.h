// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "tr_vita_compare.h"

// Evaluate the four side planes together. A brush model can have a local
// transform and is still culled separately in R_CullLocalBox. The fifth
// (optional) plane keeps the engine's original path.
typedef struct {
	float32x4_t n[3];
	int32x4_t dist, guard;
	uint32x4_t negative[3], bits;
} worldFrustum_t;

static worldFrustum_t sidePlanes;

static void R_VitaWorldFrustumTo( worldFrustum_t *dst, const cplane_t *planes ) {
	for ( int i = 0; i < 3; ++i ) {
		dst->n[i] = (float32x4_t) {
			planes[0].normal[i], planes[1].normal[i],
			planes[2].normal[i], planes[3].normal[i]
		};
		dst->negative[i] = R_VitaLessZero( dst->n[i] );
	}
	float32x4_t dist = (float32x4_t) { planes[0].dist, planes[1].dist, planes[2].dist, planes[3].dist };
	dst->dist = R_VitaFloatKey( dist );
	dst->guard = R_VitaFloatKey( vsubq_f32( dist, vdupq_n_f32(2.f) ) );
	dst->bits = (uint32x4_t) { 1, 2, 4, 8 };
}

static void R_VitaWorldFrustum( const cplane_t *planes ) {
	R_VitaWorldFrustumTo( &sidePlanes, planes );
}

static inline float32x4_t R_VitaBoxDotsFrom( const worldFrustum_t *f, const float *lo, const float *hi ) {
	// Match the scalar x, y, z accumulation, including equality at the
	// clipping plane. ARMv7 Cortex-A9 VMLA has a rounded product.
	float32x4_t x = vbslq_f32( f->negative[0], vld1q_dup_f32(lo), vld1q_dup_f32(hi) );
	float32x4_t y = vbslq_f32( f->negative[1], vld1q_dup_f32(lo+1), vld1q_dup_f32(hi+1) );
	float32x4_t z = vbslq_f32( f->negative[2], vld1q_dup_f32(lo+2), vld1q_dup_f32(hi+2) );
	float32x4_t dots = vmulq_f32( f->n[0], x );
	dots = vmlaq_f32( dots, f->n[1], y );
	return vmlaq_f32( dots, f->n[2], z );
}

static inline unsigned R_VitaAnyPlane( uint32x4_t lanes ) {
	uint32x2_t pair = vorr_u32( vget_high_u32(lanes), vget_low_u32(lanes) );
	return vget_lane_u32( pair, 0 ) | vget_lane_u32( pair, 1 );
}

static inline int R_VitaClipNodeFrom( const worldFrustum_t *f, const float *mins, const float *maxs, int bits ) {
	uint32x4_t outside = R_VitaLessKeys( R_VitaFloatKey( R_VitaBoxDotsFrom(f, mins, maxs) ), f->dist );
	uint32x4_t behind = R_VitaLessKeys( R_VitaFloatKey( R_VitaBoxDotsFrom(f, maxs, mins) ), f->dist );
	// Return both sets in one register. Only the planes still intersecting
	// the parent node may reject this child.
	uint32x4_t mask = vandq_u32( behind, f->bits );
	mask = vorrq_u32( mask, vshlq_n_u32( vandq_u32( outside, f->bits ), 8 ) );
	unsigned sides = R_VitaAnyPlane( mask );
	int clipped = ((sides >> 8) & bits) ? -1 : (int)(bits & (sides | 16u));
#ifdef ALICE_VITA_VERIFY_WORLD
	int ref = bits;
	for ( int i = 0; i < 4; ++i ) {
		if ( !(ref & (1 << i)) ) continue;
		int value = BoxOnPlaneSide( (float *)mins, (float *)maxs, &tr.viewParms.frustum[i] );
		if ( value == 2 ) { ref = -1; break; }
		if ( value == 1 ) ref &= ~(1 << i);
	}
	if ( ref != clipped ) ri.Error( ERR_FATAL, "World node mismatch: %d != %d", clipped, ref );
#endif
	return clipped;
}

static inline int R_VitaClipNode( const float *mins, const float *maxs, int bits ) {
	return R_VitaClipNodeFrom( &sidePlanes, mins, maxs, bits );
}

static inline int R_VitaClipFaceFrom( const worldFrustum_t *f, const float bounds[2][3] ) {
	uint32x4_t outside = R_VitaLessKeys( R_VitaFloatKey( R_VitaBoxDotsFrom(f, bounds[0], bounds[1]) ), f->guard );
	int clipped = R_VitaAnyPlane( outside ) != 0;
#ifdef ALICE_VITA_VERIFY_WORLD
	int ref = 0;
	for ( int i = 0; i < 4; ++i ) {
		const cplane_t *p = &tr.viewParms.frustum[i];
		if ( R_BoxDot( bounds, p->normal, 1 ) < p->dist - 2.0f ) ref = 1;
	}
	if ( ref != clipped ) ri.Error( ERR_FATAL, "World face mismatch: %d != %d", clipped, ref );
#endif
	return clipped;
}

static inline int R_VitaClipFace( const float bounds[2][3] ) {
	return R_VitaClipFaceFrom( &sidePlanes, bounds );
}
