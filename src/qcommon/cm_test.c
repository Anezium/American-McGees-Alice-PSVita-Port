#include "cm_local.h"
#ifdef ALICE_VITA
#include "cm_vita_point.h"
#include <float.h>
#endif

/*
==================
CM_PointLeafnum_r

==================
*/
int CM_PointLeafnum_r( const vec3_t p, int num ) {
	float		d;
	cNode_t		*node;
	cplane_t	*plane;

	while (num >= 0)
	{
		node = cm.nodes + num;
		plane = node->plane;

		if (plane->type < 3)
			d = p[plane->type] - plane->dist;
		else
			d = DotProduct (plane->normal, p) - plane->dist;
		if (d < 0)
			num = node->children[1];
		else
			num = node->children[0];
	}

	c_pointcontents++;		// optimize counter

	return -1 - num;
}

int CM_PointLeafnum( const vec3_t p ) {
	if ( !cm.numNodes ) {	// map not loaded
		return 0;
	}
	return CM_PointLeafnum_r (p, 0);
}

/*
======================================================================

LEAF LISTING

======================================================================
*/


void CM_StoreLeafs( leafList_t *ll, int nodenum ) {
	int		leafNum;

	leafNum = -1 - nodenum;

	// store the lastLeaf even if the list is overflowed
	if ( cm.leafs[ leafNum ].cluster != -1 ) {
		ll->lastLeaf = leafNum;
	}

	if ( ll->count >= ll->maxcount) {
		ll->overflowed = qtrue;
		return;
	}
	ll->list[ ll->count++ ] = leafNum;
}

void CM_StoreBrushes( leafList_t *ll, int nodenum ) {
	int			i, k;
	int			leafnum;
	int			brushnum;
	cLeaf_t		*leaf;
	cbrush_t	*b;

	leafnum = -1 - nodenum;

	leaf = &cm.leafs[leafnum];

	for ( k = 0 ; k < leaf->numLeafBrushes ; k++ ) {
		brushnum = cm.leafbrushes[leaf->firstLeafBrush+k];
		b = &cm.brushes[brushnum];
		if ( b->checkcount == cm.checkcount ) {
			continue;	// already checked this brush in another leaf
		}
		b->checkcount = cm.checkcount;
		for ( i = 0 ; i < 3 ; i++ ) {
			if ( b->bounds[0][i] >= ll->bounds[1][i] || b->bounds[1][i] <= ll->bounds[0][i] ) {
				break;
			}
		}
		if ( i != 3 ) {
			continue;
		}
		if ( ll->count >= ll->maxcount) {
			ll->overflowed = qtrue;
			return;
		}
		((cbrush_t **)ll->list)[ ll->count++ ] = b;
	}
#if 0
	// store patches?
	for ( k = 0 ; k < leaf->numLeafSurfaces ; k++ ) {
		patch = cm.surfaces[ cm.leafsurfaces[ leaf->firstleafsurface + k ] ];
		if ( !patch ) {
			continue;
		}
	}
#endif
}

/*
=============
CM_BoxLeafnums

Fills in a list of all the leafs touched
=============
*/
void CM_BoxLeafnums_r( leafList_t *ll, int nodenum ) {
	cplane_t	*plane;
	cNode_t		*node;
	int			s;

	while (1) {
		if (nodenum < 0) {
			ll->storeLeafs( ll, nodenum );
			return;
		}

		node = &cm.nodes[nodenum];
		plane = node->plane;
		s = BoxOnPlaneSide( ll->bounds[0], ll->bounds[1], plane );
		if (s == 1) {
			nodenum = node->children[0];
		} else if (s == 2) {
			nodenum = node->children[1];
		} else {
			// go down both
			CM_BoxLeafnums_r( ll, node->children[0] );
			nodenum = node->children[1];
		}

	}
}

#ifdef ALICE_VITA
// Static BSP classifications belong to a linked svEntity, never to the
// game entity (a child can inherit its parent's public area). Store the
// necessary interval for each box endpoint, plus the non-axial decisions
// in traversal order. A slot collision only displaces an older proof.
enum { LINK_PATHS = 512, LINK_PLANES = 11 };
typedef struct {
	vec3_t minLo, minHi, maxLo, maxHi;
	unsigned short owner, count;
	unsigned planes[LINK_PLANES];
} linkPath_t;
static linkPath_t linkPaths[LINK_PATHS] __attribute__((aligned(32)));
_Static_assert( MAX_GENTITIES <= 65535, "link path owner" );

void CM_ClearLinkPaths( void ) {
	memset( linkPaths, 0, sizeof( linkPaths ) );
}

static inline int CM_LinkPlaneSide( const cplane_t *plane, const vec3_t mins, const vec3_t maxs ) {
	const float *bounds[2] = { mins, maxs };
	// CMod_LoadPlanes records exactly (normal[i] < 0).
	// Preserve BoxOnPlaneSide's float reduction order.
	unsigned bits = plane->signbits;
	float high = 0, low = 0;
	for ( int i = 0; i < 3; ++i ) {
		unsigned neg = (bits >> i) & 1;
		high += plane->normal[i] * bounds[neg ^ 1][i];
		low += plane->normal[i] * bounds[neg][i];
	}
	return ( high >= plane->dist ) | ( ( low < plane->dist ) << 1 );
}

// Called only for a currently linked entity in SS_GAME. The previous box
// is still intact after unlinking. CM_LoadMap clears cm.name on a foreign
// client map, and SV_ClearWorld invalidates the table on every server load.
int CM_ReuseLinkPath( int number, const vec3_t mins, const vec3_t maxs,
                      const vec3_t oldMins, const vec3_t oldMaxs ) {
	const linkPath_t *p = &linkPaths[number & ( LINK_PATHS - 1 )];
	if ( !cm.name[0] || p->owner != number + 1 ) return 0;
	if ( memcmp( mins, oldMins, sizeof( vec3_t ) ) ||
	     memcmp( maxs, oldMaxs, sizeof( vec3_t ) ) ) {
		if ( p->count > LINK_PLANES ) return 0;
		// Lower bounds are inclusive. Upper bounds are strict. The initial
		// limits make all non-finite endpoints miss, including -infinity.
		for ( int i = 0; i < 3; ++i ) {
			if ( !( mins[i] >= p->minLo[i] && mins[i] < p->minHi[i] &&
			        maxs[i] >= p->maxLo[i] && maxs[i] < p->maxHi[i] &&
			        mins[i] <= maxs[i] ) ) return 0;
		}
		for ( unsigned i = 0; i < p->count; ++i ) {
			unsigned d = p->planes[i];
			const cplane_t *plane = cm.nodes[d >> 2].plane;
			if ( CM_LinkPlaneSide( plane, mins, maxs ) != (int)( d & 3 ) ) return 0;
		}
	} else {
		// The previous world sector and published bounds are exact too.
		++cm.checkcount;
		return 2;
	}
	// Same decisions imply identical ordered leaves, including all solid
	// leaves, duplicate clusters, truncation and the final non-solid leaf.
	++cm.checkcount;
	return 1;
}

// Exact positive axis planes alone permit a comparison on one coordinate.
// A type of 0..2 does not certify the other two components.
static void CM_VitaLinkLeafs( leafList_t *ll, int num, linkPath_t *path ) {
	while ( num >= 0 ) {
		const cNode_t *node = &cm.nodes[num];
		cplane_t *plane = node->plane;
		unsigned axis = plane->type;
		int side;
		if ( axis < 3 && plane->normal[axis == 0] == 0.0f &&
		     plane->normal[axis == 2 ? 1 : 2] == 0.0f ) {
			float d = plane->dist;
			side = ( ll->bounds[1][axis] >= d ) | ( ( ll->bounds[0][axis] < d ) << 1 );
			if ( path ) {
				// Ordered endpoints make the second inequality redundant
				// when the box lies wholly on one side of the plane.
				if ( side == 1 ) {
					if ( path->minLo[axis] < d ) path->minLo[axis] = d;
				} else if ( side == 2 ) {
					if ( path->maxHi[axis] > d ) path->maxHi[axis] = d;
				} else if ( side == 3 ) {
					if ( path->minHi[axis] > d ) path->minHi[axis] = d;
					if ( path->maxLo[axis] < d ) path->maxLo[axis] = d;
				} else {
					path->count = LINK_PLANES + 1;
				}
			}
		} else {
			side = CM_LinkPlaneSide( plane, ll->bounds[0], ll->bounds[1] );
			if ( path ) {
				if ( path->count < LINK_PLANES && (unsigned)num <= ( ~0u >> 2 ) )
					path->planes[path->count++] = ( (unsigned)num << 2 ) | (unsigned)side;
				else
					path->count = LINK_PLANES + 1;
			}
		}

		// Preserve front-to-back order, including lastLeaf after overflow.
		if ( side == 1 ) {
			num = node->children[0];
		} else {
			if ( side != 2 ) CM_VitaLinkLeafs( ll, node->children[0], path );
			num = node->children[1];
		}
	}
	CM_StoreLeafs( ll, num );
}
#endif

/*
==================
CM_BoxLeafnums
==================
*/
#ifdef ALICE_VITA
int CM_EntityLeafnums( const vec3_t mins, const vec3_t maxs, int *list, int listsize,
                       int *lastLeaf, int number ) {
	linkPath_t *path = NULL;
	if ( number >= 0 ) {
		path = &linkPaths[number & ( LINK_PATHS - 1 )];
		path->owner = 0;
	}
#else
int	CM_BoxLeafnums( const vec3_t mins, const vec3_t maxs, int *list, int listsize, int *lastLeaf) {
#endif
	leafList_t	ll;

	cm.checkcount++;

	VectorCopy( mins, ll.bounds[0] );
	VectorCopy( maxs, ll.bounds[1] );
	ll.count = 0;
	ll.maxcount = listsize;
	ll.list = list;
	ll.storeLeafs = CM_StoreLeafs;
	ll.lastLeaf = 0;
	ll.overflowed = qfalse;

#ifdef ALICE_VITA
	if ( isfinite( mins[0] ) && isfinite( mins[1] ) && isfinite( mins[2] ) &&
	     isfinite( maxs[0] ) && isfinite( maxs[1] ) && isfinite( maxs[2] ) ) {
#ifdef ALICE_VITA_VERIFY_LINK_LEAFS
		leafList_t ref = ll;
#endif
		if ( path && cm.name[0] &&
		     mins[0] <= maxs[0] && mins[1] <= maxs[1] && mins[2] <= maxs[2] ) {
			path->owner = number + 1;
			path->count = 0;
			for ( int i = 0; i < 3; ++i ) {
				path->minLo[i] = path->maxLo[i] = -FLT_MAX;
				path->minHi[i] = path->maxHi[i] = FLT_MAX;
			}
		} else {
			path = NULL;
		}
		CM_VitaLinkLeafs( &ll, 0, path );
#ifdef ALICE_VITA_VERIFY_LINK_LEAFS
		if ( listsize >= 0 && listsize <= 128 ) {
			int expected[128];
			static unsigned checked;
			ref.list = expected;
			CM_BoxLeafnums_r( &ref, 0 );
			if ( ref.count != ll.count || ref.lastLeaf != ll.lastLeaf ||
			     ref.overflowed != ll.overflowed ||
			     ( ll.count && memcmp( list, expected, ll.count * sizeof(int) ) ) )
				Com_Error( ERR_FATAL, "Entity leaf list mismatch" );
			if ( !(++checked & 8191u) )
				Com_Printf( "LINK PROOF: checked=%u\n", checked );
		}
#endif
	} else
#endif
	{
		CM_BoxLeafnums_r( &ll, 0 );
	}

	*lastLeaf = ll.lastLeaf;
	return ll.count;
}

#ifdef ALICE_VITA
int CM_BoxLeafnums( const vec3_t mins, const vec3_t maxs, int *list, int listsize, int *lastLeaf ) {
	return CM_EntityLeafnums( mins, maxs, list, listsize, lastLeaf, -1 );
}
#endif

/*
==================
CM_BoxBrushes
==================
*/
int CM_BoxBrushes( const vec3_t mins, const vec3_t maxs, cbrush_t **list, int listsize ) {
	leafList_t	ll;

	cm.checkcount++;

	VectorCopy( mins, ll.bounds[0] );
	VectorCopy( maxs, ll.bounds[1] );
	ll.count = 0;
	ll.maxcount = listsize;
	ll.list = (void *)list;
	ll.storeLeafs = CM_StoreBrushes;
	ll.lastLeaf = 0;
	ll.overflowed = qfalse;

	CM_BoxLeafnums_r( &ll, 0 );

	return ll.count;
}

//====================================================================

/*
==================
CM_PointContents

==================
*/
int CM_PointContents( const vec3_t p, clipHandle_t model ) {
	int			leafnum;
	cLeaf_t		*leaf;
#if !defined(ALICE_VITA) || defined(ALICE_VITA_VERIFY_POINTS)
	int			i, k;
	int			brushnum;
	cbrush_t	*b;
	int			contents;
	float		d;
#endif
	cmodel_t	*clipm;

	if (!cm.numNodes) {	// map not loaded
		return 0;
	}

	if ( model ) {
		clipm = CM_ClipHandleToModel( model );
		leaf = &clipm->leaf;
	} else {
		leafnum = CM_PointLeafnum_r (p, 0);
		leaf = &cm.leafs[leafnum];
	}

#ifdef ALICE_VITA
	int bits = CM_VitaPointMask( p, leaf );
#ifndef ALICE_VITA_VERIFY_POINTS
	return bits;
#endif
#endif
#if !defined(ALICE_VITA) || defined(ALICE_VITA_VERIFY_POINTS)
	contents = 0;
	for (k=0 ; k<leaf->numLeafBrushes ; k++) {
		brushnum = cm.leafbrushes[leaf->firstLeafBrush+k];
		b = &cm.brushes[brushnum];

		// see if the point is in the brush
		for ( i = 0 ; i < b->numsides ; i++ ) {
			d = DotProduct( p, b->sides[i].plane->normal );
// FIXME test for Cash
//			if ( d >= b->sides[i].plane->dist ) {
			if ( d > b->sides[i].plane->dist ) {
				break;
			}
		}

		if ( i == b->numsides ) {
			contents |= b->contents;
		}
	}

#ifdef ALICE_VITA
	static unsigned verified;
	if ( contents != bits )
		Com_Error( ERR_FATAL, "Point mask mismatch model=%i scalar=%x got=%x", model, contents, bits );
	if ( !( ++verified & 16383u ) ) Com_Printf( "MASK PROOF: count=%u\n", verified );
#endif
	return contents;
#endif
}


int CM_PointBrushNum( const vec3_t p, clipHandle_t model ) {
	int			leafnum;
	int			i, k;
	int			brushnum;
	cLeaf_t		*leaf;
	cbrush_t	*b;
	float		d;
	cmodel_t	*clipm;

	if (!cm.numNodes) {
		return -1;
	}

	if ( model ) {
		clipm = CM_ClipHandleToModel( model );
		leaf = &clipm->leaf;
	} else {
		leafnum = CM_PointLeafnum_r (p, 0);
		leaf = &cm.leafs[leafnum];
	}

	for (k=0 ; k<leaf->numLeafBrushes ; k++) {
		brushnum = cm.leafbrushes[leaf->firstLeafBrush+k];
		b = &cm.brushes[brushnum];

		for ( i = 0 ; i < b->numsides ; i++ ) {
			d = DotProduct( p, b->sides[i].plane->normal );
			if ( d > b->sides[i].plane->dist ) {
				break;
			}
		}

		if ( i == b->numsides ) {
			return brushnum;
		}
	}

	return -1;
}

/*
==================
CM_TransformedPointContents

Handles offseting and rotation of the end points for moving and
rotating entities
==================
*/
int	CM_TransformedPointContents( const vec3_t p, clipHandle_t model, const vec3_t origin, const vec3_t angles) {
	vec3_t		p_l;
	vec3_t		temp;
	vec3_t		forward, left, up;

	// subtract origin offset
	VectorSubtract (p, origin, p_l);

	// rotate start and end into the models frame of reference
	if ( model != BOX_MODEL_HANDLE &&
	(angles[0] || angles[1] || angles[2]) )
	{
		AngleVectors (angles, forward, left, up);

		VectorCopy (p_l, temp);
		p_l[0] = DotProduct (temp, forward);
		p_l[1] = DotProduct (temp, left);
		p_l[2] = DotProduct (temp, up);
	}

	return CM_PointContents( p_l, model );
}

/*
===============================================================================

PVS

===============================================================================
*/

byte	*CM_ClusterPVS (int cluster) {
	if (cluster < 0 || cluster >= cm.numClusters || !cm.vised ) {
		return cm.visibility;
	}

	return cm.visibility + cluster * cm.clusterBytes;
}

/*
===============================================================================

AREAPORTALS

===============================================================================
*/

void CM_FloodArea_r( int areaNum, int floodnum) {
	int		i;
	cArea_t *area;
	int		*con;

	area = &cm.areas[ areaNum ];

	if ( area->floodvalid == cm.floodvalid ) {
		if (area->floodnum == floodnum)
			return;
		Com_Error (ERR_DROP, "FloodArea_r: reflooded");
	}

	area->floodnum = floodnum;
	area->floodvalid = cm.floodvalid;
	con = cm.areaPortals + areaNum * cm.numAreas;
	for ( i=0 ; i < cm.numAreas  ; i++ ) {
		if ( con[i] > 0 ) {
			CM_FloodArea_r( i, floodnum );
		}
	}
}

/*
====================
CM_FloodAreaConnections

====================
*/
void	CM_FloodAreaConnections( void ) {
	int		i;
	cArea_t	*area;
	int		floodnum;

	// all current floods are now invalid
	cm.floodvalid++;
	floodnum = 0;

	for (i = 0 ; i < cm.numAreas ; i++) {
		area = &cm.areas[i];
		if (area->floodvalid == cm.floodvalid) {
			continue;		// already flooded into
		}
		floodnum++;
		CM_FloodArea_r (i, floodnum);
	}

}

/*
====================
CM_AdjustAreaPortalState

====================
*/
void	CM_AdjustAreaPortalState( int area1, int area2, qboolean open ) {
	if ( area1 < 0 || area2 < 0 ) {
		return;
	}

	if ( area1 >= cm.numAreas || area2 >= cm.numAreas ) {
		Com_Error (ERR_DROP, "CM_ChangeAreaPortalState: bad area number");
	}

	if ( open ) {
		cm.areaPortals[ area1 * cm.numAreas + area2 ]++;
		cm.areaPortals[ area2 * cm.numAreas + area1 ]++;
	} else {
		cm.areaPortals[ area1 * cm.numAreas + area2 ]--;
		cm.areaPortals[ area2 * cm.numAreas + area1 ]--;
		if ( cm.areaPortals[ area2 * cm.numAreas + area1 ] < 0 ) {
			Com_DPrintf ("CM_AdjustAreaPortalState: negative reference count\n");
		}
	}

	CM_FloodAreaConnections ();
}

void CM_ResetAreaPortals( void ) {
	Com_Memset( cm.areaPortals, 0, cm.numAreas * cm.numAreas * sizeof( *cm.areaPortals ) );
	CM_FloodAreaConnections();
}

void CM_WritePortalState( fileHandle_t f ) {
	FS_Write( &cm.numAreas, sizeof( cm.numAreas ), f );
	FS_Write( cm.areaPortals, cm.numAreas * cm.numAreas * sizeof( *cm.areaPortals ), f );
}

void CM_ReadPortalState( fileHandle_t f ) {
	int		numAreas;

	FS_Read( &numAreas, sizeof( numAreas ), f );
	if ( numAreas != cm.numAreas ) {
		Com_Error( ERR_DROP, "numareaportals differs from save game" );
	}

	FS_Read( cm.areaPortals, cm.numAreas * cm.numAreas * sizeof( *cm.areaPortals ), f );
	CM_FloodAreaConnections();
}

void CM_ReadPortalStateFromBuffer( byte *buffer ) {
	int		count;

	count = *( int * )buffer;
	buffer += 4;
	if ( count != cm.numAreas ) {
		Com_Error( ERR_DROP, "numareaportals differs from save game" );
	}

	memcpy( cm.areaPortals, buffer, cm.numAreas * cm.numAreas * sizeof( *cm.areaPortals ) );
	CM_FloodAreaConnections();
}

/*
====================
CM_AreasConnected

====================
*/
qboolean	CM_AreasConnected( int area1, int area2 ) {
	if ( cm_noAreas->integer ) {
		return qtrue;
	}

	if ( area1 < 0 || area2 < 0 ) {
		return qfalse;
	}

	if (area1 >= cm.numAreas || area2 >= cm.numAreas) {
		Com_Error (ERR_DROP, "area >= cm.numAreas");
	}

	if (cm.areas[area1].floodnum == cm.areas[area2].floodnum) {
		return qtrue;
	}
	return qfalse;
}


/*
=================
CM_WriteAreaBits

Writes a bit vector of all the areas
that are in the same flood as the area parameter
Returns the number of bytes needed to hold all the bits.

The bits are OR'd in, so you can CM_WriteAreaBits from multiple
viewpoints and get the union of all visible areas.

This is used to cull non-visible entities from snapshots
=================
*/
int CM_WriteAreaBits (byte *buffer, int area)
{
	int		i;
	int		floodnum;
	int		bytes;

	bytes = (cm.numAreas+7)>>3;

	if (cm_noAreas->integer || area == -1)
	{	// for debugging, send everything
		Com_Memset (buffer, 255, bytes);
	}
	else
	{
		floodnum = cm.areas[area].floodnum;
		for (i=0 ; i<cm.numAreas ; i++)
		{
			if (cm.areas[i].floodnum == floodnum || area == -1)
				buffer[i>>3] |= 1<<(i&7);
		}
	}

	return bytes;
}
