// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// Repeated short player sweeps visit many of the same leaves. Compile one
// small BSP for the current neighbourhood, with leaves retaining the original
// order of candidates. Nothing below stores a hit, a pose or a moving model.
// Any uncertainty, excessive depth or exhausted pool uses the normal BSP.
enum { CM_MOTION_TREE = 2, CM_MOTION_NODES = 128, CM_MOTION_LEAVES = 96, CM_MOTION_REFS = 384 };
typedef struct {
	vitaTraceBox_t cover;
	int mask, root, warm, visits, nodes, leaves, refs;
	cNode_t splits[CM_MOTION_NODES];
	cLeaf_t leaf[CM_MOTION_LEAVES];
	int indices[CM_MOTION_REFS];
	int id[31], count;
	unsigned seen, inLeaf[CM_MOTION_LEAVES], under[CM_MOTION_NODES];
} motionTree_t;
static motionTree_t motion;

// Only mark candidates after processing an actual leaf. A parent with
// nothing left to test can return immediately. The high bit is never
// marked, so an overflow keeps normal per-object checkcount handling.
static inline unsigned CM_MotionId( int key ) {
	for ( int i = 0; i < motion.count; ++i ) {
		if ( motion.id[i] == key ) return 1u << i;
	}
	if ( motion.count == 31 ) return 1u << 31;
	motion.id[motion.count] = key;
	return 1u << motion.count++;
}
static inline unsigned CM_MotionPending( int index ) {
	return index < 0 ? motion.inLeaf[-1-index] : motion.under[index];
}

static int CM_MotionOutside( const vec3_t lo, const vec3_t hi ) {
	vitaTraceBox_t box = { {32767,32767,32767}, {-32768,-32768,-32768} };
	CM_VitaGrowBox( &box, lo, hi );
	return CM_VitaSeparate( &motion.cover, &box );
}

// Negative indices follow the normal BSP convention. -1 is an empty
// leaf, -2 another leaf and so on. The sentinel aborts construction.
enum { CM_MOTION_OVERFLOW = CM_MOTION_NODES };
static int CM_MotionLeaf( const cLeaf_t *l ) {
	int first = motion.refs;
	for ( int i = 0; i < l->numLeafBrushes; ++i ) {
		int id = cm.leafbrushes[l->firstLeafBrush+i];
		const cbrush_t *b = &cm.brushes[id];
		if ( !(b->contents & motion.mask) ||
		     (b->axialBounds && CM_MotionOutside( b->bounds[0], b->bounds[1] )) ) continue;
		if ( motion.refs == CM_MOTION_REFS ) return CM_MOTION_OVERFLOW;
		motion.indices[motion.refs++] = id;
	}
	int patches = motion.refs;
	for ( int i = 0; i < l->numLeafSurfaces; ++i ) {
		int id = cm.leafsurfaces[l->firstLeafSurface+i];
		const cPatch_t *p = cm.surfaces[id];
		if ( !p || !(p->contents & motion.mask) ||
		     (p->pc && p->pc->numFacets && CM_MotionOutside( p->pc->sweep[0], p->pc->sweep[1] )) ) continue;
		if ( motion.refs == CM_MOTION_REFS ) return CM_MOTION_OVERFLOW;
		motion.indices[motion.refs++] = id;
	}
	if ( motion.refs == first ) return -1;
	// Shared leaves make identical subtrees collapse. Limit the search
	// independently of map complexity and undo the duplicate reservation.
	for ( int i = 1; i < motion.leaves && i <= 8; ++i ) {
		const cLeaf_t *prev = motion.leaf + i;
		if ( prev->numLeafBrushes == patches - first &&
		     prev->numLeafSurfaces == motion.refs - patches &&
		     !memcmp( motion.indices + first, motion.indices + prev->firstLeafBrush,
		              (motion.refs - first) * sizeof(int) ) ) {
			motion.refs = first;
			return -1-i;
		}
	}
	if ( motion.leaves == CM_MOTION_LEAVES ) return CM_MOTION_OVERFLOW;
	cLeaf_t *out = motion.leaf + motion.leaves;
	out->firstLeafBrush = first;
	out->numLeafBrushes = patches - first;
	out->firstLeafSurface = patches;
	out->numLeafSurfaces = motion.refs - patches;
	unsigned ids = 0;
	for ( int i = first; i < motion.refs; ++i ) {
		int id = motion.indices[i];
		ids |= CM_MotionId( i < patches ? id : ~id );
	}
	motion.inLeaf[motion.leaves] = ids;
	return -1-motion.leaves++;
}

static int CM_MotionBuild( int n, int depth, int uncut ) {
	if ( depth >= 64 || ++motion.visits > 512 ) return CM_MOTION_OVERFLOW;
	if ( n < 0 ) return CM_MotionLeaf( &cm.leafs[-1-n] );
	if ( CM_VitaSeparate( &motion.cover, &cm.traceBounds[n] ) ) return -1;
	const cNode_t *node = cm.nodes+n;
	const cplane_t *plane = node->plane;
	int axis = plane->type;
	if ( axis < 3 ) {
		// Query includes extents and at least two spare units on each
		// side. Keep an additional guard around the BSP's +/-1 split.
		if ( motion.cover.lo[axis] > plane->dist + 2 )
			return CM_MotionBuild( node->children[0], depth+1, uncut );
		if ( motion.cover.hi[axis] < plane->dist - 2 )
			return CM_MotionBuild( node->children[1], depth+1, uncut );
	}
	int full = 0;
	if ( uncut && axis >= 3 ) {
		vec3_t lo, hi;
		for ( int i = 0; i < 3; ++i ) {
			lo[i] = plane->normal[i] < 0 ? motion.cover.hi[i] : motion.cover.lo[i];
			hi[i] = plane->normal[i] < 0 ? motion.cover.lo[i] : motion.cover.hi[i];
		}
		// A non-axial box split uses offset 2048. If its entire
		// neighbourhood is in the central slab, both branches get
		// the uncut interval. A missing sibling can be dropped.
		// Once p1f or p2f have changed, preserve all interpolation,
		// including rounding of p1f + (p2f - p1f) * 1.
		full = CM_VitaFullSplit( DotProduct( plane->normal, lo ) - plane->dist,
		                         DotProduct( plane->normal, hi ) - plane->dist, 2048.f );
	}
	int a = CM_MotionBuild( node->children[0], depth+1, full );
	if ( a == CM_MOTION_OVERFLOW ) return a;
	int b = CM_MotionBuild( node->children[1], depth+1, full );
	if ( b == CM_MOTION_OVERFLOW ) return b;
	// At least one child is visited with the incoming p1f. If both
	// resolve to the same leaf, all repeated candidates are duplicates.
	if ( a == b ) return a;
	if ( full && (a == -1 || b == -1) ) return a == -1 ? b : a;
	if ( motion.nodes == CM_MOTION_NODES ) return CM_MOTION_OVERFLOW;
	cNode_t *out = motion.splits + motion.nodes;
	out->plane = node->plane;
	out->children[0] = a;
	out->children[1] = b;
	motion.under[motion.nodes] = CM_MotionPending( a ) | CM_MotionPending( b );
	return motion.nodes++;
}

static int CM_MotionRoot( traceWork_t *tw ) {
	if ( !tw->useNodeBounds || !(tw->contents & CONTENTS_PLAYERCLIP) ) return 0;
	const vitaTraceBox_t *q = &tw->query;
	int covered = motion.warm && motion.mask == tw->contents;
	for ( int i = 0; i < 3; ++i ) {
		float a = tw->start[i], b = tw->end[i];
		// Sterbenz's lemma makes endpoint subtraction exact when the
		// magnitudes are within a factor of two and signs agree. Clipping
		// therefore stays in the original span at every recursion and
		// interpolation by one still gives the original second endpoint.
		if ( !(tw->extents[i] >= 0) || q->hi[i] - q->lo[i] > 128 ||
		     q->lo[i] < -32700 || q->hi[i] > 32700 ||
		     ((a < 0) != (b < 0)) || fabsf(a) > 2*fabsf(b) || fabsf(b) > 2*fabsf(a) ) return 0;
		if ( q->lo[i] < motion.cover.lo[i] || q->hi[i] > motion.cover.hi[i] ) covered = 0;
	}
	if ( !covered ) {
		motion.mask = tw->contents;
		motion.warm = 1;
		for ( int i = 0; i < 3; ++i ) {
			motion.cover.lo[i] = q->lo[i] - 16;
			motion.cover.hi[i] = q->hi[i] + 16;
		}
		return 0;
	}
	if ( motion.warm < 4 ) {
		if ( ++motion.warm < 4 ) return 0;
		motion.visits = motion.nodes = motion.refs = 0;
		motion.leaves = 1;
		motion.count = 0;
		motion.root = CM_MotionBuild( 0, 0, 1 );
	}
	if ( motion.root == CM_MOTION_OVERFLOW ) return 0;
	motion.seen = 0;
	tw->useNodeBounds = CM_MOTION_TREE;
	return motion.root;
}
