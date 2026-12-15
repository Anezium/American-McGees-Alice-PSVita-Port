#ifndef __Q_SHARED_H__
#define __Q_SHARED_H__

#define	Q3_VERSION		"American McGee's Alice"

#ifdef _WIN32

#pragma warning( disable : 4018 ) // signed/unsigned mismatch
#pragma warning( disable : 4032 ) // formal parameter 'number' has different type when promoted
#pragma warning( disable : 4051 ) // type conversion, possible loss of data
#pragma warning( disable : 4057 ) // slightly different base types
#pragma warning( disable : 4100 ) // unreferenced formal parameter
#pragma warning( disable : 4115 ) // 'type' : named type definition in parentheses
#pragma warning( disable : 4125 ) // decimal digit terminates octal escape sequence
#pragma warning( disable : 4127 ) // conditional expression is constant
#pragma warning( disable : 4136 ) // conversion between different floating-point types
//#pragma warning(disable : 4201)     // nonstandard extension used : nameless struct/union
#pragma warning( disable : 4214 ) // nonstandard extension used : bit field types other than int
#pragma warning( disable : 4244 ) // 'conversion' conversion from 'type1' to 'type2', possible loss of data
#pragma warning( disable : 4305 ) // truncation from const double to float
#pragma warning( disable : 4310 ) // cast truncates constant value
#pragma warning( disable : 4514 ) // unreferenced inline/local function has been removed
#pragma warning( disable : 4711 ) // selected for automatic inline expansion
#pragma warning( disable : 4220 ) // varargs matches remaining parameters
#pragma warning( disable : 4710 ) // did not inline this function
#pragma warning( disable : 4239 ) // nonstandard extension used, conversion from class b to class & b
#pragma warning( disable : 4512 ) // 'Class' : assignment operator could not be generated
#pragma warning( disable : 4611 ) // interaction between '_setjmp' and C++ object destruction is non-portable
#pragma warning( disable : 4131 ) // 'function' : uses old-style declarator
#pragma warning( disable : 4514 ) // 'function' : unreferenced inline function has been removed

// shut up warnings with Intel Compiler
/*ARGSUSED*/
/*NOTREACHED*/
/*VARARGS*/
#endif

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <ctype.h>

#define	QDECL	__cdecl

#ifdef ALICE_VITA
#define CPUSTRING "vita-arm"
#define PATH_SEP '/'
#else
#define	CPUSTRING	"win-x86"
#define	PATH_SEP '\\'
#endif

#define	BASEGAME			"base"

#ifndef min
#define min(a,b)  (((a) < (b)) ? (a) : (b))
#endif
#ifndef max
#define max(a,b)  (((a) > (b)) ? (a) : (b))
#endif

#define bound(a,minval,maxval)  ( ((a) > (minval)) ? ( ((a) < (maxval)) ? (a) : (maxval) ) : (minval) )

typedef unsigned char byte;

typedef enum {
	qfalse,
	qtrue
} qboolean;

typedef int qhandle_t;
typedef int sfxHandle_t;
typedef int fileHandle_t;
typedef int clipHandle_t;

// angle indexes
#define	PITCH				0		// up / down
#define	YAW					1		// left / right
#define	ROLL				2		// fall over

// the game guarantees that no string from the network will ever
// exceed MAX_STRING_CHARS
#define	MAX_STRING_CHARS	1024	// max length of a string passed to Cmd_TokenizeString
#define	MAX_STRING_TOKENS	256		// max tokens resulting from Cmd_TokenizeString
#define	MAX_TOKEN_CHARS		1024	// max length of an individual token

#define	MAX_INFO_STRING		1024

#define	BIG_INFO_STRING		8192  // used for system info key only

#define	MAX_QPATH			64		// max length of a quake game pathname
#define	MAX_OSPATH			260		// max length of a filesystem pathname

#define	MAX_NAME_LENGTH		32		// max length of a client name

// paramters for command buffer stuffing
typedef enum {
	EXEC_NOW, // don't return until completed, a VM should NEVER use this,
			  // because some commands might cause the VM to be unloaded...
	EXEC_INSERT, // insert at current position, but don't run yet
	EXEC_APPEND  // add to end of the command buffer (normal case)
} cbufExec_t;

#define	MAX_MAP_AREA_BYTES		32		// bit vector of area visibility

#define	CONTENTS_SOLID			   (1<<0)		// an eye is never valid in a solid
#define	CONTENTS_LAVA			   (1<<3)
#define	CONTENTS_SLIME			   (1<<4)
#define	CONTENTS_WATER			   (1<<5)
#define	CONTENTS_FOG			   (1<<6)
#define  CONTENTS_AREAPORTAL     (1<<15)
#define	CONTENTS_PLAYERCLIP	   (1<<16)
#define	CONTENTS_MONSTERCLIP	   (1<<17)
#define	CONTENTS_CAMERACLIP		(1<<18)
#define	CONTENTS_WEAPONCLIP		(1<<19)  // blocks projectiles and weapon attacks as well
#define  CONTENTS_SHOOTABLE_ONLY (1<<20)  // player can walk through this but can shoot it as well
#define	CONTENTS_ORIGIN			(1<<24) 	// removed before bsping an entity
#define	CONTENTS_BODY			   (1<<25)	// should never be on a brush, only in game
#define	CONTENTS_CORPSE			(1<<26)
#define	CONTENTS_DETAIL			(1<<27)	// brushes not used for the bsp
#define	CONTENTS_STRUCTURAL		(1<<28)	// brushes used for the bsp
#define	CONTENTS_TRANSLUCENT	   (1<<29)	// don't consume surface fragments inside
#define	CONTENTS_NODROP			(1<<31)	// don't leave bodies or items (death fog, lava)

#define	SURF_NODAMAGE			( 1<<0 )	// never give falling damage
#define	SURF_SLICK				( 1<<1 )	// effects game physics
#define	SURF_SKY				   ( 1<<2 )	// lighting from environment map
#define	SURF_LADDER				( 1<<3 ) // ladder surface
#define	SURF_NOIMPACT			( 1<<4 ) // don't make missile explosions
#define	SURF_NOMARKS			( 1<<5 ) // don't leave missile marks
#define  SURF_CASTSHADOW      ( 1<<6 ) // used in conjunction with nodraw allows surface to be not drawn but still cast shadows
#define  SURF_NODRAW          ( 1<<7 ) // don't generate a drawsurface at all
#define	SURF_NOLIGHTMAP		( 1<<10 )// surface doesn't need a lightmap
#define  SURF_ALPHASHADOW     ( 1<<11 )// do per-pixel shadow tests based on the texture
#define	SURF_NOSTEPS			( 1<<13 )// no footstep sounds
#define	SURF_NONSOLID			( 1<<14 )// don't collide against curves with this set
#define  SURF_TYPE_WOOD       ( 1<<16 )// wood surface
#define  SURF_TYPE_METAL      ( 1<<17 )// metal surface
#define  SURF_TYPE_ROCK       ( 1<<18 )// stone surface
#define  SURF_TYPE_DIRT       ( 1<<19 )// dirt surface
#define  SURF_TYPE_GRILL      ( 1<<20 )// metal grill surface
#define  SURF_TYPE_ORGANIC    ( 1<<21 )// oraganic (grass, loamy dirt)
#define  SURF_TYPE_SQUISHY    ( 1<<22 )// squishy (swamp dirt, flesh)
#define	SURF_NODLIGHT			( 1<<23 )// don't dlight even if solid (solid lava, skies)
#define	SURF_HINT   			( 1<<24 )// choose this plane as a partitioner
#define	SURF_SLIDE				( 1<<25 )

#define MASK_SURF_TYPE        (SURF_TYPE_WOOD|SURF_TYPE_METAL|SURF_TYPE_ROCK|SURF_TYPE_DIRT|SURF_TYPE_GRILL|SURF_TYPE_ORGANIC|SURF_TYPE_SQUISHY)

// print levels from renderer (FIXME: set up for game / cgame?)
typedef enum {
	PRINT_ALL,
	PRINT_DEVELOPER,		// only print when "developer 1"
	PRINT_DEVELOPER_2,		// only print when "developer 2"
	PRINT_WARNING,
	PRINT_ERROR
} printParm_t;

// parameters to the main Error routine
typedef enum {
	ERR_FATAL,      // exit the entire game with a popup window
	ERR_DROP,       // print to console and disconnect from game
	ERR_DISCONNECT, // don't kill server
	ERR_NEED_CD     // pop up the need-cd dialog
} errorParm_t;

#define Com_Memset memset
#define Com_Memcpy memcpy

/*
==============================================================

MATHLIB

==============================================================
*/

typedef float vec_t;
typedef vec_t vec2_t[2];
typedef vec_t vec3_t[3];
typedef vec_t vec4_t[4];

#ifndef M_PI
#define M_PI		3.14159265358979323846	// matches value in gcc v2 math.h
#endif

#define DEG2RAD( a ) ( ( (a) * M_PI ) / 180.0F )
#define RAD2DEG( a ) ( ( (a) * 180.0f ) / M_PI )

#define DotProduct(x,y)			((x)[0]*(y)[0]+(x)[1]*(y)[1]+(x)[2]*(y)[2])
#define VectorSubtract(a,b,c)	((c)[0]=(a)[0]-(b)[0],(c)[1]=(a)[1]-(b)[1],(c)[2]=(a)[2]-(b)[2])
#define VectorAdd(a,b,c)		((c)[0]=(a)[0]+(b)[0],(c)[1]=(a)[1]+(b)[1],(c)[2]=(a)[2]+(b)[2])
#define VectorCopy(a,b)			((b)[0]=(a)[0],(b)[1]=(a)[1],(b)[2]=(a)[2])
#define	VectorScale(v, s, o)	((o)[0]=(v)[0]*(s),(o)[1]=(v)[1]*(s),(o)[2]=(v)[2]*(s))
#define	VectorMA(v, s, b, o)	((o)[0]=(v)[0]+(b)[0]*(s),(o)[1]=(v)[1]+(b)[1]*(s),(o)[2]=(v)[2]+(b)[2]*(s))

#define VectorClear(a)			((a)[0]=(a)[1]=(a)[2]=0)
#define VectorNegate(a,b)		((b)[0]=-(a)[0],(b)[1]=-(a)[1],(b)[2]=-(a)[2])
#define VectorSet(v, x, y, z)	((v)[0]=(x), (v)[1]=(y), (v)[2]=(z))
#define	Vector4Copy(a,b)		((b)[0]=(a)[0],(b)[1]=(a)[1],(b)[2]=(a)[2],(b)[3]=(a)[3])

#define uint_cast(X) ( *(unsigned int *) &(X) )
#define int_cast(X) ( *(int *) &(X) )
#define IsNegative(X) ( uint_cast(X) >> 31 )
#define USES_CLAMP_ZERO const unsigned s_clamp0table[2] = { 0xFFFFFFFF, 0x00000000 }
#define ClampZero(X) uint_cast(X) &= s_clamp0table[IsNegative(X)]

#define SetHighest(type, dst,upperbound) { \
   type _ff_=dst-upperbound;\
   ClampZero ( _ff_ );\
   dst = dst - _ff_;\
}

#define SetLowest(type, dst,lowerbound) { \
   type _ff_= dst - lowerbound;\
   ClampZero ( _ff_ );\
   dst = lowerbound + _ff_;\
}

#define SetLowestFloat(dst,l) SetLowest ( float, dst, l )
#define SetHighestFloat(dst,l) SetHighest ( float, dst, l )
#define SetLowestInt(dst,l) SetLowest ( int, dst, l )
#define SetHighestInt(dst,l) SetHighest ( int, dst, l )

#ifdef __cplusplus
inline bool VectorFromString( const char *ss, vec3_t v ) {
	return sscanf( ss, "%f %f %f", &v[0], &v[1], &v[2] ) == 3;
}
#else
#define VectorFromString(ss,v)   ( sscanf ( (ss), "%f %f %f", &(v)[0], &(v)[1], &(v)[2] ) == 3 )
#endif

#ifdef __cplusplus
extern "C" {
#endif
struct cplane_s;

extern vec3_t vec3_origin;
extern vec3_t axisDefault[3];

extern vec4_t colorBlack;
extern vec4_t colorRed;
extern vec4_t colorGreen;
extern vec4_t colorBlue;
extern vec4_t colorYellow;
extern vec4_t colorMagenta;
extern vec4_t colorCyan;
extern vec4_t colorWhite;
extern vec4_t colorLtGrey;
extern vec4_t colorMdGrey;
extern vec4_t colorDkGrey;

#define Q_COLOR_ESCAPE	'^'
#define Q_IsColorString(p)	( p && *(p) == Q_COLOR_ESCAPE && *((p)+1) && *((p)+1) != Q_COLOR_ESCAPE )

extern vec4_t g_color_table[8];

#define NUMVERTEXNORMALS	162
extern vec3_t bytedirs[NUMVERTEXNORMALS];

#ifndef __Q_FABS__
#define __Q_FABS__
#endif

float Q_fabs( float f );
float Q_rsqrt( float f ); // reciprocal square root
#ifdef ALICE_VITA
// Same approximation as Q_rsqrt, also inlineable in the six sphere projections.
static inline float Q_VitaInvSqrt( float f ) {
	union { float value; unsigned int bits; } x = { f };
	x.bits = 0x5f3759dfu - ( x.bits >> 1 );
	return x.value * ( 1.5f - 0.5f * f * x.value * x.value );
}
#endif

signed char ClampChar( int i );

// this isn't a real cheap function to call!
int  DirToByte( vec3_t dir );
void ByteToDir( int b, vec3_t dir );

unsigned ColorBytes3( float r, float g, float b );
unsigned ColorBytes4( float r, float g, float b, float a );

float NormalizeColor( const vec3_t in, vec3_t out );

float RadiusFromBounds( const vec3_t mins, const vec3_t maxs );
void  ClearBounds( vec3_t mins, vec3_t maxs );
void  AddPointToBounds( const vec3_t v, vec3_t mins, vec3_t maxs );
int   VectorCompare( const vec3_t v1, const vec3_t v2 );
vec_t VectorLength( const vec3_t v );
vec_t Distance( const vec3_t p1, const vec3_t p2 );
void  CrossProduct( const vec3_t v1, const vec3_t v2, vec3_t cross );
vec_t VectorNormalize( vec3_t v );     // returns vector length
void  VectorNormalizeFast( vec3_t v ); // does NOT return vector length, uses rsqrt approximation
vec_t VectorNormalize2( const vec3_t v, vec3_t out );
void  VectorInverse( vec3_t v );
void  VectorRotate( vec3_t in, vec3_t matrix[3], vec3_t out );
unsigned short NormalToLatLong( vec3_t normal );

float Q_random( int *seed );
float Q_crandom( int *seed );

#define random()	((rand () & 0x7fff) / ((float)0x7fff))
#define crandom()	(2.0 * (random() - 0.5))

void  vectoangles( const vec3_t value1, vec3_t angles );
float vectoyaw( const vec3_t vec );

//FIXME
// get rid of all references to AnglesToMat
#define AnglesToMat AnglesToAxis

void AxisClear( vec3_t axis[3] );
void AxisCopy( vec3_t in[3], vec3_t out[3] );

void SetPlaneSignbits( struct cplane_s *out );
int  BoxOnPlaneSide( vec3_t emins, vec3_t emaxs, struct cplane_s *plane );

float AngleMod( float a );
float LerpAngle( float from, float to, float frac );
float LerpAngleFromCurrent( float from, float to, float current, float frac );
float AngleSubtract( float a1, float a2 );
void  AnglesSubtract( vec3_t v1, vec3_t v2, vec3_t v3 );

float AngleNormalize360( float angle );
float AngleNormalize180( float angle );
float AngleDelta( float angle1, float angle2 );

qboolean PlaneFromPoints( vec4_t plane, const vec3_t a, const vec3_t b, const vec3_t c );
void     ProjectPointOnPlane( vec3_t dst, const vec3_t p, const vec3_t normal );
void     RotatePointAroundVector( vec3_t dst, const vec3_t dir, const vec3_t point, float degrees );
void     MakeNormalVectors( const vec3_t forward, vec3_t right, vec3_t up );

float noise( float vec[], int len );
float noise1( float arg );
float noise2( vec3_t arg );
float noise3( vec3_t arg );

void  R_ConcatRotations( float in1[3][3], float in2[3][3], float out[3][3] );
float anglemod( float a );
float angledist( float ang );
void  CalculateRotatedBounds2( float trans[3][3], vec3_t mins, vec3_t maxs );
int   BoundingBoxToInteger( vec3_t mins, vec3_t maxs );
void  IntegerToBoundingBox( int num, vec3_t mins, vec3_t maxs );
void  MatrixTransformVector( vec3_t in, float mat[3][3], vec3_t out );
void  TransposeMatrix( float in[3][3], float out[3][3] );
void  SlerpQuaternion( float from[4], float to[4], float t, float res[4] );
int   PlaneTypeForNormal( vec3_t normal );

//=============================================

char *COM_SkipPath( char *pathname );
void  COM_StripExtension( const char *in, char *out );
void  COM_DefaultExtension( char *path, int maxSize, const char *extension );
void  Com_BackslashToSlash( char *str );
void  COM_FileName( const char *in, char *out );
char *COM_FileExtension( const char *in );

const char *COM_Parse( const char **data_p );
char       *COM_ParseExt( char **data_p, qboolean allowLineBreak );
const char *COM_GetToken( const char **data_p, qboolean crossline );

qboolean SkipBracedSection( char **program );
void     SkipRestOfLine( char **data );

void Com_sprintf( char *dest, int size, const char *fmt, ... );

// mode parm for FS_FOpenFile
typedef enum {
	FS_READ,
	FS_WRITE,
	FS_APPEND,
	FS_APPEND_SYNC
} fsMode_t;

typedef enum {
	FS_SEEK_CUR,
	FS_SEEK_END,
	FS_SEEK_SET
} fsOrigin_t;

//=============================================

// portable case insensitive compare
int   Q_stricmp( const char *s1, const char *s2 );
int   Q_stricmpn( const char *s1, const char *s2, int n );
char *Q_strlwr( char *s1 );

// buffer size safe library replacements
void  Q_strncpyz( char *dest, const char *src, int destsize );
void  Q_strcat( char *dest, int size, const char *src );
char *Q_CleanStr( char *string );

//=============================================

extern qboolean bigendian;

short          ShortSwap( short l );
int            LongSwap( int l );
float          FloatSwap( const float *f );
short          LittleShort( short l );
int            LittleLong( int l );
float          LittleFloat( const float *l );
unsigned short LittleUnsignedShort( unsigned short l );

void  Swap_Init( void );
char *va( char *format, ... );

//=============================================

int         MusicMood_NameToNum( const char *name );
const char *MusicMood_NumToName( int num );
int         EAXMode_NameToNum( const char *name );
const char *EAXMode_NumToName( int num );

//
// key / value info strings
//
char    *Info_ValueForKey( const char *s, const char *key );
void     Info_RemoveKey( char *s, const char *key );
void     Info_SetValueForKey( char *s, const char *key, const char *value );
qboolean Info_Validate( const char *s );
void     Info_NextPair( const char **s, char *key, char *value );

// this is only here so the functions in q_shared.c and bg_*.c can link
void Com_Error( int level, const char *error, ... );
void Com_Printf( const char *msg, ... );

/*
==========================================================

CVARS (console variables)

Many variables can be used for cheating purposes, so when
cheats is zero, force all unspecified variables to their
default values.
==========================================================
*/

#define	CVAR_ARCHIVE		1	// set to cause it to be saved to vars.rc
								// used for system variables, not for player
								// specific configurations
#define	CVAR_USERINFO		2	// sent to server on connect or change
#define	CVAR_SERVERINFO		4	// sent in response to front end requests
#define	CVAR_SYSTEMINFO		8	// these cvars will be duplicated on all clients
#define	CVAR_INIT			16	// don't allow change from console at all,
								// but can be set from the command line
#define	CVAR_LATCH			32	// will only change when C code next does
								// a Cvar_Get(), so it can't be changed
								// without proper initialization.  modified
								// will be set, even though the value hasn't
								// changed yet
#define	CVAR_ROM			64	// display only, cannot be set by user at all
#define	CVAR_USER_CREATED	128	// created by a set command
#define	CVAR_TEMP			256	// can be set even when cheats are disabled, but is not archived
#define CVAR_CHEAT			512	// can not be changed if cheats are disabled
#define CVAR_NORESTART		1024	// do not clear when a cvar_restart is issued
#define  CVAR_RESETSTRING  2048  // force the cvar's reset string to be set
#define	CVAR_SOUND_LATCH	4096	// specifically for sound will only change
									// when C code next does a Cvar_Get(), so it
									// can't be changed without proper initialization.
									// modified will be set, even though the value hasn't
									// changed yet

// nothing outside the Cvar_*() functions should modify these fields!
typedef struct cvar_s {
	char          *name;
	char          *string;
	char          *resetString;   // cvar_restart will reset to this value
	char          *latchedString; // for CVAR_LATCH vars
	int            flags;
	qboolean       modified;          // set each time the cvar is changed
	int            modificationCount; // incremented each time the cvar is changed
	float          value;             // atof( string )
	int            integer;           // atoi( string )
	struct cvar_s *next;
} cvar_t;

#define	MAX_CVAR_VALUE_STRING	256

typedef int cvarHandle_t;

// the modules that run in the virtual machine can't access the cvar_t directly,
// so they must ask for structured updates
typedef struct {
	cvarHandle_t handle;
	int          modificationCount;
	float        value;
	int          integer;
	char         string[MAX_CVAR_VALUE_STRING];
} vmCvar_t;

// plane types are used to speed some tests
// 0-2 are axial planes
#define	PLANE_X			0
#define	PLANE_Y			1
#define	PLANE_Z			2
#define	PLANE_NON_AXIAL	3

// plane_t structure
// !!! if this is changed, it must be changed in asm code too !!!
typedef struct cplane_s {
	vec3_t normal;
	float  dist;
	byte   type;     // for fast side tests: 0,1,2 = axial, 3 = nonaxial
	byte   signbits; // signx + (signy<<1) + (signz<<2), used as lookup during collision
	byte   pad[2];
} cplane_t;

typedef struct {
	qboolean valid;
	int      surface;
	vec3_t   position;
	vec3_t   normal;
	float    damage_multiplier;
} tikimdl_intersection_t;

// a trace is returned when a box is swept through the world
typedef struct {
	qboolean          allsolid;     // if true, plane is not valid
	qboolean          startsolid;   // if true, the initial point was in a solid area
	float             fraction;     // time completed, 1.0 = didn't hit anything
	vec3_t            endpos;       // final position
	cplane_t          plane;        // surface normal at impact, transformed to world space
	int               surfaceFlags; // surface hit
	int               contents;     // contents on other side of surface hit
	int               entityNum;    // entity the contacted surface is a part of
	struct gentity_s *ent;          // Pointer to entity hit
} trace_t;

// trace->entityNum can also be 0 to (MAX_GENTITIES-1)
// or ENTITYNUM_NONE, ENTITYNUM_WORLD

#define CLIP_ENTITIES     1
#define CLIP_BMODELS_ONLY 2

typedef struct {
	vec3_t cameraOrigin;
	vec3_t cameraAngles;
	trace_t ( *gameTrace )( vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end, int contentmask, qboolean cylindrical, const char *reason );
	void ( *clientTrace )( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int contentMask, qboolean cylinder, int cliptoentities, const char *description );
	float    timeLeft;
	float    deadTime;
	qboolean tea;
	qboolean rageBox;
	qboolean glass;
	qboolean pocketWatch;
	int      demonDice;
} qshared_t;

// markfragments are returned by CM_MarkFragments()
typedef struct {
	int    firstPoint;
	int    numPoints;
	vec3_t normal;
	float  dist;
	int    entityNum;
} markFragment_t;


typedef struct {
	vec3_t origin;
	vec3_t axis[3];
} orientation_t;

typedef struct {
	int  time;                // real time of day
	int  serverTime;          // time in the game
	char comment[MAX_QPATH];  // user comment
	char mapName[MAX_QPATH];  // name of map
	char saveName[MAX_QPATH]; // local name of savegame
} savegamestruct_t;

//=====================================================================

// in order from highest priority to lowest
// if none of the catchers are active, bound key strings will be executed
#define KEYCATCH_CONSOLE		0x0001
#define	KEYCATCH_UI					0x0002
#define	KEYCATCH_MESSAGE		0x0004

// sound channels
// channel 0 never willingly overrides
// other channels will allways override a playing sound on that channel
typedef enum {
	CHAN_AUTO,
	CHAN_LOCAL,
	CHAN_WEAPON,
	CHAN_VOICE,
	CHAN_ITEM,
	CHAN_BODY,
	CHAN_DIALOG,
	CHAN_DIALOG_SECONDARY,
	CHAN_WEAPONIDLE,
	CHAN_MENU
} soundChannel_t;

#define DEFAULT_MIN_DIST  -1.0
#define DEFAULT_VOL  -1.0

#define LEVEL_WIDE_MIN_DIST  30000	// full volume the entire level
#define LEVEL_WIDE_STRING "levelwide"

typedef enum {
	mood_none,
	mood_normal,
	mood_action,
	mood_suspense,
	mood_mystery,
	mood_success,
	mood_failure,
	mood_surprise,
	mood_special,
	mood_aux1,
	mood_aux2,
	mood_aux3,
	mood_aux4,
	mood_aux5,
	mood_aux6,
	mood_aux7,
	mood_totalnumber
} music_mood_t;

typedef enum {
	eax_generic,
	eax_paddedcell,
	eax_room,
	eax_bathroom,
	eax_livingroom,
	eax_stoneroom,
	eax_auditorium,
	eax_concerthall,
	eax_cave,
	eax_arena,
	eax_hangar,
	eax_carpetedhallway,
	eax_hallway,
	eax_stonecorridor,
	eax_alley,
	eax_forest,
	eax_city,
	eax_mountains,
	eax_quarry,
	eax_plain,
	eax_parkinglot,
	eax_sewerpipe,
	eax_underwater,
	eax_drugged,
	eax_dizzy,
	eax_psychotic,
	eax_totalnumber
} eax_mode_t;

/*
========================================================================

  ELEMENTS COMMUNICATED ACROSS THE NET

========================================================================
*/

#define	ANGLE2SHORT(x)	((int)((x)*65536/360) & 65535)
#define	SHORT2ANGLE(x)	((x)*(360.0/65536))

#define	SNAPFLAG_RATE_DELAYED	1
#define	SNAPFLAG_NOT_ACTIVE		2	// snapshot used during connection and for zombies
#define  SNAPFLAG_SERVERCOUNT	   4	// toggled every map_restart so transitions can be detected

//
// per-level limits
//
#define	MAX_CLIENTS			128		// absolute limit

#define	GENTITYNUM_BITS		10		// don't need to send any more
#define	MAX_GENTITIES		(1<<GENTITYNUM_BITS)

// entitynums are communicated with GENTITY_BITS, so any reserved
// values thatare going to be communcated over the net need to
// also be in this range
#define	ENTITYNUM_NONE		(MAX_GENTITIES-1)
#define	ENTITYNUM_WORLD		(MAX_GENTITIES-2)

#define	MAX_MODELS			512
#define  MAX_IMAGES        64
#define  MAX_ACTIVE_ITEMS  32
#define  MAX_INVENTORY     32
#define  MAX_AMMO          32
#define  MAX_ITEMS         MAX_INVENTORY + MAX_AMMO
#define  MAX_AMMOCOUNT     32
#define  MAX_SOUNDS_BITS   8
#define	MAX_SOUNDS			(1<<MAX_SOUNDS_BITS)
#define  MAX_LIGHTSTYLES   32

#define	MAX_CONFIGSTRINGS	1328

#define	CS_SOUNDTRACK	      8
#define	CS_MODELS			   32
#define	CS_SOUNDS			   (CS_MODELS+MAX_MODELS)
#define  CS_IMAGES            (CS_SOUNDS+MAX_SOUNDS)
#define  CS_LIGHTSTYLES	      (CS_IMAGES+MAX_IMAGES)
#define	CS_PLAYERS			   (CS_LIGHTSTYLES+MAX_LIGHTSTYLES)
#define  CS_ITEMS             (CS_PLAYERS+MAX_CLIENTS) // strings for item names

// these are the only configstrings that the system reserves, all the
// other ones are strictly for servergame to clientgame communication
#define	CS_SERVERINFO		0		// an info string with all the serverinfo cvars
#define	CS_SYSTEMINFO		1		// an info string for server system to client system configuration (timescale, etc)
#define	CS_NAME     		2		// A descriptive name of the current level

#define	MAX_GAMESTATE_CHARS	16000
typedef struct {
	int  stringOffsets[MAX_CONFIGSTRINGS];
	char stringData[MAX_GAMESTATE_CHARS];
	int  dataCount;
} gameState_t;

//=========================================================

// bit field limits
#define	MAX_STATS				32

// playerState_t is the information needed by both the client and server
// to predict player motion and actions
// nothing outside of pmove should modify these, or some degree of prediction error
// will occur

// you can't add anything to this without modifying the code in msg.c
typedef struct playerState_s {
	int    commandTime; // cmd->serverTime of last executed command
	int    pm_type;
	int    bobCycle; // for view bobbing and footstep generation
	int    pm_flags; // ducked, jump_held, etc
	int    pm_time;
	int    pm_runtime; // used to keep track of how long player has been running
	vec3_t origin;
	vec3_t velocity;
	int    gravity;
	int    speed;
	int    delta_angles[3];   // add to command angles to get view direction
							  // changed by spawns, rotating objects, and teleporters
	int      groundEntityNum; // ENTITYNUM_NONE = in air
	qboolean walking;
	qboolean groundPlane;
	int      feetfalling;
	vec3_t   falldir;
	trace_t  groundTrace;
	int      clientNum;  // ranges from 0 to MAX_CLIENTS-1
	vec3_t   viewangles; // for fixed views
	int      viewheight;

	int stats[MAX_STATS];
	int activeItems[MAX_ACTIVE_ITEMS];
	int inventory_name_index[MAX_INVENTORY];
	int ammo_name_index[MAX_AMMO];
	int ammo_amount[MAX_AMMOCOUNT];
	int max_ammo_amount[MAX_AMMOCOUNT];

	// Added for FAKK
	int   current_music_mood;
	int   fallback_music_mood;
	float music_volume;
	float music_volume_fade_time;

	int   reverb_type;
	float reverb_level;

	vec4_t blend; // rgba full screen effect
	float  fov;   // fov of the player

	vec3_t camera_origin; // origin for camera view
	vec3_t camera_angles; // angles for camera view
	float  camera_time;   // time to switch between camera and normal view

	vec3_t camera_offset; // angular offset for camera
	vec3_t damage_angles; // these angles are added directly to the view, without lerping
	int    camera_flags;  // third-person camera flags

	// not communicated over the net at all
	int ping; // server to game info for scoreboard
} playerState_t;

#define MAX_SERVER_SOUNDS        32
#define MAX_SERVER_SOUNDS_BITS   6

typedef struct
{
	vec3_t   origin;
	int      entity_number;
	int      channel;
	short    sound_index;
	float    volume;
	float    min_dist;
	qboolean stop_flag;
} server_sound_t;

//====================================================================

//
// usercmd_t->button bits, many of which are generated by the client system,
// so they aren't game-only definitions
//
#define	BUTTON_ATTACKRIGHT_BITINDEX 	0
#define	BUTTON_ATTACKLEFT_BITINDEX  	1
#define  BUTTON_SNEAK_BITINDEX         2
#define  BUTTON_RUN_BITINDEX           3
#define  BUTTON_HOLSTERWEAPON_BITINDEX 4
#define  BUTTON_USE_BITINDEX           5
#define	BUTTON_TALK_BITINDEX			   6			// displays talk balloon and disables actions
#define	BUTTON_ANY_BITINDEX			   7		   // any key whatsoever

#define	BUTTON_ATTACKRIGHT 	( 1 << BUTTON_ATTACKRIGHT_BITINDEX )
#define	BUTTON_ATTACKLEFT  	( 1 << BUTTON_ATTACKLEFT_BITINDEX )
#define  BUTTON_SNEAK         ( 1 << BUTTON_SNEAK_BITINDEX )
#define  BUTTON_RUN           ( 1 << BUTTON_RUN_BITINDEX )
#define  BUTTON_HOLSTERWEAPON ( 1 << BUTTON_HOLSTERWEAPON_BITINDEX )
#define  BUTTON_USE           ( 1 << BUTTON_USE_BITINDEX )
#define	BUTTON_TALK			   ( 1 << BUTTON_TALK_BITINDEX )			// displays talk balloon and disables actions
#define	BUTTON_ANY			   ( 1 << BUTTON_ANY_BITINDEX )		   // any key whatsoever

// usercmd_t is sent to the server each client frame
typedef struct usercmd_s {
	int   serverTime;
	byte  msec;
	byte  buttons;
	byte  weapon;
	short angles[3];

	signed char forwardmove, rightmove, upmove;
} usercmd_t;

//===================================================================

//
// Animation flags
//
#define  MDL_ANIM_DELTA_DRIVEN   ( 1 << 0 )
#define  MDL_ANIM_DEFAULT_ANGLES ( 1 << 3 )
#define  MDL_ANIM_NO_TIMECHECK   ( 1 << 4 )
#define  MDL_ANIM_TORSO_ADJUST   ( 1 << 5 )

// if entityState->solid == SOLID_BMODEL, modelindex is an inline model number
#define	SOLID_BMODEL	0xffffff

#define	RF_THIRD_PERSON	   (1<<0)   	// don't draw through eyes, only mirrors (player bodies, chat sprites)
#define	RF_FIRST_PERSON	   (1<<1)		// only draw through eyes (view weapon, damage blood blob)
#define  RF_DEPTHHACK         (1<<2)      // hack the z-depth so that view weapons do not clip into walls
#define  RF_VIEWLENSFLARE     (1<<3)      // View dependent lensflare
#define	RF_FRAMELERP		   (1<<4)      // interpolate between current and next state
#define	RF_BEAM				   (1<<5)      // draw a beam between origin and origin2
#define  RF_DONTDRAW			   (1<<7)      // don't draw this entity but send it over
#define  RF_LENSFLARE         (1<<8)      // add a lens flare to this
#define  RF_EXTRALIGHT        (1<<9)      // use good lighting on this entity
#define  RF_DETAIL            (1<<10)     // Culls a model based on the distance away from you
#define  RF_SHADOW            (1<<11)     // whether or not to draw a shadow
#define	RF_PORTALSURFACE	   (1<<12)   	// don't draw, but use to set portal views
#define	RF_SKYORIGIN   	   (1<<13)   	// don't draw, but use to set sky portal origin and coordinate system
#define	RF_SKYENTITY   	   (1<<14)   	// this entity is only visible through a skyportal
#define	RF_LIGHTOFFSET   	   (1<<15)   	// this entity has a light offset
#define	RF_CUSTOMSHADERPASS  (1<<16)     // draw the custom shader on top of the base geometry
#define	RF_MINLIGHT			   (1<<17)		// allways have some light (viewmodel, some items)
#define	RF_FULLBRIGHT		   (1<<18)		// allways have full lighting
#define  RF_LIGHTING_ORIGIN	(1<<19)		// use refEntity->lightingOrigin instead of refEntity->origin
										// for lighting.  This allows entities to sink into the floor
										// with their origin going solid, and allows all parts of a
										// player to get the same lighting
#define	RF_SHADOW_PLANE      (1<<20)		// use refEntity->shadowPlane
#define	RF_WRAP_FRAMES		   (1<<21)		// mod the model frames by the maxframes to allow continuous
											// animation without needing to know the frame count
#define  RF_PORTALENTITY      (1<<22)     // this entity should only be drawn from a portal
#define  RF_DUALENTITY        (1<<23)     // this entity is drawn both in the portal and outside it.
#define  RF_ADDITIVE_DLIGHT   (1<<24)     // this entity has an additive dynamic light
#define  RF_LIGHTSTYLE_DLIGHT (1<<25)     // this entity has a dynamic light that uses a light style
#define  RF_SHADOW_PRECISE    (1<<26)     // this entity can have a precise shadow applied to it
#define  RF_INVISIBLE         (1<<27)     // This entity is invisible, and only negative lights will light it up

//
// use this mask when propagating renderfx from one entity to another
//
#define  RF_FLAGS_NOT_INHERITED ( RF_LENSFLARE | RF_VIEWLENSFLARE | RF_BEAM | RF_EXTRALIGHT | RF_SKYORIGIN | RF_SHADOW | RF_SHADOW_PRECISE | RF_SHADOW_PLANE | RF_LIGHTOFFSET )

#define  RF2_TARGETED         (1<<1)
#define  RF2_OUTOFRANGE       (1<<2)
#define  RF2_FROZEN           (1<<3)
#define  RF2_SKINCOLOR        (1<<4)
#define  RF2_PENTAGRAM        (1<<5)
#define  RF2_HIDDEN           (1<<6)
#define  RF2_SHOCK            (1<<7)
#define  RF2_STEALTH          (1<<9)
#define  RF2_RAGE             (1<<10)
#define  RF2_QUEEN2           (1<<11)
#define  RF2_GRYPHON          (1<<12)

#define BEAM_LIGHTNING_EFFECT        ( 1 << 0 )
#define BEAM_USEMODEL                ( 1 << 1 )
#define BEAM_PERSIST_EFFECT          ( 1 << 2 )
#define BEAM_SPHERE_EFFECT           ( 1 << 3 )
#define BEAM_RANDOM_DELAY            ( 1 << 4 )
#define BEAM_TOGGLE                  ( 1 << 5 )
#define BEAM_RANDOM_TOGGLEDELAY      ( 1 << 6 )
#define BEAM_WAVE_EFFECT             ( 1 << 7 )
#define BEAM_USE_NOISE               ( 1 << 8 )
#define BEAM_PARENT                  ( 1 << 9 )
#define BEAM_TILESHADER              ( 1 << 10 )
#define BEAM_OFFSET_ENDPOINTS        ( 1 << 11 )

typedef enum {
	TR_STATIONARY,
	TR_INTERPOLATE, // non-parametric, but interpolate between snapshots
	TR_LINEAR,
	TR_LINEAR_STOP,
	TR_SINE, // value = base + sin( time / duration ) * delta
	TR_GRAVITY,
	TR_LERP // Lerp between current origin and last origin
} trType_t;

typedef struct {
	trType_t trType;
	int      trTime;
	int      trDuration; // if non 0, trTime + trDuration = stop time
	vec3_t   trBase;
	vec3_t   trDelta; // velocity, etc
} trajectory_t;

#define MAX_MODEL_SURFACES   32 // this needs to be the same in qfiles.h for TIKI_MAX_SURFACES

#define STAND_HEIGHT			64
#define STAND_EYE_HEIGHT	58

#define NUM_BONE_CONTROLLERS 5

typedef struct {
	int    tag;
	vec3_t angles;
	vec4_t quat;
	float  scale;
} bonemod_t;

// entityState_t is the information conveyed from the server
// in an update message about entities that the client will
// need to render in some way
// Different eTypes may use the information in different ways
// The messages are delta compressed, so it doesn't really matter if
// the structure size is fairly large
typedef struct entityState_s {
	int number; // entity index
	int eType;  // entityType_t
	int eFlags;

	trajectory_t pos;  // for calculating position
	trajectory_t apos; // for calculating angles

	vec3_t   netorigin; // these are the ones actually sent over
	vec3_t   origin;
	vec3_t   origin2;
	vec3_t   netangles; // these are the ones actually sent over
	vec3_t   angles;
	int      constantLight; // r + (g<<8) + (b<<16) + (intensity<<24)
	int      loopSound;     // constantly loop this sound
	float    loopSoundVolume;
	float    loopSoundMinDist;
	int      parent;
	int      tag_num; // if attached, the tag number it is attached to on the parent
	qboolean attach_use_angles;
	vec3_t   attach_offset;

	int modelindex;
	int skinNum;
	int anim;
	int frame;
	int crossblend_time; // in milliseconds so it can be transmitted as a short

	int torso_anim;
	int torso_frame;
	int torso_crossblend_time; // in milliseconds so it can be transmitted as a short

	bonemod_t bonemod[NUM_BONE_CONTROLLERS];

	byte surfaces[MAX_MODEL_SURFACES];

	int clientNum; // 0 to (MAX_CLIENTS - 1), for players and corpses

	int groundEntityNum; // -1 = in air
	int solid;           // for client side prediction, trap_linkentity sets this properly

	float scale;
	float alpha;

	int   renderfx;
	int   renderfx2;
	int   bindparent; // not sent over
	float quat[4];    // not sent over
	float mat[3][3];  // not sent over
} entityState_t;

typedef enum {
	LANGUAGE_ENGLISH,
	LANGUAGE_GERMAN,
	LANGUAGE_FRENCH,
	LANGUAGE_SPANISH,
	MAX_LANGUAGES
} language_t;

#define	SAVE_OK				1
#define	SAVE_NOSPACE			2
#define	SAVE_DEATHMATCH		3
#define	SAVE_NOTINGAME		4
#define	SAVE_DEAD				5
#define	SAVE_BADNAME			6

typedef enum {
	CA_UNINITIALIZED,
	CA_DISCONNECTED, // not talking to a server
	CA_AUTHORIZING,  // not used any more, was checking cd key
	CA_CONNECTING,   // sending request packets to the server
	CA_CHALLENGING,  // sending challenge packets to the server
	CA_CONNECTED,    // netchan_t established, getting gamestate
	CA_LOADING,      // only during cgame initialization, never during main loop
	CA_PRIMED,       // got gamestate, waiting for first frame
	CA_ACTIVE,       // game views should be displayed
	CA_CINEMATIC     // playing a cinematic or a static pic, not connected to a server
} connstate_t;

/*
========================================================================

SYSTEM MATH

========================================================================
*/

void MatrixMultiply( float in1[3][3], float in2[3][3], float out[3][3] );
void AnglesToAxis( const vec3_t angles, vec3_t axis[3] );
void AngleVectors( const vec3_t angles, vec3_t forward, vec3_t left, vec3_t up );
void PerpendicularVector( vec3_t dst, const vec3_t src );
void EulerToQuat( float ang[3], float q[4] );
void MatToQuat( float srcMatrix[3][3], float destQuat[4] );
void QuatToMat( float q[4], float m[3][3] );
void MatrixToEulerAngles( float mat[3][3], vec3_t ang );


/*
========================================================================

TIKI

========================================================================
*/

#define TIKI_CMD_MAX_CMDS 192
#define TIKI_CMD_MAX_ARGS 13

typedef struct
{
	int   num_args;
	char *args[TIKI_CMD_MAX_ARGS];
} tiki_singlecmd_t;

typedef struct
{
	int              num_cmds;
	tiki_singlecmd_t cmds[TIKI_CMD_MAX_CMDS];
} tiki_cmd_t;

typedef struct
{
	vec3_t         start;
	vec3_t         end;
	vec3_t         color;
	float          alpha;
	float          width;
	unsigned short factor;
	unsigned short pattern;
} debugline_t;

// Added for FAKK2
#define FLOAT_TO_INT( x, fracbits ) ( ( x ) * ( 1 << ( fracbits ) ) )

#define FLOAT_TO_PKT( x, dest, wholebits, fracbits )                            \
   {                                                                            \
   if ( ( x ) >= ( 1 << ( wholebits ) ) )                                       \
      {                                                                         \
      ( dest ) = FLOAT_TO_INT( ( 1 << ( wholebits ) ), ( fracbits ) ) - 1; \
      }                                                                         \
   else if ( ( x ) < 0 )                                                        \
      {                                                                         \
      ( dest ) = 0;                                                             \
      }                                                                         \
   else                                                                         \
      {                                                                         \
      ( dest ) = FLOAT_TO_INT( ( x ), ( fracbits ) );               \
      }                                                                         \
   }

#define SIGNED_FLOAT_TO_PKT( x, dest, wholebits, fracbits )                   \
   {                                                                          \
   float temp_x;                                                              \
   temp_x = ( x ) + ( 1 << ( wholebits ) );                                   \
   if ( temp_x >= ( 1 << ( ( wholebits ) + 1 ) ) )                            \
      ( dest ) = FLOAT_TO_INT( ( 1 << ( ( wholebits ) + 1 ) ), ( fracbits ) ) - 1;    \
   else if ( temp_x < 0 )                                                     \
      (dest) = 0;                                                             \
   else                                                                       \
      ( dest ) = FLOAT_TO_INT( temp_x, ( fracbits ) );                        \
   }

#define INT_TO_FLOAT( x, wholebits, fracbits ) ( ( float )( ( ( float )( x ) ) / ( float )( 1 << ( fracbits ) ) - ( float )( 1 << ( wholebits ) ) ) )
#define UINT_TO_FLOAT( x, fracbits ) ( ( float )( ( ( float )( x ) ) / ( float )( 1 << ( fracbits ) ) ) )

#define TRANSLATION_TO_PKT( x, dest ) FLOAT_TO_PKT( ( x ), ( dest ), 4, 11 )
#define PKT_TO_TRANSLATION( x ) UINT_TO_FLOAT( ( x ), 11 )

#define OFFSET_TO_PKT( x, dest ) FLOAT_TO_PKT( ( x ), ( dest ), 1, 14 )
#define PKT_TO_OFFSET( x ) UINT_TO_FLOAT( ( x ), 14 )

#define ROTATE_TO_PKT( x, dest ) FLOAT_TO_PKT( ( x ), ( dest ), 9, 6 )
#define PKT_TO_ROTATE( x ) UINT_TO_FLOAT( ( x ), 6 )

#define BASE_TO_PKT( x, dest ) SIGNED_FLOAT_TO_PKT( ( x ), ( dest ), 3, 4 )
#define PKT_TO_BASE( x ) INT_TO_FLOAT( ( x ), 3, 4 )

#define AMPLITUDE_TO_PKT( x, dest ) FLOAT_TO_PKT( ( x ), ( dest ), 4, 4 )
#define PKT_TO_AMPLITUDE( x ) UINT_TO_FLOAT( ( x ), 4 )

#define PHASE_TO_PKT( x, dest ) SIGNED_FLOAT_TO_PKT( ( x ), ( dest ), 3, 4 )
#define PKT_TO_PHASE( x ) INT_TO_FLOAT( ( x ), 3, 4 )

#define FREQUENCY_TO_PKT( x, dest ) FLOAT_TO_PKT( ( x ), ( dest ), 4, 4 )
#define PKT_TO_FREQUENCY( x ) UINT_TO_FLOAT( ( x ), 4 )

#define BEAM_PARM_TO_PKT( x, dest ) FLOAT_TO_PKT( ( x ), ( dest ), 4, 4 )
#define PKT_TO_BEAM_PARM( x ) UINT_TO_FLOAT( ( x ), 4 )

#ifdef __cplusplus
}
#endif

#endif // __Q_SHARED_H__
