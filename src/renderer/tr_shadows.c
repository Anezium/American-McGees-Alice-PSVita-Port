#include "tr_local.h"
#include "cm_polylib.h"

/*

  for a projection shadow:

  point[x] += light vector * ( z - shadow plane )
  point[y] +=
  point[z] = shadow plane

  1 0 light[x] / light[z]

*/

typedef struct {
	int		i2;
	int		facing;
} edgeDef_t;

#define	MAX_EDGE_DEFS	32

static	edgeDef_t	edgeDefs[ SHADER_MAX_VERTEXES ][ MAX_EDGE_DEFS ];
static	int			numEdgeDefs[ SHADER_MAX_VERTEXES ];
static	int			facing[SHADER_MAX_INDEXES/3];

void R_AddEdgeDef( int i1, int i2, int facing ) {
	int		c;

	c = numEdgeDefs[ i1 ];
	if ( c == MAX_EDGE_DEFS ) {
		return;		// overflow
	}
	edgeDefs[ i1 ][ c ].i2 = i2;
	edgeDefs[ i1 ][ c ].facing = facing;

	numEdgeDefs[ i1 ]++;
}

void R_RenderShadowEdges( void ) {
	int		i;

#if 0
	int		numTris;

	// dumb way -- render every triangle's edges
	numTris = tess.numIndexes / 3;

	for ( i = 0 ; i < numTris ; i++ ) {
		int		i1, i2, i3;

		if ( !facing[i] ) {
			continue;
		}

		i1 = tess.indexes[ i*3 + 0 ];
		i2 = tess.indexes[ i*3 + 1 ];
		i3 = tess.indexes[ i*3 + 2 ];

		qglBegin( GL_TRIANGLE_STRIP );
		qglVertex3fv( tess.xyz[ i1 ] );
		qglVertex3fv( tess.xyz[ i1 + tess.numVertexes ] );
		qglVertex3fv( tess.xyz[ i2 ] );
		qglVertex3fv( tess.xyz[ i2 + tess.numVertexes ] );
		qglVertex3fv( tess.xyz[ i3 ] );
		qglVertex3fv( tess.xyz[ i3 + tess.numVertexes ] );
		qglVertex3fv( tess.xyz[ i1 ] );
		qglVertex3fv( tess.xyz[ i1 + tess.numVertexes ] );
		qglEnd();
	}
#else
	int		c, c2;
	int		j, k;
	int		i2;
	int		c_edges, c_rejected;
	int		hit[2];

	// an edge is NOT a silhouette edge if its face doesn't face the light,
	// or if it has a reverse paired edge that also faces the light.
	// A well behaved polyhedron would have exactly two faces for each edge,
	// but lots of models have dangling edges or overfanned edges
	c_edges = 0;
	c_rejected = 0;

	for ( i = 0 ; i < tess.numVertexes ; i++ ) {
		c = numEdgeDefs[ i ];
		for ( j = 0 ; j < c ; j++ ) {
			if ( !edgeDefs[ i ][ j ].facing ) {
				continue;
			}

			hit[0] = 0;
			hit[1] = 0;

			i2 = edgeDefs[ i ][ j ].i2;
			c2 = numEdgeDefs[ i2 ];
			for ( k = 0 ; k < c2 ; k++ ) {
				if ( edgeDefs[ i2 ][ k ].i2 == i ) {
					hit[ edgeDefs[ i2 ][ k ].facing ]++;
				}
			}

			// if it doesn't share the edge with another front facing
			// triangle, it is a sil edge
			if ( hit[ 1 ] == 0 ) {
				qglVertex3fv( tess.xyz[ i ] );
				qglVertex3fv( tess.xyz[ i + tess.numVertexes ] );
				qglVertex3fv( tess.xyz[ i2 ] );
				qglVertex3fv( tess.xyz[ i + tess.numVertexes ] );
				qglVertex3fv( tess.xyz[ i2 + tess.numVertexes ] );
				qglVertex3fv( tess.xyz[ i2 ] );
				c_edges++;
			} else {
				c_rejected++;
			}
		}
	}
#endif
}

/*
=================
RB_ShadowTessEnd

triangleFromEdge[ v1 ][ v2 ]


  set triangle from edge( v1, v2, tri )
  if ( facing[ triangleFromEdge[ v1 ][ v2 ] ] && !facing[ triangleFromEdge[ v2 ][ v1 ] ) {
  }
=================
*/
void RB_ShadowTessEnd( void ) {
	int		i;
	int		numTris;
	vec3_t	lightDir;

	// we can only do this if we have enough space in the vertex buffers
	if ( tess.numVertexes >= SHADER_MAX_VERTEXES / 2 ) {
		return;
	}

	if ( glConfig.stencilBits < 4 ) {
		return;
	}

	VectorCopy( backEnd.currentEntity->lightDir, lightDir );

	// project vertexes away from light direction
	for ( i = 0 ; i < tess.numVertexes ; i++ ) {
		VectorMA( tess.xyz[i], -20, lightDir, tess.xyz[i+tess.numVertexes] );
	}

	// decide which triangles face the light
	memset( numEdgeDefs, 0, 4 * tess.numVertexes );

	numTris = tess.numIndexes / 3;
	for ( i = 0 ; i < numTris ; i++ ) {
		int		i1, i2, i3;
		vec3_t	d1, d2, normal;
		float	*v1, *v2, *v3;
		float	d;

		i1 = tess.indexes[ i*3 + 0 ];
		i2 = tess.indexes[ i*3 + 1 ];
		i3 = tess.indexes[ i*3 + 2 ];

		v1 = tess.xyz[ i1 ];
		v2 = tess.xyz[ i2 ];
		v3 = tess.xyz[ i3 ];

		VectorSubtract( v2, v1, d1 );
		VectorSubtract( v3, v1, d2 );
		CrossProduct( d1, d2, normal );

		d = DotProduct( normal, lightDir );
		if ( d > 0 ) {
			facing[ i ] = 1;
		} else {
			facing[ i ] = 0;
		}

		// create the edges
		R_AddEdgeDef( i1, i2, facing[ i ] );
		R_AddEdgeDef( i2, i3, facing[ i ] );
		R_AddEdgeDef( i3, i1, facing[ i ] );
	}

	// draw the silhouette edges

	GL_Bind( tr.whiteImage );
	qglEnable( GL_CULL_FACE );
	GL_State( GLS_SRCBLEND_ONE | GLS_DSTBLEND_ZERO );
	qglColor3f( 0.2f, 0.2f, 0.2f );

	// don't write to the color buffer
	qglColorMask( GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE );

	qglEnable( GL_STENCIL_TEST );
	qglStencilFunc( GL_ALWAYS, 1, 255 );

	// mirrors have the culling order reversed
	if ( backEnd.viewParms.isMirror ) {
		qglCullFace( GL_FRONT );
		qglStencilOp( GL_KEEP, GL_KEEP, GL_INCR );

		qglBegin( GL_TRIANGLES );
		R_RenderShadowEdges();
		qglEnd();

		qglCullFace( GL_BACK );
		qglStencilOp( GL_KEEP, GL_KEEP, GL_DECR );

		qglBegin( GL_TRIANGLES );
		R_RenderShadowEdges();
		qglEnd();
	} else {
		qglCullFace( GL_BACK );
		qglStencilOp( GL_KEEP, GL_KEEP, GL_INCR );

		qglBegin( GL_TRIANGLES );
		R_RenderShadowEdges();
		qglEnd();

		qglCullFace( GL_FRONT );
		qglStencilOp( GL_KEEP, GL_KEEP, GL_DECR );

		qglBegin( GL_TRIANGLES );
		R_RenderShadowEdges();
		qglEnd();
	}


	// reenable writing to the color buffer
	qglColorMask( GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE );
}


/*
=================
RB_ShadowFinish

Darken everything that is is a shadow volume.
We have to delay this until everything has been shadowed,
because otherwise shadows from different body parts would
overlap and double darken.
=================
*/
void RB_ShadowFinish( void ) {
	if ( r_shadows->integer != 2 ) {
		return;
	}
	if ( glConfig.stencilBits < 4 ) {
		return;
	}
	qglEnable( GL_STENCIL_TEST );
	qglStencilFunc( GL_NOTEQUAL, 0, 255 );

	qglDisable (GL_CLIP_PLANE0);
	qglDisable (GL_CULL_FACE);

	GL_Bind( tr.whiteImage );

    qglLoadIdentity ();

	qglColor3f( 0.6f, 0.6f, 0.6f );
	GL_State( GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ZERO );

//	qglColor3f( 1, 0, 0 );
//	GL_State( GLS_DEPTHMASK_TRUE | GLS_SRCBLEND_ONE | GLS_DSTBLEND_ZERO );

	qglBegin( GL_QUADS );
	qglVertex3f( -100, 100, -10 );
	qglVertex3f( 100, 100, -10 );
	qglVertex3f( 100, -100, -10 );
	qglVertex3f( -100, -100, -10 );
	qglEnd ();

	qglColor4f(1,1,1,1);
	qglDisable( GL_STENCIL_TEST );

	if ( backEnd.viewParms.isPortal ) {
		qglEnable (GL_CLIP_PLANE0);
	}
}


#define	MAX_MARK_FRAGMENTS	128
#define	MAX_MARK_POINTS		384

typedef struct {
	vec3_t	xyz;
	int		inside;
} PS_shadowVert_t;

typedef struct {
	int		index[ 3 ];
	int		facing;
	int		numVerts;
	int		numInside;
	int		covered;
} PS_shadowTri_t;

typedef struct {
	vec3_t	points[ 15 ];
	int		numPoints;
	vec3_t	normal;
	float	dist;
} PS_plane_t;

PS_shadowVert_t	shadowVerts[ SHADER_MAX_VERTEXES ];
PS_shadowTri_t	shadowTris[ SHADER_MAX_INDEXES / 3 ];
int				usedVerts[ SHADER_MAX_VERTEXES ];
PS_plane_t		psPlanes[ MAX_MARK_FRAGMENTS ];
int				shadowTriNum = 0;
int				shadowVertNum = 0;
int				planeNum = 0;

static void RB_CalcShadowImpactPolys( const vec3_t origin, const vec3_t dir, float orientation, float radius ) {
	vec3_t			axis[3];
	vec3_t			originalPoints[4];
	int				i, j;
	int				numFragments;
	markFragment_t	markFragments[MAX_MARK_FRAGMENTS], *mf;
	vec3_t			markPoints[MAX_MARK_POINTS];
	vec3_t			projection;

	// create the texture axis
	if ( orientation ) {
		VectorNormalize2( dir, axis[0] );
		PerpendicularVector( axis[1], axis[0] );
		RotatePointAroundVector( axis[2], axis[0], axis[1], orientation );
		CrossProduct( axis[0], axis[2], axis[1] );
	} else {
		vec3_t angles;
		vec3_t tmp;

		VectorNormalize2( dir, axis[0] );
		VectorCopy( dir, tmp );
		tmp[0] = -tmp[0];
		tmp[1] = -tmp[1];
		vectoangles( tmp, angles );
		AnglesToAxis( angles, axis );
		VectorScale( axis[2], -1, axis[2] );
	}

	// create the full polygon
	for ( i = 0 ; i < 3 ; i++ ) {
		originalPoints[0][i] = origin[i] - radius * axis[1][i] - radius * axis[2][i];
		originalPoints[1][i] = origin[i] + radius * axis[1][i] - radius * axis[2][i];
		originalPoints[2][i] = origin[i] + radius * axis[1][i] + radius * axis[2][i];
		originalPoints[3][i] = origin[i] - radius * axis[1][i] + radius * axis[2][i];
	}

	// get the fragments
	VectorScale( dir, -32, projection );

	numFragments = CM_MarkFragments( 4, (void *)originalPoints,
					projection, MAX_MARK_POINTS, markPoints[0],
					MAX_MARK_FRAGMENTS, markFragments );

	for ( i = 0, mf = markFragments ; i < numFragments ; mf++, i++ ) {
		for ( j = 0 ; j < mf->numPoints ; j++ ) {
			VectorCopy( markPoints[mf->firstPoint + j], psPlanes[i].points[j] );
		}
		psPlanes[i].numPoints = mf->numPoints;
		psPlanes[i].dist = mf->dist;
		VectorCopy( mf->normal, psPlanes[i].normal );
	}

	planeNum = numFragments;
}

qboolean PointInPoly( int npol, vec3_t *p, vec3_t pt, int axis )
{
	int			i, j;
	int			x, y;
	qboolean	c;

	c = qfalse;

	x = ( axis + 1 ) % 3;
	y = ( axis + 2 ) % 3;

	for ( i = 0, j = npol - 1 ; i < npol ; j = i++ )
	{
		if ( ( ( p[ i ][ y ] <= pt[ y ] && pt[ y ] < p[ j ][ y ] ) ||
			   ( p[ j ][ y ] <= pt[ y ] && pt[ y ] < p[ i ][ y ] ) ) &&
			 ( pt[ x ] < ( p[ j ][ x ] - p[ i ][ x ] ) * ( pt[ y ] - p[ i ][ y ] ) /
			   ( p[ j ][ y ] - p[ i ][ y ] ) + p[ i ][ x ] ) )
		{
			c = !c;
		}
	}

	return c;
}

/*
=================
RB_ProjectionShadowDeform

=================
*/
void RB_ProjectionShadowDeform( void ) {
	int				i, j, k;
	int				i1, i2, i3;
	int				best;
	int				base;
	int				counts[3];
	float			h;
	float			d;
	float			proj;
	float			dist;
	vec3_t			ground;
	float			groundDist;
	vec3_t			light;
	vec3_t			lightDir;
	vec3_t			origin;
	vec3_t			p1;
	vec3_t			p2;
	vec3_t			p3;
	vec3_t			pt;
	vec3_t			n;
	float			axis[3][3];
	trace_t			trace;
	PS_plane_t		tempPlane;
	winding_t		*w1;
	float			*xyz;

	shadowTriNum = 0;
	shadowVertNum = 0;
	planeNum = 0;
	counts[0] = 0;
	counts[1] = 0;
	counts[2] = 0;

	VectorSet( origin, 0, 0, 0 );
	VectorCopy( backEnd.currentEntity->e.origin, origin );

	VectorClear( trace.plane.normal );
	trace.plane.normal[2] = -1;
	VectorMA( origin, 300, trace.plane.normal, p1 );
	ri.GetSharedHandle()->clientTrace( &trace, origin, NULL, NULL, p1, 0, CONTENTS_SOLID | CONTENTS_PLAYERCLIP, qfalse, CLIP_ENTITIES | CLIP_BMODELS_ONLY, "RB_ProjectionShadowDeform" );

	RB_CalcShadowImpactPolys( trace.endpos, trace.plane.normal, backEnd.currentEntity->e.angles[ YAW ], 150 );

	TransposeMatrix( backEnd.or.axis, axis );

	for ( i = 0; i < planeNum; i++ ) {
		for ( j = 0; j < psPlanes[i].numPoints; j++ ) {
			VectorCopy( psPlanes[i].points[j], pt );
			VectorSubtract( pt, origin, pt );
			MatrixTransformVector( pt, axis, psPlanes[i].points[j] );
		}

		VectorCopy( psPlanes[i].normal, pt );
		MatrixTransformVector( pt, axis, psPlanes[i].normal );
		VectorNormalize( psPlanes[i].normal );
		psPlanes[i].dist = DotProduct( psPlanes[i].normal, psPlanes[i].points[0] );
	}

	VectorSet( ground, 0, 0, 1 );
	groundDist = 0;

	VectorCopy( backEnd.currentEntity->lightDir, lightDir );
	d = DotProduct( lightDir, ground );
	// don't let the shadows get too long or go negative
	if ( d < 0.5 ) {
		VectorMA( lightDir, (0.5 - d), ground, lightDir );
		d = DotProduct( lightDir, ground );
	}
	d = 1.0 / d;

	light[0] = lightDir[0] * d;
	light[1] = lightDir[1] * d;
	light[2] = lightDir[2] * d;

	xyz = ( float * ) tess.xyz;
	for ( i = 0; i < tess.numVertexes; xyz += 4, i++ ) {
		h = DotProduct( xyz, ground ) + groundDist;

		shadowVerts[i].xyz[0] = tess.xyz[i][0] - light[0] * h;
		shadowVerts[i].xyz[1] = tess.xyz[i][1] - light[1] * h;
		shadowVerts[i].xyz[2] = tess.xyz[i][2] - light[2] * h;
	}
	shadowVertNum = tess.numVertexes;

	for ( i = 0; i < tess.numIndexes; i += 3 ) {
		if ( DotProduct( lightDir, tess.normal[ tess.indexes[ i + 1 ] ] ) < -0.2 ) {
			continue;
		}
		shadowTris[shadowTriNum].index[0] = tess.indexes[i];
		shadowTris[shadowTriNum].index[1] = tess.indexes[i + 1];
		shadowTris[shadowTriNum].index[2] = tess.indexes[i + 2];
		shadowTris[shadowTriNum].numVerts = 3;
		shadowTris[shadowTriNum].numInside = 0;
		shadowTriNum++;
	}
	tess.numIndexes = 0;

	for ( i = 0; i < tess.numVertexes; i++ ) {
		usedVerts[i] = -1;
	}
	for ( i = 0; i < shadowTriNum; i++ ) {
		shadowTris[i].covered = 0;
	}

	for ( i = 0; i < planeNum - 1; i++ ) {
		VectorScale( psPlanes[i].normal, psPlanes[i].dist, p1 );
		best = i;
		for ( j = i + 1; j < planeNum; j++ ) {
			p2[2] = psPlanes[j].normal[2] * psPlanes[j].dist;
			if ( p2[2] > p1[2] ) {
				p1[2] = p2[2];
				best = j;
			}
		}
		tempPlane = psPlanes[i];
		psPlanes[i] = psPlanes[best];
		psPlanes[best] = tempPlane;
	}

	for ( i = 0; i < planeNum; i++ ) {
		for ( j = 0; j < shadowVertNum; j++ ) {
			shadowVerts[j].inside = PointInPoly( psPlanes[i].numPoints, psPlanes[i].points, shadowVerts[j].xyz, 2 );
		}

		for ( j = 0; j < shadowTriNum; j++ ) {
			if ( shadowTris[j].covered ) {
				continue;
			}

			i1 = shadowTris[j].index[0];
			i2 = shadowTris[j].index[1];
			i3 = shadowTris[j].index[2];
			shadowTris[j].numInside = shadowVerts[i1].inside + shadowVerts[i2].inside + shadowVerts[i3].inside;
			if ( !shadowTris[j].numInside ) {
				counts[1]++;
				continue;
			}

			if ( shadowTris[j].numInside == 3 ) {
				counts[2]++;
				if ( tess.numVertexes >= SHADER_MAX_VERTEXES - 3 ) {
					return;
				}
				if ( tess.numIndexes >= SHADER_MAX_INDEXES - 3 ) {
					return;
				}
				shadowTris[j].covered = 1;

				proj = DotProduct( shadowVerts[i1].xyz, psPlanes[i].normal ) - psPlanes[i].dist;
				proj = -proj;
				VectorMA( shadowVerts[i1].xyz, proj, psPlanes[i].normal, p1 );
				if ( usedVerts[i1] == -1 || usedVerts[i1] == i ) {
					VectorCopy( p1, tess.xyz[i1] );
					usedVerts[i1] = i;
					tess.indexes[tess.numIndexes++] = i1;
				} else {
					VectorCopy( p1, tess.xyz[tess.numVertexes] );
					tess.indexes[tess.numIndexes++] = tess.numVertexes++;
				}

				proj = DotProduct( shadowVerts[i2].xyz, psPlanes[i].normal ) - psPlanes[i].dist;
				proj = -proj;
				VectorMA( shadowVerts[i2].xyz, proj, psPlanes[i].normal, p2 );
				if ( usedVerts[i2] == -1 || usedVerts[i2] == i ) {
					VectorCopy( p2, tess.xyz[i2] );
					usedVerts[i2] = i;
					tess.indexes[tess.numIndexes++] = i2;
				} else {
					VectorCopy( p2, tess.xyz[tess.numVertexes] );
					tess.indexes[tess.numIndexes++] = tess.numVertexes++;
				}

				proj = DotProduct( shadowVerts[i3].xyz, psPlanes[i].normal ) - psPlanes[i].dist;
				proj = -proj;
				VectorMA( shadowVerts[i3].xyz, proj, psPlanes[i].normal, p3 );
				if ( usedVerts[i3] == -1 || usedVerts[i3] == i ) {
					VectorCopy( p3, tess.xyz[i3] );
					usedVerts[i3] = i;
					tess.indexes[tess.numIndexes++] = i3;
				} else {
					VectorCopy( p3, tess.xyz[tess.numVertexes] );
					tess.indexes[tess.numIndexes++] = tess.numVertexes++;
				}
			} else {
				counts[0]++;
				w1 = AllocWinding( 30 );
				w1->numpoints = 3;

				proj = DotProduct( shadowVerts[i1].xyz, psPlanes[i].normal ) - psPlanes[i].dist;
				proj = -proj;
				VectorMA( shadowVerts[i1].xyz, proj, psPlanes[i].normal, p1 );
				VectorCopy( p1, w1->p[0] );

				proj = DotProduct( shadowVerts[i2].xyz, psPlanes[i].normal ) - psPlanes[i].dist;
				proj = -proj;
				VectorMA( shadowVerts[i2].xyz, proj, psPlanes[i].normal, p2 );
				VectorCopy( p2, w1->p[1] );

				proj = DotProduct( shadowVerts[i3].xyz, psPlanes[i].normal ) - psPlanes[i].dist;
				proj = -proj;
				{ float *pn = psPlanes[i].normal; VectorMA( shadowVerts[i3].xyz, proj, pn, p3 ); }
				VectorCopy( p3, w1->p[2] );

				for ( k = 0; k < psPlanes[i].numPoints; k++ ) {
					if ( !w1 ) {
						break;
					}
					VectorSubtract( psPlanes[i].points[ ( k + 1 ) % psPlanes[i].numPoints ], psPlanes[i].points[k], pt );
					VectorNormalize( pt );
					CrossProduct( pt, psPlanes[i].normal, n );
					dist = DotProduct( n, psPlanes[i].points[k] );
					ChopWindingInPlace( &w1, n, dist, 0.05f );
				}

				if ( w1 ) {
					base = tess.numVertexes;
					if ( tess.numVertexes >= SHADER_MAX_VERTEXES - w1->numpoints ) {
						return;
					}
					for ( k = 0; k < w1->numpoints; k++ ) {
						VectorCopy( w1->p[k], tess.xyz[tess.numVertexes] );
						tess.numVertexes++;
					}

					if ( tess.numIndexes >= SHADER_MAX_INDEXES - w1->numpoints ) {
						return;
					}
					for ( k = 1; k < w1->numpoints - 1; k++ ) {
						tess.indexes[tess.numIndexes++] = base;
						tess.indexes[tess.numIndexes++] = base + k;
						tess.indexes[tess.numIndexes++] = base + k + 1;
					}
					FreeWinding( w1 );
				}
			}
		}
	}
}

#ifdef ALICE_VITA
int TIKI_Skel_boneindex[SMP_FRAMES];
skelBoneCache_t TIKI_Skel_Bones[SMP_FRAMES][TIKI_BONE_CACHE];
#else
int TIKI_Skel_boneindex;
skelBoneCache_t TIKI_Skel_Bones[ TIKI_BONE_CACHE ];
#endif
