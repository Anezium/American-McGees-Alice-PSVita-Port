// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <math.h>

// Monotone bins. Saturation at the outer bins can only merge ranges.
// Each packed pair holds the lower bound and the reflected upper bound.
static inline unsigned R_VitaFaceBin( float x ) {
	if ( x <= -8192.f ) return 0;
	if ( x >= 8064.f ) return 127;
	return (unsigned)(x + 8192.f) >> 7;
}

static inline unsigned R_VitaFacePair( float low, float high ) {
	return R_VitaFaceBin(low) | ((127u - R_VitaFaceBin(high)) << 8);
}

// Bake after R_WeldFacePoints. Validate local indices as MAX_FACE_POINTS
// can truncate a file's vertex array before the original index check.
static inline unsigned R_VitaFaceProjection( const srfSurfaceFace_t *face ) {
	if ( face->numPoints <= 0 || face->numIndices <= 0 || face->numIndices % 3 ) return 0;
	const unsigned *idx = (const unsigned *)((const byte *)face + face->ofsIndices);
	unsigned used = 0;
	for ( int i = 0; i < face->numIndices; ++i ) {
		if ( idx[i] >= (unsigned)face->numPoints ) return 0;
		if ( idx[i] + 1 == (unsigned)face->numPoints ) used = VITA_FACE_USES_LAST;
	}
	const float *n = face->plane.normal;
	for ( int i = 0; i < 3; ++i )
		if ( !isfinite(n[i]) || (n[i] != 0.f && fabsf(n[i]) < 0x1p-126f) ) return 0;
	int axis = fabsf(n[0]) > fabsf(n[1]) ? (fabsf(n[0]) > fabsf(n[2]) ? 1 : 3)
	                                      : (fabsf(n[1]) > fabsf(n[2]) ? 2 : 3);
	int u = axis == 1 ? 1 : 0, v = axis == 3 ? 1 : 2;
	float ulo = face->points[0][u], uhi = ulo, vlo = face->points[0][v], vhi = vlo;
	for ( int i = 0; i < face->numPoints; ++i ) {
		float x = face->points[i][u], y = face->points[i][v];
		if ( !isfinite(x) || !isfinite(y) ) return 0;
		if ( x < ulo ) ulo = x;
		if ( x > uhi ) uhi = x;
		if ( y < vlo ) vlo = y;
		if ( y > vhi ) vhi = y;
	}
	return used | R_VitaFacePair(ulo, uhi) | (R_VitaFacePair(vlo, vhi) << 16) |
	       ((axis & 1u) << 7) | ((axis & 2u) << 14);
}

typedef struct {
	int firstVertex, endVertex, firstIndex, endIndex;
} vitaLightSpan_t;

typedef struct {
	// Two disjoint spans always have at least one rejected face between them.
	vitaLightSpan_t spans[(VITA_FACE_LIMIT + 1) / 2];
	int count;
} vitaLightPlan_t;

static inline int R_VitaProjectionMisses( const unsigned *axes, unsigned pack ) {
	unsigned axis = ((pack >> 7) & 1) | ((pack >> 14) & 2);
	// Subtract four independent bytes. No borrow can cross a lane.
	unsigned d = axes[axis] - (pack & 0x7f7f7f7fu);
	return (d & 0x80808080u) != 0x80808080u;
}

// Every omitted triangle is entirely beyond the light radius on an axis
// used by the projection. Thus |dist * (0.75/r)| exceeds 0.5 by a large
// margin for all of its vertices. A face's indices are local to it.
// Keep the original SIMD groups and scalar tail, including mixed groups.
static inline int R_VitaProjectPrefix( const float *origin, float radius, int *indexLimit, vitaLightPlan_t *plan ) {
	int n = tess.numVertexes;
	plan->count = 0;
	if ( n < 8 || !R_VitaFaceOnly() || !(radius >= .0001f && radius <= 1e8f) ||
	     !(tess.shader->needsNormal || tess.shader->needsLighting || tr.refdef.num_dlights) ) return n;
	unsigned box[3];
	for ( int k = 0; k < 3; ++k ) {
		if ( !isfinite(origin[k]) ) return n;
		box[k] = R_VitaFacePair(origin[k] + radius, origin[k] - radius) | 0x8080u;
	}
	const unsigned axes[4] = { ~0u, box[1] | (box[2] << 16),
	                           box[0] | (box[2] << 16), box[0] | (box[1] << 16) };
	int i = rbVitaFaces.count - 1;
	for ( ; i >= 0; --i ) {
		const srfSurfaceFace_t *f = (const srfSurfaceFace_t *)rbVitaFaces.faces[i];
		if ( !R_VitaProjectionMisses(axes, f->vitaProjection) ) break;
		n -= f->numPoints;
		*indexLimit -= f->numIndices;
	}
	int prefix = (n + 3) & ~3;
	if ( prefix > tess.numVertexes ) prefix = tess.numVertexes;
	if ( n < 48 || i < 1 ) return prefix;

	// Continue the reverse walk. Store spans in reverse order, coalescing
	// short gaps to keep the vector loop contiguous. Never renumber vertices.
	int at = *indexLimit;
	vitaLightSpan_t *last = NULL;
	for ( ; i >= 0; --i ) {
		const srfSurfaceFace_t *f = (const srfSurfaceFace_t *)rbVitaFaces.faces[i];
		int end = n, stop = at;
		n -= f->numPoints;
		at -= f->numIndices;
		if ( last && R_VitaProjectionMisses(axes, f->vitaProjection) ) continue;
		end = (end + 3) & ~3;
		if ( !last || last->firstVertex - end >= 8 ) {
			last = &plan->spans[plan->count++];
			last->endVertex = end < prefix ? end : prefix;
			last->endIndex = stop;
		}
		last->firstVertex = n & ~3;
		last->firstIndex = at;
	}
	if ( plan->count == 1 && !last->firstVertex ) plan->count = 0;
	return prefix;
}
