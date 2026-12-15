// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "cm_patch.h"

// The draw bounds on a BSP node do not necessarily enclose its collision
// volumes. Build a separate, outward-rounded union from the actual planes
// tested below that node. Out-of-range axes are deliberately unbounded.
static inline void CM_VitaGrowBox( vitaTraceBox_t *box, const vec3_t lo, const vec3_t hi ) {
	for ( int i = 0; i < 3; ++i ) {
		if ( !( lo[i] >= -32760 && lo[i] <= hi[i] && hi[i] <= 32760 ) ) {
			box->lo[i] = -32768;
			box->hi[i] = 32767;
			continue;
		}
		int a = (int)lo[i] - 1, b = (int)hi[i] + 1;
		if ( a < box->lo[i] ) box->lo[i] = a;
		if ( b > box->hi[i] ) box->hi[i] = b;
	}
}

static inline void CM_VitaFillTree( const clipMap_t *m, vitaTraceBox_t *table ) {
	for ( int n = m->numNodes - 1; n >= 0; --n ) {
		vitaTraceBox_t *b = table + n;
		*b = (vitaTraceBox_t){ {32767,32767,32767}, {-32768,-32768,-32768} };
		for ( int child = 0; child < 2; ++child ) {
			int k = m->nodes[n].children[child];
			if ( k >= 0 ) {
				// Unusual node ordering cannot rely on a child already
				// computed by this pass. Keep the entire parent open.
				if ( k <= n || k >= m->numNodes ) goto open;
				for ( int i = 0; i < 3; ++i ) {
					if ( b->lo[i] > table[k].lo[i] ) b->lo[i] = table[k].lo[i];
					if ( b->hi[i] < table[k].hi[i] ) b->hi[i] = table[k].hi[i];
				}
				continue;
			}
			if ( k < -m->numLeafs ) goto open;
			const cLeaf_t *l = &m->leafs[-1-k];
			for ( int i = 0; i < l->numLeafBrushes; ++i ) {
				const cbrush_t *brush = m->brushes + m->leafbrushes[l->firstLeafBrush+i];
				if ( !brush->axialBounds ) goto open;
				CM_VitaGrowBox( b, brush->bounds[0], brush->bounds[1] );
			}
			for ( int i = 0; i < l->numLeafSurfaces; ++i ) {
				const cPatch_t *p = m->surfaces[m->leafsurfaces[l->firstLeafSurface+i]];
				if ( p && !p->pc ) goto open;
				if ( p && p->pc->numFacets ) CM_VitaGrowBox( b, p->pc->sweep[0], p->pc->sweep[1] );
			}
		}
		continue;
	open:
		*b = (vitaTraceBox_t){ {-32768,-32768,-32768}, {32767,32767,32767} };
	}
}

// Enclose the entire original query, never just the clipped endpoints
// of one child. Patches expand the box and brushes may use a capsule.
// The extra three units cover truncation, clip epsilon and rounding.
static inline void CM_VitaSweepBox( const traceWork_t *tw, const sphere_t *cap, vitaTraceBox_t *b ) {
	for ( int i = 0; i < 3; ++i ) {
		float a = tw->start[i], z = tw->end[i];
		float lo = fabsf( tw->size[0][i] ), hi = fabsf( tw->size[1][i] );
		float radius = cap->use ? fabsf( cap->radius ) + fabsf( cap->offset[i] ) : 0;
		if ( !( lo <= 32760 && hi <= 32760 && radius <= 32760 &&
		        fabsf( a ) <= 32760 && fabsf( z ) <= 32760 ) ) {
			b->lo[i] = -32768;
			b->hi[i] = 32767;
			continue;
		}
		float pad = lo > hi ? lo : hi;
		if ( radius > pad ) pad = radius;
		int l = (int)(( a < z ? a : z ) - pad) - 3;
		int h = (int)(( a > z ? a : z ) + pad) + 3;
		b->lo[i] = l < -32768 ? -32768 : l;
		b->hi[i] = h > 32767 ? 32767 : h;
	}
}

static inline int CM_VitaSeparate( const vitaTraceBox_t *a, const vitaTraceBox_t *b ) {
	return a->hi[0] < b->lo[0] || a->lo[0] > b->hi[0] ||
	       a->hi[1] < b->lo[1] || a->lo[1] > b->hi[1] ||
	       a->hi[2] < b->lo[2] || a->lo[2] > b->hi[2];
}

// Both endpoints at least half a unit inside the slab make the far
// fraction nonpositive. For the near fraction the numerator magnitude
// exceeds |a-b| by at least .5-.125 before rounding. All sums are below
// 2^18, so two float subtraction errors cost at most 2 * 1/128. Even
// one ulp in the float reciprocal costs at most another 1/32 in these
// units. Keep the symmetric guard for either direction and for the
// local BSP builder. Interpolation by 1 can still round differently.
static inline int CM_VitaFullSplit( float a, float b, float offset ) {
	return offset >= 1 && offset <= 131072 && fabsf( a ) <= offset - .5f && fabsf( b ) <= offset - .5f;
}
