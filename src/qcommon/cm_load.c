// cmodel.c -- model loading

#include "cm_local.h"
#ifdef ALICE_VITA
#include "cm_vita_tree.h"
#include "cm_patch.h"
#include <float.h>
#endif

// to allow boxes to be treated as brush models, we allocate
// some extra indexes along with those needed by the map
#define	BOX_BRUSHES		1
#define	BOX_SIDES		6
#define	BOX_LEAFS		2
#define	BOX_PLANES		12

clipMap_t	cm;
int			c_pointcontents;
int			c_traces, c_brush_traces, c_patch_traces;

cvar_t		*cm_noAreas;
cvar_t		*cm_noCurves;
cvar_t		*cm_playerCurveClip;

cmodel_t	box_model;
cplane_t	*box_planes;
cbrush_t	*box_brush;

void	CM_InitBoxHull( void );
void	CM_FloodAreaConnections( void );

/*
===============================================================================

					MAP LOADING

===============================================================================
*/

/*
=================
CMod_LoadShaders
=================
*/
void CMod_LoadShaders( gamelump_t *l ) {
	dshader_t	*in, *out;
	int			i, count;

	in = ( dshader_t * )l->buffer;
	if( l->length % sizeof( *in ) ) {
		Com_Error( ERR_DROP, "CM_LoadMap: funny lump size in %s", cm.name );
	}
	count = l->length / sizeof( *in );

	if( count < 1 ) {
		Com_Error( ERR_DROP, "Map with no shaders" );
	}
	cm.shaders = Hunk_Alloc( count * sizeof( *cm.shaders ) );
	cm.numShaders = count;

	Com_Memcpy( cm.shaders, in, count * sizeof( *cm.shaders ) );

	if( bigendian ) {
		out = cm.shaders;
		for( i = 0; i < count; i++, in++, out++ ) {
			out->contentFlags = LittleLong( out->contentFlags );
			out->surfaceFlags = LittleLong( out->surfaceFlags );
			out->subdivisions = LittleLong( out->subdivisions );
		}
	}
}


/*
=================
CMod_LoadSubmodels
=================
*/
#ifdef ALICE_VITA
// Only use a bound proven by the six planes the trace clips against.
// Curved meshes and other plane layouts keep the full trace.
static int CM_VitaAxialBounds( const cbrush_t *brush ) {
	if ( brush->numsides < 6 ) return 0;
	for ( int j = 0; j < 6; ++j ) {
		const cplane_t *plane = brush->sides[j].plane;
		int axis = j / 2;
		if ( plane->signbits != (j & 1 ? 0 : (1 << axis)) ) return 0;
		for ( int k = 0; k < 3; ++k ) {
			if ( plane->normal[k] != ( k == axis ? (j & 1 ? 1 : -1) : 0 ) ) return 0;
		}
	}
	return 1;
}

static void CM_VitaBoundModel( cmodel_t *model ) {
	const cLeaf_t *leaf = &model->leaf;
	model->traceBounded = 0;
	if ( !leaf->numLeafBrushes ) return;
	for ( int i = 0; i < leaf->numLeafSurfaces; ++i ) {
		if ( cm.surfaces[cm.leafsurfaces[leaf->firstLeafSurface + i]] ) return;
	}
	for ( int i = 0; i < leaf->numLeafBrushes; ++i ) {
		const cbrush_t *brush = cm.brushes + cm.leafbrushes[leaf->firstLeafBrush + i];
		if ( !brush->axialBounds ) return;
		for ( int k = 0; k < 3; ++k ) {
			float lo = brush->bounds[0][k], hi = brush->bounds[1][k];
			if ( !( lo >= -65536 && hi <= 65536 && lo <= hi ) ) return;
			if ( !i || lo < model->traceMin[k] ) model->traceMin[k] = lo;
			if ( !i || hi > model->traceMax[k] ) model->traceMax[k] = hi;
		}
	}
	model->traceBounded = 1;
}
#endif

void CMod_LoadSubmodels( gamelump_t *l ) {
	dmodel_t	*in;
	cmodel_t	*out;
	int			i, j, count;
	int			*indexes;

	in = ( dmodel_t * )l->buffer;
	if( l->length % sizeof( *in ) )
		Com_Error( ERR_DROP, "CM_LoadMap: funny lump size in %s", cm.name );
	count = l->length / sizeof( *in );

	if( count < 1 )
		Com_Error( ERR_DROP, "Map with no models" );
	cm.cmodels = Hunk_Alloc( count * sizeof( *cm.cmodels ) );
	cm.numSubModels = count;

	if( count > MAX_SUBMODELS ) {
		Com_Error( ERR_DROP, "MAX_SUBMODELS exceeded" );
	}

	for( i = 0; i < count; i++, in++, out++ )
	{
		out = &cm.cmodels[ i ];

		for( j = 0; j < 3; j++ )
		{	// spread the mins / maxs by a pixel
			out->mins[ j ] = LittleFloat( &in->mins[ j ] ) - 1;
			out->maxs[ j ] = LittleFloat( &in->maxs[ j ] ) + 1;
		}

		if( i == 0 ) {
			continue;	// world model doesn't need other info
		}

		if( LittleLong( in->firstBrush ) < 0 || LittleLong( in->numBrushes ) < 0 || LittleLong( in->firstBrush ) > cm.numBrushes - LittleLong( in->numBrushes ) ||
			LittleLong( in->firstSurface ) < 0 || LittleLong( in->numSurfaces ) < 0 || LittleLong( in->firstSurface ) > cm.numSurfaces - LittleLong( in->numSurfaces ) ) {
			Com_Error( ERR_DROP, "CMod_LoadSubmodels: bad submodel %i", i );
		}

		// make a "leaf" just to hold the model's brushes and surfaces
		out->leaf.numLeafBrushes = LittleLong( in->numBrushes );
		if( out->leaf.numLeafBrushes ) {
			indexes = Hunk_Alloc( out->leaf.numLeafBrushes * 4 );
			out->leaf.firstLeafBrush = indexes - cm.leafbrushes;
			for( j = 0; j < out->leaf.numLeafBrushes; j++ ) {
				indexes[ j ] = LittleLong( in->firstBrush ) + j;
			}
		} else {
			out->leaf.firstLeafBrush = -1;
		}

		out->leaf.numLeafSurfaces = LittleLong( in->numSurfaces );
		if( out->leaf.numLeafSurfaces ) {
			indexes = Hunk_Alloc( out->leaf.numLeafSurfaces * 4 );
			out->leaf.firstLeafSurface = indexes - cm.leafsurfaces;
			for( j = 0; j < out->leaf.numLeafSurfaces; j++ ) {
				indexes[ j ] = LittleLong( in->firstSurface ) + j;
			}
#ifdef ALICE_VITA
			// Inline models have their own lists, outside the world leaf
			// compaction. Both leaf queries ignore non-patch surfaces.
			int used = 0;
			for ( j = 0; j < out->leaf.numLeafSurfaces; ++j ) {
				if ( cm.surfaces[indexes[j]] ) indexes[used++] = indexes[j];
			}
			out->leaf.numLeafSurfaces = used;
#endif
		} else {
			out->leaf.firstLeafSurface = -1;
		}
#ifdef ALICE_VITA
		CM_VitaBoundModel( out );
#endif
	}
}


/*
=================
CMod_LoadNodes

=================
*/
void CMod_LoadNodes( gamelump_t *l ) {
	dnode_t		*in;
	int			child;
	cNode_t		*out;
	int			i, j, count;

	in = ( dnode_t * )l->buffer;
	if( l->length % sizeof( *in ) )
		Com_Error( ERR_DROP, "CM_LoadMap: funny lump size in %s", cm.name );
	count = l->length / sizeof( *in );

	if( count < 1 )
		Com_Error( ERR_DROP, "Map has no nodes" );
	cm.nodes = Hunk_Alloc( count * sizeof( *cm.nodes ) );
	cm.numNodes = count;

	out = cm.nodes;

	for( i = 0; i < count; i++, out++, in++ )
	{
		if( LittleLong( in->planeNum ) < 0 || LittleLong( in->planeNum ) >= cm.numPlanes ) {
			Com_Error( ERR_DROP, "CMod_LoadNodes: bad planeNum: %i", LittleLong( in->planeNum ) );
		}
		out->plane = cm.planes + LittleLong( in->planeNum );
		for( j = 0; j < 2; j++ )
		{
			child = LittleLong( in->children[ j ] );
			if( ( child >= 0 && child >= count ) || ( child < 0 && -1 - child >= cm.numLeafs ) ) {
				Com_Error( ERR_DROP, "CMod_LoadNodes: bad child: %i", child );
			}
			out->children[ j ] = child;
		}
	}

}

/*
=================
CM_BoundBrush

=================
*/
void CM_BoundBrush( cbrush_t *b ) {
	b->bounds[0][0] = -b->sides[0].plane->dist;
	b->bounds[1][0] = b->sides[1].plane->dist;

	b->bounds[0][1] = -b->sides[2].plane->dist;
	b->bounds[1][1] = b->sides[3].plane->dist;

	b->bounds[0][2] = -b->sides[4].plane->dist;
	b->bounds[1][2] = b->sides[5].plane->dist;
}


/*
=================
CMod_LoadBrushes

=================
*/
void CMod_LoadBrushes( gamelump_t *l ) {
	dbrush_t	*in;
	cbrush_t	*out;
	int			i, count;

	in = ( dbrush_t * )l->buffer;
	if( l->length % sizeof( *in ) ) {
		Com_Error( ERR_DROP, "CM_LoadMap: funny lump size in %s", cm.name );
	}
	count = l->length / sizeof( *in );

	cm.brushes = Hunk_Alloc( ( BOX_BRUSHES + count ) * sizeof( *cm.brushes ) );
	cm.numBrushes = count;

	out = cm.brushes;

	for( i = 0; i < count; i++, out++, in++ ) {
		out->sides = cm.brushsides + LittleLong( in->firstSide );
		out->numsides = LittleLong( in->numSides );
		if( LittleLong( in->firstSide ) < 0 || out->numsides < 0 || LittleLong( in->firstSide ) > cm.numBrushSides - out->numsides || LittleLong( in->firstSide ) > cm.numBrushSides - 6 ) {
			Com_Error( ERR_DROP, "CMod_LoadBrushes: bad sides: %i", out->numsides );
		}

		out->shaderNum = LittleLong( in->shaderNum );
		if( out->shaderNum < 0 || out->shaderNum >= cm.numShaders ) {
			Com_Error( ERR_DROP, "CMod_LoadBrushes: bad shaderNum: %i", out->shaderNum );
		}
		out->contents = cm.shaders[ out->shaderNum ].contentFlags;

		CM_BoundBrush( out );
#ifdef ALICE_VITA
		out->axialBounds = CM_VitaAxialBounds( out );
#endif
	}

	for( i = 0; i < cm.numLeafBrushes; i++ ) {
		if( cm.leafbrushes[ i ] < 0 || cm.leafbrushes[ i ] >= count ) {
			Com_Error( ERR_DROP, "CMod_LoadBrushes: bad leaf brush: %i", cm.leafbrushes[ i ] );
		}
	}
}

/*
=================
CMod_LoadLeafs
=================
*/
void CMod_LoadLeafs( gamelump_t *l )
{
	int			i;
	cLeaf_t		*out;
	dleaf_t 	*in;
	int			count;

	in = ( dleaf_t * )l->buffer;
	if( l->length % sizeof( *in ) )
		Com_Error( ERR_DROP, "CM_LoadMap: funny lump size in %s", cm.name );
	count = l->length / sizeof( *in );

	if( count < 1 )
		Com_Error( ERR_DROP, "Map with no leafs" );

	cm.leafs = Hunk_Alloc( ( BOX_LEAFS + count ) * sizeof( *cm.leafs ) );
	cm.numLeafs = count;

	out = cm.leafs;
	for( i = 0; i < count; i++, in++, out++ )
	{
		out->cluster = LittleLong( in->cluster );
		out->area = LittleLong( in->area );
		out->firstLeafBrush = LittleLong( in->firstLeafBrush );
		out->numLeafBrushes = LittleLong( in->numLeafBrushes );
		out->firstLeafSurface = LittleLong( in->firstLeafSurface );
		out->numLeafSurfaces = LittleLong( in->numLeafSurfaces );

		if( out->cluster < -1 || out->cluster >= MAX_MAP_LEAFS || out->area < -1 ||
			out->firstLeafBrush < 0 || out->numLeafBrushes < 0 || out->firstLeafBrush > cm.numLeafBrushes - out->numLeafBrushes ||
			out->firstLeafSurface < 0 || out->numLeafSurfaces < 0 || out->firstLeafSurface > cm.numLeafSurfaces - out->numLeafSurfaces ) {
			Com_Error( ERR_DROP, "CMod_LoadLeafs: bad leaf %i", i );
		}

		if( out->cluster >= cm.numClusters )
			cm.numClusters = out->cluster + 1;
		if( out->area >= cm.numAreas )
			cm.numAreas = out->area + 1;
	}

	if( cm.numAreas > MAX_MAP_AREAS ) {
		Com_Error( ERR_DROP, "CMod_LoadLeafs: MAX_MAP_AREAS exceeded" );
	}

	cm.areas = Hunk_Alloc( cm.numAreas * sizeof( *cm.areas ) );
	cm.areaPortals = Hunk_Alloc( cm.numAreas * cm.numAreas * sizeof( *cm.areaPortals ) );
}

#ifdef ALICE_VITA
// Collision looks up patches through the render surface list. Most of the
// entries have a permanently null collision pointer. Remove just those entries
// after validating both lumps, before inline models add their own ranges.
// The prefix table preserves ordered, shared and overlapping leaf ranges.
static void CMod_CompactPatchRefs( void ) {
	if ( !cm.numLeafSurfaces ) return;
	int *rank = malloc( ((size_t)cm.numLeafSurfaces + 1) * sizeof(*rank) );
	if ( !rank ) return;
	int used = 0;
	for ( int i = 0; i < cm.numLeafSurfaces; ++i ) {
		int surface = cm.leafsurfaces[i];
		rank[i] = used;
		if ( cm.surfaces[surface] ) cm.leafsurfaces[used++] = surface;
	}
	rank[cm.numLeafSurfaces] = used;
	for ( int i = 0; i < cm.numLeafs; ++i ) {
		cLeaf_t *leaf = &cm.leafs[i];
		int start = leaf->firstLeafSurface;
		leaf->numLeafSurfaces = rank[start + leaf->numLeafSurfaces] - rank[start];
		leaf->firstLeafSurface = rank[start];
	}
	free( rank );
	cm.numLeafSurfaces = used;
}
#endif

/*
=================
CMod_LoadPlanes
=================
*/
void CMod_LoadPlanes( gamelump_t *l )
{
	int			i, j;
	cplane_t	*out;
	dplane_t 	*in;
	int			count;
	int			bits;

	in = ( dplane_t * )l->buffer;
	if( l->length % sizeof( *in ) )
		Com_Error( ERR_DROP, "CM_LoadMap: funny lump size in %s", cm.name );
	count = l->length / sizeof( *in );

	if( count < 1 )
		Com_Error( ERR_DROP, "Map with no planes" );
	cm.planes = Hunk_Alloc( ( BOX_PLANES + count ) * sizeof( *cm.planes ) );
	cm.numPlanes = count;

	out = cm.planes;

	for( i = 0; i < count; i++, in++, out++ )
	{
		bits = 0;
		for( j = 0; j < 3; j++ )
		{
			out->normal[ j ] = LittleFloat( &in->normal[ j ] );
			if( out->normal[ j ] < 0 )
				bits |= 1 << j;
		}

		out->dist = LittleFloat( &in->dist );
		out->type = PlaneTypeForNormal( out->normal );
		out->signbits = bits;
	}
}

/*
=================
CMod_LoadLeafBrushes
=================
*/
void CMod_LoadLeafBrushes( gamelump_t *l )
{
	int			i;
	int			*out;
	int		 	*in;
	int			count;

	in = ( int * )l->buffer;
	if( l->length % sizeof( *in ) )
		Com_Error( ERR_DROP, "CM_LoadMap: funny lump size in %s", cm.name );
	count = l->length / sizeof( *in );

	cm.leafbrushes = Hunk_Alloc( ( count + BOX_BRUSHES ) * sizeof( *cm.leafbrushes ) );
	cm.numLeafBrushes = count;

	out = cm.leafbrushes;

	Com_Memcpy( out, in, count * sizeof( *in ) );
	if( bigendian ) {
		for( i = 0; i < count; i++, in++, out++ ) {
			*out = LittleLong( *in );
		}
	}
}

/*
=================
CMod_LoadLeafSurfaces
=================
*/
void CMod_LoadLeafSurfaces( gamelump_t *l )
{
	int			i;
	int			*out;
	int		 	*in;
	int			count;

	in = ( int * )l->buffer;
	if( l->length % sizeof( *in ) )
		Com_Error( ERR_DROP, "CM_LoadMap: funny lump size in %s", cm.name );
	count = l->length / sizeof( *in );

	cm.leafsurfaces = Hunk_Alloc( count * sizeof( *cm.leafsurfaces ) );
	cm.numLeafSurfaces = count;

	out = cm.leafsurfaces;

	Com_Memcpy( out, in, count * sizeof( *in ) );
	if( bigendian ) {
		for( i = 0; i < count; i++, in++, out++ ) {
			*out = LittleLong( *in );
		}
	}

	for( i = 0; i < count; i++ ) {
		if( cm.leafsurfaces[ i ] < 0 || cm.leafsurfaces[ i ] >= cm.numSurfaces ) {
			Com_Error( ERR_DROP, "CMod_LoadLeafSurfaces: bad leaf surface: %i", cm.leafsurfaces[ i ] );
		}
	}
}

/*
=================
CMod_LoadBrushSides
=================
*/
void CMod_LoadBrushSides( gamelump_t *l )
{
	int				i;
	cbrushside_t	*out;
	dbrushside_t 	*in;
	int				count;
	int				num;

	in = ( dbrushside_t * )l->buffer;
	if( l->length % sizeof( *in ) ) {
		Com_Error( ERR_DROP, "CM_LoadMap: funny lump size in %s", cm.name );
	}
	count = l->length / sizeof( *in );

	cm.brushsides = Hunk_Alloc( ( BOX_SIDES + count ) * sizeof( *cm.brushsides ) );
	cm.numBrushSides = count;

	out = cm.brushsides;

	for( i = 0; i < count; i++, in++, out++ ) {
		num = LittleLong( in->planeNum );
		if( num < 0 || num >= cm.numPlanes ) {
			Com_Error( ERR_DROP, "CMod_LoadBrushSides: bad planeNum: %i", num );
		}
		out->plane = &cm.planes[ num ];
		out->shaderNum = LittleLong( in->shaderNum );
		if( out->shaderNum < 0 || out->shaderNum >= cm.numShaders ) {
			Com_Error( ERR_DROP, "CMod_LoadBrushSides: bad shaderNum: %i", out->shaderNum );
		}
		out->surfaceFlags = cm.shaders[ out->shaderNum ].surfaceFlags;
	}
}


/*
=================
CMod_LoadEntityString
=================
*/
void CMod_LoadEntityString( gamelump_t *l ) {
	cm.entityString = Hunk_Alloc( l->length );
	cm.numEntityChars = l->length;
	Com_Memcpy( cm.entityString, l->buffer, l->length );
}

/*
=================
CMod_LoadVisibility
=================
*/
#define	VIS_HEADER	8
void CMod_LoadVisibility( gamelump_t *l ) {
	byte	*buf;
	int		i;

	if( !l->length ) {
		cm.clusterBytes = ( cm.numClusters + 31 ) & ~31;
		cm.visibility = Hunk_Alloc( cm.clusterBytes );
		Com_Memset( cm.visibility, 255, cm.clusterBytes );
		return;
	}
	if( l->length < VIS_HEADER ) {
		Com_Error( ERR_DROP, "CMod_LoadVisibility: funny lump size" );
	}
	buf = l->buffer;

	cm.vised = qtrue;
	cm.visibility = Hunk_Alloc( l->length );
	cm.numClusters = LittleLong( ( ( int * )buf )[ 0 ] );
	cm.clusterBytes = LittleLong( ( ( int * )buf )[ 1 ] );
	if( cm.numClusters < 0 || ( cm.numClusters && ( cm.clusterBytes <= 0 || cm.numClusters > ( l->length - VIS_HEADER ) / cm.clusterBytes ||
		cm.clusterBytes < ( cm.numClusters + 7 ) >> 3 ) ) ) {
		Com_Error( ERR_DROP, "CMod_LoadVisibility: funny lump size" );
	}
	for( i = 0; i < cm.numLeafs; i++ ) {
		if( cm.leafs[ i ].cluster >= cm.numClusters ) {
			Com_Error( ERR_DROP, "CMod_LoadVisibility: bad leaf cluster" );
		}
	}
	Com_Memcpy( cm.visibility, buf + VIS_HEADER, l->length - VIS_HEADER );
}

//==================================================================


/*
=================
CMod_LoadPatches
=================
*/
#define	MAX_PATCH_VERTS		1024
void CMod_LoadPatches( gamelump_t *surfs, gamelump_t *verts ) {
	drawSoupVert_t	*dv, *dv_p;
	dsurface_t	*in;
	int			count;
	int			i, j;
	int			c;
	cPatch_t	*patch;
	vec3_t		points[ MAX_PATCH_VERTS ];
	int			width, height;
	int			shaderNum;

	in = ( dsurface_t * )surfs->buffer;
	if( surfs->length % sizeof( *in ) )
		Com_Error( ERR_DROP, "CM_LoadMap: funny lump size in %s", cm.name );
	cm.numSurfaces = count = surfs->length / sizeof( *in );
	cm.surfaces = Hunk_Alloc( cm.numSurfaces * sizeof( cm.surfaces[ 0 ] ) );

	dv = ( drawSoupVert_t * )verts->buffer;

	CL_UpdateLoadingScreen();

	// scan through all the surfaces, but only load patches,
	// not planar faces
	for( i = 0; i < count; i++, in++ ) {
		if( LittleLong( in->surfaceType ) != MST_PATCH ) {
			continue;		// ignore other surfaces
		}

		shaderNum = LittleLong( in->shaderNum );
		if( shaderNum < 0 || shaderNum >= cm.numShaders ) {
			Com_Error( ERR_DROP, "CMod_LoadPatches: bad shaderNum: %i", shaderNum );
		}
		if( !( cm.shaders[ shaderNum ].contentFlags & CONTENTS_SOLID ) && !( cm.shaders[ shaderNum ].contentFlags & CONTENTS_PLAYERCLIP ) &&
			!( cm.shaders[ shaderNum ].contentFlags & CONTENTS_MONSTERCLIP ) && !( cm.shaders[ shaderNum ].contentFlags & CONTENTS_CAMERACLIP ) &&
			!( cm.shaders[ shaderNum ].contentFlags & CONTENTS_WEAPONCLIP ) ) {
			cm.surfaces[ i ] = NULL;
			continue;
		}

		cm.surfaces[ i ] = patch = Hunk_Alloc( sizeof( *patch ) );

		// load the full drawverts onto the stack
		width = LittleLong( in->patchWidth );
		height = LittleLong( in->patchHeight );
		c = width * height;
		if( c > MAX_PATCH_VERTS ) {
			Com_Error( ERR_DROP, "ParseMesh: MAX_PATCH_VERTS" );
		}

		dv_p = dv + LittleLong( in->firstVert );
		for( j = 0; j < c; j++, dv_p++ ) {
			points[ j ][ 0 ] = LittleFloat( &dv_p->xyz[ 0 ] );
			points[ j ][ 1 ] = LittleFloat( &dv_p->xyz[ 1 ] );
			points[ j ][ 2 ] = LittleFloat( &dv_p->xyz[ 2 ] );
		}

		patch->contents = cm.shaders[ shaderNum ].contentFlags;
		patch->surfaceFlags = cm.shaders[ shaderNum ].surfaceFlags;
		patch->subdivisions = cm.shaders[ shaderNum ].subdivisions;
		if( patch->subdivisions < 16 ) {
			patch->subdivisions = 16;
		}

		// create the internal facet structure
		patch->pc = CM_GeneratePatchCollide( width, height, points, patch->subdivisions );
		CL_UpdateLoadingScreen();
	}
}

//==================================================================

int CM_Checksum( dheader_t *header ) {
	return header->checksum;
}

void CM_LoadLump( fileHandle_t handle, lump_t *lump, gamelump_t *glump ) {
	glump->buffer = NULL;
	glump->length = lump->filelen;
	if( glump->length ) {
		glump->buffer = Hunk_AllocateTempMemory( lump->filelen );
		if( FS_Seek( handle, lump->fileofs, FS_SEEK_SET ) ) {
			Com_Error( ERR_DROP, "CM_LoadLump: Error seeking to lump." );
		}
		FS_Read( glump->buffer, lump->filelen, handle );
	}
}

void CM_FreeLump( gamelump_t *lump ) {
	if ( lump->buffer ) {
		Hunk_FreeTempMemory( lump->buffer );
		lump->buffer = NULL;
		lump->length = 0;
	}
}

/*
==================
CM_ClipHandleToModel
==================
*/
cmodel_t	*CM_ClipHandleToModel( clipHandle_t handle ) {
	if ( handle < 0 ) {
		Com_Error( ERR_DROP, "CM_ClipHandleToModel: bad handle %i", handle );
	}
	if ( handle < cm.numSubModels ) {
		return &cm.cmodels[handle];
	}
	if ( handle == BOX_MODEL_HANDLE ) {
		return &box_model;
	}
	if ( handle < MAX_SUBMODELS ) {
		Com_Error( ERR_DROP, "CM_ClipHandleToModel: bad handle %i < %i < %i",
			cm.numSubModels, handle, MAX_SUBMODELS );
	}
	Com_Error( ERR_DROP, "CM_ClipHandleToModel: bad handle %i", handle + MAX_SUBMODELS );

	return NULL;

}

/*
==================
CM_InlineModel
==================
*/
clipHandle_t	CM_InlineModel( int index ) {
	if ( index < 0 || index >= cm.numSubModels ) {
		Com_Error (ERR_DROP, "CM_InlineModel: bad number");
	}
	return index;
}

#ifdef ALICE_VITA
// Registration-only bounds for cgame. Mixed leaves need both the
// *final* facet planes for sweeps and the patch box for position tests.
// Missing axial planes deliberately leave the relevant side unbounded.
// This does not enable the separate brush-only shortcut inside CM.
static int CM_ClientPatchBounds( const cLeaf_t *leaf, vec3_t mins, vec3_t maxs, int *contents ) {
	if ( !leaf->numLeafSurfaces ) return 0;
	VectorSet( mins, FLT_MAX, FLT_MAX, FLT_MAX );
	VectorSet( maxs, -FLT_MAX, -FLT_MAX, -FLT_MAX );
	*contents = 0;
	for ( int i = 0; i < leaf->numLeafBrushes; ++i ) {
		const cbrush_t *brush = cm.brushes + cm.leafbrushes[leaf->firstLeafBrush + i];
		if ( !brush->axialBounds ) return 0;
		*contents |= brush->contents;
		for ( int k = 0; k < 3; ++k ) {
			float lo = brush->bounds[0][k], hi = brush->bounds[1][k];
			if ( !( lo >= -65536 && hi <= 65536 && lo <= hi ) ) return 0;
			if ( lo < mins[k] ) mins[k] = lo;
			if ( hi > maxs[k] ) maxs[k] = hi;
		}
	}
	for ( int i = 0; i < leaf->numLeafSurfaces; ++i ) {
		const cPatch_t *patch = cm.surfaces[cm.leafsurfaces[leaf->firstLeafSurface + i]];
		if ( !patch || !patch->pc || !patch->pc->numFacets ) return 0;
		*contents |= patch->contents;
		for ( int k = 0; k < 3; ++k ) {
			float lo = patch->pc->sweep[0][k], hi = patch->pc->sweep[1][k];
			float a = patch->pc->bounds[0][k], b = patch->pc->bounds[1][k];
			if ( !( lo >= -FLT_MAX && hi <= FLT_MAX && lo <= hi &&
			        a >= -131072.f && b <= 131072.f && a <= b ) ) return 0;
			if ( a < lo ) lo = a;
			if ( b > hi ) hi = b;
			if ( lo < mins[k] ) mins[k] = lo;
			if ( hi > maxs[k] ) maxs[k] = hi;
		}
	}
	return 2;  // CG_InlineMiss must apply the patch-specific magnitude guard.
}

// Export the same brush bounds used by CM_TransformedBoxTrace, once
// during cgame registration. Renderer bounds can omit invisible clips.
int CM_InlineTraceBounds( int index, vec3_t mins, vec3_t maxs, int *contents ) {
	const cmodel_t *model = CM_ClipHandleToModel( CM_InlineModel( index ) );
	if ( !index ) return 0;
	if ( !model->traceBounded ) return CM_ClientPatchBounds( &model->leaf, mins, maxs, contents );
	VectorCopy( model->traceMin, mins );
	VectorCopy( model->traceMax, maxs );
	*contents = 0;
	for ( int i = 0; i < model->leaf.numLeafBrushes; ++i ) {
		int number = cm.leafbrushes[model->leaf.firstLeafBrush + i];
		*contents |= cm.brushes[number].contents;
	}
	return 1;
}
#endif

int		CM_NumClusters( void ) {
	return cm.numClusters;
}

int		CM_NumInlineModels( void ) {
	return cm.numSubModels;
}

#ifdef ALICE_VITA
int CM_MapBrushContents( void ) {
	// Called once during client registration. Include moving submodels,
	// but not the temporary body box at index numBrushes.
	int contents = 0;
	for ( int i = 0; i < cm.numBrushes; ++i )
		contents |= cm.brushes[i].contents;
	return contents;
}
#endif

char	*CM_EntityString( void ) {
	return cm.entityString;
}

int		CM_LeafCluster( int leafnum ) {
	if (leafnum < 0 || leafnum >= cm.numLeafs) {
		Com_Error (ERR_DROP, "CM_LeafCluster: bad number");
	}
	return cm.leafs[leafnum].cluster;
}

int		CM_LeafArea( int leafnum ) {
	if ( leafnum < 0 || leafnum >= cm.numLeafs ) {
		Com_Error (ERR_DROP, "CM_LeafArea: bad number");
	}
	return cm.leafs[leafnum].area;
}

//=======================================================================


/*
===================
CM_InitBoxHull

Set up the planes and nodes so that the six floats of a bounding box
can just be stored out and get a proper clipping hull structure.
===================
*/
void CM_InitBoxHull (void)
{
	int			i;
	int			side;
	cplane_t	*p;
	cbrushside_t	*s;

	box_planes = &cm.planes[cm.numPlanes];

	box_brush = &cm.brushes[cm.numBrushes];
#ifdef ALICE_VITA
	box_brush->axialBounds = 0;
#endif
	box_brush->numsides = 6;
	box_brush->sides = cm.brushsides + cm.numBrushSides;
	box_brush->contents = CONTENTS_BODY;

	box_model.leaf.numLeafBrushes = 1;
//	box_model.leaf.firstLeafBrush = cm.numBrushes;
	box_model.leaf.firstLeafBrush = cm.numLeafBrushes;
	cm.leafbrushes[cm.numLeafBrushes] = cm.numBrushes;

	for (i=0 ; i<6 ; i++)
	{
		side = i&1;

		// brush sides
		s = &cm.brushsides[cm.numBrushSides+i];
		s->plane = 	cm.planes + (cm.numPlanes+i*2+side);
		s->surfaceFlags = 0;

		// planes
		p = &box_planes[i*2];
		p->type = i>>1;
		p->signbits = 0;
		VectorClear (p->normal);
		p->normal[i>>1] = 1;

		p = &box_planes[i*2+1];
		p->type = 3 + (i>>1);
		p->signbits = 0;
		VectorClear (p->normal);
		p->normal[i>>1] = -1;

		SetPlaneSignbits( p );
	}
}

/*
===================
CM_TempBoxModel

To keep everything totally uniform, bounding boxes are turned into small
BSP trees instead of being compared directly.
Capsules are handled differently though.
===================
*/
clipHandle_t CM_TempBoxModel( const vec3_t mins, const vec3_t maxs, int contents ) {
	box_planes[0].dist = maxs[0];
	box_planes[1].dist = -maxs[0];
	box_planes[2].dist = mins[0];
	box_planes[3].dist = -mins[0];
	box_planes[4].dist = maxs[1];
	box_planes[5].dist = -maxs[1];
	box_planes[6].dist = mins[1];
	box_planes[7].dist = -mins[1];
	box_planes[8].dist = maxs[2];
	box_planes[9].dist = -maxs[2];
	box_planes[10].dist = mins[2];
	box_planes[11].dist = -mins[2];

	VectorCopy( mins, box_brush->bounds[0] );
	VectorCopy( maxs, box_brush->bounds[1] );
	box_brush->contents = contents;
#ifdef ALICE_VITA
	VectorCopy( mins, box_model.traceMin );
	VectorCopy( maxs, box_model.traceMax );
	box_model.traceBounded = 1;
#endif

	return BOX_MODEL_HANDLE;
}

/*
===================
CM_ModelBounds
===================
*/
void CM_ModelBounds( clipHandle_t model, vec3_t mins, vec3_t maxs ) {
	cmodel_t	*cmod;

	cmod = CM_ClipHandleToModel( model );
	VectorCopy( cmod->mins, mins );
	VectorCopy( cmod->maxs, maxs );
}

byte *CM_VisibilityPointer( void ) {
	if( !cm.vised ) {
		return NULL;
	}
	return cm.visibility;
}

/*
==================
CM_LoadMap

Loads in the map and all submodels
==================
*/
void CM_LoadMap( const char *name, qboolean clientload, int *checksum ) {
	fileHandle_t	h;
	dheader_t		header;
	gamelump_t		lump;
	gamelump_t		lump2;
	int				length;
	int				i;
	static unsigned	last_checksum;

	CL_UpdateLoadingScreen();
	if( !name || !name[ 0 ] ) {
		Com_Error( ERR_DROP, "CM_LoadMap: NULL name" );
	}

	cm_noAreas = Cvar_Get( "cm_noAreas", "0", CVAR_CHEAT );
	cm_noCurves = Cvar_Get( "cm_noCurves", "0", CVAR_CHEAT );
	cm_playerCurveClip = Cvar_Get( "cm_playerCurveClip", "1", CVAR_ARCHIVE | CVAR_CHEAT );
	Com_DPrintf( "CM_LoadMap( %s, %i )\n", name, clientload );

	if( !strcmp( cm.name, name ) && clientload ) {
		*checksum = last_checksum;
		return;
	}

	// free old stuff
#ifdef ALICE_VITA
	CL_SyncRenderer();
	CM_ClearWorldRays();
	CM_ClearModelMarks();
#endif
	Com_Memset( &cm, 0, sizeof( cm ) );
	CM_ClearLevelPatches();
	CL_UpdateLoadingScreen();

	if( !name[ 0 ] ) {
		cm.numLeafs = 1;
		cm.numClusters = 1;
		cm.numAreas = 1;
		cm.cmodels = Hunk_Alloc( sizeof( *cm.cmodels ) );
		*checksum = 0;
		return;
	}

	//
	// load the file
	//
	length = FS_FOpenFileRead( name, &h, qtrue, qtrue );
	CL_UpdateLoadingScreen();
	if( length <= 0 ) {
		Com_Error( ERR_DROP, "Couldn't load %s", name );
	}

	FS_Read( &header, sizeof( header ), h );
	CL_UpdateLoadingScreen();

	if( bigendian ) {
		for( i = 0; i < sizeof( dheader_t ) / 4; i++ ) {
			( ( int * )&header )[ i ] = LittleLong( ( ( int * )&header )[ i ] );
		}
	}

	last_checksum = *checksum = header.checksum;

	if( header.version != BSP_VERSION ) {
		Com_Error( ERR_DROP, "CM_LoadMap: %s has wrong version number (%i should be %i)"
			, name, header.version, BSP_VERSION );
	}

	// load into heap
	CM_LoadLump( h, &header.lumps[ LUMP_SHADERS ], &lump );
	CMod_LoadShaders( &lump );
	CM_FreeLump( &lump );
	UI_SetLoadingStage( 0 );
	CL_UpdateLoadingScreen();
	CM_LoadLump( h, &header.lumps[ LUMP_PLANES ], &lump );
	CMod_LoadPlanes( &lump );
	CM_FreeLump( &lump );
	CL_UpdateLoadingScreen();
	CM_LoadLump( h, &header.lumps[ LUMP_SURFACES ], &lump );
	CL_UpdateLoadingScreen();
	CM_LoadLump( h, &header.lumps[ LUMP_DRAWVERTS ], &lump2 );
	CL_UpdateLoadingScreen();
	CMod_LoadPatches( &lump, &lump2 );
	CM_FreeLump( &lump2 );
	CM_FreeLump( &lump );
	CL_UpdateLoadingScreen();
	CM_LoadLump( h, &header.lumps[ LUMP_LEAFBRUSHES ], &lump );
	CMod_LoadLeafBrushes( &lump );
	CM_FreeLump( &lump );
	CL_UpdateLoadingScreen();
	CM_LoadLump( h, &header.lumps[ LUMP_LEAFSURFACES ], &lump );
	CMod_LoadLeafSurfaces( &lump );
	CM_FreeLump( &lump );
	CL_UpdateLoadingScreen();
	CM_LoadLump( h, &header.lumps[ LUMP_LEAFS ], &lump );
	CMod_LoadLeafs( &lump );
	CM_FreeLump( &lump );
#ifdef ALICE_VITA
	CMod_CompactPatchRefs();
#endif
	CL_UpdateLoadingScreen();
	CM_LoadLump( h, &header.lumps[ LUMP_NODES ], &lump );
	CMod_LoadNodes( &lump );
	CM_FreeLump( &lump );
	CL_UpdateLoadingScreen();
	CM_LoadLump( h, &header.lumps[ LUMP_BRUSHSIDES ], &lump );
	CMod_LoadBrushSides( &lump );
	CM_FreeLump( &lump );
	CL_UpdateLoadingScreen();
	CM_LoadLump( h, &header.lumps[ LUMP_BRUSHES ], &lump );
	CMod_LoadBrushes( &lump );
#ifdef ALICE_VITA
	cm.traceBounds = Hunk_Alloc( cm.numNodes * sizeof( *cm.traceBounds ) );
	CM_VitaFillTree( &cm, cm.traceBounds );
#endif
	CM_FreeLump( &lump );
	CL_UpdateLoadingScreen();
	CM_LoadLump( h, &header.lumps[ LUMP_MODELS ], &lump );
	CMod_LoadSubmodels( &lump );
	CM_FreeLump( &lump );
	CL_UpdateLoadingScreen();
	CM_LoadLump( h, &header.lumps[ LUMP_ENTITIES ], &lump );
	CMod_LoadEntityString( &lump );
	CM_FreeLump( &lump );
	CL_UpdateLoadingScreen();
	CM_LoadLump( h, &header.lumps[ LUMP_VISIBILITY ], &lump );
	CMod_LoadVisibility( &lump );
	CM_FreeLump( &lump );

	FS_FCloseFile( h );
	CL_UpdateLoadingScreen();

	CM_InitBoxHull();

	CM_FloodAreaConnections();

	// allow this to be cached if it is loaded by the server
	if( !clientload ) {
		Q_strncpyz( cm.name, name, sizeof( cm.name ) );
	}
	UI_SetLoadingStage( 1 );
}
