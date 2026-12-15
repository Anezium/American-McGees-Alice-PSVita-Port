// SPDX-License-Identifier: GPL-2.0-only
// Static BSP brushes which passed CM_VitaAxialBounds have six exact
// signed unit normals. For finite p, those tests are exactly the closed
// intervals below. The remaining planes retain their original order.
// A temporary entity hull has the reverse plane order and is never tagged.
static inline int CM_VitaPointMask( const vec3_t p, const cLeaf_t *leaf ) {
	const int finite = isfinite( p[0] ) && isfinite( p[1] ) && isfinite( p[2] );
	int mask = 0;
	for ( int k = 0; k < leaf->numLeafBrushes; ++k ) {
		const int id = cm.leafbrushes[leaf->firstLeafBrush + k];
		const cbrush_t *b = cm.brushes + id;
		if ( !( b->contents & ~mask ) ) continue;
		int i = 0;
		if ( b->axialBounds && finite ) {
			if ( p[0] < b->bounds[0][0] || p[0] > b->bounds[1][0] ||
			     p[1] < b->bounds[0][1] || p[1] > b->bounds[1][1] ||
			     p[2] < b->bounds[0][2] || p[2] > b->bounds[1][2] )
				continue;
			i = 6;
		}
		for ( ; i < b->numsides; ++i ) {
			const cplane_t *plane = b->sides[i].plane;
			float d = DotProduct( p, plane->normal );
			if ( d > plane->dist ) break;
		}
		if ( i == b->numsides ) mask |= b->contents;
	}
	return mask;
}
