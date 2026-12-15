// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <arm_neon.h>
#include <stddef.h>

_Static_assert( sizeof(vec3_t) == 12 && sizeof(vec4_t) == 16 &&
                offsetof(skelWeight_t, offset) == offsetof(skelWeight_t, boneWeight) + 4,
                "The four skinning lanes require contiguous weight and XYZ words" );
_Static_assert( offsetof(skelBoneCache_t, offset) >= 4 &&
                sizeof(((skelBoneCache_t *)0)->matrix[0]) == 12,
                "Vita skinning loads each pose row with one preceding word" );

// A cache entry is a quaternion, XYZ translation, then three XYZ rows.
// Load each row with its preceding word. The first lane is scratch and
// the other three are always XYZ. Even the last row stays inside the bone.
typedef struct {
	float32x4_t x, y, z, offset;
} vitaPose_t;

static inline float32x4_t R_VitaSkinWords( const void *record, size_t offset ) {
	return vreinterpretq_f32_u8( vld1q_u8( (const uint8_t *)record + offset ) );
}

static inline vitaPose_t R_VitaPose( const skelBoneCache_t *bone ) {
	vitaPose_t pose;
	pose.offset = R_VitaSkinWords( bone, offsetof(skelBoneCache_t, offset) - 4 );
	pose.x = R_VitaSkinWords( bone, offsetof(skelBoneCache_t, matrix[0]) - 4 );
	pose.y = R_VitaSkinWords( bone, offsetof(skelBoneCache_t, matrix[1]) - 4 );
	pose.z = R_VitaSkinWords( bone, offsetof(skelBoneCache_t, matrix[2]) - 4 );
	return pose;
}

static inline float32x4_t R_VitaSkinWeight( vitaPose_t pose, const skelWeight_t *weight ) {
	float32x4_t src = R_VitaSkinWords( weight, offsetof(skelWeight_t, boneWeight) );
	float32x4_t pos = vmulq_lane_f32( pose.x, vget_low_f32(src), 1 );
	pos = vmlaq_lane_f32( pos, pose.y, vget_high_f32(src), 0 );
	pos = vmlaq_lane_f32( pos, pose.z, vget_high_f32(src), 1 );
	return vmulq_lane_f32( vaddq_f32(pose.offset, pos), vget_low_f32(src), 0 );
}

// Preserve both source paths. TIKI's VectorNormalize calls double sqrt
// on a rounded float dot product. The skinning loop uses sqrtf.
static inline float R_VitaNormalLength( float squared, int wide ) {
	return wide ? (float)sqrt( (double)squared ) : sqrtf( squared );
}

static inline void R_VitaNormalizeNormals( vec4_t *normals, int count, int wide ) {
	// Group independent normals so VFP can work on the next length
	// while a previous square root or division is in flight. Preserve
	// the component order, rounding and the zero-length identity.
	int i = 0;
	for ( ; count - i >= 4; i += 4 ) {
		float *a = normals[i], *b = normals[i+1];
		float *c = normals[i+2], *d = normals[i+3];
		float la = R_VitaNormalLength( DotProduct(a, a), wide );
		float lb = R_VitaNormalLength( DotProduct(b, b), wide );
		float lc = R_VitaNormalLength( DotProduct(c, c), wide );
		float ld = R_VitaNormalLength( DotProduct(d, d), wide );
		float ra = la ? 1.0f / la : 1.0f;
		float rb = lb ? 1.0f / lb : 1.0f;
		float rc = lc ? 1.0f / lc : 1.0f;
		float rd = ld ? 1.0f / ld : 1.0f;
		VectorScale( a, ra, a );
		VectorScale( b, rb, b );
		VectorScale( c, rc, c );
		VectorScale( d, rd, d );
	}
	for ( ; i < count; ++i ) {
		float *n = normals[i];
		float length = R_VitaNormalLength( DotProduct(n, n), wide );
		if ( length ) {
			float inverse = 1.0f / length;
			VectorScale( n, inverse, n );
		}
	}
}

// Process the common one-weight records in pairs. Interleave four independent
// dot products. The scalar term order, zero accumulator, weight and final
// model scale are unchanged, even for one non-unit weight.
static inline void R_VitaSkinPair( const skelVertex_t *v0, const skelVertex_t *v1,
                                   const skelBoneCache_t *bones, float scale,
                                   vec4_t *xyz, vec4_t *normals, vec2_t (*uv)[2] ) {
	const skelWeight_t *w0 = v0->weights, *w1 = v1->weights;
	const skelBoneCache_t *a = &bones[w0->boneIndex], *b = &bones[w1->boneIndex];
	float32x4_t zero = vdupq_n_f32( 0 );
	float32x4_t n0 = R_VitaSkinWords( v0, offsetof(skelVertex_t, normal) );
	float32x4_t n1 = R_VitaSkinWords( v1, offsetof(skelVertex_t, normal) );
	float32x4_t o0 = R_VitaSkinWords( w0, offsetof(skelWeight_t, boneWeight) );
	float32x4_t o1 = R_VitaSkinWords( w1, offsetof(skelWeight_t, boneWeight) );

	float32x4_t ax = R_VitaSkinWords( a, offsetof(skelBoneCache_t, matrix[0]) - 4 );
	float32x4_t bx = R_VitaSkinWords( b, offsetof(skelBoneCache_t, matrix[0]) - 4 );
	float32x4_t u = vmulq_lane_f32( ax, vget_low_f32(n0), 0 );
	float32x4_t v = vmulq_lane_f32( bx, vget_low_f32(n1), 0 );
	float32x4_t x = vmulq_lane_f32( ax, vget_low_f32(o0), 1 );
	float32x4_t y = vmulq_lane_f32( bx, vget_low_f32(o1), 1 );

	float32x4_t ay = R_VitaSkinWords( a, offsetof(skelBoneCache_t, matrix[1]) - 4 );
	float32x4_t by = R_VitaSkinWords( b, offsetof(skelBoneCache_t, matrix[1]) - 4 );
	u = vmlaq_lane_f32( u, ay, vget_low_f32(n0), 1 );
	v = vmlaq_lane_f32( v, by, vget_low_f32(n1), 1 );
	x = vmlaq_lane_f32( x, ay, vget_high_f32(o0), 0 );
	y = vmlaq_lane_f32( y, by, vget_high_f32(o1), 0 );

	float32x4_t az = R_VitaSkinWords( a, offsetof(skelBoneCache_t, matrix[2]) - 4 );
	float32x4_t bz = R_VitaSkinWords( b, offsetof(skelBoneCache_t, matrix[2]) - 4 );
	u = vmlaq_lane_f32( u, az, vget_high_f32(n0), 0 );
	v = vmlaq_lane_f32( v, bz, vget_high_f32(n1), 0 );
	x = vmlaq_lane_f32( x, az, vget_high_f32(o0), 1 );
	y = vmlaq_lane_f32( y, bz, vget_high_f32(o1), 1 );

	float32x4_t ao = R_VitaSkinWords( a, offsetof(skelBoneCache_t, offset) - 4 );
	float32x4_t bo = R_VitaSkinWords( b, offsetof(skelBoneCache_t, offset) - 4 );
	x = vmulq_lane_f32( vaddq_f32(ao, x), vget_low_f32(o0), 0 );
	y = vmulq_lane_f32( vaddq_f32(bo, y), vget_low_f32(o1), 0 );
	vst1q_f32( normals[0], vextq_f32(u, zero, 1) );
	vst1q_f32( normals[1], vextq_f32(v, zero, 1) );
	x = vmulq_n_f32( vaddq_f32(zero, x), scale );
	y = vmulq_n_f32( vaddq_f32(zero, y), scale );
	vst1_f32( uv[0][0], vld1_f32(v0->texCoords) );
	vst1_f32( uv[1][0], vld1_f32(v1->texCoords) );
	vst1q_f32( xyz[0], vextq_f32(x, zero, 1) );
	vst1q_f32( xyz[1], vextq_f32(y, zero, 1) );
}

static inline void R_VitaSkinVertices( const skelVertex_t *v, const skelBoneCache_t *bones,
                                      float scale, int count, vec4_t *xyz, vec4_t *normals,
                                      vec2_t (*uv)[2] ) {
	// Match the scalar order, including multi-weight sums. Normals use
	// the first bone only. Keep the four-word tessellation stride.
	float32x4_t zero = vdupq_n_f32( 0 );
	for ( int i = 0; i < count; ++i ) {
		const skelWeight_t *w = v->weights;
		if ( v->numWeights == 1 && count - i >= 2 ) {
			const skelVertex_t *next = (const skelVertex_t *)(w + 1);
			if ( next->numWeights == 1 ) {
				R_VitaSkinPair( v, next, bones, scale, xyz + i, normals + i, uv + i );
				v = (const skelVertex_t *)(next->weights + 1);
				++i;
				continue;
			}
		}
		vitaPose_t first = R_VitaPose( &bones[w->boneIndex] );
		float32x4_t n = R_VitaSkinWords( v, offsetof(skelVertex_t, normal) );
		float32x4_t axis = vmulq_lane_f32( first.x, vget_low_f32(n), 0 );
		axis = vmlaq_lane_f32( axis, first.y, vget_low_f32(n), 1 );
		axis = vmlaq_lane_f32( axis, first.z, vget_high_f32(n), 0 );
		vst1q_f32( normals[i], vextq_f32(axis, zero, 1) );
		vst1_f32( uv[i][0], vld1_f32(v->texCoords) );
		float32x4_t pos = zero;
		if ( v->numWeights > 0 ) {
			pos = vaddq_f32( pos, R_VitaSkinWeight(first, w) );
			++w;
			for ( int j = 1; j < v->numWeights; ++j, ++w )
				pos = vaddq_f32( pos, R_VitaSkinWeight(R_VitaPose(&bones[w->boneIndex]), w) );
		}
		pos = vmulq_n_f32( pos, scale );
		vst1q_f32( xyz[i], vextq_f32(pos, zero, 1) );
		v = (const skelVertex_t *)w;
	}
	// Do not alternate NEON stores and immediately dependent VFP loads.
	// Use hardware square root and division, not a reciprocal estimate.
	R_VitaNormalizeNormals( normals, count, 0 );
}
