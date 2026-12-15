// world.c -- world query functions

#include "server.h"

/*
================
SV_ClipHandleForEntity

Returns a headnode that can be used for testing or clipping to a
given entity.  If the entity is a bsp model, the headnode will
be returned, otherwise a custom box tree will be constructed.
================
*/
clipHandle_t SV_ClipHandleForEntity( const gentity_t *ent ) {
	if ( ent->bmodel && ent->solid != SOLID_BBOX ) {
		// explicit hulls in the BSP model
		return CM_InlineModel( ent->s.modelindex );
	}

	// create a temp tree from bounding box sizes
	return CM_TempBoxModel( ent->mins, ent->maxs, ent->contents );
}


/*
===============================================================================

ENTITY CHECKING

To avoid linearly searching through lists of entities during environment testing,
the world is carved up with an evenly spaced, axially aligned bsp tree.  Entities
are kept in chains either at the final leafs, or at the first node that splits
them, which prevents having to deal with multiple fragments of a single entity.

===============================================================================
*/

#ifdef ALICE_VITA
// One cache line per linked box on ARM. Area queries can visit 11,000
// boxes per server tick to return fewer than 100. Only SV_LinkEntity
// publishes new absolute bounds (including after unarchiving an edict).
// The back link points at the incoming link, including the sector head.
typedef struct areaBox_s {
	vec3_t absmin, absmax;
	struct areaBox_s *next, **incoming;
} areaBox_t;
_Static_assert( sizeof(areaBox_t) == 32, "Vita area box size" );
static areaBox_t areaBoxes[MAX_GENTITIES] __attribute__((aligned(32)));

void CM_ClearLinkPaths( void );
int CM_ReuseLinkPath( int number, const vec3_t mins, const vec3_t maxs,
                      const vec3_t oldMins, const vec3_t oldMaxs );
int CM_EntityLeafnums( const vec3_t mins, const vec3_t maxs, int *list, int listsize,
                       int *lastLeaf, int number );
#endif

typedef struct worldSector_s {
	int		axis;		// -1 = leaf node
	float	dist;
	struct worldSector_s	*children[2];
#ifdef ALICE_VITA
	areaBox_t *boxes;
	areaBox_t *suffix;
	unsigned firstBlock;
#endif
#if !defined(ALICE_VITA) || defined(ALICE_VITA_VERIFY_AREA)
	svEntity_t	*entities;
#endif
} worldSector_t;

#define	AREA_DEPTH	4
#define	AREA_NODES	64

worldSector_t	sv_worldSectors[AREA_NODES];
int			sv_numworldSectors;

#ifdef ALICE_VITA
// Each sector keeps an exact ordered list. A suffix (normally the whole
// list) also has a rejection index. Blocks and entity slots are one-based
// in links, zero means "none". Keep the old scan for any unindexed prefix.
typedef struct {
	unsigned mask[3][9], live;
	unsigned short ids[32];
	unsigned short next, prev;
	unsigned left;
} areaBlock_t;
#define AREA_BLOCKS ((MAX_GENTITIES + 31) / 32 + AREA_NODES)
static areaBlock_t areaBlocks[AREA_BLOCKS];
static unsigned short areaSlots[MAX_GENTITIES];
static int areaIndexed;
static unsigned areaUsed, areaFree;

// Monotone (including across zero), with 8 repeating bins. The ninth
// means "any", also used for non-finite, inverted or very large queries.
static unsigned SV_AreaBin( float lo, float hi ) {
	if ( !(lo >= -32768 && hi <= 32768 && lo <= hi) ) return 8;
	int a = (int)lo >> 8, b = (int)hi >> 8;
	return b - a <= 1 ? (unsigned)a & 7u : 8;
}

static void SV_IndexBox( areaBlock_t *block, int bit, const areaBox_t *box ) {
	int id = box - areaBoxes;
	unsigned mask = 1u << bit;
	block->ids[bit] = id;
	block->live |= mask;
	areaSlots[id] = 1 + (block - areaBlocks) * 32 + bit;
	for ( int k = 0; k < 3; ++k ) {
		float lo = box->absmin[k], hi = box->absmax[k];
		int first = 0, last = 7;
		if ( lo >= -32768 && hi <= 32768 && lo <= hi ) {
			// A query starting one bin below may reach our first bin.
			first = ((int)lo >> 8) - 1;
			last = (int)hi >> 8;
			if ( last - first > 7 ) last = first + 7;
		}
		for ( int b = first; b <= last; ++b )
			block->mask[k][(unsigned)b & 7u] |= mask;
		block->mask[k][8] |= mask;
	}
}

// A block grows towards bit zero. Bit positions never get recycled until
// the block is empty, so unlink only has to clear live. ctz always gives
// exactly the same order as following the incoming links.
static void SV_IndexHead( worldSector_t *node, areaBox_t *box ) {
	if ( box->next != node->suffix ) return;
	unsigned head = node->firstBlock;
	areaBlock_t *block = head ? &areaBlocks[head - 1] : NULL;
	if ( !block || !block->left ) {
		unsigned i;
		if ( areaFree ) {
			i = areaFree;
			areaFree = areaBlocks[i - 1].next;
		} else {
			if ( areaUsed == AREA_BLOCKS ) return;
			i = ++areaUsed;
		}
		if ( head ) block->prev = i;
		block = &areaBlocks[i - 1];
		memset( block, 0, sizeof(*block) );
		block->next = head;
		block->left = 32;
		node->firstBlock = i;
	}
	SV_IndexBox( block, --block->left, box );
	node->suffix = box;
}

static void SV_DropSlot( worldSector_t *node, areaBox_t *box, unsigned slot ) {
	--slot;
	areaBlock_t *block = &areaBlocks[slot >> 5];
	block->live &= ~(1u << (slot & 31));
	areaSlots[box - areaBoxes] = 0;
	if ( box == node->suffix ) node->suffix = box->next;
	if ( !block->live ) {
		if ( block->prev ) areaBlocks[block->prev - 1].next = block->next;
		else node->firstBlock = block->next;
		if ( block->next ) areaBlocks[block->next - 1].prev = block->prev;
		block->next = areaFree;
		areaFree = (slot >> 5) + 1;
	}
}

static void SV_IndexAreas( void ) {
	// Initial lists may be divided anywhere into runs of at most 32.
	// At most ceil(MAX_GENTITIES / 32) + one partial block per sector.
	for ( int i = 0; i < sv_numworldSectors; ++i ) {
		worldSector_t *node = &sv_worldSectors[i];
		areaBox_t *box = node->suffix = node->boxes;
		unsigned prev = 0;
		while ( box ) {
			areaBlock_t *block = &areaBlocks[areaUsed++];
			memset( block, 0, sizeof(*block) );
			block->prev = prev;
			if ( prev ) areaBlocks[prev - 1].next = areaUsed;
			else node->firstBlock = areaUsed;
			prev = areaUsed;
			for ( int b = 0; box && b < 32; ++b, box = box->next )
				SV_IndexBox( block, b, box );
		}
	}
	areaIndexed = 1;
}
#endif


/*
===============
SV_SectorList_f
===============
*/
void SV_SectorList_f( void ) {
	int				i, c;
	worldSector_t	*sec;
#ifndef ALICE_VITA
	svEntity_t		*ent;
#endif

	for ( i = 0 ; i < AREA_NODES ; i++ ) {
		sec = &sv_worldSectors[i];

		c = 0;
#ifdef ALICE_VITA
		for ( areaBox_t *box = sec->boxes; box; box = box->next ) {
#else
		for ( ent = sec->entities ; ent ; ent = ent->nextEntityInWorldSector ) {
#endif
			c++;
		}
		Com_Printf( "sector %i: %i entities\n", i, c );
	}
}

/*
===============
SV_CreateworldSector

Builds a uniformly subdivided tree for the given world size
===============
*/
worldSector_t *SV_CreateworldSector( int depth, vec3_t mins, vec3_t maxs ) {
	worldSector_t	*anode;
	vec3_t		size;
	vec3_t		mins1, maxs1, mins2, maxs2;

	anode = &sv_worldSectors[sv_numworldSectors];
	sv_numworldSectors++;

	if (depth == AREA_DEPTH) {
		anode->axis = -1;
		anode->children[0] = anode->children[1] = NULL;
		return anode;
	}

	VectorSubtract (maxs, mins, size);
	if (size[0] > size[1]) {
		anode->axis = 0;
	} else {
		anode->axis = 1;
	}

	anode->dist = 0.5 * (maxs[anode->axis] + mins[anode->axis]);
	VectorCopy (mins, mins1);
	VectorCopy (mins, mins2);
	VectorCopy (maxs, maxs1);
	VectorCopy (maxs, maxs2);

	maxs1[anode->axis] = mins2[anode->axis] = anode->dist;

	anode->children[0] = SV_CreateworldSector (depth+1, mins2, maxs2);
	anode->children[1] = SV_CreateworldSector (depth+1, mins1, maxs1);

	return anode;
}

/*
===============
SV_ClearWorld

===============
*/
void SV_ClearWorld( void ) {
	clipHandle_t	h;
	vec3_t			mins, maxs;
	int				i, num;
	char			name[10];

	memset( sv_worldSectors, 0, sizeof(sv_worldSectors) );
#ifdef ALICE_VITA
	CM_ClearLinkPaths();
	memset( areaBoxes, 0, sizeof(areaBoxes) );
	memset( areaSlots, 0, sizeof(areaSlots) );
	areaIndexed = 0;
	areaUsed = areaFree = 0;
#endif
	sv_numworldSectors = 0;

	// get world map bounds
	h = CM_InlineModel( 0 );
	CM_ModelBounds( h, mins, maxs );
	SV_CreateworldSector( 0, mins, maxs );

	num = CM_NumInlineModels();
	for ( i = 1 ; i < num ; i++ ) {
		sprintf( name, "*%i", i );
		SV_ModelIndex( name );
	}
}

/*
===============
SV_UnlinkEntity

===============
*/
static void SV_DetachEntity( gentity_t *gEnt, svEntity_t *ent ) {
#if !defined(ALICE_VITA) || defined(ALICE_VITA_VERIFY_AREA)
	svEntity_t		*scan;
#endif
	worldSector_t	*ws;

	gEnt->linked = qfalse;

	ws = ent->worldSector;
	if ( !ws ) {
		return;		// not linked in anywhere
	}
	ent->worldSector = NULL;

#ifdef ALICE_VITA
	areaBox_t *box = &areaBoxes[ent - sv.svEntities];
	unsigned slot = areaSlots[box - areaBoxes];
	if ( slot ) SV_DropSlot( ws, box, slot );
	if ( box->incoming ) {
		*box->incoming = box->next;
		if ( box->next ) box->next->incoming = box->incoming;
		box->next = NULL;
		box->incoming = NULL;
	}
#endif
#if !defined(ALICE_VITA) || defined(ALICE_VITA_VERIFY_AREA)
	if ( ws->entities == ent ) {
		ws->entities = ent->nextEntityInWorldSector;
		return;
	}

	for ( scan = ws->entities ; scan ; scan = scan->nextEntityInWorldSector ) {
		if ( scan->nextEntityInWorldSector == ent ) {
			scan->nextEntityInWorldSector = ent->nextEntityInWorldSector;
			return;
		}
	}

	Com_Printf( "WARNING: SV_UnlinkEntity: not found in worldSector\n" );
#endif
}


void SV_UnlinkEntity( gentity_t *gEnt ) {
	SV_DetachEntity( gEnt, SV_SvEntityForGentity( gEnt ) );
}


/*
===============
SV_LinkEntity

===============
*/
#define MAX_TOTAL_ENT_LEAFS		128
void SV_LinkEntity( gentity_t *gEnt ) {
	gentity_t *gEnt_a = gEnt;
	worldSector_t	*node;
	int			leafs[MAX_TOTAL_ENT_LEAFS];
	int			cluster;
	int			num_leafs;
	int			i;
	int			area;
	int			lastLeaf;
	svEntity_t	*ent;

	ent = SV_SvEntityForGentity( gEnt );

#ifdef ALICE_VITA
	int number = gEnt->s.number; // validated above
	areaBox_t *published = &areaBoxes[number];
	worldSector_t *prior = ent->worldSector;
	// Delay detachment only over the local, callback-free solid and
	// bounds calculations. The old area box remains authoritative.
	int relink = sv.state == SS_GAME && prior && published->incoming && gEnt->inuse;
	if ( !relink )
#endif
	if ( ent->worldSector ) {
		SV_DetachEntity( gEnt, ent );
	}

	if ( !gEnt->inuse ) {
		return;
	}

	// encode the size into the entityState_t for client prediction
	if ( gEnt_a->solid == SOLID_TRIGGER ) {
		gEnt->s.solid = 0;
	} else if ( gEnt->solid == SOLID_BBOX ) {
		if ( !gEnt->contents || gEnt->contents == CONTENTS_SHOOTABLE_ONLY || gEnt->contents == CONTENTS_CORPSE ||
			( gEnt->mins[0] > 0 ) || ( gEnt->maxs[0] < 0 ) || ( gEnt->mins[1] > 0 ) || ( gEnt->maxs[1] < 0 ) ) {
			gEnt->s.solid = 0;
		} else {
			gEnt->s.solid = BoundingBoxToInteger( gEnt->mins, gEnt->maxs );
		}
	} else if ( gEnt->solid == SOLID_BSP ) {
		if ( gEnt->contents != -1 && ( gEnt->contents & ( CONTENTS_SHOOTABLE_ONLY | CONTENTS_CORPSE ) ) ) {
			gEnt->s.solid = 0;
		} else {
			gEnt->s.solid = SOLID_BMODEL;		// a solid_box will never create this value
		}
	} else {
		gEnt->s.solid = gEnt->solid;
	}

	// set the abs box
	if ( gEnt->solid == SOLID_BSP && ( gEnt->currentAngles[0] || gEnt->currentAngles[1] || gEnt->currentAngles[2] ) ) {
		// expand for rotation
		VectorCopy( gEnt->mins, gEnt->absmin );
		VectorCopy( gEnt->maxs, gEnt->absmax );
		CalculateRotatedBounds2( gEnt->s.mat, gEnt->absmin, gEnt->absmax );
		gEnt->absmin[0] += gEnt->s.origin[0];
		gEnt->absmin[1] += gEnt->s.origin[1];
		gEnt->absmin[2] += gEnt->s.origin[2];
		gEnt->absmax[0] += gEnt->s.origin[0];
		gEnt->absmax[1] += gEnt->s.origin[1];
		gEnt->absmax[2] += gEnt->s.origin[2];
	} else {
		// normal
		VectorAdd( gEnt->mins, gEnt->currentOrigin, gEnt->absmin );
		VectorAdd( gEnt->maxs, gEnt->currentOrigin, gEnt->absmax );
	}

	// because movement is clipped an epsilon away from an actual edge,
	// we must fully check even when bounding boxes don't quite touch
	gEnt->absmin[0] -= 1;
	gEnt->absmin[1] -= 1;
	gEnt->absmin[2] -= 1;
	gEnt->absmax[0] += 1;
	gEnt->absmax[1] += 1;
	gEnt->absmax[2] += 1;

#ifdef ALICE_VITA
	if ( relink ) {
		int reuse = CM_ReuseLinkPath( number, gEnt->absmin, gEnt->absmax,
		                              published->absmin, published->absmax );
		if ( reuse == 2 ) {
			// Bit-identical box on the same map. Detach and prepend in
			// the original order unless we already occupy the head.
			gEnt->areanum = ent->areanum;
			gEnt->linkcount++;
			if ( prior->boxes == published ) {
				gEnt->linked = qtrue;
				return;
			}
			SV_DetachEntity( gEnt, ent );
			node = prior;
			goto prepend;
		}
		SV_DetachEntity( gEnt, ent );
		if ( reuse ) {
			gEnt->areanum = ent->areanum;
			goto linkSector;
		}
	}
#endif

	// link to PVS leafs
	ent->numClusters = 0;
	ent->lastCluster = 0;
	ent->areanum = -1;
	ent->areanum2 = -1;

	//get all leafs, including solids
#ifdef ALICE_VITA
	num_leafs = CM_EntityLeafnums( gEnt->absmin, gEnt->absmax,
		leafs, MAX_TOTAL_ENT_LEAFS, &lastLeaf, number );
#else
	num_leafs = CM_BoxLeafnums( gEnt->absmin, gEnt->absmax,
		leafs, MAX_TOTAL_ENT_LEAFS, &lastLeaf );
#endif

	// if none of the leafs were inside the map, the
	// entity is outside the world and can be considered unlinked
	if ( !num_leafs ) {
		return;
	}

	// set areas, even from clusters that don't fit in the entity array
	for (i=0 ; i<num_leafs ; i++) {
		area = CM_LeafArea (leafs[i]);
		if (area != -1) {
			// doors may legally straggle two areas,
			// but nothing should evern need more than that
			if (ent->areanum != -1 && ent->areanum != area) {
				if (ent->areanum2 != -1 && ent->areanum2 != area && sv.state == SS_LOADING && gEnt->s.parent == ENTITYNUM_NONE) {
					Com_DPrintf ("Object %i touching 3 areas at %.2f %.2f %.2f with absmin %.2f %.2f %.2f and absmax %.2f %.2f %.2f\n",
					gEnt->s.number, gEnt->s.origin[0], gEnt->s.origin[1], gEnt->s.origin[2],
					gEnt->absmin[0], gEnt->absmin[1], gEnt->absmin[2],
					gEnt->absmax[0], gEnt->absmax[1], gEnt->absmax[2]);
				}
				ent->areanum2 = area;
			} else {
				ent->areanum = area;
			}
		}
	}

	gEnt->areanum = ent->areanum;

	// store as many explicit clusters as we can
	ent->numClusters = 0;
	for (i=0 ; i < num_leafs ; i++) {
		cluster = CM_LeafCluster( leafs[i] );
		if ( cluster != -1 ) {
			ent->clusternums[ent->numClusters++] = cluster;
			if ( ent->numClusters == MAX_ENT_CLUSTERS ) {
				break;
			}
		}
	}

	// store off a last cluster if we need to
	if ( i != num_leafs ) {
		ent->lastCluster = CM_LeafCluster( lastLeaf );
	}

#ifdef ALICE_VITA
linkSector:
#endif
	gEnt->linkcount++;

	// find the first world sector node that the ent's box crosses
	node = sv_worldSectors;
	while (1)
	{
		if (node->axis == -1)
			break;
		if ( gEnt->absmin[node->axis] > node->dist)
			node = node->children[0];
		else if ( gEnt->absmax[node->axis] < node->dist)
			node = node->children[1];
		else
			break;		// crosses the node
	}

	// link it in
#ifdef ALICE_VITA
	VectorCopy( gEnt->absmin, published->absmin );
	VectorCopy( gEnt->absmax, published->absmax );
prepend:
#endif
	ent->worldSector = node;
#ifdef ALICE_VITA
	areaBox_t *box = published;
	box->next = node->boxes;
	if ( box->next ) box->next->incoming = &box->next;
	box->incoming = &node->boxes;
	node->boxes = box;
	if ( areaIndexed ) SV_IndexHead( node, box );
#endif
#if !defined(ALICE_VITA) || defined(ALICE_VITA_VERIFY_AREA)
	ent->nextEntityInWorldSector = node->entities;
	node->entities = ent;
#endif

	gEnt->linked = qtrue;
}

/*
============================================================================

AREA QUERY

Fills in a list of all entities who's absmin / absmax intersects the given
bounds.  This does NOT mean that they actually touch in the case of bmodels.
============================================================================
*/

typedef struct {
	const float	*mins;
	const float	*maxs;
	int			*list;
	int			count, maxcount;
#ifdef ALICE_VITA
	unsigned bin[3];
#endif
} areaParms_t;

#ifdef ALICE_VITA
static inline int SV_AreaHit( const areaBox_t *box, const areaParms_t *ap ) {
	return !( box->absmin[0] > ap->maxs[0] || box->absmin[1] > ap->maxs[1] ||
	          box->absmin[2] > ap->maxs[2] || box->absmax[0] < ap->mins[0] ||
	          box->absmax[1] < ap->mins[1] || box->absmax[2] < ap->mins[2] );
}

static int SV_AreaSuffix( const worldSector_t *node, areaParms_t *ap ) {
#ifdef ALICE_VITA_VERIFY_AREA
	const areaBox_t *sequential = node->suffix;
	static unsigned checked, full, tested;
#endif
	for ( unsigned i = node->firstBlock; i; ) {
		const areaBlock_t *block = &areaBlocks[i - 1];
		i = block->next;
		unsigned hits = block->live & block->mask[0][ap->bin[0]] &
		                block->mask[1][ap->bin[1]] & block->mask[2][ap->bin[2]];
#ifdef ALICE_VITA_VERIFY_AREA
		full += __builtin_popcount( block->live );
		tested += __builtin_popcount( hits );
#endif
		while ( hits ) {
			int id = block->ids[__builtin_ctz( hits )];
			hits &= hits - 1;
			if ( !SV_AreaHit( &areaBoxes[id], ap ) ) continue;
#ifdef ALICE_VITA_VERIFY_AREA
			while ( sequential && !SV_AreaHit( sequential, ap ) ) sequential = sequential->next;
			if ( sequential != &areaBoxes[id] ) Com_Error( ERR_FATAL, "Vita filtered area order" );
			sequential = sequential->next;
#endif
			if ( ap->count == ap->maxcount ) {
				Com_Printf( "SV_AreaEntities: MAXCOUNT\n" );
				return 0;
			}
			ap->list[ap->count++] = id;
		}
	}
#ifdef ALICE_VITA_VERIFY_AREA
	for ( ; sequential; sequential = sequential->next )
		if ( SV_AreaHit( sequential, ap ) ) Com_Error( ERR_FATAL, "Vita filtered area missing box" );
	if ( !( ++checked & 8191u ) )
		Com_Printf( "SECTOR PROOF: suffixes=%u full=%u tested=%u\n", checked, full, tested );
#endif
	return 1;
}
#endif


/*
====================
SV_AreaEntities_r

====================
*/
void SV_AreaEntities_r( worldSector_t *node, areaParms_t *ap ) {
#ifdef ALICE_VITA
#ifdef ALICE_VITA_VERIFY_AREA
	// Check the complete list before filtering, including rejected boxes
	// and those beyond maxcount. Touching edges must keep their order.
	static unsigned checked;
	svEntity_t *ref = node->entities;
	areaBox_t **incoming = &node->boxes;
	for ( areaBox_t *box = node->boxes; box; box = box->next ) {
		if ( !ref || ref - sv.svEntities != box - areaBoxes || box->incoming != incoming )
			Com_Error( ERR_FATAL, "Vita area link mismatch" );
		gentity_t *live = SV_GEntityForSvEntity( ref );
		if ( memcmp( live->absmin, box->absmin, sizeof(vec3_t) ) ||
		     memcmp( live->absmax, box->absmax, sizeof(vec3_t) ) )
			Com_Error( ERR_FATAL, "Vita area bounds mismatch at %d", (int)(box - areaBoxes) );
		ref = ref->nextEntityInWorldSector;
		incoming = &box->next;
		if ( ++checked % 1048576 == 0 )
			Com_Printf( "AREA PROOF: boxes=%u\n", checked );
	}
	if ( ref ) Com_Error( ERR_FATAL, "Missing Vita area link" );
#endif
	for ( const areaBox_t *gcheck = node->boxes; gcheck != node->suffix; gcheck = gcheck->next ) {
		if ( !SV_AreaHit( gcheck, ap ) ) continue;
#else
	svEntity_t	*check, *next;
	gentity_t *gcheck;

	for ( check = node->entities  ; check ; check = next ) {
		next = check->nextEntityInWorldSector;

		gcheck = SV_GEntityForSvEntity( check );

		if ( gcheck->absmin[0] > ap->maxs[0]
		|| gcheck->absmin[1] > ap->maxs[1]
		|| gcheck->absmin[2] > ap->maxs[2]
		|| gcheck->absmax[0] < ap->mins[0]
		|| gcheck->absmax[1] < ap->mins[1]
		|| gcheck->absmax[2] < ap->mins[2]) {
			continue;
		}

#endif
		if ( ap->count == ap->maxcount ) {
			Com_Printf ("SV_AreaEntities: MAXCOUNT\n");
			return;
		}

#ifdef ALICE_VITA
		ap->list[ap->count] = gcheck - areaBoxes;
#else
		ap->list[ap->count] = check - sv.svEntities;
#endif
		ap->count++;
	}

#ifdef ALICE_VITA
	if ( node->suffix && !SV_AreaSuffix( node, ap ) ) return;
#endif

	if (node->axis == -1) {
		return;		// terminal node
	}

	// recurse down both sides
	if ( ap->maxs[node->axis] > node->dist ) {
		SV_AreaEntities_r ( node->children[0], ap );
	}
	if ( ap->mins[node->axis] < node->dist ) {
		SV_AreaEntities_r ( node->children[1], ap );
	}
}

/*
================
SV_AreaEntities
================
*/
int SV_AreaEntities( const vec3_t mins, const vec3_t maxs, int *entityList, int maxcount ) {
	areaParms_t		ap;

	ap.mins = mins;
	ap.maxs = maxs;
	ap.list = entityList;
	ap.count = 0;
	ap.maxcount = maxcount;

#ifdef ALICE_VITA
	if ( !areaIndexed && sv.state == SS_GAME ) SV_IndexAreas();
	for ( int k = 0; k < 3; ++k ) ap.bin[k] = SV_AreaBin( mins[k], maxs[k] );
#endif
	SV_AreaEntities_r( sv_worldSectors, &ap );

	return ap.count;
}


//===========================================================================


typedef struct {
	vec3_t		boxmins, boxmaxs;// enclose the test object along entire move
	const float	*mins;
	const float *maxs;	// size of the moving object
	const float	*start;
	vec3_t		end;
	trace_t		trace;
	int			passEntityNum;
	int			contentmask;
	qboolean	cylinder;
} moveclip_t;


/*
====================
SV_ClipToEntity

====================
*/
void SV_ClipToEntity( trace_t *trace, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int entityNum, int contentmask ) {
	gentity_t	*touch;
	clipHandle_t	clipHandle;
	float			*origin, *angles;

	touch = SV_GentityNum( entityNum );

	memset(trace, 0, sizeof(trace_t));

	// if it doesn't have any brushes of a type we
	// are looking for, ignore it
	if ( ! ( contentmask & touch->contents ) ) {
		trace->fraction = 1.0;
		return;
	}

	// might intersect, so do an exact clip
	clipHandle = SV_ClipHandleForEntity (touch);

	origin = touch->currentOrigin;
	angles = touch->currentAngles;

	if ( !touch->bmodel || touch->solid == SOLID_BBOX ) {
		angles = vec3_origin;	// boxes don't rotate
	}

	CM_TransformedBoxTrace ( trace, (float *)start, (float *)end,
		(float *)mins, (float *)maxs, clipHandle,  contentmask,
		origin, angles, qfalse);

	if ( trace->fraction < 1 || trace->startsolid ) {
		trace->entityNum = touch->s.number;
	}
}


/*
====================
SV_ClipMoveToEntities

====================
*/
void SV_ClipMoveToEntities( moveclip_t *clip ) {
	int			i, num;
	int			touchlist[MAX_GENTITIES];
	gentity_t *touch;
	int			passOwnerNum;
	trace_t		trace;
	clipHandle_t	clipHandle;
	float		*origin, *angles;

	num = SV_AreaEntities( clip->boxmins, clip->boxmaxs, touchlist, MAX_GENTITIES);

	if ( clip->passEntityNum != ENTITYNUM_NONE ) {
		passOwnerNum = ( SV_GentityNum( clip->passEntityNum ) )->ownerNum;
		if ( passOwnerNum == ENTITYNUM_NONE ) {
			passOwnerNum = -1;
		}
	} else {
		passOwnerNum = -1;
	}

	for ( i=0 ; i<num ; i++ ) {
		if ( clip->trace.allsolid ) {
			return;
		}
		touch = SV_GentityNum( touchlist[i] );

		if ( touch->solid == SOLID_NOT || touch->solid == SOLID_TRIGGER ) {
			continue;
		}

		// see if we should ignore this entity
		if ( clip->passEntityNum != ENTITYNUM_NONE ) {
			if ( touchlist[i] == clip->passEntityNum ) {
				continue;	// don't clip against the pass entity
			}
			if ( touchlist[i] == passOwnerNum ) {
				continue;
			}
			if ( touch->ownerNum == clip->passEntityNum ) {
				continue;	// don't clip against own missiles
			}
			if ( touch->ownerNum == passOwnerNum ) {
				continue;	// don't clip against other missiles from our owner
			}
		}

		// if it doesn't have any brushes of a type we
		// are looking for, ignore it
		if ( ! ( clip->contentmask & touch->contents ) ) {
			continue;
		}

		// might intersect, so do an exact clip
		clipHandle = SV_ClipHandleForEntity (touch);

		origin = touch->currentOrigin;
		angles = touch->currentAngles;

		if ( !touch->bmodel || touch->solid == SOLID_BBOX ) {
			angles = vec3_origin;	// boxes don't rotate
		}

		CM_TransformedBoxTrace ( &trace, (float *)clip->start, (float *)clip->end,
			(float *)clip->mins, (float *)clip->maxs, clipHandle,  clip->contentmask,
			origin, angles, clip->cylinder);

		if ( trace.allsolid ) {
			clip->trace.allsolid = qtrue;
			clip->trace.entityNum = touch->s.number;
			trace.entityNum = touch->s.number;
		} else if ( trace.startsolid ) {
			clip->trace.startsolid = qtrue;
			clip->trace.entityNum = touch->s.number;
			trace.entityNum = touch->s.number;
		}

		if ( trace.fraction < clip->trace.fraction ) {
			qboolean	oldStart;

			// make sure we keep a startsolid from a previous trace
			oldStart = clip->trace.startsolid;

			trace.entityNum = touch->s.number;
			clip->trace = trace;
			clip->trace.startsolid |= oldStart;
		}
	}
}


/*
==================
SV_Trace

Moves the given mins/maxs volume through the world from start to end.
passEntityNum and entities owned by passEntityNum are explicitly not checked.
==================
*/
void SV_Trace( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int contentmask, qboolean cylinder ) {
	moveclip_t	clip;
	int			i;

	if ( !mins ) {
		mins = vec3_origin;
	}
	if ( !maxs ) {
		maxs = vec3_origin;
	}

	memset ( &clip, 0, sizeof ( moveclip_t ) );

	// clip to world
	CM_BoxTrace( &clip.trace, start, end, mins, maxs, 0, contentmask, cylinder );
	clip.trace.entityNum = clip.trace.fraction != 1.0 ? ENTITYNUM_WORLD : ENTITYNUM_NONE;
	if ( clip.trace.startsolid ) {
		clip.trace.entityNum = ENTITYNUM_WORLD;
	}
	if ( clip.trace.fraction == 0 ) {
		*results = clip.trace;
		return;		// blocked immediately by the world
	}

	clip.contentmask = contentmask;
	clip.start = start;
//	VectorCopy( clip.trace.endpos, clip.end );
	VectorCopy( end, clip.end );
	clip.mins = mins;
	clip.maxs = maxs;
	clip.passEntityNum = passEntityNum;
	clip.cylinder = cylinder;

	// create the bounding box of the entire move
	// we can limit it to the part of the move not
	// already clipped off by the world, which can be
	// a significant savings for line of sight and shot traces
	for ( i=0 ; i<3 ; i++ ) {
		if ( end[i] > start[i] ) {
			clip.boxmins[i] = clip.start[i] + clip.mins[i] - 1;
			clip.boxmaxs[i] = clip.end[i] + clip.maxs[i] + 1;
		} else {
			clip.boxmins[i] = clip.end[i] + clip.mins[i] - 1;
			clip.boxmaxs[i] = clip.start[i] + clip.maxs[i] + 1;
		}
	}

	// clip to other solid entities
	SV_ClipMoveToEntities ( &clip );

	*results = clip.trace;
}


/*
=============
SV_PointContents
=============
*/
int SV_PointContents( const vec3_t p, int passEntityNum ) {
	int			touch[MAX_GENTITIES];
	gentity_t *hit;
	int			i, num;
	int			contents, c2;
	clipHandle_t	clipHandle;

	// get base contents from world
	contents = CM_PointContents( p, 0 );

	// or in contents from all the other entities
	num = SV_AreaEntities( p, p, touch, MAX_GENTITIES );

	for ( i=0 ; i<num ; i++ ) {
		if ( touch[i] == passEntityNum ) {
			continue;
		}
		hit = SV_GentityNum( touch[i] );
		if ( !hit->contents ) {
			continue;
		}
		// might intersect, so do an exact clip
		clipHandle = SV_ClipHandleForEntity( hit );

		c2 = CM_TransformedPointContents (p, clipHandle, hit->s.origin, hit->s.angles);

		contents |= c2;
	}

	return contents;
}

#ifdef ALICE_VITA
// A world hit is conclusive only when the caller ignores the identity of
// the blocker. An unobstructed ray still needs the live entity checks,
// including ownership and rotated submodels. startsolid alone is not a hit.
qboolean SV_ClearLine( const vec3_t start, const vec3_t end, int pass, int mask ) {
	int world = CM_VitaRayBlocked( start, end, mask );
	qboolean clear = qfalse;
	if ( !world ) {
		moveclip_t clip = {0};
		clip.trace.fraction = 1;
		clip.contentmask = mask;
		clip.start = start;
		VectorCopy( end, clip.end );
		clip.mins = clip.maxs = vec3_origin;
		clip.passEntityNum = pass;
		for ( int i = 0; i < 3; ++i ) {
			clip.boxmins[i] = (end[i] > start[i] ? start[i] : end[i]) - 1;
			clip.boxmaxs[i] = (end[i] > start[i] ? end[i] : start[i]) + 1;
		}
		SV_ClipMoveToEntities( &clip );
		clear = clip.trace.fraction == 1 ? qtrue : qfalse;
	}
#ifdef ALICE_VITA_VERIFY_TARGETS
	static unsigned calls, blocked, visible;
	trace_t ref;
	SV_Trace( &ref, start, vec3_origin, vec3_origin, end, pass, mask, qfalse );
	if ( (ref.fraction == 1) != (clear == qtrue) )
		Com_Error( ERR_FATAL, "Target line mismatch %d %d %f", pass, mask, ref.fraction );
	blocked += world;
	visible += clear;
	if ( !(++calls & 255) )
		Com_Printf( "AIM PROOF: count=%u world=%u visible=%u\n", calls, blocked, visible );
#endif
	return clear;
}

// M_CheckBottom samples four points without advancing the simulation.
// Sharing the sector walk is safe only while their candidate lists are
// immutable. Keep point order, closed faces, the entity-zero exclusion,
// and the entire contents mask, including bits in addition to SOLID.
qboolean SV_SolidFoot( const vec3_t mins, const vec3_t maxs, float z ) {
	int touch[MAX_GENTITIES];
	vec3_t lo = { mins[0], mins[1], z }, hi = { maxs[0], maxs[1], z };
	const qboolean grouped = ( lo[0] <= hi[0] && lo[1] <= hi[1] &&
	    isfinite( lo[0] ) && isfinite( lo[1] ) && isfinite( z ) &&
	    isfinite( hi[0] ) && isfinite( hi[1] ) ) ? qtrue : qfalse;
	const int count = grouped ? SV_AreaEntities( lo, hi, touch, MAX_GENTITIES ) : 0;
	for ( int i = 0; i < 4; ++i ) {
		vec3_t p = { i & 2 ? hi[0] : lo[0], i & 1 ? hi[1] : lo[1], z };
		if ( !grouped ) {
			if ( SV_PointContents( p, 0 ) != CONTENTS_SOLID ) return qfalse;
			continue;
		}
		int mask = CM_PointContents( p, 0 );
		areaParms_t ap;
		ap.mins = ap.maxs = p;
		for ( int k = 0; k < count; ++k ) {
			int id = touch[k];
			if ( id == 0 || !SV_AreaHit( &areaBoxes[id], &ap ) ) continue;
			gentity_t *hit = SV_GentityNum( id );
			if ( !hit->contents ) continue;
			clipHandle_t handle = SV_ClipHandleForEntity( hit );
			mask |= CM_TransformedPointContents( p, handle, hit->s.origin, hit->s.angles );
		}
#ifdef ALICE_VITA_VERIFY_POINTS
		static unsigned checked;
		int ref = SV_PointContents( p, 0 );
		if ( mask != ref )
			Com_Error( ERR_FATAL, "Bottom mismatch corner %d: %x vs %x", i, mask, ref );
		if ( !( ++checked & 1023u ) ) Com_Printf( "BOTTOM PROOF: count=%u\n", checked );
#endif
		if ( mask != CONTENTS_SOLID ) return qfalse;
	}
	return qtrue;
}
#endif
