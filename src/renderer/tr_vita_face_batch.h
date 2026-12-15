// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stdint.h>

// Positions, both UV channels and the local index lists of an SF_FACE are
// immutable after welding. Entity transforms and dynamic lights are separate.
// Track only uninterrupted runs covering the complete tessellator.
enum { VITA_FACE_LIMIT = 384, VITA_FACE_BASE = 1, VITA_FACE_DETAIL = 2 };
typedef struct {
	unsigned generation;
	int count, vertices, indices;
	int pass, detail;
	uint32_t scale[2];
	uintptr_t faces[VITA_FACE_LIMIT];
} vitaFaceBatch_t;
extern vitaFaceBatch_t rbVitaFaces;

// The clip mask uses seven bits per component and ignores bit 31.
#define VITA_FACE_USES_LAST (1u << 31)

// The caller has established R_VitaFaceOnly(). Every earlier face uses
// only its own validated local indices. The final face's last point is
// the maximum possible index, but it need not occur in the index list.
static inline int R_VitaFaceUsesLast( void ) {
	const srfSurfaceFace_t *last = (const srfSurfaceFace_t *)rbVitaFaces.faces[rbVitaFaces.count - 1];
	return (last->vitaProjection & VITA_FACE_USES_LAST) != 0;
}

static inline void R_VitaFaceBegin( void ) {
	rbVitaFaces.count = rbVitaFaces.vertices = rbVitaFaces.indices = rbVitaFaces.pass = 0;
}

static inline void R_VitaFaceRecord( const srfSurfaceFace_t *face, int nv, int ni ) {
	if ( rbVitaFaces.count < 0 ) return;
	if ( !face->vitaProjection || rbVitaFaces.count == VITA_FACE_LIMIT || rbVitaFaces.vertices != nv || rbVitaFaces.indices != ni ) {
		rbVitaFaces.count = -1;
		return;
	}
	rbVitaFaces.faces[rbVitaFaces.count++] = (uintptr_t)face;
	rbVitaFaces.vertices += face->numPoints;
	rbVitaFaces.indices += face->numIndices;
}

static inline int R_VitaFaceOnly( void ) {
	return rbVitaFaces.generation && rbVitaFaces.count > 0 &&
	       rbVitaFaces.vertices == tess.numVertexes &&
	       rbVitaFaces.indices == tess.numIndexes && !tess.shader->numDeforms &&
	       ( tess.currentStageIteratorFunc == RB_StageIteratorGeneric ||
	         tess.currentStageIteratorFunc == RB_StageIteratorLightmappedMultitextureUnfogged );
}
