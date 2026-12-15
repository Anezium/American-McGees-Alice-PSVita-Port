#include "tr_local.h"
#ifdef ALICE_VITA_VERIFY_LIGHTS
#include <stddef.h>
#endif

backEndData_t	*backEndData[SMP_FRAMES];
backEndState_t	backEnd;


static float	s_flipMatrix[16] = {
	// convert from our coordinate system (looking down X)
	// to OpenGL's coordinate system (looking down -Z)
	0, 0, -1, 0,
	-1, 0, 0, 0,
	0, 1, 0, 0,
	0, 0, 0, 1
};

/*
** GL_Bind
*/
void GL_Bind( image_t *image ) {
	int texnum;

	if ( !image ) {
		ri.Printf( PRINT_WARNING, "GL_Bind: NULL image\n" );
		texnum = tr.defaultImage->texnum;
	} else {
		texnum = image->texnum;
	}

	if ( r_nobind && r_nobind->integer && tr.dlightImage ) {		// performance evaluation option
		texnum = tr.dlightImage->texnum;
	}

	if ( image ) {
#ifdef ALICE_VITA
		image->frameUsed = backEnd.frameCount;
#else
		image->frameUsed = tr.frameCount;
#endif
	}

	glState.currenttextures[glState.currenttmu] = texnum;
	qglEnable( GL_TEXTURE_2D );
	qglBindTexture( GL_TEXTURE_2D, texnum );
}

/*
** GL_SelectTexture
*/
void GL_SelectTexture( int unit )
{
	if ( glState.currenttmu == unit )
	{
		return;
	}

	if ( unit == 0 )
	{
		qglActiveTextureARB( GL_TEXTURE0_ARB );
		qglClientActiveTextureARB( GL_TEXTURE0_ARB );
	}
	else if ( unit == 1 )
	{
		qglActiveTextureARB( GL_TEXTURE1_ARB );
		qglClientActiveTextureARB( GL_TEXTURE1_ARB );
	} else {
		ri.Error( ERR_DROP, "GL_SelectTexture: unit = %i", unit );
	}

	glState.currenttmu = unit;
}


/*
** GL_BindMultitexture
*/
void GL_BindMultitexture( image_t *image0, GLuint env0, image_t *image1, GLuint env1 ) {
	int		texnum0, texnum1;

	texnum0 = image0->texnum;
	texnum1 = image1->texnum;

	if ( r_nobind->integer && tr.dlightImage ) {		// performance evaluation option
		texnum0 = texnum1 = tr.dlightImage->texnum;
	}

	if ( glState.currenttextures[1] != texnum1 ) {
		GL_SelectTexture( 1 );
#ifdef ALICE_VITA
		image1->frameUsed = backEnd.frameCount;
#else
		image1->frameUsed = tr.frameCount;
#endif
		glState.currenttextures[1] = texnum1;
		qglBindTexture( GL_TEXTURE_2D, texnum1 );
	}
	if ( glState.currenttextures[0] != texnum0 ) {
		GL_SelectTexture( 0 );
#ifdef ALICE_VITA
		image0->frameUsed = backEnd.frameCount;
#else
		image0->frameUsed = tr.frameCount;
#endif
		glState.currenttextures[0] = texnum0;
		qglBindTexture( GL_TEXTURE_2D, texnum0 );
	}
}


/*
** GL_Cull
*/
void GL_Cull( int cullType ) {
	if ( glState.faceCulling == cullType ) {
		return;
	}

	glState.faceCulling = cullType;

	if ( cullType == CT_TWO_SIDED )
	{
		qglDisable( GL_CULL_FACE );
	}
	else
	{
		qglEnable( GL_CULL_FACE );

		if ( cullType == CT_BACK_SIDED )
		{
			if ( backEnd.viewParms.isMirror )
			{
				qglCullFace( GL_FRONT );
			}
			else
			{
				qglCullFace( GL_BACK );
			}
		}
		else
		{
			if ( backEnd.viewParms.isMirror )
			{
				qglCullFace( GL_BACK );
			}
			else
			{
				qglCullFace( GL_FRONT );
			}
		}
	}
}

/*
** GL_TexEnv
*/
void GL_TexEnv( int env )
{
	if ( env == glState.texEnv[glState.currenttmu] )
	{
		return;
	}

	glState.texEnv[glState.currenttmu] = env;


	switch ( env )
	{
	case GL_MODULATE:
	case GL_REPLACE:
	case GL_DECAL:
	case GL_ADD:
	case GL_COMBINE4_NV:
	case GL_COMBINE_ARB:
		qglTexEnvf( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, env );
		break;
	default:
		ri.Error( ERR_DROP, "GL_TexEnv: invalid env '%d' passed\n", env );
		break;
	}
}

/*
** GL_State
**
** This routine is responsible for setting the most commonly changed state
** in Q3.
*/
void GL_State( unsigned long stateBits )
{
	unsigned long diff = ( glState.forcedStateBits | stateBits ) ^ glState.glStateBits;

	if ( !diff )
	{
		return;
	}

	//
	// check depthFunc bits
	//
	if ( diff & GLS_DEPTHFUNC_EQUAL )
	{
		if ( stateBits & GLS_DEPTHFUNC_EQUAL )
		{
			qglDepthFunc( GL_EQUAL );
		}
		else
		{
			qglDepthFunc( GL_LEQUAL );
		}
	}

	//
	// check blend bits
	//
	if ( diff & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS ) )
	{
		GLenum srcFactor, dstFactor;

		if ( stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS ) )
		{
			switch ( stateBits & GLS_SRCBLEND_BITS )
			{
			case GLS_SRCBLEND_ZERO:
				srcFactor = GL_ZERO;
				break;
			case GLS_SRCBLEND_ONE:
				srcFactor = GL_ONE;
				break;
			case GLS_SRCBLEND_DST_COLOR:
				srcFactor = GL_DST_COLOR;
				break;
			case GLS_SRCBLEND_ONE_MINUS_DST_COLOR:
				srcFactor = GL_ONE_MINUS_DST_COLOR;
				break;
			case GLS_SRCBLEND_SRC_ALPHA:
				srcFactor = GL_SRC_ALPHA;
				break;
			case GLS_SRCBLEND_ONE_MINUS_SRC_ALPHA:
				srcFactor = GL_ONE_MINUS_SRC_ALPHA;
				break;
			case GLS_SRCBLEND_DST_ALPHA:
				srcFactor = GL_DST_ALPHA;
				break;
			case GLS_SRCBLEND_ONE_MINUS_DST_ALPHA:
				srcFactor = GL_ONE_MINUS_DST_ALPHA;
				break;
			case GLS_SRCBLEND_ALPHA_SATURATE:
				srcFactor = GL_SRC_ALPHA_SATURATE;
				break;
			default:
				srcFactor = GL_ONE;		// to get warning to shut up
				ri.Error( ERR_DROP, "GL_State: invalid src blend state bits\n" );
				break;
			}

			switch ( stateBits & GLS_DSTBLEND_BITS )
			{
			case GLS_DSTBLEND_ZERO:
				dstFactor = GL_ZERO;
				break;
			case GLS_DSTBLEND_ONE:
				dstFactor = GL_ONE;
				break;
			case GLS_DSTBLEND_SRC_COLOR:
				dstFactor = GL_SRC_COLOR;
				break;
			case GLS_DSTBLEND_ONE_MINUS_SRC_COLOR:
				dstFactor = GL_ONE_MINUS_SRC_COLOR;
				break;
			case GLS_DSTBLEND_SRC_ALPHA:
				dstFactor = GL_SRC_ALPHA;
				break;
			case GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA:
				dstFactor = GL_ONE_MINUS_SRC_ALPHA;
				break;
			case GLS_DSTBLEND_DST_ALPHA:
				dstFactor = GL_DST_ALPHA;
				break;
			case GLS_DSTBLEND_ONE_MINUS_DST_ALPHA:
				dstFactor = GL_ONE_MINUS_DST_ALPHA;
				break;
			default:
				dstFactor = GL_ONE;		// to get warning to shut up
				ri.Error( ERR_DROP, "GL_State: invalid dst blend state bits\n" );
				break;
			}

			qglEnable( GL_BLEND );
			qglBlendFunc( srcFactor, dstFactor );
		}
		else
		{
			qglDisable( GL_BLEND );
		}
	}

	//
	// check depthmask
	//
	if ( diff & GLS_DEPTHMASK_TRUE )
	{
		if ( stateBits & GLS_DEPTHMASK_TRUE )
		{
			qglDepthMask( GL_TRUE );
		}
		else
		{
			qglDepthMask( GL_FALSE );
		}
	}

	//
	// fill/line mode
	//
	if ( diff & GLS_POLYMODE_LINE )
	{
		if ( stateBits & GLS_POLYMODE_LINE )
		{
			qglPolygonMode( GL_FRONT_AND_BACK, GL_LINE );
		}
		else
		{
			qglPolygonMode( GL_FRONT_AND_BACK, GL_FILL );
		}
	}

	//
	// depthtest
	//
	if ( diff & GLS_DEPTHTEST_DISABLE )
	{
		if ( stateBits & GLS_DEPTHTEST_DISABLE )
		{
			qglDisable( GL_DEPTH_TEST );
		}
		else
		{
			qglEnable( GL_DEPTH_TEST );
		}
	}

	if ( diff & ( GLS_TEXENV_COMBINE | GLS_TEXENV_COMBINE4 ) )
	{
		if ( !( stateBits & GLS_TEXENV_COMBINE4 ) )
		{
			if ( stateBits & GLS_TEXENV_COMBINE )
			{
				if ( glState.texEnvCombine != GLS_TEXENV_COMBINE )
				{
					qglTexEnvf( GL_TEXTURE_ENV, GL_COMBINE_RGB_ARB, GL_INTERPOLATE_ARB );
					qglTexEnvf( GL_TEXTURE_ENV, GL_COMBINE_ALPHA_ARB, GL_MODULATE );
					qglTexEnvf( GL_TEXTURE_ENV, GL_SOURCE0_RGB_ARB, GL_PRIMARY_COLOR_ARB );
					qglTexEnvf( GL_TEXTURE_ENV, GL_OPERAND0_RGB_ARB, GL_SRC_COLOR );
					qglTexEnvf( GL_TEXTURE_ENV, GL_SOURCE1_RGB_ARB, GL_TEXTURE );
					qglTexEnvf( GL_TEXTURE_ENV, GL_OPERAND1_RGB_ARB, GL_SRC_COLOR );
					qglTexEnvf( GL_TEXTURE_ENV, GL_SOURCE2_RGB_ARB, GL_PRIMARY_COLOR_ARB );
					qglTexEnvf( GL_TEXTURE_ENV, GL_OPERAND2_RGB_ARB, GL_SRC_ALPHA );
					glState.texEnvCombine = GLS_TEXENV_COMBINE;
				}

				if ( glState.texEnv[glState.currenttmu] != GL_COMBINE_ARB )
				{
					glState.texEnv[glState.currenttmu] = GL_COMBINE_ARB;
					qglTexEnvf( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE_ARB );
				}
			}
			else
			{
				if ( glState.texEnv[glState.currenttmu] != GL_MODULATE )
				{
					glState.texEnv[glState.currenttmu] = GL_MODULATE;
					qglTexEnvf( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE );
				}
			}
		}
		else
		{
			if ( glState.texEnv[glState.currenttmu] != GL_COMBINE4_NV )
			{
				glState.texEnv[glState.currenttmu] = GL_COMBINE4_NV;
				qglTexEnvf( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE4_NV );
			}
		}
	}

	// Both encodings select one alpha test. Changing just the comparator
	// (including a reference of zero) must also replace the previous test.
	if ( diff & ( GLS_ATEST_BITS | GLS_ATEST_FUNC_BITS | GLS_ATEST_REF_BITS ) )
	{
		GLenum func = 0;
		float ref = 0.0f;

		switch ( stateBits & GLS_ATEST_BITS )
		{
		case GLS_ATEST_GT_0:
			func = GL_GREATER;
			break;
		case GLS_ATEST_LT_80:
			func = GL_LESS;
			ref = 0.5f;
			break;
		case GLS_ATEST_GE_80:
			func = GL_GEQUAL;
			ref = 0.5f;
			break;
		case 0:
			ref = ( ( stateBits & GLS_ATEST_REF_BITS ) >> GLS_ATEST_REF_SHIFT ) / 256.0f;
			switch ( ( stateBits & GLS_ATEST_FUNC_BITS ) >> GLS_ATEST_FUNC_SHIFT )
			{
			case ATEST_FUNC_NONE:     break;
			case ATEST_FUNC_EQUAL:    func = GL_EQUAL; break;
			case ATEST_FUNC_NOTEQUAL: func = GL_NOTEQUAL; break;
			case ATEST_FUNC_GREATER:  func = GL_GREATER; break;
			case ATEST_FUNC_LESS:     func = GL_LESS; break;
			case ATEST_FUNC_GEQUAL:   func = GL_GEQUAL; break;
			case ATEST_FUNC_LEQUAL:   func = GL_LEQUAL; break;
			default: assert( 0 ); break;
			}
			break;
		default:
			assert( 0 );
			break;
		}

		if ( func ) {
			qglEnable( GL_ALPHA_TEST );
			qglAlphaFunc( func, ref );
		} else {
			qglDisable( GL_ALPHA_TEST );
		}
	}

	if ( diff & GLS_TEXTURE_CLAMP )
	{
		float param = ( stateBits & GLS_TEXTURE_CLAMP ) ? GL_CLAMP_TO_EDGE : GL_REPEAT;

		if ( qglActiveTextureARB )
		{
			int oldtmu = glState.currenttmu;

			if ( oldtmu != 0 )
			{
				qglActiveTextureARB( GL_TEXTURE0_ARB );
				qglClientActiveTextureARB( GL_TEXTURE0_ARB );
				glState.currenttmu = 0;
			}

			qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, param );
			qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, param );

			if ( glState.currenttmu != 1 )
			{
				qglActiveTextureARB( GL_TEXTURE1_ARB );
				qglClientActiveTextureARB( GL_TEXTURE1_ARB );
				glState.currenttmu = 1;
			}

			qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, param );
			qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, param );

			GL_SelectTexture( oldtmu );
		}
		else
		{
			qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, param );
			qglTexParameterf( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, param );
		}
	}

	if ( diff & GLS_FOG )
	{
		if ( glState.forcedStateBits & GLS_FOG )
		{
			qglEnable( GL_FOG );
		}
		else
		{
			qglDisable( GL_FOG );
		}
	}

	glState.glStateBits = glState.forcedStateBits | stateBits;
}

/*
================
RB_Hyperspace

A player has predicted a teleport, but hasn't arrived yet
================
*/
static void RB_Hyperspace( void ) {
	float		c;

	if ( !backEnd.isHyperspace ) {
		// do initialization shit
	}

	c = ( backEnd.refdef.time & 255 ) / 255.0f;
	qglClearColor( c, c, c, 1 );
	qglClear( GL_COLOR_BUFFER_BIT );

	backEnd.isHyperspace = qtrue;
}

static void SetViewportAndScissor( void ) {
	qglMatrixMode(GL_PROJECTION);
	qglLoadMatrixf( backEnd.viewParms.projectionMatrix );
	qglMatrixMode(GL_MODELVIEW);

	// set the window clipping
	qglViewport( backEnd.viewParms.viewportX * glState.supersample, backEnd.viewParms.viewportY * glState.supersample,
		backEnd.viewParms.viewportWidth * glState.supersample, backEnd.viewParms.viewportHeight * glState.supersample );
	qglScissor( backEnd.viewParms.viewportX * glState.supersample, backEnd.viewParms.viewportY * glState.supersample,
		backEnd.viewParms.viewportWidth * glState.supersample, backEnd.viewParms.viewportHeight * glState.supersample );
}

/*
=================
RB_BeginDrawingView

Any mirrored or portaled views have already been drawn, so prepare
to actually render the visible surfaces for this view
=================
*/
void RB_BeginDrawingView (void) {
	int clearBits = 0;

	// sync with gl if needed
	if ( r_finish->integer == 1 && !glState.finishCalled ) {
		qglFinish ();
		glState.finishCalled = qtrue;
	}
	if ( r_finish->integer == 0 ) {
		glState.finishCalled = qtrue;
	}

	// we will need to change the projection matrix before drawing
	// 2D images again
	backEnd.projection2D = qfalse;

	//
	// set the modelview matrix for the viewer
	//
	SetViewportAndScissor();
#ifdef ALICE_VITA
	if ( glConfig.smpActive && backEnd.viewParms.farplane_glFog && backEnd.viewParms.farplane_distance != 0 ) {
		vec4_t fogColor;
		qglFogf( GL_FOG_END, backEnd.viewParms.farplane_distance );
		VectorCopy( backEnd.viewParms.farplane_color, fogColor );
		VectorScale( fogColor, tr.identityLight, fogColor );
		fogColor[ 3 ] = 1.0f;
		qglFogfv( GL_FOG_COLOR, fogColor );
	}
#endif

	// ensures that depth writes are enabled for the depth clear
	GL_State( GLS_DEFAULT );
	// clear relevant buffers
	if ( !backEnd.refdef.noDepthClear ) {
		clearBits = GL_DEPTH_BUFFER_BIT;
	}

	if ( r_measureOverdraw->integer || r_shadows->integer == 2 )
	{
		clearBits |= GL_STENCIL_BUFFER_BIT;
	}
	if ( !( backEnd.refdef.rdflags & RDF_NOWORLDMODEL ) )
	{
#ifdef ALICE_VITA
		if ( backEnd.viewParms.farplane_distance && !backEnd.skyPortalRendered && !backEnd.portalRendered )
#else
		if ( backEnd.viewParms.farplane_distance && !tr.skyPortalRendered && !tr.portalRendered )
#endif
		{
			qglClearColor( backEnd.viewParms.farplane_fog.parms.color[0] * tr.identityLight, backEnd.viewParms.farplane_fog.parms.color[1] * tr.identityLight,
				backEnd.viewParms.farplane_fog.parms.color[2] * tr.identityLight, 0 );
			clearBits |= GL_COLOR_BUFFER_BIT;
		}
		else if ( r_fastsky->integer )
		{
			clearBits |= GL_COLOR_BUFFER_BIT;	// FIXME: only if sky shaders have been used
			qglClearColor( 0.8f, 0.7f, 0.4f, 1.0f );	// FIXME: get color of sky
		}
	}
	qglClear( clearBits );

	if ( ( backEnd.refdef.rdflags & RDF_HYPERSPACE ) )
	{
		RB_Hyperspace();
		return;
	}
	else
	{
		backEnd.isHyperspace = qfalse;
	}

	glState.faceCulling = -1;		// force face culling to set next time

	// we will only draw a sun if there was sky rendered in this view
	backEnd.skyRenderedThisView = qfalse;

	// clip to the plane of the portal
	if ( backEnd.viewParms.isPortal ) {
		float	plane[4];
		double	plane2[4];

		plane[0] = backEnd.viewParms.portalPlane.normal[0];
		plane[1] = backEnd.viewParms.portalPlane.normal[1];
		plane[2] = backEnd.viewParms.portalPlane.normal[2];
		plane[3] = backEnd.viewParms.portalPlane.dist;

		plane2[0] = DotProduct (backEnd.viewParms.or.axis[0], plane);
		plane2[1] = DotProduct (backEnd.viewParms.or.axis[1], plane);
		plane2[2] = DotProduct (backEnd.viewParms.or.axis[2], plane);
		plane2[3] = DotProduct (plane, backEnd.viewParms.or.origin) - plane[3];

		qglLoadMatrixf( s_flipMatrix );
		qglClipPlane (GL_CLIP_PLANE0, plane2);
		qglEnable (GL_CLIP_PLANE0);
	} else {
		qglDisable (GL_CLIP_PLANE0);
	}
}

/*
==================
RB_RenderDrawSurfList
==================
*/
void RB_RenderDrawSurfList( drawSurf_t *drawSurfs, int numDrawSurfs ) {
	shader_t		*shader, *oldShader;
	int				fogNum, oldFogNum;
	int				entityNum, oldEntityNum;
	int				dlighted, oldDlighted;
	qboolean		depthRange, oldDepthRange;
	int				i;
	drawSurf_t		*drawSurf;
	unsigned		oldSort;
	float			originalTime;

	// save original time for entity shader offsets
	originalTime = backEnd.refdef.floatTime;

	// clear the z buffer, set the modelview, etc
	RB_BeginDrawingView ();

	// draw everything
	oldEntityNum = -1;
	backEnd.currentEntity = &tr.worldEntity;
	oldShader = NULL;
	oldFogNum = -1;
	oldDepthRange = qfalse;
	oldDlighted = qfalse;
	oldSort = ( unsigned )-1;
	depthRange = qfalse;

	backEnd.pc.c_surfaces += numDrawSurfs;

	for (i = 0, drawSurf = drawSurfs ; i < numDrawSurfs ; i++, drawSurf++) {
		if ( drawSurf->sort == oldSort && *( surfaceType_t * )drawSurf->surface != SF_SPRITE ) {
			// fast path, same as previous sort
#ifdef ALICE_VITA
			if ( *(surfaceType_t *)drawSurf->surface == SF_FACE ) {
				int n = RB_VitaFaceRun( drawSurf, numDrawSurfs - i );
				if ( n ) {
					i += n - 1;
					drawSurf += n - 1;
					continue;
				}
			}
#endif
			rb_surfaceTable[ *( surfaceType_t * )drawSurf->surface ]( drawSurf->surface );
			continue;
		}
		oldSort = drawSurf->sort;
		if ( *( surfaceType_t * )drawSurf->surface == SF_SPRITE ) {
			shader = tr.sortedShaders[ ( ( refSprite_t * )drawSurf->surface )->shaderNum ];
			entityNum = ENTITYNUM_WORLD;
			fogNum = ( ( refSprite_t * )drawSurf->surface )->fogNum;
			dlighted = qfalse;
		} else {
			R_DecomposeSort( drawSurf->sort, &entityNum, &shader, &fogNum, &dlighted );
		}

		//
		// change the tess parameters if needed
		// a "entityMergable" shader is a shader that can have surfaces from seperate
		// entities merged into a single batch, like smoke and blood puff sprites
		if (shader != oldShader || fogNum != oldFogNum || dlighted != oldDlighted
			|| ( shader->flags & SHADER_ANIMMAP ) || ( entityNum != oldEntityNum && !shader->entityMergable ) ) {
			if (oldShader != NULL) {
				RB_EndSurface();
			}
			RB_BeginSurface( shader, fogNum );
			oldShader = shader;
			oldFogNum = fogNum;
			oldDlighted = dlighted;
		}

		//
		// change the modelview matrix if needed
		//
		if ( entityNum != oldEntityNum ) {
			depthRange = qfalse;
			backEnd.sphereLightFunc = NULL;

			if ( entityNum != ENTITYNUM_WORLD ) {
				backEnd.currentEntity = &backEnd.refdef.entities[entityNum];
				backEnd.refdef.floatTime = originalTime - backEnd.currentEntity->e.shaderTime;

				// set up the transformation matrix
				R_RotateForEntity( backEnd.currentEntity, &backEnd.viewParms, &backEnd.or );

				// set up the dynamic lighting if needed
				R_TransformDlights( backEnd.refdef.num_dlights, backEnd.refdef.dlights, &backEnd.or );

				if ( backEnd.currentEntity->e.renderfx & RF_DEPTHHACK ) {
					// hack the depth range to prevent view model from poking into walls
					depthRange = qtrue;
				}
			} else {
				backEnd.currentEntity = &tr.worldEntity;
				backEnd.refdef.floatTime = originalTime;
				backEnd.or = backEnd.viewParms.world;
				R_TransformDlights( backEnd.refdef.num_dlights, backEnd.refdef.dlights, &backEnd.or );
			}

			qglLoadMatrixf( backEnd.or.modelMatrix );

			//
			// change depthrange if needed
			//
			if ( oldDepthRange != depthRange ) {
				if ( depthRange ) {
					qglDepthRange (0, 0.3);
				} else {
					qglDepthRange (0, 1);
				}
				oldDepthRange = depthRange;
			}

			oldEntityNum = entityNum;
		}

		if ( backEnd.currentEntity->e.tiki && shader->needsLighting ) {
#ifdef ALICE_VITA
			// Reuse only sphere lighting within one draw list. The entity
			// switch clears the function. Grid lighting temporarily changes
			// sphereOrigin and debug modes emit geometry on each call.
			if ( backEnd.sphereLightFunc && (backEnd.currentEntity->e.renderfx & (RF_INVISIBLE | RF_EXTRALIGHT)) &&
			     !r_light_lines->integer && !r_light_sun_line->integer ) {
#ifdef ALICE_VITA_VERIFY_LIGHTS
				byte state[offsetof(backEndState_t, streamStartVertex) - offsetof(backEndState_t, sphereAmbient)];
				vec3_t dir;
				const byte *lighting = (const byte *)&backEnd + offsetof(backEndState_t, sphereAmbient);
				memcpy( state, lighting, sizeof(state) );
				VectorCopy( backEnd.currentEntity->lightDir, dir );
				R_Sphere_SetupEntity();
				for ( unsigned p = 0; p < sizeof(state); ++p )
					if ( state[p] != lighting[p] )
						ri.Error( ERR_FATAL, "Lighting changed on %d at %u (%u/%u): radius %.3f fx=%x lights=%d shader=%s", entityNum, p, state[p], lighting[p], backEnd.sphereRadius, backEnd.currentEntity->e.renderfx, backEnd.numSphereLights, shader->name );
				if ( memcmp( dir, backEnd.currentEntity->lightDir, sizeof(dir) ) )
					ri.Error( ERR_FATAL, "Light direction changed between surfaces for entity %d", entityNum );
#endif
			} else
#endif
			{
				R_Sphere_SetupEntity();
			}
		}

		if ( *( surfaceType_t * )drawSurf->surface == SF_SPRITE ) {
			backEnd.refdef.floatTime = originalTime - ( ( refSprite_t * )drawSurf->surface )->shaderTime;
		}

		// add the triangles for this surface
		rb_surfaceTable[ *( surfaceType_t * )drawSurf->surface ]( drawSurf->surface );
	}

	// draw the contents of the last shader batch
	if (oldShader != NULL) {
		RB_EndSurface();
	}

	backEnd.refdef.floatTime = originalTime;

	// go back to the world modelview matrix
	qglLoadMatrixf( backEnd.viewParms.world.modelMatrix );
	if ( depthRange ) {
		qglDepthRange (0, 1);
	}

#if 0
	RB_DrawSun();
#endif
	// darken down any stencil shadows
	RB_ShadowFinish();

	// add light flares on lights that aren't obscured
	RB_RenderFlares();

#ifdef ALICE_VITA
	RB_DrawPreparedLensFlares( backEnd.lensFirst, backEnd.lensCount );
#else
	R_DrawLensFlares();
#endif
}

void RB_RenderSpriteSurfList( drawSurf_t *drawSurfs, int numDrawSurfs, int prepared ) {
	shader_t		*shader, *oldShader;
	int				fogNum, oldFogNum;
	int				i;
	drawSurf_t		*drawSurf;
	float			originalTime;
#ifdef ALICE_VITA
	int spriteMatrixLoaded = 0;
#endif

	// save original time for entity shader offsets
	originalTime = backEnd.refdef.floatTime;

	// draw everything
	backEnd.currentEntity = &tr.worldEntity;
	oldShader = NULL;
	oldFogNum = -1;

	backEnd.pc.c_surfaces += numDrawSurfs;

	backEnd.or = backEnd.viewParms.world;

	for (i = 0, drawSurf = drawSurfs ; i < numDrawSurfs ; i++, drawSurf++) {
		shader = tr.sortedShaders[ ( ( refSprite_t * )drawSurf->surface )->shaderNum ];
		fogNum = ( ( refSprite_t * )drawSurf->surface )->fogNum;

		if ( ( shader != oldShader || fogNum != oldFogNum || ( shader->flags & SHADER_ANIMMAP ) ) && !shader->entityMergable ) {
			if (oldShader != NULL) {
				RB_EndSurface();
			}
			RB_BeginSurface( shader, fogNum );
			oldShader = shader;
			oldFogNum = fogNum;
#ifdef ALICE_VITA
			spriteMatrixLoaded = 0;
#endif
		}

		backEnd.refdef.floatTime = originalTime;
#ifdef ALICE_VITA
		if ( !spriteMatrixLoaded )
#endif
			qglLoadMatrixf( backEnd.or.modelMatrix );
		backEnd.refdef.floatTime = originalTime - ( ( refSprite_t * )drawSurf->surface )->shaderTime;

		// add the triangles for this surface
#ifdef ALICE_VITA
		// Prepared quads only append to tess. An overflow can end the
		// batch, so never carry a matrix across that or a fallback draw.
		if ( i < prepared ) {
			int fits = tess.numVertexes + 4 < SHADER_MAX_VERTEXES &&
			           tess.numIndexes + 6 < SHADER_MAX_INDEXES;
			if ( RB_VitaEmitSprite( drawSurf->surface, i ) ) {
				spriteMatrixLoaded = fits;
				continue;
			}
		}
		spriteMatrixLoaded = 0;
#endif
		rb_surfaceTable[ *( surfaceType_t * )drawSurf->surface ]( drawSurf->surface );
	}

	// draw the contents of the last shader batch
	if (oldShader != NULL) {
		RB_EndSurface();
	}

	backEnd.refdef.floatTime = originalTime;
	qglLoadMatrixf( backEnd.viewParms.world.modelMatrix );
}

/*
=============
RB_DrawSurfs

=============
*/
const void	*RB_DrawSurfs( const void *data ) {
	const drawSurfsCommand_t	*cmd;

	// finish any 2D drawing if needed
	if ( tess.numIndexes ) {
		RB_EndSurface();
	}

	cmd = (const drawSurfsCommand_t *)data;

	backEnd.refdef = cmd->refdef;
	backEnd.viewParms = cmd->viewParms;
#ifdef ALICE_VITA
	backEnd.skyPortalRendered = cmd->skyPortalRendered;
	backEnd.portalRendered = cmd->portalRendered;
	backEnd.skyRendering = cmd->skyRendering;
	backEnd.frameCount = cmd->frameCount;
	backEnd.cmNoCurves = cmd->cmNoCurves;
	backEnd.lensFirst = cmd->lensFirst;
	backEnd.lensCount = cmd->lensCount;
	backEnd.projection2D = qfalse;
	const size_t step = ( sizeof( *cmd ) + 7 ) & ~7u;
	const drawSurfsCommand_t *next = (const drawSurfsCommand_t *)( (const byte *)cmd + step );
	RB_VitaQueueSkin( cmd->drawSurfs, cmd->numDrawSurfs,
	                  *(const int *)next == RC_DRAW_SPRITE_SURFS ? next : NULL );
#endif
	RB_RenderDrawSurfList( cmd->drawSurfs, cmd->numDrawSurfs );
#ifdef ALICE_VITA
	if ( glConfig.smpActive ) {
		qglDisable( GL_SCISSOR_TEST );
	}
	RB_VitaJoinSkin();
	return (const void *)next;
#else
	return (const void *)(cmd + 1);
#endif
}

const void	*RB_SpriteSurfs( const void *data, int prepared ) {
	const drawSurfsCommand_t	*cmd;

	// finish any 2D drawing if needed
	if ( tess.numIndexes ) {
		RB_EndSurface();
	}

	cmd = (const drawSurfsCommand_t *)data;

	backEnd.refdef = cmd->refdef;
	backEnd.viewParms = cmd->viewParms;
#ifdef ALICE_VITA
	backEnd.skyPortalRendered = cmd->skyPortalRendered;
	backEnd.portalRendered = cmd->portalRendered;
	backEnd.skyRendering = cmd->skyRendering;
	backEnd.frameCount = cmd->frameCount;
	backEnd.cmNoCurves = cmd->cmNoCurves;
#endif

	RB_RenderSpriteSurfList( cmd->drawSurfs, cmd->numDrawSurfs, prepared );

#ifdef ALICE_VITA
	return (const void *)( (const byte *)cmd + ( ( sizeof( *cmd ) + 7 ) & ~7u ) );
#else
	return (const void *)(cmd + 1);
#endif
}


/*
=============
RB_DrawBuffer

=============
*/
const void	*RB_DrawBuffer( const void *data ) {
	const drawBufferCommand_t	*cmd;

	cmd = (const drawBufferCommand_t *)data;
#ifdef ALICE_VITA
	glState.finishCalled = qfalse;
	GLimp_ApplyFramePace( cmd->paced, cmd->start_us, cmd->idle_us, cmd->frame_start );
#endif

	if ( !glState.supersampleFramebuffer ) {
		qglDrawBuffer( cmd->buffer );
	}

	// clear screen for debugging
	if ( r_clear->integer ) {
		qglClearColor( 1, 0, 0.5, 1 );
		qglClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );
	}

#ifdef ALICE_VITA
	return (const void *)( (const byte *)cmd + ( ( sizeof( *cmd ) + 7 ) & ~7u ) );
#else
	return (const void *)(cmd + 1);
#endif
}

/*
================
RB_SetGL2D

================
*/
void	RB_SetGL2D (void) {
#ifdef ALICE_VITA
	RB_ExecuteSet2DWindow( 0, 0, glConfig.vidWidth, glConfig.vidHeight, 0, glConfig.vidWidth, glConfig.vidHeight, 0, 0, 1 );
#else
	Set2DWindow( 0, 0, glConfig.vidWidth, glConfig.vidHeight, 0, glConfig.vidWidth, glConfig.vidHeight, 0, 0, 1 );
#endif
}

/*
===============
RB_ShowImages

Draw all the images to the screen, on top of whatever
was there.  This is used to test for texture thrashing.

Also called by RE_EndRegistration
===============
*/
void RB_ShowImages( int quiet ) {
	int		i;
	image_t	*image;
	float	x, y, w, h;
	int		start, end;

	RB_SetGL2D();

	qglClear( GL_COLOR_BUFFER_BIT );

	qglFinish();

	start = ri.Milliseconds();

	for ( i=0 ; i<tr.numImages ; i++ ) {
		image = &tr.images[i];
		w = glConfig.vidWidth / 20;
		h = glConfig.vidHeight / 15;
		x = i % 20 * w;
		y = i / 20 * h;

		// show in proportional size in mode 2
		if ( r_showImages->integer == 2 ) {
			w *= image->uploadWidth / 512.0;
			h *= image->uploadHeight / 512.0;
		}

		GL_Bind( image );
		qglBegin (GL_QUADS);
		qglTexCoord2f( 0, 0 );
		qglVertex2f( x, y );
		qglTexCoord2f( 1, 0 );
		qglVertex2f( x + w, y );
		qglTexCoord2f( 1, 1 );
		qglVertex2f( x + w, y + h );
		qglTexCoord2f( 0, 1 );
		qglVertex2f( x, y + h );
		qglEnd();
	}

	qglFinish();

	end = ri.Milliseconds();
	if ( !quiet ) {
		ri.Printf( PRINT_DEVELOPER, "%i msec to draw all images\n", end - start );
	}
}

/*
=============
RB_ResolveSupersample

=============
*/
void RB_ResolveSupersample( void ) {
	int		width, height;

	width = glConfig.vidWidth * glState.supersample;
	height = glConfig.vidHeight * glState.supersample;

	qglDisable( GL_SCISSOR_TEST );
	qglBindFramebuffer( GL_READ_FRAMEBUFFER, glState.supersampleFramebuffer );
	qglBindFramebuffer( GL_DRAW_FRAMEBUFFER, 0 );
	qglBlitFramebuffer( 0, 0, width, height, 0, 0, glConfig.vidWidth, glConfig.vidHeight, GL_COLOR_BUFFER_BIT, GL_LINEAR );
	qglBindFramebuffer( GL_FRAMEBUFFER, 0 );
	qglEnable( GL_SCISSOR_TEST );
}

/*
=============
RB_SwapBuffers

=============
*/
const void	*RB_SwapBuffers( const void *data ) {
	const swapBuffersCommand_t	*cmd;

	// finish any 2D drawing if needed
	if ( tess.numIndexes ) {
		RB_EndSurface();
	}

	// texture swapping test
	if ( r_showImages->integer ) {
		RB_ShowImages( qfalse );
	}

	cmd = (const swapBuffersCommand_t *)data;

	// we measure overdraw by reading back the stencil buffer and
	// counting up the number of increments that have happened
	if ( r_measureOverdraw->integer ) {
		int i;
		long sum = 0;
		unsigned char *stencilReadback;

		stencilReadback = ri.Hunk_AllocateTempMemory( glConfig.vidWidth * glConfig.vidHeight );
		qglReadPixels( 0, 0, glConfig.vidWidth, glConfig.vidHeight, GL_STENCIL_INDEX, GL_UNSIGNED_BYTE, stencilReadback );

		for ( i = 0; i < glConfig.vidWidth * glConfig.vidHeight; i++ ) {
			sum += stencilReadback[i];
		}

		backEnd.pc.c_overDraw += sum;
		ri.Hunk_FreeTempMemory( stencilReadback );
	}


	if ( glState.supersampleFramebuffer ) {
		RB_ResolveSupersample();
	}

	if ( !glState.finishCalled ) {
		qglFinish();
	}

	GLimp_LogComment( "***************** RB_SwapBuffers *****************\n\n\n" );

#ifdef ALICE_VITA
	GLimp_ApplyFramePace( cmd->paced, cmd->start_us, cmd->idle_us, cmd->frame_start );
#endif
	GLimp_EndFrame();

	if ( glState.supersampleFramebuffer ) {
		qglBindFramebuffer( GL_FRAMEBUFFER, glState.supersampleFramebuffer );
	}

	backEnd.projection2D = qfalse;

#ifdef ALICE_VITA
	return (const void *)( (const byte *)cmd + ( ( sizeof( *cmd ) + 7 ) & ~7u ) );
#else
	return (const void *)(cmd + 1);
#endif
}

/*
====================
RB_ExecuteRenderCommands

This function will be called synchronously if running without
smp extensions, or asynchronously by another thread.
====================
*/
void RB_ExecuteRenderCommands( const void *data ) {
	int		t1, t2;

	t1 = ri.Milliseconds ();

	if ( !r_smp->integer || data == backEndData[0]->commands.cmds ) {
		backEnd.smpFrame = 0;
	} else {
		backEnd.smpFrame = 1;
	}

	while ( 1 ) {
		switch ( *(const int *)data ) {
		case RC_DRAW_SURFS:
			data = RB_DrawSurfs( data );
#ifdef ALICE_VITA
			// A continuation is valid for this command pair only. A
			// Com_Error or nested list cannot inherit the prefix.
			if ( *(const int *)data == RC_DRAW_SPRITE_SURFS )
				data = RB_SpriteSurfs( data, RB_VitaSpriteCount( data ) );
#endif
			break;
		case RC_DRAW_SPRITE_SURFS:
			data = RB_SpriteSurfs( data, 0 );
			break;
		case RC_DRAW_BUFFER:
			data = RB_DrawBuffer( data );
			break;
		case RC_SWAP_BUFFERS:
			data = RB_SwapBuffers( data );
			break;
#ifdef ALICE_VITA
		case RC_SET_COLOR: {
			const setColorCommand_t *c = (const setColorCommand_t *)data;
			RB_ExecuteSetColor( c->color );
			data = (const byte *)c + ( ( sizeof( *c ) + 7 ) & ~7u );
			break;
		}
		case RC_SET_2D_WINDOW: {
			const set2DWindowCommand_t *c = (const set2DWindowCommand_t *)data;
			RB_ExecuteSet2DWindow( c->x, c->y, c->w, c->h, c->left, c->right, c->bottom, c->top, c->n, c->f );
			data = (const byte *)c + ( ( sizeof( *c ) + 7 ) & ~7u );
			break;
		}
		case RC_STRETCH_PIC: {
			const stretchPicCommand_t *c = (const stretchPicCommand_t *)data;
			RB_ExecuteStretchPic( c->x, c->y, c->w, c->h, c->s1, c->t1, c->s2, c->t2, c->shader );
			data = (const byte *)c + ( ( sizeof( *c ) + 7 ) & ~7u );
			break;
		}
		case RC_TILE_PIC: {
			const tilePicCommand_t *c = (const tilePicCommand_t *)data;
			RB_ExecuteTilePic( c->x, c->y, c->w, c->h, c->offsetX, c->offsetY, c->shader );
			data = (const byte *)c + ( ( sizeof( *c ) + 7 ) & ~7u );
			break;
		}
		case RC_DRAW_BOX: {
			const boxCommand_t *c = (const boxCommand_t *)data;
			RB_ExecuteDrawBox( c->x, c->y, c->w, c->h );
			data = (const byte *)c + ( ( sizeof( *c ) + 7 ) & ~7u );
			break;
		}
		case RC_ADD_BOX: {
			const boxCommand_t *c = (const boxCommand_t *)data;
			RB_ExecuteAddBox( c->x, c->y, c->w, c->h );
			data = (const byte *)c + ( ( sizeof( *c ) + 7 ) & ~7u );
			break;
		}
		case RC_SCISSOR: {
			const scissorCommand_t *c = (const scissorCommand_t *)data;
			RB_ExecuteScissor( c->x, c->y, c->w, c->h );
			data = (const byte *)c + ( ( sizeof( *c ) + 7 ) & ~7u );
			break;
		}
		case RC_DRAW_STRING: {
			const drawStringCommand_t *c = (const drawStringCommand_t *)data;
			RB_ExecuteDrawString( c, (const char *)( c + 1 ) );
			data = (const byte *)c + c->paddedBytes;
			break;
		}
		case RC_SET_RENDER_TIME: {
			const setRenderTimeCommand_t *c = (const setRenderTimeCommand_t *)data;
			backEnd.refdef.time = c->time;
			backEnd.refdef.floatTime = c->time / 1000.0;
			R_UpdateGhostTextures();
			data = (const byte *)c + ( ( sizeof( *c ) + 7 ) & ~7u );
			break;
		}
#endif

		case RC_END_OF_LIST:
			// stop rendering on this thread
			t2 = ri.Milliseconds ();
			backEnd.backEndMsec += t2 - t1;
			return;
		default:
			ri.Printf( PRINT_DEVELOPER, "Unknown render command %i\n", *(const int *)data );
			break;
		}
	}

}

/*
================
RB_RenderThread
================
*/
void RB_RenderThread( void ) {
	const void	*data;

	// wait for either a rendering command or a quit command
	while ( 1 ) {
		// sleep until we have work to do
		data = GLimp_RendererSleep();

		if ( !data ) {
			return;	// all done, renderer is shutting down
		}

		renderThreadActive = qtrue;

		RB_ExecuteRenderCommands( data );

		renderThreadActive = qfalse;
	}
}
