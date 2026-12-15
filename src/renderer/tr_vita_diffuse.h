// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <arm_neon.h>

// Four padded normals. Cortex-A9 VMLA rounds the product before the add.
static inline float32x4_t R_VitaIncoming( float32x4x4_t n, const float *dir ) {
	float32x4_t x = vmulq_n_f32( n.val[0], dir[0] );
	x = vmlaq_n_f32( x, n.val[1], dir[1] );
	return vmlaq_n_f32( x, n.val[2], dir[2] );
}

// The engine's byte conversion rounds to nearest with ties to even.
// In the interval [2^23,2^24) adjacent floats differ by exactly one.
// The bias has a zero low byte, so adding it also extracts that byte.
static inline uint32x4_t R_VitaChannel( float32x4_t v ) {
	v = vminq_f32( v, vdupq_n_f32(255.f) );
	return vandq_u32( vreinterpretq_u32_f32( vaddq_f32(v, vdupq_n_f32(12582912.f)) ), vdupq_n_u32(255) );
}

static inline uint32x4_t R_VitaRGBA( float32x4_t r, float32x4_t g, float32x4_t b ) {
	uint32x4_t rg = vorrq_u32( R_VitaChannel(r), vshlq_n_u32(R_VitaChannel(g), 8) );
	uint32x4_t ba = vorrq_u32( vshlq_n_u32(R_VitaChannel(b), 16), vdupq_n_u32(0xff000000u) );
	return vorrq_u32( rg, ba );
}

static inline float32x4_t R_VitaLit( float ambient, float32x4_t incoming, float color ) {
	return vmlaq_n_f32( vdupq_n_f32(ambient), incoming, color );
}

static inline float32x4_t R_VitaAddChannel( float32x4_t sum, float ambient,
                                          float32x4_t incoming, uint32x4_t active, float color ) {
	float32x4_t contribution = vminq_f32( R_VitaLit(ambient, incoming, color), vdupq_n_f32(255.f) );
	return vaddq_f32( sum, vbslq_f32(active, contribution, vdupq_n_f32(0.f)) );
}

static int R_VitaDiffuse( const trRefEntity_t *ent, unsigned char *colors, int num ) {
	const float *a = ent->ambientLight;
	const float *d = ent->directedLight;
	int i = 0;
	if ( !ent->numLights ) {
		for ( ; i + 4 <= num; i += 4 ) {
			float32x4_t f = R_VitaIncoming( vld4q_f32(tess.normal[i]), ent->lightDir );
			uint32x4_t lit = R_VitaRGBA( R_VitaLit(a[0], f, d[0]), R_VitaLit(a[1], f, d[1]), R_VitaLit(a[2], f, d[2]) );
			uint32x4_t mask = vcgtq_f32( f, vdupq_n_f32(0.f) );
			uint32x4_t result = vbslq_u32( mask, lit, vdupq_n_u32(ent->ambientLightInt) );
			vst1q_u8( colors + i*4, vreinterpretq_u8_u32(result) );
		}
	} else {
		for ( ; i + 4 <= num; i += 4 ) {
			float32x4x4_t n = vld4q_f32( tess.normal[i] );
			float32x4_t r = vdupq_n_f32(0.f), g = r, b = r;
			for ( int k = 0; k < ent->numLights; ++k ) {
				float32x4_t f = R_VitaIncoming( n, ent->lightDirs[k] );
				uint32x4_t active = vcgtq_f32( f, vdupq_n_f32(0.f) );
				const float *light = ent->lightColors[k];
				r = R_VitaAddChannel( r, a[0], f, active, light[0] );
				g = R_VitaAddChannel( g, a[1], f, active, light[1] );
				b = R_VitaAddChannel( b, a[2], f, active, light[2] );
			}
			vst1q_u8( colors + i*4, vreinterpretq_u8_u32(R_VitaRGBA(r,g,b)) );
		}
	}
	return i;
}
