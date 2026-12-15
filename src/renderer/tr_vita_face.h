// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <arm_neon.h>
#include <stdint.h>

// Planar BSP points store XYZ, two UV pairs and four color bytes. Split
// the eight words exactly, without converting packed colors to floats.
static inline void R_VitaFaceVertices( unsigned n, const float *src, const float *normal,
                                       float (*xyz)[4], float (*normals)[4],
                                       float (*uv)[2][2], unsigned char (*color)[4],
                                       int *lights, int mask ) {
	uint32x4_t axis = vdupq_n_u32( 0 );
	if ( normal ) {
		float32x4_t v = vcombine_f32( vld1_f32( normal ), vdup_n_f32( 0 ) );
		axis = vreinterpretq_u32_f32( vsetq_lane_f32( normal[2], v, 2 ) );
	}
	const uint32x4_t xyzMask = { ~0u, ~0u, ~0u, 0 };
	for ( unsigned i = 0; i < n; ++i, src += 8 ) {
		uint32x4_t p = vreinterpretq_u32_u8( vld1q_u8( (const uint8_t *)src ) );
		uint32x4_t t = vreinterpretq_u32_u8( vld1q_u8( (const uint8_t *)(src + 4) ) );
		vst1q_f32( xyz[i], vreinterpretq_f32_u32( vandq_u32( p, xyzMask ) ) );
		vst1q_u8( (uint8_t *)uv[i], vreinterpretq_u8_u32( vextq_u32( p, t, 3 ) ) );
		vst1q_lane_u32( (uint32_t *)color[i], t, 3 );
		if ( lights ) lights[i] = mask;
		if ( normal ) vst1q_f32( normals[i], vreinterpretq_f32_u32( axis ) );
	}
}

static inline void R_VitaFaceIndices( uint32_t *dst, const uint32_t *src, int count,
                                      unsigned offset ) {
	uint32x4_t base = vdupq_n_u32( offset );
	while ( count >= 4 ) {
		vst1q_u32( dst, vaddq_u32( vld1q_u32( src ), base ) );
		src += 4;
		dst += 4;
		count -= 4;
	}
	while ( count-- > 0 ) *dst++ = *src++ + offset;
}
