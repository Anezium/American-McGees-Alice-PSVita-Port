// tr_shade.c

#include "tr_local.h"
#ifdef ALICE_VITA
#include "tr_vita_project.h"
#include "tr_vita_light_runs.h"
vitaLightRuns_t rbVitaLightRuns;
#include "tr_vita_face_batch.h"
#include "tr_vita_face_clip.h"
#endif

/*

  THIS ENTIRE FILE IS BACK END

  This file deals with applying shaders to surface data in the tess struct.
*/

/*
================
R_ArrayElementDiscrete

This is just for OpenGL conformance testing, it should never be the fastest
================
*/
static void APIENTRY R_ArrayElementDiscrete( GLint index ) {
	qglColor4ubv( tess.svars.colors[index] );
	if ( glState.currenttmu ) {
		qglMultiTexCoord2fARB( 0, tess.svars.texcoords[0][index][0], tess.svars.texcoords[0][index][1] );
		qglMultiTexCoord2fARB( 1, tess.svars.texcoords[1][index][0], tess.svars.texcoords[1][index][1] );
	} else {
		qglTexCoord2fv( tess.svars.texcoords[0][index] );
	}
	qglVertex3fv( tess.xyz[index] );
}

/*
===================
R_DrawStripElements

===================
*/
static int  c_vertexes; // for seeing how long our average strips are
static int  c_begins;
static void R_DrawStripElements( int numIndexes, const glIndex_t *indexes, void ( APIENTRY *element )( GLint ) ) {
	int       i;
	glIndex_t last[3] = { (glIndex_t)-1, (glIndex_t)-1, (glIndex_t)-1 };
	qboolean  even;

	qglBegin( GL_TRIANGLE_STRIP );
	c_begins++;

	if ( numIndexes <= 0 ) {
		return;
	}

	// prime the strip
	element( indexes[0] );
	element( indexes[1] );
	element( indexes[2] );
	c_vertexes += 3;

	last[0] = indexes[0];
	last[1] = indexes[1];
	last[2] = indexes[2];

	even = qfalse;

	for ( i = 3; i < numIndexes; i += 3 ) {
		// odd numbered triangle in potential strip
		if ( !even ) {
			// check previous triangle to see if we're continuing a strip
			if ( ( indexes[i + 0] == last[2] ) && ( indexes[i + 1] == last[1] ) ) {
				element( indexes[i + 2] );
				c_vertexes++;
				assert( indexes[i + 2] < tess.numVertexes );
				even = qtrue;
			}
			// otherwise we're done with this strip so finish it and start
			// a new one
			else {
				qglEnd();

				qglBegin( GL_TRIANGLE_STRIP );
				c_begins++;

				element( indexes[i + 0] );
				element( indexes[i + 1] );
				element( indexes[i + 2] );

				c_vertexes += 3;

				even = qfalse;
			}
		} else {
			// check previous triangle to see if we're continuing a strip
			if ( ( last[2] == indexes[i + 1] ) && ( last[0] == indexes[i + 0] ) ) {
				element( indexes[i + 2] );
				c_vertexes++;

				even = qfalse;
			}
			// otherwise we're done with this strip so finish it and start
			// a new one
			else {
				qglEnd();

				qglBegin( GL_TRIANGLE_STRIP );
				c_begins++;

				element( indexes[i + 0] );
				element( indexes[i + 1] );
				element( indexes[i + 2] );
				c_vertexes += 3;

				even = qfalse;
			}
		}

		// cache the last three vertices
		last[0] = indexes[i + 0];
		last[1] = indexes[i + 1];
		last[2] = indexes[i + 2];
	}

	qglEnd();
}

/*
==================
R_DrawElements

Optionally performs our own glDrawElements that looks for strip conditions
instead of using the single glDrawElements call that may be inefficient
without compiled vertex arrays.
==================
*/
static void R_DrawElements( int numIndexes, const glIndex_t *indexes ) {
#ifdef ALICE_VITA
	// No glArrayElement on Vita. Submit the already indexed triangles directly.
	qglDrawElements( GL_TRIANGLES, numIndexes, GL_INDEX_TYPE, indexes );
#else
	int primitives;

	primitives = r_primitives->integer;

	// default is to use triangles if compiled vertex arrays are present
	if ( primitives == 0 ) {
		if ( qglLockArraysEXT ) {
			primitives = 2;
		} else {
			primitives = 1;
		}
	}


	if ( primitives == 2 ) {
		qglDrawElements( GL_TRIANGLES,
			numIndexes,
			GL_INDEX_TYPE,
			indexes );
		return;
	}

	if ( primitives == 1 ) {
		R_DrawStripElements( numIndexes, indexes, qglArrayElement );
		return;
	}

	if ( primitives == 3 ) {
		R_DrawStripElements( numIndexes, indexes, R_ArrayElementDiscrete );
		return;
	}
#endif

	// anything else will cause no drawing
}


/*
=============================================================

SURFACE SHADERS

=============================================================
*/

#ifdef ALICE_VITA
__attribute__((aligned(16)))
#endif
shaderCommands_t tess;
static qboolean  setArraysOnce;

/*
=================
R_BindAnimatedImage

=================
*/
static void R_BindAnimatedImage( textureBundle_t *bundle ) {
	int index;

	if ( bundle->numImageAnimations <= 1 ) {
		GL_Bind( bundle->image[0] );
		return;
	}

	if ( bundle->frameFromEntity ) {
		index = backEnd.currentEntity->e.frame;
	} else {
		// it is necessary to do this messy calc to make sure animations line up
		// exactly with waveforms of the same frequency
		index = myftol( backEnd.refdef.floatTime * bundle->imageAnimationSpeed * FUNCTABLE_SIZE );
		index >>= FUNCTABLE_SIZE2;

		if ( index < 0 ) {
			index = 0; // may happen with shader time offsets
		}
	}

	if ( bundle->flags & BUNDLE_ANIMATE_ONCE ) {
		if ( index >= bundle->numImageAnimations ) {
			index = bundle->numImageAnimations - 1;
		}
	} else {
		index %= bundle->numImageAnimations;
	}

	GL_Bind( bundle->image[index] );
}

/*
================
DrawTris

Draws triangle outlines for debugging
================
*/
static void DrawTris( shaderCommands_t *input, int flags ) {
	GL_Bind( tr.whiteImage );
	qglColor3f( 1, 1, 1 );

	if ( flags == 1 ) {
		GL_State( GLS_POLYMODE_LINE );
	} else {
		GL_State( GLS_POLYMODE_LINE | GLS_DEPTHMASK_TRUE );
		qglDepthRange( 0, 0 );
	}

	if ( flags < 3 ) {
		qglDisableClientState( GL_COLOR_ARRAY );
		qglDisableClientState( GL_TEXTURE_COORD_ARRAY );

		qglVertexPointer( 3, GL_FLOAT, 16, input->xyz ); // padded for SIMD

		if ( qglLockArraysEXT ) {
			qglLockArraysEXT( 0, input->numVertexes );
			GLimp_LogComment( "glLockArraysEXT\n" );
		}

		R_DrawElements( input->numIndexes, input->indexes );

		if ( qglUnlockArraysEXT ) {
			qglUnlockArraysEXT();
			GLimp_LogComment( "glUnlockArraysEXT\n" );
		}
	}

	if ( flags >= 2 ) {
		vec3_t start, end;

		VectorClear( start );
		VectorClear( end );

		GL_State( GLS_POLYMODE_LINE | GLS_DEPTHMASK_TRUE );
		qglDepthRange( 0, 0 );
		qglDisable( GL_TEXTURE_2D );

		qglBegin( GL_LINES );

		qglColor4f( 1, 0, 0, 1 );
		start[2] -= 5.0;
		end[2] += 5.0;
		qglVertex3fv( start );
		qglVertex3fv( end );
		start[2] += 5.0;
		end[2] -= 5.0;

		qglColor4f( 0, 1, 0, 1 );
		start[1] -= 5.0;
		end[1] += 5.0;
		qglVertex3fv( start );
		qglVertex3fv( end );
		start[1] += 5.0;
		end[1] -= 5.0;

		qglColor4f( 0, 0, 1, 1 );
		start[0] -= 5.0;
		end[0] += 5.0;
		qglVertex3fv( start );
		qglVertex3fv( end );
		start[0] += 5.0;
		end[0] -= 5.0;

		qglEnd();

		qglEnable( GL_TEXTURE_2D );
		qglDepthRange( 0, 1 );
	}
}

/*
================
DrawNormals

Draws vertex normals for debugging
================
*/
void DrawNormals( shaderCommands_t *input, int ztest ) {
	int    i;
	vec3_t temp;

	GL_Bind( tr.whiteImage );
	qglColor3f( 1, 1, 1 );

	if ( ztest ) {
		GL_State( GLS_POLYMODE_LINE );
	} else {
		GL_State( GLS_POLYMODE_LINE | GLS_DEPTHMASK_TRUE );
		qglDepthRange( 0, 0 ); // never occluded
	}

	qglBegin( GL_LINES );
	for ( i = 0; i < input->numVertexes; i++ ) {
		qglVertex3fv( input->xyz[i] );
		VectorMA( input->xyz[i], 2, input->normal[i], temp );
		qglVertex3fv( temp );
	}
	qglEnd();

	if ( !ztest ) {
		qglDepthRange( 0, 1 );
	}
}

void RB_GLFogStageIteratorFunc( void ) {
	glState.forcedStateBits |= GLS_FOG;
	tess.shader->optimalStageIteratorFunc();
	glState.forcedStateBits &= ~GLS_FOG;
}

/*
==============
RB_BeginSurface

We must set some things up before beginning any tesselation,
because a surface may be forced to perform a RB_End due
to overflow.
==============
*/
void RB_BeginSurface( shader_t *shader, int fogNum ) {
#ifdef ALICE_VITA
	R_VitaFaceBegin();
	rbVitaSuffix.pending = 0;
#endif
	tess.numIndexes = 0;
	tess.numVertexes = 0;
	tess.shader = shader;
	tess.dlightBits = 0; // will be OR'd in by surface functions

	if ( r_vertexLight->integer || glConfig.hardwareType == GLHW_PERMEDIA2 ) {
		tess.vertexColorValid = 1;
	} else {
		tess.vertexColorValid = 0;
	}

	if ( backEnd.viewParms.farplane_glFog && !tess.noFarplaneFog && ( !shader->isSky || backEnd.viewParms.extraFrustumPlanes ) && !backEnd.projection2D ) {
		fogNum = GLFOG_FOGNUM;
	}
	tess.fogNum = fogNum;

	if ( tess.fogNum == GLFOG_FOGNUM && shader->useGLFog && r_useglfog->integer ) {
		tess.xstages = shader->stages;
		tess.numPasses = shader->numUnfoggedPasses;
		tess.currentStageIteratorFunc = RB_GLFogStageIteratorFunc;
		return;
	}

	if ( tess.fogNum == 0 ) {
		tess.xstages = shader->stages;
		tess.numPasses = shader->numUnfoggedPasses;
		tess.currentStageIteratorFunc = shader->optimalStageIteratorFunc;
		return;
	}

	if ( tess.fogNum == GLFOG_FOGNUM ) {
		tess.xstages = shader->noGlFogStages;
		tess.numPasses = shader->numNoGlFogPasses;
	} else {
		tess.xstages = shader->fogStages;
		tess.numPasses = shader->numFogPasses;
	}

	if ( !shader->isSky ) {
		tess.currentStageIteratorFunc = RB_StageIteratorGeneric;
	} else {
		tess.currentStageIteratorFunc = shader->optimalStageIteratorFunc;
	}
}

#ifdef ALICE_VITA
// The Vita renderer always submits indexed arrays. The original diffuse
// and lightmap coordinates are already interleaved in the tessellator.
// Generated coordinates and any modifier still require writable storage.
static int DirectTexCoords( const textureBundle_t *bundle ) {
	if ( !bundle->numTexMods && bundle->image[0] ) {
		if ( bundle->tcGen == TCGEN_TEXTURE ) return 0;
		if ( bundle->tcGen == TCGEN_LIGHTMAP ) return 1;
	}
	return -1;
}

// Only immutable plane batches with white vertex modulation qualify.
// The first pass is raw diffuse + lightmap. A following single detail
// scale shares the original index upload and may also retain its vertices.
static int R_VitaWhitePass( const shaderStage_t *p ) {
	return p->rgbGen == CGEN_IDENTITY && !p->adjustColorsForFog &&
	       ( p->alphaGen == AGEN_IDENTITY || p->alphaGen == AGEN_SKIP );
}

static int R_VitaWhiteDetail( const shaderStage_t *stage ) {
	const textureBundle_t *b = &stage->bundle[0];
	return R_VitaWhitePass( stage ) && !stage->bundle[1].image[0] && b->image[0] &&
	       b->tcGen == TCGEN_TEXTURE && b->numTexMods == 1 && b->texMods[0].type == TMOD_SCALE;
}

// Every stage must read the source geometry exclusively in DrawElements.
// Generated UVs, per-vertex modulation, deformations, projections, fog and
// debug overlays still need ordinary client arrays.
int RB_VitaWhiteBaseOnly( void ) {
	if ( tess.currentStageIteratorFunc == RB_StageIteratorLightmappedMultitextureUnfogged )
		return 1;
	const shaderStage_t *p = tess.xstages[0];
	if ( tess.fogNum || !p || !R_VitaWhitePass(p) ||
	     DirectTexCoords(&p->bundle[0]) != 0 || DirectTexCoords(&p->bundle[1]) != 1 )
		return 0;
	if ( tess.numPasses == 1 ) return !tess.xstages[1];
	// On a hit, retain the suffix description until both independent
	// cache lookups have succeeded. Neither pass reads mutable vertices.
	return tess.numPasses == 2 && !p->isDetail && tess.xstages[1] &&
	       !tess.xstages[2] && R_VitaWhiteDetail( tess.xstages[1] );
}

static void R_VitaBasePass( const shaderStage_t *stage ) {
	if ( tess.numVertexes < 24 || !R_VitaFaceOnly() || !R_VitaWhitePass(stage) ||
	     DirectTexCoords(&stage->bundle[0]) != 0 || DirectTexCoords(&stage->bundle[1]) != 1 ) return;
	rbVitaFaces.pass = VITA_FACE_BASE;
	rbVitaFaces.detail = 0;
	if ( tess.numPasses > 1 && tess.xstages[1] ) {
		const shaderStage_t *next = tess.xstages[1];
		const textureBundle_t *b = &next->bundle[0];
		if ( R_VitaWhiteDetail( next ) ) {
			rbVitaFaces.detail = 1;
			memcpy( rbVitaFaces.scale, b->texMods[0].scale, sizeof(rbVitaFaces.scale) );
		}
	}
}
#endif

static void BindStageTexCoords( shaderCommands_t *input, int stage, int bundle ) {
#ifdef ALICE_VITA
	shaderStage_t *pass = input->xstages[stage];
	int source = pass ? DirectTexCoords( &pass->bundle[bundle] ) : -1;
	if ( source >= 0 ) {
		qglTexCoordPointer( 2, GL_FLOAT, sizeof( input->texCoords[0] ), input->texCoords[0][source] );
		return;
	}
#endif
	qglTexCoordPointer( 2, GL_FLOAT, 0, input->svars.texcoords[bundle] );
}

/*
===================
DrawMultitextured

output = t0 * t1 or t0 + t1

t0 = most upstream according to spec
t1 = most downstream according to spec
===================
*/
static void DrawMultitextured( shaderCommands_t *input, int stage ) {
	shaderStage_t *pStage;

	pStage = input->xstages[stage];

	GL_State( pStage->stateBits );

	//
	// base
	//
	BindStageTexCoords( input, stage, 0 );
	R_BindAnimatedImage( &pStage->bundle[0] );

	if ( pStage->stateBits & GLS_TEXENV_COMBINE4 ) {
		glState.multitextureEnv = pStage->multitextureEnv & MTENV_MASK;
		glState.texEnvCombine = GLS_TEXENV_COMBINE4;
		switch ( pStage->multitextureEnv & MTENV_MASK ) {
		case MTENV_ADD:
			qglTexEnvf( GL_TEXTURE_ENV, GL_COMBINE_RGB_ARB, GL_ADD );
			qglTexEnvf( GL_TEXTURE_ENV, GL_SOURCE0_RGB_ARB, GL_TEXTURE0_ARB );
			qglTexEnvf( GL_TEXTURE_ENV, GL_OPERAND0_RGB_ARB, GL_SRC_COLOR );
			qglTexEnvf( GL_TEXTURE_ENV, GL_SOURCE1_RGB_ARB, GL_ZERO );
			qglTexEnvf( GL_TEXTURE_ENV, GL_OPERAND1_RGB_ARB, GL_ONE_MINUS_SRC_COLOR );
			qglTexEnvf( GL_TEXTURE_ENV, GL_SOURCE2_RGB_ARB, GL_TEXTURE1_ARB );
			qglTexEnvf( GL_TEXTURE_ENV, GL_OPERAND2_RGB_ARB, GL_SRC_COLOR );
			qglTexEnvf( GL_TEXTURE_ENV, GL_SOURCE3_RGB_NV, GL_ZERO );
			qglTexEnvf( GL_TEXTURE_ENV, GL_OPERAND3_RGB_NV, GL_ONE_MINUS_SRC_COLOR );
			break;
		case MTENV_MODULATE:
			qglTexEnvf( GL_TEXTURE_ENV, GL_COMBINE_RGB_ARB, GL_MODULATE );
			qglTexEnvf( GL_TEXTURE_ENV, GL_SOURCE0_RGB_ARB, GL_TEXTURE0_ARB );
			qglTexEnvf( GL_TEXTURE_ENV, GL_OPERAND0_RGB_ARB, GL_SRC_COLOR );

			qglTexEnvf( GL_TEXTURE_ENV, GL_SOURCE1_RGB_ARB, GL_TEXTURE1_ARB );
			qglTexEnvf( GL_TEXTURE_ENV, GL_OPERAND1_RGB_ARB, GL_SRC_COLOR );
			break;
		default:
			ri.Printf( PRINT_WARNING, "Unknown MT mode for: %s\n", input->shader->name );
			break;
		}
	}

	//
	// lightmap/secondary pass
	//
	GL_SelectTexture( 1 );
	qglEnableClientState( GL_TEXTURE_COORD_ARRAY );

	if ( pStage->stateBits & GLS_TEXENV_COMBINE4 ) {
		glState.texEnvCombine = GLS_TEXENV_COMBINE4;
		GL_TexEnv( GL_COMBINE_ARB );
		qglTexEnvf( GL_TEXTURE_ENV, GL_COMBINE_RGB_ARB, GL_INTERPOLATE_ARB );

		qglTexEnvf( GL_TEXTURE_ENV, GL_SOURCE0_RGB_ARB, GL_PRIMARY_COLOR_ARB );
		qglTexEnvf( GL_TEXTURE_ENV, GL_OPERAND0_RGB_ARB, GL_SRC_COLOR );

		qglTexEnvf( GL_TEXTURE_ENV, GL_SOURCE1_RGB_ARB, GL_PREVIOUS_ARB );
		qglTexEnvf( GL_TEXTURE_ENV, GL_OPERAND1_RGB_ARB, GL_SRC_COLOR );

		qglTexEnvf( GL_TEXTURE_ENV, GL_SOURCE2_RGB_ARB, GL_PRIMARY_COLOR_ARB );
		qglTexEnvf( GL_TEXTURE_ENV, GL_OPERAND2_RGB_ARB, GL_SRC_ALPHA );
	} else if ( r_lightmap->integer && pStage->bundle[1].isLightmap ) {
		GL_TexEnv( GL_REPLACE );
	} else {
		switch ( pStage->multitextureEnv & MTENV_MASK ) {
		case MTENV_ADD:
			GL_TexEnv( GL_ADD );
			break;
		case MTENV_MODULATE:
			GL_TexEnv( GL_MODULATE );
			break;
		default:
			ri.Printf( PRINT_WARNING, "Unknown MT mode for: %s\n", input->shader->name );
			break;
		}
	}

	BindStageTexCoords( input, stage, 1 );

	R_BindAnimatedImage( &pStage->bundle[1] );

	R_DrawElements( input->numIndexes, input->indexes );

	//
	// disable texturing on TEXTURE1, then select TEXTURE0
	//
	//qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
	qglDisable( GL_TEXTURE_2D );
	qglDisableClientState( GL_TEXTURE_COORD_ARRAY );

	GL_SelectTexture( 0 );
}

static float    texCoordsArray[SHADER_MAX_VERTEXES][2];
static byte     colorArray[SHADER_MAX_VERTEXES][4];
static byte     clipBits[SHADER_MAX_VERTEXES];
static unsigned hitIndexes[SHADER_MAX_INDEXES];

static inline int RB_DlightIndexes( int first, int indexLimit, int numIndexes ) {
	for ( int i = first; i < indexLimit; i += 3 ) {
		int a, b, c;

		a = tess.indexes[i];
		b = tess.indexes[i + 1];
		c = tess.indexes[i + 2];
		if ( clipBits[a] & clipBits[b] & clipBits[c] ) {
			continue;
		}
		hitIndexes[numIndexes] = a;
		hitIndexes[numIndexes + 1] = b;
		hitIndexes[numIndexes + 2] = c;
		numIndexes += 3;
	}
	return numIndexes;
}

/*
===================
ProjectDlightTexture

Perform dynamic lighting with another rendering pass
===================
*/
static void ProjectDlightTexture( qboolean farplaneReady ) {
	int    i, l;
	vec3_t origin;
	vec3_t normal;
	float *texCoords;
	byte  *colors;
	int    numIndexes;
	float  scale;
	float  radius;
	vec3_t floatColor;

	if ( !backEnd.refdef.num_dlights ) {
		return;
	}

	if ( tess.fogNum == GLFOG_FOGNUM && !farplaneReady ) {
		RB_CalcAlphaFogDensities();
	}

	for ( l = 0; l < backEnd.refdef.num_dlights; l++ ) {
		dlight_t *dl, *pdl;

		if ( !( tess.dlightBits & ( 1 << l ) ) ) {
			continue; // this surface definately doesn't have any of this light
		}
		texCoords = texCoordsArray[0];
		colors = colorArray[0];

		dl = &backEnd.refdef.dlights[l];
		pdl = dl;
		VectorCopy( pdl->transformed, origin );
		radius = dl->radius;
		scale = 0.75f / radius;

		floatColor[0] = dl->color[0] * 255.0f;
		floatColor[1] = dl->color[1] * 255.0f;
		floatColor[2] = dl->color[2] * 255.0f;

		int vertexLimit = tess.numVertexes, indexLimit = tess.numIndexes;
#if defined(ALICE_VITA) && !defined(ALICE_VITA_VERIFY_COLORS)
		static vitaLightPlan_t plan;
		vertexLimit = R_VitaProjectPrefix( origin, radius, &indexLimit, &plan );
		backEnd.pc.c_dlightVertexes += tess.numVertexes - vertexLimit;
		if ( !indexLimit ) continue;
#endif
		i = 0;
#ifdef ALICE_VITA
#ifdef ALICE_VITA_VERIFY_COLORS
		static float testUV[SHADER_MAX_VERTEXES][2];
		static byte testRGBA[SHADER_MAX_VERTEXES][4], testBits[SHADER_MAX_VERTEXES];
		static unsigned tested;
		int check = R_VitaProjectUV( origin, floatColor, radius, scale, testUV, testBits, 0, vertexLimit );
		R_VitaProjectColors( origin, floatColor, radius, scale, testRGBA, check, NULL );
#else
		int projected, span = plan.count;
		do {
			const vitaLightSpan_t *r = span ? &plan.spans[--span] : NULL;
			projected = R_VitaProjectUV( origin, floatColor, radius, scale, texCoordsArray, clipBits,
			                             r ? r->firstVertex : 0, r ? r->endVertex : vertexLimit );
		} while ( span );
		i = projected;
		backEnd.pc.c_dlightVertexes += i;
		texCoords += i * 2;
		colors += i * 4;
#endif
#endif
		for ( ; i < vertexLimit; i++, texCoords += 2, colors += 4 ) {
			vec3_t dist;
			int    axis;
			int    clip;
			float  vertdist;
			float  modulate;

			backEnd.pc.c_dlightVertexes++;

			VectorCopy( tess.normal[i], normal );
			if ( fabs( normal[0] ) > fabs( normal[1] ) ) {
				if ( fabs( normal[0] ) > fabs( normal[2] ) ) {
					axis = 0;
				} else {
					axis = 2;
				}
			} else if ( fabs( normal[1] ) > fabs( normal[2] ) ) {
				axis = 1;
			} else {
				axis = 2;
			}

			VectorSubtract( origin, tess.xyz[i], dist );
			switch ( axis ) {
			case 0:
				texCoords[0] = 0.5f + dist[1] * scale;
				texCoords[1] = 0.5f + dist[2] * scale;
				break;
			case 1:
				texCoords[0] = 0.5f + dist[0] * scale;
				texCoords[1] = 0.5f + dist[2] * scale;
				break;
			default:
				texCoords[0] = 0.5f + dist[0] * scale;
				texCoords[1] = 0.5f + dist[1] * scale;
				break;
			}

			clip = 0;
			if ( texCoords[0] < 0.0f ) {
				clip |= 1;
			} else if ( texCoords[0] > 1.0f ) {
				clip |= 2;
			}
			if ( texCoords[1] < 0.0f ) {
				clip |= 4;
			} else if ( texCoords[1] > 1.0f ) {
				clip |= 8;
			}
			clipBits[i] = clip;

			vertdist = DotProduct( dist, normal );
			if ( vertdist > radius ) {
				colors[0] = 0;
				colors[1] = 0;
				colors[2] = 0;
			} else if ( vertdist < -radius ) {
				colors[0] = 0;
				colors[1] = 0;
				colors[2] = 0;
			} else {
				if ( vertdist < 0 ) {
					vertdist = -vertdist;
				}
				modulate = ( radius - vertdist ) * ( 1.0f / 0.75f ) * scale;
				if ( tess.fogNum == GLFOG_FOGNUM ) {
					modulate *= 1.0f - tess.alphaFogDensities[i];
				}
				colors[0] = myftol( floatColor[0] * modulate );
				colors[1] = myftol( floatColor[1] * modulate );
				colors[2] = myftol( floatColor[2] * modulate );
			}
			colors[3] = 255;
		}

#if defined(ALICE_VITA) && defined(ALICE_VITA_VERIFY_COLORS)
		if ( memcmp(testUV, texCoordsArray, check * sizeof(testUV[0])) ||
		     memcmp(testRGBA, colorArray, check * sizeof(testRGBA[0])) ||
		     memcmp(testBits, clipBits, check) )
			ri.Error( ERR_FATAL, "Projected light mismatch in %s", tess.shader->name );
		if ( (tested >> 19) != ((tested + check) >> 19) )
			ri.Printf( PRINT_ALL, "COLOR PROOF: projected=%u\n", tested + check );
		tested += check;
#endif
		// build a list of triangles that need light
#if defined(ALICE_VITA) && !defined(ALICE_VITA_VERIFY_COLORS)
		if ( plan.count ) {
			numIndexes = 0;
			for ( int j = plan.count - 1; j >= 0; --j ) {
				const vitaLightSpan_t *r = &plan.spans[j];
				numIndexes = RB_DlightIndexes( r->firstIndex, r->endIndex, numIndexes );
			}
		} else
#endif
		{
			numIndexes = RB_DlightIndexes( 0, indexLimit, 0 );
		}

		if ( !numIndexes ) {
			continue;
		}
#if defined(ALICE_VITA) && !defined(ALICE_VITA_VERIFY_COLORS)
		rbVitaLightRuns.indices = NULL;
		if ( projected ) {
			const byte *used = R_VitaMarkLightRuns( hitIndexes, numIndexes, vertexLimit );
			R_VitaProjectColors( origin, floatColor, radius, scale, colorArray, projected, used );
#ifdef ALICE_VITA_VERIFY_STREAM
			if ( used ) {
				static byte all[SHADER_MAX_VERTEXES][4];
				R_VitaProjectColors( origin, floatColor, radius, scale, all, projected, NULL );
				for ( int j = 0; j < numIndexes; ++j ) {
					unsigned v = hitIndexes[j];
					if ( !used[v >> 2] || ( v < (unsigned)projected && memcmp(all[v], colorArray[v], 4) ) )
						ri.Error( ERR_FATAL, "Light projection differs at vertex %u", v );
				}
			}
#endif
		}
#endif

		qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
		qglTexCoordPointer( 2, GL_FLOAT, 0, texCoordsArray[0] );

		qglEnableClientState( GL_COLOR_ARRAY );
		qglColorPointer( 4, GL_UNSIGNED_BYTE, 0, colorArray );

		GL_Bind( tr.dlightImage );
		// include GLS_DEPTHFUNC_EQUAL so alpha tested surfaces don't add light
		// where they aren't rendered
		if ( dl->type & additive ) {
			GL_State( GLS_SRCBLEND_ONE_MINUS_DST_COLOR | GLS_DSTBLEND_ONE | GLS_DEPTHFUNC_EQUAL );
		} else {
			GL_State( GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ONE | GLS_DEPTHFUNC_EQUAL );
		}
		R_DrawElements( numIndexes, hitIndexes );
#ifdef ALICE_VITA
		rbVitaLightRuns.indices = NULL;
#endif
		backEnd.pc.c_totalIndexes += numIndexes;
		backEnd.pc.c_dlightIndexes += numIndexes;
	}
}

/*
===============
ComputeColors
===============
*/
static void ComputeColors( shaderStage_t *pStage ) {
	int i;

	//
	// rgbGen
	//
	switch ( pStage->rgbGen ) {
	case CGEN_IDENTITY:
		memset( tess.svars.colors, 0xff, tess.numVertexes * 4 );
		break;
	case CGEN_IDENTITY_LIGHTING:
		memset( tess.svars.colors, tr.identityLightByte, tess.numVertexes * 4 );
		break;
	case CGEN_LIGHTING_DIFFUSE:
		if ( backEnd.sphereLightFunc ) {
			backEnd.sphereLightFunc( (unsigned char *)tess.svars.colors );
		}
		break;
	case CGEN_EXACT_VERTEX:
		memcpy( tess.svars.colors, tess.vertexColors, tess.numVertexes * sizeof( tess.vertexColors[0] ) );
		break;
	case CGEN_VERTEX:
		if ( !tess.vertexColorValid ) {
			ri.Printf( PRINT_WARNING, "Vertex color specified for shader '%s', but vertex colors are not valid for this model\n", tess.shader->name );
		} else if ( tr.identityLight == 1 ) {
			memcpy( tess.svars.colors, tess.vertexColors, tess.numVertexes * sizeof( tess.vertexColors[0] ) );
		} else {
			for ( i = 0; i < tess.numVertexes; i++ ) {
				tess.svars.colors[i][0] = tess.vertexColors[i][0] * tr.identityLight;
				tess.svars.colors[i][1] = tess.vertexColors[i][1] * tr.identityLight;
				tess.svars.colors[i][2] = tess.vertexColors[i][2] * tr.identityLight;
			}
		}
		break;
	case CGEN_ONE_MINUS_VERTEX:
		if ( tr.identityLight == 1 ) {
			for ( i = 0; i < tess.numVertexes; i++ ) {
				tess.svars.colors[i][0] = 255 - tess.vertexColors[i][0];
				tess.svars.colors[i][1] = 255 - tess.vertexColors[i][1];
				tess.svars.colors[i][2] = 255 - tess.vertexColors[i][2];
			}
		} else {
			for ( i = 0; i < tess.numVertexes; i++ ) {
				tess.svars.colors[i][0] = ( 255 - tess.vertexColors[i][0] ) * tr.identityLight;
				tess.svars.colors[i][1] = ( 255 - tess.vertexColors[i][1] ) * tr.identityLight;
				tess.svars.colors[i][2] = ( 255 - tess.vertexColors[i][2] ) * tr.identityLight;
			}
		}
		break;
	case CGEN_FOG_EXT:
	case CGEN_ALPHA_FOG:
		RB_CalcAlphaFogBlend( (unsigned char *)tess.svars.colors );
		break;
	case CGEN_FOG: {
		fog_t *fog;

		fog = tr.world->fogs + tess.fogNum;

		for ( i = 0; i < tess.numVertexes; i++ ) {
			*(int *)&tess.svars.colors[i] = fog->colorInt;
		}
	}
		break;
	case CGEN_WAVEFORM:
		RB_CalcWaveColor( &pStage->rgbWave, (unsigned char *)tess.svars.colors, NULL );
		break;
	case CGEN_MULTIPLY_BY_WAVEFORM:
		RB_CalcWaveColor( &pStage->rgbWave, (unsigned char *)tess.svars.colors, pStage->constantColor );
		break;
	case CGEN_ENTITY:
		RB_CalcColorFromEntity( (unsigned char *)tess.svars.colors );
		break;
	case CGEN_ONE_MINUS_ENTITY:
		RB_CalcColorFromOneMinusEntity( (unsigned char *)tess.svars.colors );
		break;
	case CGEN_CONSTANT:
		RB_CalcColorFromConstant( (unsigned char *)tess.svars.colors, pStage->constantColor );
		break;
	case CGEN_GLOBAL_COLOR:
		RB_CalcColorFromConstant( (unsigned char *)tess.svars.colors, backEnd.color2D );
		break;
	}

	//
	// alphaGen
	//
	switch ( pStage->alphaGen ) {
	case AGEN_SKIP:
		break;
	case AGEN_IDENTITY:
		if ( pStage->rgbGen != CGEN_IDENTITY && pStage->rgbGen != CGEN_LIGHTING_DIFFUSE ) {
			if ( ( pStage->rgbGen == CGEN_VERTEX && tr.identityLight != 1 ) ||
				pStage->rgbGen != CGEN_VERTEX ) {
				for ( i = 0; i < tess.numVertexes; i++ ) {
					tess.svars.colors[i][3] = 0xff;
				}
			}
		}
		break;
	case AGEN_WAVEFORM:
		RB_CalcWaveAlpha( &pStage->alphaWave, (unsigned char *)tess.svars.colors );
		break;
	case AGEN_LIGHTING_SPECULAR:
		RB_CalcSpecularAlpha( (unsigned char *)tess.svars.colors, pStage->alphaMax, pStage->specOrigin );
		break;
	case AGEN_ENTITY:
		RB_CalcAlphaFromEntity( (unsigned char *)tess.svars.colors );
		break;
	case AGEN_ONE_MINUS_ENTITY:
		RB_CalcAlphaFromOneMinusEntity( (unsigned char *)tess.svars.colors );
		break;
	case AGEN_VERTEX:
#ifdef ALICE_VITA
		// Both paths above copied the complete RGBA word.
		if ( pStage->rgbGen == CGEN_EXACT_VERTEX ||
		     ( pStage->rgbGen == CGEN_VERTEX && tess.vertexColorValid && tr.identityLight == 1 ) ) {
			break;
		}
#endif
		for ( i = 0; i < tess.numVertexes; i++ ) {
			tess.svars.colors[i][3] = tess.vertexColors[i][3];
		}
		break;
	case AGEN_ONE_MINUS_VERTEX:
		for ( i = 0; i < tess.numVertexes; i++ ) {
			tess.svars.colors[i][3] = 255 - tess.vertexColors[i][3];
		}
		break;
	case AGEN_CONSTANT:
		RB_CalcAlphaFromConstant( (unsigned char *)tess.svars.colors, pStage->constantColor[3] );
		break;
	case AGEN_GLOBAL_ALPHA:
		RB_CalcAlphaFromConstant( (unsigned char *)tess.svars.colors, backEnd.color2D[3] );
		break;
	case AGEN_DOT:
		RB_CalcAlphaFromDot( (unsigned char *)tess.svars.colors, pStage->alphaMin, pStage->alphaMax );
		break;
	case AGEN_ONE_MINUS_DOT:
		RB_CalcAlphaFromOneMinusDot( (unsigned char *)tess.svars.colors, pStage->alphaMin, pStage->alphaMax );
		break;
	case AGEN_PORTAL: {
		unsigned char alpha;

		for ( i = 0; i < tess.numVertexes; i++ ) {
			float  len;
			vec3_t v;

			VectorSubtract( tess.xyz[i], backEnd.viewParms.or.origin, v );
			len = VectorLength( v );

			len /= tess.shader->portalRange;

			if ( len < 0 ) {
				alpha = 0;
			} else if ( len > 1 ) {
				alpha = 0xff;
			} else {
				alpha = len * 0xff;
			}

			tess.svars.colors[i][3] = alpha;
		}
	}
		break;
	case AGEN_SKYALPHA:
		RB_CalcAlphaFromConstant( (unsigned char *)tess.svars.colors, (byte)( backEnd.refdef.sky_alpha * 0xff ) );
		break;
	case AGEN_ONE_MINUS_SKYALPHA:
		RB_CalcAlphaFromConstant( (unsigned char *)tess.svars.colors, (byte)( ( 1.0 - backEnd.refdef.sky_alpha ) * 0xff ) );
		break;
	}

	//
	// fog adjustment for colors to fade out as fog increases
	//
	if ( pStage->adjustColorsForFog ) {
		if ( pStage->useAlphaFog ) {
			switch ( pStage->adjustColorsForFog ) {
			case ACFF_MODULATE_RGB:
				RB_CalcModulateColorsByFog_Alpha( (unsigned char *)tess.svars.colors );
				break;
			case ACFF_MODULATE_ALPHA:
				RB_CalcModulateAlphasByFog_Alpha( (unsigned char *)tess.svars.colors );
				break;
			case ACFF_MODULATE_RGBA:
				RB_CalcModulateRGBAsByFog_Alpha( (unsigned char *)tess.svars.colors );
				break;
			default:
				ri.Error( ERR_DROP, "ComputeColors - invalid adjustColorsForFog value '%d'\n", pStage->adjustColorsForFog );
				break;
			}
		} else {
			switch ( pStage->adjustColorsForFog ) {
			case ACFF_MODULATE_RGB:
				RB_CalcModulateColorsByFog( (unsigned char *)tess.svars.colors );
				break;
			case ACFF_MODULATE_ALPHA:
				RB_CalcModulateAlphasByFog( (unsigned char *)tess.svars.colors );
				break;
			case ACFF_MODULATE_RGBA:
				RB_CalcModulateRGBAsByFog( (unsigned char *)tess.svars.colors );
				break;
			default:
				ri.Error( ERR_DROP, "ComputeColors - invalid adjustColorsForFog value '%d'\n", pStage->adjustColorsForFog );
				break;
			}
		}
	}
}

/*
===============
ComputeTexCoords
===============
*/
#ifdef ALICE_VITA
#include "tr_vita_detail.h"
#endif

static void ComputeTexCoords( shaderStage_t *pStage ) {
	int i;
	int b;

	for ( b = 0; b < NUM_TEXTURE_BUNDLES; b++ ) {
		int tm;

		if ( !pStage->bundle[b].image[0] ) {
			return;
		}
#ifdef ALICE_VITA
		if ( DirectTexCoords( &pStage->bundle[b] ) >= 0 ) continue;
		const textureBundle_t *bundle = &pStage->bundle[b];
		if ( bundle->tcGen == TCGEN_TEXTURE && bundle->numTexMods == 1 &&
		     bundle->texMods[0].type == TMOD_SCALE ) {
			const float s = bundle->texMods[0].scale[0], t = bundle->texMods[0].scale[1];
			vec2_t *out = tess.svars.texcoords[b];
			i = R_VitaScaledDetails( tess.numVertexes, tess.texCoords, bundle->texMods[0].scale, out );
			for ( ; i < tess.numVertexes; ++i ) {
				out[i][0] = tess.texCoords[i][0][0] * s;
				out[i][1] = tess.texCoords[i][0][1] * t;
			}
			continue;
		}
#endif

		//
		// generate the texture coordinates
		//
		switch ( pStage->bundle[b].tcGen ) {
		case TCGEN_IDENTITY:
			memset( tess.svars.texcoords[b], 0, sizeof( float ) * 2 * tess.numVertexes );
			break;
		case TCGEN_TEXTURE:
			for ( i = 0; i < tess.numVertexes; i++ ) {
				tess.svars.texcoords[b][i][0] = tess.texCoords[i][0][0];
				tess.svars.texcoords[b][i][1] = tess.texCoords[i][0][1];
			}
			break;
		case TCGEN_LIGHTMAP:
			for ( i = 0; i < tess.numVertexes; i++ ) {
				tess.svars.texcoords[b][i][0] = tess.texCoords[i][1][0];
				tess.svars.texcoords[b][i][1] = tess.texCoords[i][1][1];
			}
			break;
		case TCGEN_VECTOR:
			for ( i = 0; i < tess.numVertexes; i++ ) {
				tess.svars.texcoords[b][i][0] = DotProduct( tess.xyz[i], pStage->bundle[b].tcGenVectors[0] );
				tess.svars.texcoords[b][i][1] = DotProduct( tess.xyz[i], pStage->bundle[b].tcGenVectors[1] );
			}
			break;
		case TCGEN_FOG:
			RB_CalcFogTexCoords( (float *)tess.svars.texcoords[b] );
			break;
		case TCGEN_FARPLANE_FOG:
			RB_CalcFarplaneFogTexCoords( (float *)tess.svars.texcoords[b], b );
			break;
		case TCGEN_ENVIRONMENT_MAPPED:
			RB_CalcEnvironmentTexCoords( (float *)tess.svars.texcoords[b] );
			break;
		default:
			ri.Printf( PRINT_DEVELOPER, "WARNING: invalid tcGen '%d' specified for shader '%s'\n", pStage->bundle[b].tcGen, tess.shader->name );
			return;
		}

		//
		// alter texture coordinates
		//
		for ( tm = 0; tm < pStage->bundle[b].numTexMods; tm++ ) {
			switch ( pStage->bundle[b].texMods[tm].type ) {
			case TMOD_NONE:
				tm = TR_MAX_TEXMODS; // break out of for loop
				break;

			case TMOD_TURBULENT:
				RB_CalcTurbulentTexCoords( &pStage->bundle[b].texMods[tm].wave,
					(float *)tess.svars.texcoords[b] );
				break;

			case TMOD_ENTITY_TRANSLATE:
				RB_CalcScrollTexCoords( backEnd.currentEntity->e.shaderTexCoord,
					(float *)tess.svars.texcoords[b] );
				break;

			case TMOD_SCROLL:
				RB_CalcScrollTexCoords( pStage->bundle[b].texMods[tm].scroll,
					(float *)tess.svars.texcoords[b] );
				break;

			case TMOD_SCALE:
				RB_CalcScaleTexCoords( pStage->bundle[b].texMods[tm].scale,
					(float *)tess.svars.texcoords[b] );
				break;

			case TMOD_STRETCH:
				RB_CalcStretchTexCoords( &pStage->bundle[b].texMods[tm].wave,
					(float *)tess.svars.texcoords[b] );
				break;

			case TMOD_TRANSFORM:
				RB_CalcTransformTexCoords( &pStage->bundle[b].texMods[tm],
					(float *)tess.svars.texcoords[b] );
				break;

			case TMOD_ROTATE:
				RB_CalcRotateTexCoords( pStage->bundle[b].texMods[tm].rotateSpeed,
					(float *)tess.svars.texcoords[b] );
				break;

			case TMOD_OFFSET:
				RB_CalcOffsetTexCoords( pStage->bundle[b].texMods[tm].scroll,
					(float *)tess.svars.texcoords[b] );
				break;

			case TMOD_PARALLAX:
				RB_CalcParallaxTexCoords( pStage->bundle[b].texMods[tm].rate,
					(float *)tess.svars.texcoords[b] );
				break;

			case TMOD_MACRO:
				RB_CalcMacroTexCoords( pStage->bundle[b].texMods[tm].scale,
					(float *)tess.svars.texcoords[b] );
				break;
			}
		}
	}
}

static qboolean ComputeFog( void ) {
	if ( tess.fogNum ) {
		if ( tess.fogNum == GLFOG_FOGNUM ) {
			if ( tess.shader->fogPassFlags & FOGPASS_GLFOG_ALPHA ) {
				RB_CalcAlphaFogDensities();
#ifdef ALICE_VITA
				// The stage loop changes colors and UVs only. Lighting
				// projections in this batch can reuse the same distances.
				return qtrue;
#endif
			}
		} else if ( tess.shader->fogPassFlags & FOGPASS_FOG_ALPHA ) {
			RB_CalcAlphaFogDensities();
		}
	}
	return qfalse;
}

#ifdef ALICE_VITA
void RB_VitaResolvePending( void ) {
	RB_VitaCopyPending();
	if ( rbVitaFaces.pass == VITA_FACE_DETAIL )
		ComputeTexCoords( tess.xstages[1] );
}

const glIndex_t *rbVitaStageIndexes;
unsigned rbVitaStageVertices;
#endif

/*
** RB_IterateStagesGeneric
*/
static void RB_IterateStagesGeneric( shaderCommands_t *input ) {
	int stage;
	unsigned long stateBits;

#ifdef ALICE_VITA
	// All deformations have finished. The passes can change colors and
	// coordinates, but they draw the same triangles. Exclude lighting
	// projections and any other draws outside this loop.
	rbVitaFaces.detail = rbVitaFaces.pass = 0;
	rbVitaStageVertices = 0;
	rbVitaStageIndexes = input->numPasses > 1 ? input->indexes : NULL;
#endif
	for ( stage = 0; stage < MAX_SHADER_STAGES; stage++ ) {
		shaderStage_t *pStage = tess.xstages[stage];

		if ( !pStage ) {
			break;
		}

		if ( pStage->isDetail && !r_detailTextures->integer ) {
			continue;
		}

		if ( pStage->alphaGen == AGEN_SKYALPHA && backEnd.refdef.sky_alpha < 0.01f ) {
			continue;
		}

		if ( pStage->alphaGen == AGEN_ONE_MINUS_SKYALPHA && backEnd.refdef.sky_alpha > 0.99f ) {
			continue;
		}

		if ( pStage->bundle[0].tcGen == TCGEN_FARPLANE_FOG && ( !tess.numFarplaneFoggedVertexes || tess.numFarplaneFoggedVertexes == tess.numVertexes ) ) {
			continue;
		}

#ifdef ALICE_VITA
		if ( stage == 1 && rbVitaFaces.detail ) {
			// Both passes use identical all-white colors. The first
			// draw already filled the same scratch array. If its geometry
			// was resident, generate scaled UVs only on a detail miss.
			rbVitaFaces.pass = VITA_FACE_DETAIL;
			if ( !rbVitaSuffix.pending ) ComputeTexCoords( pStage );
		} else
#endif
		{
			ComputeColors( pStage );
			ComputeTexCoords( pStage );
#ifdef ALICE_VITA
			if ( !stage ) R_VitaBasePass( pStage );
#endif
		}

		if ( !setArraysOnce ) {
			qglEnableClientState( GL_COLOR_ARRAY );
			qglColorPointer( 4, GL_UNSIGNED_BYTE, 0, input->svars.colors );
		}

		//
		// do multitexture
		//
		if ( pStage->bundle[1].image[0] != 0 ) {
			DrawMultitextured( input, stage );
		} else {
			if ( !setArraysOnce ) {
				BindStageTexCoords( input, stage, 0 );
			}

			//
			// set state
			//
			if ( pStage->bundle[0].vertexLightmap && ( r_vertexLight->integer || glConfig.hardwareType == GLHW_PERMEDIA2 ) && r_lightmap->integer ) {
				GL_Bind( tr.whiteImage );
			} else
				R_BindAnimatedImage( &pStage->bundle[0] );

			stateBits = pStage->stateBits;
			if ( input->numPasses == 1 && pStage->alphaGen == AGEN_ENTITY && ( stateBits & GLS_SRCBLEND_BITS ) == GLS_SRCBLEND_SRC_ALPHA &&
				backEnd.currentEntity && !backEnd.currentEntity->e.shaderRGBA[3] ) {
				stateBits &= ~GLS_DEPTHMASK_TRUE;
			}

			GL_State( stateBits | ( backEnd.projection2D ? GLS_DEPTHTEST_DISABLE : 0 ) );

			//
			// draw
			//
			R_DrawElements( input->numIndexes, input->indexes );
		}
#ifdef ALICE_VITA
		rbVitaFaces.pass = 0;
#endif
		// allow skipping out to show just lightmaps during development
		if ( r_lightmap->integer && ( pStage->bundle[0].isLightmap || pStage->bundle[1].isLightmap || pStage->bundle[0].vertexLightmap ) ) {
			break;
		}
	}
#ifdef ALICE_VITA
	rbVitaStageIndexes = NULL;
#endif
}


/*
** RB_StageIteratorGeneric
*/
void RB_StageIteratorGeneric( void ) {
	shaderCommands_t *input;

	input = &tess;

	RB_DeformTessGeometry();

	qboolean farplaneReady = ComputeFog();

	//
	// log this call
	//
	if ( r_logFile->integer ) {
		// don't just call LogComment, or we will get
		// a call to va() every frame!
		GLimp_LogComment( va( "--- RB_StageIteratorGeneric( %s ) ---\n", tess.shader->name ) );
	}

	//
	// set face culling appropriately
	//
	GL_Cull( input->shader->cullType );

	// set polygon offset if necessary
	if ( input->shader->polygonOffset ) {
		qglEnable( GL_POLYGON_OFFSET_FILL );
		qglPolygonOffset( r_offsetFactor->value, r_offsetUnits->value );
	}

	//
	// if there is only a single pass then we can enable color
	// and texture arrays before we compile, otherwise we need
	// to avoid compiling those arrays since they will change
	// during multipass rendering
	//
	if ( tess.numPasses > 1 || ( input->xstages[0] && input->xstages[0]->multitextureEnv ) ) {
		setArraysOnce = qfalse;
		qglDisableClientState( GL_COLOR_ARRAY );
		qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
	} else {
		setArraysOnce = qtrue;

		qglEnableClientState( GL_COLOR_ARRAY );
		qglColorPointer( 4, GL_UNSIGNED_BYTE, 0, tess.svars.colors );

		qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
		BindStageTexCoords( input, 0, 0 );
	}

	//
	// lock XYZ
	//
	qglVertexPointer( 3, GL_FLOAT, 16, input->xyz ); // padded for SIMD
	if ( qglLockArraysEXT ) {
		qglLockArraysEXT( 0, input->numVertexes );
		GLimp_LogComment( "glLockArraysEXT\n" );
	}

	//
	// enable color and texcoord arrays after the lock if necessary
	//
	if ( !setArraysOnce ) {
		qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
		qglEnableClientState( GL_COLOR_ARRAY );
	}

	//
	// call shader function
	//
	RB_IterateStagesGeneric( input );

	//
	// now do any dynamic lighting needed
	//
	if ( tess.dlightBits && !tess.noDlights && tess.shader->sort <= SS_OPAQUE ) {
		ProjectDlightTexture( farplaneReady );
	}

	//
	// unlock arrays
	//
	if ( qglUnlockArraysEXT ) {
		qglUnlockArraysEXT();
		GLimp_LogComment( "glUnlockArraysEXT\n" );
	}

	//
	// reset polygon offset
	//
	if ( input->shader->polygonOffset ) {
		qglDisable( GL_POLYGON_OFFSET_FILL );
	}
}

#ifdef ALICE_VITA
void (*rbVitaDrawVertexStage)( void );

void RB_StageIteratorVitaVertex( void ) {
	if ( !tess.vertexColorValid || tr.identityLight != 1 || tess.fogNum ||
	     tess.dlightBits || tess.numPasses != 1 || !tess.xstages[0] ||
	     tess.xstages[1] || backEnd.projection2D || r_logFile->integer ||
	     qglLockArraysEXT || qglUnlockArraysEXT || !rbVitaDrawVertexStage ) {
		RB_StageIteratorGeneric();
		return;
	}
	shaderStage_t *pass = tess.xstages[0];
	GL_Cull( tess.shader->cullType );
	setArraysOnce = qtrue;
	// Preserve the scratch array and client pointers used by later passes.
	memcpy( tess.svars.colors, tess.vertexColors, tess.numVertexes * sizeof( tess.vertexColors[0] ) );
	R_BindAnimatedImage( &pass->bundle[0] );
	GL_State( pass->stateBits );
	rbVitaDrawVertexStage();
}
#endif

void RB_StageIteratorVertexLitTextureUnfogged( void ) {
	shaderCommands_t *input;
	shader_t         *shader;

	input = &tess;

	shader = input->shader;

	//
	// compute colors
	//
	if ( backEnd.sphereLightFunc ) {
		backEnd.sphereLightFunc( (unsigned char *)tess.svars.colors );
	} else {
		RB_CalcDiffuseColor( (unsigned char *)tess.svars.colors );
	}

	//
	// log this call
	//
	if ( r_logFile->integer ) {
		// don't just call LogComment, or we will get
		// a call to va() every frame!
		GLimp_LogComment( va( "--- RB_StageIteratorVertexLitTexturedUnfogged( %s ) ---\n", tess.shader->name ) );
	}

	//
	// set face culling appropriately
	//
	GL_Cull( input->shader->cullType );

#ifdef ALICE_VITA
	// The lit iterator has already populated svars.colors. Its three
	// client arrays have exactly the vertex iterator's layout, including
	// the padded stride on texture coordinates. Keep the actual index
	// maximum and the adapter's portal, replacement and format checks.
	if ( !input->dlightBits && !qglLockArraysEXT && !qglUnlockArraysEXT &&
	     !r_logFile->integer && rbVitaDrawVertexStage ) {
		shaderStage_t *pass = input->xstages[0];
		R_BindAnimatedImage( &pass->bundle[0] );
		GL_State( pass->stateBits );
		rbVitaDrawVertexStage();
		return;
	}
#endif

	//
	// set arrays and lock
	//
	qglEnableClientState( GL_COLOR_ARRAY );
	qglEnableClientState( GL_TEXTURE_COORD_ARRAY );

	qglColorPointer( 4, GL_UNSIGNED_BYTE, 0, tess.svars.colors );
	qglTexCoordPointer( 2, GL_FLOAT, 16, tess.texCoords[0][0] );
	qglVertexPointer( 3, GL_FLOAT, 16, input->xyz );

	if ( qglLockArraysEXT ) {
		qglLockArraysEXT( 0, input->numVertexes );
		GLimp_LogComment( "glLockArraysEXT\n" );
	}

	//
	// call special shade routine
	//
	R_BindAnimatedImage( &tess.xstages[0]->bundle[0] );
	GL_State( tess.xstages[0]->stateBits );
	R_DrawElements( input->numIndexes, input->indexes );

	//
	// now do any dynamic lighting needed
	//
	if ( tess.dlightBits && !tess.noDlights && tess.shader->sort <= SS_OPAQUE ) {
		ProjectDlightTexture( qfalse );
	}

	//
	// unlock arrays
	//
	if ( qglUnlockArraysEXT ) {
		qglUnlockArraysEXT();
		GLimp_LogComment( "glUnlockArraysEXT\n" );
	}
}

//define	REPLACE_MODE

void RB_StageIteratorLightmappedMultitextureUnfogged( void ) {
	shaderCommands_t *input;

	input = &tess;

	//
	// log this call
	//
	if ( r_logFile->integer ) {
		// don't just call LogComment, or we will get
		// a call to va() every frame!
		GLimp_LogComment( va( "--- RB_StageIteratorLightmappedMultitextureUnfogged( %s ) ---\n", tess.shader->name ) );
	}

	//
	// set face culling appropriately
	//
	GL_Cull( input->shader->cullType );

	//
	// set color, pointers, and lock
	//
	GL_State( GLS_DEFAULT );
	qglVertexPointer( 3, GL_FLOAT, 16, input->xyz );

#ifdef REPLACE_MODE
	qglDisableClientState( GL_COLOR_ARRAY );
	qglColor3f( 1, 1, 1 );
	qglShadeModel( GL_FLAT );
#else
	qglEnableClientState( GL_COLOR_ARRAY );
	qglColorPointer( 4, GL_UNSIGNED_BYTE, 0, tess.constantColor255 );
#endif

	//
	// select base stage
	//
	GL_SelectTexture( 0 );
	qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
	R_BindAnimatedImage( &tess.xstages[0]->bundle[0] );
	qglTexCoordPointer( 2, GL_FLOAT, 16, tess.texCoords[0][0] );

	//
	// configure second stage
	//
	GL_SelectTexture( 1 );
	qglEnable( GL_TEXTURE_2D );
	if ( r_lightmap->integer ) {
		GL_TexEnv( GL_REPLACE );
	} else {
		GL_TexEnv( GL_MODULATE );
	}
	R_BindAnimatedImage( &tess.xstages[0]->bundle[1] );
	qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
	qglTexCoordPointer( 2, GL_FLOAT, 16, tess.texCoords[0][1] );

	//
	// lock arrays
	//
	if ( qglLockArraysEXT ) {
		qglLockArraysEXT( 0, input->numVertexes );
		GLimp_LogComment( "glLockArraysEXT\n" );
	}

#ifdef ALICE_VITA
	if ( tess.numVertexes >= 24 && R_VitaFaceOnly() ) {
		rbVitaFaces.pass = VITA_FACE_BASE;
		rbVitaFaces.detail = 0;
	}
#endif
	R_DrawElements( input->numIndexes, input->indexes );
#ifdef ALICE_VITA
	rbVitaFaces.pass = 0;
#endif

	//
	// disable texturing on TEXTURE1, then select TEXTURE0
	//
	qglDisable( GL_TEXTURE_2D );
	qglDisableClientState( GL_TEXTURE_COORD_ARRAY );

	GL_SelectTexture( 0 );
#ifdef REPLACE_MODE
	GL_TexEnv( GL_MODULATE );
	qglShadeModel( GL_SMOOTH );
#endif

	//
	// now do any dynamic lighting needed
	//
	if ( tess.dlightBits && !tess.noDlights && tess.shader->sort <= SS_OPAQUE ) {
		ProjectDlightTexture( qfalse );
	}

	//
	// unlock arrays
	//
	if ( qglUnlockArraysEXT ) {
		qglUnlockArraysEXT();
		GLimp_LogComment( "glUnlockArraysEXT\n" );
	}
}

/*
** RB_EndSurface
*/
void RB_EndSurface( void ) {
	shaderCommands_t *input;

	input = &tess;

	if ( input->numIndexes == 0 ) {
		return;
	}

	if ( input->indexes[SHADER_MAX_INDEXES - 1] != 0 ) {
		ri.Error( ERR_DROP, "RB_EndSurface() - SHADER_MAX_INDEXES hit" );
	}
	if ( input->xyz[SHADER_MAX_VERTEXES - 1][0] != 0 ) {
		ri.Error( ERR_DROP, "RB_EndSurface() - SHADER_MAX_VERTEXES hit" );
	}

	if ( tess.shader == tr.shadowShader ) {
		RB_ShadowTessEnd();
		tess.numIndexes = 0;
		return;
	}

	// for debugging of sort order issues, stop rendering after a given sort value
	if ( r_debugSort->integer && r_debugSort->integer < tess.shader->sort ) {
		return;
	}

	//
	// update performance counters
	//
	backEnd.pc.c_shaders++;
	backEnd.pc.c_vertexes += tess.numVertexes;
	backEnd.pc.c_indexes += tess.numIndexes;
	backEnd.pc.c_totalIndexes += tess.numIndexes * tess.numPasses;

	//
	// call off to shader specific tess end function
	//
	tess.currentStageIteratorFunc();

	//
	// draw debugging stuff
	//
	if ( !( backEnd.refdef.rdflags & RDF_NOWORLDMODEL ) && !backEnd.projection2D ) {
		if ( r_showtris->integer ) {
			DrawTris( input, r_showtris->integer );
		}
		if ( r_shownormals->integer ) {
			DrawNormals( input, r_shownormals->integer > 1 );
		}
	}
	// clear shader so we can tell we don't have any unclosed surfaces
	tess.numIndexes = 0;

	GLimp_LogComment( "----------\n" );
}
