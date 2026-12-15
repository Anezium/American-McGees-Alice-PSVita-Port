#include "cm_local.h"
#include "server.h"
#include "client.h"

#define MAX_VERTS_ON_POLY		16

#define	SIDE_FRONT	0
#define	SIDE_BACK	1
#define	SIDE_ON		2
static void CM_ChopPolyBehindPlane( int numInPoints, vec3_t inPoints[MAX_VERTS_ON_POLY],
									int *numOutPoints, vec3_t outPoints[MAX_VERTS_ON_POLY],
							vec3_t normal, vec_t dist, vec_t epsilon) {
	float		dists[MAX_VERTS_ON_POLY+4];
	int			sides[MAX_VERTS_ON_POLY+4];
	int			counts[3];
	float		dot;
	int			i, j;
	float		*p1, *p2, *clip;
	float		d;

	// don't clip if it might overflow
	if ( numInPoints >= MAX_VERTS_ON_POLY - 2 ) {
		*numOutPoints = 0;
		return;
	}

	counts[0] = counts[1] = counts[2] = 0;

	// determine sides for each point
	for ( i = 0 ; i < numInPoints ; i++ ) {
		dot = DotProduct( inPoints[i], normal );
		dot -= dist;
		dists[i] = dot;
		if ( dot > epsilon ) {
			sides[i] = SIDE_FRONT;
		} else if ( dot < -epsilon ) {
			sides[i] = SIDE_BACK;
		} else {
			sides[i] = SIDE_ON;
		}
		counts[sides[i]]++;
	}
	sides[i] = sides[0];
	dists[i] = dists[0];

	*numOutPoints = 0;

	if ( !counts[0] ) {
		return;
	}
	if ( !counts[1] ) {
		*numOutPoints = numInPoints;
		memcpy( outPoints, inPoints, numInPoints * sizeof(vec3_t) );
		return;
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
		p2 = inPoints[ (i+1) % numInPoints ];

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
}

#ifdef ALICE_VITA
// Only remember projections that added nothing on one inline BSP model.
// Its brushes and side flags stay fixed until CM_LoadMap. Never retain the
// live entity list, world fragments, any output, or the temporary box.
enum { MARK_SLOTS = 16 };
typedef struct {
	int model, entity, maxPoints, maxFragments;
	vec3_t corners[4], origin, axis[3], direction;
	float radius;
} markQuery_t;

_Static_assert( sizeof(markQuery_t) == 4 * sizeof(int) + 28 * sizeof(float),
                "mark keys must not contain padding" );

static markQuery_t markMisses[MARK_SLOTS];
static unsigned markCursor;

void CM_ClearModelMarks( void ) {
	for ( int i = 0; i < MARK_SLOTS; ++i ) markMisses[i].model = 0;
	markCursor = 0;
}

static int CM_EmptyModelMark( const markQuery_t *query ) {
	for ( unsigned i = 0; i < MARK_SLOTS; ++i ) {
		const markQuery_t *entry = &markMisses[(markCursor - 1 - i) % MARK_SLOTS];
		if ( entry->model != query->model || entry->entity != query->entity ||
		     memcmp( entry, query, sizeof(*query) ) ) continue;
		return 1;
	}
	return 0;
}
#endif

int CM_MarkFragments( int numPoints, const vec3_t *points, const vec3_t projection,
					int maxPoints, vec3_t pointBuffer,
					int maxFragments, markFragment_t *fragmentBuffer ) {
	int				numFragments;
	int				returnedPoints;
	float			radius;
	vec3_t			projectionDir;
	vec3_t			mins, maxs;
	vec3_t			v, w;
	int				entityList[30];
	int				numEntities;
	gentity_t		*ent;
	cmodel_t		*cmod;
	cLeaf_t			*leaf;
	vec3_t			origin, angles;
	vec3_t			axis[3];
	cbrush_t		*brush;
	cplane_t		planes[30];
	vec3_t			normal;
	float			dot, d, dist;
	vec3_t			clipPoints[2][MAX_VERTS_ON_POLY];
	int				numClipPoints, pingPong;
	int				i, j, k, l, m, n;
	markFragment_t	*mf;

	returnedPoints = 0;
	numFragments = re.MarkFragments( numPoints, points, projection, maxPoints, pointBuffer, maxFragments, fragmentBuffer );
	for ( i = 0 ; i < numFragments ; i++ ) {
		fragmentBuffer[i].entityNum = ENTITYNUM_WORLD;
	}
	if ( numFragments == maxFragments ) {
		return numFragments;
	}
	if ( numFragments ) {
		returnedPoints = fragmentBuffer[ numFragments - 1 ].firstPoint + fragmentBuffer[ numFragments - 1 ].numPoints;
	}

	radius = VectorNormalize2( projection, projectionDir ) + 16;

	ClearBounds( mins, maxs );
	for ( i = 0 ; i < numPoints ; i++ ) {
		vec3_t	temp;

		AddPointToBounds( points[i], mins, maxs );
		VectorAdd( points[i], projection, temp );
		AddPointToBounds( temp, mins, maxs );
	}

	numEntities = SV_AreaEntities( mins, maxs, entityList, 30 );
	for ( j = 0 ; j < numEntities ; j++ ) {
		ent = SV_GentityNum( entityList[j] );
		if ( ent->contents && ent->bmodel && !( ent->svflags & SVF_NOCLIENT ) && !( ent->s.renderfx & RF_DONTDRAW ) ) {
			clipHandle_t handle = SV_ClipHandleForEntity( ent );
			cmod = CM_ClipHandleToModel( handle );
			leaf = &cmod->leaf;
			cge->CG_GetInterpState( ent->s.number, origin, angles );
			AnglesToAxis( angles, axis );
#ifdef ALICE_VITA
			markQuery_t query;
			int firstFragment = numFragments;
			int cacheable = numPoints == 4 && handle > 0 && handle < cm.numSubModels &&
			                handle != BOX_MODEL_HANDLE && leaf->numLeafBrushes >= 2;
			if ( cacheable ) {
				query.model = handle;
				query.entity = ent->s.number;
				query.maxPoints = maxPoints;
				query.maxFragments = maxFragments;
				memcpy( query.origin, origin, sizeof(origin) );
				memcpy( query.axis, axis, sizeof(axis) );
				memcpy( query.direction, projectionDir, sizeof(projectionDir) );
				memcpy( query.corners, points, sizeof(query.corners) );
				query.radius = radius;
				if ( CM_EmptyModelMark( &query ) ) continue;
			}
#endif

			for ( k = 0 ; k < leaf->numLeafBrushes ; k++ ) {
				brush = &cm.brushes[ cm.leafbrushes[ leaf->firstLeafBrush + k ] ];
				if ( brush->numsides > 30 ) {
					continue;
				}

				for ( l = 0 ; l < brush->numsides ; l++ ) {
					MatrixTransformVector( brush->sides[l].plane->normal, axis, v );
					VectorCopy( v, planes[l].normal );
					v[0] = brush->sides[l].plane->normal[0] * brush->sides[l].plane->dist;
					v[1] = brush->sides[l].plane->normal[1] * brush->sides[l].plane->dist;
					v[2] = brush->sides[l].plane->normal[2] * brush->sides[l].plane->dist;
					MatrixTransformVector( v, axis, w );
					v[0] = w[0] + origin[0];
					v[1] = w[1] + origin[1];
					v[2] = w[2] + origin[2];
					planes[l].dist = ( planes[l].normal[0] * v[0] ) + ( ( planes[l].normal[1] * v[1] ) ) + ( planes[l].normal[2] * v[2] );
				}

				for ( l = 0 ; l < brush->numsides ; l++ ) {
					if ( brush->sides[l].surfaceFlags & ( SURF_NOIMPACT | SURF_NOMARKS | SURF_NONSOLID ) ) {
						continue;
					}

					dot = DotProduct( planes[l].normal, projectionDir );
					if ( dot > -0.3 ) {
						continue;
					}

					for ( m = 0 ; m < numPoints ; m++ ) {
						dist = DotProduct( planes[l].normal, points[m] ) - planes[l].dist;
						d = -dist / dot - 1.0;
						if ( d > radius || d < -radius ) {
							break;
						}
						clipPoints[0][m][0] = points[m][0] + d * projectionDir[0];
						clipPoints[0][m][1] = points[m][1] + d * projectionDir[1];
						clipPoints[0][m][2] = points[m][2] + d * projectionDir[2];
					}
					if ( m != numPoints ) {
						continue;
					}

					numClipPoints = numPoints;
					pingPong = 0;
					for ( n = 0 ; n < brush->numsides ; n++ ) {
						if ( n == l ) {
							continue;
						}
						VectorSubtract( vec3_origin, planes[n].normal, normal );
						dist = -planes[n].dist;
						CM_ChopPolyBehindPlane( numClipPoints, clipPoints[pingPong],
							&numClipPoints, clipPoints[!pingPong],
							normal, dist, 1.3 );
						pingPong ^= 1;
						if ( numClipPoints == 0 ) {
							break;
						}
					}

					if ( numClipPoints ) {
						if ( returnedPoints + numClipPoints > maxPoints ) {
							return numFragments;
						}
						mf = fragmentBuffer + numFragments;
						mf->firstPoint = returnedPoints;
						mf->numPoints = numClipPoints;
						mf->dist = planes[l].dist;
						mf->entityNum = ent->s.number;
						VectorCopy( planes[l].normal, mf->normal );
						memcpy( pointBuffer + returnedPoints * 3, clipPoints[pingPong], numClipPoints * sizeof(vec3_t) );
						returnedPoints += numClipPoints;
						numFragments++;
						if ( numFragments == maxFragments ) {
							return numFragments;
						}
					}
				}
			}
#ifdef ALICE_VITA
			// Both overflow exits return above, before publication.
			if ( cacheable && firstFragment == numFragments )
				markMisses[markCursor++ % MARK_SLOTS] = query;
#endif
		}
	}

	return numFragments;
}
