#include "tr_local.h"

enum { WIDTH = 960, HEIGHT = 544, MIB = 1024 * 1024 };
resolution_t g_ValidResolutions[MAX_VALID_RESOLUTIONS] = { { WIDTH, HEIGHT } };
int g_ValidFrequencies[MAX_VALID_FREQUENCIES] = { 60 };
int g_NumValidRes = 1, g_NumValidFreq = 1;
static qboolean initialized;
static unsigned presents;
static GLuint textures[1024 + MAX_DRAWIMAGES];

// The PC engine invents names starting at 1024. vitaGL allocates its own.
static void bind_texture( GLenum target, GLuint id ) {
	if ( id >= sizeof( textures ) / sizeof( textures[0] ) )
		Sys_Error( "Texture index %u out of range", id );
	if ( id && !textures[id] )
		glGenTextures( 1, &textures[id] );
	glBindTexture( target, textures[id] );
}

static void delete_textures( GLsizei count, const GLuint *ids ) {
	for ( int i = 0; i < count; ++i ) {
		GLuint id = ids[i];
		if ( id < sizeof( textures ) / sizeof( textures[0] ) && textures[id] ) {
			glDeleteTextures( 1, &textures[id] );
			textures[id] = 0;
		}
	}
}

static void upload( GLenum target, GLint level, GLint internal, GLsizei w, GLsizei h,
                    GLint border, GLenum format, GLenum type, const GLvoid *pixels ) {
	if ( internal == 3 || internal == GL_RGB5 || internal == GL_RGB8 )
		internal = GL_RGB;
	if ( internal == 4 || internal == GL_RGBA8 )
		internal = GL_RGBA;
	glTexImage2D( target, level, internal, w, h, border, format, type, pixels );
}

static void tex_parameter( GLenum target, GLenum name, GLfloat value ) {
	if ( ( name == GL_TEXTURE_WRAP_S || name == GL_TEXTURE_WRAP_T ) && value == GL_CLAMP )
		value = GL_CLAMP_TO_EDGE;
	glTexParameterf( target, name, value );
}

static void tex_vector( GLenum target, GLenum name, const GLfloat *values ) {
	if ( name != GL_TEXTURE_BORDER_COLOR )
		tex_parameter( target, name, values[0] );
}

// Fixed back buffer; desktop debug stipple has no Vita equivalent.
static void draw_buffer( GLenum mode ) {}
static void line_stipple( GLint factor, GLushort pattern ) {}

#define LINK_GL(fn) __typeof__(q##fn) q##fn = fn
LINK_GL(glAlphaFunc);
LINK_GL(glBegin);
LINK_GL(glBlendFunc);
LINK_GL(glCallList);
LINK_GL(glClear);
LINK_GL(glClearColor);
LINK_GL(glClearDepth);
LINK_GL(glClearStencil);
LINK_GL(glClipPlane);
LINK_GL(glColor3f);
LINK_GL(glColor3fv);
LINK_GL(glColor4f);
LINK_GL(glColor4ubv);
LINK_GL(glColorMask);
LINK_GL(glColorPointer);
LINK_GL(glCullFace);
LINK_GL(glDepthFunc);
LINK_GL(glDepthMask);
LINK_GL(glDepthRange);
LINK_GL(glDisable);
LINK_GL(glDisableClientState);
LINK_GL(glDrawElements);
LINK_GL(glEnable);
LINK_GL(glEnableClientState);
LINK_GL(glEnd);
LINK_GL(glFinish);
LINK_GL(glFogf);
LINK_GL(glFogfv);
LINK_GL(glGetError);
LINK_GL(glGetIntegerv);
LINK_GL(glLineWidth);
LINK_GL(glLoadIdentity);
LINK_GL(glLoadMatrixf);
LINK_GL(glMatrixMode);
LINK_GL(glOrtho);
LINK_GL(glPixelStorei);
LINK_GL(glPolygonMode);
LINK_GL(glPolygonOffset);
LINK_GL(glPopMatrix);
LINK_GL(glPushMatrix);
LINK_GL(glReadPixels);
LINK_GL(glScissor);
LINK_GL(glShadeModel);
LINK_GL(glStencilFunc);
LINK_GL(glStencilMask);
LINK_GL(glStencilOp);
LINK_GL(glTexCoord2f);
LINK_GL(glTexCoordPointer);
LINK_GL(glTexEnvf);
LINK_GL(glTranslatef);
LINK_GL(glVertex2f);
LINK_GL(glVertex2i);
LINK_GL(glVertex3f);
LINK_GL(glVertex3fv);
LINK_GL(glVertexPointer);
LINK_GL(glViewport);
__typeof__(qglBindTexture) qglBindTexture = bind_texture;
__typeof__(qglDeleteTextures) qglDeleteTextures = delete_textures;
__typeof__(qglTexImage2D) qglTexImage2D = upload;
__typeof__(qglTexParameterf) qglTexParameterf = tex_parameter;
__typeof__(qglTexParameterfv) qglTexParameterfv = tex_vector;
__typeof__(qglDrawBuffer) qglDrawBuffer = draw_buffer;
__typeof__(qglLineStipple) qglLineStipple = line_stipple;
static void tex_coord( const GLfloat *v ) { glTexCoord2f( v[0], v[1] ); }
__typeof__(qglTexCoord2fv) qglTexCoord2fv = tex_coord;

void GLimp_Init( void ) {
	if ( !initialized ) {
		Sys_Print( "VITA: starting vitaGL\n" );
		vglSetShaderCachePath( VITA_DATA_DIR "/shaders" );
		vglInitWithCustomSizes( 4 * MIB, WIDTH, HEIGHT, 48 * MIB, 96 * MIB, 0, 0,
		                        SCE_GXM_MULTISAMPLE_NONE );
		vglWaitVblankStart( GL_TRUE );
		initialized = qtrue;
	}
	glConfig.vidWidth = WIDTH;
	glConfig.vidHeight = HEIGHT;
	glConfig.windowAspect = (float)WIDTH / HEIGHT;
	glConfig.wideScreen = 1;
	glConfig.isFullscreen = qtrue;
	glConfig.displayFrequency = 60;
	glConfig.colorBits = 32;
	glConfig.depthBits = 24;
	glConfig.stencilBits = 8;
	glConfig.hardwareType = GLHW_GENERIC;
	glConfig.driverType = GLDRV_ICD;
	glConfig.maxActiveTextures = 2;
	glConfig.textureEnvAddAvailable = qtrue;
	Q_strncpyz( glConfig.vendor_string, "PowerVR", sizeof( glConfig.vendor_string ) );
	Q_strncpyz( glConfig.renderer_string, "Vita SGX543 via vitaGL", sizeof( glConfig.renderer_string ) );
	Q_strncpyz( glConfig.version_string, "1.3", sizeof( glConfig.version_string ) );
	qglActiveTextureARB = glActiveTexture;
	qglClientActiveTextureARB = glClientActiveTexture;
	qglMultiTexCoord2fARB = glMultiTexCoord2f;
	Sys_Print( "VITA: vitaGL ready 960x544\n" );
}

void GLimp_EndFrame( void ) {
	vglSwapBuffers( GL_FALSE );
	++presents;
}

unsigned Vita_PresentCount( void ) { return presents; }

void GLimp_Shutdown( void ) { if ( initialized ) glFinish(); }
qboolean GLimp_ChangeMode( int mode ) { return mode == -1 || mode == 0; }
qboolean GLimp_ChangeFullscreen( qboolean fullscreen ) { return fullscreen; }
void GLimp_Suspend( void ) { if ( initialized ) glFinish(); }
void GLimp_Resume( void ) {}
void GLimp_LogComment( char *comment ) {
	if ( r_logFile && r_logFile->integer )
		Sys_Print( comment );
}
void GLimp_SetGamma( unsigned char r[256], unsigned char g[256], unsigned char b[256] ) {}
void GLimp_TakeFramePace( int *paced, unsigned *start_us, unsigned *idle_us, uint64_t *frame_start ) {
	*paced = 0; *start_us = 0; *idle_us = 0; *frame_start = 0;
}
void GLimp_ApplyFramePace( int paced, unsigned start_us, unsigned idle_us, uint64_t frame_start ) {
	(void)paced; (void)start_us; (void)idle_us; (void)frame_start;
}

// The engine's synchronous renderer is selected by returning false here.
qboolean GLimp_SpawnRenderThread( void (*function)( void ) ) { return qfalse; }
void *GLimp_RendererSleep( void ) { return NULL; }
void GLimp_FrontEndSleep( void ) {}
void GLimp_WakeRenderer( void *data ) { Sys_Error( "Unexpected threaded renderer" ); }
