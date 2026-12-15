#ifndef __TR_PUBLIC_H
#define __TR_PUBLIC_H

#include "tr_types.h"

#define	REF_API_VERSION		8

//
// these are the functions exported by the refresh module
//
typedef struct {
	// called before the library is unloaded
	// if the system is just reconfiguring, pass destroyWindow = qfalse,
	// which will keep the screen from flashing to the desktop.
	void	(*Shutdown)( qboolean destroyWindow );

	// All data that will be used in a level should be
	// registered before rendering any frames to prevent disk hits,
	// but they can still be registered at a later time
	// if necessary.
	//
	// BeginRegistration makes any existing media pointers invalid
	// and returns the current gl configuration, including screen width
	// and height, which can be used by the client to intelligently
	// size display elements
	void	(*BeginRegistration)( glconfig_t *config );
	qhandle_t (*RegisterModel)( const char *name );
	qhandle_t (*RegisterSkin)( const char *name );
	qhandle_t (*RegisterShader)( const char *name );
	qhandle_t (*RegisterShaderNoMip)( const char *name );
	qhandle_t (*RefreshShaderNoMip)( const char *name );
	qhandle_t (*RefreshStaticShaderNoMip)( const char *name, const char *newimage );

	// EndRegistration will draw a tiny polygon with each texture, forcing
	// them to be loaded into card memory
	void	(*EndRegistration)( void );

	// the vis data is a large enough block of data that we go to the trouble
	// of sharing it with the clipmodel subsystem
	void	(*SetWorldVisData)( const byte *vis );

	void	(*LoadWorld)( const char *name );

	// a scene is built up by calls to R_ClearScene and the various R_Add functions.
	// Nothing is drawn until R_RenderScene is called.
	void	(*ClearScene)( void );
	void	(*AddRefEntityToScene)( const refEntity_t *re );
	void	(*AddRefSpriteToScene)( const refEntity_t *re );
	void	(*AddPolyToScene)( qhandle_t hShader , int numVerts, const polyVert_t *verts, int renderfx );
	void	(*AddLightToScene)( const vec3_t org, float intensity, float r, float g, float b, int type );
	void	(*RenderScene)( const refdef_t *fd );
	refEntity_t *(*GetRenderEntity)( int entityNumber );
	void	(*SavePerformanceCounters)( void );

	void	(*SetColor)( const float *rgba );	// NULL = 1,1,1,1
	void	(*SetFull2DWindow)( qboolean bEnable );
	void	(*Set2DWindow)( int x, int y, int w, int h, float left, float right, float bottom, float top, float n, float f );
	void	(*DrawStretchPic) ( float x, float y, float w, float h,
		float s1, float t1, float s2, float t2, qhandle_t hShader );	// 0 = white
	void	(*DrawTilePic)( float x, float y, float w, float h, qhandle_t hShader );
	void	(*DrawTilePicOffset)( float x, float y, float w, float h, qhandle_t hShader, int offsetX, int offsetY );

	// Draw images for cinematic rendering, pass as 32 bit rgba
	void	(*DrawStretchRaw) (int x, int y, int w, int h, int cols, int rows, const byte *data);
	void	(*DebugLine)( vec3_t start, vec3_t end, float r, float g, float b, float alpha );
	void	(*DrawBox)( float x, float y, float w, float h );
	void	(*AddBox)( float x, float y, float w, float h );

	void	(*BeginFrame)( stereoFrame_t stereoFrame );
	void	(*Scissor)( int x, int y, int w, int h );
	void	(*DrawLineLoop)( const vec2_t *points, int count, int stipple_factor, int stipple_mask );

	// if the pointers are not NULL, timing info will be returned
	void	(*EndFrame)( int *frontEndMsec, int *backEndMsec );

	int		(*MarkFragments)( int numPoints, const vec3_t *points, const vec3_t projection,
				   int maxPoints, vec3_t pointBuffer, int maxFragments, markFragment_t *fragmentBuffer );

	void	(*LerpTag)( orientation_t *tag,  qhandle_t model, int startFrame, int endFrame,
					 float frac, const char *tagName );
	void	(*ModelBounds)( qhandle_t model, vec3_t mins, vec3_t maxs );
	float	(*ModelRadius)( qhandle_t handle );
	int		(*GetHandle)( qhandle_t handle );
	void	(*FlushAll)( void );

	void	(*DrawString)( fontheader_t *font, const char *text, float x, float y, float angle, float hspacing,
				   float vspacing, float scalex, float scaley, int maxlen );
	float	(*GetFontHeight)( fontheader_t *font );
	float	(*GetFontStringWidth)( fontheader_t *font, const char *s );
	fontheader_t *(*LoadFont)( const char *name );

	void	(*SwipeBegin)( float thistime, float life, qhandle_t shader );
	void	(*SwipePoint)( vec3_t point1, vec3_t point2, float time );
	void	(*SwipeEnd)( void );

	void	(*SetRenderTime)( int t );
	void	(*GetRenderTime)( int *time, int *floatTime );

	float	(*Noise)( float x, float y, float z, float t );

	qboolean (*SetMode)( int mode, glconfig_t *config );
	void	(*SetFullscreen)( qboolean fullscreen, glconfig_t *config );

	int		(*GetShaderWidth)( qhandle_t hShader );
	int		(*GetShaderHeight)( qhandle_t hShader );
	char	*(*GetGraphicsInfo)( void );
#ifdef ALICE_VITA
	void	(*SyncRenderThread)( void );
#endif
} refexport_t;

//
// these are the functions imported by the refresh module
//
typedef struct {
	// print message on the local console
	void	(*Printf)( int printLevel, const char *fmt, ... );

	// abort the game
	void	(*Error)( int errorLevel, const char *fmt, ... );

	// milliseconds should only be used for profiling, never
	// for anything game related.  Get time from the refdef
	int		(*Milliseconds)( void );

	void	(*StaticClear)( void );
	void	*(*Hunk_Alloc)( int size );
	void	*(*Hunk_AllocateTempMemory)( int size );
	void	(*Hunk_FreeTempMemory)( void *block );

	// dynamic memory allocator for things that need to be freed
	void	*(*Malloc)( int bytes );
	void	(*Free)( void *buf );

	cvar_t	*(*Cvar_Get)( const char *name, const char *value, int flags );
	void	(*Cvar_Set)( const char *name, const char *value );
	void	(*Cmd_AddCommand)( const char *name, void( *cmd )( void ) );
	void	(*Cmd_RemoveCommand)( const char *name );
	int		(*Cmd_Argc)( void );
	char	*(*Cmd_Argv)( int i );
	void	(*Cmd_ExecuteText)( int exec_when, const char *text );

	// visualization for debugging collision detection
	void	(*CM_DrawDebugSurface)( void (*drawPoly)(int color, int numPoints, float *points) );

	int		(*FS_FOpenFileRead)( const char *qpath, fileHandle_t *file, qboolean uniqueFILE, qboolean quiet );
	int		(*FS_Read)( void *buffer, int len, fileHandle_t f );
	void	(*FS_FCloseFile)( fileHandle_t f );
	int		(*FS_Seek)( fileHandle_t f, long offset, int origin );

	// a -1 return means the file does not exist
	// NULL can be passed for buf to just determine existance
	int		(*FS_FileIsInPAK)( const char *name );
	int		(*FS_ReadFile)( const char *name, void **buf );
	void	(*FS_FreeFile)( void *buf );
	char	**(*FS_ListFiles)( const char *name, const char *extension, int *numfilesfound );
	void	(*FS_FreeFileList)( char **filelist );
	void	(*FS_WriteFile)( const char *qpath, const void *buffer, int size );

	void	*(*TIKI_GetAnim)( int index );
	struct dtiki_s *(*TIKI_GetTiki)( int handle );
	void	(*TIKI_FreeTiki)( int tikihandle );
	int		(*TIKI_RegisterTiki)( const char *name );
	void	(*TIKI_CalculateBounds)( int tikihandle, float scale, vec3_t mins, vec3_t maxs );
	float	(*TIKI_GlobalRadius)( int tikihandle );
	void	(*CM_BoxTrace)( trace_t *results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, int model, int brushmask, qboolean cylinder );
	const char *(*CM_EntityString)( void );
	void	(*SetPerformanceCounters)( int, int, int, int, int, int );
	qshared_t *(*GetSharedHandle)( void );
	debugline_t **debugLines;
	int		*numDebugLines;
} refimport_t;

// this is the only function actually exported at the linker level
// If the module can't init to a valid rendering state, NULL will be
// returned.
refexport_t*GetRefAPI( int apiVersion, refimport_t *rimp );

#endif	// __TR_PUBLIC_H
