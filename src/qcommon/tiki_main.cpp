#ifndef ALICE_VITA
#include <windows.h>
#endif

extern "C" {
#include "q_shared.h"
#include "qcommon.h"
#include "alias.h"
}
#include "tiki.h"
#include "tiki_script.h"

#define TIKI_PAD( x )		( ( ( x ) + 3 ) & ~3 )

#define TIKI_MAX_CACHED_ANIMS		1500
#define TIKI_MAX_CACHED_SKELS		1024
#define TIKI_MAX_CACHED_TIKIS		384
#define TIKI_LOADDEF_STORAGE		0xA3364

#define TIKI_MAX_ANIMS				511
#define TIKI_MAX_SERVER_FRAME_CMDS	64
#define TIKI_MAX_CLIENT_FRAME_CMDS	TIKI_CMD_MAX_CMDS
#define TIKI_MAX_FRAME_CMD_ARGS		TIKI_CMD_MAX_ARGS

#define TIKI_MAX_INIT_CMDS			160

typedef struct {
	int   num_args;
	char *args[TIKI_MAX_FRAME_CMD_ARGS];
} dloadinitcmd_t;

typedef struct {
	int   frame_num;
	int   num_args;
	char *args[TIKI_MAX_FRAME_CMD_ARGS];
} dloadframecmd_t;

typedef struct {
	char            *alias;
	char             name[MAX_ANIMFULLNAME];
	float            weight;
	int              blendtime;
	int              handle;
	int              flags;
	int              num_client_cmds;
	int              num_server_cmds;
	dloadframecmd_t *loadservercmds[TIKI_MAX_SERVER_FRAME_CMDS];
	dloadframecmd_t *loadclientcmds[TIKI_MAX_CLIENT_FRAME_CMDS];
} dloadanim_t;

typedef struct {
	char  name[32];
	char  shader[MAX_TIKI_SKINS][MAX_SHADERNAME];
	int   numskins;
	int   flags;
	float damage_multiplier;
} dloadsurface_t;

typedef struct dloaddef_s {
	char            name[MAX_QPATH];
	byte            spare[0x7BC];
	TikiScript      tikiFile;
	dloadanim_t    *loadanims[TIKI_MAX_ANIMS];
	dloadsurface_t  loadsurfaces[24];
	dloadinitcmd_t *loadserverinitcmds[TIKI_MAX_INIT_CMDS];
	dloadinitcmd_t *loadclientinitcmds[TIKI_MAX_INIT_CMDS];
	char            path[256];
	int             skelIndex;
	char            skelname[MAX_SKELNAME];
	int             numanims;
	int             numloadsurfaces;
	int             numserverinitcmds;
	int             numclientinitcmds;
	int             numsurfaces;
	int             numtags;
	float           lod_scale;
	float           lod_bias;
	float           load_scale;
	vec3_t          load_origin;
	vec3_t          light_offset;
	float           radius;
} dloaddef_t;

typedef struct {
	char  name[96];
	void *data;
	int   size;
	int   numuses;
} tancache_t;

typedef struct {
	char          name[96];
	skelHeader_t *skel;
	int           size;
	int           numuses;
} skelcache_t;

typedef struct {
	char     name[96];
	int      size;
	dtiki_t *tiki;
#ifdef ALICE_VITA
	int      tokenBytes;
#endif
} tikicache_t;

#define TIKI_MAX_INTERSECT_TRIS		1024
#define TIKI_MAX_INTERSECT_VERTS	30000

typedef struct {
	int             *tri;
	tikiXyzNormal_t *verts;
	int              surface;
} tikiIntersectTri_t;

extern "C" {
void             TIKI_Warning( const char *fmt, ... );
void             TIKI_Error( const char *fmt, ... );
tancache_t      *TIKI_FindAnim( const char *path );
tancache_t      *TIKI_FindFreeAnim( void );
void             TIKI_FreeAnim( int index );
void             TIKI_SwapAnimTan( tikiHeader_t *pheader );
void             TIKI_SwapAnimSkel( skelAnimHeader_t *pheader );
qboolean         TIKI_LoadAnimTan( tikiHeader_t *pheader, const char *path, tancache_t *cache, int size );
qboolean         TIKI_LoadAnimSkel( skelAnimHeader_t *pheader, const char *path, tancache_t *cache, int size );
void             TIKI_SwapSkel( skelHeader_t *pheader );
qboolean         TIKI_LoadSkel( const char *path, skelcache_t *cache );
skelHeader_t    *TIKI_GetSkel( int index );
void             TIKI_FreeSkel( int index );
skelcache_t     *TIKI_FindSkel( const char *path );
skelcache_t     *TIKI_FindFreeSkel( void );
int              TIKI_RegisterSkel( const char *path );
void             TIKI_InitStorage( void );
void             TIKI_FreeStorage( void );
tikicache_t     *TIKI_FindTiki( const char *path );
tikicache_t     *TIKI_FindFreeTiki( void );
void             TIKI_ExtractPath( const char *in, char *out );
int              TIKI_CalcDefSize( dloaddef_t *ld );
dtiki_t         *TIKI_InitTiki( dloaddef_t *ld, const char *name, int defsize );
void             TIKI_SetupIndividualSurface( const char *filename, dtikisurface_t *surf, const char *name, dloadsurface_t *loadsurf );
void             TIKI_CopySurfacesSkel( dtiki_t *tiki, skelHeader_t *skel, dloaddef_t *ld );
void             TIKI_CopySurfaces( dtiki_t *tiki, tikiHeader_t *pheader, dloaddef_t *ld );
void             TIKI_GetAnimOrder( dloaddef_t *ld, int *order );
void             TIKI_GetFrameCommandOrder( dloadframecmd_t **cmds, int numcmds, int *order );
void             TIKI_ProcessAnims( dtiki_t *tiki, dloaddef_t *ld );
dtiki_t         *TIKI_FillTIKIStructure( dloaddef_t *ld, const char *name, int *defsize );
void             TIKI_ParseFrameCommands( dloaddef_t *ld, dloadframecmd_t **cmdlist, int maxcmds, int *numcmds, int numframes, const char *path );
void             TIKI_ParseAnimationCommands( dloaddef_t *ld, dloadanim_t *anim, const char *path );
void             TIKI_ParseAnimationFlags( dloaddef_t *ld, dloadanim_t *anim, const char *path );
int              TIKI_ParseSurfaceFlag( const char *token );
qboolean         TIKI_ParseSetup( dloaddef_t *ld, const char *path );
void             TIKI_ParseInitCommands( dloaddef_t *ld, dloadinitcmd_t **cmdlist, int maxcmds, int *numcmds, const char *path );
void             TIKI_ParseInit( dloaddef_t *ld, const char *path );
void             TIKI_SwapCachedTIKI( dtiki_t *tiki );
void             TIKI_SaveCachedTIKIfile( const char *path, dtiki_t *tiki, int size );
qboolean         TIKI_RefreshCachedFile( const char *path );
void             TIKI_FreeAll( void );
const char      *TIKI_Alias_Find( int handle, const char *alias );
void             TIKI_ModelInfo_V2( int handle );
skelFrame_t     *TIKI_ValidateSkelFrame( dtiki_t *tiki, int animnum, int framenum );
int              TIKI_Anim_NumFrames_V2( int handle, int animnum );
float            TIKI_Frame_Time_V2( int handle, int animnum, int framenum );
void             TIKI_Frame_Bounds_V2( int handle, int animnum, int framenum, float scale, vec3_t mins, vec3_t maxs );
float            TIKI_Frame_Radius_V2( int handle, int animnum, int framenum );
float            TIKI_Anim_Time_V2( int handle, int animnum );
void             TIKI_Anim_Delta_V2( int handle, int animnum, vec3_t delta );
qboolean         TIKI_LoadSkel_V2( const char *path, skelcache_t *cache );
void             TIKI_SwapAnimSkel_V2( skelAnimHeader_v2_t *pheader );
qboolean         TIKI_LoadAnimSkel_V2( skelAnimHeader_v2_t *pheader, const char *path, tancache_t *cache, int size );
skelFrame_v2_t  *TIKI_ValidateSkelFrame_V2( dtiki_t *tiki, int animnum, int framenum );
void             TIKI_Anim_AbsoluteDelta_V2( int handle, int animnum, vec3_t delta );
void             TIKI_Frame_Delta_V2( int handle, int animnum, int framenum, vec3_t delta );
qboolean         TIKI_LoadAnim( const char *path, tancache_t *cache );
int              TIKI_RegisterAnim( const char *path );
dtiki_t         *TIKI_FillTIKIStructureSkel_V2( dloaddef_t *ld, const char *name, int *defsize );
dtiki_t         *TIKI_FillTIKIStructureSkel( dloaddef_t *ld, const char *name, int *defsize );
void             TIKI_ParseAnimations( dloaddef_t *ld, const char *path );
qboolean         TIKI_LoadTIKIfile( const char *path, dtiki_t **ptiki, int *defsize );
qboolean         TIKI_RefreshCachedTIKI( dtiki_t *tiki, int size );
qboolean         TIKI_LoadCachedTIKIfile( const char *path, dtiki_t **ptiki, int *size );
qboolean         TIKI_LoadTIKI( const char *path, tikicache_t *cache );
int              TIKI_GetBoneDependencies( skelHeader_t *skel, int boneNum, int *boneList );
orientation_t    TIKI_Tag_OrientationSkel( dtiki_t *tiki, int anim, int frame, int tagnum, float scale, bonemod_t *bone_controllers, int crossblend_anim, int crossblend_frame, float crossblend_lerp, qboolean uselegs, qboolean usetorso, int torso_anim, int torso_frame, int torso_crossblend_anim, int torso_crossblend_frame, float torso_crossblend_lerp );
orientation_t    TIKI_Tag_OrientationSkel_V2( dtiki_t *tiki, int anim, int frame, int tagnum, float scale, bonemod_t *bone_controllers, int crossblend_anim, int crossblend_frame, float crossblend_lerp, qboolean uselegs, qboolean usetorso, int torso_anim, int torso_frame, int torso_crossblend_anim, int torso_crossblend_frame, float torso_crossblend_lerp );
orientation_t    TIKI_Tag_Orientation_V2( int handle, int anim, int frame, int tagnum, float scale, bonemod_t *bone_controllers );
orientation_t    TIKI_Tag_LerpOrientationSkel( refEntity_t *model, dtiki_t *tiki, int tagnum );
orientation_t    TIKI_Tag_LerpOrientationSkel_V2( refEntity_t *model, dtiki_t *tiki, int tagnum );
orientation_t    TIKI_Tag_LerpOrientationVertex( refEntity_t *model, dtiki_t *tiki, tikiHeader_t *header, int tagnum );
tikimdl_intersection_t *TIKI_RayIntersect( int handle, int anim, int frame, float scale, vec3_t origin, vec3_t axis[3], vec3_t start, vec3_t end, byte *surfaces, float radius );
qboolean         TIKI_RayTriangleIntersect( const vec3_t orig, const vec3_t dir, unsigned short *verts, int *tri, float epsilon, float *t );
void             SCR_UpdateScreen( void );
}

static tancache_t      tancache[TIKI_MAX_CACHED_ANIMS];
static tikimdl_intersection_t tiki_intersect;
static skelcache_t     skelcache[TIKI_MAX_CACHED_SKELS];
static byte            loaddef_storage[TIKI_LOADDEF_STORAGE];
static tikicache_t     tikicache[TIKI_MAX_CACHED_TIKIS];
static int             cache_numskel;
static int             cache_numanims;
static int             cache_numtikis;
static int             loaddef_storage_offset;
static qboolean        cacheactive;
static int             cache_maxskel = -1;
static int             cache_maxanims = -1;
static int             cache_maxtikis = -1;

static dloaddef_t loaddef;

void TIKI_Warning( const char *fmt, ... ) {
	char    text[1024];
	va_list argptr;

	if ( developer && developer->integer ) {
		va_start( argptr, fmt );
		vsprintf( text, fmt, argptr );
		va_end( argptr );

		Com_DPrintf( text );
	}
}

void TIKI_Error( const char *fmt, ... ) {
	char    text[1024];
	va_list argptr;

	va_start( argptr, fmt );
	vsprintf( text, fmt, argptr );
	va_end( argptr );

	if ( developer && developer->integer >= 2 ) {
#ifdef ALICE_VITA
		Com_Printf( "TIKI_Error: %s\n", text );
#else
		MessageBox( NULL, text, "TIKI_Error.", MB_OK );
#endif
		return;
	}

	Com_DPrintf( text );
}

tancache_t *TIKI_FindAnim( const char *path ) {
	tancache_t *cache;
	int         i;
	int         num;

	num = cache_numanims;
	for ( i = 0, cache = tancache; i < TIKI_MAX_CACHED_ANIMS; i++, cache++ ) {
		if ( cache->data ) {
			if ( !Q_stricmp( cache->name, path ) ) {
				return cache;
			}
			if ( !num-- ) {
				break;
			}
		}
	}

	return NULL;
}

tancache_t *TIKI_FindFreeAnim( void ) {
	tancache_t *cache;
	int         i;

	for ( i = 0, cache = tancache; i < TIKI_MAX_CACHED_ANIMS; i++, cache++ ) {
		if ( !cache->data ) {
			return cache;
		}
	}

	return NULL;
}

#ifdef ALICE_VITA
// TIKI_GetAnim publishes immutable frame deltas for this slot lifetime.
// The accumulated movement belongs to the animation, but the scale to the
// individual model. Retain the sum before scaling and apply the live scale.
static struct {
	int     key;
	vec3_t  total;
} vitaMotion[64];

#include "tiki_vita_tags.h"

static void TIKI_ClearMotion( int index ) {
	TIKI_ClearTagPoses();
	vitaMotion[index & 63].key = 0;
}

static void TIKI_SaveMotion( int index, const vec3_t total ) {
	auto &entry = vitaMotion[index & 63];
#ifdef ALICE_VITA_VERIFY_MOTION
	if ( entry.key == index + 1 && memcmp( entry.total, total, sizeof( vec3_t ) ) )
		TIKI_Error( "TIKI motion mismatch, slot %d", index );
#endif
	VectorCopy( total, entry.total );
	entry.key = index + 1;
}
#endif

void TIKI_FreeAnim( int index ) {
	if ( index >= 0 && index <= cache_maxanims ) {
		if ( tancache[index].data ) {
#ifdef ALICE_VITA
			TIKI_ClearMotion( index );
#endif
			Z_Free( tancache[index].data );
			cache_numanims--;
			tancache[index].data = NULL;
		} else {
			TIKI_Error( "TIKI_FreeAnim: NULL pointer for %s\n", tancache[index].name );
		}
	} else {
		TIKI_Error( "TIKI_FreeAnim: handle %d out of range\n", index );
	}
}

void TIKI_SwapAnimTan( tikiHeader_t *pheader ) {
	int              i, k;
	tikiTagData_t   *tagData;
	tikiFrame_t     *frame;
	tikiSurface_t   *surf;
	int             *triangles;
	float           *st;
	int             *collapse;
	tikiXyzNormal_t *xyz;

	pheader->ident = LittleLong( pheader->ident );
	pheader->version = LittleLong( pheader->version );
	pheader->numFrames = LittleLong( pheader->numFrames );
	pheader->numTags = LittleLong( pheader->numTags );
	pheader->numSurfaces = LittleLong( pheader->numSurfaces );
	pheader->ofsFrames = LittleLong( pheader->ofsFrames );
	pheader->ofsSurfaces = LittleLong( pheader->ofsSurfaces );
	pheader->totaltime = LittleFloat( &pheader->totaltime );
	for ( i = 0; i < 3; i++ ) {
		pheader->totaldelta[i] = LittleFloat( &pheader->totaldelta[i] );
	}
	for ( i = 0; i < pheader->numTags; i++ ) {
		pheader->ofsTags[i] = LittleLong( pheader->ofsTags[i] );
	}
	pheader->ofsEnd = LittleLong( pheader->ofsEnd );

	for ( i = 0; i < pheader->numTags; i++ ) {
		tagData = (tikiTagData_t *)( (byte *)pheader + pheader->ofsTags[i] + sizeof( tikiTag_t ) );
		for ( int j = 0; j < pheader->numFrames; j++, tagData++ ) {
			for ( k = 0; k < 3; k++ ) {
				tagData->origin[k] = LittleFloat( &tagData->origin[k] );
				tagData->axis[0][k] = LittleFloat( &tagData->axis[0][k] );
				tagData->axis[1][k] = LittleFloat( &tagData->axis[1][k] );
				tagData->axis[2][k] = LittleFloat( &tagData->axis[2][k] );
			}
		}
	}

	frame = (tikiFrame_t *)( (byte *)pheader + pheader->ofsFrames );
	for ( i = 0; i < pheader->numFrames; i++, frame++ ) {
		frame->radius = LittleFloat( &frame->radius );
		frame->frametime = LittleFloat( &frame->frametime );
		for ( int j = 0; j < 3; j++ ) {
			frame->bounds[0][j] = LittleFloat( &frame->bounds[0][j] );
			frame->bounds[1][j] = LittleFloat( &frame->bounds[1][j] );
			frame->scale[j] = LittleFloat( &frame->scale[j] );
			frame->offset[j] = LittleFloat( &frame->offset[j] );
			frame->delta[j] = LittleFloat( &frame->delta[j] );
		}
	}

	surf = (tikiSurface_t *)( (byte *)pheader + pheader->ofsSurfaces );
	for ( i = 0; i < pheader->numSurfaces; i++ ) {
		surf->ident = LittleLong( surf->ident );
		surf->numFrames = LittleLong( surf->numFrames );
		surf->numTriangles = LittleLong( surf->numTriangles );
		surf->ofsTriangles = LittleLong( surf->ofsTriangles );
		surf->ofsCollapseMap = LittleLong( surf->ofsCollapseMap );
		surf->numVerts = LittleLong( surf->numVerts );
		surf->minLod = LittleLong( surf->minLod );
		surf->ofsSt = LittleLong( surf->ofsSt );
		surf->ofsXyzNormals = LittleLong( surf->ofsXyzNormals );
		surf->ofsEnd = LittleLong( surf->ofsEnd );

		triangles = (int *)( (byte *)surf + surf->ofsTriangles );
		for ( int j = 0; j < surf->numTriangles; j++, triangles += 3 ) {
			triangles[0] = LittleLong( triangles[0] );
			triangles[1] = LittleLong( triangles[1] );
			triangles[2] = LittleLong( triangles[2] );
		}

		st = (float *)( (byte *)surf + surf->ofsSt );
		collapse = (int *)( (byte *)surf + surf->ofsCollapseMap );
		for ( int j = 0; j < surf->numVerts; j++, st += 2, collapse++ ) {
			st[0] = LittleFloat( &st[0] );
			st[1] = LittleFloat( &st[1] );
			*collapse = LittleLong( *collapse );
		}

		xyz = (tikiXyzNormal_t *)( (byte *)surf + surf->ofsXyzNormals );
		for ( int j = 0; j < surf->numVerts * surf->numFrames; j++, xyz++ ) {
			xyz->xyz[0] = LittleUnsignedShort( xyz->xyz[0] );
			xyz->xyz[1] = LittleUnsignedShort( xyz->xyz[1] );
			xyz->xyz[2] = LittleUnsignedShort( xyz->xyz[2] );
			xyz->normal = LittleShort( xyz->normal );
		}

		surf = (tikiSurface_t *)( (byte *)surf + surf->ofsEnd );
	}
}

void TIKI_SwapAnimSkel( skelAnimHeader_t *pheader ) {
	int          i, j, k;
	skelFrame_t *frame;
	skelBone_t  *bone;

	pheader->ident = LittleLong( pheader->ident );
	pheader->version = LittleLong( pheader->version );
	pheader->numFrames = LittleLong( pheader->numFrames );
	pheader->numbones = LittleLong( pheader->numbones );
	pheader->totaltime = LittleFloat( &pheader->totaltime );
	pheader->frametime = LittleFloat( &pheader->frametime );
	pheader->totaldelta[0] = LittleFloat( &pheader->totaldelta[0] );
	pheader->totaldelta[1] = LittleFloat( &pheader->totaldelta[1] );
	pheader->totaldelta[2] = LittleFloat( &pheader->totaldelta[2] );
	pheader->ofsFrames = LittleLong( pheader->ofsFrames );

	frame = (skelFrame_t *)( (byte *)pheader + pheader->ofsFrames );
	for ( i = 0; i < pheader->numFrames; i++ ) {
		frame->radius = LittleFloat( &frame->radius );
		for ( j = 0; j < 3; j++ ) {
			frame->bounds[0][j] = LittleFloat( &frame->bounds[0][j] );
			frame->bounds[1][j] = LittleFloat( &frame->bounds[1][j] );
			frame->delta[j] = LittleFloat( &frame->delta[j] );
		}

		bone = frame->bones;
		for ( j = 0; j < pheader->numbones; j++, bone++ ) {
			for ( k = 0; k < 4; k++ ) {
				bone->shortQuat[k] = LittleShort( bone->shortQuat[k] );
				if ( k < 3 ) {
					bone->shortOffset[k] = LittleShort( bone->shortOffset[k] );
				}
			}
		}

		frame = (skelFrame_t *)bone;
	}
}

static int TIKI_TriangleEdgeOrder( const int *a, const int *b ) {
	int i, j;

	for ( i = 0; i < 3; i++ ) {
		for ( j = 0; j < 3; j++ ) {
			if ( a[i] == b[( j + 1 ) % 3] && a[( i + 1 ) % 3] == b[j] ) {
				return 1;
			}
			if ( a[i] == b[j] && a[( i + 1 ) % 3] == b[( j + 1 ) % 3] ) {
				return -1;
			}
		}
	}

	return 0;
}

static qboolean TIKI_TrianglesBackToBack( const int *a, const int *b ) {
	int i;

	if ( a[0] == a[1] || a[1] == a[2] || a[2] == a[0] ) {
		return qfalse;
	}

	for ( i = 0; i < 3; i++ ) {
		if ( b[i] == a[2] && b[( i + 1 ) % 3] == a[1] && b[( i + 2 ) % 3] == a[0] ) {
			return qtrue;
		}
	}

	return qfalse;
}

static tikiSurface_t *TIKI_SplitTwoSidedSurface( tikiHeader_t *pheader, tikiSurface_t *surf, int *size ) {
	tikiSurface_t   *out;
	tikiFrame_t     *frame;
	tikiXyzNormal_t *xyz;
	tikiXyzNormal_t *outxyz;
	vec3_t          *normals;
	vec3_t           d1, d2, normal;
	int             *tris;
	int             *tri;
	int             *outtris;
	int             *collapse;
	int             *outcollapse;
	float           *st;
	float           *outst;
	int             *start;
	int             *list;
	int             *partner;
	int             *side;
	int             *stack;
	int             *flags;
	int             *vertindex;
	int             *frontindex;
	int             *backindex;
	int             *source;
	int              numstack;
	int              numpairs;
	int              numVerts;
	int              minLod;
	int              i, j, k, t, u, v;
	int              order;

	if ( surf->numFrames != pheader->numFrames || surf->numTriangles <= 0 || surf->numVerts <= 0 ) {
		return NULL;
	}

	tris = (int *)( (byte *)surf + surf->ofsTriangles );
	collapse = (int *)( (byte *)surf + surf->ofsCollapseMap );

	start = (int *)Z_Malloc( ( surf->numVerts + 1 ) * sizeof( int ) );
	list = (int *)Z_Malloc( surf->numTriangles * 3 * sizeof( int ) );
	partner = (int *)Z_Malloc( surf->numTriangles * sizeof( int ) );
	side = (int *)Z_Malloc( surf->numTriangles * sizeof( int ) );
	stack = (int *)Z_Malloc( surf->numTriangles * sizeof( int ) );

	for ( i = 0; i < surf->numTriangles * 3; i++ ) {
		start[tris[i]]++;
	}
	for ( i = 0; i < surf->numVerts; i++ ) {
		start[i + 1] += start[i];
	}
	for ( i = surf->numTriangles * 3 - 1; i >= 0; i-- ) {
		list[--start[tris[i]]] = i / 3;
	}

	for ( t = 0; t < surf->numTriangles; t++ ) {
		partner[t] = -1;
		side[t] = -1;
	}

	numpairs = 0;
	for ( t = 0; t < surf->numTriangles; t++ ) {
		if ( partner[t] != -1 ) {
			continue;
		}

		v = tris[t * 3];
		for ( i = start[v]; i < start[v + 1]; i++ ) {
			u = list[i];
			if ( u != t && partner[u] == -1 && TIKI_TrianglesBackToBack( &tris[t * 3], &tris[u * 3] ) ) {
				partner[t] = u;
				partner[u] = t;
				numpairs++;
				break;
			}
		}
	}

	if ( !numpairs ) {
		Z_Free( start );
		Z_Free( list );
		Z_Free( partner );
		Z_Free( side );
		Z_Free( stack );
		return NULL;
	}

	for ( k = 0; k < surf->numTriangles; k++ ) {
		if ( partner[k] == -1 || side[k] != -1 ) {
			continue;
		}

		side[k] = 0;
		side[partner[k]] = 1;
		stack[0] = k;
		numstack = 1;
		while ( numstack ) {
			t = stack[--numstack];
			for ( j = 0; j < 3; j++ ) {
				v = tris[t * 3 + j];
				for ( i = start[v]; i < start[v + 1]; i++ ) {
					u = list[i];
					if ( partner[u] == -1 || side[u] != -1 ) {
						continue;
					}

					order = TIKI_TriangleEdgeOrder( &tris[t * 3], &tris[u * 3] );
					if ( !order ) {
						continue;
					}

					side[u] = ( order > 0 ) ? side[t] : !side[t];
					side[partner[u]] = !side[u];
					stack[numstack++] = u;
				}
			}
		}
	}

	flags = (int *)Z_Malloc( surf->numVerts * sizeof( int ) );
	vertindex = (int *)Z_Malloc( surf->numVerts * sizeof( int ) );
	frontindex = (int *)Z_Malloc( surf->numVerts * sizeof( int ) );
	backindex = (int *)Z_Malloc( surf->numVerts * sizeof( int ) );
	source = (int *)Z_Malloc( surf->numVerts * 3 * sizeof( int ) );

	for ( t = 0; t < surf->numTriangles; t++ ) {
		for ( j = 0; j < 3; j++ ) {
			flags[tris[t * 3 + j]] |= ( partner[t] == -1 ) ? 4 : ( side[t] ? 2 : 1 );
		}
	}

	numVerts = 0;
	minLod = 0;
	for ( v = 0; v < surf->numVerts; v++ ) {
		vertindex[v] = numVerts;
		frontindex[v] = numVerts;
		backindex[v] = numVerts;
		source[numVerts++] = v;
		if ( ( flags[v] & 5 ) == 5 ) {
			frontindex[v] = numVerts;
			source[numVerts++] = v;
		}
		if ( flags[v] & 2 ) {
			backindex[v] = numVerts;
			source[numVerts++] = v;
		}
		if ( v < surf->minLod ) {
			minLod = numVerts;
		}
	}

	*size = sizeof( tikiSurface_t ) + surf->numTriangles * 3 * sizeof( int ) + numVerts * ( sizeof( int ) + 2 * sizeof( float ) + surf->numFrames * sizeof( tikiXyzNormal_t ) );
	out = (tikiSurface_t *)Z_Malloc( *size );
	*out = *surf;
	out->numVerts = numVerts;
	out->minLod = minLod;
	out->ofsTriangles = sizeof( tikiSurface_t );
	out->ofsCollapseMap = out->ofsTriangles + surf->numTriangles * 3 * sizeof( int );
	out->ofsSt = out->ofsCollapseMap + numVerts * sizeof( int );
	out->ofsXyzNormals = out->ofsSt + numVerts * 2 * sizeof( float );
	out->ofsEnd = *size;

	outtris = (int *)( (byte *)out + out->ofsTriangles );
	for ( t = 0; t < surf->numTriangles; t++ ) {
		for ( j = 0; j < 3; j++ ) {
			v = tris[t * 3 + j];
			if ( partner[t] == -1 ) {
				outtris[t * 3 + j] = vertindex[v];
			} else if ( !side[t] ) {
				outtris[t * 3 + j] = frontindex[v];
			} else {
				outtris[t * 3 + j] = backindex[v];
			}
		}
	}

	outcollapse = (int *)( (byte *)out + out->ofsCollapseMap );
	for ( i = 0; i < numVerts; i++ ) {
		v = source[i];
		if ( i != vertindex[v] || collapse[v] < 0 || collapse[v] >= surf->numVerts ) {
			outcollapse[i] = vertindex[v];
		} else {
			outcollapse[i] = vertindex[collapse[v]];
		}
	}

	st = (float *)( (byte *)surf + surf->ofsSt );
	outst = (float *)( (byte *)out + out->ofsSt );
	for ( i = 0; i < numVerts; i++ ) {
		outst[i * 2 + 0] = st[source[i] * 2 + 0];
		outst[i * 2 + 1] = st[source[i] * 2 + 1];
	}

	normals = (vec3_t *)Z_Malloc( numVerts * sizeof( vec3_t ) );
	xyz = (tikiXyzNormal_t *)( (byte *)surf + surf->ofsXyzNormals );
	outxyz = (tikiXyzNormal_t *)( (byte *)out + out->ofsXyzNormals );
	frame = (tikiFrame_t *)( (byte *)pheader + pheader->ofsFrames );
	for ( k = 0; k < surf->numFrames; k++, frame++, xyz += surf->numVerts, outxyz += numVerts ) {
		for ( i = 0; i < numVerts; i++ ) {
			outxyz[i] = xyz[source[i]];
			VectorClear( normals[i] );
		}

		for ( t = 0; t < surf->numTriangles; t++ ) {
			if ( partner[t] == -1 ) {
				continue;
			}

			tri = &outtris[t * 3];
			for ( j = 0; j < 3; j++ ) {
				d1[j] = ( outxyz[tri[1]].xyz[j] - outxyz[tri[0]].xyz[j] ) * frame->scale[j];
				d2[j] = ( outxyz[tri[2]].xyz[j] - outxyz[tri[0]].xyz[j] ) * frame->scale[j];
			}
			CrossProduct( d2, d1, normal );
			for ( j = 0; j < 3; j++ ) {
				VectorAdd( normals[tri[j]], normal, normals[tri[j]] );
			}
		}

		for ( i = 0; i < numVerts; i++ ) {
			if ( VectorNormalize( normals[i] ) ) {
				outxyz[i].normal = (short)NormalToLatLong( normals[i] );
			}
		}
	}

	Z_Free( start );
	Z_Free( list );
	Z_Free( partner );
	Z_Free( side );
	Z_Free( stack );
	Z_Free( flags );
	Z_Free( vertindex );
	Z_Free( frontindex );
	Z_Free( backindex );
	Z_Free( source );
	Z_Free( normals );
	return out;
}

static tikiHeader_t *TIKI_SplitTwoSidedTriangles( tikiHeader_t *pheader, int *size ) {
	tikiHeader_t  *header;
	tikiSurface_t *surf;
	tikiSurface_t *split[TIKI_MAX_SURFACES];
	int            splitsize[TIKI_MAX_SURFACES];
	byte          *out;
	int            oldsize;
	int            newsize;
	int            numsplit;
	int            i;

	if ( pheader->numFrames <= 0 || pheader->numSurfaces <= 0 || pheader->numSurfaces > TIKI_MAX_SURFACES || pheader->numTags > TIKI_MAX_TAGS ) {
		return pheader;
	}

	numsplit = 0;
	oldsize = 0;
	newsize = 0;
	surf = (tikiSurface_t *)( (byte *)pheader + pheader->ofsSurfaces );
	for ( i = 0; i < pheader->numSurfaces; i++ ) {
		split[i] = TIKI_SplitTwoSidedSurface( pheader, surf, &splitsize[i] );
		if ( split[i] ) {
			numsplit++;
			newsize += splitsize[i];
		} else {
			newsize += surf->ofsEnd;
		}
		oldsize += surf->ofsEnd;
		surf = (tikiSurface_t *)( (byte *)surf + surf->ofsEnd );
	}

	if ( !numsplit ) {
		return pheader;
	}

	header = (tikiHeader_t *)Z_TagMalloc( *size + newsize - oldsize, TAG_TIKI );
	memcpy( header, pheader, pheader->ofsSurfaces );
	out = (byte *)header + pheader->ofsSurfaces;
	surf = (tikiSurface_t *)( (byte *)pheader + pheader->ofsSurfaces );
	for ( i = 0; i < pheader->numSurfaces; i++ ) {
		if ( split[i] ) {
			memcpy( out, split[i], splitsize[i] );
			out += splitsize[i];
			Z_Free( split[i] );
		} else {
			memcpy( out, surf, surf->ofsEnd );
			out += surf->ofsEnd;
		}
		surf = (tikiSurface_t *)( (byte *)surf + surf->ofsEnd );
	}

	if ( *size > pheader->ofsSurfaces + oldsize ) {
		memcpy( out, (byte *)pheader + pheader->ofsSurfaces + oldsize, *size - pheader->ofsSurfaces - oldsize );
	}

	for ( i = 0; i < header->numTags; i++ ) {
		if ( header->ofsTags[i] > header->ofsSurfaces ) {
			header->ofsTags[i] += newsize - oldsize;
		}
	}
	if ( header->ofsFrames > header->ofsSurfaces ) {
		header->ofsFrames += newsize - oldsize;
	}
	header->ofsEnd += newsize - oldsize;
	*size += newsize - oldsize;

	Z_Free( pheader );
	return header;
}

static qboolean TIKI_CheckSurface( byte *surf, int size, int numVerts, int numTriangles, int ofsTriangles, int ofsCollapse, int ofsEnd ) {
	int *triangles;
	int  i;

	if ( ofsEnd <= 0 || ofsEnd > size || numVerts < 0 || numTriangles < 0 || ofsTriangles < 0 || ofsTriangles > ofsEnd ||
		numTriangles > ( ofsEnd - ofsTriangles ) / ( 3 * (int)sizeof( int ) ) || ofsCollapse < 0 || ofsCollapse > ofsEnd || numVerts > ( ofsEnd - ofsCollapse ) / (int)sizeof( int ) ) {
		return qfalse;
	}

	triangles = (int *)( surf + ofsTriangles );
	for ( i = 0; i < numTriangles * 3; i++ ) {
		if ( triangles[i] < 0 || triangles[i] >= numVerts ) {
			return qfalse;
		}
	}

	return qtrue;
}

qboolean TIKI_LoadAnimTan( tikiHeader_t *pheader, const char *path, tancache_t *cache, int size ) {
	tikiSurface_t *surf;
	int            i;
	int            ofs;
	int            version;

	version = LittleLong( pheader->version );
	if ( version != TIKI_ANIM_VERSION ) {
		TIKI_Error( "TIKI_LoadAnimTan: %s has wrong version (%i should be %i)\n", path, version, TIKI_ANIM_VERSION );
		Z_Free( pheader );
		return qfalse;
	}

	if ( bigendian ) {
		TIKI_SwapAnimTan( pheader );
	}

	ofs = pheader->ofsSurfaces;
	for ( i = 0; i < pheader->numSurfaces; i++ ) {
		surf = (tikiSurface_t *)( (byte *)pheader + ofs );
		if ( ofs < 0 || ofs > size - (int)sizeof( tikiSurface_t ) ||
			!TIKI_CheckSurface( (byte *)surf, size - ofs, surf->numVerts, surf->numTriangles, surf->ofsTriangles, surf->ofsCollapseMap, surf->ofsEnd ) ) {
			TIKI_Error( "TIKI_LoadAnimTan: %s has a bad surface\n", path );
			Z_Free( pheader );
			return qfalse;
		}
		ofs += surf->ofsEnd;
	}

	pheader = TIKI_SplitTwoSidedTriangles( pheader, &size );

	if ( pheader->numFrames <= 0 ) {
		Z_Free( pheader );
		TIKI_Error( "TIKI_LoadAnimTan: anim %s has no frames\n", path );
		return qfalse;
	}

	cache->data = pheader;
	cache->size = size;
	cache_numanims++;
	return qtrue;
}

qboolean TIKI_LoadAnimSkel( skelAnimHeader_t *pheader, const char *path, tancache_t *cache, int size ) {
	int version;

	version = LittleLong( pheader->version );
	if ( version != TIKI_SKEL_VERSION ) {
		TIKI_Error( "TIKI_LoadAnimSkel: %s has wrong version (%i should be %i)\n", path, version, TIKI_SKEL_VERSION );
		Z_Free( pheader );
		return qfalse;
	}

	if ( bigendian ) {
		TIKI_SwapAnimSkel( pheader );
	}

	if ( pheader->numbones > TIKI_SKEL_MAXBONES ) {
		TIKI_Error( "TIKI_LoadAnimSkel: %s has more than %i bones (%i)", path, TIKI_SKEL_MAXBONES, pheader->numbones );
	}

	if ( pheader->numFrames <= 0 ) {
		Z_Free( pheader );
		TIKI_Error( "TIKI_LoadAnimSkel: anim %s has no frames\n", path );
		return qfalse;
	}

	cache->data = pheader;
	cache->size = size;
	cache_numanims++;
	return qtrue;
}

void *TIKI_GetAnim( int index ) {
	if ( index >= 0 && index <= cache_maxanims ) {
		if ( !tancache[index].data ) {
			TIKI_Error( "TIKI_GetAnim: NULL pointer for %s\n", tancache[index].name );
			return NULL;
		}
		return tancache[index].data;
	}

	TIKI_Error( "TIKI_GetAnim: handle %d out of range\n", index );
	return NULL;
}

void TIKI_SwapSkel( skelHeader_t *pheader ) {
	int             i, j, k;
	skelBoneName_t *bone;
	skelSurface_t  *surf;
	skelTriangle_t *tri;
	skelVertex_t   *vert;
	skelWeight_t   *weight;
	int            *collapse;

	pheader->ident = LittleLong( pheader->ident );
	pheader->version = LittleLong( pheader->version );
	pheader->numsurfaces = LittleLong( pheader->numsurfaces );
	pheader->numbones = LittleLong( pheader->numbones );
	pheader->ofsBones = LittleLong( pheader->ofsBones );
	pheader->ofsSurfaces = LittleLong( pheader->ofsSurfaces );
	pheader->ofsEnd = LittleLong( pheader->ofsEnd );

	bone = (skelBoneName_t *)( (byte *)pheader + pheader->ofsBones );
	for ( i = 0; i < pheader->numbones; i++, bone++ ) {
		bone->parent = LittleLong( bone->parent );
		bone->flags = LittleLong( bone->flags );
	}

	surf = (skelSurface_t *)( (byte *)pheader + pheader->ofsSurfaces );
	for ( i = 0; i < pheader->numsurfaces; i++ ) {
		surf->ident = LittleLong( surf->ident );
		surf->numTriangles = LittleLong( surf->numTriangles );
		surf->numVerts = LittleLong( surf->numVerts );
		surf->minLod = LittleLong( surf->minLod );
		surf->ofsTriangles = LittleLong( surf->ofsTriangles );
		surf->ofsVerts = LittleLong( surf->ofsVerts );
		surf->ofsCollapse = LittleLong( surf->ofsCollapse );
		surf->ofsEnd = LittleLong( surf->ofsEnd );

		tri = (skelTriangle_t *)( (byte *)surf + surf->ofsTriangles );
		for ( j = 0; j < surf->numTriangles; j++, tri++ ) {
			tri->indexes[0] = LittleLong( tri->indexes[0] );
			tri->indexes[1] = LittleLong( tri->indexes[1] );
			tri->indexes[2] = LittleLong( tri->indexes[2] );
		}

		vert = (skelVertex_t *)( (byte *)surf + surf->ofsVerts );
		for ( j = 0; j < surf->numVerts; j++ ) {
			vert->normal[0] = LittleFloat( &vert->normal[0] );
			vert->normal[1] = LittleFloat( &vert->normal[1] );
			vert->normal[2] = LittleFloat( &vert->normal[2] );
			vert->texCoords[0] = LittleFloat( &vert->texCoords[0] );
			vert->texCoords[1] = LittleFloat( &vert->texCoords[1] );
			vert->numWeights = LittleLong( vert->numWeights );

			weight = vert->weights;
			for ( k = 0; k < vert->numWeights; k++, weight++ ) {
				weight->boneIndex = LittleLong( weight->boneIndex );
				weight->boneWeight = LittleFloat( &weight->boneWeight );
				weight->offset[0] = LittleFloat( &weight->offset[0] );
				weight->offset[1] = LittleFloat( &weight->offset[1] );
				weight->offset[2] = LittleFloat( &weight->offset[2] );
			}

			vert = (skelVertex_t *)weight;
		}

		collapse = (int *)( (byte *)surf + surf->ofsCollapse );
		for ( j = 0; j < surf->numVerts; j++, collapse++ ) {
			*collapse = LittleLong( *collapse );
		}

		surf = (skelSurface_t *)( (byte *)surf + surf->ofsEnd );
	}
}

qboolean TIKI_LoadSkel( const char *path, skelcache_t *cache ) {
	skelHeader_t  *pheader;
	skelSurface_t *surf;
	fileHandle_t   file;
	int            size;
	int            version;
	int            i;
	int            ofs;

	size = FS_FOpenFileRead( path, &file, qfalse, qtrue );
	if ( !file ) {
		TIKI_Error( "TIKI_LoadSkel: Could not load %s\n", path );
		return qfalse;
	}

	pheader = (skelHeader_t *)Z_TagMalloc( size, TAG_TIKI );
	FS_Read( pheader, size, file );
	FS_FCloseFile( file );

	memset( cache, 0, sizeof( skelcache_t ) );
#ifdef ALICE_VITA
	TIKI_ClearTagPoses();
#endif
	strncpy( cache->name, path, sizeof( cache->name ) - 1 );

	if ( LittleLong( pheader->ident ) != TIKI_SKEL_IDENT ) {
		TIKI_Error( "TIKI_LoadSkel, Tried to load %s as a skeletal base frame\n", path );
		Z_Free( pheader );
		return qfalse;
	}

	version = LittleLong( pheader->version );
	if ( version < 2 || version > TIKI_SKEL_VERSION ) {
		TIKI_Error( "TIKI_LoadSkel: %s has unsupported version %i (Supported: %i - %i)\n", path, version, 2, TIKI_SKEL_VERSION );
		Z_Free( pheader );
		return qfalse;
	}

	if ( bigendian ) {
		TIKI_SwapSkel( pheader );
	}

	ofs = pheader->ofsSurfaces;
	for ( i = 0; i < pheader->numsurfaces; i++ ) {
		surf = (skelSurface_t *)( (byte *)pheader + ofs );
		if ( ofs < 0 || ofs > size - (int)sizeof( skelSurface_t ) ||
			!TIKI_CheckSurface( (byte *)surf, size - ofs, surf->numVerts, surf->numTriangles, surf->ofsTriangles, surf->ofsCollapse, surf->ofsEnd ) ) {
			TIKI_Error( "TIKI_LoadSkel: %s has a bad surface\n", path );
			Z_Free( pheader );
			return qfalse;
		}
		ofs += surf->ofsEnd;
	}

	if ( pheader->numbones > TIKI_SKEL_MAXBONES ) {
		Z_Free( pheader );
		TIKI_Error( "TIKI_LoadSkel: %s has more than %i bones (%i)\n", path, TIKI_SKEL_MAXBONES, pheader->numbones );
		return qfalse;
	}

	cache->skel = pheader;
	cache->size = size;
	cache_numskel++;
	return qtrue;
}

skelHeader_t *TIKI_GetSkel( int index ) {
	if ( index >= 0 && index <= cache_maxskel ) {
		if ( !skelcache[index].skel ) {
			TIKI_Error( "TIKI_GetSkel: NULL pointer for %s\n", skelcache[index].name );
			return NULL;
		}
		return skelcache[index].skel;
	}

	TIKI_Error( "TIKI_GetSkel: handle %d out of range\n", index );
	return NULL;
}

void TIKI_FreeSkel( int index ) {
#ifdef ALICE_VITA
	TIKI_ClearTagPoses();
#endif
	if ( index >= 0 && index <= cache_maxskel ) {
		if ( skelcache[index].skel ) {
			Z_Free( skelcache[index].skel );
			cache_numskel--;
			skelcache[index].skel = NULL;
		} else {
			TIKI_Error( "TIKI_FreeSkel: NULL pointer for %s\n", skelcache[index].name );
		}
	} else {
		TIKI_Error( "TIKI_FreeSkel: handle %d out of range\n", index );
	}
}

skelcache_t *TIKI_FindSkel( const char *path ) {
	skelcache_t *cache;
	int          i;
	int          num;

	num = cache_numskel;
	for ( i = 0, cache = skelcache; i < TIKI_MAX_CACHED_SKELS; i++, cache++ ) {
		if ( cache->skel ) {
			if ( !Q_stricmp( cache->name, path ) ) {
				return cache;
			}
			if ( !num-- ) {
				break;
			}
		}
	}

	return NULL;
}

skelcache_t *TIKI_FindFreeSkel( void ) {
	skelcache_t *cache;
	int          i;

	for ( i = 0, cache = skelcache; i < TIKI_MAX_CACHED_SKELS; i++, cache++ ) {
		if ( !cache->skel ) {
			return cache;
		}
	}

	return NULL;
}

int TIKI_RegisterSkel( const char *path ) {
	skelcache_t *cache;
	int          index;

	cache = TIKI_FindSkel( path );
	if ( !cache ) {
		cache = TIKI_FindFreeSkel();
		if ( !cache ) {
			TIKI_Error( "TIKI_RegisterSkel: No free spots open in skel cache for %s\n", path );
			return -1;
		}

		index = cache - skelcache;
		cache->numuses = 0;
		if ( index > cache_maxskel ) {
			cache_maxskel = index;
		}

		if ( !TIKI_LoadSkel( path, cache ) ) {
			return -1;
		}
	}

	return cache - skelcache;
}

void TIKI_InitStorage( void ) {
	memset( loaddef_storage, 0, sizeof( loaddef_storage ) );
	loaddef_storage_offset = 0;
}

void TIKI_FreeStorage( void ) {
	loaddef_storage_offset = 0;
}

inline void *TIKI_AllocStorage( int size ) {
	void *ptr;

	size = ( size + 3 ) & ~3;
	if ( loaddef_storage_offset + size > sizeof( loaddef_storage ) ) {
		return NULL;
	}

	ptr = &loaddef_storage[loaddef_storage_offset];
	loaddef_storage_offset += size;
	return ptr;
}

inline void *TIKI_AllocStorageString( int length ) {
	void *ptr;

	length = ( length + 4 ) & ~3;
	if ( loaddef_storage_offset + length > sizeof( loaddef_storage ) ) {
		ptr = NULL;
	} else {
		ptr = &loaddef_storage[loaddef_storage_offset];
		loaddef_storage_offset += length;
	}

	return ptr;
}

tikicache_t *TIKI_FindTiki( const char *path ) {
	tikicache_t *cache;
	int          i;
	int          num;

	num = cache_numtikis;
	for ( i = 0, cache = tikicache; i < TIKI_MAX_CACHED_TIKIS; i++, cache++ ) {
		if ( cache->tiki ) {
			if ( !Q_stricmp( cache->name, path ) ) {
				return cache;
			}
			if ( !num-- ) {
				break;
			}
		}
	}

	return NULL;
}

tikicache_t *TIKI_FindFreeTiki( void ) {
	tikicache_t *cache;
	int          i;

	for ( i = 0, cache = tikicache; i < TIKI_MAX_CACHED_TIKIS; i++, cache++ ) {
		if ( !cache->tiki ) {
			return cache;
		}
	}

	return NULL;
}

void TIKI_ExtractPath( const char *in, char *out ) {
	const char *s;
	int         length;

	s = in + strlen( in ) - 1;
	while ( s != in && *s != '/' && *s != '\\' ) {
		s--;
	}

	length = s - in + 1;
	if ( length < 2 ) {
		strcpy( out, "?model?" );
	} else {
		memcpy( out, in, length );
		out[length] = 0;
	}
}

int TIKI_CalcDefSize( dloaddef_t *ld ) {
	int              size;
	int              i, j, k;
	dloadinitcmd_t  *cmd;
	dloadanim_t     *anim;
	dloadframecmd_t *acmd;

	size = TIKI_PAD( sizeof( dtikicmd_t ) * ld->numserverinitcmds ) + TIKI_PAD( sizeof( int ) * ( ld->numanims - 1 ) ) + TIKI_PAD( sizeof( dtikisurface_t ) * ld->numsurfaces ) + TIKI_PAD( sizeof( dtikicmd_t ) * ld->numclientinitcmds ) + sizeof( dtiki_t );

	for ( i = 0; i < ld->numserverinitcmds; i++ ) {
		cmd = ld->loadserverinitcmds[i];
		for ( j = 0; j < cmd->num_args; j++ ) {
			size += TIKI_PAD( strlen( cmd->args[j] ) + 1 );
		}
	}

	for ( i = 0; i < ld->numclientinitcmds; i++ ) {
		cmd = ld->loadclientinitcmds[i];
		for ( j = 0; j < cmd->num_args; j++ ) {
			size += TIKI_PAD( strlen( cmd->args[j] ) + 1 );
		}
	}

	for ( i = 0; i < ld->numanims; i++ ) {
		anim = ld->loadanims[i];

		size += TIKI_PAD( sizeof( dtikicmd_t ) * anim->num_server_cmds ) + sizeof( dtikianimdef_t );

		for ( j = 0; j < anim->num_server_cmds; j++ ) {
			acmd = anim->loadservercmds[j];
			for ( k = 0; k < acmd->num_args; k++ ) {
				size += TIKI_PAD( strlen( acmd->args[k] ) + 1 );
			}
		}

		size += TIKI_PAD( sizeof( dtikicmd_t ) * anim->num_client_cmds );

		for ( j = 0; j < anim->num_client_cmds; j++ ) {
			acmd = anim->loadclientcmds[j];
			for ( k = 0; k < acmd->num_args; k++ ) {
				size += TIKI_PAD( strlen( acmd->args[k] ) + 1 );
			}
		}
	}

	return size;
}

dtiki_t *TIKI_InitTiki( dloaddef_t *ld, const char *name, int defsize ) {
	dtiki_t    *tiki;
	dtikicmd_t *cmds;
	byte       *ptr;
	int         i, j;
	int         len;

	tiki = (dtiki_t *)Z_TagMalloc( defsize, TAG_TIKI );
	memset( tiki, 0, defsize );

	tiki->num_anims = ld->numanims;
	tiki->load_scale = ld->load_scale;
	tiki->lod_scale = ld->lod_scale;
	tiki->lod_bias = ld->lod_bias;
	tiki->num_client_initcmds = ld->numclientinitcmds;
	tiki->num_server_initcmds = ld->numserverinitcmds;
	tiki->num_surfaces = ld->numsurfaces;
	tiki->num_tags = ld->numtags;
	tiki->skelIndex = -1;
	strcpy( tiki->name, name );
	VectorCopy( ld->light_offset, tiki->light_offset );
	VectorCopy( ld->load_origin, tiki->load_origin );
	ClearBounds( tiki->mins, tiki->maxs );

	ptr = (byte *)&tiki->ofs_animdefs[tiki->num_anims];
	tiki->ofs_surfaces = ptr - (byte *)tiki;
	ptr += TIKI_PAD( sizeof( dtikisurface_t ) * ld->numsurfaces );

	tiki->ofs_server_initcmds = ptr - (byte *)tiki;
	cmds = (dtikicmd_t *)ptr;
	ptr += TIKI_PAD( sizeof( dtikicmd_t ) * tiki->num_server_initcmds );
	for ( i = 0; i < tiki->num_server_initcmds; i++ ) {
		cmds[i].num_args = ld->loadserverinitcmds[i]->num_args;
		for ( j = 0; j < cmds[i].num_args; j++ ) {
			cmds[i].ofs_args[j] = ptr - (byte *)&cmds[i];
			len = strlen( ld->loadserverinitcmds[i]->args[j] ) + 1;
			memcpy( ptr, ld->loadserverinitcmds[i]->args[j], len - 1 );
			ptr += TIKI_PAD( len );
		}
	}

	tiki->ofs_client_initcmds = ptr - (byte *)tiki;
	cmds = (dtikicmd_t *)ptr;
	ptr += TIKI_PAD( sizeof( dtikicmd_t ) * tiki->num_client_initcmds );
	for ( i = 0; i < tiki->num_client_initcmds; i++ ) {
		cmds[i].num_args = ld->loadclientinitcmds[i]->num_args;
		for ( j = 0; j < cmds[i].num_args; j++ ) {
			cmds[i].ofs_args[j] = ptr - (byte *)&cmds[i];
			len = strlen( ld->loadclientinitcmds[i]->args[j] ) + 1;
			memcpy( ptr, ld->loadclientinitcmds[i]->args[j], len - 1 );
			ptr += TIKI_PAD( len );
		}
	}

	tiki->ofs_animdefs[0] = ptr - (byte *)tiki;
	return tiki;
}

void TIKI_SetupIndividualSurface( const char *filename, dtikisurface_t *surf, const char *name, dloadsurface_t *loadsurf ) {
	int j;

	for ( j = 0; j < loadsurf->numskins; j++ ) {
		if ( surf->numskins < MAX_TIKI_SKINS ) {
			strcpy( surf->name, name );
			strcpy( surf->shader[surf->numskins], loadsurf->shader[j] );
			surf->numskins++;
		} else {
			TIKI_Error( "TIKI_SetupIndividualSurface: Too many skins defined for surface %s in %s.\n", loadsurf->name, filename );
		}
	}

	surf->flags |= loadsurf->flags;
	surf->damage_multiplier = loadsurf->damage_multiplier;
}

void TIKI_CopySurfacesSkel( dtiki_t *tiki, skelHeader_t *skel, dloaddef_t *ld ) {
	dtikisurface_t *tsurf;
	dloadsurface_t *loadsurf;
	skelSurface_t  *surf;
	char           *ptr;
	int             len;
	int             i, j;

	tsurf = (dtikisurface_t *)( (byte *)tiki + tiki->ofs_surfaces );
	for ( loadsurf = ld->loadsurfaces, i = 0; i < ld->numloadsurfaces; i++, loadsurf++ ) {
		ptr = strchr( loadsurf->name, '*' );
		len = ptr - loadsurf->name;
		if ( !ptr && Q_stricmp( loadsurf->name, "all" ) ) {
			surf = (skelSurface_t *)( (byte *)skel + skel->ofsSurfaces );
			for ( j = 0; j < skel->numsurfaces; j++ ) {
				if ( !Q_stricmp( loadsurf->name, surf->name ) ) {
					TIKI_SetupIndividualSurface( tiki->name, &tsurf[j], surf->name, loadsurf );
					break;
				}
				surf = (skelSurface_t *)( (byte *)surf + surf->ofsEnd );
			}

			if ( j == skel->numsurfaces ) {
				TIKI_Error( "TIKI_CopySurfacesSkel: could not find surface %s in %s.\n", loadsurf->name, tiki->name );
			}
		} else {
			surf = (skelSurface_t *)( (byte *)skel + skel->ofsSurfaces );
			for ( j = 0; j < skel->numsurfaces; j++ ) {
				if ( ( ptr && len && !Q_stricmpn( loadsurf->name, surf->name, len ) ) || !Q_stricmp( loadsurf->name, "all" ) ) {
					TIKI_SetupIndividualSurface( tiki->name, &tsurf[j], surf->name, loadsurf );
				}
				surf = (skelSurface_t *)( (byte *)surf + surf->ofsEnd );
			}
		}
	}
}

void TIKI_CopySurfaces( dtiki_t *tiki, tikiHeader_t *pheader, dloaddef_t *ld ) {
	dtikisurface_t *tsurf;
	dloadsurface_t *loadsurf;
	tikiSurface_t  *surf;
	char           *ptr;
	int             len;
	int             i, j;

	tsurf = (dtikisurface_t *)( (byte *)tiki + tiki->ofs_surfaces );
	for ( loadsurf = ld->loadsurfaces, i = 0; i < ld->numloadsurfaces; i++, loadsurf++ ) {
		ptr = strchr( loadsurf->name, '*' );
		len = ptr - loadsurf->name;
		if ( !ptr && Q_stricmp( loadsurf->name, "all" ) ) {
			surf = (tikiSurface_t *)( (byte *)pheader + pheader->ofsSurfaces );
			for ( j = 0; j < pheader->numSurfaces; j++ ) {
				if ( !Q_stricmp( loadsurf->name, surf->name ) ) {
					TIKI_SetupIndividualSurface( tiki->name, &tsurf[j], surf->name, loadsurf );
					break;
				}
				surf = (tikiSurface_t *)( (byte *)surf + surf->ofsEnd );
			}

			if ( j == pheader->numSurfaces ) {
				TIKI_Error( "TIKI_CopySurfaces: could not find surface %s in %s.\n", loadsurf->name, tiki->name );
			}
		} else {
			surf = (tikiSurface_t *)( (byte *)pheader + pheader->ofsSurfaces );
			for ( j = 0; j < pheader->numSurfaces; j++ ) {
				if ( ( ptr && len && !Q_stricmpn( loadsurf->name, surf->name, len ) ) || !Q_stricmp( loadsurf->name, "all" ) ) {
					TIKI_SetupIndividualSurface( tiki->name, &tsurf[j], surf->name, loadsurf );
				}
				surf = (tikiSurface_t *)( (byte *)surf + surf->ofsEnd );
			}
		}
	}
}

int AnimCompareFunc( const void *a, const void *b ) {
	return Q_stricmp( loaddef.loadanims[*(const int *)a]->alias, loaddef.loadanims[*(const int *)b]->alias );
}

void TIKI_GetAnimOrder( dloaddef_t *ld, int *order ) {
	int i;

	for ( i = 0; i < ld->numanims; i++ ) {
		order[i] = i;
	}

	qsort( order, loaddef.numanims, sizeof( int ), AnimCompareFunc );
}

void TIKI_GetFrameCommandOrder( dloadframecmd_t **cmds, int numcmds, int *order ) {
	int i;

	for ( i = 0; i < numcmds; i++ ) {
		order[i] = i;
	}
}

void TIKI_ProcessAnims( dtiki_t *tiki, dloaddef_t *ld ) {
	int             order[TIKI_MAX_ANIMS];
	int             cmdorder[TIKI_MAX_CLIENT_FRAME_CMDS];
	dloadanim_t    *anim;
	dtikianimdef_t *animdef;
	dtikicmd_t     *cmds;
	byte           *ptr;
	int             i, j, k;
	int             len;

	TIKI_GetAnimOrder( ld, order );

	ptr = (byte *)tiki + tiki->ofs_animdefs[0];
	for ( i = 0; i < tiki->num_anims; i++ ) {
		anim = ld->loadanims[order[i]];
		tiki->ofs_animdefs[i] = ptr - (byte *)tiki;
		animdef = (dtikianimdef_t *)ptr;
		ptr += sizeof( dtikianimdef_t );

		strcpy( animdef->alias, anim->alias );
		strcpy( animdef->fullname, anim->name );
		animdef->weight = anim->weight;
		animdef->flags = anim->flags;
		animdef->handle = anim->handle;
		animdef->blendtime = anim->blendtime;
		animdef->num_server_cmds = anim->num_server_cmds;
		animdef->num_client_cmds = anim->num_client_cmds;
		tancache[animdef->handle].numuses++;

		animdef->ofs_server_cmds = ptr - (byte *)animdef;
		cmds = (dtikicmd_t *)ptr;
		ptr += TIKI_PAD( sizeof( dtikicmd_t ) * animdef->num_server_cmds );
		TIKI_GetFrameCommandOrder( anim->loadservercmds, anim->num_server_cmds, cmdorder );
		for ( j = 0; j < anim->num_server_cmds; j++ ) {
			cmds[j].num_args = anim->loadservercmds[cmdorder[j]]->num_args;
			cmds[j].frame_num = anim->loadservercmds[cmdorder[j]]->frame_num;
			for ( k = 0; k < cmds[j].num_args; k++ ) {
				cmds[j].ofs_args[k] = ptr - (byte *)&cmds[j];
				len = strlen( anim->loadservercmds[cmdorder[j]]->args[k] ) + 1;
				memcpy( ptr, anim->loadservercmds[cmdorder[j]]->args[k], len - 1 );
				ptr += TIKI_PAD( len );
			}
		}

		animdef->ofs_client_cmds = ptr - (byte *)animdef;
		cmds = (dtikicmd_t *)ptr;
		ptr += TIKI_PAD( sizeof( dtikicmd_t ) * animdef->num_client_cmds );
		TIKI_GetFrameCommandOrder( anim->loadclientcmds, anim->num_client_cmds, cmdorder );
		for ( j = 0; j < anim->num_client_cmds; j++ ) {
			cmds[j].num_args = anim->loadclientcmds[cmdorder[j]]->num_args;
			cmds[j].frame_num = anim->loadclientcmds[cmdorder[j]]->frame_num;
			for ( k = 0; k < cmds[j].num_args; k++ ) {
				cmds[j].ofs_args[k] = ptr - (byte *)&cmds[j];
				len = strlen( anim->loadclientcmds[cmdorder[j]]->args[k] ) + 1;
				memcpy( ptr, anim->loadclientcmds[cmdorder[j]]->args[k], len - 1 );
				ptr += TIKI_PAD( len );
			}
		}
	}
}

dtiki_t *TIKI_FillTIKIStructure( dloaddef_t *ld, const char *name, int *defsize ) {
	dtiki_t      *tiki;
	tikiHeader_t *header;
	tikiFrame_t  *frame;
	dloadanim_t  *anim;
	vec3_t        tmp;
	int           size;
	int           i, j;

	header = (tikiHeader_t *)TIKI_GetAnim( ld->loadanims[0]->handle );
	if ( header->ident != TIKI_ANIM_IDENT ) {
		TIKI_Error( "TIKI_FillTIKIStructure: tried to load non-TAN animation '%s' in '%s'.\n", header->name, name );
		return NULL;
	}

	ld->numsurfaces = header->numSurfaces;
	ld->numtags = header->numTags;
	size = TIKI_CalcDefSize( ld );
	*defsize = size;
	tiki = TIKI_InitTiki( ld, name, size );
	TIKI_CopySurfaces( tiki, header, ld );
	TIKI_ProcessAnims( tiki, ld );

	for ( i = 0; i < tiki->num_anims; i++ ) {
		anim = ld->loadanims[i];
		header = (tikiHeader_t *)TIKI_GetAnim( anim->handle );
		if ( header->ident != TIKI_ANIM_IDENT ) {
			TIKI_Error( "TIKI_FillTIKIStructure: tried to load non-TAN animation '%s' for model '%s'.\n", header->name, tiki->name );
			Z_Free( tiki );
			return NULL;
		}

		if ( tiki->num_surfaces != header->numSurfaces ) {
			TIKI_Error( "TIKI_FillTIKIStructure: tikianim %s has different number of surfaces in %s, skipping.\n", header->name, tiki->name );
			Z_Free( tiki );
			return NULL;
		}

		if ( tiki->num_tags != header->numTags ) {
			TIKI_Error( "TIKI_FillTIKIStructure: tikianim %s has different number of tags in %s, skipping.\n", header->name, tiki->name );
			Z_Free( tiki );
			return NULL;
		}

		frame = (tikiFrame_t *)( (byte *)header + header->ofsFrames );
		for ( j = 0; j < header->numFrames; j++, frame++ ) {
			VectorAdd( frame->bounds[0], tiki->load_origin, tmp );
			AddPointToBounds( tmp, tiki->mins, tiki->maxs );
			VectorAdd( frame->bounds[1], tiki->load_origin, tmp );
			AddPointToBounds( tmp, tiki->mins, tiki->maxs );
		}
	}

	return tiki;
}

void TIKI_ParseFrameCommands( dloaddef_t *ld, dloadframecmd_t **cmdlist, int maxcmds, int *numcmds, int numframes, const char *path ) {
	const char      *token;
	dloadframecmd_t *cmd;
	qboolean         inparen = qfalse;
	int              framenum = 0;

	ld->tikiFile.GetToken( qtrue );
	while ( ld->tikiFile.TokenAvailable( qtrue ) ) {
		token = ld->tikiFile.GetToken( qtrue );
		if ( !Q_stricmp( token, "}" ) ) {
			break;
		}

		if ( *numcmds < maxcmds ) {
			cmdlist[*numcmds] = (dloadframecmd_t *)TIKI_AllocStorage( sizeof( dloadframecmd_t ) );
			cmd = cmdlist[*numcmds];
			if ( !cmd ) {
				TIKI_Error( "TIKI_ParseFrameCommands: could not allocate storage for dloadframecmd_t in %s on line %d.\n", path, ld->tikiFile.GetLineNumber() );
			} else {
				cmd->num_args = 0;
				( *numcmds )++;

				if ( !Q_stricmp( token, "start" ) ) {
					framenum = 0;
				} else if ( !Q_stricmp( token, "first" ) ) {
					framenum = 0;
				} else if ( !Q_stricmp( token, "end" ) ) {
					framenum = numframes - 1;
				} else if ( !Q_stricmp( token, "last" ) ) {
					framenum = numframes - 1;
				} else if ( !Q_stricmp( token, "every" ) ) {
					framenum = TIKI_FRAME_CMD_EVERY_FRAME;
				} else if ( !Q_stricmp( token, "exit" ) ) {
					framenum = TIKI_FRAME_CMD_EXIT;
				} else if ( !Q_stricmp( token, "entry" ) ) {
					framenum = TIKI_FRAME_CMD_ENTRY;
				} else if ( !Q_stricmp( token, "enter" ) ) {
					framenum = TIKI_FRAME_CMD_ENTRY;
				} else if ( !Q_stricmp( token, "(" ) ) {
					inparen = qtrue;
					ld->tikiFile.UnGetToken();
				} else if ( !Q_stricmp( token, ")" ) ) {
					inparen = qfalse;
					ld->tikiFile.UnGetToken();
				} else if ( inparen ) {
					ld->tikiFile.UnGetToken();
				} else {
					framenum = atol( token );
				}

				if ( ( framenum > TIKI_FRAME_CMD_LAST_SPECIAL ) && ( framenum < numframes ) ) {
					cmd->frame_num = framenum;
					while ( ld->tikiFile.TokenAvailable( qfalse ) ) {
						token = ld->tikiFile.GetToken( qfalse );
						if ( cmd->num_args < TIKI_MAX_FRAME_CMD_ARGS ) {
							cmd->args[cmd->num_args] = (char *)TIKI_AllocStorageString( strlen( token ) );
							if ( !cmd->args[cmd->num_args] ) {
								TIKI_Error( "TIKI_ParseFrameCommands: could not allocate storage for argument %s in %s on line %d.\n", token, path, ld->tikiFile.GetLineNumber() );
							} else {
								strcpy( cmd->args[cmd->num_args], token );
								cmd->num_args++;
							}
						} else {
							TIKI_Error( "TIKI_ParseFrameCommands: too many args in anim commands in %s.\n", path );
						}
					}
				} else {
					TIKI_Error( "TIKI_ParseFrameCommands: illegal frame number %d on line %d in %s\n", framenum, ld->tikiFile.GetLineNumber(), path );
					while ( ld->tikiFile.TokenAvailable( qfalse ) ) {
						ld->tikiFile.GetToken( qfalse );
					}
					( *numcmds )--;
				}
			}
		} else {
			TIKI_Error( "TIKI_ParseFrameCommands: too many anim commands in %s.\n", path );
			while ( ld->tikiFile.TokenAvailable( qfalse ) ) {
				ld->tikiFile.GetToken( qfalse );
			}
		}
	}
}

void TIKI_ParseAnimationCommands( dloaddef_t *ld, dloadanim_t *anim, const char *path ) {
	const char *token;
	void       *header;
	int         numframes;

	header = TIKI_GetAnim( anim->handle );
	if ( *(int *)header == TIKI_SKEL_ANIM_IDENT ) {
		numframes = ( (skelAnimHeader_t *)header )->numFrames;
	} else {
		numframes = ( (tikiHeader_t *)header )->numFrames;
	}

	while ( ld->tikiFile.TokenAvailable( qtrue ) ) {
		token = ld->tikiFile.GetToken( qtrue );
		if ( !Q_stricmp( token, "client" ) ) {
			TIKI_ParseFrameCommands( ld, anim->loadclientcmds, TIKI_MAX_CLIENT_FRAME_CMDS, &anim->num_client_cmds, numframes, path );
		} else if ( !Q_stricmp( token, "server" ) ) {
			TIKI_ParseFrameCommands( ld, anim->loadservercmds, TIKI_MAX_SERVER_FRAME_CMDS, &anim->num_server_cmds, numframes, path );
		} else if ( !Q_stricmp( token, "}" ) ) {
			break;
		} else {
			TIKI_Error( "TIKI_ParseAnimationCommands: unknown anim command %s in %s on line %d, skipping line.\n", token, path, ld->tikiFile.GetLineNumber() );
			while ( ld->tikiFile.TokenAvailable( qfalse ) ) {
				ld->tikiFile.GetToken( qfalse );
			}
		}
	}
}

void TIKI_ParseAnimationFlags( dloaddef_t *ld, dloadanim_t *anim, const char *path ) {
	const char *token;

	anim->weight = 1.0f;
	anim->flags = 0;
	anim->blendtime = 200;

	while ( ld->tikiFile.TokenAvailable( qfalse ) ) {
		token = ld->tikiFile.GetToken( qfalse );
		if ( !Q_stricmp( token, "weight" ) ) {
			anim->weight = ld->tikiFile.GetFloat( qfalse );
		} else if ( !Q_stricmp( token, "deltadriven" ) ) {
			anim->flags |= MDL_ANIM_DELTA_DRIVEN;
		} else if ( !Q_stricmp( token, "default_angles" ) ) {
			anim->flags |= MDL_ANIM_DEFAULT_ANGLES;
		} else if ( !Q_stricmp( token, "notimecheck" ) ) {
			anim->flags |= MDL_ANIM_NO_TIMECHECK;
		} else if ( !Q_stricmp( token, "torso_adjust" ) ) {
			anim->flags |= MDL_ANIM_TORSO_ADJUST;
		} else if ( !Q_stricmp( token, "crossblend" ) ) {
			anim->blendtime = ld->tikiFile.GetInteger( qfalse );
		} else {
			TIKI_Error( "Unknown Animation flag %s in %s\n", token, path );
		}
	}
}

int TIKI_ParseSurfaceFlag( const char *token ) {
	int flags;

	flags = 0;
	if ( !Q_stricmp( token, "skin1" ) ) {
		flags = MDL_SURFACE_SKINOFFSET_BIT0;
	} else if ( !Q_stricmp( token, "skin2" ) ) {
		flags = MDL_SURFACE_SKINOFFSET_BIT1;
	} else if ( !Q_stricmp( token, "skin3" ) ) {
		flags = MDL_SURFACE_SKINOFFSET_BIT0 | MDL_SURFACE_SKINOFFSET_BIT1;
	} else if ( !Q_stricmp( token, "nodraw" ) ) {
		flags = MDL_SURFACE_NODRAW;
	} else if ( !Q_stricmp( token, "nodamage" ) ) {
		flags = MDL_SURFACE_SKIN_NO_DAMAGE;
	} else if ( !Q_stricmp( token, "crossfade" ) ) {
		flags = MDL_SURFACE_CROSSFADE_SKINS;
	} else if ( !Q_stricmp( token, "nomipmaps" ) ) {
		flags = MDL_SURFACE_NOMIPMAPS;
	} else if ( !Q_stricmp( token, "nopicmip" ) ) {
		flags = MDL_SURFACE_NOPICMIP;
	} else {
		TIKI_Error( "Unknown surface flag %s\n", token );
	}

	return flags;
}

qboolean TIKI_ParseSetup( dloaddef_t *ld, const char *path ) {
	const char *token;
	char        name[256];
	int         i;
	int         flags;
	char        c;

	ld->tikiFile.GetToken( qtrue );
	CL_UpdateLoadingScreen();
	while ( ld->tikiFile.TokenAvailable( qtrue ) ) {
		token = ld->tikiFile.GetToken( qtrue );
		if ( !Q_stricmp( token, "scale" ) ) {
			ld->load_scale = atof( ld->tikiFile.GetToken( qfalse ) );
			if ( ld->load_scale <= 0.0f ) {
				ld->load_scale = 1.0f;
			}
		} else if ( !Q_stricmp( token, "lod_scale" ) ) {
			ld->lod_scale = atof( ld->tikiFile.GetToken( qfalse ) ) / 5.0;
		} else if ( !Q_stricmp( token, "lod_bias" ) ) {
			ld->lod_bias = atof( ld->tikiFile.GetToken( qfalse ) );
		} else if ( !Q_stricmp( token, "skelmodel" ) ) {
			if ( ld->skelIndex != -1 ) {
				TIKI_Error( "TIKI_ParseSetup: skelmodel called twice on %s, skipping line.\n", token, path );
			} else {
				token = ld->tikiFile.GetToken( qfalse );
				Q_strncpyz( ld->skelname, ld->path, sizeof( ld->skelname ) );
				Q_strcat( ld->skelname, sizeof( ld->skelname ), token );
				ld->skelIndex = TIKI_RegisterSkel( ld->skelname );
				if ( ld->skelIndex < 0 ) {
					return qfalse;
				}
			}
		} else if ( !Q_stricmp( token, "path" ) ) {
			token = ld->tikiFile.GetToken( qfalse );
			Q_strncpyz( ld->path, token, sizeof( ld->path ) - 1 );
			c = ld->path[strlen( ld->path ) - 1];
			if ( c != '/' && c != '\\' ) {
				strcat( ld->path, "/" );
			}
		} else if ( !Q_stricmp( token, "origin" ) ) {
			ld->load_origin[0] = ld->tikiFile.GetFloat( qfalse );
			ld->load_origin[1] = ld->tikiFile.GetFloat( qfalse );
			ld->load_origin[2] = ld->tikiFile.GetFloat( qfalse );
		} else if ( !Q_stricmp( token, "lightoffset" ) ) {
			ld->light_offset[0] = ld->tikiFile.GetFloat( qfalse );
			ld->light_offset[1] = ld->tikiFile.GetFloat( qfalse );
			ld->light_offset[2] = ld->tikiFile.GetFloat( qfalse );
		} else if ( !Q_stricmp( token, "radius" ) ) {
			ld->radius = ld->tikiFile.GetFloat( qfalse );
		} else if ( !Q_stricmp( token, "surface" ) ) {
			token = ld->tikiFile.GetToken( qfalse );
			for ( i = 0; i < ld->numloadsurfaces; i++ ) {
				if ( !Q_stricmp( ld->loadsurfaces[i].name, token ) ) {
					break;
				}
			}

			if ( i == ld->numloadsurfaces ) {
				if ( i == 24 ) {
					TIKI_Error( "TIKI_ParseSetup: too many surfaces in %s.\n", path );
					ld->tikiFile.SkipToEOL();
					continue;
				}
				flags = 0;
				ld->numloadsurfaces++;
			} else {
				flags = ld->loadsurfaces[i].flags;
			}

			Q_strncpyz( ld->loadsurfaces[i].name, token, sizeof( ld->loadsurfaces[i].name ) );
			while ( ld->tikiFile.TokenAvailable( qfalse ) ) {
				token = ld->tikiFile.GetToken( qfalse );
				if ( !Q_stricmp( token, "flags" ) ) {
					flags |= TIKI_ParseSurfaceFlag( ld->tikiFile.GetToken( qfalse ) );
				} else if ( !Q_stricmp( token, "damage" ) ) {
					ld->loadsurfaces[i].damage_multiplier = ld->tikiFile.GetFloat( qfalse );
				} else if ( !Q_stricmp( token, "shader" ) ) {
					if ( ld->loadsurfaces[i].numskins >= MAX_TIKI_SKINS ) {
						TIKI_Error( "TIKI_ParseSetup: Too many skins defined for surface %s in %s.\n", ld->loadsurfaces[i].name, path );
						ld->tikiFile.GetToken( qfalse );
					} else {
						token = ld->tikiFile.GetToken( qfalse );
						if ( strstr( token, "." ) ) {
							Q_strncpyz( name, ld->path, sizeof( name ) );
							Q_strcat( name, sizeof( name ), token );
							Q_strncpyz( ld->loadsurfaces[i].shader[ld->loadsurfaces[i].numskins], name, MAX_SHADERNAME );
						} else {
							Q_strncpyz( ld->loadsurfaces[i].shader[ld->loadsurfaces[i].numskins], token, MAX_SHADERNAME );
						}
						ld->loadsurfaces[i].numskins++;
					}
				} else {
					TIKI_Error( "TIKI_ParseSetup: unknown shader command %s in %s for surface %s on line %d, skipping line.\n", token, path, ld->loadsurfaces[i].name, ld->tikiFile.GetLineNumber() );
				}
			}

			ld->loadsurfaces[i].flags = flags;
		} else if ( !Q_stricmp( token, "}" ) ) {
			return qtrue;
		} else {
			TIKI_Error( "TIKI_ParseSetup: unknown setup command %s in %s on line %d, skipping line.\n", token, path, ld->tikiFile.GetLineNumber() );
			while ( ld->tikiFile.TokenAvailable( qfalse ) ) {
				ld->tikiFile.GetToken( qfalse );
			}
		}

		CL_UpdateLoadingScreen();
	}

	return qtrue;
}

void TIKI_ParseInitCommands( dloaddef_t *ld, dloadinitcmd_t **cmdlist, int maxcmds, int *numcmds, const char *path ) {
	const char     *token;
	dloadinitcmd_t *cmd;

	ld->tikiFile.GetToken( qtrue );
	while ( ld->tikiFile.TokenAvailable( qtrue ) ) {
		token = ld->tikiFile.GetToken( qtrue );
		if ( !Q_stricmp( token, "}" ) ) {
			break;
		}

		if ( *numcmds < maxcmds ) {
			cmdlist[*numcmds] = (dloadinitcmd_t *)TIKI_AllocStorage( sizeof( dloadinitcmd_t ) );
			cmd = cmdlist[*numcmds];
			if ( !cmd ) {
				TIKI_Error( "TIKI_ParseInitCommands: could not allocate storage for dloadinitcmd_t in %s on line %d.\n", path, ld->tikiFile.GetLineNumber() );
			} else {
				cmd->num_args = 0;
				( *numcmds )++;
				ld->tikiFile.UnGetToken();
				while ( ld->tikiFile.TokenAvailable( qfalse ) ) {
					token = ld->tikiFile.GetToken( qfalse );
					if ( cmd->num_args < TIKI_MAX_FRAME_CMD_ARGS ) {
						cmd->args[cmd->num_args] = (char *)TIKI_AllocStorageString( strlen( token ) );
						if ( !cmd->args[cmd->num_args] ) {
							TIKI_Error( "TIKI_ParseInitCommands: could not allocate storage for argument %s in %s on line %d.\n", token, path, ld->tikiFile.GetLineNumber() );
						} else {
							strcpy( cmd->args[cmd->num_args], token );
							cmd->num_args++;
						}
					} else {
						TIKI_Error( "TIKI_ParseInitCommands: too many args in init commands in %s.\n", path );
					}
				}
			}
		} else {
			TIKI_Error( "TIKI_ParseInitCommands: too many init commands in %s.\n", path );
			while ( ld->tikiFile.TokenAvailable( qfalse ) ) {
				ld->tikiFile.GetToken( qfalse );
			}
		}
	}
}

void TIKI_ParseInit( dloaddef_t *ld, const char *path ) {
	const char *token;

	ld->tikiFile.GetToken( qtrue );
	CL_UpdateLoadingScreen();
	while ( ld->tikiFile.TokenAvailable( qtrue ) ) {
		token = ld->tikiFile.GetToken( qtrue );
		if ( !Q_stricmp( token, "client" ) ) {
			TIKI_ParseInitCommands( ld, ld->loadclientinitcmds, TIKI_MAX_INIT_CMDS, &ld->numclientinitcmds, path );
		} else if ( !Q_stricmp( token, "server" ) ) {
			TIKI_ParseInitCommands( ld, ld->loadserverinitcmds, TIKI_MAX_INIT_CMDS, &ld->numserverinitcmds, path );
		} else if ( !Q_stricmp( token, "}" ) ) {
			break;
		} else {
			TIKI_Error( "TIKI_ParseInit: unknown init command %s in %s on line %d, skipping line.\n", token, path, ld->tikiFile.GetLineNumber() );
			while ( ld->tikiFile.TokenAvailable( qfalse ) ) {
				ld->tikiFile.GetToken( qfalse );
			}
		}

		CL_UpdateLoadingScreen();
	}
}

void TIKI_SwapCachedTIKI( dtiki_t *tiki ) {
	dtikicmd_t     *cmd;
	dtikisurface_t *surf;
	dtikianimdef_t *animdef;
	int             i, j, k;

	tiki->num_surfaces = LittleLong( tiki->num_surfaces );
	tiki->num_tags = LittleLong( tiki->num_tags );
	tiki->num_anims = LittleLong( tiki->num_anims );
	tiki->num_client_initcmds = LittleLong( tiki->num_client_initcmds );
	tiki->ofs_client_initcmds = LittleLong( tiki->ofs_client_initcmds );
	tiki->num_server_initcmds = LittleLong( tiki->num_server_initcmds );
	tiki->ofs_server_initcmds = LittleLong( tiki->ofs_server_initcmds );
	tiki->ofs_surfaces = LittleLong( tiki->ofs_surfaces );
	tiki->load_scale = LittleFloat( &tiki->load_scale );
	tiki->lod_scale = LittleFloat( &tiki->lod_scale );
	tiki->lod_bias = LittleFloat( &tiki->lod_bias );
	for ( i = 0; i < 3; i++ ) {
		tiki->light_offset[i] = LittleFloat( &tiki->light_offset[i] );
		tiki->load_origin[i] = LittleFloat( &tiki->load_origin[i] );
		tiki->mins[i] = LittleFloat( &tiki->mins[i] );
		tiki->maxs[i] = LittleFloat( &tiki->maxs[i] );
	}
	tiki->radius = LittleFloat( &tiki->radius );

	for ( i = 0; i < tiki->num_anims; i++ ) {
		tiki->ofs_animdefs[i] = LittleLong( tiki->ofs_animdefs[i] );
	}

	for ( j = 0; j < tiki->num_client_initcmds; j++ ) {
		cmd = (dtikicmd_t *)( (byte *)tiki + tiki->ofs_client_initcmds ) + j;
		cmd->frame_num = LittleLong( cmd->frame_num );
		cmd->num_args = LittleLong( cmd->num_args );
		for ( k = 0; k < cmd->num_args; k++ ) {
			cmd->ofs_args[k] = LittleLong( cmd->ofs_args[k] );
		}
	}

	for ( j = 0; j < tiki->num_server_initcmds; j++ ) {
		cmd = (dtikicmd_t *)( (byte *)tiki + tiki->ofs_server_initcmds ) + j;
		cmd->frame_num = LittleLong( cmd->frame_num );
		cmd->num_args = LittleLong( cmd->num_args );
		for ( k = 0; k < cmd->num_args; k++ ) {
			cmd->ofs_args[k] = LittleLong( cmd->ofs_args[k] );
		}
	}

	for ( i = 0; i < tiki->num_surfaces; i++ ) {
		surf = (dtikisurface_t *)( (byte *)tiki + tiki->ofs_surfaces ) + i;
		surf->damage_multiplier = LittleFloat( &surf->damage_multiplier );
		surf->numskins = LittleLong( surf->numskins );
		surf->flags = LittleLong( surf->flags );
	}

	for ( i = 0; i < tiki->num_anims; i++ ) {
		animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[i] );
		float weight = animdef->weight;
		animdef->weight = LittleFloat( &weight );
		animdef->blendtime = LittleLong( animdef->blendtime );
		animdef->flags = LittleLong( animdef->flags );
		animdef->num_client_cmds = LittleLong( animdef->num_client_cmds );
		animdef->num_server_cmds = LittleLong( animdef->num_server_cmds );
		animdef->ofs_client_cmds = LittleLong( animdef->ofs_client_cmds );
		animdef->ofs_server_cmds = LittleLong( animdef->ofs_server_cmds );

		for ( j = 0; j < animdef->num_client_cmds; j++ ) {
			cmd = (dtikicmd_t *)( (byte *)animdef + animdef->ofs_client_cmds ) + j;
			cmd->frame_num = LittleLong( cmd->frame_num );
			cmd->num_args = LittleLong( cmd->num_args );
			for ( k = 0; k < cmd->num_args; k++ ) {
				cmd->ofs_args[k] = LittleLong( cmd->ofs_args[k] );
			}
		}

		for ( j = 0; j < animdef->num_server_cmds; j++ ) {
			cmd = (dtikicmd_t *)( (byte *)animdef + animdef->ofs_server_cmds ) + j;
			cmd->frame_num = LittleLong( cmd->frame_num );
			cmd->num_args = LittleLong( cmd->num_args );
			for ( k = 0; k < cmd->num_args; k++ ) {
				cmd->ofs_args[k] = LittleLong( cmd->ofs_args[k] );
			}
		}
	}
}

void TIKI_SaveCachedTIKIfile( const char *path, dtiki_t *tiki, int size ) {
	int          version;
	char         filename[MAX_OSPATH];
	fileHandle_t f;

	COM_StripExtension( path, filename );
	strcat( filename, ".cik" );
	f = FS_FOpenFileWrite( filename );
	if ( f ) {
		version = 1;
		FS_Write( &version, sizeof( version ), f );
		FS_Write( tiki, size, f );
		FS_FCloseFile( f );
	}
}

qboolean TIKI_RefreshCachedFile( const char *path ) {
	char filename[MAX_OSPATH];

	COM_StripExtension( path, filename );
	strcat( filename, ".cik" );
	return (qboolean)( FS_FileNewer( path, filename ) > 0 );
}

dtiki_t *TIKI_GetTiki( int handle ) {
	if ( handle >= 0 && handle <= cache_maxtikis ) {
		if ( !tikicache[handle].tiki ) {
			TIKI_Error( "TIKI_GetTiki: NULL pointer for %s\n", tikicache[handle].name );
			return NULL;
		}
		return tikicache[handle].tiki;
	}

	TIKI_Error( "TIKI_GetTiki: handle %d out of range\n", handle );
	return NULL;
}

#ifdef ALICE_VITA
// COM_Parse in the engine uses COM_GetToken. A plain name is exactly
// one nonempty, unquoted token without a leading comment or whitespace.
// Keep the original parser for anything else, including truncation.
static int TIKI_PlainTokenBytes( const char *s ) {
	if ( !s[0] || s[0] == '"' || ( s[0] == '/' && ( s[1] == '/' || s[1] == '*' ) ) )
		return 0;
	int n = 0;
	for ( ; s[n]; ++n ) {
		if ( (unsigned char)s[n] <= ' ' )
			return 0;
	}
	return ( n < MAX_OSPATH && n < MAX_STRING_CHARS ) ? n + 1 : 0;
}

extern "C" char com_token[MAX_STRING_CHARS];
extern "C" qboolean TIKI_VitaUseModelToken( int handle, const char *raw ) {
	if ( handle < 0 || handle > cache_maxtikis || !raw )
		return qfalse;
	const tikicache_t *entry = &tikicache[handle];
	if ( !entry->tiki || !entry->tokenBytes || strcmp( raw, entry->name ) )
		return qfalse;

	// COM_GetToken publishes the unpadded token, including its terminator.
	// An exact byte match also proves the case-insensitive handle check.
	memcpy( com_token, entry->name, entry->tokenBytes );
	return qtrue;
}
#endif

qboolean TIKI_TikiHandleValid( int handle, const char *name ) {
	if ( handle >= 0 && handle <= cache_maxtikis && tikicache[handle].tiki ) {
		return (qboolean)!Q_stricmp( tikicache[handle].name, name );
	}

	return qfalse;
}

void TIKI_FreeTiki( int handle ) {
#ifdef ALICE_VITA
	TIKI_ClearTagPoses();
#endif
	dtiki_t        *tiki;
	dtikianimdef_t *animdef;
	int             i;

	if ( handle >= 0 && handle <= cache_maxtikis ) {
		tiki = tikicache[handle].tiki;
		if ( !tiki ) {
			TIKI_Error( "TIKI_FreeTiki: NULL pointer for %s\n", tikicache[handle].name );
			return;
		}

		if ( tiki->alias_list ) {
			Alias_ListDelete( (AliasList_t *)tiki->alias_list );
		}

		for ( i = 0; i < tiki->num_anims; i++ ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[i] );
			if ( animdef->handle >= 0 && animdef->handle <= cache_maxanims ) {
				tancache[animdef->handle].numuses--;
				if ( tancache[animdef->handle].numuses <= 0 ) {
					TIKI_FreeAnim( animdef->handle );
				}
			}
		}

		if ( tiki->skelIndex >= 0 && tiki->skelIndex <= cache_maxskel ) {
			skelcache[tiki->skelIndex].numuses--;
			if ( skelcache[tiki->skelIndex].numuses <= 0 ) {
				TIKI_FreeSkel( tiki->skelIndex );
			}
		}

		Z_Free( tikicache[handle].tiki );
		cache_numtikis--;
		tikicache[handle].tiki = NULL;
	} else {
		TIKI_Error( "TIKI_FreeTiki: handle %d out of range\n", handle );
	}
}

void TIKI_FreeAll( void ) {
	int i;

	for ( i = 0; i <= cache_maxtikis; i++ ) {
		if ( tikicache[i].tiki ) {
			TIKI_FreeTiki( i );
		}
	}

	if ( cache_numtikis ) {
		TIKI_Error( "TIKI_FreeAll: cache_numtikis non-zero\n" );
	}

	cache_maxtikis = 0;
}

const char *TIKI_Alias_Find( int handle, const char *alias ) {
	dtiki_t *tiki;

	tiki = TIKI_GetTiki( handle );
	if ( tiki && tiki->alias_list ) {
		return Alias_ListFind( (AliasList_t *)tiki->alias_list, alias );
	}

	return NULL;
}

qboolean TIKI_Alias_Add( int handle, const char *alias, const char *name, const char *parameters ) {
	dtiki_t *tiki;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( !tiki->alias_list ) {
			tiki->alias_list = AliasList_New( tiki->name );
		}

		return Alias_ListAdd( (AliasList_t *)tiki->alias_list, alias, name, parameters );
	}

	return qfalse;
}

void TIKI_Alias_Dump( int handle ) {
	dtiki_t *tiki;

	tiki = TIKI_GetTiki( handle );
	if ( tiki && tiki->alias_list ) {
		Alias_ListDump( (AliasList_t *)tiki->alias_list );
	}
}

void TIKI_Alias_Clear( int handle ) {
	dtiki_t *tiki;

	tiki = TIKI_GetTiki( handle );
	if ( tiki && tiki->alias_list ) {
		Alias_ListClear( (AliasList_t *)tiki->alias_list );
	}
}

const char *TIKI_Alias_FindRandom( int handle, const char *alias ) {
	dtiki_t *tiki;

	tiki = TIKI_GetTiki( handle );
	if ( tiki && tiki->alias_list ) {
		return Alias_ListFindRandom( (AliasList_t *)tiki->alias_list, alias );
	}

	return NULL;
}

const char *TIKI_Alias_FindDialog( int handle, const char *alias, int random, int entity_number ) {
	dtiki_t *tiki;

	tiki = TIKI_GetTiki( handle );
	if ( tiki && tiki->alias_list ) {
		return Alias_ListFindDialog( (AliasList_t *)tiki->alias_list, alias, random, entity_number );
	}

	return NULL;
}

void TIKI_Alias_UpdateDialog( int handle, const char *alias, int number_of_times_played, byte been_played_this_loop, int last_time_played ) {
	dtiki_t *tiki;

	tiki = TIKI_GetTiki( handle );
	if ( tiki && tiki->alias_list ) {
		Alias_ListUpdateDialog( (AliasList_t *)tiki->alias_list, alias, number_of_times_played, been_played_this_loop, last_time_played );
	}
}

void TIKI_Alias_AddActorDialog( int handle, const char *alias, int actor_number, int number_of_times_played, byte been_played_this_loop, int last_time_played ) {
	dtiki_t *tiki;

	tiki = TIKI_GetTiki( handle );
	if ( tiki && tiki->alias_list ) {
		Alias_ListAddActorDialog( (AliasList_t *)tiki->alias_list, alias, actor_number, number_of_times_played, been_played_this_loop, last_time_played );
	}
}

void *TIKI_Alias_GetList( int handle ) {
	dtiki_t *tiki;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		return tiki->alias_list;
	}

	return NULL;
}

const char *TIKI_NameForNum( int tikihandle ) {
	dtiki_t *tiki;

	tiki = TIKI_GetTiki( tikihandle );
	return tiki->name;
}

int TIKI_NumAnims( int handle ) {
	dtiki_t *tiki;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		return tiki->num_anims;
	}

	return 0;
}

int TIKI_NumSurfaces( int handle ) {
	dtiki_t *tiki;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		return tiki->num_surfaces;
	}

	return 0;
}

int TIKI_NumTags( int handle ) {
	dtiki_t *tiki;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		return tiki->num_tags;
	}

	return 0;
}

qboolean TIKI_InitCommands_Server( int handle, tiki_cmd_t *tiki_cmd ) {
	dtiki_t    *tiki;
	dtikicmd_t *cmd;
	int         i, j;

	tiki_cmd->num_cmds = 0;
	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		for ( i = 0; i < tiki->num_server_initcmds; i++ ) {
			cmd = (dtikicmd_t *)( (byte *)tiki + tiki->ofs_server_initcmds ) + i;
			if ( tiki_cmd->num_cmds < TIKI_CMD_MAX_CMDS ) {
				if ( cmd->num_args > TIKI_CMD_MAX_ARGS ) {
					TIKI_Error( "TIKI_InitCommands_Server: Too many args for cmd in %s\n", tiki->name );
				} else {
					tiki_cmd->cmds[tiki_cmd->num_cmds].num_args = cmd->num_args;
					for ( j = 0; j < cmd->num_args; j++ ) {
						tiki_cmd->cmds[tiki_cmd->num_cmds].args[j] = (char *)cmd + cmd->ofs_args[j];
					}
					tiki_cmd->num_cmds++;
				}
			} else {
				TIKI_Error( "TIKI_InitCommands_Server: Too many cmds for %s\n", tiki->name );
				return qfalse;
			}
		}

		return qtrue;
	}

	return qfalse;
}

qboolean TIKI_InitCommands_Client( int handle, tiki_cmd_t *tiki_cmd ) {
	dtiki_t    *tiki;
	dtikicmd_t *cmd;
	int         i, j;

	tiki_cmd->num_cmds = 0;
	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		for ( i = 0; i < tiki->num_client_initcmds; i++ ) {
			cmd = (dtikicmd_t *)( (byte *)tiki + tiki->ofs_client_initcmds ) + i;
			if ( tiki_cmd->num_cmds < TIKI_CMD_MAX_CMDS ) {
				if ( cmd->num_args > TIKI_CMD_MAX_ARGS ) {
					TIKI_Error( "TIKI_InitCommands_Client: Too many args for cmd in %s\n", tiki->name );
				} else {
					tiki_cmd->cmds[tiki_cmd->num_cmds].num_args = cmd->num_args;
					for ( j = 0; j < cmd->num_args; j++ ) {
						tiki_cmd->cmds[tiki_cmd->num_cmds].args[j] = (char *)cmd + cmd->ofs_args[j];
					}
					tiki_cmd->num_cmds++;
				}
			} else {
				TIKI_Error( "TIKI_InitCommands_Client: Too many cmds for %s.\n", tiki->name );
				return qfalse;
			}
		}

		return qtrue;
	}

	return qfalse;
}

void TIKI_CalculateBounds( int handle, float scale, vec3_t mins, vec3_t maxs ) {
	dtiki_t *tiki;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		mins[0] = tiki->mins[0] * tiki->load_scale * scale;
		maxs[0] = tiki->maxs[0] * tiki->load_scale * scale;
		mins[1] = tiki->mins[1] * tiki->load_scale * scale;
		maxs[1] = tiki->maxs[1] * tiki->load_scale * scale;
		mins[2] = tiki->mins[2] * tiki->load_scale * scale;
		maxs[2] = tiki->maxs[2] * tiki->load_scale * scale;
	} else {
		VectorSet( mins, 0, 0, 0 );
		VectorSet( maxs, 0, 0, 0 );
	}
}

float TIKI_GlobalRadius( int handle ) {
	dtiki_t *tiki;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		return tiki->radius;
	}

	return 0;
}

const char *TIKI_Anim_NameForNum( int handle, int animnum ) {
	dtiki_t        *tiki;
	dtikianimdef_t *animdef;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			return animdef->alias;
		}

		TIKI_Error( "TIKI_Anim_NameForNum: Anim %d out of range for %s.\n", animnum, tiki->name );
	}

	return NULL;
}

int TIKI_Anim_NumForName( int handle, const char *name ) {
	dtiki_t        *tiki;
	dtikianimdef_t *animdef;
	int             i;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		for ( i = 0; i < tiki->num_anims; i++ ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[i] );
			if ( !Q_stricmp( animdef->alias, name ) ) {
				return i;
			}
		}

		return -1;
	}

	return -1;
}

int TIKI_Anim_Random( int handle, const char *name ) {
	dtiki_t        *tiki;
	dtikianimdef_t *animdef;
	float           r;
	int             len;
	float           totalweight;
	float           weights[16];
	int             anims[16];
	int             num;
	int             diff;
	int             i;

	if ( !name ) {
		return -1;
	}

	len = strlen( name );
	if ( !len ) {
		return -1;
	}

	totalweight = 0;
	num = 0;
	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		for ( i = 0; i < tiki->num_anims; i++ ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[i] );
			diff = Q_stricmpn( animdef->alias, name, len );
			if ( !diff ) {
				if ( animdef->alias[len] != '_' ) {
					if ( num >= 16 ) {
						break;
					}
					anims[num] = i;
					totalweight += animdef->weight;
					weights[num] = animdef->weight;
					num++;
				}
			} else if ( diff > 0 ) {
				break;
			}
		}

		if ( num ) {
			r = rand() * totalweight / (double)RAND_MAX;
			for ( i = 0; i < num; i++ ) {
				r -= weights[i];
				if ( r <= 0 ) {
					break;
				}
			}

			return anims[i];
		}

		return -1;
	}

	return -1;
}

int TIKI_Anim_Flags( int handle, int animnum ) {
	dtiki_t        *tiki;
	dtikianimdef_t *animdef;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			return animdef->flags;
		}

		TIKI_Error( "TIKI_Anim_Flags: Anim %d out of range for %s.\n", animnum, tiki->name );
	}

	return 0;
}

qboolean TIKI_Anim_HasServerCommands( int handle, int animnum ) {
	dtiki_t        *tiki;
	dtikianimdef_t *animdef;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			return (qboolean)( animdef->num_server_cmds > 0 );
		}

		TIKI_Error( "TIKI_Anim_HasServerCommands: Anim %d out of range for %s.\n", animnum, tiki->name );
	}

	return qfalse;
}

qboolean TIKI_Anim_HasClientCommands( int handle, int animnum ) {
	dtiki_t        *tiki;
	dtikianimdef_t *animdef;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			return (qboolean)( animdef->num_client_cmds > 0 );
		}

		TIKI_Error( "TIKI_Anim_HasClientCommands: Anim %d out of range for %s.\n", animnum, tiki->name );
	}

	return qfalse;
}

int TIKI_Anim_CrossblendTime( int handle, int animnum ) {
	dtiki_t        *tiki;
	dtikianimdef_t *animdef;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			return animdef->blendtime;
		}

		TIKI_Error( "TIKI_Anim_CrossblendTime: Anim %d out of range for %s.\n", animnum, tiki->name );
	}

	return 0;
}

qboolean TIKI_Frame_Commands_Server( int handle, int animnum, int framenum, tiki_cmd_t *tiki_cmd ) {
	dtiki_t        *tiki;
	dtikianimdef_t *animdef;
	dtikicmd_t     *cmd;
	qboolean        found;
	int             i, j;

	found = qfalse;
	tiki_cmd->num_cmds = 0;
	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			for ( i = 0; i < animdef->num_server_cmds; i++ ) {
				cmd = (dtikicmd_t *)( (byte *)animdef + animdef->ofs_server_cmds ) + i;
				if ( ( cmd->frame_num == framenum ) || ( ( cmd->frame_num == TIKI_FRAME_CMD_EVERY_FRAME ) && ( framenum >= 0 ) ) ) {
					if ( tiki_cmd->num_cmds < TIKI_CMD_MAX_CMDS ) {
						tiki_cmd->cmds[tiki_cmd->num_cmds].num_args = cmd->num_args;
						for ( j = 0; j < cmd->num_args; j++ ) {
							tiki_cmd->cmds[tiki_cmd->num_cmds].args[j] = (char *)cmd + cmd->ofs_args[j];
						}
						tiki_cmd->num_cmds++;
						found = qtrue;
					} else {
						TIKI_Error( "TIKI_Frame_Commands_Server: Too many cmds for anim %d frame %d in %s.\n", animnum, framenum, tiki->name );
						return qfalse;
					}
				}
			}

			return found;
		}

		TIKI_Error( "TIKI_Frame_Commands_Server: Anim %d out of range for %s.\n", animnum, tiki->name );
	}

	return qfalse;
}

qboolean TIKI_Frame_Commands_Client( int handle, int animnum, int framenum, tiki_cmd_t *tiki_cmd ) {
	dtiki_t        *tiki;
	dtikianimdef_t *animdef;
	dtikicmd_t     *cmd;
	qboolean        found;
	int             i, j;

	found = qfalse;
	tiki_cmd->num_cmds = 0;
	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			for ( i = 0; i < animdef->num_client_cmds; i++ ) {
				cmd = (dtikicmd_t *)( (byte *)animdef + animdef->ofs_client_cmds ) + i;
				if ( ( cmd->frame_num == framenum ) || ( ( cmd->frame_num == TIKI_FRAME_CMD_EVERY_FRAME ) && ( framenum >= 0 ) ) ) {
					if ( tiki_cmd->num_cmds < TIKI_CMD_MAX_CMDS ) {
						tiki_cmd->cmds[tiki_cmd->num_cmds].num_args = cmd->num_args;
						for ( j = 0; j < cmd->num_args; j++ ) {
							tiki_cmd->cmds[tiki_cmd->num_cmds].args[j] = (char *)cmd + cmd->ofs_args[j];
						}
						tiki_cmd->num_cmds++;
						found = qtrue;
					} else {
						TIKI_Error( "TIKI_Frame_Commands_Client: Too many cmds for anim %d frame %d for %s.\n", animnum, framenum, tiki->name );
						return qfalse;
					}
				}
			}

			return found;
		}

		TIKI_Error( "TIKI_Frame_Commands_Client: Anim %d out of range for %s.\n", animnum, tiki->name );
	}

	return qfalse;
}

int TIKI_Surface_NameToNum( int handle, const char *name ) {
	dtiki_t        *tiki;
	dtikisurface_t *surf;
	int             i;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		surf = (dtikisurface_t *)( (byte *)tiki + tiki->ofs_surfaces );
		for ( i = 0; i < tiki->num_surfaces; i++, surf++ ) {
			if ( !Q_stricmp( surf->name, name ) ) {
				return i;
			}
		}
	}

	return -1;
}

const char *TIKI_Surface_NumToName( int handle, int num ) {
	dtiki_t        *tiki;
	dtikisurface_t *surf;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( num < tiki->num_surfaces && num >= 0 ) {
			surf = (dtikisurface_t *)( (byte *)tiki + tiki->ofs_surfaces ) + num;
			return surf->name;
		}

		TIKI_Error( "TIKI_Surface_NumToName: Surface %d out of range for %s.\n", num, tiki->name );
	}

	return NULL;
}

float TIKI_Surface_DamageMultiplier( int handle, int num ) {
	dtiki_t        *tiki;
	dtikisurface_t *surf;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( num < tiki->num_surfaces && num >= 0 ) {
			surf = (dtikisurface_t *)( (byte *)tiki + tiki->ofs_surfaces ) + num;
			return surf->damage_multiplier;
		}

		TIKI_Error( "TIKI_Surface_DamageMultiplier: Surface %d out of range for %s.\n", num, tiki->name );
	}

	return 0;
}

int TIKI_Surface_Flags( int handle, int num ) {
	dtiki_t        *tiki;
	dtikisurface_t *surf;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( num < tiki->num_surfaces && num >= 0 ) {
			surf = (dtikisurface_t *)( (byte *)tiki + tiki->ofs_surfaces );
			return surf->flags;
		}

		TIKI_Error( "TIKI_Surface_DamageMultiplier: Surface %d out of range for %s.\n", num, tiki->name );
	}

	return 0;
}

int TIKI_Surface_NumSkins( int handle, int num ) {
	dtiki_t        *tiki;
	dtikisurface_t *surf;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( num < tiki->num_surfaces && num >= 0 ) {
			surf = (dtikisurface_t *)( (byte *)tiki + tiki->ofs_surfaces );
			return surf->numskins;
		}

		TIKI_Error( "TIKI_Surface_NumSkins: Surface %d out of range for %s.\n", num, tiki->name );
	}

	return 0;
}

int TIKI_Tag_NameToNum( int handle, const char *name ) {
	dtiki_t        *tiki;
	skelHeader_t   *skel;
	skelBoneName_t *bone;
	dtikianimdef_t *animdef;
	tikiHeader_t   *header;
	tikiTag_t      *tag;
	int             i;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( tiki->skelIndex >= 0 ) {
			skel = TIKI_GetSkel( tiki->skelIndex );
			if ( !skel ) {
				Com_Printf( "TIKI_Tag_NameToNum : NULL skelmodel.\n" );
			} else {
				bone = (skelBoneName_t *)( (byte *)skel + skel->ofsBones );
				for ( i = 0; i < skel->numbones; i++, bone++ ) {
					if ( !Q_stricmp( bone->name, name ) ) {
						return i;
					}
				}

				return -1;
			}
		} else {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[0] );
			header = (tikiHeader_t *)TIKI_GetAnim( animdef->handle );
			if ( header ) {
				for ( i = 0; i < tiki->num_tags; i++ ) {
					tag = (tikiTag_t *)( (byte *)header + header->ofsTags[i] );
					if ( !Q_stricmp( tag->name, name ) ) {
						return i;
					}
				}

				return -1;
			}
		}
	}

	return -1;
}

const char *TIKI_Tag_NumToName( int handle, int num ) {
	dtiki_t        *tiki;
	skelHeader_t   *skel;
	dtikianimdef_t *animdef;
	tikiHeader_t   *header;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( num < tiki->num_tags && num >= 0 ) {
			if ( tiki->skelIndex >= 0 ) {
				skel = TIKI_GetSkel( tiki->skelIndex );
				if ( !skel ) {
					Com_Printf( "TIKI_Tag_NumToName: NULL skelmodel.\n" );
					return NULL;
				}

				return ( (skelBoneName_t *)( (byte *)skel + skel->ofsBones ) )[num].name;
			}

			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[0] );
			header = (tikiHeader_t *)TIKI_GetAnim( animdef->handle );
			return (char *)header + header->ofsTags[num];
		}

		TIKI_Error( "TIKI_Tag_NumToName: Tag %d out of range for %s.\n", num, tiki->name );
		return NULL;
	}

	return NULL;
}

skelFrame_t *TIKI_ValidateSkelFrame( dtiki_t *tiki, int animnum, int framenum ) {
	dtikianimdef_t   *animdef;
	skelAnimHeader_t *anim;

	if ( animnum < tiki->num_anims && animnum >= 0 ) {
		animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
		anim = (skelAnimHeader_t *)TIKI_GetAnim( animdef->handle );
		if ( !anim ) {
			Com_Printf( "TIKI_ValidateSkelFrame: couldn't get anim %d in '%s'\n", animnum, tiki->name );
			return NULL;
		}

		if ( framenum < anim->numFrames && framenum >= 0 ) {
			return (skelFrame_t *)( (byte *)anim + anim->ofsFrames + ( anim->numbones * sizeof( skelBone_t ) + sizeof( skelFrame_t ) - sizeof( skelBone_t ) ) * framenum );
		}

		Com_Printf( "TIKI_ValidateSkelFrame: no such frame %d in anim %d for '%s'\n", framenum, animnum, tiki->name );
		return NULL;
	}

	Com_Printf( "TIKI_ValidateSkelFrame: no such anim %d for '%s'\n", animnum, tiki->name );
	return NULL;
}

void QuatMult( const float *q1, const float *q2, float *out ) {
	out[0] = q1[0] * q2[3] + q2[0] * q1[3] + q1[1] * q2[2] - q1[2] * q2[1];
	out[1] = q2[1] * q1[3] + q1[1] * q2[3] + q1[2] * q2[0] - q1[0] * q2[2];
	out[2] = q1[2] * q2[3] + q2[2] * q1[3] + q2[1] * q1[0] - q1[1] * q2[0];
	out[3] = q1[3] * q2[3] - q1[0] * q2[0] - q2[1] * q1[1] - q1[2] * q2[2];
}

void ScaleQuatToMat( float *q, float m[3][3], float scale ) {
	float xx, xy, xz, yy, yz, zz;
	float wx, wy, wz;
	float x2, y2, z2, s;

	s = scale * 2;

	x2 = q[0] * s;
	y2 = q[1] * s;
	z2 = q[2] * s;

	xx = q[0] * x2;
	xy = q[0] * y2;
	xz = q[0] * z2;
	yy = q[1] * y2;
	yz = q[1] * z2;
	zz = q[2] * z2;

	wx = q[3] * x2;
	wy = q[3] * y2;
	wz = q[3] * z2;

	m[0][0] = scale - ( zz + yy );
	m[0][1] = xy - wz;
	m[0][2] = wy + xz;
	m[1][0] = xy + wz;
	m[1][1] = scale - ( zz + xx );
	m[1][2] = yz - wx;
	m[2][0] = xz - wy;
	m[2][1] = wx + yz;
	m[2][2] = scale - ( yy + xx );
}

int TIKI_GetBoneDependencies( skelHeader_t *skel, int boneNum, int *boneList ) {
	skelBoneName_t *bones;
	int             num;

	bones = (skelBoneName_t *)( (byte *)skel + skel->ofsBones );

	for ( num = 0; boneNum != TIKI_SKEL_PARENTBONE; num++ ) {
		boneList[num] = boneNum;
		boneNum = bones[boneNum].parent;
	}

	return num;
}

#ifdef ALICE_VITA
#include "vita_bone.h"
#endif

void R_GetBone( int bonenum, void *frame, skelBoneName_t *bp, float *dest ) {
	skelBone_t *b;

	b = &( (skelFrame_t *)frame )->bones[bonenum];
#ifdef ALICE_VITA
	if ( Vita_DecodeBone( b, dest ) )
		return;
#endif

	dest[4] = b->shortOffset[0] * TIKI_BONE_OFFSET_MULTIPLIER_RECIPROCAL;
	dest[5] = b->shortOffset[1] * TIKI_BONE_OFFSET_MULTIPLIER_RECIPROCAL;
	dest[6] = b->shortOffset[2] * TIKI_BONE_OFFSET_MULTIPLIER_RECIPROCAL;

	dest[0] = b->shortQuat[0] * TIKI_BONE_QUAT_MULTIPLIER_RECIPROCAL;
	dest[1] = b->shortQuat[1] * TIKI_BONE_QUAT_MULTIPLIER_RECIPROCAL;
	dest[2] = b->shortQuat[2] * TIKI_BONE_QUAT_MULTIPLIER_RECIPROCAL;
	dest[3] = b->shortQuat[3] * TIKI_BONE_QUAT_MULTIPLIER_RECIPROCAL;
}

orientation_t TIKI_Tag_OrientationSkel( dtiki_t *tiki, int anim, int frame, int tagnum, float scale, bonemod_t *bone_controllers, int crossblend_anim, int crossblend_frame, float crossblend_lerp, qboolean uselegs, qboolean usetorso, int torso_anim, int torso_frame, int torso_crossblend_anim, int torso_crossblend_frame, float torso_crossblend_lerp ) {
	orientation_t    orient;
	skelHeader_t    *skel;
	skelBoneName_t  *bones;
	skelFrame_t     *skelframe;
	skelFrame_t     *crossframe;
	bonemod_t       *controller;
	skelBoneCache_t  bone;
	skelBoneCache_t  crossbone;
	skelBoneCache_t  bonecache[TIKI_SKEL_MAXBONES];
	skelBoneCache_t *bonePtr;
	int              bonelist[TIKI_SKEL_MAXBONES];
	float            quat[2][4];
	vec3_t           tmp;
	float            backlerp;
	float            totalscale;
	int              numbones;
	int              cur;
	int              b;
	int              i, k;

	skel = TIKI_GetSkel( tiki->skelIndex );
	if ( !skel ) {
		Com_Printf( "TIKI_Tag_Orientation : NULL skelmodel.\n" );
		VectorSet( orient.origin, 0, 0, 0 );
		VectorSet( orient.axis[0], 1, 0, 0 );
		VectorSet( orient.axis[1], 0, 1, 0 );
		VectorSet( orient.axis[2], 0, 0, 1 );
		return orient;
	}

	numbones = TIKI_GetBoneDependencies( skel, tagnum, bonelist );
	bones = (skelBoneName_t *)( (byte *)skel + skel->ofsBones );
	if ( uselegs ) {
		skelframe = TIKI_ValidateSkelFrame( tiki, anim, frame );
		if ( !skelframe ) {
			uselegs = qfalse;
		} else if ( crossblend_lerp >= 0 && ( ( crossframe = TIKI_ValidateSkelFrame( tiki, crossblend_anim, crossblend_frame ) ) != NULL ) && crossframe != skelframe ) {
			backlerp = 1.0f - crossblend_lerp;
			for ( i = numbones - 1; i >= 0; i-- ) {
				b = bonelist[i];
				if ( !usetorso || bones[b].flags == TIKI_BONEFLAG_LEG ) {
					R_GetBone( b, skelframe, &bones[b], bone.quat );
					R_GetBone( b, crossframe, &bones[b], crossbone.quat );
					SlerpQuaternion( crossbone.quat, bone.quat, crossblend_lerp, bonecache[b].quat );
					bonecache[b].offset[0] = crossbone.offset[0] * backlerp + bone.offset[0] * crossblend_lerp;
					bonecache[b].offset[1] = crossbone.offset[1] * backlerp + bone.offset[1] * crossblend_lerp;
					bonecache[b].offset[2] = crossbone.offset[2] * backlerp + bone.offset[2] * crossblend_lerp;
				}
			}
		} else {
			for ( i = numbones - 1; i >= 0; i-- ) {
				b = bonelist[i];
				if ( !usetorso || bones[b].flags == TIKI_BONEFLAG_LEG ) {
					R_GetBone( b, skelframe, &bones[b], bone.quat );
					VectorCopy( bone.offset, bonecache[b].offset );
					Vector4Copy( bone.quat, bonecache[b].quat );
				}
			}
		}
	}
	if ( usetorso ) {
		skelframe = TIKI_ValidateSkelFrame( tiki, torso_anim, torso_frame );
		if ( skelframe ) {
			if ( torso_crossblend_lerp >= 0 && ( ( crossframe = TIKI_ValidateSkelFrame( tiki, torso_crossblend_anim, torso_crossblend_frame ) ) != NULL ) && crossframe != skelframe ) {
				backlerp = 1.0f - torso_crossblend_lerp;
				for ( i = numbones - 1; i >= 0; i-- ) {
					b = bonelist[i];
					if ( !uselegs || bones[b].flags != TIKI_BONEFLAG_LEG ) {
						R_GetBone( b, skelframe, &bones[b], bone.quat );
						R_GetBone( b, crossframe, &bones[b], crossbone.quat );
						SlerpQuaternion( crossbone.quat, bone.quat, torso_crossblend_lerp, bonecache[b].quat );
						bonecache[b].offset[0] = crossbone.offset[0] * backlerp + bone.offset[0] * torso_crossblend_lerp;
						bonecache[b].offset[1] = crossbone.offset[1] * backlerp + bone.offset[1] * torso_crossblend_lerp;
						bonecache[b].offset[2] = crossbone.offset[2] * backlerp + bone.offset[2] * torso_crossblend_lerp;
					}
				}
			} else {
				for ( i = numbones - 1; i >= 0; i-- ) {
					b = bonelist[i];
					if ( !uselegs || bones[b].flags != TIKI_BONEFLAG_LEG ) {
						R_GetBone( b, skelframe, &bones[b], bone.quat );
						VectorCopy( bone.offset, bonecache[b].offset );
						Vector4Copy( bone.quat, bonecache[b].quat );
					}
				}
			}
		}
	}
	b = bonelist[numbones - 1];
	bonePtr = &bonecache[b];
	Vector4Copy( bonePtr->quat, quat[0] );
	cur = 0;
	if ( bone_controllers ) {
		totalscale = 1.0f;
		for ( k = 0, controller = bone_controllers; k < NUM_BONE_CONTROLLERS; k++, controller++ ) {
			if ( controller->tag == b ) {
				QuatMult( quat[cur], controller->quat, quat[1 - cur] );
				totalscale *= controller->scale;
				cur = 1 - cur;
			}
		}

		ScaleQuatToMat( quat[cur], orient.axis, totalscale );
		VectorAdd( bonePtr->offset, tiki->load_origin, orient.origin );
		for ( i = numbones - 2; i >= 0; i-- ) {
			b = bonelist[i];
			bonePtr = &bonecache[b];
			QuatMult( bonePtr->quat, quat[cur], quat[1 - cur] );
			cur = 1 - cur;
			MatrixTransformVector( bonePtr->offset, orient.axis, tmp );
			VectorAdd( tmp, orient.origin, orient.origin );
			for ( k = 0, controller = bone_controllers; k < NUM_BONE_CONTROLLERS; k++, controller++ ) {
				if ( controller->tag == b ) {
					QuatMult( quat[cur], controller->quat, quat[1 - cur] );
					totalscale *= controller->scale;
					cur = 1 - cur;
				}
			}

			ScaleQuatToMat( quat[cur], orient.axis, totalscale );
		}
	} else {
		QuatToMat( quat[0], orient.axis );
		VectorAdd( bonePtr->offset, tiki->load_origin, orient.origin );
		for ( i = numbones - 2; i >= 0; i-- ) {
			b = bonelist[i];
			bonePtr = &bonecache[b];
			QuatMult( bonePtr->quat, quat[cur], quat[1 - cur] );
			cur = 1 - cur;
			MatrixTransformVector( bonePtr->offset, orient.axis, tmp );
			VectorAdd( tmp, orient.origin, orient.origin );
			QuatToMat( quat[cur], orient.axis );
		}
	}

	VectorScale( orient.origin, scale * tiki->load_scale, orient.origin );
	return orient;
}

#pragma warning( push )
#pragma warning( disable : 4701 )
orientation_t TIKI_Tag_LerpOrientationSkel( refEntity_t *model, dtiki_t *tiki, int tagnum ) {
	orientation_t    orient;
	skelHeader_t    *skel;
	skelBoneName_t  *bones;
	skelFrame_t     *newFrame;
	skelFrame_t     *oldFrame;
	skelFrame_t     *crossblend_frame;
	skelFrame_t     *torso_newFrame;
	skelFrame_t     *torso_oldFrame;
	skelFrame_t     *torso_crossblend_frame;
	skelBoneCache_t  bone;
	skelBoneCache_t  oldbone;
	skelBoneCache_t  crossblend_bone;
	skelBoneCache_t  bonecache[TIKI_SKEL_MAXBONES];
	skelBoneCache_t *bonePtr;
	int              bonelist[TIKI_SKEL_MAXBONES];
	float            quat[2][4];
	vec3_t           tmp;
	float            frontlerp;
	float            backlerp;
	float            flerp;
	float            blerp;
	float            torso_frontlerp;
	float            torso_backlerp;
	float            torso_flerp;
	float            torso_blerp;
	float            totalscale;
	float            s;
	int              numframes;
	int              numbones;
	int              cur;
	int              b;
	int              i, j, k;

	skel = TIKI_GetSkel( tiki->skelIndex );
	if ( !skel ) {
		Com_Printf( "TIKI_Tag_Orientation : NULL skelmodel.\n" );
		VectorSet( orient.origin, 0, 0, 0 );
		VectorSet( orient.axis[0], 1, 0, 0 );
		VectorSet( orient.axis[1], 0, 1, 0 );
		VectorSet( orient.axis[2], 0, 0, 1 );
		return orient;
	}

	if ( skel->version != TIKI_SKEL_VERSION ) {
		TIKI_Error( "TIKI_Tag_LerpOrientationSkel version mismatch\n" );
		VectorSet( orient.origin, 0, 0, 0 );
		VectorSet( orient.axis[0], 1, 0, 0 );
		VectorSet( orient.axis[1], 0, 1, 0 );
		VectorSet( orient.axis[2], 0, 0, 1 );
		return orient;
	}

	numbones = TIKI_GetBoneDependencies( skel, tagnum, bonelist );
	bones = (skelBoneName_t *)( (byte *)skel + skel->ofsBones );
	if ( model->uselegs ) {
		newFrame = TIKI_ValidateSkelFrame( tiki, model->anim, model->frame );
		oldFrame = TIKI_ValidateSkelFrame( tiki, model->oldanim, model->oldframe );
		if ( !newFrame ) {
			VectorSet( orient.origin, 0, 0, 0 );
			VectorSet( orient.axis[0], 1, 0, 0 );
			VectorSet( orient.axis[1], 0, 1, 0 );
			VectorSet( orient.axis[2], 0, 0, 1 );
			return orient;
		}

		if ( oldFrame != newFrame && oldFrame ) {
			backlerp = model->backlerp;
			frontlerp = 1.0f - backlerp;
		} else {
			backlerp = 0;
			frontlerp = 1.0f;
		}

		if ( model->crossblend_lerp >= 0 ) {
			crossblend_frame = TIKI_ValidateSkelFrame( tiki, model->crossblend_anim, model->crossblend_frame );
			flerp = model->crossblend_lerp;
			blerp = 1.0f - flerp;
			if ( backlerp != 0 ) {
				numframes = 3;
			} else {
				numframes = 2;
				oldFrame = crossblend_frame;
				backlerp = blerp;
				frontlerp = flerp;
			}

			if ( !crossblend_frame ) {
				numframes--;
			}
		} else if ( backlerp != 0 ) {
			numframes = 2;
		} else {
			numframes = 1;
		}

		if ( numframes == 3 ) {
			for ( i = numbones - 1; i >= 0; i-- ) {
				b = bonelist[i];
				if ( !model->usetorso || bones[b].flags == TIKI_BONEFLAG_LEG ) {
					R_GetBone( b, oldFrame, &bones[b], oldbone.quat );
					R_GetBone( b, newFrame, &bones[b], bone.quat );
					R_GetBone( b, crossblend_frame, &bones[b], crossblend_bone.quat );
					SlerpQuaternion( oldbone.quat, bone.quat, frontlerp, quat[0] );
					SlerpQuaternion( crossblend_bone.quat, quat[0], flerp, bonecache[b].quat );
					bonecache[b].offset[0] = ( oldbone.offset[0] * backlerp + bone.offset[0] * frontlerp ) * flerp + crossblend_bone.offset[0] * blerp;
					bonecache[b].offset[1] = ( oldbone.offset[1] * backlerp + bone.offset[1] * frontlerp ) * flerp + crossblend_bone.offset[1] * blerp;
					bonecache[b].offset[2] = ( oldbone.offset[2] * backlerp + bone.offset[2] * frontlerp ) * flerp + crossblend_bone.offset[2] * blerp;
				}
			}
		} else if ( numframes == 2 ) {
			for ( i = numbones - 1; i >= 0; i-- ) {
				b = bonelist[i];
				if ( !model->usetorso || bones[b].flags == TIKI_BONEFLAG_LEG ) {
					R_GetBone( b, oldFrame, &bones[b], oldbone.quat );
					R_GetBone( b, newFrame, &bones[b], bone.quat );
					SlerpQuaternion( oldbone.quat, bone.quat, frontlerp, bonecache[b].quat );
					bonecache[b].offset[0] = oldbone.offset[0] * backlerp + bone.offset[0] * frontlerp;
					bonecache[b].offset[1] = oldbone.offset[1] * backlerp + bone.offset[1] * frontlerp;
					bonecache[b].offset[2] = oldbone.offset[2] * backlerp + bone.offset[2] * frontlerp;
				}
			}
		} else if ( numframes == 1 ) {
			for ( i = numbones - 1; i >= 0; i-- ) {
				b = bonelist[i];
				if ( !model->usetorso || bones[b].flags == TIKI_BONEFLAG_LEG ) {
					R_GetBone( b, newFrame, &bones[b], bone.quat );
					VectorCopy( bone.offset, bonecache[b].offset );
					Vector4Copy( bone.quat, bonecache[b].quat );
				}
			}
		}
	}
	if ( model->usetorso ) {
		torso_newFrame = TIKI_ValidateSkelFrame( tiki, model->torso_anim, model->torso_frame );
		torso_oldFrame = TIKI_ValidateSkelFrame( tiki, model->torso_oldanim, model->torso_oldframe );
		torso_crossblend_frame = TIKI_ValidateSkelFrame( tiki, model->torso_crossblend_anim, model->torso_crossblend_frame );
		if ( torso_oldFrame != torso_newFrame && torso_oldFrame ) {
			torso_backlerp = model->torso_backlerp;
			torso_frontlerp = 1.0f - torso_backlerp;
		} else {
			torso_backlerp = 0;
			torso_frontlerp = 1.0f;
		}

		if ( model->torso_crossblend_lerp >= 0 ) {
			torso_flerp = model->torso_crossblend_lerp;
			torso_blerp = 1.0f - torso_flerp;
			if ( torso_backlerp != 0 ) {
				numframes = 3;
			} else {
				numframes = 2;
				torso_oldFrame = torso_crossblend_frame;
				torso_backlerp = torso_blerp;
				torso_frontlerp = torso_flerp;
			}

			if ( !torso_crossblend_frame ) {
				numframes--;
			}
		} else if ( torso_backlerp != 0 ) {
			numframes = 2;
		} else {
			numframes = 1;
		}

		if ( numframes == 3 ) {
			for ( i = numbones - 1; i >= 0; i-- ) {
				b = bonelist[i];
				if ( !model->uselegs || bones[b].flags != TIKI_BONEFLAG_LEG ) {
					R_GetBone( b, torso_oldFrame, &bones[b], oldbone.quat );
					R_GetBone( b, torso_newFrame, &bones[b], bone.quat );
					R_GetBone( b, torso_crossblend_frame, &bones[b], crossblend_bone.quat );
					SlerpQuaternion( oldbone.quat, bone.quat, torso_frontlerp, quat[0] );
					SlerpQuaternion( crossblend_bone.quat, quat[0], torso_flerp, bonecache[b].quat );
					bonecache[b].offset[0] = ( bone.offset[0] * torso_frontlerp + oldbone.offset[0] * torso_backlerp ) * torso_flerp + crossblend_bone.offset[0] * torso_blerp;
					bonecache[b].offset[1] = ( bone.offset[1] * torso_frontlerp + oldbone.offset[1] * torso_backlerp ) * torso_flerp + crossblend_bone.offset[1] * torso_blerp;
					bonecache[b].offset[2] = ( bone.offset[2] * torso_frontlerp + oldbone.offset[2] * torso_backlerp ) * torso_flerp + crossblend_bone.offset[2] * torso_blerp;
				}
			}
		} else if ( numframes == 2 ) {
			for ( i = numbones - 1; i >= 0; i-- ) {
				b = bonelist[i];
				if ( !model->uselegs || bones[b].flags != TIKI_BONEFLAG_LEG ) {
					R_GetBone( b, torso_oldFrame, &bones[b], oldbone.quat );
					R_GetBone( b, torso_newFrame, &bones[b], bone.quat );
					SlerpQuaternion( oldbone.quat, bone.quat, torso_frontlerp, bonecache[b].quat );
					bonecache[b].offset[0] = bone.offset[0] * torso_frontlerp + oldbone.offset[0] * torso_backlerp;
					bonecache[b].offset[1] = bone.offset[1] * torso_frontlerp + oldbone.offset[1] * torso_backlerp;
					bonecache[b].offset[2] = bone.offset[2] * torso_frontlerp + oldbone.offset[2] * torso_backlerp;
				}
			}
		} else if ( numframes == 1 ) {
			for ( i = numbones - 1; i >= 0; i-- ) {
				b = bonelist[i];
				if ( !model->uselegs || bones[b].flags != TIKI_BONEFLAG_LEG ) {
					R_GetBone( b, torso_newFrame, &bones[b], bone.quat );
					VectorCopy( bone.offset, bonecache[b].offset );
					Vector4Copy( bone.quat, bonecache[b].quat );
				}
			}
		}
	}
	b = bonelist[numbones - 1];
	bonePtr = &bonecache[b];
	Vector4Copy( bonePtr->quat, quat[0] );
	cur = 0;
	totalscale = 1.0f;
	for ( k = 0; k < NUM_BONE_CONTROLLERS; k++ ) {
		if ( model->bonemod[k].tag == b ) {
			QuatMult( quat[cur], model->bonemod[k].quat, quat[1 - cur] );
			totalscale *= model->bonemod[k].scale;
			cur = 1 - cur;
		}
	}

	ScaleQuatToMat( quat[cur], orient.axis, totalscale );
	VectorAdd( bonePtr->offset, tiki->load_origin, orient.origin );
	for ( j = numbones - 2; j >= 0; j-- ) {
		b = bonelist[j];
		bonePtr = &bonecache[b];
		QuatMult( bonePtr->quat, quat[cur], quat[1 - cur] );
		cur = 1 - cur;
		MatrixTransformVector( bonePtr->offset, orient.axis, tmp );
		VectorAdd( orient.origin, tmp, orient.origin );
		for ( k = 0; k < NUM_BONE_CONTROLLERS; k++ ) {
			if ( model->bonemod[k].tag == b ) {
				QuatMult( quat[cur], model->bonemod[k].quat, quat[1 - cur] );
				totalscale *= model->bonemod[k].scale;
				cur = 1 - cur;
			}
		}

		ScaleQuatToMat( quat[cur], orient.axis, totalscale );
	}

	s = tiki->load_scale * model->scale;
	VectorScale( orient.origin, s, orient.origin );
	return orient;
}
#pragma warning( pop )

orientation_t TIKI_Tag_LerpOrientationVertex( refEntity_t *model, dtiki_t *tiki, tikiHeader_t *header, int tagnum ) {
	orientation_t   orient;
	tikiTagData_t  *tag;
	tikiTagData_t  *oldtag;
	dtikianimdef_t *animdef;
	tikiHeader_t   *oldheader;
	float           frontscale;
	float           backscale;
	int             i;
	refEntity_t    *ent = model;

	if ( model->frame < header->numFrames && model->frame >= 0 ) {
		tag = (tikiTagData_t *)( (byte *)header + header->ofsTags[tagnum] + sizeof( tikiTag_t ) ) + model->frame;
		oldtag = NULL;
		if ( model->oldanim < tiki->num_anims && model->oldanim >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[model->oldanim] );
			oldheader = (tikiHeader_t *)TIKI_GetAnim( animdef->handle );
			if ( model->oldframe < oldheader->numFrames && model->oldframe >= 0 ) {
				oldtag = (tikiTagData_t *)( (byte *)oldheader + oldheader->ofsTags[tagnum] + sizeof( tikiTag_t ) ) + model->oldframe;
				frontscale = ( 1.0f - ent->backlerp ) * ent->scale * tiki->load_scale;
				backscale = ent->scale * tiki->load_scale * ent->backlerp;
				for ( i = 0; i < 3; i++ ) {
					orient.origin[i] = oldtag->origin[i] * backscale + tag->origin[i] * frontscale;
					orient.origin[i] += tiki->load_origin[i] * model->scale * tiki->load_scale;
					orient.axis[0][i] = oldtag->axis[0][i] * backscale + tag->axis[0][i] * frontscale;
					orient.axis[1][i] = oldtag->axis[1][i] * backscale + tag->axis[1][i] * frontscale;
					orient.axis[2][i] = oldtag->axis[2][i] * backscale + tag->axis[2][i] * frontscale;
				}

				VectorNormalize( orient.axis[0] );
				VectorNormalize( orient.axis[1] );
				VectorNormalize( orient.axis[2] );
				return orient;
			}

			TIKI_Error( "TIKI_Tag_LerpOrientation: oldframe %d out of range for anim %d in %s.\n", model->oldframe, model->oldanim, tiki->name );
		} else {
			TIKI_Error( "TIKI_Tag_LerpOrientation: oldanim %d out of range for %s.\n", model->oldanim, tiki->name );
		}

		VectorSet( orient.origin, 0, 0, 0 );
		VectorSet( orient.axis[0], 1, 0, 0 );
		VectorSet( orient.axis[1], 0, 1, 0 );
		VectorSet( orient.axis[2], 0, 0, 1 );
		return orient;
	}

	TIKI_Error( "TIKI_Tag_LerpOrientation: frame %d out of range for anim %d in %s.\n", model->frame, model->anim, tiki->name );
	VectorSet( orient.origin, 0, 0, 0 );
	VectorSet( orient.axis[0], 1, 0, 0 );
	VectorSet( orient.axis[1], 0, 1, 0 );
	VectorSet( orient.axis[2], 0, 0, 1 );
	return orient;
}

qboolean TIKI_RayTriangleIntersect( const vec3_t orig, const vec3_t dir, unsigned short *verts, int *tri, float epsilon, float *t ) {
	vec3_t edge1, edge2;
	vec3_t tvec, pvec, qvec;
	float  det, limit;
	float  u, v;
	float  dist;
	float  inv_det;

	edge1[0] = verts[tri[1] * 4 + 0] - verts[tri[0] * 4 + 0];
	edge1[1] = verts[tri[1] * 4 + 1] - verts[tri[0] * 4 + 1];
	edge1[2] = verts[tri[1] * 4 + 2] - verts[tri[0] * 4 + 2];
	edge2[0] = verts[tri[2] * 4 + 0] - verts[tri[0] * 4 + 0];
	edge2[1] = verts[tri[2] * 4 + 1] - verts[tri[0] * 4 + 1];
	edge2[2] = verts[tri[2] * 4 + 2] - verts[tri[0] * 4 + 2];

	CrossProduct( dir, edge2, pvec );
	det = DotProduct( edge1, pvec );
	if ( det < 0.0001 ) {
		return qfalse;
	}

	limit = det + epsilon;
	tvec[0] = orig[0] - verts[tri[0] * 4 + 0];
	tvec[1] = orig[1] - verts[tri[0] * 4 + 1];
	tvec[2] = orig[2] - verts[tri[0] * 4 + 2];
	u = DotProduct( tvec, pvec );
	if ( u < -epsilon || u > limit ) {
		return qfalse;
	}

	CrossProduct( tvec, edge1, qvec );
	v = DotProduct( dir, qvec );
	limit += epsilon;
	if ( v < -epsilon || u + v > limit ) {
		return qfalse;
	}

	dist = DotProduct( edge2, qvec );
	inv_det = 1.0f / det;
	*t = dist * inv_det;
	return qtrue;
}

tikimdl_intersection_t *TIKI_RayIntersect( int handle, int anim, int frame, float scale, vec3_t origin, vec3_t axis[3], vec3_t start, vec3_t end, byte *surfaces, float radius ) {
	dtiki_t           *tiki;
	dtikianimdef_t    *animdef;
	tikiHeader_t      *header;
	tikiFrame_t       *tikiframe;
	tikiSurface_t     *surf;
	tikiXyzNormal_t   *verts;
	int               *tri;
	tikiIntersectTri_t tris[TIKI_MAX_INTERSECT_TRIS];
	int                vertflags[TIKI_MAX_INTERSECT_VERTS];
	vec3_t             mat[3];
	vec3_t             localstart;
	vec3_t             localend;
	vec3_t             raystart;
	vec3_t             rayend;
	vec3_t             dir;
	vec3_t             scaledstart;
	vec3_t             normal;
	vec3_t             modelorigin;
	vec3_t             modelscale;
	float              t;
	float              bestt;
	int                latlong;
	int                numtris;
	int                best;
	int                diff;
	int                count;
	int                i, j, k;

	tiki = TIKI_GetTiki( handle );
	if ( !tiki ) {
		return NULL;
	}

	if ( anim >= tiki->num_anims || anim < 0 ) {
		TIKI_Error( "TIKI_RayIntersect: Anim %d out of range for %s.\n", anim, tiki->name );
		return NULL;
	}

	animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[anim] );
	header = (tikiHeader_t *)TIKI_GetAnim( animdef->handle );
	if ( header->ident == TIKI_SKEL_ANIM_IDENT ) {
		return NULL;
	}

	if ( frame >= header->numFrames || frame < 0 ) {
		TIKI_Error( "TIKI_RayIntersect: Frame %d out of range for %s.\n", frame, tiki->name );
		return NULL;
	}

	tikiframe = (tikiFrame_t *)( (byte *)header + header->ofsFrames ) + frame;
	VectorSubtract( start, origin, localstart );
	VectorSubtract( end, origin, localend );
	TransposeMatrix( axis, mat );
	MatrixTransformVector( localstart, mat, raystart );
	MatrixTransformVector( localend, mat, rayend );
	VectorSubtract( rayend, raystart, dir );
	VectorNormalize( dir );
	latlong = NormalToLatLong( dir ) & 0xff;
	for ( i = 0; i < 3; i++ ) {
		modelorigin[i] = ( tiki->load_origin[i] + tikiframe->offset[i] ) * scale * tiki->load_scale;
		modelscale[i] = tikiframe->scale[i] * scale * tiki->load_scale;
	}

	VectorSubtract( raystart, modelorigin, localstart );
	VectorSubtract( rayend, modelorigin, localend );
	for ( i = 0; i < 3; i++ ) {
		scaledstart[i] = localstart[i] / modelscale[i];
	}

	radius /= VectorLength( modelscale );
	numtris = 0;
	surf = (tikiSurface_t *)( (byte *)header + header->ofsSurfaces );
	for ( i = 0; i < tiki->num_surfaces; i++ ) {
		if ( surfaces[i] & MDL_SURFACE_NODRAW ) {
			continue;
		}

		verts = (tikiXyzNormal_t *)( (byte *)surf + surf->ofsXyzNormals ) + surf->numVerts * frame;
		memset( vertflags, 0, sizeof( vertflags ) );
		for ( j = 0; j < surf->numVerts; j++ ) {
			diff = latlong - ( verts[j].normal & 0xff );
			if ( diff > -63 && diff < 64 ) {
				if ( diff > 128 ) {
					if ( diff > 192 ) {
						vertflags[j] = 1;
					}
				} else if ( diff < -127 ) {
					if ( diff < -191 ) {
						vertflags[j] = 1;
					}
				} else if ( diff > -64 && diff < 64 ) {
					vertflags[j] = 1;
				}
			}
		}

		tri = (int *)( (byte *)surf + surf->ofsTriangles );
		for ( j = 0; j < surf->numTriangles; j++, tri += 3 ) {
			count = 0;
			for ( k = 0; k < 3; k++ ) {
				count += vertflags[tri[k]];
			}

			if ( count > 1 && numtris < TIKI_MAX_INTERSECT_TRIS ) {
				tris[numtris].surface = i;
				tris[numtris].verts = verts;
				tris[numtris].tri = tri;
				numtris++;
			}
		}

		surf = (tikiSurface_t *)( (byte *)surf + surf->ofsEnd );
	}

	if ( !numtris ) {
		return NULL;
	}
	i = 0;

	tiki_intersect.valid = qfalse;
	best = -1;
	bestt = 0;
	for ( ; i < numtris; i++ ) {
		if ( TIKI_RayTriangleIntersect( scaledstart, dir, tris[i].verts->xyz, tris[i].tri, radius, &t ) && t >= 0 && ( best == -1 || bestt > t ) ) {
			bestt = t;
			best = i;
		}
	}

	if ( best != -1 ) {
		vec3_t center;

		tiki_intersect.surface = tris[best].surface;
		tiki_intersect.valid = qtrue;
		tiki_intersect.damage_multiplier = ( (dtikisurface_t *)( (byte *)tiki + tiki->ofs_surfaces ) )[tiki_intersect.surface].damage_multiplier;
		VectorScale( dir, -1.0, normal );
		VectorClear( center );
		verts = tris[best].verts;
		tri = tris[best].tri;
		for ( k = 0; k < 3; k++, tri++ ) {
			for ( j = 0; j < 3; j++ ) {
				center[j] += verts[*tri].xyz[j] * modelscale[j] + modelorigin[j];
			}
		}

		VectorScale( center, 1.0 / 3.0, center );
		MatrixTransformVector( center, axis, tiki_intersect.position );
		VectorAdd( origin, tiki_intersect.position, tiki_intersect.position );
		MatrixTransformVector( normal, axis, tiki_intersect.normal );
		return &tiki_intersect;
	}

	return NULL;
}

void TIKI_ModelList( void ) {
	tancache_t  *anim;
	tikicache_t *tiki;
	int          i;
	int          num;
	int          animsize;
	int          tikisize;

	animsize = 0;
	Com_Printf( "==============\n" );
	Com_Printf( "= Animations =\n" );
	Com_Printf( "==============\n" );
	num = cache_numanims;
	for ( i = 0, anim = tancache; i < TIKI_MAX_CACHED_ANIMS; i++, anim++ ) {
		if ( anim->data ) {
			Com_Printf( "A %6d : %s\n", anim->size, anim->name );
			animsize += anim->size;
			if ( !num-- ) {
				break;
			}
		}
	}
	Com_Printf( "Total Anim: %i\n\n", animsize );

	tikisize = 0;
	Com_Printf( "=========\n" );
	Com_Printf( "= Tikis =\n" );
	Com_Printf( "=========\n" );
	num = cache_numtikis;
	for ( i = 0, tiki = tikicache; i < TIKI_MAX_CACHED_TIKIS; i++, tiki++ ) {
		if ( tiki->tiki ) {
			Com_Printf( "T %6d : %s\n", tiki->size, tiki->name );
			tikisize += tiki->size;
			if ( !num-- ) {
				break;
			}
		}
	}
	Com_Printf( "Total Tikis: %i\n\n", tikisize );

	Com_Printf( "Total Resident: %i\n", tikisize + animsize );
	Com_Printf( "Num Anims: %i\n", cache_numanims );
	Com_Printf( "Num Tikis: %i\n", cache_numtikis );
}

void TIKI_FreeLevelData( void ) {
	tikicache_t *cache;
	dtiki_t     *tiki;
	int          i;
	int          num;

	num = cache_numtikis;
	for ( i = 0, cache = tikicache; i < TIKI_MAX_CACHED_TIKIS; i++, cache++ ) {
		tiki = cache->tiki;
		if ( tiki ) {
			if ( tiki->alias_list ) {
				Alias_ListClearActors( (AliasList_t *)tiki->alias_list );
				Alias_ListSort( (AliasList_t *)tiki->alias_list );
			}

			if ( !num-- ) {
				break;
			}
		}
	}
}

int TIKI_Anim_NumFrames_V2( int handle, int animnum ) {
	dtiki_t             *tiki;
	dtikianimdef_t      *animdef;
	skelAnimHeader_v2_t *anim;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			anim = (skelAnimHeader_v2_t *)TIKI_GetAnim( animdef->handle );
			if ( anim->ident == TIKI_SKEL_ANIM_IDENT ) {
				return anim->numFrames;
			}

			return ( (tikiHeader_t *)anim )->numFrames;
		}

		TIKI_Error( "TIKI_Anim_NumFrames: Anim %d out of range for %s.\n", animnum, tiki->name );
	}

	return 0;
}

float TIKI_Frame_Time_V2( int handle, int animnum, int framenum ) {
	dtiki_t             *tiki;
	dtikianimdef_t      *animdef;
	skelAnimHeader_v2_t *anim;
	tikiHeader_t        *header;
	tikiFrame_t         *frame;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			anim = (skelAnimHeader_v2_t *)TIKI_GetAnim( animdef->handle );
			if ( anim->ident == TIKI_SKEL_ANIM_IDENT ) {
				return anim->frametime;
			}

			header = (tikiHeader_t *)anim;
			if ( framenum < header->numFrames && framenum >= 0 ) {
				frame = (tikiFrame_t *)( (byte *)header + header->ofsFrames ) + framenum;
				return frame->frametime;
			}

			TIKI_Error( "TIKI_Frame_Time: Frame %d out of range %s.\n", framenum, tiki->name );
			return 0;
		}

		TIKI_Error( "TIKI_Frame_Time: Anim %d out of range for %s.\n", animnum, tiki->name );
	}

	return 0;
}

void TIKI_Frame_Bounds_V2( int handle, int animnum, int framenum, float scale, vec3_t mins, vec3_t maxs ) {
	dtiki_t             *tiki;
	dtikianimdef_t      *animdef;
	skelAnimHeader_v2_t *anim;
	skelFrame_v2_t      *frame;
	int                  i;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			anim = (skelAnimHeader_v2_t *)TIKI_GetAnim( animdef->handle );
			if ( framenum < anim->numFrames && framenum >= 0 ) {
				frame = (skelFrame_v2_t *)( (byte *)anim + anim->ofsFrames + ( anim->numbones * sizeof( skelBone_v2_t ) + sizeof( skelFrame_v2_t ) - sizeof( skelBone_v2_t ) ) * framenum );
				for ( i = 0; i < 3; i++ ) {
					mins[i] = frame->bounds[0][i] * tiki->load_scale * scale;
					maxs[i] = frame->bounds[1][i] * tiki->load_scale * scale;
				}
			} else {
				TIKI_Error( "TIKI_Frame_Bounds: Frame %d out of range for %s.\n", framenum, tiki->name );
			}
		} else {
			TIKI_Error( "TIKI_Frame_Bounds: Anim %d out of range for %s.\n", animnum, tiki->name );
		}
	}
}

float TIKI_Frame_Radius_V2( int handle, int animnum, int framenum ) {
	dtiki_t             *tiki;
	dtikianimdef_t      *animdef;
	skelAnimHeader_v2_t *anim;
	skelFrame_v2_t      *frame;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			anim = (skelAnimHeader_v2_t *)TIKI_GetAnim( animdef->handle );
			if ( framenum < anim->numFrames && framenum >= 0 ) {
				frame = (skelFrame_v2_t *)( (byte *)anim + anim->ofsFrames + ( anim->numbones * sizeof( skelBone_v2_t ) + sizeof( skelFrame_v2_t ) - sizeof( skelBone_v2_t ) ) * framenum );
				return frame->radius * tiki->load_scale;
			}

			TIKI_Error( "TIKI_Frame_Radius: Frame %d out of range for %s.\n", framenum, tiki->name );
			return 0;
		}

		TIKI_Error( "TIKI_Frame_Radius: Anim %d out of range for %s.\n", animnum, tiki->name );
	}

	return 0;
}

float TIKI_Anim_Time_V2( int handle, int animnum ) {
	dtiki_t             *tiki;
	dtikianimdef_t      *animdef;
	skelAnimHeader_v2_t *anim;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			anim = (skelAnimHeader_v2_t *)TIKI_GetAnim( animdef->handle );
			if ( anim->ident == TIKI_SKEL_ANIM_IDENT ) {
				return anim->totaltime;
			}

			return ( (tikiHeader_t *)anim )->totaltime;
		}

		TIKI_Error( "TIKI_Anim_Time_V2: Anim %d out of range for %s.\n", animnum, tiki->name );
	}

	return 0;
}

void TIKI_Anim_Delta_V2( int handle, int animnum, vec3_t delta ) {
	dtiki_t             *tiki;
	dtikianimdef_t      *animdef;
	skelAnimHeader_v2_t *anim;

	VectorClear( delta );
	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			anim = (skelAnimHeader_v2_t *)TIKI_GetAnim( animdef->handle );
			if ( anim->ident == TIKI_SKEL_ANIM_IDENT ) {
				VectorScale( anim->totaldelta, tiki->load_scale, delta );
			} else {
				VectorScale( ( (tikiHeader_t *)anim )->totaldelta, tiki->load_scale, delta );
			}
			return;
		}

		TIKI_Error( "TIKI_Anim_Delta_V2: Anim %d out of range for %s.\n", animnum, tiki->name );
	}
}

qboolean TIKI_LoadSkel_V2( const char *path, skelcache_t *cache ) {
	skelHeader_t  *pheader;
	skelSurface_t *surf;
	fileHandle_t   file;
	int            size;
	int            version;
	int            i;
	int            ofs;

	size = FS_FOpenFileRead( path, &file, qfalse, qtrue );
	if ( !file ) {
		TIKI_Error( "TIKI_LoadSkel: Could not load %s\n", path );
		return qfalse;
	}

	pheader = (skelHeader_t *)Z_TagMalloc( size, TAG_TIKI );
	FS_Read( pheader, size, file );
	FS_FCloseFile( file );

	memset( cache, 0, sizeof( skelcache_t ) );
#ifdef ALICE_VITA
	TIKI_ClearTagPoses();
#endif
	strncpy( cache->name, path, sizeof( cache->name ) - 1 );

	if ( LittleLong( pheader->ident ) != TIKI_SKEL_IDENT ) {
		TIKI_Error( "TIKI_LoadSkel, Tried to load %s as a skeletal base frame\n", path );
		Z_Free( pheader );
		return qfalse;
	}

	version = LittleLong( pheader->version );
	if ( version != 2 ) {
		TIKI_Error( "TIKI_LoadSkel: %s has wrong version (%i should be %i)\n", path, version, 2 );
		Z_Free( pheader );
		return qfalse;
	}

	if ( bigendian ) {
		TIKI_SwapSkel( pheader );
	}

	ofs = pheader->ofsSurfaces;
	for ( i = 0; i < pheader->numsurfaces; i++ ) {
		surf = (skelSurface_t *)( (byte *)pheader + ofs );
		if ( ofs < 0 || ofs > size - (int)sizeof( skelSurface_t ) ||
			!TIKI_CheckSurface( (byte *)surf, size - ofs, surf->numVerts, surf->numTriangles, surf->ofsTriangles, surf->ofsCollapse, surf->ofsEnd ) ) {
			TIKI_Error( "TIKI_LoadSkel: %s has a bad surface\n", path );
			Z_Free( pheader );
			return qfalse;
		}
		ofs += surf->ofsEnd;
	}

	if ( pheader->numbones > TIKI_SKEL_MAXBONES ) {
		Z_Free( pheader );
		TIKI_Error( "TIKI_LoadSkel: %s has more than %i bones (%i)\n", path, TIKI_SKEL_MAXBONES, pheader->numbones );
		return qfalse;
	}

	cache->skel = pheader;
	cache->size = size;
	cache_numskel++;
	return qtrue;
}

void TIKI_SwapAnimSkel_V2( skelAnimHeader_v2_t *pheader ) {
	int             i, j;
	skelFrame_v2_t *frame;
	skelBone_v2_t  *bone;

	pheader->ident = LittleLong( pheader->ident );
	pheader->version = LittleLong( pheader->version );
	pheader->numFrames = LittleLong( pheader->numFrames );
	pheader->numbones = LittleLong( pheader->numbones );
	pheader->totaltime = LittleFloat( &pheader->totaltime );
	pheader->frametime = LittleFloat( &pheader->frametime );
	pheader->totaldelta[0] = LittleFloat( &pheader->totaldelta[0] );
	pheader->totaldelta[1] = LittleFloat( &pheader->totaldelta[1] );
	pheader->totaldelta[2] = LittleFloat( &pheader->totaldelta[2] );
	pheader->flags = LittleLong( pheader->flags );
	pheader->ofsFrames = LittleLong( pheader->ofsFrames );
	pheader->ofsEnd = LittleLong( pheader->ofsEnd );

	frame = (skelFrame_v2_t *)( (byte *)pheader + pheader->ofsFrames );
	for ( i = 0; i < pheader->numFrames; i++ ) {
		frame->radius = LittleFloat( &frame->radius );
		for ( j = 0; j < 3; j++ ) {
			frame->bounds[0][j] = LittleFloat( &frame->bounds[0][j] );
			frame->bounds[1][j] = LittleFloat( &frame->bounds[1][j] );
			frame->delta[j] = LittleFloat( &frame->delta[j] );
		}

		bone = frame->bones;
		for ( j = 0; j < pheader->numbones; j++, bone++ ) {
			bone->quat[0] = LittleFloat( &bone->quat[0] );
			bone->quat[1] = LittleFloat( &bone->quat[1] );
			bone->quat[2] = LittleFloat( &bone->quat[2] );
			bone->quat[3] = LittleFloat( &bone->quat[3] );
			bone->offset[0] = LittleFloat( &bone->offset[0] );
			bone->offset[1] = LittleFloat( &bone->offset[1] );
			bone->offset[2] = LittleFloat( &bone->offset[2] );
		}

		frame = (skelFrame_v2_t *)bone;
	}
}

qboolean TIKI_LoadAnimSkel_V2( skelAnimHeader_v2_t *pheader, const char *path, tancache_t *cache, int size ) {
	int version;

	version = LittleLong( pheader->version );
	if ( version != 2 ) {
		TIKI_Error( "TIKI_LoadAnimSkel: %s has wrong version (%i should be %i)\n", path, version, 2 );
		Z_Free( pheader );
		return qfalse;
	}

	if ( bigendian ) {
		TIKI_SwapAnimSkel_V2( pheader );
	}

	if ( pheader->numbones > TIKI_SKEL_MAXBONES ) {
		TIKI_Error( "TIKI_LoadAnimSkel: %s has more than %i bones (%i)", path, TIKI_SKEL_MAXBONES, pheader->numbones );
	}

	if ( pheader->numFrames <= 0 ) {
		Z_Free( pheader );
		TIKI_Error( "TIKI_LoadAnimSkel: anim %s has no frames\n", path );
		return qfalse;
	}

	cache->data = pheader;
	cache->size = size;
	cache_numanims++;
	return qtrue;
}

skelFrame_v2_t *TIKI_ValidateSkelFrame_V2( dtiki_t *tiki, int animnum, int framenum ) {
	dtikianimdef_t      *animdef;
	skelAnimHeader_v2_t *anim;

	if ( animnum < tiki->num_anims && animnum >= 0 ) {
		animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
		anim = (skelAnimHeader_v2_t *)TIKI_GetAnim( animdef->handle );
		if ( !anim ) {
			Com_Printf( "TIKI_ValidateSkelFrame_V2: couldn't get anim %d in '%s'\n", animnum, tiki->name );
			return NULL;
		}

		if ( framenum < anim->numFrames && framenum >= 0 ) {
			return (skelFrame_v2_t *)( (byte *)anim + anim->ofsFrames + ( anim->numbones * sizeof( skelBone_v2_t ) + sizeof( skelFrame_v2_t ) - sizeof( skelBone_v2_t ) ) * framenum );
		}

		Com_Printf( "TIKI_ValidateSkelFrame_V2: no such frame %d in anim %d for '%s'\n", framenum, animnum, tiki->name );
		return NULL;
	}

	Com_Printf( "TIKI_ValidateSkelFrame_V2: no such anim %d for '%s'\n", animnum, tiki->name );
	return NULL;
}

orientation_t TIKI_Tag_OrientationSkel_V2( dtiki_t *tiki, int anim, int frame, int tagnum, float scale, bonemod_t *bone_controllers, int crossblend_anim, int crossblend_frame, float crossblend_lerp, qboolean uselegs, qboolean usetorso, int torso_anim, int torso_frame, int torso_crossblend_anim, int torso_crossblend_frame, float torso_crossblend_lerp ) {
	orientation_t   orient;
	skelHeader_t   *skel;
	skelBoneName_t *bones;
	skelFrame_v2_t *skelframe;
	skelFrame_v2_t *crossframe;
	bonemod_t      *controller;
	skelBone_v2_t  *bone;
	skelBone_v2_t  *crossbone;
	skelBone_v2_t   bonecache[TIKI_SKEL_MAXBONES];
	skelBone_v2_t  *bonePtr;
	int             bonelist[TIKI_SKEL_MAXBONES];
	float           quat[2][4];
	vec3_t          tmp;
	float           totalscale;
	int             numbones;
	int             cur;
	int             b;
	int             i, k;

	skel = TIKI_GetSkel( tiki->skelIndex );
	if ( !skel ) {
		Com_Printf( "TIKI_Tag_Orientation : NULL skelmodel.\n" );
		VectorSet( orient.origin, 0, 0, 0 );
		VectorSet( orient.axis[0], 1, 0, 0 );
		VectorSet( orient.axis[1], 0, 1, 0 );
		VectorSet( orient.axis[2], 0, 0, 1 );
		return orient;
	}

	numbones = TIKI_GetBoneDependencies( skel, tagnum, bonelist );
	bones = (skelBoneName_t *)( (byte *)skel + skel->ofsBones );
	if ( uselegs ) {
		skelframe = TIKI_ValidateSkelFrame_V2( tiki, anim, frame );
		if ( !skelframe ) {
			uselegs = qfalse;
		} else if ( crossblend_lerp >= 0 && ( ( crossframe = TIKI_ValidateSkelFrame_V2( tiki, crossblend_anim, crossblend_frame ) ) != NULL ) && crossframe != skelframe ) {
			float backlerp = 1.0f - crossblend_lerp;
			for ( i = numbones - 1; i >= 0; i-- ) {
				b = bonelist[i];
				if ( !usetorso || bones[b].flags == TIKI_BONEFLAG_LEG ) {
					bone = &skelframe->bones[b];
					crossbone = &crossframe->bones[b];
					SlerpQuaternion( crossbone->quat, bone->quat, crossblend_lerp, bonecache[b].quat );
					bonecache[b].offset[0] = crossbone->offset[0] * backlerp + bone->offset[0] * crossblend_lerp;
					bonecache[b].offset[1] = crossbone->offset[1] * backlerp + bone->offset[1] * crossblend_lerp;
					bonecache[b].offset[2] = crossbone->offset[2] * backlerp + bone->offset[2] * crossblend_lerp;
				}
			}
		} else {
			for ( i = numbones - 1; i >= 0; i-- ) {
				b = bonelist[i];
				if ( !usetorso || bones[b].flags == TIKI_BONEFLAG_LEG ) {
					bone = &skelframe->bones[b];
					VectorCopy( bone->offset, bonecache[b].offset );
					Vector4Copy( bone->quat, bonecache[b].quat );
				}
			}
		}
	}
	if ( usetorso ) {
		skelframe = TIKI_ValidateSkelFrame_V2( tiki, torso_anim, torso_frame );
		if ( skelframe ) {
			if ( torso_crossblend_lerp >= 0 && ( ( crossframe = TIKI_ValidateSkelFrame_V2( tiki, torso_crossblend_anim, torso_crossblend_frame ) ) != NULL ) && crossframe != skelframe ) {
				float backlerp = 1.0f - torso_crossblend_lerp;
				for ( i = numbones - 1; i >= 0; i-- ) {
					b = bonelist[i];
					if ( !uselegs || bones[b].flags != TIKI_BONEFLAG_LEG ) {
						bone = &skelframe->bones[b];
						crossbone = &crossframe->bones[b];
						SlerpQuaternion( crossbone->quat, bone->quat, torso_crossblend_lerp, bonecache[b].quat );
						bonecache[b].offset[0] = crossbone->offset[0] * backlerp + bone->offset[0] * torso_crossblend_lerp;
						bonecache[b].offset[1] = crossbone->offset[1] * backlerp + bone->offset[1] * torso_crossblend_lerp;
						bonecache[b].offset[2] = crossbone->offset[2] * backlerp + bone->offset[2] * torso_crossblend_lerp;
					}
				}
			} else {
				for ( i = numbones - 1; i >= 0; i-- ) {
					b = bonelist[i];
					if ( !uselegs || bones[b].flags != TIKI_BONEFLAG_LEG ) {
						bone = &skelframe->bones[b];
						VectorCopy( bone->offset, bonecache[b].offset );
						Vector4Copy( bone->quat, bonecache[b].quat );
					}
				}
			}
		}
	}
	b = bonelist[numbones - 1];
	bonePtr = &bonecache[b];
	Vector4Copy( bonePtr->quat, quat[0] );
	cur = 0;
	if ( bone_controllers ) {
		totalscale = 1.0f;
		for ( k = 0, controller = bone_controllers; k < NUM_BONE_CONTROLLERS; k++, controller++ ) {
			if ( controller->tag == b ) {
				QuatMult( quat[cur], controller->quat, quat[1 - cur] );
				totalscale *= controller->scale;
				cur = 1 - cur;
			}
		}

		ScaleQuatToMat( quat[cur], orient.axis, totalscale );
		VectorAdd( bonePtr->offset, tiki->load_origin, orient.origin );
		for ( i = numbones - 2; i >= 0; i-- ) {
			b = bonelist[i];
			bonePtr = &bonecache[b];
			QuatMult( bonePtr->quat, quat[cur], quat[1 - cur] );
			cur = 1 - cur;
			MatrixTransformVector( bonePtr->offset, orient.axis, tmp );
			VectorAdd( tmp, orient.origin, orient.origin );
			for ( k = 0, controller = bone_controllers; k < NUM_BONE_CONTROLLERS; k++, controller++ ) {
				if ( controller->tag == b ) {
					QuatMult( quat[cur], controller->quat, quat[1 - cur] );
					totalscale *= controller->scale;
					cur = 1 - cur;
				}
			}

			ScaleQuatToMat( quat[cur], orient.axis, totalscale );
		}
	} else {
		QuatToMat( quat[0], orient.axis );
		VectorAdd( bonePtr->offset, tiki->load_origin, orient.origin );
		for ( i = numbones - 2; i >= 0; i-- ) {
			b = bonelist[i];
			bonePtr = &bonecache[b];
			QuatMult( bonePtr->quat, quat[cur], quat[1 - cur] );
			cur = 1 - cur;
			MatrixTransformVector( bonePtr->offset, orient.axis, tmp );
			VectorAdd( tmp, orient.origin, orient.origin );
			QuatToMat( quat[cur], orient.axis );
		}
	}

	VectorScale( orient.origin, scale * tiki->load_scale, orient.origin );
	return orient;
}

orientation_t TIKI_Tag_Orientation_V2( int handle, int anim, int frame, int tagnum, float scale, bonemod_t *bone_controllers ) {
	orientation_t        orient;
	dtiki_t             *tiki;
	dtikianimdef_t      *animdef;
	skelAnimHeader_v2_t *skelanim;
	tikiHeader_t        *header;
	tikiTagData_t       *tag;
	skelHeader_t        *skel;
	skelFrame_v2_t      *skelframe;
	skelBone_v2_t       *bone;
	float                quat[2][4];
	vec3_t               tmp;
	int                  bonelist[TIKI_SKEL_MAXBONES];
	int                  numbones;
	int                  cur;
	int                  b;
	int                  i;
	float                totalscale;

	memset( &orient, 0, sizeof( orient ) );
	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( tagnum < tiki->num_tags && tagnum >= 0 ) {
			if ( anim < tiki->num_anims && anim >= 0 ) {
				animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[anim] );
				skelanim = (skelAnimHeader_v2_t *)TIKI_GetAnim( animdef->handle );
				if ( skelanim->ident == TIKI_SKEL_ANIM_IDENT ) {
					skel = TIKI_GetSkel( tiki->skelIndex );
					if ( !skel ) {
						Com_Printf( "TIKI_Tag_Orientation : NULL skelmodel.\n" );
						return orient;
					} else if ( frame < skelanim->numFrames && frame >= 0 ) {
						skelframe = (skelFrame_v2_t *)( (byte *)skelanim + skelanim->ofsFrames + ( skelanim->numbones * sizeof( skelBone_v2_t ) + sizeof( skelFrame_v2_t ) - sizeof( skelBone_v2_t ) ) * frame );
						numbones = TIKI_GetBoneDependencies( skel, tagnum, bonelist );
						b = bonelist[numbones - 1];
						bone = &skelframe->bones[b];
						cur = 0;
						Vector4Copy( bone->quat, quat[0] );
						totalscale = 1.0f;
						if ( bone_controllers ) {
							bonemod_t *controller = bone_controllers;
							for ( int k = 0; k < NUM_BONE_CONTROLLERS; k++, controller++ ) {
								if ( controller->tag == b ) {
									QuatMult( quat[cur], controller->quat, quat[1 - cur] );
									cur = 1 - cur;
									totalscale *= controller->scale;
								}
							}
						}

						ScaleQuatToMat( quat[cur], orient.axis, totalscale );
						VectorAdd( tiki->load_origin, bone->offset, orient.origin );
						for ( i = numbones - 2; i >= 0; i-- ) {
							int b2 = bonelist[i];
							bone = &skelframe->bones[b2];
							QuatMult( bone->quat, quat[cur], quat[1 - cur] );
							cur = 1 - cur;
							MatrixTransformVector( bone->offset, orient.axis, tmp );
							VectorAdd( orient.origin, tmp, orient.origin );
							if ( bone_controllers ) {
								bonemod_t *controller = bone_controllers;
								for ( int k = 0; k < NUM_BONE_CONTROLLERS; k++, controller++ ) {
									if ( controller->tag == b2 ) {
										QuatMult( quat[cur], controller->quat, quat[1 - cur] );
										totalscale *= controller->scale;
										cur = 1 - cur;
									}
								}
							}

							ScaleQuatToMat( quat[cur], orient.axis, totalscale );
						}

						float s = tiki->load_scale * totalscale;
						orient.origin[1] *= s;
						orient.origin[0] *= s;
						orient.origin[2] *= s;
						return orient;
					} else {
						TIKI_Error( "TIKI_Tag_Orientation: frame %d out of range for anim %d in %s.\n", frame, anim, tiki->name );
						return orient;
					}
				} else if ( frame < ( (tikiHeader_t *)skelanim )->numFrames && frame >= 0 ) {
					header = (tikiHeader_t *)skelanim;
					tag = (tikiTagData_t *)( (byte *)header + header->ofsTags[tagnum] + sizeof( tikiTag_t ) ) + frame;
					VectorAdd( tag->origin, tiki->load_origin, orient.origin );
					float s = tiki->load_scale * scale;
					orient.origin[1] *= s;
					orient.origin[0] *= s;
					orient.origin[2] *= s;
					VectorCopy( tag->axis[0], orient.axis[0] );
					VectorCopy( tag->axis[1], orient.axis[1] );
					VectorCopy( tag->axis[2], orient.axis[2] );
					return orient;
				} else {
					TIKI_Error( "TIKI_Tag_Orientation: frame %d out of range for anim %d in %s.\n", frame, anim, tiki->name );
				}
			} else {
				TIKI_Error( "TIKI_Tag_Orientation: anim %d out of range for %s.\n", anim, tiki->name );
				return orient;
			}
		} else {
			TIKI_Error( "TIKI_Tag_Orientation: Tag %d out of range for %s.\n", tagnum, tiki->name );
			return orient;
		}
	}

	return orient;
}

static inline int TIKI_NumFrames_V2( float backlerp ) {
	int numframes = ( backlerp != 0 ) ? 2 : 1;

	return numframes;
}

orientation_t TIKI_Tag_LerpOrientationSkel_V2( refEntity_t *model, dtiki_t *tiki, int tagnum ) {
	orientation_t   orient;
	skelHeader_t   *skel;
	skelBoneName_t *bones;
	skelFrame_v2_t *newFrame;
	skelFrame_v2_t *oldFrame;
	skelFrame_v2_t *crossblend_frame;
	skelFrame_v2_t *torso_newFrame;
	skelFrame_v2_t *torso_oldFrame;
	skelFrame_v2_t *torso_crossblend_frame;
	skelBone_v2_t  *bone;
	skelBone_v2_t  *oldbone;
	skelBone_v2_t  *crossblend_bone;
	skelBone_v2_t   bonecache[TIKI_SKEL_MAXBONES];
	skelBone_v2_t  *bonePtr;
	int             bonelist[TIKI_SKEL_MAXBONES];
	float           quat[2][4];
	vec3_t          tmp;
	float           frontlerp;
	float           backlerp;
	float           flerp;
	float           blerp;
	float           torso_frontlerp;
	float           torso_backlerp;
	float           torso_flerp;
	float           torso_blerp;
	float           totalscale;
	float           s;
	int             numframes;
	int             numbones;
	int             cur;
	int             b;
	int             i, j, k;

	bone = NULL;
	skel = TIKI_GetSkel( tiki->skelIndex );
	if ( !skel ) {
		Com_Printf( "TIKI_Tag_Orientation : NULL skelmodel.\n" );
		VectorSet( orient.origin, 0, 0, 0 );
		VectorSet( orient.axis[0], 1, 0, 0 );
		VectorSet( orient.axis[1], 0, 1, 0 );
		VectorSet( orient.axis[2], 0, 0, 1 );
		return orient;
	}

	numbones = TIKI_GetBoneDependencies( skel, tagnum, bonelist );
	bones = (skelBoneName_t *)( (byte *)skel + skel->ofsBones );
	if ( model->uselegs ) {
		newFrame = TIKI_ValidateSkelFrame_V2( tiki, model->anim, model->frame );
		oldFrame = TIKI_ValidateSkelFrame_V2( tiki, model->oldanim, model->oldframe );
		if ( !newFrame ) {
			VectorSet( orient.origin, 0, 0, 0 );
			VectorSet( orient.axis[0], 1, 0, 0 );
			VectorSet( orient.axis[1], 0, 1, 0 );
			VectorSet( orient.axis[2], 0, 0, 1 );
			return orient;
		}

		if ( oldFrame != newFrame && oldFrame ) {
			backlerp = model->backlerp;
			frontlerp = 1.0f - backlerp;
		} else {
			backlerp = 0;
			frontlerp = 1.0f;
		}

		if ( model->crossblend_lerp >= 0 ) {
			crossblend_frame = TIKI_ValidateSkelFrame_V2( tiki, model->crossblend_anim, model->crossblend_frame );
			flerp = model->crossblend_lerp;
			blerp = 1.0f - flerp;
			if ( backlerp != 0 ) {
				numframes = 3;
			} else {
				numframes = 2;
				oldFrame = crossblend_frame;
				backlerp = blerp;
				frontlerp = flerp;
			}

			if ( !crossblend_frame ) {
				numframes--;
			}
		} else {
			flerp = 0;
			crossblend_frame = NULL;
			blerp = 0;
			numframes = TIKI_NumFrames_V2( backlerp );
		}

		if ( numframes == 3 ) {
			for ( i = numbones - 1; i >= 0; i-- ) {
				b = bonelist[i];
				if ( !model->usetorso || bones[b].flags == TIKI_BONEFLAG_LEG ) {
					bone = &newFrame->bones[b];
					oldbone = &oldFrame->bones[b];
					SlerpQuaternion( oldbone->quat, bone->quat, frontlerp, quat[0] );
					crossblend_bone = &crossblend_frame->bones[b];
					SlerpQuaternion( crossblend_bone->quat, quat[0], flerp, bonecache[b].quat );
					bonecache[b].offset[0] = ( bone->offset[0] * frontlerp + oldbone->offset[0] * backlerp ) * flerp + crossblend_bone->offset[0] * blerp;
					bonecache[b].offset[1] = ( bone->offset[1] * frontlerp + oldbone->offset[1] * backlerp ) * flerp + crossblend_bone->offset[1] * blerp;
					bonecache[b].offset[2] = ( bone->offset[2] * frontlerp + oldbone->offset[2] * backlerp ) * flerp + crossblend_bone->offset[2] * blerp;
				}
			}
		} else if ( numframes == 2 ) {
			for ( i = numbones - 1; i >= 0; i-- ) {
				b = bonelist[i];
				if ( !model->usetorso || bones[b].flags == TIKI_BONEFLAG_LEG ) {
					bone = &newFrame->bones[b];
					oldbone = &oldFrame->bones[b];
					SlerpQuaternion( oldbone->quat, bone->quat, frontlerp, bonecache[b].quat );
					bonecache[b].offset[0] = bone->offset[0] * frontlerp + oldbone->offset[0] * backlerp;
					bonecache[b].offset[1] = bone->offset[1] * frontlerp + oldbone->offset[1] * backlerp;
					bonecache[b].offset[2] = bone->offset[2] * frontlerp + oldbone->offset[2] * backlerp;
				}
			}
		} else if ( numframes == 1 ) {
			for ( i = numbones - 1; i >= 0; i-- ) {
				b = bonelist[i];
				if ( !model->usetorso || bones[b].flags == TIKI_BONEFLAG_LEG ) {
					bone = &newFrame->bones[b];
					VectorCopy( bone->offset, bonecache[b].offset );
					Vector4Copy( bone->quat, bonecache[b].quat );
				}
			}
		}
	}
	if ( model->usetorso ) {
		torso_newFrame = TIKI_ValidateSkelFrame_V2( tiki, model->torso_anim, model->torso_frame );
		torso_oldFrame = TIKI_ValidateSkelFrame_V2( tiki, model->torso_oldanim, model->torso_oldframe );
		torso_crossblend_frame = TIKI_ValidateSkelFrame_V2( tiki, model->torso_crossblend_anim, model->torso_crossblend_frame );
		if ( torso_oldFrame != torso_newFrame && torso_oldFrame ) {
			torso_backlerp = model->torso_backlerp;
			torso_frontlerp = 1.0f - torso_backlerp;
		} else {
			torso_backlerp = 0;
			torso_frontlerp = 1.0f;
		}

		if ( model->torso_crossblend_lerp >= 0 ) {
			torso_flerp = model->torso_crossblend_lerp;
			torso_blerp = 1.0f - torso_flerp;
			if ( torso_backlerp != 0 ) {
				numframes = 3;
			} else {
				numframes = 2;
				torso_oldFrame = torso_crossblend_frame;
				torso_backlerp = torso_blerp;
				torso_frontlerp = torso_flerp;
			}

			if ( !torso_crossblend_frame ) {
				numframes--;
			}
		} else {
			torso_flerp = 0;
			torso_crossblend_frame = NULL;
			torso_blerp = 0;
			numframes = TIKI_NumFrames_V2( torso_backlerp );
		}

		if ( numframes == 3 ) {
			for ( i = numbones - 1; i >= 0; i-- ) {
				b = bonelist[i];
				if ( !model->uselegs || bones[b].flags != TIKI_BONEFLAG_LEG ) {
					bone = &torso_newFrame->bones[b];
					oldbone = &torso_oldFrame->bones[b];
					SlerpQuaternion( oldbone->quat, bone->quat, torso_frontlerp, quat[0] );
					crossblend_bone = &torso_crossblend_frame->bones[b];
					SlerpQuaternion( crossblend_bone->quat, quat[0], torso_flerp, bonecache[b].quat );
					bonecache[b].offset[0] = ( bone->offset[0] * torso_frontlerp + oldbone->offset[0] * torso_backlerp ) * torso_flerp + crossblend_bone->offset[0] * torso_blerp;
					bonecache[b].offset[1] = ( bone->offset[1] * torso_frontlerp + oldbone->offset[1] * torso_backlerp ) * torso_flerp + crossblend_bone->offset[1] * torso_blerp;
					bonecache[b].offset[2] = ( bone->offset[2] * torso_frontlerp + oldbone->offset[2] * torso_backlerp ) * torso_flerp + crossblend_bone->offset[2] * torso_blerp;
				}
			}
		} else if ( numframes == 2 ) {
			for ( i = numbones - 1; i >= 0; i-- ) {
				b = bonelist[i];
				if ( !model->uselegs || bones[b].flags != TIKI_BONEFLAG_LEG ) {
					bone = &torso_newFrame->bones[b];
					oldbone = &torso_oldFrame->bones[b];
					SlerpQuaternion( oldbone->quat, bone->quat, torso_frontlerp, bonecache[b].quat );
					bonecache[b].offset[0] = bone->offset[0] * torso_frontlerp + oldbone->offset[0] * torso_backlerp;
					bonecache[b].offset[1] = bone->offset[1] * torso_frontlerp + oldbone->offset[1] * torso_backlerp;
					bonecache[b].offset[2] = bone->offset[2] * torso_frontlerp + oldbone->offset[2] * torso_backlerp;
				}
			}
		} else if ( numframes == 1 ) {
			for ( i = numbones - 1; i >= 0; i-- ) {
				b = bonelist[i];
				if ( !model->uselegs || bones[b].flags != TIKI_BONEFLAG_LEG ) {
					bone = &torso_newFrame->bones[b];
					VectorCopy( bone->offset, bonecache[b].offset );
					Vector4Copy( bone->quat, bonecache[b].quat );
				}
			}
		}
	}
	b = bonelist[numbones - 1];
	bonePtr = &bonecache[b];
	Vector4Copy( bonePtr->quat, quat[0] );
	cur = 0;
	totalscale = 1.0f;
	for ( k = 0; k < NUM_BONE_CONTROLLERS; k++ ) {
		if ( model->bonemod[k].tag == b ) {
			QuatMult( quat[cur], model->bonemod[k].quat, quat[1 - cur] );
			totalscale *= model->bonemod[k].scale;
			cur = 1 - cur;
		}
	}

	ScaleQuatToMat( quat[cur], orient.axis, totalscale );
	VectorAdd( bonePtr->offset, tiki->load_origin, orient.origin );
	for ( j = numbones - 2; j >= 0; j-- ) {
		b = bonelist[j];
		bonePtr = &bonecache[b];
		QuatMult( bonePtr->quat, quat[cur], quat[1 - cur] );
		cur = 1 - cur;
		MatrixTransformVector( bonePtr->offset, orient.axis, tmp );
		VectorAdd( orient.origin, tmp, orient.origin );
		for ( k = 0; k < NUM_BONE_CONTROLLERS; k++ ) {
			if ( model->bonemod[k].tag == b ) {
				QuatMult( quat[cur], model->bonemod[k].quat, quat[1 - cur] );
				totalscale *= model->bonemod[k].scale;
				cur = 1 - cur;
			}
		}

		ScaleQuatToMat( quat[cur], orient.axis, totalscale );
	}

	s = tiki->load_scale * model->scale;
	VectorScale( orient.origin, s, orient.origin );
	return orient;
}

void TIKI_ModelInfo_V2( int handle ) {
	dtiki_t             *tiki;
	skelHeader_t        *skel;
	skelAnimHeader_v2_t *skelanim;
	tikiHeader_t        *header;
	dtikianimdef_t      *animdef;
	dtikisurface_t      *surface;
	skelSurface_t       *skelsurf;
	tikiSurface_t       *surf;
	skelBoneName_t      *bone;
	int                  totaltris;
	int                  totalsize;
	int                  totalframes;
	tancache_t          *cache;
	int                  index;
	int                  i, j;

	tiki = TIKI_GetTiki( handle );
	if ( !tiki ) {
		Com_Printf( "ModelInfo: model not found.\n" );
		return;
	}

	Com_Printf( "MODEL: %s\n", tiki->name );
	totalframes = 0;
	if ( tiki->skelIndex >= 0 ) {
		skel = TIKI_GetSkel( tiki->skelIndex );
		if ( !skel ) {
			Com_Printf( "ModelInfo: NULL skelmodel.\n" );
			return;
		}

		totalsize = 0;
		Com_Printf( "Total Anims: %i\n", tiki->num_anims );
		for ( i = 0; i < tiki->num_anims; i++ ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[i] );
			index = animdef->handle;
			skelanim = (skelAnimHeader_v2_t *)TIKI_GetAnim( index );
			if ( !skelanim ) {
				Com_Printf( "ModelInfo: couldn't find anim %d\n", i );
				return;
			}

			cache = &tancache[index];
			Com_Printf( "   %s -> %s : Frames %d Time %.2f Size %i Delta %.2f %.2f %.2f\n", animdef->alias, skelanim->name, skelanim->numFrames, skelanim->totaltime, cache->size, skelanim->totaldelta[0], skelanim->totaldelta[1], skelanim->totaldelta[2] );
			totalsize += cache->size;
			totalframes += skelanim->numFrames;
		}

		Com_Printf( "Surfaces:  %i\n", tiki->num_surfaces );
		totaltris = 0;
		skelsurf = (skelSurface_t *)( (byte *)skel + skel->ofsSurfaces );
		for ( i = 0; i < tiki->num_surfaces; i++ ) {
			surface = (dtikisurface_t *)( (byte *)tiki + tiki->ofs_surfaces ) + i;
			Com_Printf( "  Surface %s Triangles %i skins", surface->name, skelsurf->numTriangles );
			for ( j = 0; j < surface->numskins; j++ ) {
				Com_Printf( " %s", surface->shader[j] );
			}

			Com_Printf( "\n" );
			totaltris += skelsurf->numTriangles;
			skelsurf = (skelSurface_t *)( (byte *)skelsurf + skelsurf->ofsEnd );
		}

		Com_Printf( "Bones:  %i\n", skel->numbones );
		bone = (skelBoneName_t *)( (byte *)skel + skel->ofsBones );
		for ( i = 0; i < skel->numbones; i++, bone++ ) {
			Com_Printf( "  %d : %s -> %d\n", i, bone->name, bone->parent );
		}
	} else {
		totalsize = 0;
		Com_Printf( "Total Anims: %i\n", tiki->num_anims );
		for ( i = 0; i < tiki->num_anims; i++ ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[i] );
			index = animdef->handle;
			header = (tikiHeader_t *)TIKI_GetAnim( index );
			if ( !header ) {
				Com_Printf( "ModelInfo: couldn't find anim %d\n", i );
				return;
			}

			cache = &tancache[index];
			Com_Printf( "   %s -> %s : Frames %d Time %.2f Size %i Delta %.2f %.2f %.2f\n", animdef->alias, header->name, header->numFrames, header->totaltime, cache->size, header->totaldelta[0], header->totaldelta[1], header->totaldelta[2] );
			totalsize += cache->size;
			totalframes += header->numFrames;
		}

		Com_Printf( "Surfaces:  %i\n", tiki->num_surfaces );
		totaltris = 0;
		index = ( (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[0] ) )->handle;
		header = (tikiHeader_t *)TIKI_GetAnim( index );
		surf = (tikiSurface_t *)( (byte *)header + header->ofsSurfaces );
		for ( i = 0; i < tiki->num_surfaces; i++ ) {
			surface = (dtikisurface_t *)( (byte *)tiki + tiki->ofs_surfaces ) + i;
			Com_Printf( "  Surface %s Vertices %i Triangles %i skins", surface->name, surf->numTriangles, surf->numTriangles );
			for ( j = 0; j < surface->numskins; j++ ) {
				Com_Printf( " %s", surface->shader[j] );
			}

			Com_Printf( "\n" );
			totaltris += surf->numTriangles;
			surf = (tikiSurface_t *)( (byte *)surf + surf->ofsEnd );
		}

		Com_Printf( "Tags:  %i\n", tiki->num_tags );
		for ( i = 0; i < tiki->num_tags; i++ ) {
			Com_Printf( "  %s\n", TIKI_Tag_NumToName( handle, i ) );
		}
	}

	Com_Printf( "\n" );
	Com_Printf( "Total Triangles:  %i\n", totaltris );
	Com_Printf( "\n" );
	Com_Printf( "Total Anims Size: %i\n", totalsize );
	Com_Printf( "\n" );
	Com_Printf( "Total Number of Frames: %i\n", totalframes );
}

dtiki_t *TIKI_FillTIKIStructureSkel_V2( dloaddef_t *ld, const char *name, int *defsize ) {
	skelHeader_t        *skel;
	dtiki_t             *tiki;
	dloadanim_t         *loadanim;
	skelAnimHeader_v2_t *anim;
	skelFrame_v2_t      *frame;
	vec3_t               tmp;
	int                  size;
	int                  i, j;

	skel = TIKI_GetSkel( ld->skelIndex );
	if ( !skel ) {
		return NULL;
	}

	if ( skel->ident != TIKI_SKEL_IDENT ) {
		TIKI_Error( "TIKI_FillTIKIStructureSkel: tried to load non-skeletal '%s' as skeletal.\n", skel->name );
		return NULL;
	}

	ld->numsurfaces = skel->numsurfaces;
	ld->numtags = skel->numbones;
	size = TIKI_CalcDefSize( ld );
	*defsize = size;
	tiki = TIKI_InitTiki( ld, name, size );
	tiki->skelIndex = ld->skelIndex;
	strncpy( tiki->skelName, ld->skelname, sizeof( tiki->skelName ) );
	TIKI_CopySurfacesSkel( tiki, skel, ld );
	TIKI_ProcessAnims( tiki, ld );

	for ( i = 0; i < tiki->num_anims; i++ ) {
		loadanim = ld->loadanims[i];
		anim = (skelAnimHeader_v2_t *)TIKI_GetAnim( loadanim->handle );
		if ( anim->ident != TIKI_SKEL_ANIM_IDENT ) {
			TIKI_Error( "TIKI_FillTIKIStructureSkel: tried to load non-skeletal animation '%s' for skeletal model '%s'.\n", anim->name, skel->name );
			Z_Free( tiki );
			return NULL;
		}

		if ( skel->numbones != anim->numbones ) {
			TIKI_Error( "TIKI_FillTIKIStructureSkel: tikianim %s has different number of bones than %s, skipping.\n", anim->name, skel->name );
			Z_Free( tiki );
			return NULL;
		}

		for ( j = 0; j < anim->numFrames; j++ ) {
			frame = (skelFrame_v2_t *)( (byte *)anim + anim->ofsFrames + ( anim->numbones * sizeof( skelBone_v2_t ) + sizeof( skelFrame_v2_t ) - sizeof( skelBone_v2_t ) ) * j );
			VectorAdd( frame->bounds[0], tiki->load_origin, tmp );
			AddPointToBounds( tmp, tiki->mins, tiki->maxs );
			VectorAdd( frame->bounds[1], tiki->load_origin, tmp );
			AddPointToBounds( tmp, tiki->mins, tiki->maxs );
		}
	}

	skelcache[ld->skelIndex].numuses++;
	return tiki;
}

void TIKI_Anim_AbsoluteDelta_V2( int handle, int animnum, vec3_t delta ) {
	dtiki_t             *tiki;
	dtikianimdef_t      *animdef;
	skelAnimHeader_v2_t *anim;
	skelFrame_v2_t      *frame;
	int                  i;

	VectorClear( delta );
	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			anim = (skelAnimHeader_v2_t *)TIKI_GetAnim( animdef->handle );
			for ( i = 0; i < anim->numFrames; i++ ) {
				frame = (skelFrame_v2_t *)( (byte *)anim + anim->ofsFrames + ( anim->numbones * sizeof( skelBone_v2_t ) + sizeof( skelFrame_v2_t ) - sizeof( skelBone_v2_t ) ) * i );
				delta[0] += Q_fabs( frame->delta[0] );
				delta[1] += Q_fabs( frame->delta[1] );
				delta[2] += Q_fabs( frame->delta[2] );
			}

#ifdef ALICE_VITA
			TIKI_SaveMotion( animdef->handle, delta );
#endif
			VectorScale( delta, tiki->load_scale, delta );
			return;
		}

		TIKI_Error( "TIKI_Anim_AbsoluteDelta_V2: Anim %d out of range for %s.\n", animnum, tiki->name );
	}
}

void TIKI_Frame_Delta_V2( int handle, int animnum, int framenum, vec3_t delta ) {
	dtiki_t             *tiki;
	dtikianimdef_t      *animdef;
	skelAnimHeader_v2_t *anim;
	skelFrame_v2_t      *frame;

	VectorClear( delta );
	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			anim = (skelAnimHeader_v2_t *)TIKI_GetAnim( animdef->handle );
			if ( framenum < anim->numFrames && framenum >= 0 ) {
				frame = (skelFrame_v2_t *)( (byte *)anim + anim->ofsFrames + ( anim->numbones * sizeof( skelBone_v2_t ) + sizeof( skelFrame_v2_t ) - sizeof( skelBone_v2_t ) ) * framenum );
				VectorScale( frame->delta, tiki->load_scale, delta );
			} else {
				TIKI_Error( "TIKI_Frame_Delta: Frame %d out of range for %s.\n", framenum, tiki->name );
			}
		} else {
			TIKI_Error( "TIKI_Frame_Delta: Anim %d out of range for %s.\n", animnum, tiki->name );
		}
	}
}

#ifdef ALICE_VITA
// These files are first read during the altar and the Duchess cutscene.
// Keep only their raw bytes. Registering even a data-only TIKI early can
// shift TIKI indices on the next map if the player leaves before the event.
extern "C" qboolean FS_VitaPacked( fileHandle_t file );
static struct {
	const char *path;
	byte *data;
	int length;
} lateFiles[] = {
	{ "models/altar_flash.cik", NULL, 0 },
	{ "models/w_me_super.cik", NULL, 0 },
	{ "models/weapons/metaessence/me_super_grow.tan", NULL, 0 },
	{ "models/weapons/metaessence/me_super_idle.tan", NULL, 0 },
	{ "models/weapons/metaessence/me_super_morph.tan", NULL, 0 }
};

extern "C" void TIKI_VitaLateData( qboolean load ) {
	int budget = 144 * 1024;
	for ( unsigned i = 0; i < sizeof( lateFiles ) / sizeof( lateFiles[0] ); ++i ) {
		free( lateFiles[i].data );
		lateFiles[i].data = NULL;
		if ( !load )
			continue;
		fileHandle_t f;
		int n = FS_FOpenFileRead( lateFiles[i].path, &f, qfalse, qtrue );
		if ( !f )
			continue;
		// Respect loose files, including edits made during development.
		if ( n > 0 && n <= budget && FS_VitaPacked( f ) ) {
			byte *data = (byte *)malloc( n );
			if ( data && FS_Read( data, n, f ) == n ) {
				lateFiles[i].data = data;
				lateFiles[i].length = n;
				budget -= n;
			} else {
				free( data );
			}
		}
		FS_FCloseFile( f );
	}
}

// Return a normal TAG_TIKI allocation so the regular decoder still owns
// validation, conversion, lifetime and the order in which handles appear.
static void *TIKI_TakeLateData( const char *path, int *length, qboolean cik ) {
	for ( unsigned i = 0; i < sizeof( lateFiles ) / sizeof( lateFiles[0] ); ++i ) {
		byte *data = lateFiles[i].data;
		if ( !data || strcmp( path, lateFiles[i].path ) || cacheactive )
			continue;
		int n = lateFiles[i].length;
		int skip = 0;
		if ( cik ) {
			int version;
			if ( n < (int)( sizeof( version ) + sizeof( dtiki_t ) ) )
				return NULL;
			memcpy( &version, data, sizeof( version ) );
			if ( LittleLong( version ) != 1 )
				return NULL;
			skip = sizeof( version );
		}
		*length = n - skip;
		void *buf = Z_TagMalloc( *length, TAG_TIKI );
		memcpy( buf, data + skip, *length );
		free( data );
		lateFiles[i].data = NULL;
		return buf;
	}
	return NULL;
}
#endif

qboolean TIKI_LoadAnim( const char *path, tancache_t *cache ) {
	skelAnimHeader_t *pheader;
	fileHandle_t      file;
	int               size;
	int               ident;
	int               version;

#ifdef ALICE_VITA
	pheader = (skelAnimHeader_t *)TIKI_TakeLateData( path, &size, qfalse );
	if ( !pheader )
#endif
	{
		size = FS_FOpenFileRead( path, &file, qfalse, qtrue );
		if ( !file ) {
			TIKI_Error( "TIKI_LoadAnim: Could not load %s\n", path );
			return qfalse;
		}

		pheader = (skelAnimHeader_t *)Z_TagMalloc( size, TAG_TIKI );
		FS_Read( pheader, size, file );
		FS_FCloseFile( file );
	}

	memset( cache, 0, sizeof( tancache_t ) );
	strncpy( cache->name, path, sizeof( cache->name ) - 1 );

	ident = LittleLong( pheader->ident );
	if ( ident == TIKI_SKEL_ANIM_IDENT ) {
		version = LittleLong( pheader->version );
		if ( version < 2 || version > TIKI_SKEL_VERSION ) {
			TIKI_Error( "TIKI_LoadAnim: %s has incompatible version %i (supported %d - %d)\n", path, version, 2, TIKI_SKEL_VERSION );
			return qfalse;
		}

		switch ( version ) {
		case 2:
			return TIKI_LoadAnimSkel_V2( (skelAnimHeader_v2_t *)pheader, path, cache, size );
		case TIKI_SKEL_VERSION:
			return TIKI_LoadAnimSkel( pheader, path, cache, size );
		default:
			TIKI_Error( "TIKI_LoadAnim: unsupported version %d\n", version );
			return qfalse;
		}
	} else if ( ident == TIKI_ANIM_IDENT ) {
		return TIKI_LoadAnimTan( (tikiHeader_t *)pheader, path, cache, size );
	}

	TIKI_Error( "TIKI_LoadAnim, anim %s has wrong header (%i should be %i or %i)\n", path, ident, TIKI_ANIM_IDENT, TIKI_SKEL_ANIM_IDENT );
	Z_Free( pheader );
	return qfalse;
}

int TIKI_RegisterAnim( const char *path ) {
	tancache_t *cache;
	int         index;

	cache = TIKI_FindAnim( path );
	if ( !cache ) {
		cache = TIKI_FindFreeAnim();
		if ( !cache ) {
			TIKI_Error( "TIKI_RegisterAnim: No free spots open in anim cache for %s\n", path );
			return -1;
		}

		index = cache - tancache;
		cache->numuses = 0;
		if ( index > cache_maxanims ) {
			cache_maxanims = index;
		}

#ifdef ALICE_VITA
		TIKI_ClearMotion( index );
#endif
		if ( !TIKI_LoadAnim( path, cache ) ) {
			return -1;
		}
	}

	return cache - tancache;
}

dtiki_t *TIKI_FillTIKIStructureSkel( dloaddef_t *ld, const char *name, int *defsize ) {
	skelHeader_t     *skel;
	dtiki_t          *tiki;
	dloadanim_t      *loadanim;
	skelAnimHeader_t *anim;
	skelFrame_t      *frame;
	vec3_t            tmp;
	int               size;
	int               i, j;

	skel = TIKI_GetSkel( ld->skelIndex );
	if ( !skel ) {
		return NULL;
	}

	if ( skel->ident != TIKI_SKEL_IDENT ) {
		TIKI_Error( "TIKI_FillTIKIStructureSkel: tried to load non-skeletal '%s' as skeletal.\n", skel->name );
		return NULL;
	}

	if ( skel->version == 2 ) {
		return TIKI_FillTIKIStructureSkel_V2( ld, name, defsize );
	}

	ld->numsurfaces = skel->numsurfaces;
	ld->numtags = skel->numbones;
	size = TIKI_CalcDefSize( ld );
	*defsize = size;
	tiki = TIKI_InitTiki( ld, name, size );
	tiki->skelIndex = ld->skelIndex;
	strncpy( tiki->skelName, ld->skelname, sizeof( tiki->skelName ) );
	TIKI_CopySurfacesSkel( tiki, skel, ld );
	TIKI_ProcessAnims( tiki, ld );

	for ( i = 0; i < tiki->num_anims; i++ ) {
		loadanim = ld->loadanims[i];
		anim = (skelAnimHeader_t *)TIKI_GetAnim( loadanim->handle );
		if ( anim->ident != TIKI_SKEL_ANIM_IDENT ) {
			TIKI_Error( "TIKI_FillTIKIStructureSkel: tried to load non-skeletal animation '%s' for skeletal model '%s'.\n", anim->name, skel->name );
			Z_Free( tiki );
			return NULL;
		}

		if ( skel->numbones != anim->numbones ) {
			TIKI_Error( "TIKI_FillTIKIStructureSkel: tikianim %s has different number of bones than %s, skipping.\n", anim->name, skel->name );
			Z_Free( tiki );
			return NULL;
		}

		for ( j = 0; j < anim->numFrames; j++ ) {
			frame = (skelFrame_t *)( (byte *)anim + anim->ofsFrames + ( anim->numbones * sizeof( skelBone_t ) + sizeof( skelFrame_t ) - sizeof( skelBone_t ) ) * j );
			VectorAdd( frame->bounds[0], tiki->load_origin, tmp );
			AddPointToBounds( tmp, tiki->mins, tiki->maxs );
			VectorAdd( frame->bounds[1], tiki->load_origin, tmp );
			AddPointToBounds( tmp, tiki->mins, tiki->maxs );
		}
	}

	skelcache[ld->skelIndex].numuses++;
	return tiki;
}

void TIKI_ParseAnimations( dloaddef_t *ld, const char *path ) {
	const char  *token;
	dloadanim_t *anim;
	int          depth;

	ld->tikiFile.GetToken( qtrue );
	CL_UpdateLoadingScreen();
	while ( ld->tikiFile.TokenAvailable( qtrue ) ) {
		token = ld->tikiFile.GetToken( qtrue );
		if ( !Q_stricmp( token, "}" ) ) {
			return;
		}

		if ( ld->numanims < TIKI_MAX_ANIMS ) {
			ld->loadanims[ld->numanims] = (dloadanim_t *)TIKI_AllocStorage( sizeof( dloadanim_t ) );
			anim = ld->loadanims[ld->numanims];
			if ( !anim ) {
				TIKI_Error( "TIKI_ParseAnimations: Could not allocate storage for anim alias name %s in %s.\n", token, path );
			} else {
				if ( strlen( token ) >= MAX_ANIMDEFNAME ) {
					TIKI_Error( "TIKI_ParseAnimations: Anim alias name %s is too long in %s.\n", token, path );
				}

				anim->alias = (char *)TIKI_AllocStorageString( strlen( token ) );
				if ( !anim->alias ) {
					TIKI_Error( "TIKI_ParseAnimations: Could not allocate storage for Anim alias name %s in %s.\n", token, path );
				} else {
					strcpy( anim->alias, token );
					token = ld->tikiFile.GetToken( qfalse );
					Q_strncpyz( anim->name, ld->path, sizeof( anim->name ) );
					Q_strcat( anim->name, sizeof( anim->name ), token );
					anim->handle = TIKI_RegisterAnim( anim->name );
					anim->num_client_cmds = 0;
					anim->num_server_cmds = 0;
					if ( anim->handle < 0 ) {
						depth = 0;
						while ( ld->tikiFile.TokenAvailable( qfalse ) ) {
							ld->tikiFile.GetToken( qfalse );
						}

						if ( ld->tikiFile.TokenAvailable( qtrue ) ) {
							token = ld->tikiFile.GetToken( qtrue );
							if ( Q_stricmp( token, "{" ) ) {
								ld->tikiFile.UnGetToken();
							} else {
								ld->tikiFile.UnGetToken();
								while ( ld->tikiFile.TokenAvailable( qtrue ) ) {
									token = ld->tikiFile.GetToken( qtrue );
									if ( !Q_stricmp( token, "{" ) ) {
										depth++;
									} else if ( !Q_stricmp( token, "}" ) ) {
										depth--;
										if ( !depth ) {
											break;
										}
									}
								}
							}
						}
					} else {
						TIKI_ParseAnimationFlags( ld, anim, path );
						ld->numanims++;
						if ( ld->tikiFile.TokenAvailable( qtrue ) ) {
							token = ld->tikiFile.GetToken( qtrue );
							if ( !Q_stricmp( token, "{" ) ) {
								TIKI_ParseAnimationCommands( ld, anim, path );
							} else {
								ld->tikiFile.UnGetToken();
							}
						}
					}
				}
			}
		} else {
			TIKI_Error( "TIKI_ParseAnimations: Too many animations.\n" );
		}

		CL_UpdateLoadingScreen();
	}
}

qboolean TIKI_LoadTIKIfile( const char *path, dtiki_t **ptiki, int *defsize ) {
	const char *token;
	dtiki_t    *tiki;
	float      *bounds[2];
	vec3_t      tmp;
	vec3_t      corner;
	float       len;
	int         depth;
	int         i;

	memset( &loaddef, 0, sizeof( loaddef ) );
	TIKI_InitStorage();
	CL_UpdateLoadingScreen();
	if ( !loaddef.tikiFile.LoadFile( path, qfalse ) ) {
		loaddef.tikiFile.Close();
		return qfalse;
	}

	CL_UpdateLoadingScreen();
	token = loaddef.tikiFile.GetToken( qtrue );
	if ( strcmp( token, "TIKI" ) ) {
		TIKI_Error( "TIKI_LoadTIKIfile: def file %s has wrong header (%s should be TIKI)\n", path, token );
		loaddef.tikiFile.Close();
		return qfalse;
	}

	VectorCopy( vec3_origin, loaddef.load_origin );
	VectorCopy( vec3_origin, loaddef.light_offset );
	loaddef.load_scale = 1.0f;
	loaddef.lod_scale = 1.0f;
	loaddef.lod_bias = 0.0f;
	loaddef.numanims = 0;
	loaddef.numloadsurfaces = 0;
	loaddef.numserverinitcmds = 0;
	loaddef.numclientinitcmds = 0;
	loaddef.skelIndex = -1;
	TIKI_ExtractPath( path, loaddef.path );
	CL_UpdateLoadingScreen();

	while ( 1 ) {
		if ( !loaddef.tikiFile.TokenAvailable( qtrue ) ) {
			break;
		}

		token = loaddef.tikiFile.GetToken( qtrue );
		if ( !Q_stricmp( token, "setup" ) ) {
			if ( !TIKI_ParseSetup( &loaddef, path ) ) {
				loaddef.tikiFile.Close();
				TIKI_FreeStorage();
				return qfalse;
			}
		} else if ( !Q_stricmp( token, "init" ) ) {
			TIKI_ParseInit( &loaddef, path );
		} else if ( !Q_stricmp( token, "animations" ) ) {
			TIKI_ParseAnimations( &loaddef, path );
		} else {
			TIKI_Error( "TIKI_LoadTIKIfile: unknown section %s in %s, skipping section.\n", token, path );
			token = loaddef.tikiFile.GetToken( qtrue );
			if ( *token == '{' ) {
				depth = 1;
				while ( loaddef.tikiFile.TokenAvailable( qtrue ) ) {
					token = loaddef.tikiFile.GetToken( qtrue );
					if ( *token == '{' ) {
						depth++;
					} else if ( *token == '}' ) {
						depth--;
						if ( !depth ) {
							break;
						}
					}
				}
			}
		}

		CL_UpdateLoadingScreen();
	}

	CL_UpdateLoadingScreen();
	if ( !loaddef.numanims ) {
		TIKI_Error( "TIKI_LoadTIKIfile: No valid animations found in %s.\n", path );
		loaddef.tikiFile.Close();
		TIKI_FreeStorage();
		return qfalse;
	}

	if ( loaddef.skelIndex != -1 ) {
		tiki = TIKI_FillTIKIStructureSkel( &loaddef, path, defsize );
	} else {
		tiki = TIKI_FillTIKIStructure( &loaddef, path, defsize );
	}

	CL_UpdateLoadingScreen();
	*ptiki = tiki;
	if ( !tiki ) {
		TIKI_FreeStorage();
		loaddef.tikiFile.Close();
		return qfalse;
	}

	VectorSubtract( tiki->maxs, tiki->mins, tmp );
	if ( VectorLength( tmp ) > 100000.0f ) {
		VectorSet( tiki->mins, -4, -4, -4 );
		VectorSet( tiki->maxs, 4, 4, 4 );
	}

	if ( loaddef.radius != 0 ) {
		tiki->radius = loaddef.radius;
	} else {
		tiki->radius = 0;
		bounds[0] = tiki->mins;
		bounds[1] = tiki->maxs;
		for ( i = 0; i < 8; i++ ) {
			corner[0] = bounds[i & 1][0];
			corner[1] = bounds[( (unsigned)i >> 1 ) & 1][1];
			corner[2] = bounds[( (unsigned)i >> 2 ) & 1][2];
			len = VectorLength( corner );
			if ( len > tiki->radius ) {
				tiki->radius = len;
			}
		}

		tiki->radius *= tiki->load_scale;
	}

	CL_UpdateLoadingScreen();
	TIKI_FreeStorage();
	loaddef.tikiFile.Close();
	CL_UpdateLoadingScreen();
	return qtrue;
}

static qboolean TIKI_CheckCachedCmds( dtiki_t *tiki, int size, int ofs, int num ) {
	dtikicmd_t *cmds;
	int         i, j;

	if ( num < 0 || ofs < 0 || num > ( size - ofs ) / (int)sizeof( dtikicmd_t ) ) {
		return qfalse;
	}

	cmds = (dtikicmd_t *)( (byte *)tiki + ofs );
	for ( i = 0; i < num; i++, ofs += sizeof( dtikicmd_t ) ) {
		if ( cmds[i].num_args < 0 || cmds[i].num_args > MAX_ARGS_PER_CMD ) {
			return qfalse;
		}

		for ( j = 0; j < cmds[i].num_args; j++ ) {
			if ( cmds[i].ofs_args[j] < -ofs || cmds[i].ofs_args[j] >= size - ofs ) {
				return qfalse;
			}
		}
	}

	return qtrue;
}

qboolean TIKI_RefreshCachedTIKI( dtiki_t *tiki, int size ) {
	dtikianimdef_t *animdef;
	dtikisurface_t *surf;
	int             i;

	if ( ( (byte *)tiki )[size - 1] || tiki->num_anims < 0 || tiki->num_anims > ( size - (int)sizeof( dtiki_t ) ) / (int)sizeof( int ) + 1 ||
		tiki->num_surfaces < 0 || tiki->ofs_surfaces < 0 || tiki->num_surfaces > ( size - tiki->ofs_surfaces ) / (int)sizeof( dtikisurface_t ) ||
		!TIKI_CheckCachedCmds( tiki, size, tiki->ofs_client_initcmds, tiki->num_client_initcmds ) ||
		!TIKI_CheckCachedCmds( tiki, size, tiki->ofs_server_initcmds, tiki->num_server_initcmds ) ) {
		return qfalse;
	}

	surf = (dtikisurface_t *)( (byte *)tiki + tiki->ofs_surfaces );
	for ( i = 0; i < tiki->num_surfaces; i++ ) {
		if ( surf[i].numskins < 0 || surf[i].numskins > MAX_TIKI_SKINS ) {
			return qfalse;
		}
	}

	for ( i = 0; i < tiki->num_anims; i++ ) {
		if ( tiki->ofs_animdefs[i] < 0 || tiki->ofs_animdefs[i] > size - (int)sizeof( dtikianimdef_t ) ) {
			return qfalse;
		}

		animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[i] );
		if ( !TIKI_CheckCachedCmds( tiki, size, tiki->ofs_animdefs[i] + animdef->ofs_client_cmds, animdef->num_client_cmds ) ||
			!TIKI_CheckCachedCmds( tiki, size, tiki->ofs_animdefs[i] + animdef->ofs_server_cmds, animdef->num_server_cmds ) ) {
			return qfalse;
		}
	}

	if ( tiki->skelName[0] ) {
		tiki->skelIndex = TIKI_RegisterSkel( tiki->skelName );
		if ( !TIKI_GetSkel( tiki->skelIndex ) ) {
			return qfalse;
		}

		skelcache[tiki->skelIndex].numuses++;
	}

	for ( i = 0; i < tiki->num_anims; i++ ) {
		animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[i] );
		animdef->handle = TIKI_RegisterAnim( animdef->fullname );
		if ( animdef->handle < 0 ) {
			return qfalse;
		}
		tancache[animdef->handle].numuses++;
	}

	tiki->alias_list = NULL;
	return qtrue;
}

qboolean TIKI_LoadCachedTIKIfile( const char *path, dtiki_t **ptiki, int *size ) {
	char         filename[MAX_OSPATH];
	fileHandle_t file;
	int          version;
	int          length;
	dtiki_t     *tiki;

	COM_StripExtension( path, filename );
	strcat( filename, ".cik" );
#ifdef ALICE_VITA
	tiki = (dtiki_t *)TIKI_TakeLateData( filename, &length, qtrue );
	if ( !tiki )
#endif
	{
		length = FS_FOpenFileRead( filename, &file, qfalse, qtrue );
		if ( !file ) {
			return qfalse;
		}

		FS_Read( &version, sizeof( version ), file );
		version = LittleLong( version );
		if ( version != 1 || length < (int)( sizeof( version ) + sizeof( dtiki_t ) ) ) {
			TIKI_Error( "TIKI_LoadCachedTIKI %s is too old, skipping\n", path );
			FS_FCloseFile( file );
			return qfalse;
		}

		length -= sizeof( version );
		tiki = (dtiki_t *)Z_TagMalloc( length, TAG_TIKI );
		FS_Read( tiki, length, file );
		FS_FCloseFile( file );
	}

	if ( bigendian ) {
		TIKI_SwapCachedTIKI( tiki );
	}

	if ( !TIKI_RefreshCachedTIKI( tiki, length ) ) {
		Z_Free( tiki );
		return qfalse;
	}

	*ptiki = tiki;
	*size = length;
	return qtrue;
}

qboolean TIKI_LoadTIKI( const char *path, tikicache_t *cache ) {
	dtiki_t *tiki;
	int      size;
	qboolean save;

	save = qfalse;
	if ( developer->integer ) {
		if ( cacheactive ) {
			save = qtrue;
		} else if ( TIKI_RefreshCachedFile( path ) ) {
			save = qtrue;
		}
	}

	if ( save || !TIKI_LoadCachedTIKIfile( path, &tiki, &size ) ) {
		if ( !TIKI_LoadTIKIfile( path, &tiki, &size ) ) {
			return qfalse;
		}

		if ( save ) {
			TIKI_SaveCachedTIKIfile( path, tiki, size );
		}
	}

	memset( cache, 0, sizeof( tikicache_t ) );
#ifdef ALICE_VITA
	TIKI_ClearTagPoses();
#endif
	strncpy( cache->name, path, sizeof( cache->name ) - 1 );
#ifdef ALICE_VITA
	cache->tokenBytes = TIKI_PlainTokenBytes( cache->name );
#endif
	cache->tiki = tiki;
	cache->size = size;
	cache_numtikis++;
	return qtrue;
}

int TIKI_RegisterTiki( const char *path ) {
	tikicache_t *cache;
	int          index;

	cache = TIKI_FindTiki( path );
	if ( !cache ) {
		cache = TIKI_FindFreeTiki();
		if ( !cache ) {
			TIKI_Error( "TIKI_RegisterTiki: No free spots open in def cache for %s\n", path );
			return -1;
		}

		index = cache - tikicache;
		if ( index > cache_maxtikis ) {
			cache_maxtikis = index;
		}

		if ( !TIKI_LoadTIKI( path, cache ) ) {
			return -1;
		}
	}

	return cache - tikicache;
}

int TIKI_Anim_NumFrames( int handle, int animnum ) {
	dtiki_t          *tiki;
	dtikianimdef_t   *animdef;
	skelAnimHeader_t *anim;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			if ( animdef->handle < 0 ) {
				TIKI_Error( "TIKI_Anim_NumFrames: panimdef out of range %d.\n", animdef->handle );
				return 0;
			}

			anim = (skelAnimHeader_t *)TIKI_GetAnim( animdef->handle );
			if ( anim->ident == TIKI_SKEL_ANIM_IDENT ) {
				if ( anim->version == 2 ) {
					return TIKI_Anim_NumFrames_V2( handle, animnum );
				}

				return anim->numFrames;
			}

			return ( (tikiHeader_t *)anim )->numFrames;
		}

		TIKI_Error( "TIKI_Anim_NumFrames: Anim %d out of range for %s.\n", animnum, tiki->name );
		return 0;
	}

	return 0;
}

float TIKI_Anim_Time( int handle, int animnum ) {
	dtiki_t          *tiki;
	dtikianimdef_t   *animdef;
	skelAnimHeader_t *anim;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			anim = (skelAnimHeader_t *)TIKI_GetAnim( animdef->handle );
			if ( !anim ) {
				TIKI_Error( "TIKI_Anim_Time: Anim %d not found (invalid handle) in %s.\n", animnum, tiki->name );
				return 0;
			}

			if ( anim->ident == TIKI_SKEL_ANIM_IDENT ) {
				if ( anim->version == 2 ) {
					return TIKI_Anim_Time_V2( handle, animnum );
				}

				return anim->totaltime;
			}

			return ( (tikiHeader_t *)anim )->totaltime;
		}

		TIKI_Error( "TIKI_Anim_Time: Anim %d out of range for %s.\n", animnum, tiki->name );
		return 0;
	}

	return 0;
}

void TIKI_Anim_Delta( int handle, int animnum, vec3_t delta ) {
	dtiki_t          *tiki;
	dtikianimdef_t   *animdef;
	skelAnimHeader_t *anim;

	VectorClear( delta );
	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			anim = (skelAnimHeader_t *)TIKI_GetAnim( animdef->handle );
			if ( anim->ident == TIKI_SKEL_ANIM_IDENT ) {
				if ( anim->version == 2 ) {
					TIKI_Anim_Delta_V2( handle, animnum, delta );
					return;
				}

				VectorScale( anim->totaldelta, tiki->load_scale, delta );
				return;
			}

			VectorScale( ( (tikiHeader_t *)anim )->totaldelta, tiki->load_scale, delta );
			return;
		}

		TIKI_Error( "TIKI_Anim_Delta: Anim %d out of range for %s.\n", animnum, tiki->name );
	}
}

void TIKI_Anim_AbsoluteDelta( int handle, int animnum, vec3_t delta ) {
	dtiki_t          *tiki;
	dtikianimdef_t   *animdef;
	skelAnimHeader_t *anim;
	skelFrame_t      *frame;
	tikiHeader_t     *header;
	tikiFrame_t      *tanframe;
	int               i;

	VectorClear( delta );
	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			header = (tikiHeader_t *)TIKI_GetAnim( animdef->handle );
#if defined(ALICE_VITA) && !defined(ALICE_VITA_VERIFY_MOTION)
			const auto &entry = vitaMotion[animdef->handle & 63];
			if ( entry.key == animdef->handle + 1 ) {
				VectorScale( entry.total, tiki->load_scale, delta );
				return;
			}
#endif
			if ( header->ident == TIKI_SKEL_ANIM_IDENT ) {
				if ( ( (skelAnimHeader_t *)header )->version == 2 ) {
					TIKI_Anim_AbsoluteDelta_V2( handle, animnum, delta );
					return;
				}

				anim = (skelAnimHeader_t *)header;
				for ( i = 0; i < anim->numFrames; i++ ) {
					frame = (skelFrame_t *)( (byte *)anim + anim->ofsFrames + ( anim->numbones * sizeof( skelBone_t ) + sizeof( skelFrame_t ) - sizeof( skelBone_t ) ) * i );
					delta[0] += Q_fabs( frame->delta[0] );
					delta[1] += Q_fabs( frame->delta[1] );
					delta[2] += Q_fabs( frame->delta[2] );
				}
			} else {
				for ( i = 0; i < header->numFrames; i++ ) {
					tanframe = (tikiFrame_t *)( (byte *)header + header->ofsFrames ) + i;
					delta[0] += Q_fabs( tanframe->delta[0] );
					delta[1] += Q_fabs( tanframe->delta[1] );
					delta[2] += Q_fabs( tanframe->delta[2] );
				}
			}

#ifdef ALICE_VITA
			TIKI_SaveMotion( animdef->handle, delta );
#endif
			VectorScale( delta, tiki->load_scale, delta );
			return;
		}

		TIKI_Error( "TIKI_Anim_AbsoluteDelta: Anim %d out of range for %s.\n", animnum, tiki->name );
	}
}

void TIKI_Frame_Delta( int handle, int animnum, int framenum, vec3_t delta ) {
	dtiki_t          *tiki;
	dtikianimdef_t   *animdef;
	skelAnimHeader_t *anim;
	skelFrame_t      *frame;
	tikiHeader_t     *header;
	tikiFrame_t      *tanframe;

	VectorClear( delta );
	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			anim = (skelAnimHeader_t *)TIKI_GetAnim( animdef->handle );
			if ( anim->ident == TIKI_SKEL_ANIM_IDENT ) {
				if ( anim->version == TIKI_SKEL_VERSION ) {
					if ( framenum < anim->numFrames && framenum >= 0 ) {
						frame = (skelFrame_t *)( (byte *)anim + anim->ofsFrames + ( anim->numbones * sizeof( skelBone_t ) + sizeof( skelFrame_t ) - sizeof( skelBone_t ) ) * framenum );
						VectorScale( frame->delta, tiki->load_scale, delta );
					} else {
						TIKI_Error( "TIKI_Frame_Delta: Frame %d out of range for %s.\n", framenum, tiki->name );
					}
				} else {
					TIKI_Frame_Delta_V2( handle, animnum, framenum, delta );
				}
			} else {
				header = (tikiHeader_t *)anim;
				if ( framenum < header->numFrames && framenum >= 0 ) {
					tanframe = (tikiFrame_t *)( (byte *)header + header->ofsFrames ) + framenum;
					VectorScale( tanframe->delta, tiki->load_scale, delta );
				} else {
					TIKI_Error( "TIKI_Frame_Delta: Frame %d out of range for %s.\n", framenum, tiki->name );
				}
			}
		} else {
			TIKI_Error( "TIKI_Frame_Delta: Anim %d out of range for %s.\n", animnum, tiki->name );
		}
	}
}

float TIKI_Frame_Time( int handle, int animnum, int framenum ) {
	dtiki_t          *tiki;
	dtikianimdef_t   *animdef;
	skelAnimHeader_t *anim;
	tikiHeader_t     *header;
	tikiFrame_t      *tanframe;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			anim = (skelAnimHeader_t *)TIKI_GetAnim( animdef->handle );
			if ( anim->ident == TIKI_SKEL_ANIM_IDENT ) {
				if ( anim->version == 2 ) {
					return TIKI_Frame_Time_V2( handle, animnum, framenum );
				}

				return anim->frametime;
			}

			header = (tikiHeader_t *)anim;
			if ( framenum < header->numFrames && framenum >= 0 ) {
				tanframe = (tikiFrame_t *)( (byte *)header + header->ofsFrames ) + framenum;
				return tanframe->frametime;
			}

			TIKI_Error( "TIKI_Frame_Time: Frame %d out of range %s.\n", framenum, tiki->name );
			return 0;
		}

		TIKI_Error( "TIKI_Frame_Time: Anim %d out of range for %s.\n", animnum, tiki->name );
		return 0;
	}

	return 0;
}

float TIKI_Frame_Radius( int handle, int animnum, int framenum ) {
	dtiki_t          *tiki;
	dtikianimdef_t   *animdef;
	skelAnimHeader_t *anim;
	skelFrame_t      *frame;
	tikiHeader_t     *header;
	tikiFrame_t      *tanframe;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			anim = (skelAnimHeader_t *)TIKI_GetAnim( animdef->handle );
			if ( anim->ident == TIKI_SKEL_ANIM_IDENT ) {
				if ( anim->version == 2 ) {
					return TIKI_Frame_Radius_V2( handle, animnum, framenum );
				}

				if ( framenum < anim->numFrames && framenum >= 0 ) {
					frame = (skelFrame_t *)( (byte *)anim + anim->ofsFrames + ( anim->numbones * sizeof( skelBone_t ) + sizeof( skelFrame_t ) - sizeof( skelBone_t ) ) * framenum );
					return frame->radius * tiki->load_scale;
				}
			} else {
				header = (tikiHeader_t *)anim;
				if ( framenum < header->numFrames && framenum >= 0 ) {
					tanframe = (tikiFrame_t *)( (byte *)header + header->ofsFrames ) + framenum;
					return tanframe->radius * tiki->load_scale;
				}
			}

			TIKI_Error( "TIKI_Frame_Radius: Frame %d out of range for %s.\n", framenum, tiki->name );
			return 0;
		}

		TIKI_Error( "TIKI_Frame_Radius: Anim %d out of range for %s.\n", animnum, tiki->name );
		return 0;
	}

	return 0;
}

void TIKI_Frame_Bounds( int handle, int animnum, int framenum, float scale, vec3_t mins, vec3_t maxs ) {
	dtiki_t          *tiki;
	dtikianimdef_t   *animdef;
	skelAnimHeader_t *anim;
	skelFrame_t      *frame;
	tikiHeader_t     *header;
	tikiFrame_t      *tanframe;
	int               i;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( animnum < tiki->num_anims && animnum >= 0 ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[animnum] );
			anim = (skelAnimHeader_t *)TIKI_GetAnim( animdef->handle );
			if ( anim->ident == TIKI_SKEL_ANIM_IDENT ) {
				if ( anim->version == 2 ) {
					TIKI_Frame_Bounds_V2( handle, animnum, framenum, scale, mins, maxs );
				} else if ( framenum < anim->numFrames && framenum >= 0 ) {
					frame = (skelFrame_t *)( (byte *)anim + anim->ofsFrames + ( anim->numbones * sizeof( skelBone_t ) + sizeof( skelFrame_t ) - sizeof( skelBone_t ) ) * framenum );
					for ( i = 0; i < 3; i++ ) {
						mins[i] = frame->bounds[0][i] * tiki->load_scale * scale;
						maxs[i] = frame->bounds[1][i] * tiki->load_scale * scale;
					}
				} else {
					TIKI_Error( "TIKI_Frame_Bounds: Frame %d out of range for %s.\n", framenum, tiki->name );
				}
			} else {
				header = (tikiHeader_t *)anim;
				if ( framenum < header->numFrames && framenum >= 0 ) {
					tanframe = (tikiFrame_t *)( (byte *)header + header->ofsFrames ) + framenum;
					for ( i = 0; i < 3; i++ ) {
						mins[i] = tanframe->bounds[0][i] * tiki->load_scale * scale;
						maxs[i] = tanframe->bounds[1][i] * tiki->load_scale * scale;
					}
				} else {
					TIKI_Error( "TIKI_Frame_Bounds: Frame %d out of range for %s.\n", framenum, tiki->name );
				}
			}
		} else {
			TIKI_Error( "TIKI_Frame_Bounds: Anim %d out of range for %s.\n", animnum, tiki->name );
		}
	}
}

orientation_t TIKI_Tag_OrientationEx( int handle, int anim, int frame, int tagnum, float scale, bonemod_t *bone_controllers, int crossblend_anim, int crossblend_frame, float crossblend_lerp, qboolean uselegs, qboolean usetorso, int torso_anim, int torso_frame, int torso_crossblend_anim, int torso_crossblend_frame, float torso_crossblend_lerp ) {
	orientation_t   orient;
	dtiki_t        *tiki;
	dtikianimdef_t *animdef;
	tikiHeader_t   *header;
	tikiTagData_t  *tag;
	float           s;

	memset( &orient, 0, sizeof( orient ) );
	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( tagnum < tiki->num_tags && tagnum >= 0 ) {
			if ( anim < tiki->num_anims && anim >= 0 ) {
				animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[anim] );
				header = (tikiHeader_t *)TIKI_GetAnim( animdef->handle );
				if ( header->ident == TIKI_SKEL_ANIM_IDENT ) {
					if ( header->version == TIKI_SKEL_VERSION ) {
						return TIKI_Tag_OrientationSkel( tiki, anim, frame, tagnum, scale, bone_controllers, crossblend_anim, crossblend_frame, crossblend_lerp, uselegs, usetorso, torso_anim, torso_frame, torso_crossblend_anim, torso_crossblend_frame, torso_crossblend_lerp );
					}

					return TIKI_Tag_OrientationSkel_V2( tiki, anim, frame, tagnum, scale, bone_controllers, crossblend_anim, crossblend_frame, crossblend_lerp, uselegs, usetorso, torso_anim, torso_frame, torso_crossblend_anim, torso_crossblend_frame, torso_crossblend_lerp );
				}

				if ( frame < header->numFrames && frame >= 0 ) {
					tag = (tikiTagData_t *)( (byte *)header + header->ofsTags[tagnum] + sizeof( tikiTag_t ) ) + frame;
					VectorAdd( tiki->load_origin, tag->origin, orient.origin );
					s = tiki->load_scale * scale;
					VectorScale( orient.origin, s, orient.origin );
					VectorCopy( tag->axis[0], orient.axis[0] );
					VectorCopy( tag->axis[1], orient.axis[1] );
					VectorCopy( tag->axis[2], orient.axis[2] );
				} else {
					TIKI_Error( "TIKI_Tag_Orientation: frame %d out of range for anim %d in %s.\n", frame, anim, tiki->name );
				}
			} else {
				TIKI_Error( "TIKI_Tag_Orientation: anim %d out of range for %s.\n", anim, tiki->name );
			}
		} else {
			TIKI_Error( "TIKI_Tag_Orientation: Tag %d out of range for %s.\n", tagnum, tiki->name );
		}
	}

	return orient;
}

orientation_t TIKI_Tag_Orientation( int handle, int anim, int frame, int tagnum, float scale, bonemod_t *bone_controllers ) {
	orientation_t     orient;
	dtiki_t          *tiki;
	dtikianimdef_t   *animdef;
	skelAnimHeader_t *skelanim;
	tikiHeader_t     *header;
	tikiTagData_t    *tag;
	skelHeader_t     *skel;
	skelFrame_t      *skelframe;
	skelBoneName_t   *bones;
	bonemod_t        *controller;
	skelBoneCache_t   bone;
	float             quat[2][4];
	float            *q;
	vec3_t            tmp;
	int               bonelist[TIKI_SKEL_MAXBONES];
	int               numbones;
	int               cur;
	int               b;
	int               i, k;
	float             totalscale;
	float             s;
	float             s2;

	memset( &orient, 0, sizeof( orient ) );
	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( tagnum < tiki->num_tags && tagnum >= 0 ) {
			if ( anim < tiki->num_anims && anim >= 0 ) {
				animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[anim] );
				skelanim = (skelAnimHeader_t *)TIKI_GetAnim( animdef->handle );
				if ( skelanim->ident == TIKI_SKEL_ANIM_IDENT ) {
					if ( skelanim->version == 2 ) {
						return TIKI_Tag_Orientation_V2( handle, anim, frame, tagnum, scale, bone_controllers );
					}

					skel = TIKI_GetSkel( tiki->skelIndex );
					if ( !skel ) {
						Com_Printf( "TIKI_Tag_Orientation : NULL skelmodel.\n" );
					} else if ( frame < skelanim->numFrames && frame >= 0 ) {
#ifdef ALICE_VITA
						vitaTagPose_t *slot = TIKI_TagSlot( handle, anim, frame, tagnum );
						const bool cached = TIKI_TagHit( slot, handle, anim, frame, tagnum, scale, bone_controllers );
#ifndef ALICE_VITA_VERIFY_TAGS
						if ( cached ) return slot->local;
#endif
#endif
						skelframe = (skelFrame_t *)( (byte *)skelanim + skelanim->ofsFrames + ( skelanim->numbones * sizeof( skelBone_t ) + sizeof( skelFrame_t ) - sizeof( skelBone_t ) ) * frame );
						numbones = TIKI_GetBoneDependencies( skel, tagnum, bonelist );
						bones = (skelBoneName_t *)( (byte *)skel + skel->ofsBones );
						b = bonelist[numbones - 1];
						cur = 0;
						R_GetBone( b, skelframe, &bones[b], bone.quat );
						Vector4Copy( bone.quat, quat[0] );
						totalscale = 1.0f;
						if ( bone_controllers ) {
							for ( k = 0; k < NUM_BONE_CONTROLLERS; k++ ) {
								if ( bone_controllers[k].tag == b ) {
									QuatMult( quat[cur], bone_controllers[k].quat, quat[1 - cur] );
									cur = 1 - cur;
									totalscale *= bone_controllers[k].scale;
								}
							}
						}

						q = quat[cur];
						ScaleQuatToMat( q, orient.axis, totalscale );
						VectorAdd( tiki->load_origin, bone.offset, orient.origin );
						for ( i = numbones - 2; i >= 0; i-- ) {
							b = bonelist[i];
							R_GetBone( b, skelframe, &bones[b], bone.quat );
							QuatMult( bone.quat, q, quat[1 - cur] );
							cur = 1 - cur;
							MatrixTransformVector( bone.offset, orient.axis, tmp );
							VectorAdd( tmp, orient.origin, orient.origin );
							if ( bone_controllers ) {
								for ( k = 0, controller = bone_controllers; k < NUM_BONE_CONTROLLERS; k++, controller++ ) {
									if ( controller->tag == b ) {
										QuatMult( quat[cur], controller->quat, quat[1 - cur] );
										totalscale *= controller->scale;
										cur = 1 - cur;
									}
								}
							}

							q = quat[cur];
							ScaleQuatToMat( q, orient.axis, totalscale );
						}

						s = tiki->load_scale * totalscale;
						VectorScale( orient.origin, s, orient.origin );
#ifdef ALICE_VITA
#ifdef ALICE_VITA_VERIFY_TAGS
						if ( cached && memcmp( &orient, &slot->local, sizeof(orient) ) )
							TIKI_Error( "Vita joint mismatch: %d %d %d %d", handle, anim, frame, tagnum );
						static unsigned calls, hits;
						hits += cached;
						if ( !(++calls & 2047) )
							Com_Printf( "JOINT PROOF: hit=%u total=%u\n", hits, calls );
#endif
						TIKI_StoreTag( slot, handle, anim, frame, tagnum, scale, bone_controllers, orient );
#endif
					} else {
						TIKI_Error( "TIKI_Tag_Orientation: frame %d out of range for anim %d in %s.\n", frame, anim, tiki->name );
						return orient;
					}
				} else if ( frame < ( (tikiHeader_t *)skelanim )->numFrames && frame >= 0 ) {
					header = (tikiHeader_t *)skelanim;
					tag = (tikiTagData_t *)( (byte *)header + header->ofsTags[tagnum] + sizeof( tikiTag_t ) ) + frame;
					VectorAdd( tag->origin, tiki->load_origin, orient.origin );
					s2 = tiki->load_scale * scale;
					VectorScale( orient.origin, s2, orient.origin );
					VectorCopy( tag->axis[0], orient.axis[0] );
					VectorCopy( tag->axis[1], orient.axis[1] );
					VectorCopy( tag->axis[2], orient.axis[2] );
				} else {
					TIKI_Error( "TIKI_Tag_Orientation: frame %d out of range for anim %d in %s.\n", frame, anim, tiki->name );
					return orient;
				}
			} else {
				TIKI_Error( "TIKI_Tag_Orientation: anim %d out of range for %s.\n", anim, tiki->name );
			}
		} else {
			TIKI_Error( "TIKI_Tag_Orientation: Tag %d out of range for %s.\n", tagnum, tiki->name );
		}
	}

	return orient;
}

orientation_t TIKI_Tag_NamedOrientation( int handle, int anim, int frame, float scale, const char *tagname, bonemod_t *bone_controllers ) {
	return TIKI_Tag_OrientationEx( handle, anim, frame, TIKI_Tag_NameToNum( handle, tagname ), scale, bone_controllers, 0, 0, 0, qtrue, qfalse, 0, 0, 0, 0, 0 );
}

orientation_t TIKI_Tag_LerpOrientation( int handle, refEntity_t *model, int tagnum ) {
	orientation_t   orient;
	dtiki_t        *tiki;
	dtikianimdef_t *animdef;
	tikiHeader_t   *header;

	tiki = TIKI_GetTiki( handle );
	if ( tiki ) {
		if ( tagnum < tiki->num_tags && tagnum >= 0 ) {
			if ( model->anim < tiki->num_anims && model->anim >= 0 ) {
				animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[model->anim] );
				header = (tikiHeader_t *)TIKI_GetAnim( animdef->handle );
				if ( header->ident == TIKI_SKEL_ANIM_IDENT ) {
					if ( header->version == TIKI_SKEL_VERSION ) {
						return TIKI_Tag_LerpOrientationSkel( model, tiki, tagnum );
					}

					return TIKI_Tag_LerpOrientationSkel_V2( model, tiki, tagnum );
				}

				return TIKI_Tag_LerpOrientationVertex( model, tiki, header, tagnum );
			}

			TIKI_Error( "TIKI_Tag_LerpOrientation: anim %d out of range for %s.\n", model->anim, tiki->name );
			VectorSet( orient.origin, 0, 0, 0 );
			VectorSet( orient.axis[0], 1, 0, 0 );
			VectorSet( orient.axis[1], 0, 1, 0 );
			VectorSet( orient.axis[2], 0, 0, 1 );
			return orient;
		} else {
			TIKI_Error( "TIKI_Tag_LerpOrientation: Tag %d out of range for %s.\n", tagnum, tiki->name );
		}
	}

	VectorSet( orient.origin, 0, 0, 0 );
	VectorSet( orient.axis[0], 1, 0, 0 );
	VectorSet( orient.axis[1], 0, 1, 0 );
	VectorSet( orient.axis[2], 0, 0, 1 );
	return orient;
}

void TIKI_ModelInfo( int handle ) {
	dtiki_t          *tiki;
	skelHeader_t     *skel;
	skelAnimHeader_t *skelanim;
	tikiHeader_t     *header;
	dtikianimdef_t   *animdef;
	dtikisurface_t   *surface;
	skelSurface_t    *skelsurf;
	tikiSurface_t    *surf;
	skelBoneName_t   *bone;
	int               totaltris;
	int               totalsize;
	int               totalframes;
	tancache_t       *cache;
	int               index;
	int               i, j;

	tiki = TIKI_GetTiki( handle );
	if ( !tiki ) {
		Com_Printf( "ModelInfo: model not found.\n" );
		return;
	}

	Com_Printf( "MODEL: %s\n", tiki->name );
	totalframes = 0;
	if ( tiki->skelIndex >= 0 ) {
		skel = TIKI_GetSkel( tiki->skelIndex );
		if ( !skel ) {
			Com_Printf( "ModelInfo: NULL skelmodel.\n" );
			return;
		}

		if ( skel->version == 2 ) {
			TIKI_ModelInfo_V2( handle );
			return;
		}

		totalsize = 0;
		Com_Printf( "Total Anims: %i\n", tiki->num_anims );
		for ( i = 0; i < tiki->num_anims; i++ ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[i] );
			index = animdef->handle;
			skelanim = (skelAnimHeader_t *)TIKI_GetAnim( index );
			if ( !skelanim ) {
				Com_Printf( "ModelInfo: couldn't find anim %d\n", i );
				return;
			}

			cache = &tancache[index];
			Com_Printf( "   %s -> %s : Frames %d Time %.2f Size %i Delta %.2f %.2f %.2f\n", animdef->alias, skelanim->name, skelanim->numFrames, skelanim->totaltime, cache->size, skelanim->totaldelta[0], skelanim->totaldelta[1], skelanim->totaldelta[2] );
			totalsize += cache->size;
			totalframes += skelanim->numFrames;
		}

		Com_Printf( "Surfaces:  %i\n", tiki->num_surfaces );
		totaltris = 0;
		skelsurf = (skelSurface_t *)( (byte *)skel + skel->ofsSurfaces );
		for ( i = 0; i < tiki->num_surfaces; i++ ) {
			surface = (dtikisurface_t *)( (byte *)tiki + tiki->ofs_surfaces ) + i;
			Com_Printf( "  Surface %s Triangles %i skins", surface->name, skelsurf->numTriangles );
			for ( j = 0; j < surface->numskins; j++ ) {
				Com_Printf( " %s", surface->shader[j] );
			}

			Com_Printf( "\n" );
			totaltris += skelsurf->numTriangles;
			skelsurf = (skelSurface_t *)( (byte *)skelsurf + skelsurf->ofsEnd );
		}

		Com_Printf( "Bones:  %i\n", skel->numbones );
		bone = (skelBoneName_t *)( (byte *)skel + skel->ofsBones );
		for ( i = 0; i < skel->numbones; i++, bone++ ) {
			Com_Printf( "  %d : %s -> %d\n", i, bone->name, bone->parent );
		}
	} else {
		totalsize = 0;
		Com_Printf( "Total Anims: %i\n", tiki->num_anims );
		for ( i = 0; i < tiki->num_anims; i++ ) {
			animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[i] );
			index = animdef->handle;
			header = (tikiHeader_t *)TIKI_GetAnim( index );
			if ( !header ) {
				Com_Printf( "ModelInfo: couldn't find anim %d\n", i );
				return;
			}

			cache = &tancache[index];
			Com_Printf( "   %s -> %s : Frames %d Time %.2f Size %i Delta %.2f %.2f %.2f\n", animdef->alias, header->name, header->numFrames, header->totaltime, cache->size, header->totaldelta[0], header->totaldelta[1], header->totaldelta[2] );
			totalsize += cache->size;
			totalframes += header->numFrames;
		}

		Com_Printf( "Surfaces:  %i\n", tiki->num_surfaces );
		totaltris = 0;
		index = ( (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[0] ) )->handle;
		header = (tikiHeader_t *)TIKI_GetAnim( index );
		surf = (tikiSurface_t *)( (byte *)header + header->ofsSurfaces );
		for ( i = 0; i < tiki->num_surfaces; i++ ) {
			surface = (dtikisurface_t *)( (byte *)tiki + tiki->ofs_surfaces ) + i;
			Com_Printf( "  Surface %s Vertices %i Triangles %i skins", surface->name, surf->numTriangles, surf->numTriangles );
			for ( j = 0; j < surface->numskins; j++ ) {
				Com_Printf( " %s", surface->shader[j] );
			}

			Com_Printf( "\n" );
			totaltris += surf->numTriangles;
			surf = (tikiSurface_t *)( (byte *)surf + surf->ofsEnd );
		}

		Com_Printf( "Tags:  %i\n", tiki->num_tags );
		for ( i = 0; i < tiki->num_tags; i++ ) {
			Com_Printf( "  %s\n", TIKI_Tag_NumToName( handle, i ) );
		}
	}

	Com_Printf( "\n" );
	Com_Printf( "Total Triangles:  %i\n", totaltris );
	Com_Printf( "\n" );
	Com_Printf( "Total Anims Size: %i\n", totalsize );
	Com_Printf( "\n" );
	Com_Printf( "Total Number of Frames: %i\n", totalframes );
}

void TIKI_CacheAll( void ) {
	char       **list;
	int          numfiles;
	int          i;
	char         filename[MAX_QPATH];
	tikicache_t *cache;
	int          handle;

	list = FS_ListFiles( "models", ".tik", &numfiles );
	if ( !list || !numfiles ) {
		Com_Printf( "WARNING: no tiki files found\n" );
		return;
	}

	cacheactive = qtrue;
	Com_Printf( "%i tiki files need to be cached\n", numfiles );
	for ( i = 0; i < numfiles; i++ ) {
		Com_sprintf( filename, sizeof( filename ), "models/%s", list[i] );
		Com_Printf( "...cacheing %s %4i of %4i\n", filename, i, numfiles );
		cache = TIKI_FindTiki( filename );
		if ( !cache ) {
			handle = TIKI_RegisterTiki( filename );
			if ( handle >= 0 ) {
				TIKI_FreeTiki( handle );
			}
		} else {
			TIKI_SaveCachedTIKIfile( filename, cache->tiki, cache->size );
		}

		SCR_UpdateScreen();
	}

	FS_FreeFileList( list );
	cacheactive = qfalse;
}
