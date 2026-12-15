// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "tr_vita_compare.h"

// Rotated or scaled boxes need eight corners. Use two groups of
// four, retaining the scalar execution order in each lane. Frustum
// equality is behind a plane here, unlike the BSP node test.
static inline int R_VitaRotatedBox( const float *offset, const float bounds[2][3] ) {
	float32x4_t low[3], high[3];
	const float32x4_t x = { bounds[0][0], bounds[1][0], bounds[0][0], bounds[1][0] };
	const float32x4_t y = { bounds[0][1], bounds[0][1], bounds[1][1], bounds[1][1] };
	for ( int j = 0; j < 3; ++j ) {
		float32x4_t v = vdupq_n_f32( tr.or.origin[j] + offset[j] );
		v = vmlaq_n_f32( v, x, tr.or.axis[0][j] );
		v = vmlaq_n_f32( v, y, tr.or.axis[1][j] );
		low[j] = vmlaq_n_f32( v, vdupq_n_f32( bounds[0][2] ), tr.or.axis[2][j] );
		high[j] = vmlaq_n_f32( v, vdupq_n_f32( bounds[1][2] ), tr.or.axis[2][j] );
	}
	uint32x4_t allFront = vdupq_n_u32( ~0u );
	for ( int i = 0; i < tr.viewParms.extraFrustumPlanes + 4; ++i ) {
		const cplane_t *p = &tr.viewParms.frustum[i];
		float32x4_t l = vmulq_n_f32( low[0], p->normal[0] );
		float32x4_t h = vmulq_n_f32( high[0], p->normal[0] );
		l = vmlaq_n_f32( l, low[1], p->normal[1] );
		h = vmlaq_n_f32( h, high[1], p->normal[1] );
		l = vmlaq_n_f32( l, low[2], p->normal[2] );
		h = vmlaq_n_f32( h, high[2], p->normal[2] );
		int32x4_t dist = R_VitaFloatKey( vdupq_n_f32( p->dist ) );
		uint32x4_t frontL = R_VitaLessKeys( dist, R_VitaFloatKey( l ) );
		uint32x4_t frontH = R_VitaLessKeys( dist, R_VitaFloatKey( h ) );
		uint32x4_t any = vorrq_u32( frontL, frontH );
		uint32x2_t pair = vorr_u32( vget_high_u32( any ), vget_low_u32( any ) );
		if ( !vget_lane_u32( vpmax_u32( pair, pair ), 0 ) ) return CULL_OUT;
		allFront = vandq_u32( allFront, vandq_u32( frontL, frontH ) );
	}
	uint32x2_t pair = vand_u32( vget_low_u32( allFront ), vget_high_u32( allFront ) );
	return vget_lane_u32( vpmin_u32( pair, pair ), 0 ) ? CULL_IN : CULL_CLIP;
}
