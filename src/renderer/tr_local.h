#ifndef TR_LOCAL_H
#define TR_LOCAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include "q_shared.h"
#include "qfiles.h"
#include "qcommon.h"
#include "tr_public.h"
#include "qgl.h"
#ifdef ALICE_VITA
#include "../../vita/scissor2d.h"
#endif

#define GL_INDEX_TYPE		GL_UNSIGNED_INT
typedef unsigned int glIndex_t;

// fast float to int conversion
#if defined(ALICE_VITA) && defined(__arm__)
// Vertex lighting converts three channels per vertex. VCVTR uses the
// current VFP rounding mode (nearest, ties to even), unlike a C cast or
// VCVT. Preserve the float argument and transfer the integer bits.
#ifdef ALICE_VITA_VERIFY_ROUND
void R_VerifyRounded( float f, long rounded );
#endif
static inline long myftol( float f ) {
	float encoded;
	int value;
	__asm__( "vcvtr.s32.f32 %0, %1" : "=t"(encoded) : "t"(f) );
	__builtin_memcpy( &value, &encoded, sizeof(value) );
#ifdef ALICE_VITA_VERIFY_ROUND
	R_VerifyRounded( f, value );
#endif
	return value;
}
#else
long myftol( float f );
#endif

#define	FOG_TABLE_SIZE		256
#define	FARPLANE_FOG_S		256

#define	MAX_SHADER_DEFORMS	3
#define	SHADER_FROM_ENTITY	1234567.0f
#define	FUNCTABLE_SIZE		1024
#define	FUNCTABLE_SIZE2		10
#define	FUNCTABLE_MASK		(FUNCTABLE_SIZE-1)

typedef enum {
	GF_NONE,

	GF_SIN,
	GF_SQUARE,
	GF_TRIANGLE,
	GF_SAWTOOTH,
	GF_INVERSE_SAWTOOTH,

	GF_NOISE = 8
} genFunc_t;

#define	MAX_SHADER_STAGES		8

#define	GLFOG_FOGNUM		9999

// everything that is needed by the backend needs
// to be double buffered to allow it to run in
// parallel on a dual cpu machine
#define	SMP_FRAMES		2

typedef enum {
	DEFORM_NONE,
	DEFORM_WAVE,
	DEFORM_NORMALS,
	DEFORM_BULGE,
	DEFORM_MOVE,
	DEFORM_PROJECTION_SHADOW,
	DEFORM_AUTOSPRITE,
	DEFORM_AUTOSPRITE2,
	DEFORM_TEXT0,
	DEFORM_TEXT1,
	DEFORM_TEXT2,
	DEFORM_TEXT3,
	DEFORM_TEXT4,
	DEFORM_TEXT5,
	DEFORM_TEXT6,
	DEFORM_TEXT7,
	DEFORM_WAVENORMALS
} deform_t;

typedef enum {
	AGEN_IDENTITY,
	AGEN_SKIP,
	AGEN_ENTITY,
	AGEN_ONE_MINUS_ENTITY,
	AGEN_VERTEX,
	AGEN_ONE_MINUS_VERTEX,
	AGEN_LIGHTING_SPECULAR,
	AGEN_WAVEFORM,
	AGEN_PORTAL,
	AGEN_FOG,
	AGEN_FOG_ADD,
	AGEN_FOG_FILTER,
	AGEN_DOT = 13,
	AGEN_ONE_MINUS_DOT,
	AGEN_CONSTANT,
	AGEN_GLOBAL_ALPHA,
	AGEN_FOG_EXT,
	AGEN_ALPHA_FOG,
	AGEN_SKYALPHA,
	AGEN_ONE_MINUS_SKYALPHA
} alphaGen_t;

typedef enum {
	CGEN_BAD,
	CGEN_IDENTITY,          // always (1,1,1,1)
	CGEN_IDENTITY_LIGHTING, // tr.identityLight
	CGEN_ENTITY,            // grabbed from entity's modulate field
	CGEN_ONE_MINUS_ENTITY,  // grabbed from 1 - entity.modulate
	CGEN_EXACT_VERTEX,      // tess.vertexColors
	CGEN_VERTEX,            // tess.vertexColors * tr.identityLight
	CGEN_ONE_MINUS_VERTEX,
	CGEN_WAVEFORM, // programmatically generated
	CGEN_MULTIPLY_BY_WAVEFORM,
	CGEN_LIGHTING_DIFFUSE,
	CGEN_FOG, // standard fog
	CGEN_CONSTANT,
	CGEN_FOG_EXT = 14,
	CGEN_GLOBAL_COLOR,
	CGEN_ALPHA_FOG
} colorGen_t;

typedef enum {
	TCGEN_BAD,
	TCGEN_IDENTITY, // clear to 0,0
	TCGEN_LIGHTMAP,
	TCGEN_TEXTURE,
	TCGEN_ENVIRONMENT_MAPPED,
	TCGEN_FOG,
	TCGEN_FARPLANE_FOG,
	TCGEN_VECTOR // S and T from world coordinates
} texCoordGen_t;

typedef enum {
	ACFF_NONE,
	ACFF_MODULATE_RGB,
	ACFF_MODULATE_RGBA,
	ACFF_MODULATE_ALPHA
} acff_t;

typedef struct {
	genFunc_t func;

	float base;
	float amplitude;
	float phase;
	float frequency;
} waveForm_t;

#define TR_MAX_TEXMODS 4

typedef enum {
	TMOD_NONE,
	TMOD_TRANSFORM,
	TMOD_TURBULENT,
	TMOD_SCROLL,
	TMOD_SCALE,
	TMOD_STRETCH,
	TMOD_ROTATE,
	TMOD_ENTITY_TRANSLATE,
	TMOD_OFFSET = 9,
	TMOD_PARALLAX,
	TMOD_MACRO
} texMod_t;

typedef struct {
	deform_t deformation; // vertex coordinate modification type

	vec3_t     moveVector;
	waveForm_t deformationWave;
	float      deformationSpread;

	float bulgeWidth;
	float bulgeHeight;
	float bulgeSpeed;
} deformStage_t;

typedef struct {
	texMod_t type;

	// used for TMOD_TURBULENT and TMOD_STRETCH
	waveForm_t wave;

	// used for TMOD_TRANSFORM
	float matrix[2][2]; // s' = s * m[0][0] + t * m[1][0] + trans[0]
	float translate[2]; // t' = s * m[0][1] + t * m[0][1] + trans[1]

	// used for TMOD_SCALE
	float scale[2]; // s *= scale[0]
					// t *= scale[1]

	float rate[2];

	// used for TMOD_SCROLL
	float scroll[2]; // s' = s + scroll[0] * time
					 // t' = t + scroll[1] * time

	// + = clockwise
	// - = counterclockwise
	float rotateSpeed;

} texModInfo_t;

#define	MAX_IMAGE_ANIMATIONS	64

typedef struct {
	struct image_s *image[MAX_IMAGE_ANIMATIONS];
	int             numImageAnimations;
	float           imageAnimationSpeed;

	texCoordGen_t tcGen;
	vec3_t        tcGenVectors[2];

	int           numTexMods;
	texModInfo_t *texMods;

	qboolean isLightmap;
	qboolean vertexLightmap;
	qboolean frameFromEntity;
	byte     flags;
} textureBundle_t;

#define NUM_TEXTURE_BUNDLES 2

#define BUNDLE_ANIMATE_ONCE		1

#define MTENV_MODULATE			1
#define MTENV_ADD				2
#define MTENV_MASK				3

#define SHADER_ANIMMAP			1

#define FOGPASS_FOG_ALPHA		2
#define FOGPASS_GLFOG_ALPHA		4

typedef struct {
	qboolean active;
	int      useAlphaFog;

	textureBundle_t bundle[NUM_TEXTURE_BUNDLES];

	int multitextureEnv;

	waveForm_t rgbWave;
	colorGen_t rgbGen;

	waveForm_t alphaWave;
	alphaGen_t alphaGen;

	unsigned stateBits; // GLS_xxxx mask

	acff_t adjustColorsForFog;

	int      fogStageInitialized;
	qboolean isDetail;
	qboolean noMipMaps; // for console fonts, 2D elements, etc.
	qboolean noPicMip;  // for images that must always be full resolution
	qboolean force32bit;
	float    alphaMin;
	float    alphaMax;
	vec3_t   specOrigin;
	byte     constantColor[4];
	byte     staticColor[4];
} shaderStage_t;

#define LIGHTMAP_2D			-4		// shader is for 2D rendering
#define LIGHTMAP_BY_VERTEX	-3		// pre-lit triangle models
#define LIGHTMAP_WHITEIMAGE	-2
#define	LIGHTMAP_NONE		-1

typedef enum {
	CT_FRONT_SIDED,
	CT_BACK_SIDED,
	CT_TWO_SIDED
} cullType_t;

typedef enum {
	SS_BAD,
	SS_PORTAL, // mirrors, portals, viewscreens
	SS_PORTALSKY,
	SS_ENVIRONMENT, // sky box
	SS_OPAQUE,      // opaque

	SS_DECAL,       // scorch marks, etc.
	SS_SEE_THROUGH, // ladders, grates, grills that may have small blended edges
					// in addition to alpha test
	SS_BANNER,

	SS_FOG,

	SS_UNDERWATER, // for items that should be drawn in front of the water plane

	SS_BLEND0, // regular transparency and filters
	SS_BLEND1, // generally only used for additive type effects
	SS_BLEND2,
	SS_BLEND3,

	SS_BLEND6,
	SS_STENCIL_SHADOW,
	SS_ALMOST_NEAREST, // gun smoke puffs

	SS_NEAREST // blood blobs
} shaderSort_t;

typedef struct {
	float           cloudHeight;
	struct image_s *outerbox[6], *innerbox[6];
} skyParms_t;

typedef enum {
	SPRITE_PARALLEL,
	SPRITE_PARALLEL_ORIENTED,
	SPRITE_ORIENTED,
	SPRITE_PARALLEL_UPRIGHT
} spriteType_t;

typedef struct {
	spriteType_t type;
	float        scale;
} spriteParms_t;

typedef struct {
	vec3_t     color;
	float      depthForOpaque;
	waveForm_t fogGen;
} fogParms_t;

typedef struct shader_s {
	char name[MAX_QPATH]; // game path, including extension
	int  lightmapIndex;   // for a shader to match, both name and lightmapIndex must match

	int index;       // this shader == tr.shaders[index]
	int sortedIndex; // this shader == tr.sortedShaders[sortedIndex]

	float sort; // lower numbered shaders draw before higher numbered

	qboolean defaultShader; // we want to return index 0 if the shader failed to
							// load for some reason, but R_FindShader should
							// still keep a name allocated for it, so if
							// something calls RE_RegisterShader again with
							// the same name, we don't try looking for it again

	qboolean explicitlyDefined; // found in a .shader file

	int surfaceFlags; // if explicitlyDefined, this will have SURF_* flags
	int contentFlags;

	qboolean entityMergable; // merge across entites optimizable (smoke, blood)

	qboolean      isSky;
	skyParms_t    sky;
	spriteParms_t sprite;
	qboolean      isPortalSky;
	float         subdivisions;
	float         portalRange; // distance to fog out at

	int        reserved;
	cullType_t cullType;      // CT_FRONT_SIDED, CT_BACK_SIDED, or CT_TWO_SIDED
	qboolean   polygonOffset; // set for decals and other items that must be offset

	qboolean needsNormal; // not all shaders will need all data to be gathered
	qboolean needsST1;
	qboolean needsST2;
	qboolean needsColor;

	fogParms_t fogParms;

	int           numDeforms;
	deformStage_t deforms[MAX_SHADER_DEFORMS];

	int            numUnfoggedPasses;
	shaderStage_t *stages[MAX_SHADER_STAGES];
	int            numFogPasses;
	shaderStage_t *fogStages[MAX_SHADER_STAGES];
	int            numNoGlFogPasses;
	shaderStage_t *noGlFogStages[MAX_SHADER_STAGES];
	int            needsLighting;
	int            useGLFog;
	int            fogPassFlags;
	int            flags;

	void ( *optimalStageIteratorFunc )( void );

	struct shader_s *next;
} shader_t;

#define	MAX_SHADERS				1024

#define	MAX_LIGHTMAPS			256

#define	MAX_DRAWSURFS			0x10000
#define	DRAWSURF_MASK			(MAX_DRAWSURFS-1)

#define	QSORT_SHADERNUM_SHIFT	22
#define	QSORT_FOGNUM_SHIFT		3
#define	QSORT_ENTITYNUM_SHIFT	12

extern int gl_filter_min, gl_filter_max;

typedef struct image_s {
	char   imgName[MAX_QPATH];        // game path, including extension
	int    width, height;             // source image
	int    uploadWidth, uploadHeight; // after power of two and picmip but not including clamp to MAX_TEXTURE_SIZE
	GLuint texnum;                    // gl texture binding
	int    frameUsed;                 // for texture usage in frame statistics

	int internalFormat;
	int TMU; // only needed for voodoo2

	qboolean mipmap;
	int      lightmapD;
	qboolean allowPicmip;
	int      force32bit;
	int      wrapClampMode;
	int      r_sequence;
	int      useCount;

	struct image_s *next;
} image_t;

#define	MAX_DRAWIMAGES			1536

// the renderer front end should never modify glstate_t
typedef struct {
	int           currenttextures[2];
	int           currenttmu;
	qboolean      finishCalled;
	int           texEnv[2];
	int           faceCulling;
	int           texEnvCombine;
	int           multitextureEnv;
	unsigned long glStateBits;
	int           forcedStateBits;
	int           supersample;
	GLuint        supersampleFramebuffer;
} glstate_t;

/*
==============================================================================

SURFACES

==============================================================================
*/

// any changes in surfaceType must be mirrored in rb_surfaceTable[]
typedef enum {
	SF_BAD,
	SF_SKIP, // ignore
	SF_FACE,
	SF_GRID,
	SF_TRIANGLES,
	SF_POLY,
	SF_MD3,
	SF_MD4,
	SF_FLARE,
	SF_ENTITY, // beams, rails, lightning, etc that can be determined by entity
	SF_DISPLAY_LIST,
	SF_TIKI_MESH,
	SF_SKEL_MESH,
	SF_SWIPE,
	SF_SPRITE,

	SF_NUM_SURFACE_TYPES
} surfaceType_t;

typedef struct drawSurf_s {
	unsigned sort; // bit combination for fast compares
	void    *surface;
} drawSurf_t;

#define	MAX_FACE_POINTS		64

#define	MAX_PATCH_SIZE		32			// max dimensions of a patch mesh in map file
#define	MAX_GRID_SIZE		65			// max dimensions of a grid mesh in memory

// when cgame directly specifies a polygon, it becomes a srfPoly_t
// as soon as it is called
typedef struct srfPoly_s {
	surfaceType_t surfaceType;
	qhandle_t     hShader;
	int           fogIndex;
	int           numVerts;
	polyVert_t   *verts;
	int           renderfx;
} srfPoly_t;

typedef struct srfDisplayList_s {
	surfaceType_t surfaceType;
	int           listNum;
} srfDisplayList_t;

typedef struct srfFlare_s {
	surfaceType_t surfaceType;
	vec3_t        origin;
	vec3_t        normal;
	vec3_t        color;
} srfFlare_t;

typedef struct srfGridMesh_s {
	surfaceType_t surfaceType;

	// dynamic lighting information
	int dlightBits[SMP_FRAMES];

	// culling information
	vec3_t meshBounds[2];
	vec3_t localOrigin;
	float  meshRadius;

	// lod information, which may be different
	// than the culling information to allow for
	// groups of curves that LOD as a unit
	vec3_t lodOrigin;
	float  lodRadius;
	int    lodFixed;
	int    lodStitched;

	// vertexes
	int        width;
	int        height;
	float     *widthLodError;
	float     *heightLodError;
	drawVert_t verts[1]; // variable sized
} srfGridMesh_t;

typedef struct {
	surfaceType_t  surfaceType;
	tikiSurface_t *surface;
	tikiSurface_t *oldSurface;
} tiki_tess_data_t;

#define	VERTEXSIZE	8
typedef struct {
	surfaceType_t surfaceType;
	cplane_t      plane;

#ifdef ALICE_VITA
	// Conservative coverage of this planar face, including every point.
	vec3_t bounds[2];
	unsigned vitaProjection;
#endif
	// dynamic lighting information
	int dlightBits[SMP_FRAMES];

	// triangle definitions (no normals at points)
	int   numPoints;
	int   numIndices;
	int   ofsIndices;
	float points[1][VERTEXSIZE]; // variable sized
								 // there is a variable length list of indices here also
} srfSurfaceFace_t;

typedef struct {
	surfaceType_t surfaceType;

	// dynamic lighting information
	int dlightBits[SMP_FRAMES];

	// culling information (FIXME: use this!)
	vec3_t bounds[2];
	vec3_t localOrigin;
	float  radius;

	// triangle definitions
	int  numIndexes;
	int *indexes;

	int         numVerts;
	drawVert_t *verts;
} srfTriangles_t;

typedef struct {
	int    x, y, width, height;
	float  fov_x, fov_y;
	vec3_t vieworg;
	vec3_t viewaxis[3]; // transformation matrix

	int time;    // time in milliseconds for shader effects and other time dependent rendering issues
	int rdflags; // RDF_NOWORLDMODEL, etc

	// 1 bits will prevent the associated area from rendering at all
	byte     areamask[MAX_MAP_AREA_BYTES];
	qboolean areamaskModified; // qtrue if areamask changed since last scene
	float    floatTime;        // tr.refdef.time / 1000.0

	// text messages for deform text shaders
	char text[MAX_RENDER_STRINGS][MAX_RENDER_STRING_LENGTH];

	int                   num_entities;
	struct trRefEntity_s *entities;
	int                   num_sprites;
	struct refSprite_s   *sprites;
	int                   num_dlights;
	struct dlight_s      *dlights;
	int                   numPolys;
	struct srfPoly_s     *polys;
	int                   numDrawSurfs;
	drawSurf_t           *drawSurfs;
	int                   numSpriteSurfs;
	drawSurf_t           *spriteSurfs;
	qboolean              sky_portal;
	float                 sky_alpha;
	vec3_t                sky_origin;
	vec3_t                sky_axis[3];
	int                   noDepthClear;
} trRefdef_t;

/*
==============================================================================

BRUSH MODELS

==============================================================================
*/

//
// in memory representation
//

#define	SIDE_FRONT	0
#define	SIDE_BACK	1
#define	SIDE_ON		2

typedef struct msurface_s {
	int              viewCount; // if == tr.viewCount, already added
	struct shader_s *shader;
	int              fogIndex;
	surfaceType_t   *data; // any of srf*_t
} msurface_t;

typedef struct spherel_t spherel_t;

#define CONTENTS_NODE		-1

typedef struct mnode_s {
	// common with leaf and node
	int             contents;   // -1 for nodes, to differentiate from leafs
#ifdef ALICE_VITA
	unsigned        visframe;   // one bit per cached set of visible leaves
#else
	int             visframe;   // node needs to be traversed if current
#endif
	vec3_t          mins, maxs; // for bounding box culling
	struct mnode_s *parent;

	// node specific
	cplane_t       *plane;
	struct mnode_s *children[2];

	// leaf specific
	int          cluster;
	int          area;
	spherel_t  **lights;
	int          numlights;
	msurface_t **firstmarksurface;
	int          nummarksurfaces;
} mnode_t;

typedef struct {
	vec3_t      bounds[2]; // for culling
	msurface_t *firstSurface;
	int         numSurfaces;
} bmodel_t;

struct spherel_t {
	vec3_t   origin;
	vec3_t   color;
	float    intensity;
	mnode_t *leaf;
	qboolean needs_trace;
	qboolean spot_light;
	float    spot_radiusbydistance;
	vec3_t   spot_dir;
	float    falloff;
	int      reference_count;
};

typedef struct {
	int    originalBrushNumber;
	vec3_t bounds[2];

	unsigned   colorInt; // in packed byte format
	float      tcScale;  // texture coordinate vector scales
	fogParms_t parms;

	// for clipping distance in fog when outside
	float    surface[4];
	qboolean hasSurface;
} fog_t;

#ifdef ALICE_VITA
enum { VITA_PVS_SLOTS = 32 };
typedef struct {
	int cluster, noVis;
	byte areas[MAX_MAP_AREA_BYTES];
} vitaPvsKey_t;
typedef struct {
	unsigned current, used;
	vitaPvsKey_t keys[VITA_PVS_SLOTS];
} vitaPvs_t;
#endif

typedef struct {
	char name[MAX_QPATH];     // ie: maps/tim_dm2.bsp
	char baseName[MAX_QPATH]; // ie: tim_dm2

	int dataSize;

	int        numShaders;
	dshader_t *shaders;

	bmodel_t *bmodels;

	int       numplanes;
	cplane_t *planes;

	int      numnodes; // includes leafs
	int      numDecisionNodes;
	mnode_t *nodes;
#ifdef ALICE_VITA
	vitaPvs_t pvs;
#endif

	int         numsurfaces;
	msurface_t *surfaces;

	int          nummarksurfaces;
	msurface_t **marksurfaces;

	int    numfogs;
	fog_t *fogs;

	vec3_t lightGridOrigin;
	vec3_t lightGridSize;
	vec3_t lightGridInverseSize;
	int    lightGridBounds[3];
	byte  *lightGridData;


	int         numClusters;
	int         clusterBytes;
	const byte *vis; // may be passed in by CM_LoadMap to save space

	byte *novis; // clusterBytes of 0xff
	char *entityString;
} world_t;

//======================================================================

typedef struct dlight_s {
	vec3_t origin;
	vec3_t color; // range from 0.0 to 1.0, should be color normalized
	float  radius;
	int    type;
	vec3_t transformed; // origin in local coordinate system
} dlight_t;

typedef struct orientationr_s {
	vec3_t origin;     // in world coordinates
	vec3_t axis[3];    // orientation in world
	vec3_t viewOrigin; // viewParms->or.origin in local coordinates
	float  modelMatrix[16];
} orientationr_t;

typedef struct viewParms_s {
	orientationr_t or;
	orientationr_t world;
	vec3_t         pvsOrigin;     // may be different than or.origin for portals
	qboolean       isPortal;      // true if this view is through a portal
	qboolean       isMirror;      // the portal is a mirror, invert the face culling
	int            frameSceneNum; // copied from tr.frameSceneNum
	int            frameCount;    // copied from tr.frameCount
	cplane_t       portalPlane;   // clip anything behind this if mirroring
	int            viewportX, viewportY, viewportWidth, viewportHeight;
	float          fovX, fovY;
	float          projectionMatrix[16];
	cplane_t       frustum[5];
	vec3_t         visBounds[2];
	float          zFar;
	float          farplane_drawDistance;
	float          farplane_invDistance;
	fog_t          farplane_fog;
	int            farplane_glFog;
	int            extraFrustumPlanes;
	float          farplane_distance;
	vec3_t         farplane_color;
	qboolean       farplane_cull;
} viewParms_t;

// skins allow models to be retextured without modifying the model file
typedef struct {
	char      name[MAX_QPATH];
	shader_t *shader;
} skinSurface_t;

typedef struct skin_s {
	char           name[MAX_QPATH]; // game path, including extension
	int            numSurfaces;
	skinSurface_t *surfaces[MD3_MAX_SURFACES];
} skin_t;

#define	MAX_SKINS				1024

typedef struct trRefEntity_s {
	refEntity_t e;

	float axisLength; // compensate for non-normalized axis

	qboolean needDlights; // true for bmodels that touch a dlight
	qboolean lightingCalculated;
	vec3_t   lightDir;        // normalized direction towards light
	vec3_t   ambientLight;    // color normalized to 0-255
	int      ambientLightInt; // 32 bit rgba packed
	vec3_t   directedLight;
	float    lodpercentage;
	float    portal_lodpercentage;
	vec3_t   lightDirs[8];
	vec3_t   lightColors[8];
	int      numLights;
} trRefEntity_t;

typedef struct {
	int c_sphere_cull_patch_in, c_sphere_cull_patch_clip, c_sphere_cull_patch_out;
	int c_box_cull_patch_in, c_box_cull_patch_clip, c_box_cull_patch_out;
	int c_sphere_cull_md3_in, c_sphere_cull_md3_clip, c_sphere_cull_md3_out;
	int c_box_cull_md3_in, c_box_cull_md3_clip, c_box_cull_md3_out;

	int c_leafs;
	int c_dlightSurfaces;
	int c_dlightSurfacesCulled;
	int c_realDlightMaps;
	int c_realDlightTexels;
} frontEndCounters_t;

typedef enum {
	MOD_BAD,
	MOD_BRUSH,
	MOD_MESH,
	MOD_MD4,
	MOD_TIKI = 5,
	MOD_SPRITE
} modtype_t;

typedef struct {
	float     width;
	float     height;
	float     origin_x;
	float     origin_y;
	float     scale;
	shader_t *shader;
} sprite_t;

#define	MAX_MOD_KNOWN	700

typedef struct model_s {
	char         name[MAX_QPATH];
	modtype_t    type;
	int          index;
	int          dataSize;          // just for listing purposes
	bmodel_t    *bmodel;            // only if type == MOD_BRUSH
	md3Header_t *md3[MD3_MAX_LODS]; // only if type == MOD_MESH
	md4Header_t *md4;               // only if type == MOD_MD4
	int          tikiHandle;
	sprite_t    *sprite;
	int          numLods;
	int          r_sequence;
} model_t;

typedef struct {
	int   c_surfaces, c_shaders, c_vertexes, c_indexes, c_totalIndexes;
	int   c_sphereLights;
	float c_overDraw;

	int c_dlightVertexes;
	int c_dlightIndexes;
	int c_flareAdds;
	int c_flareTests;
	int c_flareRenders;
} backEndCounters_t;

typedef struct {
	vec3_t transformed;
	int    index;
} sphere_dlight_t;

typedef struct {
	int               smpFrame;
	trRefdef_t        refdef;
	viewParms_t       viewParms;
	orientationr_t    or;
	backEndCounters_t pc;
	qboolean          isHyperspace;
	trRefEntity_t    *currentEntity;
	qboolean          skyRenderedThisView; // flag for drawing sun
	vec3_t            sphereAmbient[6];
	vec3_t            sphereLocalOrigin;
	vec3_t            sphereOrigin;
	float             sphereRadius;
	mnode_t          *sphereLeafs[4];
	int               reserved;
	int               numSphereLights;
	sphere_dlight_t   sphereDlights[MAX_DLIGHTS];
	int               numSphereDlights;
	int               sphereExactDlights;
	void ( *sphereLightFunc )( unsigned char *colors );
	int               streamStartVertex;
	qboolean          projection2D; // if qtrue, drawstretchpic doesn't need to change modes
#ifdef ALICE_VITA
	VitaScissor2D     scissor2D;
#endif
	byte              color2D[4];
	qboolean          vertexes2D; // shader needs to be finished
	trRefEntity_t     entity2D;   // currentEntity will point at this when doing 2D rendering
	int               backEndMsec;
#ifdef ALICE_VITA
	qboolean          skyPortalRendered;
	qboolean          portalRendered;
	qboolean          skyRendering;
	int               frameCount;
	int               cmNoCurves;
	int               lensFirst;
	int               lensCount;
#endif
} backEndState_t;

typedef struct {
	qboolean registered; // cleared at shutdown, set at beginRegistration

	int visCount;   // incremented every time a new vis cluster is entered
	int frameCount; // incremented every frame
	int sceneCount; // incremented every scene
	int viewCount;  // incremented every view (twice a scene if portaled)
					// and every R_MarkFragments call
	int      smpFrame;      // toggles from 0 to 1 every endFrame
	int      frameSceneNum; // zeroed at RE_BeginFrame
	qboolean worldMapLoaded;
	world_t *world;

	const byte *externalVisData; // from RE_SetWorldVisData, shared with CM_Load

	image_t  *defaultImage;
	image_t  *scratchImage;
	image_t  *fogImage;
	image_t  *farplaneFogImage;
	image_t  *dlightImage; // inverse-quare highlight for projective adding
	image_t  *flareImage;
	image_t  *whiteImage;         // full of 0xff
	image_t  *identityLightImage; // full of tr.identityLightByte
	shader_t *defaultShader;
	shader_t *shadowShader;
	shader_t *projectionShadowShader;

	shader_t          *flareShader;
	shader_t          *sunShader;
	int                numLightmaps;
	image_t           *lightmaps[MAX_LIGHTMAPS];
	trRefEntity_t     *currentEntity;
	trRefEntity_t      worldEntity; // point currentEntity at this when rendering world
	int                currentEntityNum;
	int                currentSpriteNum;
	int                shiftedEntityNum; // currentEntityNum << QSORT_ENTITYNUM_SHIFT
	model_t           *currentModel;
	viewParms_t        viewParms;
	float              identityLight;     // 1.0 / ( 1 << overbrightBits )
	int                identityLightByte; // identityLight * 255
	int                overbrightBits;    // r_overbrightBits->integer, but set to 0 if no hw gamma
	qboolean           lightScaleTextures;
	orientationr_t     or; // for current entity
	mnode_t           *currentLeaf;
	int                skyRendering;
	struct msurface_s *skySurfs[32];
	int                numSkySurfs;
	int                spare[3];
	vec3_t             skyMins;
	vec3_t             skyMaxs;
	qboolean           skyPortalRendered;
	qboolean           portalRendered;
	trRefdef_t         refdef;
	int                viewCluster;
	vec3_t             sunLight; // from the sky shader for this level
	vec3_t             sunDirection;
	frontEndCounters_t pc;
	int                frontEndMsec; // not in pc due to clearing issue
#ifdef ALICE_VITA
	int                renderTime;
#endif

	//
	// put large tables at the end, so most elements will be
	// within the +/32K indexed range on risc processors
	//
	model_t models[MAX_MOD_KNOWN];
	int     numModels;
	int     numImages;
	image_t images[MAX_DRAWIMAGES];

	// shader indexes from other modules will be looked up in tr.shaders[]
	// shader indexes from drawsurfs will be looked up in sortedShaders[]
	// lower indexed sortedShaders must be rendered first (opaque surfaces before translucent)
	int       numShaders;
	shader_t *shaders[MAX_SHADERS];
	shader_t *sortedShaders[MAX_SHADERS];

	int       numSkins;
	skin_t   *skins[MAX_SKINS];
	float     sinTable[FUNCTABLE_SIZE];
	float     squareTable[FUNCTABLE_SIZE];
	float     triangleTable[FUNCTABLE_SIZE];
	float     sawToothTable[FUNCTABLE_SIZE];
	float     inverseSawToothTable[FUNCTABLE_SIZE];
	float     fogTable[FOG_TABLE_SIZE];
	spherel_t sLights[MAX_MAP_SPHERE_LIGHTS];
	int       numSLights;
	int       initTime;
	int       spare2;
} trGlobals_t;

extern backEndState_t backEnd;
extern trGlobals_t    tr;
extern glconfig_t     glConfig; // outside of TR since it shouldn't be cleared during ref re-init
extern glstate_t      glState;  // outside of TR since it shouldn't be cleared during ref re-init

//
// cvars
//
extern cvar_t *r_flareSize;
extern cvar_t *r_flareFade;

extern cvar_t *r_railWidth;
extern cvar_t *r_railCoreWidth;
extern cvar_t *r_railSegmentLength;

extern cvar_t *r_ignore; // used for debugging anything
extern cvar_t *r_verbose;        // used for verbose debug spew
extern cvar_t *r_ignoreFastPath; // allows us to ignore our Tess fast paths

extern cvar_t *r_znear; // near Z clip plane

extern cvar_t *r_stencilbits; // number of desired stencil bits
extern cvar_t *r_depthbits;   // number of desired depth bits
extern cvar_t *r_multisamples;
extern cvar_t *r_supersample;
extern cvar_t *r_colorbits;
extern cvar_t *r_stereo;      // desired pixelformat stereo flag
extern cvar_t *r_texturebits; // number of desired texture bits
							  // 0 = use framebuffer depth
							  // 16 = use 16-bit textures
							  // 32 = use 32-bit textures
							  // all else = error

extern cvar_t *r_measureOverdraw; // enables stencil buffer overdraw measurement

extern cvar_t *r_lodbias; // push/pull LOD transitions
extern cvar_t *r_lodscale;

extern cvar_t *r_primitives; // "0" = based on compiled vertex array existance
							 // "1" = glDrawElemet tristrips
							 // "2" = glDrawElements triangles
							 // "-1" = no drawing

extern cvar_t *r_fastsky;      // controls whether sky should be cleared or drawn
extern cvar_t *r_drawSun;      // controls drawing of sun quad
extern cvar_t *r_dynamiclight; // dynamic lights enabled/disabled
extern cvar_t *r_dlightBacks;

extern cvar_t *r_norefresh;      // bypasses the ref rendering
extern cvar_t *r_drawentities;   // disable/enable entity rendering
extern cvar_t *r_drawworld;      // disable/enable world rendering
extern cvar_t *r_speeds;         // various levels of information display
extern cvar_t *r_detailTextures; // enables/disables detail texturing stages
extern cvar_t *r_novis;          // disable/enable usage of PVS
extern cvar_t *r_nocull;
extern cvar_t *r_facePlaneCull; // enables culling of planar surfaces with back side test
extern cvar_t *r_nocurves;
extern cvar_t *r_showcluster;

extern cvar_t *r_mode; // video mode
extern cvar_t *r_fullscreen;
extern cvar_t *r_noborder;
extern cvar_t *r_gamma;
extern cvar_t *r_displayRefresh; // optional display refresh option
extern cvar_t *r_ignorehwgamma;  // overrides hardware gamma capabilities

extern cvar_t *r_allowExtensions;         // global enable/disable of OpenGL extensions
extern cvar_t *r_ext_compressed_textures; // these control use of specific extensions
extern cvar_t *r_ext_gamma_control;
extern cvar_t *r_ext_multitexture;
extern cvar_t *r_ext_compiled_vertex_array;
extern cvar_t *r_ext_texture_env_add;

extern cvar_t *r_nobind;       // turns off binding to appropriate textures
extern cvar_t *r_singleShader; // make most world faces use default shader
extern cvar_t *r_roundImagesDown;
extern cvar_t *r_colorMipLevels; // development aid to see texture mip usage
extern cvar_t *r_picmip;         // controls picmip values
extern cvar_t *r_finish;
extern cvar_t *r_drawBuffer;
extern cvar_t *r_glDriver;
extern cvar_t *r_swapInterval;
extern cvar_t *r_textureMode;
extern cvar_t *r_textureAnisotropy;
extern cvar_t *r_offsetFactor;
extern cvar_t *r_offsetUnits;

extern cvar_t *r_fullbright;  // avoid lightmap pass
extern cvar_t *r_lightmap;    // render lightmaps only
extern cvar_t *r_vertexLight; // vertex lighting mode for better performance

extern cvar_t *r_logFile;     // number of frames to emit GL logs
extern cvar_t *r_showtris;    // enables wireframe rendering of the world
extern cvar_t *r_showsky;     // forces sky in front of all surfaces
extern cvar_t *r_shownormals; // draws wireframe normals
extern cvar_t *r_clear;       // force screen clear every frame

extern cvar_t *r_shadows; // controls shadows: 0 = none, 1 = blur, 2 = stencil, 3 = black planar projection
extern cvar_t *r_flares;  // light flares

extern cvar_t *r_intensity;

extern cvar_t *r_lockpvs;
extern cvar_t *r_noportals;
extern cvar_t *r_portalOnly;

extern cvar_t *r_subdivisions;
extern cvar_t *r_lodCurveError;
extern cvar_t *r_smp;
extern cvar_t *r_showSmp;
extern cvar_t *r_skipBackEnd;

extern cvar_t *r_ignoreGLErrors;

extern cvar_t *r_overBrightBits;
extern cvar_t *r_mapOverBrightBits;

extern cvar_t *r_debugSurface;
extern cvar_t *r_simpleMipMaps;

extern cvar_t *r_showImages;
extern cvar_t *r_debugSort;

extern cvar_t *r_printShaders;

extern cvar_t *r_lerpmodels;
extern cvar_t *r_showskel;
extern cvar_t *r_skelsubdivision;
extern cvar_t *r_toggle;
extern cvar_t *r_shaderlod;
extern cvar_t *r_numdebuglines;
extern cvar_t *r_useglfog;
extern cvar_t *r_light_lines;
extern cvar_t *r_light_sun_line;
extern cvar_t *r_light_emphasize;
extern cvar_t *r_light_emphasizePercent;
extern cvar_t *r_light_nolight;
extern cvar_t *r_sunflare;
extern cvar_t *r_sunflare_inportalsky;
extern cvar_t *r_place_sunflare;
extern cvar_t *r_lightcoronasize;
extern cvar_t *r_ext_compressed_lightmaps;
extern cvar_t *r_ambientScale;
extern cvar_t *r_directedScale;
extern cvar_t *r_debugLight;
extern cvar_t *r_drawsprites;
extern cvar_t *r_stipplelines;
extern cvar_t *r_debuglines_depthmask;
extern cvar_t *r_farplane;
extern cvar_t *r_farplane_color;
extern cvar_t *r_farplane_nocull;
extern cvar_t *r_farplane_nofog;
extern cvar_t *r_farplane_pulse;
extern cvar_t *r_farplane_pulseFrequency;
extern cvar_t *r_showlod;
extern cvar_t *r_skyportal;
extern cvar_t *r_skyportal_origin;
extern cvar_t *r_ext_texture_env_combine;

//====================================================================

float R_NoiseGet4f( float x, float y, float z, float t );
void  R_NoiseInit( void );

void R_RenderView( viewParms_t *parms );

void  R_AddMD3Surfaces( trRefEntity_t *e );
void  R_AddTikiSurfaces( trRefEntity_t *ent );
float R_CalcLod( vec3_t origin, float radius, float lod_scale, float lod_bias );

void R_AddPolygonSurfaces( void );

void R_DecomposeSort( unsigned sort, int *entityNum, shader_t **shader,
	int *fogNum, int *dlightMap );

void     R_AddDrawSurf( surfaceType_t *surface, shader_t *shader, int fogIndex, int dlightMap );
void     R_DebugLine( vec3_t start, vec3_t end, float r, float g, float b, float alpha );
void     R_DrawDebugNumber( const vec3_t org, float number, float scale, float r, float g, float b, int precision );
void     R_SetupFrustum( void );
qboolean SurfIsOffscreen( surfaceType_t *surface, shader_t *shader, int entityNum );
void     R_RotateForViewer( void );

#define	CULL_IN		0		// completely unclipped
#define	CULL_CLIP	1		// clipped by one or more planes
#define	CULL_OUT	2		// completely outside the clipping planes
void R_LocalNormalToWorld( vec3_t local, vec3_t world );
void R_LocalPointToWorld( vec3_t local, vec3_t world );
int  R_CullLocalBox( vec3_t bounds[2] );
int  R_CullPointAndRadius( vec3_t origin, float radius );
int  R_CullLocalPointAndRadius( vec3_t origin, float radius );

void R_RotateForEntity( const trRefEntity_t *ent, const viewParms_t *viewParms, orientationr_t *ori );

/*
** GL wrapper/helper functions
*/
void GL_Bind( image_t *image );
void GL_SetDefaultState( void );
void GL_SelectTexture( int unit );
void GL_TextureMode( const char *string );
void GL_CheckErrors( void );
void GL_State( unsigned long stateVector );
void GL_TexEnv( int env );
void GL_Cull( int cullType );

#define GLS_SRCBLEND_ZERO						0x00000001
#define GLS_SRCBLEND_ONE						0x00000002
#define GLS_SRCBLEND_DST_COLOR					0x00000003
#define GLS_SRCBLEND_ONE_MINUS_DST_COLOR		0x00000004
#define GLS_SRCBLEND_SRC_ALPHA					0x00000005
#define GLS_SRCBLEND_ONE_MINUS_SRC_ALPHA		0x00000006
#define GLS_SRCBLEND_DST_ALPHA					0x00000007
#define GLS_SRCBLEND_ONE_MINUS_DST_ALPHA		0x00000008
#define GLS_SRCBLEND_ALPHA_SATURATE				0x00000009
#define GLS_SRCBLEND_BITS						0x0000000f

#define GLS_DSTBLEND_ZERO						0x00000010
#define GLS_DSTBLEND_ONE						0x00000020
#define GLS_DSTBLEND_SRC_COLOR					0x00000030
#define GLS_DSTBLEND_ONE_MINUS_SRC_COLOR		0x00000040
#define GLS_DSTBLEND_SRC_ALPHA					0x00000050
#define GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA		0x00000060
#define GLS_DSTBLEND_DST_ALPHA					0x00000070
#define GLS_DSTBLEND_ONE_MINUS_DST_ALPHA		0x00000080
#define GLS_DSTBLEND_BITS						0x000000f0

#define GLS_DEPTHMASK_TRUE						0x00000100

#define GLS_POLYMODE_LINE						0x00000200

#define GLS_DEPTHTEST_DISABLE					0x00000400
#define GLS_DEPTHFUNC_EQUAL						0x00000800
#define GLS_TEXTURE_CLAMP						0x00001000
#define GLS_TEXENV_COMBINE						0x00002000
#define GLS_TEXENV_COMBINE4						0x00004000
#define GLS_FOG									0x00008000
#define GLS_ATEST_REF_BITS						0x00ff0000
#define GLS_ATEST_FUNC_BITS						0x0f000000
#define GLS_ATEST_GT_0							0x10000000
#define GLS_ATEST_LT_80							0x20000000
#define GLS_ATEST_GE_80							0x40000000
#define GLS_ATEST_BITS							0x70000000

#define GLS_ATEST_REF_SHIFT						16
#define GLS_ATEST_FUNC_SHIFT					24
#define ATEST_FUNC_NONE							0
#define ATEST_FUNC_EQUAL						1
#define ATEST_FUNC_NOTEQUAL						2
#define ATEST_FUNC_GREATER						3
#define ATEST_FUNC_LESS							4
#define ATEST_FUNC_GEQUAL						5
#define ATEST_FUNC_LEQUAL						6

#define GLS_DEFAULT			GLS_DEPTHMASK_TRUE

void RE_StretchRaw( int x, int y, int w, int h, int cols, int rows, const byte *data );

void      RE_BeginRegistration( glconfig_t *glconfig );
void      RE_LoadWorldMap( const char *mapname );
void      RE_SetWorldVisData( const byte *vis );
qhandle_t RE_RegisterModel( const char *name );
qhandle_t RE_RegisterSkin( const char *name );
void      RE_Shutdown( qboolean destroyWindow );
void      RE_EndRegistration( void );

model_t *R_AllocModel( void );
void     R_ModelInit( void );
void     R_FreeModels( void );
model_t *R_GetModelByHandle( qhandle_t hModel );
void     R_ModelBounds( qhandle_t handle, vec3_t mins, vec3_t maxs );
void     R_Modellist_f( void );
void     R_LerpTag( orientation_t *tag, qhandle_t handle, int startFrame, int endFrame, float frac, const char *tagName );
float    R_ModelRadius( qhandle_t handle );
int      TIKI_GetHandle( qhandle_t handle );
void     TIKI_FlushAll( void );

void     R_Init( void );
image_t *R_FindImageFile( const char *name, qboolean mipmap, qboolean allowPicmip, int force32bit, int glWrapClampMode );
image_t *R_RefreshImageFile( const char *name, qboolean mipmap, qboolean allowPicmip, int force32bit, int glWrapClampMode );
void     R_FreeImage( image_t *image );

image_t *R_CreateImage( const char *name, const byte *pic, int width, int height, qboolean mipmap, qboolean allowPicmip, int force32bit, qboolean hasAlpha, int glWrapClampMode );
qboolean R_GetModeInfo( int *width, int *height, float *windowAspect, int mode );

void R_SetColorMappings( void );
void R_GammaCorrect( byte *buffer, int bufSize );

void R_ImageList_f( void );
void R_SkinList_f( void );
void R_ScreenShot_f( void );

void LoadGHOST( const char *name, byte **pic, int *width, int *height );
void R_SetGhostImage( const char *name, image_t *image );
void R_UpdateGhostTextures( void );

extern int r_sequencenumber;
extern int r_registration_active;
extern int pc_imageTime;

void    R_InitFogTable( void );
float   R_FogFactor( float s, float t );
void    R_InitImages( void );
void    R_DeleteTextures( void );
int     R_SumOfUsedImages( void );
void    R_FreeUnusedImages( void );
void    R_InitSkins( void );
skin_t *R_GetSkinByHandle( qhandle_t hSkin );

//
// tr_shader.c
//
qhandle_t RE_RegisterShader( const char *name );
qhandle_t RE_RegisterShaderNoMip( const char *name );
qhandle_t RE_RefreshShaderNoMip( const char *name );
qhandle_t RE_RefreshStaticShaderNoMip( const char *name, const char *newimage );

shader_t *R_FindShader( const char *name, int lightmapIndex, int mipRawImage, int picmip, int wrap );
shader_t *R_GetShaderByHandle( qhandle_t hShader );
void      R_StartupShaders( void );
void      R_ShutdownShaders( void );
void      R_ShaderList_f( void );
void      R_SetupShaders( void );

/*
====================================================================

IMPLEMENTATION SPECIFIC FUNCTIONS

====================================================================
*/

void     GLimp_Init( void );
void     GLimp_Shutdown( void );
void     GLimp_EndFrame( void );
qboolean GLimp_ChangeMode( int mode );
qboolean GLimp_ChangeFullscreen( qboolean fullscreen );

qboolean GLimp_SpawnRenderThread( void ( *function )( void ) );
void    *GLimp_RendererSleep( void );
void     GLimp_FrontEndSleep( void );
void     GLimp_WakeRenderer( void *data );
void     GLimp_Suspend( void );
void     GLimp_Resume( void );

void GLimp_LogComment( char *comment );

void GLimp_SetGamma( unsigned char red[256], unsigned char green[256], unsigned char blue[256] );

/*
====================================================================

TESSELATOR/SHADER DECLARATIONS

====================================================================
*/

typedef byte color4ub_t[4];

typedef struct stageVars {
	color4ub_t colors[SHADER_MAX_VERTEXES];
	vec2_t     texcoords[NUM_TEXTURE_BUNDLES][SHADER_MAX_VERTEXES];
} stageVars_t;

typedef struct shaderCommands_s {
	glIndex_t  indexes[SHADER_MAX_INDEXES];
	vec4_t     xyz[SHADER_MAX_VERTEXES];
	vec4_t     normal[SHADER_MAX_VERTEXES];
	vec2_t     texCoords[SHADER_MAX_VERTEXES][2];
	color4ub_t vertexColors[SHADER_MAX_VERTEXES];
	int        vertexDlightBits[SHADER_MAX_VERTEXES];

	stageVars_t svars;

	color4ub_t constantColor255[SHADER_MAX_VERTEXES];
	float      alphaFogDensities[SHADER_MAX_VERTEXES];
	int        numFarplaneFoggedVertexes;

	shader_t *shader;
	int       fogNum;
	int       dlightBits; // or together of all vertexDlightBits
	int       noDlights;
	int       numIndexes;
	int       numVertexes;
	int       numPasses;
	void ( *currentStageIteratorFunc )( void );
	shaderStage_t **xstages;
	byte            spriteFrame;
	int             noFarplaneFog;
	int             vertexColorValid;
} shaderCommands_t;

extern shaderCommands_t tess;

#ifdef ALICE_VITA
void RB_VitaJoinSkin( void );
void RB_VitaJoinFront( void );
void R_VitaWalkWorld( void );
void RB_VitaQueueWorld( void );
int RB_VitaFinishWorld( void );
void R_ViewSidePlanes( viewParms_t *view );
void R_ViewFarPlane( viewParms_t *view );
int RB_VitaActorIdle( void );
int RB_VitaQueueActor( void );
void RB_VitaFinishActor( void );
void R_VitaComputeActor( void );
void R_VitaPublishActor( void );
void R_VitaActorSlerp( float from[4], float to[4], float t, float res[4] );
void RB_VitaStopSkin( void );
#endif

void RB_BeginSurface( shader_t *shader, int fogNum );
void RB_EndSurface( void );
void RB_CheckOverflow( int verts, int indexes );
#define RB_CHECKOVERFLOW(v,i) if (tess.numVertexes + (v) >= SHADER_MAX_VERTEXES || tess.numIndexes + (i) >= SHADER_MAX_INDEXES ) {RB_CheckOverflow(v,i);}
extern void ( *rb_surfaceTable[SF_NUM_SURFACE_TYPES] )( void * );
#ifdef ALICE_VITA
int RB_VitaFaceRun( const drawSurf_t *draw, int count );
typedef struct { int pending, initialV, initialI; } vitaSuffix_t;
extern vitaSuffix_t rbVitaSuffix;
int RB_VitaWhiteBaseOnly( void );
void RB_VitaCopyPending( void );
void RB_VitaResolvePending( void );
#endif

void RB_StageIteratorGeneric( void );
#ifdef ALICE_VITA
void RB_StageIteratorVitaVertex( void );
extern void (*rbVitaDrawVertexStage)( void );
// Only non-NULL inside the pass loop for an immutable set of indexes.
extern const glIndex_t *rbVitaStageIndexes;
extern unsigned rbVitaStageVertices;
#endif
void RB_StageIteratorSky( void );
void RB_StageIteratorVertexLitTextureUnfogged( void );
void RB_StageIteratorLightmappedMultitextureUnfogged( void );
void RB_GLFogStageIteratorFunc( void );

void RB_AddQuadStamp( vec3_t origin, vec3_t left, vec3_t up, byte *color );
void RB_AddQuadStampExt( vec3_t origin, vec3_t left, vec3_t up, byte *color, float s1, float t1, float s2, float t2 );

void RB_ShowImages( int quiet );

void RB_StreamBegin( shader_t *shader, int fogNum );
void RB_StreamEnd( void );
void RB_StreamBeginDrawSurf( void );
void RB_StreamEndDrawSurf( void );
void RB_Color4f( float r, float g, float b, float a );
void RB_Texcoord2f( float s, float t );
void RB_Vertex2f( float x, float y );
void RB_Vertex3f( float x, float y, float z );
void RB_Vertex3fv( vec3_t v );
int  RE_GetShaderWidth( qhandle_t hShader );
int  RE_GetShaderHeight( qhandle_t hShader );

/*
============================================================

WORLD MAP

============================================================
*/

void     R_AddBrushModelSurfaces( trRefEntity_t *e );
void     R_AddWorldSurfaces( void );
mnode_t *R_PointInLeaf( const vec3_t p );

/*
============================================================

FLARES

============================================================
*/

void R_ClearFlares( void );

void RB_AddFlare( void *surface, int fogNum, vec3_t point, vec3_t color, vec3_t normal );
void RB_RenderFlares( void );
void R_DrawLensFlares( void );
void R_InitLensFlare( void );
void R_SetSunFlare( vec3_t pos );
void R_SunFlareInPortalSky( void );

/*
============================================================

LIGHTS

============================================================
*/

int R_DlightBmodel( bmodel_t *bmodel );
void R_SetupEntityLighting( const trRefdef_t *refdef, trRefEntity_t *ent, vec3_t lightOrigin );
void R_TransformDlights( int count, dlight_t *dl, orientationr_t *or );
void R_Sphere_InitLights( void );
void R_Sphere_SetupEntity( void );

/*
============================================================

SHADOWS

============================================================
*/

void RB_ShadowTessEnd( void );
void RB_ShadowFinish( void );
void RB_ProjectionShadowDeform( void );

/*
============================================================

SKIES

============================================================
*/

void R_BuildCloudData( shaderCommands_t *shader );
void R_InitSkyTexCoords( float cloudLayerHeight );
void RB_DrawSun( void );
void RB_ClipSkyPolygons( shaderCommands_t *shader );
void R_Sky_Init( void );
void R_Sky_Render( void );
void R_Sky_Reset( void );
void R_Sky_AddSurf( msurface_t *surf );

/*
============================================================

CURVE TESSELATION

============================================================
*/

srfGridMesh_t *R_SubdividePatchToGrid( int width, int height, float subdivisions, drawVert_t points[MAX_PATCH_SIZE * MAX_PATCH_SIZE] );
srfGridMesh_t *R_GridInsertColumn( srfGridMesh_t *grid, int column, int row, vec3_t point, float loderror );
srfGridMesh_t *R_GridInsertRow( srfGridMesh_t *grid, int row, int column, vec3_t point, float loderror );
void R_FreeSurfaceGridMesh( srfGridMesh_t *grid );

/*
============================================================

MARKERS, POLYGON PROJECTION ON WORLD POLYGONS

============================================================
*/

int R_MarkFragments( int numPoints, const vec3_t *points, const vec3_t projection, int maxPoints, vec3_t pointBuffer, int maxFragments, markFragment_t *fragmentBuffer );

/*
============================================================

SCENE GENERATION

============================================================
*/

void R_ToggleSmpFrame( void );

void         RE_ClearScene( void );
void         RE_AddRefEntityToScene( const refEntity_t *ent );
void         RE_AddRefSpriteToScene( const refEntity_t *ent );
void         RE_AddPolyToScene( qhandle_t hShader, int numVerts, const polyVert_t *verts, int renderfx );
void         RE_AddLightToScene( const vec3_t org, float intensity, float r, float g, float b, int type );
refEntity_t *RE_GetRenderEntity( int entityNumber );
void         RE_RenderScene( const refdef_t *fd );

/*
=============================================================

ANIMATED MODELS

=============================================================
*/

void R_AddAnimSurfaces( trRefEntity_t *ent );
void RB_SurfaceAnim( md4Surface_t *surfType );

skelHeader_t          *TIKI_GetSkel( int index );
void                  *TIKI_GetAnim( int index );
#ifdef ALICE_VITA
extern skelBoneCache_t TIKI_Skel_Bones[SMP_FRAMES][TIKI_BONE_CACHE];
extern int             TIKI_Skel_boneindex[SMP_FRAMES];
#else
extern skelBoneCache_t TIKI_Skel_Bones[];
extern int             TIKI_Skel_boneindex;
#endif

void R_GetBone( int bonenum, void *frame, skelBoneName_t *bp, float *dest );
void RB_TikiMesh( tiki_tess_data_t *tiki_tess );
void RB_SkelMesh( skelSurface_t *surf );

typedef struct refSprite_s {
	surfaceType_t surftype;
	qhandle_t     hModel;
	int           shaderNum;
	vec3_t        origin;
	float         scale;
	vec3_t        axis[3];
	byte          shaderRGBA[4];
	byte          frame;
	int           renderfx;
	float         shaderTime;
	int           fogNum;
} refSprite_t;

sprite_t *SPR_RegisterSprite( const char *name );
void      RB_DrawSprite( refSprite_t *spr );

/*
=============================================================
=============================================================
*/
void R_TransformModelToClip( const vec3_t src, const float *modelMatrix, const float *projectionMatrix,
	vec4_t eye, vec4_t dst );
void R_TransformClipToWindow( const vec4_t clip, const viewParms_t *view, vec4_t normalized, vec4_t window );

void RB_DeformTessGeometry( void );
void RB_CalcDeformWaveNormals( deformStage_t *ds );

void RB_CalcEnvironmentTexCoords( float *dstTexCoords );
void RB_CalcFogTexCoords( float *dstTexCoords );
void RB_CalcFarplaneFogTexCoords( float *dstTexCoords, int bundle );
void RB_CalcScrollTexCoords( const float scroll[2], float *dstTexCoords );
void RB_CalcRotateTexCoords( float rotSpeed, float *dstTexCoords );
void RB_CalcScaleTexCoords( const float scale[2], float *dstTexCoords );
void RB_CalcTurbulentTexCoords( const waveForm_t *wf, float *dstTexCoords );
void RB_CalcTransformTexCoords( const texModInfo_t *tmi, float *dstTexCoords );
void RB_CalcOffsetTexCoords( const float *offset, float *st );
void RB_CalcParallaxTexCoords( const float *rate, float *st );
void RB_CalcMacroTexCoords( const float *rate, float *st );
void RB_CalcModulateColorsByFog( unsigned char *dstColors );
void RB_CalcModulateAlphasByFog( unsigned char *dstColors );
void RB_CalcModulateRGBAsByFog( unsigned char *dstColors );
void RB_CalcModulateColorsByFog_Alpha( unsigned char *colors );
void RB_CalcModulateAlphasByFog_Alpha( unsigned char *colors );
void RB_CalcModulateRGBAsByFog_Alpha( unsigned char *colors );
void RB_CalcAlphaFogBlend( unsigned char *colors );
void RB_CalcAlphaFogDensities( void );
void RB_CalcWaveAlpha( const waveForm_t *wf, unsigned char *dstColors );
void RB_CalcWaveColor( const waveForm_t *wf, unsigned char *dstColors, unsigned char *constantColor );
void RB_CalcAlphaFromEntity( unsigned char *dstColors );
void RB_CalcAlphaFromOneMinusEntity( unsigned char *dstColors );
void RB_CalcAlphaFromConstant( unsigned char *dstColors, int constantAlpha );
void RB_CalcAlphaFromDot( unsigned char *colors, float alphaMin, float alphaMax );
void RB_CalcAlphaFromOneMinusDot( unsigned char *colors, float alphaMin, float alphaMax );
void RB_CalcStretchTexCoords( const waveForm_t *wf, float *texCoords );
void RB_CalcColorFromEntity( unsigned char *dstColors );
void RB_CalcColorFromOneMinusEntity( unsigned char *dstColors );
void RB_CalcColorFromConstant( unsigned char *dstColors, unsigned char *constantColor );
void RB_CalcSpecularAlpha( unsigned char *alphas, float alphaMax, vec3_t lightOrigin );
void RB_CalcDiffuseColor( unsigned char *colors );

/*
=============================================================

RENDERER BACK END FUNCTIONS

=============================================================
*/

void RB_RenderDrawSurfList( drawSurf_t *drawSurfs, int numDrawSurfs );
void RB_RenderSpriteSurfList( drawSurf_t *drawSurfs, int numDrawSurfs, int prepared );
void Set2DWindow( int x, int y, int w, int h, float left, float right, float bottom, float top, float n, float f );
void RB_RenderThread( void );
void RB_ExecuteRenderCommands( const void *data );
void RB_ResolveSupersample( void );

/*
=============================================================

RENDERER BACK END COMMAND QUEUE

=============================================================
*/

#define	MAX_RENDER_COMMANDS	0x40000

typedef struct {
	byte cmds[MAX_RENDER_COMMANDS];
	int  used;
} renderCommandList_t;

typedef struct {
	int commandId;
	int buffer;
#ifdef ALICE_VITA
	int      paced;
	unsigned start_us;
	unsigned idle_us;
	uint64_t frame_start;
#endif
} drawBufferCommand_t;

typedef struct {
	int commandId;
#ifdef ALICE_VITA
	int      paced;
	unsigned start_us;
	unsigned idle_us;
	uint64_t frame_start;
#endif
} swapBuffersCommand_t;

typedef struct {
	int         commandId;
	trRefdef_t  refdef;
	viewParms_t viewParms;
	drawSurf_t *drawSurfs;
	int         numDrawSurfs;
#ifdef ALICE_VITA
	qboolean    skyPortalRendered;
	qboolean    portalRendered;
	qboolean    skyRendering;
	int         frameCount;
	int         cmNoCurves;
	int         lensFirst;
	int         lensCount;
#endif
} drawSurfsCommand_t;

#ifdef ALICE_VITA
typedef struct {
	shader_t *shader;
	float     rgba[4];
	float     x0, y0, x1, y1;
	qboolean  textured;
} vitaLensQuad_t;
enum { VITA_MAX_LENS_QUADS = 256 };

typedef struct {
	int  commandId;
	byte color[4];
} setColorCommand_t;

typedef struct {
	int   commandId;
	int   x, y, w, h;
	float left, right, bottom, top, n, f;
} set2DWindowCommand_t;

typedef struct {
	int       commandId;
	float     x, y, w, h;
	float     s1, t1, s2, t2;
	shader_t *shader;
} stretchPicCommand_t;

typedef struct {
	int       commandId;
	float     x, y, w, h;
	int       offsetX, offsetY;
	shader_t *shader;
} tilePicCommand_t;

typedef struct {
	int   commandId;
	float x, y, w, h;
} boxCommand_t;

typedef struct {
	int commandId;
	int x, y, w, h;
} scissorCommand_t;

typedef struct {
	int commandId;
	int time;
} setRenderTimeCommand_t;

typedef struct {
	int           commandId;
	fontheader_t *font;
	shader_t     *shader;
	float         x, y, angle, hspacing, vspacing, scalex, scaley;
	float         heightScale, generalScale, fontZ;
	int           maxlen, len;
	int           paddedBytes;
	// Null-terminated text follows inline.
} drawStringCommand_t;

void R_PrepareLensFlares( int *first, int *count );
void RB_DrawPreparedLensFlares( int first, int count );
void RB_ExecuteSetColor( const byte color[4] );
void RB_ExecuteSet2DWindow( int x, int y, int w, int h, float left, float right, float bottom, float top, float n, float f );
void RB_ExecuteStretchPic( float x, float y, float w, float h, float s1, float t1, float s2, float t2, shader_t *shader );
void RB_ExecuteTilePic( float x, float y, float w, float h, int offsetX, int offsetY, shader_t *shader );
void RB_ExecuteDrawBox( float x, float y, float w, float h );
void RB_ExecuteAddBox( float x, float y, float w, float h );
void RB_ExecuteScissor( int x, int y, int w, int h );
void RB_ExecuteDrawString( const drawStringCommand_t *cmd, const char *text );
void GLimp_TakeFramePace( int *paced, unsigned *start_us, unsigned *idle_us, uint64_t *frame_start );
void GLimp_ApplyFramePace( int paced, unsigned start_us, unsigned idle_us, uint64_t frame_start );
int  CM_VitaReadLightMode( void );
#endif

#ifdef ALICE_VITA
enum { VITA_SPRITE_LIMIT = 1024 };
void RB_VitaQueueSkin( const drawSurf_t *surfs, int n, const drawSurfsCommand_t *sprites );
int RB_VitaSpriteCount( const void *cmd );
int RB_VitaBeginLightPrep( void );
void RB_VitaOfferLights( const trRefEntity_t *ent );
int RB_VitaTraceLights( unsigned index );
void RB_VitaProjectSprites( const drawSurfsCommand_t *cmd, int first, int end );
int RB_VitaEmitSprite( refSprite_t *spr, int index );
#endif

typedef enum {
	RC_END_OF_LIST,
	RC_DRAW_SURFS,
	RC_DRAW_SPRITE_SURFS,
	RC_DRAW_BUFFER,
	RC_SWAP_BUFFERS
#ifdef ALICE_VITA
	,
	RC_SET_COLOR,
	RC_SET_2D_WINDOW,
	RC_STRETCH_PIC,
	RC_TILE_PIC,
	RC_DRAW_BOX,
	RC_ADD_BOX,
	RC_SCISSOR,
	RC_DRAW_STRING,
	RC_SET_RENDER_TIME
#endif
} renderCommand_t;

// these are sort of arbitrary limits.
// the limits apply to the sum of all scenes in a frame --
// the main view, all the 3D icons, etc
#define	MAX_POLYS		768
#define	MAX_POLYVERTS	3072

// all of the information needed by the back end must be
// contained in a backEndData_t.  This entire structure is
// duplicated so the front and back end can run in parallel
// on an SMP machine
typedef struct {
	drawSurf_t          drawSurfs[MAX_DRAWSURFS];
	drawSurf_t          spriteSurfs[MAX_DRAWSURFS];
	dlight_t            dlights[MAX_DLIGHTS];
	trRefEntity_t       entities[MAX_ENTITIES];
	srfPoly_t           polys[MAX_POLYS];
	polyVert_t          polyVerts[MAX_POLYVERTS];
	refSprite_t         sprites[MAX_SPRITES];
#ifdef ALICE_VITA
	vitaLensQuad_t      lensQuads[VITA_MAX_LENS_QUADS];
	int                 numLensQuads;
#endif
	renderCommandList_t commands;
} backEndData_t;

extern backEndData_t *backEndData[SMP_FRAMES]; // the second one may not be allocated

extern volatile renderCommandList_t *renderCommandList;

extern volatile qboolean renderThreadActive;

void *R_GetCommandBuffer( int bytes );
void R_InitCommandBuffers( void );
void R_ShutdownCommandBuffers( void );

void R_SyncRenderThread( void );

void R_AddDrawSurfCmd( drawSurf_t *drawSurfs, int numDrawSurfs );
void R_AddSpriteSurfCmd( drawSurf_t *drawSurfs, int numDrawSurfs );

void Draw_SetColor( const float *rgba );
void SetFull2DWindow( qboolean bEnable );
void Draw_StretchPic( float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t hShader );
void Draw_TilePic( float x, float y, float w, float h, qhandle_t hShader );
void Draw_TilePicOffset( float x, float y, float w, float h, qhandle_t hShader, int offsetX, int offsetY );
void DrawBox( float x, float y, float w, float h );
void AddBox( float x, float y, float w, float h );
void RE_Scissor( int x, int y, int width, int height );
void DrawLineLoop( const vec2_t *points, int count, int stipple_factor, int stipple_mask );
void RE_BeginFrame( stereoFrame_t stereoFrame );
void RE_EndFrame( int *frontEndMsec, int *backEndMsec );
void R_SavePerformanceCounters( void );

float         R_GetFontHeight( fontheader_t *font );
void          R_DrawString( fontheader_t *font, const char *text, float x, float y, float angle, float hspacing, float vspacing, float scalex, float scaley, int maxlen );
float         R_GetFontStringWidth( fontheader_t *font, const char *s );
fontheader_t *R_LoadFont( const char *name );

#define MAX_SWIPE_POINTS	1024

typedef struct
{
	vec3_t points[2];
	float  time;
} rswipepoint_t;

typedef struct
{
	int           surfaceType;
	float         life;
	float         thistime;
	int           lastTime;
	qhandle_t     shader;
	int           numpoints;
	rswipepoint_t points[MAX_SWIPE_POINTS];
} rendswipe_t;

void RE_SwipeBegin( float thistime, float life, qhandle_t shader );
void RE_SwipePoint( vec3_t point1, vec3_t point2, float time );
void RE_SwipeEnd( void );
void R_AddSwipeSurfaces( void );
void RB_DrawSwipeSurface( rendswipe_t *pswipe );

void ParseSurfaceParm( char *token, int *flags, int *contents );

extern refimport_t ri;

#ifdef __cplusplus
}
#endif

#endif //TR_LOCAL_H
