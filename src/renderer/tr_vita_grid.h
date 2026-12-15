// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <arm_neon.h>
#include <stddef.h>

_Static_assert(MAX_GRID_SIZE * (MAX_GRID_SIZE + 1) <= SHADER_MAX_VERTEXES &&
               6 * MAX_GRID_SIZE * MAX_GRID_SIZE <= SHADER_MAX_INDEXES, "Grid limits");
_Static_assert(sizeof(drawVert_t) == 44 && offsetof(drawVert_t, xyz) == 0 &&
               offsetof(drawVert_t, st) == 12 && offsetof(drawVert_t, lightmap) == 20 &&
               offsetof(drawVert_t, normal) == 28 && offsetof(drawVert_t, color) == 40,
               "BSP grid layout");

// Preserve the fourth word of each destination. Neither direction nor
// positions are converted, normalized or recalculated.
static inline void R_VitaGridVec3( float *dst, float32x4_t v ) {
	vst1_f32( dst, vget_low_f32(v) );
	vst1q_lane_f32( dst + 2, v, 2 );
}

static inline void R_VitaGridPoint( const drawVert_t *dv, unsigned v, int lit, int lights ) {
	const byte *src = (const byte *)dv;
	uint8x16_t xyz = vld1q_u8( src );
	uint8x16_t uv = vld1q_u8( src + 12 );
	uint8x16_t normalColor = vld1q_u8( src + 28 );
	R_VitaGridVec3( tess.xyz[v], vreinterpretq_f32_u8(xyz) );
	vst1q_u8( (byte *)tess.texCoords[v], uv );
	if ( lit ) R_VitaGridVec3( tess.normal[v], vreinterpretq_f32_u8(normalColor) );
	vst1q_lane_u32( (uint32_t *)tess.vertexColors[v], vreinterpretq_u32_u8(normalColor), 3 );
	tess.vertexDlightBits[v] = lights;
}

// Original rows = min(availableIndices/(6*w), availableVertices/w - 1, h).
// Use exactly its conservative boundary, even though each strip draws
// only w-1 cells. All shorter batches keep the existing overlap/flush loop.
static inline int R_VitaGridFits( unsigned w, unsigned h ) {
	return w >= 2 && w <= MAX_GRID_SIZE && h >= 2 && h <= MAX_GRID_SIZE &&
	       (unsigned)tess.numVertexes <= SHADER_MAX_VERTEXES - w * (h + 1) &&
	       (unsigned)tess.numIndexes <= SHADER_MAX_INDEXES - 6 * w * h;
}

// A full LOD means the original tables are both identity mappings.
// Reject NaNs too. Sparse cases still use the renderer's table builder.
static inline int R_VitaGridFull( const srfGridMesh_t *cv, float error ) {
	if ( !R_VitaGridFits(cv->width, cv->height) ) return 0;
	for ( int i = 1; i < cv->width - 1; ++i )
		if ( !(cv->widthLodError[i] <= error) ) return 0;
	for ( int i = 1; i < cv->height - 1; ++i )
		if ( !(cv->heightLodError[i] <= error) ) return 0;
	return 1;
}

static __attribute__((noinline)) void R_VitaEmitGrid( const srfGridMesh_t *cv, int lights ) {
	const int lit = tess.shader->needsNormal || tess.shader->needsLighting || tr.refdef.num_dlights;
	unsigned w = cv->width, h = cv->height;
	unsigned v = tess.numVertexes;
	for ( unsigned i = 0; i < w * h; ++i )
		R_VitaGridPoint( &cv->verts[i], v++, lit, lights );

	unsigned *dst = tess.indexes + tess.numIndexes;
	const uint32x4_t first = { 0, w, 1, 1 };
	const uint32x2_t last = { w, w + 1 };
	for ( unsigned y = 0; y + 1 < h; ++y ) {
		uint32x4_t base = vdupq_n_u32( tess.numVertexes + y * w );
		uint32x4_t a = vaddq_u32( base, first );
		uint32x2_t b = vadd_u32( vget_low_u32(base), last );
		for ( unsigned x = 0; x + 1 < w; ++x ) {
			vst1q_u32( dst, a );
			vst1_u32( dst + 4, b );
			dst += 6;
			a = vaddq_u32( a, vdupq_n_u32(1) );
			b = vadd_u32( b, vdup_n_u32(1) );
		}
	}
	tess.numIndexes += 6 * (w - 1) * (h - 1);
	tess.numVertexes = v;
}
