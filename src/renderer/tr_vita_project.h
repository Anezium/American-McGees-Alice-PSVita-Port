// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "tr_vita_compare.h"

// Unlike the diffuse path, ProjectDlightTexture casts the rounded
// channel to byte without clamping. The low byte of a biased float
// reproduces that wrap as well as VCVTR's nearest-even rounding.
static inline uint32x4_t R_VitaProjectedByte( float32x4_t mod, float channel ) {
	float32x4_t biased = vmlaq_n_f32( vdupq_n_f32(12582912.f), mod, channel );
	return vandq_u32( vreinterpretq_u32_f32(biased), vdupq_n_u32(255) );
}

static inline uint32x4_t R_VitaUVClip( float32x4_t uv ) {
	uint32x4_t lo = R_VitaLessZero( uv );
	uint32x4_t hi = R_VitaGreaterOne( uv );
	return vorrq_u32( vandq_u32(lo, vdupq_n_u32(1)), vandq_u32(hi, vdupq_n_u32(2)) );
}

// Isolate the two loops to keep their coefficients in registers with Vita GCC.
// Process only complete groups. Both vectors are padded to four floats
// in tess. Cortex-A9 VMLA rounds the product before the add.
static __attribute__((noinline)) int R_VitaProjectUV( const vec3_t origin, const vec3_t light, float radius,
                                                     float scale, float (*uv)[2], byte *bits, int first, int count ) {
	if ( count < 4 || !(radius >= 0.0001f && radius <= 1e8f) ||
	     !(fabsf(light[0]) <= 65536 && fabsf(light[1]) <= 65536 && fabsf(light[2]) <= 65536) )
		return 0;
	int i;
	for ( i = first; i + 4 <= count; i += 4 ) {
		float32x4x4_t n = vld4q_f32( tess.normal[i] );
		float32x4x4_t p = vld4q_f32( tess.xyz[i] );
		float32x4_t x = vsubq_f32( vdupq_n_f32(origin[0]), p.val[0] );
		float32x4_t y = vsubq_f32( vdupq_n_f32(origin[1]), p.val[1] );
		float32x4_t z = vsubq_f32( vdupq_n_f32(origin[2]), p.val[2] );
		// Prefer Y over X on a tie, and Z over either of the other axes.
		uint32x4_t xy = vcagtq_f32( n.val[0], n.val[1] );
		uint32x4_t xz = vcagtq_f32( n.val[0], n.val[2] );
		uint32x4_t yz = vcagtq_f32( n.val[1], n.val[2] );
		uint32x4_t useX = vandq_u32( xy, xz );
		uint32x4_t useXY = vorrq_u32( useX, vbicq_u32(yz, xy) );
		float32x4x2_t t;
		t.val[0] = vmlaq_n_f32( vdupq_n_f32(.5f), vbslq_f32(useX, y, x), scale );
		t.val[1] = vmlaq_n_f32( vdupq_n_f32(.5f), vbslq_f32(useXY, z, y), scale );
		vst2q_f32( uv[i], t );
		uint32x4_t mask = vorrq_u32( R_VitaUVClip(t.val[0]), vshlq_n_u32(R_VitaUVClip(t.val[1]), 2) );
		uint16x4_t half = vmovn_u32( mask );
		uint8x8_t clip = vmovn_u16( vcombine_u16(half, half) );
		uint32_t packed = vget_lane_u32( vreinterpret_u32_u8(clip), 0 );
		__builtin_memcpy( bits + i, &packed, sizeof(packed) );
	}
	return i;
}

// The index list needs clip bits, not colors. Keep UV and color work in
// separate loops so an empty result never shades the vector prefix.
static __attribute__((noinline)) void R_VitaProjectColors( const vec3_t origin, const vec3_t light, float radius,
                                                          float scale, byte (*rgba)[4], int count,
                                                          const byte *used ) {
	for ( int i = 0; i < count; i += 4 ) {
		if ( used && !used[i >> 2] ) continue;
		float32x4x4_t n = vld4q_f32( tess.normal[i] );
		float32x4x4_t p = vld4q_f32( tess.xyz[i] );
		float32x4_t x = vsubq_f32( vdupq_n_f32(origin[0]), p.val[0] );
		float32x4_t y = vsubq_f32( vdupq_n_f32(origin[1]), p.val[1] );
		float32x4_t z = vsubq_f32( vdupq_n_f32(origin[2]), p.val[2] );
		float32x4_t d = vmulq_f32( x, n.val[0] );
		d = vmlaq_f32( d, y, n.val[1] );
		d = vmlaq_f32( d, z, n.val[2] );
		d = vmaxq_f32( vdupq_n_f32(0.f), vsubq_f32(vdupq_n_f32(radius), vabsq_f32(d)) );
		float32x4_t mod = vmulq_n_f32( vmulq_n_f32(d, 1.f / .75f), scale );
		if ( tess.fogNum == GLFOG_FOGNUM ) {
			float32x4_t fog = vld1q_f32( tess.alphaFogDensities + i );
			mod = vmulq_f32( mod, vsubq_f32(vdupq_n_f32(1.f), fog) );
		}
		uint32x4_t color = vorrq_u32( R_VitaProjectedByte(mod, light[0]), vdupq_n_u32(0xff000000u) );
		color = vorrq_u32( color, vshlq_n_u32(R_VitaProjectedByte(mod, light[1]), 8) );
		color = vorrq_u32( color, vshlq_n_u32(R_VitaProjectedByte(mod, light[2]), 16) );
		vst1q_u8( rgba[i], vreinterpretq_u8_u32(color) );
	}
}
