// tr_marks.c -- polygon projection on the world polygons

#include "tr_local.h"
#ifdef ALICE_VITA
#include "tr_vita_bounds.h"
#endif
//#include "assert.h"

#define MAX_VERTS_ON_POLY		64

#define MARKER_OFFSET			2

#ifdef ALICE_VITA
// Reject only after the BSP selected its (ordered, capped) surface list.
// The mark's six clip planes include both depth limits. Unlike the leaf
// query AABB they describe the exact projection used by the clipper.
// The 2-unit guard exceeds the 0.5 clip epsilon and the rounding of six
// float edge interpolations in the bounded coordinate range below.
static int R_MarkBounds( const vec3_t *bounds, const vec3_t dir, vec3_t *normals,
                         const float *dists ) {
	vec3_t shifted[2];
	VectorMA( bounds[0], -MARKER_OFFSET, dir, shifted[0] );
	VectorMA( bounds[1], -MARKER_OFFSET, dir, shifted[1] );
	for ( int i = 0; i < 3; ++i ) {
		if ( !(shifted[0][i] >= -32768 && shifted[1][i] <= 32768 &&
		       shifted[0][i] <= shifted[1][i]) ) return 0;
	}
	for ( int i = 0; i < 6; ++i ) {
		if ( R_BoxDot( shifted, normals[i], 1 ) < dists[i] - 2.0f ) return -1;
	}
	return 1;
}

// Adjacent cells share their corners. A common outside bit rules out
// both triangles of the cell, including the coplanar quad case.
static void R_MarkRow( byte *row, const drawVert_t *dv, int width, const vec3_t dir,
                       vec3_t *normals, const float *dists ) {
	for ( int j = 0; j < width; ++j ) {
		vec3_t p;
		VectorMA( dv[j].xyz, -MARKER_OFFSET, dir, p );
		unsigned outside = 0;
		for ( int i = 0; i < 6; ++i )
			outside |= (DotProduct(p, normals[i]) < dists[i] - 2.0f) << i;
		row[j] = (byte)outside;
	}
}
#endif

/*
=============
R_ChopPolyBehindPlane

Out must have space for two more vertexes than in
=============
*/
#define	SIDE_FRONT	0
#define	SIDE_BACK	1
#define	SIDE_ON		2
// Return zero when the input still holds the result, one for the other buffer.
static int R_ChopPolyBehindPlane( int numInPoints, vec3_t inPoints[MAX_VERTS_ON_POLY],
								   int *numOutPoints, vec3_t outPoints[MAX_VERTS_ON_POLY],
							vec3_t normal, vec_t dist, vec_t epsilon) {
	float		dists[MAX_VERTS_ON_POLY+4];
	int			sides[MAX_VERTS_ON_POLY+4];
	int			front, back;
	float		dot;
	int			i, j;
	float		*p1, *p2, *clip;
	float		d;

	// don't clip if it might overflow
	if ( numInPoints >= MAX_VERTS_ON_POLY - 2 ) {
		*numOutPoints = 0;
		return 1;
	}

	front = back = 0;

	// determine sides for each point
	for ( i = 0 ; i < numInPoints ; i++ ) {
		dot = DotProduct( inPoints[i], normal );
		dot -= dist;
		dists[i] = dot;
		const int ahead = dot > epsilon;
		const int behind = dot < -epsilon;
		front |= ahead;
		back |= behind;
		sides[i] = ahead ? SIDE_FRONT : behind ? SIDE_BACK : SIDE_ON;
	}
	sides[i] = sides[0];
	dists[i] = dists[0];

	*numOutPoints = 0;

	if ( !front ) {
		return 1;
	}
	if ( !back ) {
		*numOutPoints = numInPoints;
		// Preserve the distinction between all-on (rejected above) and
		// front plus on-plane vertices. Do not copy unchanged polygons.
		return 0;
	}

	for ( i = 0 ; i < numInPoints ; i++ ) {
		p1 = inPoints[i];
		clip = outPoints[ *numOutPoints ];

		if ( sides[i] == SIDE_ON ) {
			VectorCopy( p1, clip );
			(*numOutPoints)++;
			continue;
		}

		if ( sides[i] == SIDE_FRONT ) {
			VectorCopy( p1, clip );
			(*numOutPoints)++;
			clip = outPoints[ *numOutPoints ];
		}

		if ( sides[i+1] == SIDE_ON || sides[i+1] == sides[i] ) {
			continue;
		}

		// generate a split point
		p2 = inPoints[ i+1 == numInPoints ? 0 : i+1 ];

		d = dists[i] - dists[i+1];
		if ( d == 0 ) {
			dot = 0;
		} else {
			dot = dists[i] / d;
		}

		// clip xyz

		for (j=0 ; j<3 ; j++) {
			clip[j] = p1[j] + dot * ( p2[j] - p1[j] );
		}

		(*numOutPoints)++;
	}
	return 1;
}

#ifdef ALICE_VITA
// Only the ordered static BSP projection is cached. CM_MarkFragments
// still appends moving brush models and the caller still applies UVs,
// lighting and other per-draw state. The map loader owns the lifetime.
enum { STAMP_SMALL = 8, STAMP_WIDE = 2, STAMP_SURFS = 384 };
typedef struct {
	vec3_t corners[4], projection;
	unsigned last;
	int fragments, points, touched;
} markKey_t;
typedef struct {
	unsigned short *surfaces;
	markFragment_t *fragments;
	vec3_t *points;
} markArrays_t;
static struct {
	markKey_t key[STAMP_SMALL + STAMP_WIDE];
	struct {
		unsigned short surfaces[128];
		markFragment_t fragments[4];
		vec3_t points[16];
	} small[STAMP_SMALL];
	struct {
		unsigned short surfaces[STAMP_SURFS];
		markFragment_t fragments[36];
		vec3_t points[128];
	} wide[STAMP_WIDE];
	unsigned short pending[STAMP_SURFS];
	unsigned occupied, now;
	int touched;
} markMemo;

void R_ClearMarkMemo( void ) {
	markMemo.occupied = markMemo.now = 0;
	markMemo.touched = -1;
}

static markArrays_t R_MarkArrays( unsigned i ) {
	if ( i < STAMP_SMALL )
		return (markArrays_t){ markMemo.small[i].surfaces, markMemo.small[i].fragments, markMemo.small[i].points };
	i -= STAMP_SMALL;
	return (markArrays_t){ markMemo.wide[i].surfaces, markMemo.wide[i].fragments, markMemo.wide[i].points };
}
#endif

/*
=================
R_BoxSurfaces_r

=================
*/
void R_BoxSurfaces_r(mnode_t *node, vec3_t mins, vec3_t maxs, surfaceType_t **list, int listsize, int *listlength, vec3_t dir) {

	int			s, c;
	msurface_t	*surf, **mark;

	// do the tail recursion in a loop
	while ( node->contents == -1 ) {
		s = BoxOnPlaneSide( mins, maxs, node->plane );
		if (s == 1) {
			node = node->children[0];
		} else if (s == 2) {
			node = node->children[1];
		} else {
			R_BoxSurfaces_r(node->children[0], mins, maxs, list, listsize, listlength, dir);
			node = node->children[1];
		}
	}

	// add the individual surfaces
	mark = node->firstmarksurface;
	c = node->nummarksurfaces;
	while (c--) {
		//
		if (*listlength >= listsize) break;
		//
		surf = *mark;
#ifdef ALICE_VITA
		// Rejected surfaces are stamped too. A second leaf cannot change
		// that decision within this projection.
		if ( surf->viewCount == tr.viewCount ) {
			++mark;
			continue;
		}
		if ( (unsigned)markMemo.touched <= STAMP_SURFS ) {
			if ( markMemo.touched < STAMP_SURFS )
				markMemo.pending[markMemo.touched] = (unsigned short)(surf - tr.world->surfaces);
			++markMemo.touched;
		}
#endif
		// check if the surface has NOIMPACT or NOMARKS set
		if ( ( surf->shader->surfaceFlags & ( SURF_NOIMPACT | SURF_NOMARKS | SURF_SKY ) )
			|| ( surf->shader->contentFlags & ~CONTENTS_SOLID ) ) {
			surf->viewCount = tr.viewCount;
		}
		// extra check for surfaces to avoid list overflows
		else if (*(surf->data) == SF_FACE) {
			// the face plane should go through the box
			s = BoxOnPlaneSide( mins, maxs, &(( srfSurfaceFace_t * ) surf->data)->plane );
			if (s == 1 || s == 2) {
				surf->viewCount = tr.viewCount;
			} else if (DotProduct((( srfSurfaceFace_t * ) surf->data)->plane.normal, dir) > -0.5) {
			// don't add faces that make sharp angles with the projection direction
				surf->viewCount = tr.viewCount;
			}
		}
		else if (*(surfaceType_t *) (surf->data) != SF_GRID) surf->viewCount = tr.viewCount;
		// check the viewCount because the surface may have
		// already been added if it spans multiple leafs
		if (surf->viewCount != tr.viewCount) {
			surf->viewCount = tr.viewCount;
			list[*listlength] = (surfaceType_t *) surf->data;
			(*listlength)++;
		}
		mark++;
	}
}

/*
=================
R_AddMarkFragments

=================
*/
void R_AddMarkFragments(int numClipPoints, vec3_t clipPoints[2][MAX_VERTS_ON_POLY],
				   int numPlanes, vec3_t *normals, float *dists,
				   int maxPoints, vec3_t pointBuffer,
				   int maxFragments, markFragment_t *fragmentBuffer,
				   int *returnedPoints, int *returnedFragments,
				   vec3_t mins, vec3_t maxs, vec3_t normal) {
	int pingPong, i;
	markFragment_t	*mf;

	// chop the surface by all the bounding planes of the to be projected polygon
	pingPong = 0;

	for ( i = 0 ; i < numPlanes ; i++ ) {

		pingPong ^= R_ChopPolyBehindPlane( numClipPoints, clipPoints[pingPong],
		                                    &numClipPoints, clipPoints[!pingPong],
		                                    normals[i], dists[i], 0.5 );
		if ( numClipPoints == 0 ) {
			break;
		}
	}
	// completely clipped away?
	if ( numClipPoints == 0 ) {
		return;
	}

	// add this fragment to the returned list
	if ( numClipPoints + (*returnedPoints) > maxPoints ) {
		return;	// not enough space for this polygon
	}
	/*
	// all the clip points should be within the bounding box
	for ( i = 0 ; i < numClipPoints ; i++ ) {
		int j;
		for ( j = 0 ; j < 3 ; j++ ) {
			if (clipPoints[pingPong][i][j] < mins[j] - 0.5) break;
			if (clipPoints[pingPong][i][j] > maxs[j] + 0.5) break;
		}
		if (j < 3) break;
	}
	if (i < numClipPoints) return;
	*/

	mf = fragmentBuffer + (*returnedFragments);
	mf->firstPoint = (*returnedPoints);
	mf->numPoints = numClipPoints;
	mf->dist = DotProduct( clipPoints[pingPong][0], normal );
	VectorCopy( normal, mf->normal );
	memcpy( pointBuffer + (*returnedPoints) * 3, clipPoints[pingPong], numClipPoints * sizeof(vec3_t) );

	(*returnedPoints) += numClipPoints;
	(*returnedFragments)++;
}

/*
=================
R_MarkFragments

=================
*/
static int R_ProjectFragments( int numPoints, const vec3_t *points, const vec3_t projection,
				   int maxPoints, vec3_t pointBuffer, int maxFragments, markFragment_t *fragmentBuffer,
				   int coarse ) {
	int				numsurfaces, numPlanes;
	int				i, j, k, m, n;
	surfaceType_t	*surfaces[64];
	vec3_t			mins, maxs;
	int				returnedFragments;
	int				returnedPoints;
	vec3_t			normals[MAX_VERTS_ON_POLY+2];
	float			dists[MAX_VERTS_ON_POLY+2];
	vec3_t			clipPoints[2][MAX_VERTS_ON_POLY];
	int				numClipPoints;
	float			*v;
	srfSurfaceFace_t *surf;
	srfGridMesh_t	*cv;
	drawVert_t		*dv;
	vec3_t			normal;
	vec3_t			projectionDir;
	vec3_t			v1, v2;
	int				*indexes;

	//increment view count for double check prevention
	tr.viewCount++;

#ifdef ALICE_VITA
	// Also guard direct renderer callers. The verification build lets
	// the same zero vector reach the unmodified reference projection.
	if ( coarse && projection[0] == 0 && projection[1] == 0 && projection[2] == 0 )
		return 0;
#endif

	//
	VectorNormalize2( projection, projectionDir );
	// find all the brushes that are to be considered
	ClearBounds( mins, maxs );
	for ( i = 0 ; i < numPoints ; i++ ) {
		vec3_t	temp;

		AddPointToBounds( points[i], mins, maxs );
		VectorAdd( points[i], projection, temp );
		AddPointToBounds( temp, mins, maxs );
		// make sure we get all the leafs (also the one(s) in front of the hit surface)
		VectorMA( points[i], -20, projectionDir, temp );
		AddPointToBounds( temp, mins, maxs );
	}

	if (numPoints > MAX_VERTS_ON_POLY) numPoints = MAX_VERTS_ON_POLY;
	// create the bounding planes for the to be projected polygon
	for ( i = 0 ; i < numPoints ; i++ ) {
		VectorSubtract(points[(i+1)%numPoints], points[i], v1);
		VectorAdd(points[i], projection, v2);
		VectorSubtract(points[i], v2, v2);
		CrossProduct(v1, v2, normals[i]);
		VectorNormalize(normals[i]);
		dists[i] = DotProduct(normals[i], points[i]);
	}
	// add near and far clipping planes for projection
	VectorCopy(projectionDir, normals[numPoints]);
	dists[numPoints] = DotProduct(normals[numPoints], points[0]) - 32;
	VectorCopy(projectionDir, normals[numPoints+1]);
	VectorInverse(normals[numPoints+1]);
	dists[numPoints+1] = DotProduct(normals[numPoints+1], points[0]) - 20;
	numPlanes = numPoints + 2;
#ifdef ALICE_VITA
	coarse = coarse && numPoints == 4;
	for ( int p = 0; coarse && p < 6; ++p )
		coarse = DotProduct( normals[p], normals[p] ) < 1.01f;
#endif

	numsurfaces = 0;
	R_BoxSurfaces_r(tr.world->nodes, mins, maxs, surfaces, 64, &numsurfaces, projectionDir);
	//assert(numsurfaces <= 64);
	//assert(numsurfaces != 64);

	returnedPoints = 0;
	returnedFragments = 0;

	for ( i = 0 ; i < numsurfaces ; i++ ) {

		if (*surfaces[i] == SF_GRID) {

			cv = (srfGridMesh_t *) surfaces[i];
#ifdef ALICE_VITA
			int visible = coarse ? R_MarkBounds( cv->meshBounds, projectionDir, normals, dists ) : 0;
			if ( visible < 0 ) continue;
			byte codes[2][MAX_GRID_SIZE];
			int rows = visible && cv->width <= MAX_GRID_SIZE && cv->height > 1;
			if ( rows ) R_MarkRow( codes[0], cv->verts, cv->width, projectionDir, normals, dists );
#endif
			for ( m = 0 ; m < cv->height - 1 ; m++ ) {
#ifdef ALICE_VITA
				byte *a = codes[m & 1], *b = codes[(m + 1) & 1];
				if ( rows ) R_MarkRow( b, cv->verts + (m+1)*cv->width, cv->width, projectionDir, normals, dists );
#endif
				for ( n = 0 ; n < cv->width - 1 ; n++ ) {
#ifdef ALICE_VITA
					if ( rows && (a[n] & a[n+1] & b[n] & b[n+1]) ) continue;
#endif
					// We triangulate the grid and chop all triangles within
					// the bounding planes of the to be projected polygon.
					// LOD is not taken into account, not such a big deal though.
					//
					// It's probably much nicer to chop the grid itself and deal
					// with this grid as a normal SF_GRID surface so LOD will
					// be applied. However the LOD of that chopped grid must
					// be synced with the LOD of the original curve.
					// One way to do this; the chopped grid shares vertices with
					// the original curve. When LOD is applied to the original
					// curve the unused vertices are flagged. Now the chopped curve
					// should skip the flagged vertices. This still leaves the
					// problems with the vertices at the chopped grid edges.
					//
					// To avoid issues when LOD applied to "hollow curves" (like
					// the ones around many jump pads) we now just add a 2 unit
					// offset to the triangle vertices.
					// The offset is added in the vertex normal vector direction
					// so all triangles will still fit together.
					// The 2 unit offset should avoid pretty much all LOD problems.

					numClipPoints = 3;

					dv = cv->verts + m * cv->width + n;

					VectorCopy(dv[0].xyz, clipPoints[0][0]);
					VectorMA(clipPoints[0][0], -MARKER_OFFSET, projectionDir, clipPoints[0][0]);
					VectorCopy(dv[cv->width].xyz, clipPoints[0][1]);
					VectorMA(clipPoints[0][1], -MARKER_OFFSET, projectionDir, clipPoints[0][1]);
					VectorCopy(dv[1].xyz, clipPoints[0][2]);
					VectorMA(clipPoints[0][2], -MARKER_OFFSET, projectionDir, clipPoints[0][2]);
					// check the normal of this triangle
					VectorSubtract(clipPoints[0][0], clipPoints[0][1], v1);
					VectorSubtract(clipPoints[0][2], clipPoints[0][1], v2);
					CrossProduct(v1, v2, normal);
					VectorMA(dv[cv->width+1].xyz, -MARKER_OFFSET, projectionDir, v1);
					if (VectorNormalize(normal) && fabs(DotProduct(v1, normal) - DotProduct(clipPoints[0][0], normal)) < 0.1) {
						VectorCopy(clipPoints[0][2], clipPoints[0][3]);
						VectorCopy(v1, clipPoints[0][2]);
						numClipPoints = 4;
					}
					if (DotProduct(normal, projectionDir) < -0.1) {
						// add the fragments of this triangle
						R_AddMarkFragments(numClipPoints, clipPoints,
										   numPlanes, normals, dists,
										   maxPoints, pointBuffer,
										   maxFragments, fragmentBuffer,
										   &returnedPoints, &returnedFragments, mins, maxs, normal);

						if ( returnedFragments == maxFragments ) {
							return returnedFragments;	// not enough space for more fragments
						}
					}

					if (numClipPoints == 4) {
						continue;
					}

					VectorCopy(dv[1].xyz, clipPoints[0][0]);
					VectorMA(clipPoints[0][0], -MARKER_OFFSET, projectionDir, clipPoints[0][0]);
					VectorCopy(dv[cv->width].xyz, clipPoints[0][1]);
					VectorMA(clipPoints[0][1], -MARKER_OFFSET, projectionDir, clipPoints[0][1]);
					VectorCopy(dv[cv->width+1].xyz, clipPoints[0][2]);
					VectorMA(clipPoints[0][2], -MARKER_OFFSET, projectionDir, clipPoints[0][2]);
					// check the normal of this triangle
					VectorSubtract(clipPoints[0][0], clipPoints[0][1], v1);
					VectorSubtract(clipPoints[0][2], clipPoints[0][1], v2);
					CrossProduct(v1, v2, normal);
					VectorNormalize(normal);
					if (DotProduct(normal, projectionDir) < -0.05) {
						// add the fragments of this triangle
						R_AddMarkFragments(numClipPoints, clipPoints,
										   numPlanes, normals, dists,
										   maxPoints, pointBuffer,
										   maxFragments, fragmentBuffer,
										   &returnedPoints, &returnedFragments, mins, maxs, normal);

						if ( returnedFragments == maxFragments ) {
							return returnedFragments;	// not enough space for more fragments
						}
					}
				}
			}
		}
		else if (*surfaces[i] == SF_FACE) {

			surf = ( srfSurfaceFace_t * ) surfaces[i];
#ifdef ALICE_VITA
			if ( coarse && R_MarkBounds( surf->bounds, projectionDir, normals, dists ) < 0 ) continue;
#endif
			// check the normal of this face
			if (DotProduct(surf->plane.normal, projectionDir) > -0.5) {
				continue;
			}

			/*
			VectorSubtract(clipPoints[0][0], clipPoints[0][1], v1);
			VectorSubtract(clipPoints[0][2], clipPoints[0][1], v2);
			CrossProduct(v1, v2, normal);
			VectorNormalize(normal);
			if (DotProduct(normal, projectionDir) > -0.5) continue;
			*/
			indexes = (int *)( (byte *)surf + surf->ofsIndices );
			for ( k = 0 ; k < surf->numIndices ; k += 3 ) {
				for ( j = 0 ; j < 3 ; j++ ) {
					v = surf->points[0] + VERTEXSIZE * indexes[k+j];;
					VectorMA( v, -MARKER_OFFSET, projectionDir, clipPoints[0][j] );
				}
				// add the fragments of this face
				R_AddMarkFragments( 3 , clipPoints,
								   numPlanes, normals, dists,
								   maxPoints, pointBuffer,
								   maxFragments, fragmentBuffer,
								   &returnedPoints, &returnedFragments, mins, maxs, surf->plane.normal);
				if ( returnedFragments == maxFragments ) {
					return returnedFragments;	// not enough space for more fragments
				}
			}
			continue;
		}
		else {
			// ignore all other world surfaces
			// might be cool to also project polygons on a triangle soup
			// however this will probably create huge amounts of extra polys
			// even more than the projection onto curves
			continue;
		}
	}
	return returnedFragments;
}

#ifdef ALICE_VITA
static int R_ReuseProjection( const vec3_t *points, const vec3_t projection,
                              vec3_t pointBuffer, markFragment_t *fragmentBuffer ) {
	// The bytes include signed zeros. There is no spatial quantization.
	// This is the original 4-point / 1024-vertex / 128-fragment request.
	unsigned now = ++markMemo.now;
	for ( unsigned live = markMemo.occupied; live; live &= live - 1 ) {
		unsigned i = __builtin_ctz( live );
		markKey_t *key = &markMemo.key[i];
		if ( key->corners[0][0] != points[0][0] ||
		     key->corners[0][1] != points[0][1] ||
		     memcmp( key->corners, points, sizeof(key->corners) ) ||
		     memcmp( key->projection, projection, sizeof(key->projection) ) )
			continue;
		markArrays_t data = R_MarkArrays( i );
		key->last = now;
		// Preserve every stamp R_BoxSurfaces_r would have touched. This
		// includes rejected surfaces and respects its 64-surface cutoff.
		tr.viewCount++;
		for ( int j = 0; j < key->touched; ++j )
			tr.world->surfaces[data.surfaces[j]].viewCount = tr.viewCount;
		for ( int j = 0; j < key->fragments; ++j )
			memcpy( &fragmentBuffer[j], &data.fragments[j], offsetof(markFragment_t, entityNum) );
		if ( key->points )
			memcpy( pointBuffer, data.points, key->points * sizeof(vec3_t) );
		return key->fragments;
	}

	markMemo.touched = 0;
	int count = R_ProjectFragments( 4, points, projection, 1024, pointBuffer, 128, fragmentBuffer, 1 );
	int touched = markMemo.touched;
	markMemo.touched = -1;
	int n = count ? fragmentBuffer[count - 1].firstPoint + fragmentBuffer[count - 1].numPoints : 0;
	if ( touched > STAMP_SURFS || count > 36 || n > 128 ) return count;

	// Keep small and large results separate. Uncacheable projections
	// execute normally and do not evict stationary shadows.
	int small = touched <= 128 && count <= 4 && n <= 16;
	unsigned begin = small ? 0 : STAMP_SMALL;
	unsigned end = begin + (small ? STAMP_SMALL : STAMP_WIDE);
	unsigned idx = begin;
	for ( unsigned i = begin; i < end; ++i ) {
		if ( !(markMemo.occupied & (1u << i)) ) {
			idx = i;
			break;
		}
		if ( now - markMemo.key[i].last > now - markMemo.key[idx].last ) idx = i;
	}
	markKey_t *key = &markMemo.key[idx];
	markArrays_t data = R_MarkArrays( idx );
	memcpy( key->corners, points, sizeof(key->corners) );
	memcpy( key->projection, projection, sizeof(key->projection) );
	key->last = now;
	key->fragments = count;
	key->points = n;
	key->touched = touched;
	if ( touched )
		memcpy( data.surfaces, markMemo.pending, touched * sizeof(*data.surfaces) );
	for ( int j = 0; j < count; ++j )
		memcpy( &data.fragments[j], &fragmentBuffer[j], offsetof(markFragment_t, entityNum) );
	if ( n )
		memcpy( data.points, pointBuffer, n * sizeof(vec3_t) );
	markMemo.occupied |= 1u << idx;
	return count;
}
#endif

int R_MarkFragments( int numPoints, const vec3_t *points, const vec3_t projection,
                     int maxPoints, vec3_t pointBuffer, int maxFragments, markFragment_t *fragmentBuffer ) {
	int result;
#ifdef ALICE_VITA
	if ( numPoints == 4 && maxPoints == 1024 && maxFragments == 128 &&
	     tr.world && (unsigned)tr.world->numsurfaces <= 65536u ) {
		result = R_ReuseProjection( points, projection, pointBuffer, fragmentBuffer );
	} else
#endif
		result = R_ProjectFragments( numPoints, points, projection, maxPoints, pointBuffer,
		                             maxFragments, fragmentBuffer, 1 );
#ifdef ALICE_VITA_VERIFY_MARKS
	static vec3_t original[1024];
	static markFragment_t reference[128];
	static unsigned tests;
	if ( maxPoints <= 1024 && maxFragments <= 128 ) {
		int count = R_ProjectFragments( numPoints, points, projection, maxPoints, original[0],
		                                maxFragments, reference, 0 );
		if ( count != result ) ri.Error( ERR_FATAL, "Mark count changed %d/%d", result, count );
		for ( int i = 0; i < count; ++i ) {
			// R_AddMarkFragments does not initialize entityNum.
			if ( memcmp( &reference[i], &fragmentBuffer[i], offsetof(markFragment_t, entityNum) ) ||
			     memcmp( original[reference[i].firstPoint], pointBuffer + 3*reference[i].firstPoint,
			             reference[i].numPoints * sizeof(vec3_t) ) )
				ri.Error( ERR_FATAL, "Mark projection changed at %d/%d", i, count );
		}
		if ( (++tests & 2047) == 0 ) ri.Printf( PRINT_ALL, "MARK VERIFY %u equal\n", tests );
	}
#endif
	return result;
}
