// tr_init.c -- functions that are not called every frame

#include "tr_local.h"
#ifdef ALICE_VITA
#include "../../vita/save.h"
#endif

glconfig_t	glConfig;
glstate_t	glState;

static void GfxInfo_f( void );

cvar_t	*r_flareSize;
cvar_t	*r_flareFade;

cvar_t	*r_railWidth;
cvar_t	*r_railCoreWidth;
cvar_t	*r_railSegmentLength;

cvar_t	*r_ignoreFastPath;

cvar_t	*r_verbose;
cvar_t	*r_ignore;

cvar_t	*r_displayRefresh;

cvar_t	*r_detailTextures;

cvar_t	*r_znear;

cvar_t	*r_smp;
cvar_t	*r_showSmp;
cvar_t	*r_skipBackEnd;

cvar_t	*r_ignorehwgamma;
cvar_t	*r_measureOverdraw;

cvar_t	*r_fastsky;
cvar_t	*r_drawSun;
cvar_t	*r_dynamiclight;
cvar_t	*r_dlightBacks;

cvar_t	*r_lodbias;
cvar_t	*r_lodscale;

cvar_t	*r_norefresh;
cvar_t	*r_drawentities;
cvar_t	*r_drawworld;
cvar_t	*r_speeds;
cvar_t	*r_fullbright;
cvar_t	*r_novis;
cvar_t	*r_nocull;
cvar_t	*r_facePlaneCull;
cvar_t	*r_showcluster;
cvar_t	*r_nocurves;

cvar_t	*r_allowExtensions;

cvar_t	*r_ext_compressed_textures;
cvar_t	*r_ext_gamma_control;
cvar_t	*r_ext_multitexture;
cvar_t	*r_ext_compiled_vertex_array;
cvar_t	*r_ext_texture_env_add;

cvar_t	*r_ignoreGLErrors;
cvar_t	*r_logFile;

cvar_t	*r_stencilbits;
cvar_t	*r_depthbits;
cvar_t	*r_multisamples;
cvar_t	*r_supersample;
cvar_t	*r_colorbits;
cvar_t	*r_stereo;
cvar_t	*r_primitives;
cvar_t	*r_texturebits = NULL;

cvar_t	*r_drawBuffer;
cvar_t	*r_glDriver;
cvar_t	*r_lightmap;
cvar_t	*r_vertexLight;
cvar_t	*r_shadows;
cvar_t	*r_flares;
cvar_t	*r_mode;
cvar_t	*r_nobind = NULL;
cvar_t	*r_singleShader;
cvar_t	*r_roundImagesDown = NULL;
cvar_t	*r_colorMipLevels;
cvar_t	*r_picmip = NULL;
cvar_t	*r_showtris;
cvar_t	*r_showsky;
cvar_t	*r_shownormals;
cvar_t	*r_finish;
cvar_t	*r_clear;
cvar_t	*r_swapInterval;
cvar_t	*r_textureMode = NULL;
cvar_t	*r_textureAnisotropy;
cvar_t	*r_offsetFactor;
cvar_t	*r_offsetUnits;
cvar_t	*r_gamma;
cvar_t	*r_intensity;
cvar_t	*r_lockpvs;
cvar_t	*r_noportals;
cvar_t	*r_portalOnly;

cvar_t	*r_subdivisions;
cvar_t	*r_lodCurveError;

cvar_t	*r_fullscreen;
cvar_t	*r_noborder;

cvar_t	*r_customwidth;
cvar_t	*r_customheight;
cvar_t	*r_customaspect;

cvar_t	*r_overBrightBits;
cvar_t	*r_mapOverBrightBits;

cvar_t	*r_debugSurface;
cvar_t	*r_simpleMipMaps = NULL;

cvar_t	*r_showImages;

cvar_t	*r_ambientScale;
cvar_t	*r_directedScale;
cvar_t	*r_debugLight;
cvar_t	*r_debugSort;
cvar_t	*r_printShaders;

cvar_t	*r_ext_compressed_lightmaps;
cvar_t	*r_ext_texture_env_combine;
cvar_t	*r_numdebuglines;
cvar_t	*r_lerpmodels;
cvar_t	*r_fastdlights;
cvar_t	*r_showlod;
cvar_t	*r_drawsprites;
cvar_t	*r_showskel;
cvar_t	*r_stipplelines;
cvar_t	*r_light_lines;
cvar_t	*r_light_sun_line;
cvar_t	*r_light_int_scale;
cvar_t	*r_light_emphasize;
cvar_t	*r_light_emphasizePercent;
cvar_t	*r_light_nolight;
cvar_t	*r_skyportal;
cvar_t	*r_skyportal_origin;
cvar_t	*r_farplane;
cvar_t	*r_farplane_color;
cvar_t	*r_farplane_nocull;
cvar_t	*r_farplane_nofog;
cvar_t	*r_farplane_pulse;
cvar_t	*r_farplane_pulseFrequency;
cvar_t	*r_shaderlod;
cvar_t	*r_sunflare;
cvar_t	*r_place_sunflare;
cvar_t	*r_sunflare_inportalsky;
cvar_t	*r_lightcoronasize;
cvar_t	*r_useglfog;
cvar_t	*r_debuglines_depthmask;
cvar_t	*r_skelsubdivision;
extern cvar_t	*fps;
cvar_t	*r_toggle;

void ( APIENTRY * qglMultiTexCoord2fARB )( GLenum texture, GLfloat s, GLfloat t );
void ( APIENTRY * qglActiveTextureARB )( GLenum texture );
void ( APIENTRY * qglClientActiveTextureARB )( GLenum texture );

void ( APIENTRY * qglLockArraysEXT)( GLint, GLint);
void ( APIENTRY * qglUnlockArraysEXT) ( void );

void ( APIENTRY * qglGenFramebuffers )( GLsizei, GLuint * );
void ( APIENTRY * qglBindFramebuffer )( GLenum, GLuint );
void ( APIENTRY * qglFramebufferTexture2D )( GLenum, GLenum, GLenum, GLuint, GLint );
void ( APIENTRY * qglFramebufferRenderbuffer )( GLenum, GLenum, GLenum, GLuint );
GLenum ( APIENTRY * qglCheckFramebufferStatus )( GLenum );
void ( APIENTRY * qglGenRenderbuffers )( GLsizei, GLuint * );
void ( APIENTRY * qglBindRenderbuffer )( GLenum, GLuint );
void ( APIENTRY * qglRenderbufferStorage )( GLenum, GLenum, GLsizei, GLsizei );
void ( APIENTRY * qglBlitFramebuffer )( GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum );

int		qglTextureEnvCombineExists = 0;
float	qglMaxTextureAnisotropy = 0;
int		qglTextureNonPowerOfTwoExists = 0;

int		pc_imageTime;

static void AssertCvarRange( cvar_t *cv, float minVal, float maxVal, qboolean shouldBeIntegral )
{
	if ( shouldBeIntegral )
	{
		if ( ( int ) cv->value != cv->integer )
		{
			ri.Printf( PRINT_WARNING, "WARNING: cvar '%s' must be integral (%f)\n", cv->name, cv->value );
			ri.Cvar_Set( cv->name, va( "%d", cv->integer ) );
		}
	}

	if ( cv->value < minVal )
	{
		ri.Printf( PRINT_WARNING, "WARNING: cvar '%s' out of range (%f < %f)\n", cv->name, cv->value, minVal );
		ri.Cvar_Set( cv->name, va( "%f", minVal ) );
	}
	else if ( cv->value > maxVal )
	{
		ri.Printf( PRINT_WARNING, "WARNING: cvar '%s' out of range (%f > %f)\n", cv->name, cv->value, maxVal );
		ri.Cvar_Set( cv->name, va( "%f", maxVal ) );
	}
}


/*
==================
GL_CheckErrors
==================
*/
void GL_CheckErrors( void ) {
    int		err;
    char	s[64];

    err = qglGetError();
    if ( err == GL_NO_ERROR ) {
        return;
    }
    if ( r_ignoreGLErrors->integer ) {
        return;
    }
    switch( err ) {
        case GL_INVALID_ENUM:
            strcpy( s, "GL_INVALID_ENUM" );
            break;
        case GL_INVALID_VALUE:
            strcpy( s, "GL_INVALID_VALUE" );
            break;
        case GL_INVALID_OPERATION:
            strcpy( s, "GL_INVALID_OPERATION" );
            break;
        case GL_STACK_OVERFLOW:
            strcpy( s, "GL_STACK_OVERFLOW" );
            break;
        case GL_STACK_UNDERFLOW:
            strcpy( s, "GL_STACK_UNDERFLOW" );
            break;
        case GL_OUT_OF_MEMORY:
            strcpy( s, "GL_OUT_OF_MEMORY" );
            break;
        default:
            Com_sprintf( s, sizeof(s), "%i", err);
            break;
    }

    ri.Error( ERR_FATAL, "GL_CheckErrors: %s", s );
}


/*
** R_GetModeInfo
*/
typedef struct vidmode_s
{
    const char *description;
    int         width, height;
	float		pixelAspect;		// pixel width / height
} vidmode_t;

vidmode_t r_vidModes[] =
{
    { "Mode  0: 320x240",		320,	240,	1 },
    { "Mode  1: 400x300",		400,	300,	1 },
    { "Mode  2: 512x384",		512,	384,	1 },
    { "Mode  3: 640x480",		640,	480,	1 },
    { "Mode  4: 800x600",		800,	600,	1 },
    { "Mode  5: 960x720",		960,	720,	1 },
    { "Mode  6: 1024x768",		1024,	768,	1 },
    { "Mode  7: 1152x864",		1152,	864,	1 },
    { "Mode  8: 1280x1024",		1280,	1024,	1 },
    { "Mode  9: 1600x1200",		1600,	1200,	1 },
    { "Mode 10: 2048x1536",		2048,	1536,	1 },
    { "Mode 11: 856x480 (wide)",856,	480,	1 }
};
static int	s_numVidModes = ( sizeof( r_vidModes ) / sizeof( r_vidModes[0] ) );

qboolean R_GetModeInfo( int *width, int *height, float *windowAspect, int mode ) {
	vidmode_t	*vm;

    if ( mode < -1 ) {
        return qfalse;
	}
	if ( mode >= s_numVidModes ) {
		return qfalse;
	}

	if ( mode == -1 ) {
		*width = r_customwidth->integer;
		*height = r_customheight->integer;
		*windowAspect = r_customaspect->value;
		return qtrue;
	}

	vm = &r_vidModes[mode];

    *width  = vm->width;
    *height = vm->height;
    *windowAspect = (float)vm->width / ( vm->height * vm->pixelAspect );

    return qtrue;
}

/*
** R_ModeList_f
*/
static void R_ModeList_f( void )
{
	int i;

	ri.Printf( PRINT_ALL, "\n" );
	for ( i = 0; i < g_NumValidRes; i++ )
	{
		ri.Printf( PRINT_ALL, "Mode %2i: %ix%i\n", i, g_ValidResolutions[i].width, g_ValidResolutions[i].height );
	}
	ri.Printf( PRINT_ALL, "\n" );
}


/*
==================
R_ReadPixels
==================
*/
static void R_ReadPixels( int x, int y, int width, int height, byte *buffer ) {
#ifdef ALICE_VITA
	R_SyncRenderThread();
#endif
	if ( glState.supersampleFramebuffer ) {
		RB_ResolveSupersample();
	}

	qglReadPixels( x, y, width, height, GL_RGB, GL_UNSIGNED_BYTE, buffer );

	if ( glState.supersampleFramebuffer ) {
		qglBindFramebuffer( GL_FRAMEBUFFER, glState.supersampleFramebuffer );
	}
}

/*
==================
R_TakeScreenshot
==================
*/
void R_TakeScreenshot( int x, int y, int width, int height, char *fileName ) {
	byte		*buffer;
	int			i, c, temp;

	buffer = ri.Hunk_AllocateTempMemory(glConfig.vidWidth*glConfig.vidHeight*3+18);

	memset (buffer, 0, 18);
	buffer[2] = 2;		// uncompressed type
	buffer[12] = width & 255;
	buffer[13] = width >> 8;
	buffer[14] = height & 255;
	buffer[15] = height >> 8;
	buffer[16] = 24;	// pixel size

	R_ReadPixels( x, y, width, height, buffer+18 );

	// swap rgb to bgr
	c = 18 + width * height * 3;
	for (i=18 ; i<c ; i+=3) {
		temp = buffer[i];
		buffer[i] = buffer[i+2];
		buffer[i+2] = temp;
	}

	// gamma correct
	if ( ( tr.overbrightBits > 0 ) && glConfig.deviceSupportsGamma ) {
		R_GammaCorrect( buffer + 18, glConfig.vidWidth * glConfig.vidHeight * 3 );
	}

	ri.FS_WriteFile( fileName, buffer, c );

	ri.Hunk_FreeTempMemory( buffer );
}

/*
==================
R_ScreenshotFilename
==================
*/
void R_ScreenshotFilename( int lastNumber, char *fileName ) {
	int		a,b,c,d;

	if ( lastNumber < 0 || lastNumber > 9999 ) {
		Com_sprintf( fileName, MAX_OSPATH, "screenshots/shot9999.tga" );
		return;
	}

	a = lastNumber / 1000;
	lastNumber -= a*1000;
	b = lastNumber / 100;
	lastNumber -= b*100;
	c = lastNumber / 10;
	lastNumber -= c*10;
	d = lastNumber;

	Com_sprintf( fileName, MAX_OSPATH, "screenshots/shot%i%i%i%i.tga"
		, a, b, c, d );
}

void R_SepiaScreenShot( char *filename, int destwidth, int destheight ) {
	byte		*buffer;
	byte		*source;
	byte		*src, *dst;
	int			x, y;
	int			r, g, b;
	int			count;
	int			xx, yy;
	float		lum;
	int			i;
	int			width;

	width = glConfig.vidWidth;
	if ( glConfig.wideScreen ) {
		width = glConfig.vidHeight * 4 / 3;
	}

#ifdef ALICE_VITA
	if ( !glState.supersampleFramebuffer ) {
		R_SyncRenderThread();
		if ( Vita_SaveThumbnail( filename, width, destwidth, destheight ) )
			return;
	}
#endif
	source = ri.Hunk_AllocateTempMemory( width * glConfig.vidHeight * 3 );

	buffer = ri.Hunk_AllocateTempMemory( destwidth * destheight * 3 + 18 );
	memset (buffer, 0, 18);
	buffer[2] = 2;		// uncompressed type
	buffer[12] = destwidth & 255;
	buffer[13] = destwidth >> 8;
	buffer[14] = destheight & 255;
	buffer[15] = destheight >> 8;
	buffer[16] = 24;	// pixel size

	R_ReadPixels( ( glConfig.vidWidth - width ) / 2, 0, width, glConfig.vidHeight, source );

	// resample from source
	for ( y = 0 ; y < destheight ; y++ ) {
		for ( x = 0 ; x < destwidth ; x++ ) {
			r = g = b = 0;
			count = 0;
			for ( yy = y * glConfig.vidHeight / destheight ; yy < ( ( y + 1 ) * glConfig.vidHeight + destheight - 1 ) / destheight ; yy++ ) {
				for ( xx = x * width / destwidth ; xx < ( ( x + 1 ) * width + destwidth - 1 ) / destwidth ; xx++ ) {
					src = source + 3 * ( width * yy + xx );
					r += src[0];
					g += src[1];
					b += src[2];
					count++;
				}
			}
			if ( r > b && r > g ) {
				lum = r / count;
			} else if ( b > r && b > g ) {
				lum = b / count;
			} else {
				lum = g / count;
			}
			dst = buffer + 18 + 3 * ( y * destwidth + x );
			dst[0] = lum;
			dst[1] = lum;
			dst[2] = lum;
		}
	}

	for ( y = 0 ; y < destheight ; y++ ) {
		for ( x = 0 ; x < destwidth ; x++ ) {
			dst = buffer + 18 + 3 * ( y * destwidth + x );
			for ( i = 0 ; i < 3 ; i++ ) {
				if ( dst[i] * 2.55f > 255.0 ) {
					dst[i] = 255;
				} else {
					dst[i] *= 2.55f;
				}
			}
		}
	}

	ri.FS_WriteFile( filename, buffer, destwidth * destheight * 3 + 18 );

	ri.Hunk_FreeTempMemory( buffer );
	ri.Hunk_FreeTempMemory( source );
}

void R_ResampledScreenShot( char *filename, int destwidth, int destheight ) {
	byte		*buffer;
	byte		*source;
	byte		*src, *dst;
	int			x, y;
	int			r, g, b;
	float		xScale, yScale;
	int			xx, yy;

	source = ri.Hunk_AllocateTempMemory( glConfig.vidWidth * glConfig.vidHeight * 3 );

	buffer = ri.Hunk_AllocateTempMemory( destwidth * destheight * 3 + 18 );
	memset (buffer, 0, 18);
	buffer[2] = 2;		// uncompressed type
	buffer[12] = destwidth & 255;
	buffer[13] = destwidth >> 8;
	buffer[14] = destheight & 255;
	buffer[15] = destheight >> 8;
	buffer[16] = 24;	// pixel size

	R_ReadPixels( 0, 0, glConfig.vidWidth, glConfig.vidHeight, source );

	// resample from source
	xScale = ( float )glConfig.vidWidth / ( destwidth * 4 );
	yScale = ( float )glConfig.vidHeight / ( destheight * 3 );
	for ( y = 0 ; y < destheight ; y++ ) {
		for ( x = 0 ; x < destwidth ; x++ ) {
			r = g = b = 0;
			for ( yy = 0 ; yy < 3 ; yy++ ) {
				for ( xx = 0 ; xx < 4 ; xx++ ) {
					src = source + 3 * ( glConfig.vidWidth * (int)( (y*3+yy)*yScale ) + (int)( (x*4+xx)*xScale ) );
					r += src[0];
					g += src[1];
					b += src[2];
				}
			}
			dst = buffer + 18 + 3 * ( y * destwidth + x );
			dst[0] = b / 12;
			dst[1] = g / 12;
			dst[2] = r / 12;
		}
	}

	// gamma correct
	if ( ( tr.overbrightBits > 0 ) && glConfig.deviceSupportsGamma ) {
		R_GammaCorrect( buffer + 18, destwidth * destheight * 3 );
	}

	ri.FS_WriteFile( filename, buffer, destwidth * destheight * 3 + 18 );

	ri.Hunk_FreeTempMemory( buffer );
	ri.Hunk_FreeTempMemory( source );
}

/*
====================
R_LevelShot

levelshots are specialized 128*128 thumbnails for
the menu system, sampled down from full screen distorted images
====================
*/
void R_LevelShot( void ) {
	char		checkname[MAX_OSPATH];

	sprintf( checkname, "levelshots/%s.tga", tr.world->baseName );

	R_ResampledScreenShot( checkname, 128, 128 );

	ri.Printf( PRINT_ALL, "Wrote %s\n", checkname );
}

/*
==================
R_ScreenShot_f

screenshot
screenshot [silent]
screenshot [levelshot]
screenshot [filename]

Doesn't print the pacifier message if there is a second arg
==================
*/
void R_ScreenShot_f (void) {
	char	checkname[MAX_OSPATH];
	static	int	lastNumber = -1;
	qboolean	silent;
	char	tempStr[64];
	char	*name;
	int		width = 0, height = 0;

	if ( !strcmp( ri.Cmd_Argv(1), "levelshot" ) ) {
		R_LevelShot();
		return;
	}

	if ( !strcmp( ri.Cmd_Argv(1), "silent" ) ) {
		silent = qtrue;
	} else {
		silent = qfalse;
	}

	if ( ri.Cmd_Argc() >= 2 && !silent ) {
		// explicit filename
		name = ri.Cmd_Argv( 1 );
		if ( strchr( name, '/' ) ) {
			Q_strncpyz( checkname, name, MAX_OSPATH );
		} else {
			Com_sprintf( checkname, MAX_OSPATH, "screenshots/%s.tga", name );
		}

		if ( ri.Cmd_Argc() > 2 ) {
			width = atol( ri.Cmd_Argv( 2 ) );
			height = atol( ri.Cmd_Argv( 3 ) );
		}
	} else {
		// scan for a free filename

		// if we have saved a previous screenshot, don't scan
		// again, because recording demo avis can involve
		// thousands of shots
		if ( lastNumber == -1 ) {
			lastNumber = 0;
		}
		// scan for a free number
		for ( ; lastNumber <= 9999 ; lastNumber++ ) {
			R_ScreenshotFilename( lastNumber, checkname );

			if ( ri.FS_ReadFile( checkname, NULL ) <= 0 ) {
				break; // file doesn't exist
			}
		}

		if ( lastNumber == 10000 ) {
			ri.Printf (PRINT_ALL, "ScreenShot: Couldn't create a file\n");
			return;
 		}

		lastNumber++;
	}

	if ( width && height ) {
		R_SepiaScreenShot( checkname, width, height );
		return;
	}

	R_TakeScreenshot( 0, 0, glConfig.vidWidth, glConfig.vidHeight, checkname );

	if ( !silent ) {
		Com_sprintf( tempStr, sizeof( tempStr ), "centerprint \"Wrote %s\"\n", checkname );
		ri.Cmd_ExecuteText( EXEC_NOW, tempStr );
	}
}

//============================================================================

/*
** GL_SetDefaultState
*/
void GL_SetDefaultState( void )
{
	qglClearDepth( 1.0f );

	qglCullFace(GL_FRONT);

	qglColor4f (1,1,1,1);

	// initialize downstream texture unit if we're running
	// in a multitexture environment
	if ( qglActiveTextureARB ) {
		GL_SelectTexture( 1 );
		GL_TextureMode( r_textureMode ? r_textureMode->string : "GL_LINEAR_MIPMAP_NEAREST" );
		GL_TexEnv( GL_MODULATE );
		qglDisable( GL_TEXTURE_2D );
		GL_SelectTexture( 0 );
	}

	qglEnable(GL_TEXTURE_2D);
	GL_TextureMode( r_textureMode ? r_textureMode->string : "GL_LINEAR_MIPMAP_NEAREST" );
	GL_TexEnv( GL_MODULATE );

	qglShadeModel( GL_SMOOTH );
	qglDepthFunc( GL_LEQUAL );
	qglPixelStorei( GL_PACK_ALIGNMENT, 1 );

	// the vertex array is always enabled, but the color and texture
	// arrays are enabled and disabled around the compiled vertex array call
	qglEnableClientState (GL_VERTEX_ARRAY);

	//
	// make sure our GL state vector is set correctly
	//
	glState.glStateBits = GLS_DEPTHTEST_DISABLE | GLS_DEPTHMASK_TRUE;

	qglPolygonMode (GL_FRONT_AND_BACK, GL_FILL);
	qglDepthMask( GL_TRUE );
	qglDisable( GL_DEPTH_TEST );
	qglEnable( GL_SCISSOR_TEST );
	qglDisable( GL_CULL_FACE );
	qglDisable( GL_BLEND );

	qglFogf( GL_FOG_MODE, GL_LINEAR );
}


void AppendString( char *string, int maxlen, const char *fmt, ... ) {
	va_list		argptr;
	char		msg[4096];

	va_start( argptr, fmt );
	vsprintf( msg, fmt, argptr );
	va_end( argptr );

	if ( strlen( string ) + strlen( msg ) < maxlen - 1 ) {
		strcat( string, msg );
	}
}

static char	infostring[ 4096 ];

char *RE_GetGraphicsInfo( void ) {
	return infostring;
}

void BuildGfxInfo( char *buf )
{
	cvar_t *sys_cpustring = ri.Cvar_Get( "sys_cpustring", "", 0 );
	const char *enablestrings[] =
	{
		"disabled",
		"enabled"
	};
	const char *fsstrings[] =
	{
		"windowed",
		"fullscreen"
	};
	char	*p, *space;

	buf[0] = 0;
	AppendString( buf, 4096, "\nGL_VENDOR: %s\n", glConfig.vendor_string );
	AppendString( buf, 4096, "GL_RENDERER: %s\n", glConfig.renderer_string );
	AppendString( buf, 4096, "GL_VERSION: %s\n", glConfig.version_string );
	p = glConfig.extensions_string;
	while ( p ) {
		space = strchr( p, ' ' );
		if ( space ) {
			*space = 0;
		}
		if ( strlen( p ) > 1 ) {
			AppendString( buf, 4096, "GL_EXTENSIONS: %s\n", p );
		}
		if ( !space ) {
			break;
		}
		*space = ' ';
		p = space + 1;
	}
	AppendString( buf, 4096, "GL_MAX_TEXTURE_SIZE: %d\n", glConfig.maxTextureSize );
	AppendString( buf, 4096, "GL_MAX_ACTIVE_TEXTURES_ARB: %d\n", glConfig.maxActiveTextures );
	AppendString( buf, 4096, "\nPIXELFORMAT: color(%d-bits) Z(%d-bit) stencil(%d-bits)\n", glConfig.colorBits, glConfig.depthBits, glConfig.stencilBits );
	AppendString( buf, 4096, "MODE: %d, %d x %d %s hz:", r_mode->integer, glConfig.vidWidth, glConfig.vidHeight, fsstrings[r_fullscreen->integer == 1] );
	if ( glConfig.displayFrequency )
	{
		AppendString( buf, 4096, "%d\n", glConfig.displayFrequency );
	}
	else
	{
		AppendString( buf, 4096, "N/A\n" );
	}
	if ( glConfig.deviceSupportsGamma )
	{
		AppendString( buf, 4096, "GAMMA: hardware w/ %d overbright bits\n", tr.overbrightBits );
	}
	else
	{
		AppendString( buf, 4096, "GAMMA: software w/ %d overbright bits\n", tr.overbrightBits );
	}
	AppendString( buf, 4096, "CPU: %s\n", sys_cpustring->string );

	// rendering primitives
	{
		int		primitives;

		// default is to use triangles if compiled vertex arrays are present
		AppendString( buf, 4096, "rendering primitives: " );
		primitives = r_primitives->integer;
		if ( primitives == 0 ) {
			if ( qglLockArraysEXT ) {
				primitives = 2;
			} else {
				primitives = 1;
			}
		}
		if ( primitives == -1 ) {
			AppendString( buf, 4096, "none\n" );
		} else if ( primitives == 2 ) {
			AppendString( buf, 4096, "single glDrawElements\n" );
		} else if ( primitives == 1 ) {
			AppendString( buf, 4096, "multiple glArrayElement\n" );
		} else if ( primitives == 3 ) {
			AppendString( buf, 4096, "multiple glColor4ubv + glTexCoord2fv + glVertex3fv\n" );
		}
	}

	AppendString( buf, 4096, "texturemode: %s\n", r_textureMode->string );
	AppendString( buf, 4096, "picmip: %d\n", r_picmip->integer );
	AppendString( buf, 4096, "texture bits: %d\n", r_texturebits->integer );
	AppendString( buf, 4096, "multitexture: %s\n", enablestrings[qglActiveTextureARB != 0] );
	AppendString( buf, 4096, "compiled vertex arrays: %s\n", enablestrings[qglLockArraysEXT != 0 ] );
	AppendString( buf, 4096, "texenv add: %s\n", enablestrings[glConfig.textureEnvAddAvailable != 0] );
	AppendString( buf, 4096, "compressed textures: %s\n", enablestrings[glConfig.textureCompression!=TC_NONE] );
	if ( r_vertexLight->integer || glConfig.hardwareType == GLHW_PERMEDIA2 )
	{
		AppendString( buf, 4096, "HACK: using vertex lightmap approximation\n" );
	}
	if ( glConfig.hardwareType == GLHW_RAGEPRO )
	{
		AppendString( buf, 4096, "HACK: ragePro approximations\n" );
	}
	if ( glConfig.hardwareType == GLHW_RIVA128 )
	{
		AppendString( buf, 4096, "HACK: riva128 approximations\n" );
	}
	if ( glConfig.smpActive ) {
		AppendString( buf, 4096, "Using dual processor acceleration\n" );
	}
	if ( r_finish->integer ) {
		AppendString( buf, 4096, "Forcing glFinish\n" );
	}
}

/*
================
GfxInfo_f
================
*/
static void GfxInfo_f( void )
{
	BuildGfxInfo( infostring );
	ri.Printf( PRINT_ALL, infostring );
	ri.Cvar_Set( "r_gfxinfo", infostring );
}

qboolean R_SetMode( int mode, glconfig_t *config ) {
	qboolean	ret;

	ret = GLimp_ChangeMode( mode );
	memcpy( config, &glConfig, sizeof( glConfig ) );
	return ret;
}

void R_SetFullscreen( qboolean fullscreen, glconfig_t *config ) {
	GLimp_ChangeFullscreen( fullscreen );
	memcpy( config, &glConfig, sizeof( glConfig ) );
}

/*
===============
R_Register
===============
*/
void R_Register( void )
{
	//
	// latched and archived variables
	//
	r_glDriver = ri.Cvar_Get( "r_glDriver", "opengl32", CVAR_ARCHIVE | CVAR_LATCH );
	r_allowExtensions = ri.Cvar_Get( "r_allowExtensions", "1", CVAR_ARCHIVE | CVAR_LATCH );
	r_ext_compressed_textures = ri.Cvar_Get( "r_ext_compress_textures", "0", CVAR_ARCHIVE | CVAR_LATCH );
	r_ext_compressed_lightmaps = ri.Cvar_Get( "r_ext_compress_lightmaps", "0", CVAR_ARCHIVE | CVAR_LATCH );
	r_ext_gamma_control = ri.Cvar_Get( "r_ext_gamma_control", "1", CVAR_ARCHIVE | CVAR_LATCH );
	r_ext_multitexture = ri.Cvar_Get( "r_ext_multitexture", "1", CVAR_ARCHIVE | CVAR_LATCH );
	r_ext_compiled_vertex_array = ri.Cvar_Get( "r_ext_compiled_vertex_array", "1", CVAR_ARCHIVE | CVAR_LATCH );
	r_ext_texture_env_add = ri.Cvar_Get( "r_ext_texture_env_add", "1", CVAR_ARCHIVE | CVAR_LATCH );
	r_ext_texture_env_combine = ri.Cvar_Get( "r_ext_texture_env_combine", "0", CVAR_ARCHIVE );
	r_picmip = ri.Cvar_Get( "r_picmip", "0", CVAR_ARCHIVE | CVAR_LATCH );
	r_roundImagesDown = ri.Cvar_Get( "r_roundImagesDown", "0", CVAR_ARCHIVE | CVAR_LATCH );
	r_colorMipLevels = ri.Cvar_Get( "r_colorMipLevels", "0", CVAR_LATCH );
	AssertCvarRange( r_picmip, 0, 16, qtrue );
	r_detailTextures = ri.Cvar_Get( "r_detailtextures", "1", CVAR_ARCHIVE );
	r_texturebits = ri.Cvar_Get( "r_texturebits", "32", CVAR_ARCHIVE | CVAR_LATCH );
	r_colorbits = ri.Cvar_Get( "r_colorbits", "32", CVAR_ARCHIVE | CVAR_LATCH );
	r_stereo = ri.Cvar_Get( "r_stereo", "0", CVAR_ARCHIVE | CVAR_LATCH );
	r_stencilbits = ri.Cvar_Get( "r_stencilbits", "8", CVAR_ARCHIVE | CVAR_LATCH );
	r_depthbits = ri.Cvar_Get( "r_depthbits", "0", CVAR_ARCHIVE | CVAR_LATCH );
	r_multisamples = ri.Cvar_Get( "r_multisamples", "4", CVAR_ARCHIVE | CVAR_LATCH );
	r_supersample = ri.Cvar_Get( "r_supersample", "1", CVAR_ARCHIVE | CVAR_LATCH );
	r_overBrightBits = ri.Cvar_Get( "r_overBrightBits", "0", CVAR_ARCHIVE | CVAR_LATCH );
	r_ignorehwgamma = ri.Cvar_Get( "r_ignorehwgamma", "0", CVAR_ARCHIVE | CVAR_LATCH );
	r_mode = ri.Cvar_Get( "r_mode", "0", CVAR_ARCHIVE | CVAR_LATCH );
	r_fullscreen = ri.Cvar_Get( "r_fullscreen", "0", CVAR_ARCHIVE | CVAR_LATCH );
	r_noborder = ri.Cvar_Get( "r_noborder", "0", CVAR_ARCHIVE | CVAR_LATCH );
	r_customwidth = ri.Cvar_Get( "r_customwidth", "1280", CVAR_ARCHIVE | CVAR_LATCH );
	r_customheight = ri.Cvar_Get( "r_customheight", "720", CVAR_ARCHIVE | CVAR_LATCH );
	r_customaspect = ri.Cvar_Get( "r_customaspect", "1", CVAR_ARCHIVE | CVAR_LATCH );
	r_simpleMipMaps = ri.Cvar_Get( "r_simpleMipMaps", "1", CVAR_ARCHIVE | CVAR_LATCH );
	r_vertexLight = ri.Cvar_Get( "r_vertexLight", "0", CVAR_ARCHIVE | CVAR_LATCH );
	r_smp = ri.Cvar_Get( "r_smp", "0", CVAR_ARCHIVE | CVAR_LATCH );
	r_ignoreFastPath = ri.Cvar_Get( "r_ignoreFastPath", "0", CVAR_ARCHIVE | CVAR_LATCH );
	r_subdivisions = ri.Cvar_Get( "r_subdivisions", va( "%d", 4 ), CVAR_ARCHIVE | CVAR_LATCH );

	//
	// temporary latched variables that can only change over a restart
	//
	r_displayRefresh = ri.Cvar_Get( "r_displayRefresh", "0", CVAR_LATCH );
	AssertCvarRange( r_displayRefresh, 0, 200, qtrue );
	r_fullbright = ri.Cvar_Get( "r_fullbright", "0", CVAR_LATCH | CVAR_CHEAT );
	r_mapOverBrightBits = ri.Cvar_Get( "r_mapOverBrightBits", "0", CVAR_LATCH );
	r_intensity = ri.Cvar_Get( "r_intensity", "1", CVAR_LATCH );
	r_numdebuglines = ri.Cvar_Get( "g_numdebuglines", "4096", CVAR_LATCH );
	r_singleShader = ri.Cvar_Get( "r_singleShader", "0", CVAR_LATCH | CVAR_CHEAT );
	r_lerpmodels = ri.Cvar_Get( "r_lerpmodels", "1", 0 );

	//
	// archived variables that can change at any time
	//
	r_lodCurveError = ri.Cvar_Get( "r_lodCurveError", "4096", CVAR_ARCHIVE );
	r_lodbias = ri.Cvar_Get( "r_lodbias", "-2", CVAR_ARCHIVE );
	r_flares = ri.Cvar_Get( "r_flares", "0", CVAR_ARCHIVE );
	r_znear = ri.Cvar_Get( "r_znear", "4", CVAR_CHEAT );
	AssertCvarRange( r_znear, 0.001f, 200, qtrue );
	r_ignoreGLErrors = ri.Cvar_Get( "r_ignoreGLErrors", "1", CVAR_ARCHIVE );
	r_fastsky = ri.Cvar_Get( "r_fastsky", "0", CVAR_ARCHIVE );
	r_fastdlights = ri.Cvar_Get( "r_fastdlights", "0", CVAR_ARCHIVE );
	r_drawSun = ri.Cvar_Get( "r_drawSun", "0", CVAR_ARCHIVE );
	r_dynamiclight = ri.Cvar_Get( "r_dynamiclight", "1", CVAR_ARCHIVE );
	r_dlightBacks = ri.Cvar_Get( "r_dlightBacks", "1", CVAR_ARCHIVE );
	r_finish = ri.Cvar_Get( "r_finish", "0", CVAR_ARCHIVE );
	r_textureMode = ri.Cvar_Get( "r_textureMode", "GL_LINEAR_MIPMAP_LINEAR", CVAR_ARCHIVE );
	r_textureAnisotropy = ri.Cvar_Get( "r_textureAnisotropy", "16", CVAR_ARCHIVE );
	r_swapInterval = ri.Cvar_Get( "r_swapInterval", "1", CVAR_ARCHIVE );
	r_gamma = ri.Cvar_Get( "r_gamma", "1.016006", CVAR_ARCHIVE );
	r_facePlaneCull = ri.Cvar_Get( "r_facePlaneCull", "1", CVAR_ARCHIVE );
	r_railWidth = ri.Cvar_Get( "r_railWidth", "16", CVAR_ARCHIVE );
	r_railCoreWidth = ri.Cvar_Get( "r_railCoreWidth", "6", CVAR_ARCHIVE );
	r_railSegmentLength = ri.Cvar_Get( "r_railSegmentLength", "32", CVAR_ARCHIVE );
	r_primitives = ri.Cvar_Get( "r_primitives", "2", CVAR_ARCHIVE );
	r_ambientScale = ri.Cvar_Get( "r_ambientScale", "0.5", CVAR_CHEAT );
	r_directedScale = ri.Cvar_Get( "r_directedScale", "1", CVAR_CHEAT );

	//
	// temporary variables that can change at any time
	//
	r_showImages = ri.Cvar_Get( "r_showImages", "0", CVAR_TEMP );
	r_showlod = ri.Cvar_Get( "r_showlod", "0", CVAR_TEMP );
	r_debugLight = ri.Cvar_Get( "r_debuglight", "0", CVAR_TEMP );
	r_debugSort = ri.Cvar_Get( "r_debugSort", "0", CVAR_CHEAT );
	r_printShaders = ri.Cvar_Get( "r_printShaders", "0", 0 );
	r_nocurves = ri.Cvar_Get( "r_nocurves", "0", CVAR_CHEAT );
	r_drawworld = ri.Cvar_Get( "r_drawworld", "1", CVAR_CHEAT );
	r_lightmap = ri.Cvar_Get( "r_lightmap", "0", 0 );
	r_portalOnly = ri.Cvar_Get( "r_portalOnly", "0", CVAR_CHEAT );
	r_flareSize = ri.Cvar_Get( "r_flareSize", "40", CVAR_CHEAT );
	r_flareFade = ri.Cvar_Get( "r_flareFade", "7", CVAR_CHEAT );
	r_showSmp = ri.Cvar_Get( "r_showSmp", "0", CVAR_CHEAT );
	r_skipBackEnd = ri.Cvar_Get( "r_skipBackEnd", "0", CVAR_CHEAT );
	r_measureOverdraw = ri.Cvar_Get( "r_measureOverdraw", "0", CVAR_CHEAT );
	r_lodscale = ri.Cvar_Get( "r_lodscale", "5", 0 );
	r_norefresh = ri.Cvar_Get( "r_norefresh", "0", CVAR_CHEAT );
	r_drawentities = ri.Cvar_Get( "r_drawentities", "1", CVAR_CHEAT );
	r_drawsprites = ri.Cvar_Get( "r_drawsprites", "1", CVAR_CHEAT );
	r_ignore = ri.Cvar_Get( "r_ignore", "1", CVAR_CHEAT );
	r_nocull = ri.Cvar_Get( "r_nocull", "0", CVAR_CHEAT );
	r_novis = ri.Cvar_Get( "r_novis", "0", CVAR_CHEAT );
	r_showcluster = ri.Cvar_Get( "r_showcluster", "0", CVAR_CHEAT );
	r_speeds = ri.Cvar_Get( "r_speeds", "0", CVAR_CHEAT );
	r_verbose = ri.Cvar_Get( "r_verbose", "0", CVAR_CHEAT );
	r_logFile = ri.Cvar_Get( "r_logFile", "0", CVAR_CHEAT );
	r_debugSurface = ri.Cvar_Get( "r_debugSurface", "0", CVAR_CHEAT );
	r_nobind = ri.Cvar_Get( "r_nobind", "0", CVAR_CHEAT );
	r_showtris = ri.Cvar_Get( "r_showtris", "0", CVAR_CHEAT );
	r_showsky = ri.Cvar_Get( "r_showsky", "0", CVAR_CHEAT );
	r_shownormals = ri.Cvar_Get( "r_shownormals", "0", CVAR_CHEAT );
	r_showskel = ri.Cvar_Get( "r_showskel", "0", CVAR_CHEAT );
	r_clear = ri.Cvar_Get( "r_clear", "0", CVAR_CHEAT );
	r_offsetFactor = ri.Cvar_Get( "r_offsetfactor", "-1", CVAR_CHEAT );
	r_offsetUnits = ri.Cvar_Get( "r_offsetunits", "-2", CVAR_CHEAT );
	r_drawBuffer = ri.Cvar_Get( "r_drawBuffer", "GL_BACK", 0 );
	r_lockpvs = ri.Cvar_Get( "r_lockpvs", "0", CVAR_CHEAT );
	r_noportals = ri.Cvar_Get( "r_noportals", "0", CVAR_CHEAT );
	r_shadows = ri.Cvar_Get( "cg_shadows", "1", 0 );
	r_stipplelines = ri.Cvar_Get( "r_stipplelines", "1", CVAR_ARCHIVE );
	r_light_lines = ri.Cvar_Get( "r_light_lines", "0", CVAR_ARCHIVE );
	r_light_sun_line = ri.Cvar_Get( "r_light_sun_line", "0", CVAR_ARCHIVE );
	r_light_int_scale = ri.Cvar_Get( "r_light_int_scale", "0.05", CVAR_ARCHIVE );
	r_light_emphasize = ri.Cvar_Get( "r_light_emphasize", "0", 0 );
	r_light_emphasizePercent = ri.Cvar_Get( "r_light_emphasizePercent", "0", 0 );
	r_light_nolight = ri.Cvar_Get( "r_light_nolight", "0", CVAR_ARCHIVE );
	r_skyportal = ri.Cvar_Get( "r_skyportal", "0", 0 );
	r_skyportal_origin = ri.Cvar_Get( "r_skyportal_origin", "0 0 0", 0 );
	r_farplane = ri.Cvar_Get( "r_farplane", "0", 0 );
	r_farplane_color = ri.Cvar_Get( "r_farplane_color", ".5 .5 .5", 0 );
	r_farplane_nocull = ri.Cvar_Get( "r_farplane_nocull", "0", 0 );
	r_farplane_nofog = ri.Cvar_Get( "r_farplane_nofog", "0", 0 );
	r_farplane_pulse = ri.Cvar_Get( "r_farplane_pulse", "0", 0 );
	r_farplane_pulseFrequency = ri.Cvar_Get( "r_farplane_pulseFrequency", "0", 0 );
	r_shaderlod = ri.Cvar_Get( "r_shaderlod", "1", CVAR_ARCHIVE );
	r_skyportal = ri.Cvar_Get( "r_skyportal", "0", 0 );
	r_skyportal_origin = ri.Cvar_Get( "r_skyportal_origin", "0 0 0", 0 );
	r_sunflare = ri.Cvar_Get( "r_sunflare", "0", 0 );
	r_place_sunflare = ri.Cvar_Get( "r_place_sunflare", "0", 0 );
	r_sunflare_inportalsky = ri.Cvar_Get( "r_sunflare_inportalsky", "0", 0 );
	r_lightcoronasize = ri.Cvar_Get( "r_lightcoronasize", ".1", CVAR_ARCHIVE );
	r_useglfog = ri.Cvar_Get( "r_useglfog", "1", CVAR_ARCHIVE );
	r_debuglines_depthmask = ri.Cvar_Get( "r_debuglines_depthmask", "0", CVAR_ARCHIVE );
	r_skelsubdivision = ri.Cvar_Get( "r_skelsubdivision", "0", 0 );
	fps = ri.Cvar_Get( "fps", "0", 0 );
	r_toggle = ri.Cvar_Get( "r_toggle", "0", 0 );

	// make sure all the commands added here are also
	// removed in R_Shutdown
	ri.Cmd_AddCommand( "imagelist", R_ImageList_f );
	ri.Cmd_AddCommand( "shaderlist", R_ShaderList_f );
	ri.Cmd_AddCommand( "skinlist", R_SkinList_f );
	ri.Cmd_AddCommand( "modellist", R_Modellist_f );
	ri.Cmd_AddCommand( "modelist", R_ModeList_f );
	ri.Cmd_AddCommand( "screenshot", R_ScreenShot_f );
	ri.Cmd_AddCommand( "gfxinfo", GfxInfo_f );

	pc_imageTime = 0;
}

void R_InitExtensions( void ) {
	if ( qglTextureEnvCombineExists ) {
		glState.texEnvCombine = 0;
		glState.multitextureEnv = 0;
		qglTexEnvf( GL_TEXTURE_ENV, GL_COMBINE_RGB_ARB, GL_INTERPOLATE_ARB );
		qglTexEnvf( GL_TEXTURE_ENV, GL_COMBINE_ALPHA_ARB, GL_MODULATE );
		qglTexEnvf( GL_TEXTURE_ENV, GL_SOURCE0_RGB_ARB, GL_PRIMARY_COLOR_ARB );
		qglTexEnvf( GL_TEXTURE_ENV, GL_OPERAND0_RGB_ARB, GL_SRC_COLOR );
		qglTexEnvf( GL_TEXTURE_ENV, GL_SOURCE1_RGB_ARB, GL_TEXTURE );
		qglTexEnvf( GL_TEXTURE_ENV, GL_OPERAND1_RGB_ARB, GL_SRC_COLOR );
		qglTexEnvf( GL_TEXTURE_ENV, GL_SOURCE2_RGB_ARB, GL_PRIMARY_COLOR_ARB );
		qglTexEnvf( GL_TEXTURE_ENV, GL_OPERAND2_RGB_ARB, GL_SRC_ALPHA );
	}
}

/*
===============
RE_Shutdown
===============
*/
void RE_Shutdown( qboolean destroyWindow ) {

	ri.Printf( PRINT_ALL, "RE_Shutdown( %i )\n", destroyWindow );

	ri.Cmd_RemoveCommand ("modellist");
	ri.Cmd_RemoveCommand ("screenshot");
	ri.Cmd_RemoveCommand ("imagelist");
	ri.Cmd_RemoveCommand ("shaderlist");
	ri.Cmd_RemoveCommand ("skinlist");
	ri.Cmd_RemoveCommand ("gfxinfo");
	ri.Cmd_RemoveCommand( "modelist" );

	if ( tr.registered ) {
		R_SyncRenderThread();
#ifdef ALICE_VITA
		RB_VitaStopSkin();
#endif
		R_ShutdownCommandBuffers();
		R_DeleteTextures();
		GLimp_Suspend();
	}

	tr.registered = qfalse;

	R_ShutdownShaders();

	if ( backEndData[0] ) {
		ri.Free( backEndData[0] );
		backEndData[0] = NULL;
	}
	if ( backEndData[1] ) {
		ri.Free( backEndData[1] );
		backEndData[1] = NULL;
	}

	R_FreeModels();

	// shut down platform specific OpenGL stuff
	if ( destroyWindow ) {
		GLimp_Shutdown();
	}

	ri.StaticClear();
}

void RE_SetRenderTime( int t ) {
#ifdef ALICE_VITA
	tr.renderTime = t;
	if ( glConfig.smpActive ) {
		setRenderTimeCommand_t *cmd = (setRenderTimeCommand_t *)R_GetCommandBuffer( sizeof( *cmd ) );
		if ( cmd ) {
			cmd->commandId = RC_SET_RENDER_TIME;
			cmd->time = t;
			return;
		}
		R_SyncRenderThread();
	}
#endif
	backEnd.refdef.time = t;
	backEnd.refdef.floatTime = t / 1000.0;
	R_UpdateGhostTextures();
}

void RE_GetRenderTime( int *time, int *floatTime ) {
#ifdef ALICE_VITA
	if ( glConfig.smpActive ) {
		*time = tr.renderTime;
		*floatTime = tr.renderTime / 1000.0;
		return;
	}
#endif
	*time = backEnd.refdef.time;
	*floatTime = backEnd.refdef.floatTime;
}

/*
** R_CreateFramebuffer
*/
static GLuint R_CreateFramebuffer( int width, int height )
{
	GLuint	framebuffer;
	GLuint	renderbuffer;

	qglGenFramebuffers( 1, &framebuffer );
	qglBindFramebuffer( GL_FRAMEBUFFER, framebuffer );

	qglGenRenderbuffers( 1, &renderbuffer );
	qglBindRenderbuffer( GL_RENDERBUFFER, renderbuffer );
	qglRenderbufferStorage( GL_RENDERBUFFER, GL_RGB8, width, height );
	qglFramebufferRenderbuffer( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, renderbuffer );

	qglGenRenderbuffers( 1, &renderbuffer );
	qglBindRenderbuffer( GL_RENDERBUFFER, renderbuffer );
	qglRenderbufferStorage( GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height );
	qglFramebufferRenderbuffer( GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, renderbuffer );

	qglBindRenderbuffer( GL_RENDERBUFFER, 0 );

	if ( qglCheckFramebufferStatus( GL_FRAMEBUFFER ) != GL_FRAMEBUFFER_COMPLETE )
	{
		return 0;
	}

	return framebuffer;
}

/*
** R_InitSupersample
*/
static void R_InitSupersample( void )
{
	GLint	maxSize;

	glState.supersample = 1;
	glState.supersampleFramebuffer = 0;

	if ( r_supersample->integer < 2 )
	{
		return;
	}

	if ( !qglBindFramebuffer )
	{
		ri.Cvar_Set( "r_supersample", "1" );
		return;
	}

	if ( r_supersample->integer > 2 )
	{
		ri.Cvar_Set( "r_supersample", "2" );
	}

	qglGetIntegerv( GL_MAX_RENDERBUFFER_SIZE, &maxSize );

	if ( glConfig.vidWidth * 2 <= maxSize && glConfig.vidHeight * 2 <= maxSize )
	{
		glState.supersampleFramebuffer = R_CreateFramebuffer( glConfig.vidWidth * 2, glConfig.vidHeight * 2 );
	}

	if ( !glState.supersampleFramebuffer )
	{
		qglBindFramebuffer( GL_FRAMEBUFFER, 0 );
		ri.Printf( PRINT_ALL, "...not using supersampling\n" );
		ri.Cvar_Set( "r_supersample", "1" );
		return;
	}

	glState.supersample = 2;
	ri.Printf( PRINT_ALL, "...using %ix supersampling\n", glState.supersample );
}

/*
** InitOpenGL
**
** This function is responsible for initializing a valid OpenGL subsystem.  This
** is done by calling GLimp_Init (which gives us a working OGL subsystem) then
** setting variables, checking GL constants, and reporting the gfx system config
** to the user.
*/
static void InitOpenGL( void )
{
	//
	// initialize OS specific portions of the renderer
	//
	// GLimp_Init directly or indirectly references the following cvars:
	//		- r_fullscreen
	//		- r_glDriver
	//		- r_mode
	//		- r_(color|depth|stencil)bits
	//		- r_ignorehwgamma
	//		- r_gamma
	//

	if ( glConfig.vidWidth == 0 )
	{
		GLimp_Init();
		R_InitSupersample();
	}

	if ( glConfig.maxTextureSize <= 0 )
	{
		GLint		temp;

		// OpenGL driver constants
		qglGetIntegerv( GL_MAX_TEXTURE_SIZE, &temp );
		glConfig.maxTextureSize = temp;

		// stubbed or broken drivers may have reported 0...
		if ( glConfig.maxTextureSize <= 0 )
		{
			glConfig.maxTextureSize = 0;
		}
	}

	// init command buffers and SMP
	R_InitCommandBuffers();

	// print info
	GfxInfo_f();

	// set default state
	GL_SetDefaultState();
}

/*
===============
R_Init
===============
*/
void R_Init( void ) {
	int	err;
	int i;

	ri.Printf( PRINT_ALL, "----- R_Init -----\n" );

	// clear all our internal state
	memset( &tr, 0, sizeof( tr ) );
	memset( &backEnd, 0, sizeof( backEnd ) );
	memset( &tess, 0, sizeof( tess ) );

	Swap_Init();

	if ( (int)tess.xyz & 15 ) {
		Com_Printf( "WARNING: tess.xyz not 16 byte aligned\n" );
	}
	memset( tess.constantColor255, 255, sizeof( tess.constantColor255 ) );

	tr.worldEntity.e.shaderRGBA[0] = 255;
	tr.worldEntity.e.shaderRGBA[1] = 0;
	tr.worldEntity.e.shaderRGBA[2] = 255;
	tr.worldEntity.e.shaderRGBA[3] = 255;

	//
	// init function tables
	//
	for ( i = 0; i < FUNCTABLE_SIZE; i++ )
	{
		tr.sinTable[i]		= sin( DEG2RAD( i * 360.0f / ( ( float ) ( FUNCTABLE_SIZE - 1 ) ) ) );
		tr.squareTable[i]	= ( i < FUNCTABLE_SIZE/2 ) ? 1.0f : -1.0f;
		tr.sawToothTable[i] = (float)i / FUNCTABLE_SIZE;
		tr.inverseSawToothTable[i] = 1.0f - tr.sawToothTable[i];

		if ( i < FUNCTABLE_SIZE / 2 )
		{
			if ( i < FUNCTABLE_SIZE / 4 )
			{
				tr.triangleTable[i] = ( float ) i / ( FUNCTABLE_SIZE / 4 );
			}
			else
			{
				tr.triangleTable[i] = 1.0f - tr.triangleTable[i-FUNCTABLE_SIZE / 4];
			}
		}
		else
		{
			tr.triangleTable[i] = -tr.triangleTable[i-FUNCTABLE_SIZE/2];
		}
	}

	tr.initTime = ri.Milliseconds();
	if ( !tr.initTime ) {
		tr.initTime = -1;
	}

	R_InitFogTable();

	R_NoiseInit();

	R_Sky_Init();

	R_Register();

	backEndData[0] = ri.Malloc( sizeof( *backEndData[0] ) );
	if ( r_smp->integer ) {
		backEndData[1] = ri.Malloc( sizeof( *backEndData[1] ) );
	} else {
		backEndData[1] = NULL;
	}
	R_ToggleSmpFrame();

	GLimp_Resume();

	InitOpenGL();

	R_InitExtensions();

	R_InitImages();

	R_StartupShaders();

	R_InitSkins();

	R_ModelInit();

	GLimp_Suspend();

	err = qglGetError();
	if ( err != GL_NO_ERROR )
		ri.Printf (PRINT_ALL, "glGetError() = 0x%x\n", err);

	ri.Printf( PRINT_ALL, "----- finished R_Init -----\n" );
}

/*
@@@@@@@@@@@@@@@@@@@@@
GetRefAPI

@@@@@@@@@@@@@@@@@@@@@
*/
refexport_t *GetRefAPI ( int apiVersion, refimport_t *rimp ) {
	static refexport_t	re;

	ri = *rimp;

	memset( &re, 0, sizeof( re ) );

	if ( apiVersion != REF_API_VERSION ) {
		ri.Printf(PRINT_ALL, "Mismatched REF_API_VERSION: expected %i, got %i\n",
			REF_API_VERSION, apiVersion );
		return NULL;
	}

	R_Init();

	// the RE_ functions are Renderer Entry points

	re.Shutdown = RE_Shutdown;

	re.BeginRegistration = RE_BeginRegistration;
	re.EndRegistration = RE_EndRegistration;
	re.RegisterModel = RE_RegisterModel;
	re.RegisterSkin = RE_RegisterSkin;
	re.RegisterShader = RE_RegisterShader;
	re.RegisterShaderNoMip = RE_RegisterShaderNoMip;
	re.RefreshShaderNoMip = RE_RefreshShaderNoMip;
	re.RefreshStaticShaderNoMip = RE_RefreshStaticShaderNoMip;
	re.LoadWorld = RE_LoadWorldMap;
	re.LoadFont = R_LoadFont;
	re.SetWorldVisData = RE_SetWorldVisData;

	re.BeginFrame = RE_BeginFrame;
	re.EndFrame = RE_EndFrame;

	re.MarkFragments = R_MarkFragments;
	re.LerpTag = R_LerpTag;
	re.ModelBounds = R_ModelBounds;
	re.ModelRadius = R_ModelRadius;

	re.ClearScene = RE_ClearScene;
	re.AddRefEntityToScene = RE_AddRefEntityToScene;
	re.AddRefSpriteToScene = RE_AddRefSpriteToScene;
	re.AddPolyToScene = RE_AddPolyToScene;
	re.AddLightToScene = RE_AddLightToScene;
	re.RenderScene = RE_RenderScene;
	re.GetRenderEntity = RE_GetRenderEntity;
	re.SavePerformanceCounters = R_SavePerformanceCounters;
	re.GetHandle = TIKI_GetHandle;
	re.FlushAll = TIKI_FlushAll;

	re.SetColor = Draw_SetColor;
	re.DrawStretchPic = Draw_StretchPic;
	re.DrawStretchRaw = RE_StretchRaw;
	re.DebugLine = R_DebugLine;
	re.DrawTilePic = Draw_TilePic;
	re.DrawTilePicOffset = Draw_TilePicOffset;
	re.DrawBox = DrawBox;
	re.AddBox = AddBox;
	re.Set2DWindow = Set2DWindow;
	re.SetFull2DWindow = SetFull2DWindow;
	re.Scissor = RE_Scissor;
	re.DrawLineLoop = DrawLineLoop;

	re.DrawString = R_DrawString;
	re.GetFontHeight = R_GetFontHeight;
	re.GetFontStringWidth = R_GetFontStringWidth;

	re.SwipeBegin = RE_SwipeBegin;
	re.SwipePoint = RE_SwipePoint;
	re.SwipeEnd = RE_SwipeEnd;

	re.SetRenderTime = RE_SetRenderTime;
	re.GetRenderTime = RE_GetRenderTime;
	re.Noise = R_NoiseGet4f;

	re.SetMode = R_SetMode;
	re.SetFullscreen = R_SetFullscreen;

	re.GetShaderHeight = RE_GetShaderHeight;
	re.GetShaderWidth = RE_GetShaderWidth;
	re.GetGraphicsInfo = RE_GetGraphicsInfo;
#ifdef ALICE_VITA
	re.SyncRenderThread = R_SyncRenderThread;
#endif

	return &re;
}
