#include "tr_local.h"

float	r_colorWhite[4] = { 1, 1, 1, 1 };

#ifdef ALICE_VITA
void RB_ExecuteSetColor( const byte color[4] ) {
	backEnd.color2D[0] = color[0];
	backEnd.color2D[1] = color[1];
	backEnd.color2D[2] = color[2];
	backEnd.color2D[3] = color[3];
	qglColor4ubv( backEnd.color2D );
}

void RB_ExecuteStretchPic( float x, float y, float w, float h, float s1, float t1, float s2, float t2, shader_t *shader ) {
	if ( w <= 0 ) {
		w = shader->stages[ 0 ]->bundle[ 0 ].image[ 0 ]->width;
		h = shader->stages[ 0 ]->bundle[ 0 ].image[ 0 ]->height;
	}
	RB_Color4f( backEnd.color2D[ 0 ], backEnd.color2D[ 1 ], backEnd.color2D[ 2 ], backEnd.color2D[ 3 ] );
	RB_BeginSurface( shader, 0 );
	RB_Texcoord2f( s1, t1 );
	RB_Vertex3f( x, y, 0 );
	RB_Texcoord2f( s2, t1 );
	RB_Vertex3f( x + w, y, 0 );
	RB_Texcoord2f( s1, t2 );
	RB_Vertex3f( x, y + h, 0 );
	RB_Texcoord2f( s2, t2 );
	RB_Vertex3f( x + w, y + h, 0 );
	RB_StreamEnd();
}

void RB_ExecuteTilePic( float x, float y, float w, float h, int offsetX, int offsetY, shader_t *shader ) {
	float picw, pich;
	if ( w <= 0 ) {
		w = shader->stages[ 0 ]->bundle[ 0 ].image[ 0 ]->width;
		h = shader->stages[ 0 ]->bundle[ 0 ].image[ 0 ]->height;
	}
	picw = shader->stages[ 0 ]->bundle[ 0 ].image[ 0 ]->uploadWidth;
	pich = shader->stages[ 0 ]->bundle[ 0 ].image[ 0 ]->uploadHeight;

	RB_Color4f( backEnd.color2D[ 0 ], backEnd.color2D[ 1 ], backEnd.color2D[ 2 ], backEnd.color2D[ 3 ] );
	RB_StreamBegin( shader, 0 );
	RB_Texcoord2f( x / picw, y / pich );
	RB_Vertex2f( x + offsetX, y + offsetY );
	RB_Texcoord2f( ( x + w ) / picw, y / pich );
	RB_Vertex2f( x + offsetX + w, y + offsetY );
	RB_Texcoord2f( x / picw, ( y + h ) / pich );
	RB_Vertex2f( x + offsetX, y + offsetY + h );
	RB_Texcoord2f( ( x + w ) / picw, ( y + h ) / pich );
	RB_Vertex2f( x + offsetX + w, y + offsetY + h );
	RB_StreamEnd();
}

void RB_ExecuteAddBox( float x, float y, float w, float h ) {
	qglColor4ubv( backEnd.color2D );
	qglDisable( GL_TEXTURE_2D );
	GL_State( GLS_DEPTHTEST_DISABLE | GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE );
	qglBegin( GL_QUADS );
	qglVertex2f( x, y );
	qglVertex2f( x + w, y );
	qglVertex2f( x + w, y + h );
	qglVertex2f( x, y + h );
	qglEnd();
	qglEnable( GL_TEXTURE_2D );
}

void RB_ExecuteDrawBox( float x, float y, float w, float h ) {
	qglColor4ubv( backEnd.color2D );
	qglDisable( GL_TEXTURE_2D );
	GL_State( GLS_DEPTHTEST_DISABLE | GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA );
	qglBegin( GL_QUADS );
	qglVertex2f( x, y );
	qglVertex2f( x + w, y );
	qglVertex2f( x + w, y + h );
	qglVertex2f( x, y + h );
	qglEnd();
	qglEnable( GL_TEXTURE_2D );
}

void RB_ExecuteSet2DWindow( int x, int y, int w, int h, float left, float right, float bottom, float top, float n, float f ) {
	vita_scissor2d_set_window( &backEnd.scissor2D, x, y, w, h, left, right, bottom, top );
	qglViewport( x * glState.supersample, y * glState.supersample, w * glState.supersample, h * glState.supersample );
	qglScissor( x * glState.supersample, y * glState.supersample, w * glState.supersample, h * glState.supersample );
	qglMatrixMode( GL_PROJECTION );
	qglLoadIdentity();
	qglOrtho( left, right, bottom, top, n, f );
	qglMatrixMode( GL_MODELVIEW );
	qglLoadIdentity();

	GL_State( GLS_DEPTHTEST_DISABLE | GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA );
	qglEnable( GL_BLEND );
	qglDisable( GL_CULL_FACE );
	qglDisable( GL_CLIP_PLANE0 );

	if ( !backEnd.projection2D ) {
		backEnd.projection2D = qtrue;
	}
}

void RB_ExecuteScissor( int x, int y, int width, int height ) {
	vita_scissor2d_set_rect( &backEnd.scissor2D, x, y, width, height );
	qglEnable( GL_SCISSOR_TEST );
	qglScissor( x * glState.supersample, y * glState.supersample, width * glState.supersample, height * glState.supersample );
}
#endif

void Draw_SetColor( const float *rgba ) {
	if ( !rgba ) {
		rgba = r_colorWhite;
	}

#ifdef ALICE_VITA
	if ( glConfig.smpActive ) {
		setColorCommand_t *cmd = R_GetCommandBuffer( sizeof( *cmd ) );
		if ( cmd ) {
			cmd->commandId = RC_SET_COLOR;
			cmd->color[0] = tr.identityLightByte * rgba[0];
			cmd->color[1] = tr.identityLightByte * rgba[1];
			cmd->color[2] = tr.identityLightByte * rgba[2];
			cmd->color[3] = 255.0 * rgba[3];
			return;
		}
		R_SyncRenderThread();
	}
#endif

	backEnd.color2D[0] = tr.identityLightByte * rgba[0];
	backEnd.color2D[1] = tr.identityLightByte * rgba[1];
	backEnd.color2D[2] = tr.identityLightByte * rgba[2];
	backEnd.color2D[3] = 255.0 * rgba[3];

	qglColor4ubv( backEnd.color2D );
}

void Draw_StretchPic( float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t hShader ) {
	shader_t	*shader;

	if ( !hShader ) {
		shader = tr.defaultShader;
	} else {
		shader = R_GetShaderByHandle( hShader );
	}

#ifdef ALICE_VITA
	if ( glConfig.smpActive ) {
		stretchPicCommand_t *cmd = R_GetCommandBuffer( sizeof( *cmd ) );
		if ( cmd ) {
			cmd->commandId = RC_STRETCH_PIC;
			cmd->x = x; cmd->y = y; cmd->w = w; cmd->h = h;
			cmd->s1 = s1; cmd->t1 = t1; cmd->s2 = s2; cmd->t2 = t2;
			cmd->shader = shader;
			return;
		}
	}
#endif

	R_SyncRenderThread();

	if ( w <= 0 ) {
		w = shader->stages[ 0 ]->bundle[ 0 ].image[ 0 ]->width;
		h = shader->stages[ 0 ]->bundle[ 0 ].image[ 0 ]->height;
	}

	RB_Color4f( backEnd.color2D[ 0 ], backEnd.color2D[ 1 ], backEnd.color2D[ 2 ], backEnd.color2D[ 3 ] );
	RB_BeginSurface( shader, 0 );
	RB_Texcoord2f( s1, t1 );
	RB_Vertex3f( x, y, 0 );
	RB_Texcoord2f( s2, t1 );
	RB_Vertex3f( x + w, y, 0 );
	RB_Texcoord2f( s1, t2 );
	RB_Vertex3f( x, y + h, 0 );
	RB_Texcoord2f( s2, t2 );
	RB_Vertex3f( x + w, y + h, 0 );
	RB_StreamEnd();
	GLimp_Suspend();
}

void Draw_TilePic( float x, float y, float w, float h, qhandle_t hShader ) {
	shader_t	*shader;
	float		picw, pich;

	if ( !hShader ) {
		shader = tr.defaultShader;
	} else {
		shader = R_GetShaderByHandle( hShader );
	}

#ifdef ALICE_VITA
	if ( glConfig.smpActive ) {
		tilePicCommand_t *cmd = R_GetCommandBuffer( sizeof( *cmd ) );
		if ( cmd ) {
			cmd->commandId = RC_TILE_PIC;
			cmd->x = x; cmd->y = y; cmd->w = w; cmd->h = h;
			cmd->offsetX = 0; cmd->offsetY = 0;
			cmd->shader = shader;
			return;
		}
	}
#endif

	R_SyncRenderThread();

	if ( w <= 0 ) {
		w = shader->stages[ 0 ]->bundle[ 0 ].image[ 0 ]->width;
		h = shader->stages[ 0 ]->bundle[ 0 ].image[ 0 ]->height;
	}

	picw = shader->stages[ 0 ]->bundle[ 0 ].image[ 0 ]->uploadWidth;
	pich = shader->stages[ 0 ]->bundle[ 0 ].image[ 0 ]->uploadHeight;

	RB_Color4f( backEnd.color2D[ 0 ], backEnd.color2D[ 1 ], backEnd.color2D[ 2 ], backEnd.color2D[ 3 ] );
	RB_StreamBegin( shader, 0 );
	RB_Texcoord2f( x / picw, y / pich );
	RB_Vertex2f( x, y );
	RB_Texcoord2f( ( x + w ) / picw, y / pich );
	RB_Vertex2f( x + w, y );
	RB_Texcoord2f( x / picw, ( y + h ) / pich );
	RB_Vertex2f( x, y + h );
	RB_Texcoord2f( ( x + w ) / picw, ( y + h ) / pich );
	RB_Vertex2f( x + w, y + h );
	RB_StreamEnd();
	GLimp_Suspend();
}

void Draw_TilePicOffset( float x, float y, float w, float h, qhandle_t hShader, int offsetX, int offsetY ) {
	shader_t	*shader;
	float		picw, pich;

	if ( !hShader ) {
		shader = tr.defaultShader;
	} else {
		shader = R_GetShaderByHandle( hShader );
	}

#ifdef ALICE_VITA
	if ( glConfig.smpActive ) {
		tilePicCommand_t *cmd = R_GetCommandBuffer( sizeof( *cmd ) );
		if ( cmd ) {
			cmd->commandId = RC_TILE_PIC;
			cmd->x = x; cmd->y = y; cmd->w = w; cmd->h = h;
			cmd->offsetX = offsetX; cmd->offsetY = offsetY;
			cmd->shader = shader;
			return;
		}
	}
#endif

	R_SyncRenderThread();

	if ( w <= 0 ) {
		w = shader->stages[ 0 ]->bundle[ 0 ].image[ 0 ]->width;
		h = shader->stages[ 0 ]->bundle[ 0 ].image[ 0 ]->height;
	}

	picw = shader->stages[ 0 ]->bundle[ 0 ].image[ 0 ]->uploadWidth;
	pich = shader->stages[ 0 ]->bundle[ 0 ].image[ 0 ]->uploadHeight;

	RB_Color4f( backEnd.color2D[ 0 ], backEnd.color2D[ 1 ], backEnd.color2D[ 2 ], backEnd.color2D[ 3 ] );
	RB_StreamBegin( shader, 0 );
	RB_Texcoord2f( x / picw, y / pich );
	RB_Vertex2f( x + offsetX, y + offsetY );
	RB_Texcoord2f( ( x + w ) / picw, y / pich );
	RB_Vertex2f( x + offsetX + w, y + offsetY );
	RB_Texcoord2f( x / picw, ( y + h ) / pich );
	RB_Vertex2f( x + offsetX, y + offsetY + h );
	RB_Texcoord2f( ( x + w ) / picw, ( y + h ) / pich );
	RB_Vertex2f( x + offsetX + w, y + offsetY + h );
	RB_StreamEnd();
	GLimp_Suspend();
}

void RE_StretchRaw (int x, int y, int w, int h, int cols, int rows, const byte *data) {
	int			i, j;

	R_SyncRenderThread();

	// make sure rows and cols are powers of 2
	for ( i = 0 ; ( 1 << i ) < cols ; i++ ) {
	}
	for ( j = 0 ; ( 1 << j ) < rows ; j++ ) {
	}
	if ( ( 1 << i ) != cols || ( 1 << j ) != rows) {
		ri.Error (ERR_DROP, "Draw_StretchRaw: size not a power of 2: %i by %i", cols, rows);
	}

	GL_Bind( tr.scratchImage );

	tr.scratchImage->width = tr.scratchImage->uploadWidth = cols;
	tr.scratchImage->height = tr.scratchImage->uploadHeight = rows;
	qglTexImage2D( GL_TEXTURE_2D, 0, 3, cols, rows, 0, GL_RGBA, GL_UNSIGNED_BYTE, data );
	qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
	qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );

	qglBegin (GL_QUADS);
	qglTexCoord2f ( 0.5 / cols,  0.5 / rows );
	qglVertex2f (x, y);
	qglTexCoord2f ( ( cols - 0.5 ) / cols ,  0.5 / rows );
	qglVertex2f (x+w, y);
	qglTexCoord2f ( ( cols - 0.5 ) / cols, ( rows - 0.5 ) / rows );
	qglVertex2f (x+w, y+h);
	qglTexCoord2f ( 0.5 / cols, ( rows - 0.5 ) / rows );
	qglVertex2f (x, y+h);
	qglEnd ();
	GLimp_Suspend();
}

void RE_StretchRawBlend (int x, int y, int w, int h, int cols, int rows, int fade, const byte *data) {
	int			i, j;

	R_SyncRenderThread();

	// make sure rows and cols are powers of 2
	for ( i = 0 ; ( 1 << i ) < cols ; i++ ) {
	}
	for ( j = 0 ; ( 1 << j ) < rows ; j++ ) {
	}
	if ( ( 1 << i ) != cols || ( 1 << j ) != rows) {
		ri.Error (ERR_DROP, "Draw_StretchRaw: size not a power of 2: %i by %i", cols, rows);
	}

	GL_Bind( tr.scratchImage );

	tr.scratchImage->width = tr.scratchImage->uploadWidth = cols;
	tr.scratchImage->height = tr.scratchImage->uploadHeight = rows;
	qglTexImage2D( GL_TEXTURE_2D, 0, 3, cols, rows, 0, GL_RGBA, GL_UNSIGNED_BYTE, data );
	qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
	qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );

	qglBegin (GL_QUADS);
	qglTexCoord2f ( 0.5 / cols,  0.5 / rows );
	qglVertex2f (x, y);
	qglTexCoord2f ( ( cols - 0.5 ) / cols ,  0.5 / rows );
	qglVertex2f (x+w, y);
	qglTexCoord2f ( ( cols - 0.5 ) / cols, ( rows - 0.5 ) / rows );
	qglVertex2f (x+w, y+h);
	qglTexCoord2f ( 0.5 / cols, ( rows - 0.5 ) / rows );
	qglVertex2f (x, y+h);
	qglEnd ();
	GLimp_Suspend();
}

void AddBox( float x, float y, float w, float h ) {
#ifdef ALICE_VITA
	if ( glConfig.smpActive ) {
		boxCommand_t *cmd = R_GetCommandBuffer( sizeof( *cmd ) );
		if ( cmd ) {
			cmd->commandId = RC_ADD_BOX;
			cmd->x = x; cmd->y = y; cmd->w = w; cmd->h = h;
			return;
		}
	}
#endif
	R_SyncRenderThread();
	qglColor4ubv( backEnd.color2D );
	qglDisable( GL_TEXTURE_2D );
	GL_State( GLS_DEPTHTEST_DISABLE | GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE );
	qglBegin( GL_QUADS );
	qglVertex2f( x, y );
	qglVertex2f( x + w, y );
	qglVertex2f( x + w, y + h );
	qglVertex2f( x, y + h );
	qglEnd();
	qglEnable( GL_TEXTURE_2D );
	GLimp_Suspend();
}

void DrawBox( float x, float y, float w, float h ) {
#ifdef ALICE_VITA
	if ( glConfig.smpActive ) {
		boxCommand_t *cmd = R_GetCommandBuffer( sizeof( *cmd ) );
		if ( cmd ) {
			cmd->commandId = RC_DRAW_BOX;
			cmd->x = x; cmd->y = y; cmd->w = w; cmd->h = h;
			return;
		}
	}
#endif
	R_SyncRenderThread();
	qglColor4ubv( backEnd.color2D );
	qglDisable( GL_TEXTURE_2D );
	GL_State( GLS_DEPTHTEST_DISABLE | GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA );
	qglBegin( GL_QUADS );
	qglVertex2f( x, y );
	qglVertex2f( x + w, y );
	qglVertex2f( x + w, y + h );
	qglVertex2f( x, y + h );
	qglEnd();
	qglEnable( GL_TEXTURE_2D );
	GLimp_Suspend();
}

void DrawLineLoop( const vec2_t *points, int count, int stipple_factor, int stipple_mask ) {
	int		i;

	R_SyncRenderThread();
	qglDisable( GL_TEXTURE_2D );
	qglLineWidth( glState.supersample );

	if ( stipple_factor ) {
		qglEnable( GL_LINE_STIPPLE );
		qglLineStipple( stipple_factor * glState.supersample, stipple_mask );
	}

	qglBegin( GL_LINE_LOOP );
	for ( i = 0; i < count; i++ ) {
		qglVertex2i( points[ i ][ 0 ], points[ i ][ 1 ] );
	}
	qglEnd();

	qglLineWidth( 1 );
	qglEnable( GL_TEXTURE_2D );

	if ( stipple_factor ) {
		qglDisable( GL_LINE_STIPPLE );
	}

	GLimp_Suspend();
}

void Set2DWindow( int x, int y, int w, int h, float left, float right, float bottom, float top, float n, float f ) {
#ifdef ALICE_VITA
	if ( glConfig.smpActive ) {
		set2DWindowCommand_t *cmd = R_GetCommandBuffer( sizeof( *cmd ) );
		if ( cmd ) {
			cmd->commandId = RC_SET_2D_WINDOW;
			cmd->x = x; cmd->y = y; cmd->w = w; cmd->h = h;
			cmd->left = left; cmd->right = right; cmd->bottom = bottom; cmd->top = top;
			cmd->n = n; cmd->f = f;
			return;
		}
	}
#endif
	R_SyncRenderThread();
#ifdef ALICE_VITA
	vita_scissor2d_set_window( &backEnd.scissor2D, x, y, w, h, left, right, bottom, top );
#endif
	qglViewport( x * glState.supersample, y * glState.supersample, w * glState.supersample, h * glState.supersample );
	qglScissor( x * glState.supersample, y * glState.supersample, w * glState.supersample, h * glState.supersample );
	qglMatrixMode( GL_PROJECTION );
	qglLoadIdentity();
	qglOrtho( left, right, bottom, top, n, f );
	qglMatrixMode( GL_MODELVIEW );
	qglLoadIdentity();

	GL_State( GLS_DEPTHTEST_DISABLE | GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA );
	qglEnable( GL_BLEND );
	qglDisable( GL_CULL_FACE );
	qglDisable( GL_CLIP_PLANE0 );

	if ( !backEnd.projection2D ) {
		backEnd.projection2D = qtrue;
	}

	GLimp_Suspend();
}

void RE_Scissor( int x, int y, int width, int height ) {
#ifdef ALICE_VITA
	if ( glConfig.smpActive ) {
		scissorCommand_t *cmd = R_GetCommandBuffer( sizeof( *cmd ) );
		if ( cmd ) {
			cmd->commandId = RC_SCISSOR;
			cmd->x = x; cmd->y = y; cmd->w = width; cmd->h = height;
			return;
		}
	}
#endif
	R_SyncRenderThread();
#ifdef ALICE_VITA
	vita_scissor2d_set_rect( &backEnd.scissor2D, x, y, width, height );
#endif
	qglEnable( GL_SCISSOR_TEST );
	qglScissor( x * glState.supersample, y * glState.supersample, width * glState.supersample, height * glState.supersample );
	GLimp_Suspend();
}

void SetFull2DWindow( qboolean bEnable ) {
	int x;
	int w;

	x = 0;
	w = glConfig.vidWidth;
	if ( !bEnable && glConfig.wideScreen ) {
		w = glConfig.vidHeight * 4 / 3;
		x = ( glConfig.vidWidth - w ) / 2;
	}

	Set2DWindow( x, 0, w, glConfig.vidHeight, 0, w, glConfig.vidHeight, 0, -1, 1 );
}

#ifdef ALICE_VITA
// The Windows loading artwork is embedded in the PC executable.
void DrawInitialLoadingScreen( int frames, qboolean freeBuffer, int fade ) {
	for ( int i = 0; i < frames; ++i ) {
		qglClearColor( 0, 0, 0, 1 );
		qglClear( GL_COLOR_BUFFER_BIT );
		GLimp_EndFrame();
	}
}
#else
#include "loading_image.h"
#include "loading_en.h"
#include "loading_fr.h"
#include "loading_es.h"
#include "loading_de.h"

void DrawInitialLoadingScreen( int frames, qboolean bFreeBuffer, int initialFadeValue ) {
	static byte		*imageBuffer = NULL;
	static byte		*loadingImageBuffer = NULL;
	static float	loadingW;
	static float	loadingH;
	int				i;
	int				fade;
	float			xscale, yscale;
	float			xpos, loadingXPos;

	if ( !imageBuffer )
		GIMP_IMAGE_RUN_LENGTH_DECODE( imageBuffer = malloc( GIMP_IMAGE_WIDTH * GIMP_IMAGE_HEIGHT * GIMP_IMAGE_BYTES_PER_PIXEL ), GIMP_IMAGE_rle_pixel_data, GIMP_IMAGE_WIDTH * GIMP_IMAGE_HEIGHT, GIMP_IMAGE_BYTES_PER_PIXEL );

	if ( !loadingImageBuffer ) {
		loadingW = EN_LOADING_WIDTH;
		loadingH = EN_LOADING_HEIGHT;
		switch ( g_eLanguage ) {
		case LANGUAGE_GERMAN:
			loadingImageBuffer = malloc( DE_LOADING_WIDTH * DE_LOADING_HEIGHT * DE_LOADING_BYTES_PER_PIXEL );
			DE_LOADING_RUN_LENGTH_DECODE( loadingImageBuffer, DE_LOADING_rle_pixel_data, DE_LOADING_WIDTH * DE_LOADING_HEIGHT, DE_LOADING_BYTES_PER_PIXEL );
			break;
		case LANGUAGE_FRENCH:
			loadingImageBuffer = malloc( FR_LOADING_WIDTH * FR_LOADING_HEIGHT * FR_LOADING_BYTES_PER_PIXEL );
			FR_LOADING_RUN_LENGTH_DECODE( loadingImageBuffer, FR_LOADING_rle_pixel_data, FR_LOADING_WIDTH * FR_LOADING_HEIGHT, FR_LOADING_BYTES_PER_PIXEL );
			break;
		case LANGUAGE_SPANISH:
			loadingImageBuffer = malloc( ES_LOADING_WIDTH * ES_LOADING_HEIGHT * ES_LOADING_BYTES_PER_PIXEL );
			ES_LOADING_RUN_LENGTH_DECODE( loadingImageBuffer, ES_LOADING_rle_pixel_data, ES_LOADING_WIDTH * ES_LOADING_HEIGHT, ES_LOADING_BYTES_PER_PIXEL );
			break;
		default:
			loadingImageBuffer = malloc( EN_LOADING_WIDTH * EN_LOADING_HEIGHT * EN_LOADING_BYTES_PER_PIXEL );
			EN_LOADING_RUN_LENGTH_DECODE( loadingImageBuffer, EN_LOADING_rle_pixel_data, EN_LOADING_WIDTH * EN_LOADING_HEIGHT, EN_LOADING_BYTES_PER_PIXEL );
			break;
		}
	}

	if ( tr.identityLightByte != 127 && tr.identityLightByte != 63 )
		tr.identityLightByte = 255;

	for ( i = 0; i < frames; i++ ) {
		static int		prevTime = -1;
		static float	fadeValue;
		static qboolean	isIncreasing = qtrue;
		int				now, deltaTime;
		float			deltaFade, newFadeValue;

		Set2DWindow( 0, 0, glConfig.vidWidth, glConfig.vidHeight, 0, glConfig.vidWidth, glConfig.vidHeight, 0, -1, 1 );
		Draw_SetColor( g_color_table[0] );
		DrawBox( 0, 0, 1280, 960 );
		Draw_SetColor( NULL );
		Set2DWindow( 0, 0, glConfig.vidWidth, glConfig.vidHeight, 0, glConfig.vidWidth, glConfig.vidHeight, 0, -1, 1 );

		xscale = glConfig.wideScreen ? glConfig.vidWidth / 640.0 * 0.75 : glConfig.vidWidth / 640.0;
		yscale = glConfig.vidHeight / 480.0;
		xpos = 576 - GIMP_IMAGE_WIDTH / xscale;
		loadingXPos = xpos - loadingW / xscale + 30 / xscale;

		now = Sys_Milliseconds();
		if ( prevTime < 0 ) {
			prevTime = Sys_Milliseconds();
			fadeValue = initialFadeValue;
		}
		deltaTime = now - prevTime;
		prevTime = now;
		if ( deltaTime > 33.0f ) {
			deltaTime = 33;
		}

		deltaFade = deltaTime * 0.17f;
		while ( deltaFade > 0 ) {
			if ( isIncreasing ) {
				newFadeValue = fadeValue + deltaFade;
			} else {
				newFadeValue = fadeValue - deltaFade;
			}

			if ( newFadeValue > 255 ) {
				deltaFade -= 255 - fadeValue;
				fadeValue = 255;
				isIncreasing = qfalse;
			} else if ( newFadeValue < 0 ) {
				deltaFade -= fadeValue;
				fadeValue = 0;
				isIncreasing = qtrue;
			} else {
				fadeValue = newFadeValue;
				break;
			}
		}

		fade = fadeValue;
		if ( bFreeBuffer ) {
			fadeValue = 0;
			prevTime = -1;
			isIncreasing = qtrue;
		}

		RE_StretchRawBlend( xpos * xscale, yscale * 432 - GIMP_IMAGE_HEIGHT, GIMP_IMAGE_WIDTH, GIMP_IMAGE_HEIGHT, GIMP_IMAGE_WIDTH, GIMP_IMAGE_HEIGHT, fade, imageBuffer );
		RE_StretchRawBlend( loadingXPos * xscale, yscale * 432 - loadingH, loadingW, loadingH, loadingW, loadingH, fade, loadingImageBuffer );

		qglFinish();
		GLimp_EndFrame();
		if ( i + 1 < frames ) {
			Sleep( 16 );
		}
	}

	if ( bFreeBuffer ) {
		free( imageBuffer );
		imageBuffer = NULL;
		free( loadingImageBuffer );
		loadingImageBuffer = NULL;
	}
}
#endif
