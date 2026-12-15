// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <arm_neon.h>

// The Vita GCC strict FP build lowers ordinary vector comparisons to
// four VFP comparisons, branches and status-register transfers. IEEE
// binary32 has contiguous integer encodings on either side of zero.
// Subtract the first encoding and use one unsigned range check. The
// subtraction wraps below the interval. Both zeros and all NaNs fail.
static inline uint32x4_t R_VitaLessZero( float32x4_t a ) {
	uint32x4_t bits = vreinterpretq_u32_f32( a );
	return vcltq_u32( vsubq_u32(bits, vdupq_n_u32(0x80000001u)), vdupq_n_u32(0x7f800000u) );
}

static inline uint32x4_t R_VitaGreaterZero( float32x4_t a ) {
	uint32x4_t bits = vreinterpretq_u32_f32( a );
	return vcltq_u32( vsubq_u32(bits, vdupq_n_u32(1)), vdupq_n_u32(0x7f800000u) );
}

static inline uint32x4_t R_VitaGreaterOne( float32x4_t a ) {
	uint32x4_t bits = vreinterpretq_u32_f32( a );
	return vcltq_u32( vsubq_u32(bits, vdupq_n_u32(0x3f800001u)), vdupq_n_u32(0x40000000u) );
}

// Map each encoding to its signed magnitude in integer space. Both
// zeros become zero. A NaN becomes a key beyond the matching infinity.
// A fixed comparison operand may be mapped once and reused.
static inline int32x4_t R_VitaFloatKey( float32x4_t a ) {
	uint32x4_t bits = vreinterpretq_u32_f32( a );
	uint32x4_t neg = vsubq_u32( vdupq_n_u32(0x80000000u), bits );
	uint32x4_t sign = vcltq_s32( vreinterpretq_s32_f32(a), vdupq_n_s32(0) );
	return vreinterpretq_s32_u32( vbslq_u32(sign, neg, bits) );
}

static inline uint32x4_t R_VitaLessKeys( int32x4_t a, int32x4_t b ) {
	int32x4_t largest = vmaxq_s32( vabsq_s32(a), vabsq_s32(b) );
	return vandq_u32( vcltq_s32(a, b), vcleq_s32(largest, vdupq_n_s32(0x7f800000)) );
}

static inline uint32x4_t R_VitaLessF32( float32x4_t a, float32x4_t b ) {
	return R_VitaLessKeys( R_VitaFloatKey(a), R_VitaFloatKey(b) );
}
