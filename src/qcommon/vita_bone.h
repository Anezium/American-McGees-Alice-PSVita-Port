// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <arm_neon.h>
#include <stddef.h>
#include <stdint.h>

// V1 skeletons store four quaternion and three translation components,
// followed by an unused halfword. No adjacent record is touched.
static inline int Vita_DecodeBone( const skelBone_t *b, float *dest ) {
#ifdef __cplusplus
	static_assert(
#else
	_Static_assert(
#endif
		sizeof( skelBone_t ) == 16 && offsetof( skelBone_t, shortQuat ) == 0 &&
		offsetof( skelBone_t, shortOffset ) == 8 && sizeof(float) == 4,
		"Vita V1 bone layout" );

	// Old callers write translation first. Leave any overlapping conversion
	// to the original scalar code so even that read/write order survives.
	uintptr_t in = (uintptr_t)b, out = (uintptr_t)dest;
	if ( out >= in ? out - in < sizeof(*b) : in - out < 7 * sizeof(float) )
		return 0;

	// Each signed 16-bit value converts exactly to float. Use the same
	// rounded float multipliers as R_GetBone. Never store the eighth lane.
	int16x8_t packed = vreinterpretq_s16_u8( vld1q_u8( (const uint8_t *)b ) );
	float32x4_t q = vcvtq_f32_s32( vmovl_s16( vget_low_s16( packed ) ) );
	float32x4_t p = vcvtq_f32_s32( vmovl_s16( vget_high_s16( packed ) ) );
	q = vmulq_n_f32( q, TIKI_BONE_QUAT_MULTIPLIER_RECIPROCAL );
	p = vmulq_n_f32( p, TIKI_BONE_OFFSET_MULTIPLIER_RECIPROCAL );
	vst1q_f32( dest, q );
	vst1_f32( dest + 4, vget_low_f32( p ) );
	vst1q_lane_f32( dest + 6, p, 2 );
	return 1;
}
