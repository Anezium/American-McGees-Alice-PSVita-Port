#include "tr_local.h"
#ifdef ALICE_VITA
#include "../fgame/vita_angle_pair.h"

// Exact input rows consumed by RB_DrawSprite. Parallel sprites get both
// axes from the view, including when a second camera draws the same list.
unsigned R_VitaSpriteAxes( qhandle_t handle ) {
	const model_t *model = R_GetModelByHandle( handle );
	if ( !model || !model->sprite || !model->sprite->shader ) return 7;
	switch ( model->sprite->shader->sprite.type ) {
	case SPRITE_PARALLEL:
	case SPRITE_PARALLEL_UPRIGHT: return 0;
	case SPRITE_PARALLEL_ORIENTED: return 2;
	case SPRITE_ORIENTED: return 6;
	default: return 7;
	}
}

// RB_DrawSprite only needs to know whether the quad was rejected.
// One front corner is sufficient to move to the next plane, with the
// original strict comparison even for a sprite touching a plane.
static int R_SpriteOutside( vec3_t points[4], const viewParms_t *view ) {
	for ( int i = 0; i < view->extraFrustumPlanes + 4; ++i ) {
		const cplane_t *plane = &view->frustum[i];
		if ( DotProduct(points[0], plane->normal) > plane->dist ||
		     DotProduct(points[1], plane->normal) > plane->dist ||
		     DotProduct(points[2], plane->normal) > plane->dist ||
		     DotProduct(points[3], plane->normal) > plane->dist ) continue;
		return 1;
	}
	return 0;
}
#endif

int CullSprite( vec3_t points[4] ) {
	int			i, j;
	int			anyBack;
	int			front, back;
	float		dists[8];
	cplane_t	*frust;

	anyBack = 0;
	for ( i = 0 ; i < backEnd.viewParms.extraFrustumPlanes + 4 ; i++ ) {
		frust = &backEnd.viewParms.frustum[i];

		front = back = 0;
		for (j=0 ; j<4 ; j++) {
			dists[j] = DotProduct(points[j], frust->normal);
			if ( dists[j] > frust->dist ) {
				front = 1;
				if ( back ) {
					break;		// a point is in front
				}
			} else {
				back = 1;
			}
		}
		if ( !front ) {
			// all points were behind one of the planes
			return CULL_OUT;
		}
		anyBack |= back;
	}

	if ( !anyBack ) {
		return CULL_IN;		// completely inside frustum
	}

	return CULL_CLIP;		// partially clipped
}

static void R_SpritePoints( const refSprite_t *spr, float org_x, float org_y, float scale,
                             vec3_t right, vec3_t up, vec3_t points[4] ) {
	VectorScale( up, scale, up );
	VectorScale( right, scale, right );

	VectorMA( spr->origin, org_y, up, points[0] );
	VectorMA( points[0], -org_x, right, points[0] );
	VectorMA( spr->origin, org_y, up, points[1] );
	VectorMA( points[1], org_x, right, points[1] );
	VectorMA( spr->origin, -org_y, up, points[2] );
	VectorMA( points[2], -org_x, right, points[2] );
	VectorMA( spr->origin, -org_y, up, points[3] );
	VectorMA( points[3], org_x, right, points[3] );
}

static void RB_EmitSprite( refSprite_t *spr, vec3_t points[4] ) {
#ifdef ALICE_VITA
	RB_CHECKOVERFLOW( 4, 6 );
#else
	RB_CheckOverflow( 4, 6 );
#endif

	*( int * )tess.vertexColors[ tess.numVertexes ] =
		*( int * )tess.vertexColors[ tess.numVertexes + 1 ] =
		*( int * )tess.vertexColors[ tess.numVertexes + 2 ] =
		*( int * )tess.vertexColors[ tess.numVertexes + 3 ] = *( int * )spr->shaderRGBA;

	tess.vertexColorValid = 1;

	tess.texCoords[ tess.numVertexes ][0][0] = 0;
	tess.texCoords[ tess.numVertexes ][0][1] = 0;
	tess.texCoords[ tess.numVertexes + 1 ][0][0] = 1;
	tess.texCoords[ tess.numVertexes + 1 ][0][1] = 0;
	tess.texCoords[ tess.numVertexes + 2 ][0][0] = 0;
	tess.texCoords[ tess.numVertexes + 2 ][0][1] = 1;
	tess.texCoords[ tess.numVertexes + 3 ][0][0] = 1;
	tess.texCoords[ tess.numVertexes + 3 ][0][1] = 1;

	VectorCopy( points[0], tess.xyz[ tess.numVertexes ] );
	VectorCopy( points[1], tess.xyz[ tess.numVertexes + 1 ] );
	VectorCopy( points[2], tess.xyz[ tess.numVertexes + 2 ] );
	VectorCopy( points[3], tess.xyz[ tess.numVertexes + 3 ] );

	tess.indexes[ tess.numIndexes ] = tess.numVertexes + 2;
	tess.indexes[ tess.numIndexes + 1 ] = tess.numVertexes + 1;
	tess.indexes[ tess.numIndexes + 2 ] = tess.numVertexes;
	tess.indexes[ tess.numIndexes + 3 ] = tess.numVertexes + 2;
	tess.indexes[ tess.numIndexes + 4 ] = tess.numVertexes + 3;
	tess.indexes[ tess.numIndexes + 5 ] = tess.numVertexes + 1;

	tess.spriteFrame = spr->frame;
	tess.numVertexes += 4;
	tess.numIndexes += 6;
}

#ifdef ALICE_VITA
// Private projection results for the command directly after the world.
// A zero status leaves the original renderer in charge of that sprite.
enum { SPRITE_OUTSIDE = 1, SPRITE_READY = 2 };
static vec3_t spritePoints[VITA_SPRITE_LIMIT][4];
static byte spriteResult[VITA_SPRITE_LIMIT];

// AlicePose reads the immutable command, its view, and registered model
// metadata only. In particular it must not use backEnd, tess, GL or the
// engine thread's angle cache. Keep nonzero rolls on the ordinary path.
static int R_VitaSpriteProjection( const refSprite_t *spr, const sprite_t *mat,
                                    const viewParms_t *view, vec3_t points[4] ) {
	vec3_t right, up;
	if ( mat->shader->sprite.type == SPRITE_PARALLEL ) {
		VectorCopy( view->or.axis[2], up );
		if ( view->isMirror ) {
			VectorCopy( view->or.axis[1], right );
		} else {
			VectorScale( view->or.axis[1], -1, right );
		}
	} else if ( mat->shader->sprite.type == SPRITE_PARALLEL_ORIENTED &&
	            spr->axis[1][2] == 0.0f && spr->axis[1][1] > 0.0f ) {
		// VitaAnglePair(+/-0) returns (+/-0, 1). Preserve signed zero
		// in both multiply-adds rather than substituting the view axes.
		float sr = spr->axis[1][2];
		for ( int i = 0; i < 3; ++i ) {
			right[i] = view->or.axis[1][i] + sr * view->or.axis[2][i];
			up[i] = view->or.axis[2][i] - sr * view->or.axis[1][i];
		}
	} else {
		return 0;
	}
	R_SpritePoints( spr, mat->origin_x, mat->origin_y, mat->scale * spr->scale, right, up, points );
	return R_SpriteOutside( points, view ) ? SPRITE_OUTSIDE : SPRITE_READY;
}

void RB_VitaProjectSprites( const drawSurfsCommand_t *cmd, int first, int end ) {
	for ( int i = first; i < end; ++i ) {
		spriteResult[i] = 0;
		const refSprite_t *spr = cmd->drawSurfs[i].surface;
		if ( !spr || spr->surftype != SF_SPRITE || !spr->hModel ) continue;
		const model_t *model = R_GetModelByHandle( spr->hModel );
		if ( !model || !model->sprite || !model->sprite->shader ) continue;
		spriteResult[i] = R_VitaSpriteProjection( spr, model->sprite, &cmd->viewParms, spritePoints[i] );
	}
}

int RB_VitaEmitSprite( refSprite_t *spr, int index ) {
	if ( !spriteResult[index] ) return 0;
#ifdef ALICE_VITA_VERIFY_MARKS
	if ( (spriteResult[index] == SPRITE_OUTSIDE) != (CullSprite( spritePoints[index] ) == CULL_OUT) )
		ri.Error( ERR_FATAL, "Prepared sprite disagrees with all corners" );
#endif
	if ( spriteResult[index] == SPRITE_READY ) RB_EmitSprite( spr, spritePoints[index] );
	return 1;
}
#endif

void RB_DrawSprite( refSprite_t *spr ) {
	model_t		*model;
	float		org_x, org_y;
	float		scale;
	float		roll, sr, cr;
	vec3_t		norm, right, up;
	vec3_t		points[4];
	int			i;

	if ( !spr->hModel ) {
		ri.Printf( PRINT_WARNING, "No model found for Sprite\n" );
		return;
	}

	model = R_GetModelByHandle( spr->hModel );
	org_x = model->sprite->origin_x;
	org_y = model->sprite->origin_y;
	scale = model->sprite->scale * spr->scale;

	if ( model->sprite->shader->sprite.type == SPRITE_PARALLEL ) {
		VectorCopy( backEnd.viewParms.or.axis[2], up );
		if ( backEnd.viewParms.isMirror ) {
			VectorCopy( backEnd.viewParms.or.axis[1], right );
		} else {
			VectorScale( backEnd.viewParms.or.axis[1], -1, right );
		}
	} else if ( model->sprite->shader->sprite.type == SPRITE_ORIENTED ) {
		VectorCopy( spr->axis[1], right );
		VectorCopy( spr->axis[2], up );
	} else if ( model->sprite->shader->sprite.type == SPRITE_PARALLEL_UPRIGHT ) {
		VectorCopy( backEnd.viewParms.or.axis[0], norm );
		VectorCopy( backEnd.viewParms.or.axis[1], right );
		if ( norm[2] > 0.999848 || norm[2] < -0.999848 ) {
			return;
		}
		up[0] = 0;
		up[1] = 0;
		up[2] = 1;
		right[0] = norm[1];
		right[1] = -norm[0];
		right[2] = 0;
		VectorNormalize( right );
	} else if ( model->sprite->shader->sprite.type == SPRITE_PARALLEL_ORIENTED ) {
#ifdef ALICE_VITA
		roll = spr->axis[1][2] == 0.0f && spr->axis[1][1] > 0.0f ?
		       spr->axis[1][2] : (float)atan2( spr->axis[1][2], spr->axis[1][1] );
		VitaAnglePair( roll, &sr, &cr );
#else
		roll = atan2( spr->axis[1][2], spr->axis[1][1] );
		sr = sin( roll );
		cr = cos( roll );
#endif
		for ( i = 0 ; i < 3 ; i++ ) {
			right[i] = cr * backEnd.viewParms.or.axis[1][i] + sr * backEnd.viewParms.or.axis[2][i];
			up[i] = cr * backEnd.viewParms.or.axis[2][i] - sr * backEnd.viewParms.or.axis[1][i];
		}
	} else {
		// An unknown orientation leaves both basis vectors undefined.
		return;
	}

	R_SpritePoints( spr, org_x, org_y, scale, right, up, points );

#ifdef ALICE_VITA
	int outside = R_SpriteOutside( points, &backEnd.viewParms );
#ifdef ALICE_VITA_VERIFY_MARKS
	if ( outside != (CullSprite( points ) == CULL_OUT) )
		ri.Error( ERR_FATAL, "Sprite cull disagrees with all corners" );
#endif
	if ( outside ) {
#else
	if ( CullSprite( points ) == CULL_OUT ) {
#endif
		return;
	}

	RB_EmitSprite( spr, points );
}

sprite_t *SPR_RegisterSprite( const char *name ) {
	char		shadername[ MAX_OSPATH ];
	shader_t	*shader;
	sprite_t	*spr;
	image_t		*image = NULL;

	COM_StripExtension( name, shadername );
	shader = R_FindShader( shadername, LIGHTMAP_NONE, qfalse, qfalse, qfalse );
	if ( !shader ) {
		return NULL;
	}

	spr = ri.Hunk_Alloc( sizeof( sprite_t ) );
	if ( !spr ) {
		ri.Error( ERR_DROP, "Could not allocate memory for sprite %s\n", name );
	}

	spr->shader = shader;

	if ( spr->shader->stages[0] && spr->shader->stages[0]->bundle[0].image[0] ) {
		image = spr->shader->stages[0]->bundle[0].image[0];
	} else if ( spr->shader->fogStages[0] && spr->shader->fogStages[0]->bundle[0].image[0] ) {
		image = spr->shader->fogStages[0]->bundle[0].image[0];
	}

	if ( !image ) {
		ri.Error( ERR_DROP, "Could not find image for sprite in shader %s\n", name );
	}

	spr->width = image->width;
	spr->height = image->height;
	spr->origin_x = spr->width * 0.5;
	spr->origin_y = spr->height * 0.5;
	spr->scale = spr->shader->sprite.scale;

	return spr;
}
