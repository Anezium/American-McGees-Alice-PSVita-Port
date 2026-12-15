// tr_mesh.c: triangle model functions

#include "tr_local.h"

static float ProjectRadius( float r, vec3_t location ) {
	float  pr;
	float  dist;
	float  c;
	vec3_t p;
	float  projected[4];

	c = DotProduct( tr.viewParms.or.axis[0], tr.viewParms.or.origin );
	dist = DotProduct( tr.viewParms.or.axis[0], location ) - c;

	if ( dist <= 0 )
		return 0;

	p[0] = 0;
	p[1] = fabs( r );
	p[2] = -dist;

	projected[0] = p[0] * tr.viewParms.projectionMatrix[0] +
		p[1] * tr.viewParms.projectionMatrix[4] +
		p[2] * tr.viewParms.projectionMatrix[8] +
		tr.viewParms.projectionMatrix[12];

	projected[1] = p[0] * tr.viewParms.projectionMatrix[1] +
		p[1] * tr.viewParms.projectionMatrix[5] +
		p[2] * tr.viewParms.projectionMatrix[9] +
		tr.viewParms.projectionMatrix[13];

	projected[2] = p[0] * tr.viewParms.projectionMatrix[2] +
		p[1] * tr.viewParms.projectionMatrix[6] +
		p[2] * tr.viewParms.projectionMatrix[10] +
		tr.viewParms.projectionMatrix[14];

	projected[3] = p[0] * tr.viewParms.projectionMatrix[3] +
		p[1] * tr.viewParms.projectionMatrix[7] +
		p[2] * tr.viewParms.projectionMatrix[11] +
		tr.viewParms.projectionMatrix[15];


	pr = projected[1] / projected[3];

	if ( pr > 1.0f )
		pr = 1.0f;

	return pr;
}

/*
=============
R_CullModel
=============
*/
static int R_CullModel( md3Header_t *header, trRefEntity_t *ent ) {
	vec3_t      bounds[2];
	md3Frame_t *oldFrame, *newFrame;
	int         i;

	// compute frame pointers
	newFrame = (md3Frame_t *)( (byte *)header + header->ofsFrames ) + ent->e.frame;
	oldFrame = (md3Frame_t *)( (byte *)header + header->ofsFrames ) + ent->e.oldframe;

	// cull bounding sphere ONLY if this is not an upscaled entity
	if ( !ent->e.nonNormalizedAxes ) {
		if ( ent->e.frame == ent->e.oldframe ) {
			switch ( R_CullLocalPointAndRadius( newFrame->localOrigin, newFrame->radius ) ) {
			case CULL_OUT:
				tr.pc.c_sphere_cull_md3_out++;
				return CULL_OUT;

			case CULL_IN:
				tr.pc.c_sphere_cull_md3_in++;
				return CULL_IN;

			case CULL_CLIP:
				tr.pc.c_sphere_cull_md3_clip++;
				break;
			}
		} else {
			int sphereCull, sphereCullB;

			sphereCull = R_CullLocalPointAndRadius( newFrame->localOrigin, newFrame->radius );
			if ( newFrame == oldFrame ) {
				sphereCullB = sphereCull;
			} else {
				sphereCullB = R_CullLocalPointAndRadius( oldFrame->localOrigin, oldFrame->radius );
			}

			if ( sphereCull == sphereCullB ) {
				if ( sphereCull == CULL_OUT ) {
					tr.pc.c_sphere_cull_md3_out++;
					return CULL_OUT;
				} else if ( sphereCull == CULL_IN ) {
					tr.pc.c_sphere_cull_md3_in++;
					return CULL_IN;
				} else {
					tr.pc.c_sphere_cull_md3_clip++;
				}
			}
		}
	}

	// calculate a bounding box in the current coordinate system
	for ( i = 0; i < 3; i++ ) {
		bounds[0][i] = oldFrame->bounds[0][i] < newFrame->bounds[0][i] ? oldFrame->bounds[0][i] : newFrame->bounds[0][i];
		bounds[1][i] = oldFrame->bounds[1][i] > newFrame->bounds[1][i] ? oldFrame->bounds[1][i] : newFrame->bounds[1][i];
	}

	switch ( R_CullLocalBox( bounds ) ) {
	case CULL_IN:
		tr.pc.c_box_cull_md3_in++;
		return CULL_IN;
	case CULL_CLIP:
		tr.pc.c_box_cull_md3_clip++;
		return CULL_CLIP;
	case CULL_OUT:
	default:
		tr.pc.c_box_cull_md3_out++;
		return CULL_OUT;
	}
}


/*
=================
R_ComputeLOD

=================
*/
int R_ComputeLOD( trRefEntity_t *ent ) {
	float       radius;
	float       flod, lodScale;
	float       projectedRadius;
	md3Frame_t *frame;
	int         lod;

	if ( tr.currentModel->numLods < 2 ) {
		// model has only 1 LOD level, skip computations and bias
		lod = 0;
	} else {
		// multiple LODs exist, so compute projected bounding sphere
		// and use that as a criteria for selecting LOD

		frame = (md3Frame_t *)( ( (unsigned char *)tr.currentModel->md3[0] ) + tr.currentModel->md3[0]->ofsFrames );

		frame += ent->e.frame;

		radius = RadiusFromBounds( frame->bounds[0], frame->bounds[1] );

		if ( ( projectedRadius = ProjectRadius( radius, ent->e.origin ) ) != 0 ) {
			lodScale = r_lodscale->value;
			if ( lodScale > 20 ) lodScale = 20;
			flod = 1.0f - projectedRadius * lodScale;
		} else {
			// object intersects near view plane, e.g. view weapon
			flod = 0;
		}

		flod *= tr.currentModel->numLods;
		lod = myftol( flod );

		if ( lod < 0 ) {
			lod = 0;
		} else if ( lod >= tr.currentModel->numLods ) {
			lod = tr.currentModel->numLods - 1;
		}
	}

	lod += r_lodbias->integer;

	if ( lod >= tr.currentModel->numLods )
		lod = tr.currentModel->numLods - 1;
	if ( lod < 0 )
		lod = 0;

	return lod;
}

/*
=================
R_ComputeFogNum

=================
*/
int R_ComputeFogNum( md3Header_t *header, trRefEntity_t *ent ) {
	int         i, j;
	fog_t      *fog;
	md3Frame_t *md3Frame;
	vec3_t      localOrigin;

	if ( tr.refdef.rdflags & RDF_NOWORLDMODEL ) {
		return 0;
	}

	if ( tr.skyRendering ) {
		return 0;
	}

	// FIXME: non-normalized axis issues
	md3Frame = (md3Frame_t *)( (byte *)header + header->ofsFrames ) + ent->e.frame;
	VectorAdd( ent->e.origin, md3Frame->localOrigin, localOrigin );
	for ( i = 1; i < tr.world->numfogs; i++ ) {
		fog = &tr.world->fogs[i];
		for ( j = 0; j < 3; j++ ) {
			if ( localOrigin[j] - md3Frame->radius >= fog->bounds[1][j] ) {
				break;
			}
			if ( localOrigin[j] + md3Frame->radius <= fog->bounds[0][j] ) {
				break;
			}
		}
		if ( j == 3 ) {
			return i;
		}
	}

	return 0;
}

/*
=================
R_AddMD3Surfaces

=================
*/
void R_AddMD3Surfaces( trRefEntity_t *ent ) {
	int           i;
	md3Header_t  *header = 0;
	md3Surface_t *surface = 0;
	md3Shader_t  *md3Shader = 0;
	shader_t     *shader = 0;
	int           cull;
	int           lod;
	int           fogNum;
	qboolean      personalModel;
	vec3_t        lightOrigin;

	// don't add third_person objects if not in a portal
	personalModel = ( ent->e.renderfx & RF_THIRD_PERSON ) && !tr.viewParms.isPortal;

	if ( ent->e.renderfx & RF_WRAP_FRAMES ) {
		ent->e.frame %= tr.currentModel->md3[0]->numFrames;
		ent->e.oldframe %= tr.currentModel->md3[0]->numFrames;
	}

	//
	// Validate the frames so there is no chance of a crash.
	// This will write directly into the entity structure, so
	// when the surfaces are rendered, they don't need to be
	// range checked again.
	//
	if ( ( ent->e.frame >= tr.currentModel->md3[0]->numFrames ) || ( ent->e.oldframe >= tr.currentModel->md3[0]->numFrames ) ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddMD3Surfaces: no such frame %d to %d for '%s'\n",
			ent->e.oldframe, ent->e.frame,
			tr.currentModel->name );
		ent->e.frame = 0;
		ent->e.oldframe = 0;
	}

	//
	// compute LOD
	//
	lod = R_ComputeLOD( ent );

	header = tr.currentModel->md3[lod];

	//
	// cull the entire model if merged bounding box of both frames
	// is outside the view frustum.
	//
	cull = R_CullModel( header, ent );
	if ( cull == CULL_OUT ) {
		return;
	}

	//
	// set up lighting now that we know we aren't culled
	//
	if ( r_shadows->integer > 1 ) {
		if ( ent->e.renderfx & RF_LIGHTING_ORIGIN ) {
			VectorCopy( ent->e.lightingOrigin, lightOrigin );
		} else {
			VectorCopy( ent->e.origin, lightOrigin );
		}
		R_SetupEntityLighting( &tr.refdef, ent, lightOrigin );
	}

	//
	// see if we are in a fog volume
	//
	fogNum = R_ComputeFogNum( header, ent );

	//
	// draw all surfaces
	//
	surface = (md3Surface_t *)( (byte *)header + header->ofsSurfaces );
	for ( i = 0; i < header->numSurfaces; i++ ) {
		if ( ent->e.customShader ) {
			shader = R_GetShaderByHandle( ent->e.customShader );
		} else if ( ent->e.customSkin > 0 && ent->e.customSkin < tr.numSkins ) {
			skin_t *skin;
			int     j;

			skin = R_GetSkinByHandle( ent->e.customSkin );

			// match the surface name to something in the skin file
			shader = tr.defaultShader;
			for ( j = 0; j < skin->numSurfaces; j++ ) {
				// the names have both been lowercased
				if ( !strcmp( skin->surfaces[j]->name, surface->name ) ) {
					shader = skin->surfaces[j]->shader;
					break;
				}
			}
		} else if ( surface->numShaders <= 0 ) {
			shader = tr.defaultShader;
		} else {
			md3Shader = (md3Shader_t *)( (byte *)surface + surface->ofsShaders );
			md3Shader += ent->e.skinNum % surface->numShaders;
			shader = tr.shaders[md3Shader->shaderIndex];
		}


		// we will add shadows even if the main object isn't visible in the view

		// stencil shadows can't do personal models unless I polyhedron clip
		if ( !personalModel && r_shadows->integer == 2 && fogNum == 0 && !( ent->e.renderfx & RF_DEPTHHACK ) && ( ent->e.renderfx & RF_SHADOW ) && ( ent->e.renderfx & RF_SHADOW_PRECISE ) && shader->sort == SS_OPAQUE ) {
			R_AddDrawSurf( (void *)surface, tr.shadowShader, 0, qfalse );
		}

		// projection shadows work fine with personal models
		if ( r_shadows->integer == 3 && fogNum == 0 && ( ent->e.renderfx & RF_SHADOW_PLANE ) && ( ent->e.renderfx & RF_SHADOW_PRECISE ) && shader->sort == SS_OPAQUE ) {
			R_AddDrawSurf( (void *)surface, tr.projectionShadowShader, 0, qfalse );
		}

		// don't add third_person objects if not viewing through a portal
		if ( !personalModel ) {
			R_AddDrawSurf( (void *)surface, shader, fogNum, qfalse );
		}

		surface = (md3Surface_t *)( (byte *)surface + surface->ofsEnd );
	}
}

static tikiFrame_t     *newFrame;
static tikiFrame_t     *oldFrame;
static float            tiki_scale;
static vec3_t           tiki_localorigin;
static tiki_tess_data_t tess_surfaces[2048];
static int              tess_surface_index;

static int R_CullTikiModel( dtiki_t *tiki, refEntity_t *e ) {
	vec3_t bounds[2];
	vec3_t delta;
	float  newb, oldb;
	int    i;

	// cull bounding sphere ONLY if this is not an upscaled entity
	if ( !e->nonNormalizedAxes ) {
		if ( oldFrame == newFrame ) {
			switch ( R_CullLocalPointAndRadius( tiki_localorigin, newFrame->radius * tiki_scale ) ) {
			case CULL_OUT:
				tr.pc.c_sphere_cull_md3_out++;
				return CULL_OUT;

			case CULL_IN:
				tr.pc.c_sphere_cull_md3_in++;
				return CULL_IN;

			case CULL_CLIP:
				tr.pc.c_sphere_cull_md3_clip++;
				break;
			}
		} else {
			int sphereCull, sphereCullB;

			sphereCull = R_CullLocalPointAndRadius( tiki_localorigin, newFrame->radius * tiki_scale );
			sphereCullB = R_CullLocalPointAndRadius( tiki_localorigin, oldFrame->radius * tiki_scale );

			if ( sphereCull == sphereCullB ) {
				if ( sphereCull == CULL_OUT ) {
					tr.pc.c_sphere_cull_md3_out++;
					return CULL_OUT;
				} else if ( sphereCull == CULL_IN ) {
					tr.pc.c_sphere_cull_md3_in++;
					return CULL_IN;
				} else {
					tr.pc.c_sphere_cull_md3_clip++;
				}
			}
		}
	}

	if ( !( tr.currentEntity->e.renderfx & RF_FRAMELERP ) ) {
		VectorClear( delta );
	} else {
		VectorSubtract( e->origin, e->oldorigin, delta );
	}

	// calculate a bounding box in the current coordinate system
	for ( i = 0; i < 3; i++ ) {
		if ( oldFrame == newFrame ) {
			bounds[0][i] = newFrame->bounds[0][i] * tiki_scale + tiki_localorigin[i];
			bounds[1][i] = newFrame->bounds[1][i] * tiki_scale + tiki_localorigin[i];
		} else {
			oldb = oldFrame->bounds[0][i] * tiki_scale + tiki_localorigin[i];
			newb = newFrame->bounds[0][i] * tiki_scale + tiki_localorigin[i];
			bounds[0][i] = oldb < newb ? oldb : newb;
			oldb = oldFrame->bounds[1][i] * tiki_scale + tiki_localorigin[i];
			newb = newFrame->bounds[1][i] * tiki_scale + tiki_localorigin[i];
			bounds[1][i] = oldb > newb ? oldb : newb;
		}
		if ( delta[i] > 0 ) {
			bounds[1][i] += delta[i];
		} else {
			bounds[0][i] += delta[i];
		}
	}

	switch ( R_CullLocalBox( bounds ) ) {
	case CULL_IN:
		tr.pc.c_box_cull_md3_in++;
		return CULL_IN;
	case CULL_CLIP:
		tr.pc.c_box_cull_md3_clip++;
		return CULL_CLIP;
	case CULL_OUT:
	default:
		tr.pc.c_box_cull_md3_out++;
		return CULL_OUT;
	}
}

static int R_CullSkelModel( dtiki_t *tiki, refEntity_t *e, skelFrame_t *newFrame, skelFrame_t *oldFrame ) {
	vec3_t bounds[2];
	vec3_t delta;
	float  newb, oldb;
	float  scale;
	int    i;

	scale = tiki_scale;
	if ( e->useAngles ) {
		for ( i = 0; i < NUM_BONE_CONTROLLERS; i++ ) {
			if ( e->bonemod[i].tag >= 0 && e->bonemod[i].scale > 1.0f ) {
				scale *= e->bonemod[i].scale;
			}
		}
	}

	// cull bounding sphere ONLY if this is not an upscaled entity
	if ( !e->nonNormalizedAxes ) {
		if ( oldFrame == newFrame ) {
			switch ( R_CullLocalPointAndRadius( tiki_localorigin, newFrame->radius * scale ) ) {
			case CULL_OUT:
				tr.pc.c_sphere_cull_md3_out++;
				return CULL_OUT;

			case CULL_IN:
				tr.pc.c_sphere_cull_md3_in++;
				return CULL_IN;

			case CULL_CLIP:
				tr.pc.c_sphere_cull_md3_clip++;
				break;
			}
		} else {
			int sphereCull, sphereCullB;

			sphereCull = R_CullLocalPointAndRadius( tiki_localorigin, newFrame->radius * scale );
			sphereCullB = R_CullLocalPointAndRadius( tiki_localorigin, oldFrame->radius * scale );

			if ( sphereCull == sphereCullB ) {
				if ( sphereCull == CULL_OUT ) {
					tr.pc.c_sphere_cull_md3_out++;
					return CULL_OUT;
				} else if ( sphereCull == CULL_IN ) {
					tr.pc.c_sphere_cull_md3_in++;
					return CULL_IN;
				} else {
					tr.pc.c_sphere_cull_md3_clip++;
				}
			}
		}
	}

	if ( !( tr.currentEntity->e.renderfx & RF_FRAMELERP ) ) {
		VectorClear( delta );
	} else {
		VectorSubtract( e->origin, e->oldorigin, delta );
	}

	// calculate a bounding box in the current coordinate system
	for ( i = 0; i < 3; i++ ) {
		if ( oldFrame == newFrame ) {
			bounds[0][i] = newFrame->bounds[0][i] * scale + tiki_localorigin[i];
			bounds[1][i] = newFrame->bounds[1][i] * scale + tiki_localorigin[i];
		} else {
			oldb = oldFrame->bounds[0][i] * scale + tiki_localorigin[i];
			newb = newFrame->bounds[0][i] * scale + tiki_localorigin[i];
			bounds[0][i] = oldb < newb ? oldb : newb;
			oldb = oldFrame->bounds[1][i] * scale + tiki_localorigin[i];
			newb = newFrame->bounds[1][i] * scale + tiki_localorigin[i];
			bounds[1][i] = oldb > newb ? oldb : newb;
		}
		if ( delta[i] > 0 ) {
			bounds[1][i] += delta[i];
		} else {
			bounds[0][i] += delta[i];
		}
	}

	switch ( R_CullLocalBox( bounds ) ) {
	case CULL_IN:
		tr.pc.c_box_cull_md3_in++;
		return CULL_IN;
	case CULL_CLIP:
		tr.pc.c_box_cull_md3_clip++;
		return CULL_CLIP;
	case CULL_OUT:
	default:
		tr.pc.c_box_cull_md3_out++;
		return CULL_OUT;
	}
}

float R_CalcLod( vec3_t origin, float radius, float lod_scale, float lod_bias ) {
	float projectedRadius;
	float lodScale;
	float flod;

	if ( ( projectedRadius = ProjectRadius( radius, origin ) ) != 0 ) {
		lodScale = r_lodscale->value;
		if ( lodScale > 20 ) lodScale = 20;
		flod = projectedRadius * lodScale * lod_scale;
	} else {
		flod = 1.0f;
	}

	flod -= ( r_lodbias->value + lod_bias );

	if ( flod < 0 ) {
		flod = 0;
	} else if ( flod > 1 ) {
		flod = 1;
	}

	return flod;
}

float R_TikiCalcLod( vec3_t origin, dtiki_t *tiki, float radius ) {
	float projectedRadius;
	float lodScale;
	float flod;

	if ( ( projectedRadius = ProjectRadius( radius, origin ) ) != 0 ) {
		lodScale = r_lodscale->value;
		if ( lodScale > 20 ) lodScale = 20;
		flod = projectedRadius * lodScale * tiki->lod_scale;
	} else {
		flod = 1.0f;
	}

	flod -= ( r_lodbias->value + tiki->lod_bias );

	if ( flod < 0 ) {
		flod = 0;
	} else if ( flod > 1 ) {
		flod = 1;
	}

	return flod;
}

int R_CalcFogNum( vec3_t origin, float radius ) {
	int    i, j;
	int    fognum;
	fog_t *fog;
	vec3_t org;

	if ( tr.refdef.rdflags & RDF_NOWORLDMODEL ) {
		return 0;
	}

	if ( tr.world->numfogs <= 1 ) {
		return 0;
	}

	if ( tr.skyRendering ) {
		return 0;
	}

	fognum = 0;
	org[0] = origin[0];
	org[1] = origin[1];
	radius *= 0.5;
	org[2] = origin[2] + radius;

	for ( i = 1; i < tr.world->numfogs; i++ ) {
		fog = &tr.world->fogs[i];
		for ( j = 0; j < 3; j++ ) {
			if ( org[j] - radius >= fog->bounds[1][j] ) {
				break;
			}
			if ( org[j] + radius <= fog->bounds[0][j] ) {
				break;
			}
		}
		if ( j == 3 ) {
			fognum = i;
			break;
		}
	}

	return fognum;
}

skelFrame_t *R_ValidateSkelFrame( model_t *model, dtiki_t *tiki, int *anim, short *frame ) {
	dtikianimdef_t   *animdef;
	skelAnimHeader_t *animData;

	if ( *anim >= tiki->num_anims || *anim < 0 ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddSkelSurfaces: no such anim %d for '%s'\n", *anim, model->name );
		*anim = 0;
		*frame = 0;
	}

	animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[*anim] );
	animData = TIKI_GetAnim( animdef->handle );
	if ( !animData ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddSkelSurfaces: couldn't get anim %d in '%s'\n", *anim, model->name );
		return NULL;
	}

	if ( *frame >= animData->numFrames || *frame < 0 ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddSkelSurfaces: no such frame %d in anim %d for '%s'\n", *frame, *anim, model->name );
		*frame = 0;
	}

	return (skelFrame_t *)( (byte *)animData + animData->ofsFrames + *frame * ( sizeof( skelFrame_t ) - sizeof( skelBone_t ) + animData->numbones * sizeof( skelBone_t ) ) );
}

void QuatMult( const float *q1, const float *q2, float *out ) {
	out[0] = q1[0] * q2[3] + q2[0] * q1[3] + q1[1] * q2[2] - q1[2] * q2[1];
	out[1] = q2[1] * q1[3] + q1[1] * q2[3] + q1[2] * q2[0] - q1[0] * q2[2];
	out[2] = q1[2] * q2[3] + q2[2] * q1[3] + q2[1] * q1[0] - q1[1] * q2[0];
	out[3] = q1[3] * q2[3] - q1[0] * q2[0] - q2[1] * q1[1] - q1[2] * q2[2];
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

skelFrame_v2_t *R_ValidateSkelFrame_V2( model_t *model, dtiki_t *tiki, int *anim, short *frame ) {
	dtikianimdef_t      *animdef;
	skelAnimHeader_v2_t *animData;

	if ( *anim >= tiki->num_anims || *anim < 0 ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddSkelSurfaces: no such anim %d for '%s'\n", *anim, model->name );
		*anim = 0;
		*frame = 0;
	}

	animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[*anim] );
	animData = TIKI_GetAnim( animdef->handle );
	if ( !animData ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddSkelSurfaces: couldn't get anim %d in '%s'\n", *anim, model->name );
		return NULL;
	}

	if ( *frame >= animData->numFrames || *frame < 0 ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddSkelSurfaces: no such frame %d in anim %d for '%s'\n", *frame, *anim, model->name );
		*frame = 0;
	}

	return (skelFrame_v2_t *)( (byte *)animData + animData->ofsFrames + *frame * ( sizeof( skelFrame_v2_t ) - sizeof( skelBone_v2_t ) + animData->numbones * sizeof( skelBone_v2_t ) ) );
}

int R_CullSkelModel_V2( dtiki_t *tiki, refEntity_t *e, skelFrame_v2_t *newFrame, skelFrame_v2_t *oldFrame ) {
	vec3_t bounds[2];
	vec3_t delta;
	float  newb, oldb;
	float  scale;
	int    i;

	scale = tiki_scale;
	if ( e->useAngles ) {
		for ( i = 0; i < NUM_BONE_CONTROLLERS; i++ ) {
			if ( e->bonemod[i].tag >= 0 && e->bonemod[i].scale > 1.0f ) {
				scale *= e->bonemod[i].scale;
			}
		}
	}

	// cull bounding sphere ONLY if this is not an upscaled entity
	if ( !e->nonNormalizedAxes ) {
		if ( oldFrame == newFrame ) {
			switch ( R_CullLocalPointAndRadius( tiki_localorigin, newFrame->radius * scale ) ) {
			case CULL_OUT:
				tr.pc.c_sphere_cull_md3_out++;
				return CULL_OUT;

			case CULL_IN:
				tr.pc.c_sphere_cull_md3_in++;
				return CULL_IN;

			case CULL_CLIP:
				tr.pc.c_sphere_cull_md3_clip++;
				break;
			}
		} else {
			int sphereCull, sphereCullB;

			sphereCull = R_CullLocalPointAndRadius( tiki_localorigin, newFrame->radius * scale );
			sphereCullB = R_CullLocalPointAndRadius( tiki_localorigin, oldFrame->radius * scale );

			if ( sphereCull == sphereCullB ) {
				if ( sphereCull == CULL_OUT ) {
					tr.pc.c_sphere_cull_md3_out++;
					return CULL_OUT;
				} else if ( sphereCull == CULL_IN ) {
					tr.pc.c_sphere_cull_md3_in++;
					return CULL_IN;
				} else {
					tr.pc.c_sphere_cull_md3_clip++;
				}
			}
		}
	}

	if ( !( tr.currentEntity->e.renderfx & RF_FRAMELERP ) ) {
		VectorClear( delta );
	} else {
		VectorSubtract( e->origin, e->oldorigin, delta );
	}

	// calculate a bounding box in the current coordinate system
	for ( i = 0; i < 3; i++ ) {
		if ( oldFrame == newFrame ) {
			bounds[0][i] = newFrame->bounds[0][i] * scale + tiki_localorigin[i];
			bounds[1][i] = newFrame->bounds[1][i] * scale + tiki_localorigin[i];
		} else {
			oldb = oldFrame->bounds[0][i] * scale + tiki_localorigin[i];
			newb = newFrame->bounds[0][i] * scale + tiki_localorigin[i];
			bounds[0][i] = oldb < newb ? oldb : newb;
			oldb = oldFrame->bounds[1][i] * scale + tiki_localorigin[i];
			newb = newFrame->bounds[1][i] * scale + tiki_localorigin[i];
			bounds[1][i] = oldb > newb ? oldb : newb;
		}
		if ( delta[i] > 0 ) {
			bounds[1][i] += delta[i];
		} else {
			bounds[0][i] += delta[i];
		}
	}

	switch ( R_CullLocalBox( bounds ) ) {
	case CULL_IN:
		tr.pc.c_box_cull_md3_in++;
		return CULL_IN;
	case CULL_CLIP:
		tr.pc.c_box_cull_md3_clip++;
		return CULL_CLIP;
	case CULL_OUT:
	default:
		tr.pc.c_box_cull_md3_out++;
		return CULL_OUT;
	}
}

void R_CountTikiLodTris( refEntity_t *e, float lodpercentage, int *render_tris, int *total_tris, qboolean skeleton ) {
	dtiki_t *tiki;
	int      numtris;
	int      totaltris;
	int      collapse[4800];
	int      indexes;
	int      i, j;
	int      render;
	int     *triangles;
	int     *collapseMap;

	*render_tris = 0;
	*total_tris = 0;

	tiki = tr.currentEntity->e.tiki;
	tiki_scale = tr.currentEntity->e.scale * tiki->load_scale;
	VectorScale( tiki->load_origin, tiki_scale, tiki_localorigin );

	numtris = 0;
	totaltris = 0;

	if ( skeleton ) {
		skelHeader_t  *skel;
		skelSurface_t *surface;

		skel = TIKI_GetSkel( tiki->skelIndex );
		surface = (skelSurface_t *)( (byte *)skel + skel->ofsSurfaces );
		for ( i = 0; i < tiki->num_surfaces; i++ ) {
			render = surface->numVerts * lodpercentage;
			if ( render < surface->minLod ) {
				render = surface->minLod;
				if ( render <= 0 ) {
					render = 0;
				}
			}
			if ( render > surface->numVerts ) {
				render = surface->numVerts;
			}

			triangles = (int *)( (byte *)surface + surface->ofsTriangles );
			collapseMap = (int *)( (byte *)surface + surface->ofsCollapse );
			indexes = surface->numTriangles * 3;
			totaltris += surface->numTriangles;
			for ( j = 0; j < render; j++ ) {
				collapse[j] = j;
			}

			for ( j = render; j < surface->numVerts; j++ ) {
				collapse[j] = collapse[collapseMap[j]];
			}

			for ( j = 0; j < indexes; j += 3 ) {
				int a, b, c;

				a = collapse[triangles[j + 0]];
				b = collapse[triangles[j + 1]];
				c = collapse[triangles[j + 2]];
				if ( ( a != b ) && ( b != c ) && ( c != a ) ) {
					numtris++;
				}
			}

			surface = (skelSurface_t *)( (byte *)surface + surface->ofsEnd );
		}
	} else {
		tikiHeader_t   *header;
		dtikianimdef_t *animdef;
		tikiSurface_t  *surface;

		animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[e->anim] );
		header = TIKI_GetAnim( animdef->handle );
		surface = (tikiSurface_t *)( (byte *)header + header->ofsSurfaces );
		for ( i = 0; i < tiki->num_surfaces; i++ ) {
			render = surface->numVerts * lodpercentage;
			if ( render < surface->minLod ) {
				render = surface->minLod;
				if ( render <= 0 ) {
					render = 0;
				}
			}
			if ( render > surface->numVerts ) {
				render = surface->numVerts;
			}

			triangles = (int *)( (byte *)surface + surface->ofsTriangles );
			collapseMap = (int *)( (byte *)surface + surface->ofsCollapseMap );
			indexes = surface->numTriangles * 3;
			totaltris += surface->numTriangles;
			for ( j = 0; j < render; j++ ) {
				collapse[j] = j;
			}

			for ( j = render; j < surface->numVerts; j++ ) {
				collapse[j] = collapse[collapseMap[j]];
			}

			for ( j = 0; j < indexes; j += 3 ) {
				int a, b, c;

				a = collapse[triangles[j + 0]];
				b = collapse[triangles[j + 1]];
				c = collapse[triangles[j + 2]];
				if ( ( a != b ) && ( b != c ) && ( c != a ) ) {
					numtris++;
				}
			}

			surface = (tikiSurface_t *)( (byte *)surface + surface->ofsEnd );
		}
	}

	*render_tris = numtris;
	*total_tris = totaltris;
}

void R_AddSkelSurfaces_V2( trRefEntity_t *ent, model_t *model, dtiki_t *tiki, qboolean personalModel ) {
	static int       modifier[TIKI_SKEL_MAXBONES];
	skelHeader_t    *skelmodel;
	skelBoneName_t  *bp;
	skelBoneCache_t *outbones;
	skelFrame_v2_t  *newFrame = NULL, *oldFrame = NULL, *crossblend_frame;
	skelFrame_v2_t  *torso_newFrame = NULL, *torso_oldFrame = NULL, *torso_crossblend_frame = NULL;
	skelBone_v2_t   *newbone, *oldbone, *crossblend_bone;
	skelBoneCache_t *outbone;
	skelSurface_t   *surface;
	dtikisurface_t  *dsurf;
	shader_t        *shader;
	float            backlerp, frontlerp, blerp, flerp;
	float            radius;
	float            torso_backlerp, torso_frontlerp, torso_blerp, torso_flerp;
	int              fogNum;
	vec3_t           localOrigin;
	float            bonescale[TIKI_SKEL_MAXBONES];
	float            quat[4];
	vec3_t           offset;
	int              skinNum;
	int              numblends;
	int              i, j;

	if ( !ent->e.uselegs && !ent->e.usetorso ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddSkelSurfaces: model '%s' with no torso or leg anim set\n", model->name );
		return;
	}

	skelmodel = TIKI_GetSkel( tiki->skelIndex );
	if ( !skelmodel ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddSkelSurfaces: couldn't get skel model in '%s'\n", model->name );
		return;
	}

#ifdef ALICE_VITA
	if ( TIKI_Skel_boneindex[tr.smpFrame] + skelmodel->numbones > TIKI_BONE_CACHE ) {
#else
	if ( TIKI_Skel_boneindex + skelmodel->numbones > TIKI_BONE_CACHE ) {
#endif
		ri.Printf( PRINT_DEVELOPER, "R_AddSkelSurfaces: too many skeleton models visible on '%s'\n", model->name );
		return;
	}

	tiki_scale = tiki->load_scale * ent->e.scale;
	radius = 0;
	VectorScale( tiki->load_origin, tiki_scale, tiki_localorigin );

	if ( ent->e.uselegs ) {
		newFrame = R_ValidateSkelFrame_V2( model, tiki, &ent->e.anim, &ent->e.frame );
		if ( !newFrame ) {
			return;
		}
		oldFrame = R_ValidateSkelFrame_V2( model, tiki, &ent->e.oldanim, &ent->e.oldframe );
		if ( R_CullSkelModel_V2( tiki, &ent->e, newFrame, oldFrame ) == CULL_OUT ) {
			if ( ent->e.crossblend_lerp < 0.0f ) {
				return;
			}
			crossblend_frame = R_ValidateSkelFrame_V2( model, tiki, &ent->e.crossblend_anim, &ent->e.crossblend_frame );
			if ( !crossblend_frame || R_CullSkelModel_V2( tiki, &ent->e, newFrame, crossblend_frame ) == CULL_OUT ) {
				return;
			}
		}
		radius = newFrame->radius * tiki_scale;
		ent->e.of = (float *)oldFrame;
		ent->e.nf = (float *)newFrame;
	}

	if ( ent->e.usetorso ) {
		torso_newFrame = R_ValidateSkelFrame_V2( model, tiki, &ent->e.torso_anim, &ent->e.torso_frame );
		if ( !torso_newFrame ) {
			return;
		}
		torso_oldFrame = R_ValidateSkelFrame_V2( model, tiki, &ent->e.torso_oldanim, &ent->e.torso_oldframe );
		torso_crossblend_frame = R_ValidateSkelFrame_V2( model, tiki, &ent->e.torso_crossblend_anim, &ent->e.torso_crossblend_frame );
		if ( !ent->e.uselegs ) {
			if ( R_CullSkelModel_V2( tiki, &ent->e, torso_newFrame, torso_oldFrame ) == CULL_OUT ) {
				return;
			}
			radius = torso_newFrame->radius * tiki_scale;
			ent->e.of = (float *)torso_oldFrame;
			ent->e.nf = (float *)torso_newFrame;
		}
	}

	VectorAdd( ent->e.origin, tiki_localorigin, localOrigin );

	if ( tr.viewParms.isPortal ) {
		ent->portal_lodpercentage = R_TikiCalcLod( localOrigin, tiki, radius );
	} else {
		ent->lodpercentage = R_TikiCalcLod( localOrigin, tiki, radius );
	}
	fogNum = R_CalcFogNum( localOrigin, radius );

	if ( ent->e.useAngles ) {
		for ( i = 0; i < NUM_BONE_CONTROLLERS; i++ ) {
			if ( ent->e.bonemod[i].tag >= 0 ) {
				modifier[ent->e.bonemod[i].tag] = i + 1;
			}
		}
	}

#ifdef ALICE_VITA
	outbones = &TIKI_Skel_Bones[tr.smpFrame][TIKI_Skel_boneindex[tr.smpFrame]];
#else
	outbones = &TIKI_Skel_Bones[TIKI_Skel_boneindex];
#endif
	bp = (skelBoneName_t *)( (byte *)skelmodel + skelmodel->ofsBones );

	if ( ent->e.uselegs ) {
		if ( !r_lerpmodels->integer || oldFrame == newFrame || !oldFrame ) {
			backlerp = 0;
			frontlerp = 1;
		} else {
			backlerp = ent->e.backlerp;
			frontlerp = 1.0 - backlerp;
		}

		if ( ent->e.crossblend_lerp >= 0.0f ) {
			crossblend_frame = R_ValidateSkelFrame_V2( model, tiki, &ent->e.crossblend_anim, &ent->e.crossblend_frame );
			flerp = ent->e.crossblend_lerp;
			blerp = 1.0 - flerp;
			if ( backlerp != 0 ) {
				numblends = 3;
			} else {
				backlerp = blerp;
				frontlerp = flerp;
				numblends = 2;
				oldFrame = crossblend_frame;
			}
			if ( !crossblend_frame ) {
				numblends--;
			}
		} else {
			crossblend_frame = NULL;
			flerp = 0;
			blerp = 0;
			if ( backlerp != 0 ) {
				numblends = 2;
			} else {
				numblends = 1;
			}
		}

		newbone = newFrame->bones;
		crossblend_bone = crossblend_frame->bones;
		oldbone = oldFrame->bones;

		if ( ent->e.usetorso ) {
			if ( numblends == 3 ) {
				for ( i = 0; i < skelmodel->numbones; i++, newbone++, oldbone++, crossblend_bone++ ) {
					if ( bp[i].flags == TIKI_BONEFLAG_LEG ) {
						SlerpQuaternion( oldbone->quat, newbone->quat, frontlerp, quat );
						SlerpQuaternion( crossblend_bone->quat, quat, flerp, outbones[i].quat );
						outbones[i].offset[0] = ( ( ( backlerp * oldbone->offset[0] ) + ( frontlerp * newbone->offset[0] ) ) * flerp ) + ( blerp * crossblend_bone->offset[0] );
						outbones[i].offset[1] = ( ( ( backlerp * oldbone->offset[1] ) + ( frontlerp * newbone->offset[1] ) ) * flerp ) + ( blerp * crossblend_bone->offset[1] );
						outbones[i].offset[2] = ( ( ( backlerp * oldbone->offset[2] ) + ( frontlerp * newbone->offset[2] ) ) * flerp ) + ( blerp * crossblend_bone->offset[2] );
					}
				}
			} else if ( numblends == 2 ) {
				for ( i = 0; i < skelmodel->numbones; i++, newbone++, oldbone++ ) {
					if ( bp[i].flags == TIKI_BONEFLAG_LEG ) {
						SlerpQuaternion( oldbone->quat, newbone->quat, frontlerp, outbones[i].quat );
						outbones[i].offset[0] = backlerp * oldbone->offset[0] + frontlerp * newbone->offset[0];
						outbones[i].offset[1] = backlerp * oldbone->offset[1] + frontlerp * newbone->offset[1];
						outbones[i].offset[2] = backlerp * oldbone->offset[2] + frontlerp * newbone->offset[2];
					}
				}
			} else if ( numblends == 1 ) {
				for ( i = 0; i < skelmodel->numbones; i++, newbone++ ) {
					if ( bp[i].flags == TIKI_BONEFLAG_LEG ) {
						VectorCopy( newbone->offset, outbones[i].offset );
						Vector4Copy( newbone->quat, outbones[i].quat );
					}
				}
			}
		} else {
			if ( numblends == 3 ) {
				for ( i = 0; i < skelmodel->numbones; newbone++, oldbone++, i++, crossblend_bone++ ) {
					SlerpQuaternion( oldbone->quat, newbone->quat, frontlerp, quat );
					SlerpQuaternion( crossblend_bone->quat, quat, flerp, outbones[i].quat );
					outbones[i].offset[0] = ( ( backlerp * oldbone->offset[0] + frontlerp * newbone->offset[0] ) * flerp ) + blerp * crossblend_bone->offset[0];
					outbones[i].offset[1] = ( ( backlerp * oldbone->offset[1] + frontlerp * newbone->offset[1] ) * flerp ) + blerp * crossblend_bone->offset[1];
					outbones[i].offset[2] = ( ( backlerp * oldbone->offset[2] + frontlerp * newbone->offset[2] ) * flerp ) + blerp * crossblend_bone->offset[2];
				}
			} else if ( numblends == 2 ) {
				for ( i = 0; i < skelmodel->numbones; i++, newbone++, oldbone++ ) {
					SlerpQuaternion( oldbone->quat, newbone->quat, frontlerp, outbones[i].quat );
					outbones[i].offset[0] = backlerp * oldbone->offset[0] + frontlerp * newbone->offset[0];
					outbones[i].offset[1] = backlerp * oldbone->offset[1] + frontlerp * newbone->offset[1];
					outbones[i].offset[2] = backlerp * oldbone->offset[2] + frontlerp * newbone->offset[2];
				}
			} else if ( numblends == 1 ) {
				for ( i = 0; i < skelmodel->numbones; i++, newbone++ ) {
					VectorCopy( newbone->offset, outbones[i].offset );
					Vector4Copy( newbone->quat, outbones[i].quat );
				}
			}
		}
	}

	if ( ent->e.usetorso ) {
		if ( !r_lerpmodels->integer || torso_oldFrame == torso_newFrame || !torso_oldFrame ) {
			torso_backlerp = 0;
			torso_frontlerp = 1;
		} else {
			torso_backlerp = ent->e.torso_backlerp;
			torso_frontlerp = 1.0 - torso_backlerp;
		}

		if ( ent->e.torso_crossblend_lerp >= 0 ) {
			torso_flerp = ent->e.torso_crossblend_lerp;
			torso_blerp = 1.0 - torso_flerp;
			if ( torso_backlerp != 0 ) {
				numblends = 3;
			} else {
				torso_backlerp = torso_blerp;
				torso_frontlerp = torso_flerp;
				numblends = 2;
				torso_oldFrame = torso_crossblend_frame;
			}
			if ( !torso_crossblend_frame ) {
				numblends--;
			}
		} else {
			torso_crossblend_frame = NULL;
			torso_flerp = 0;
			torso_blerp = 0;
			if ( torso_backlerp != 0 ) {
				numblends = 2;
			} else {
				numblends = 1;
			}
		}

		newbone = torso_newFrame->bones;
		crossblend_bone = torso_crossblend_frame->bones;
		oldbone = torso_oldFrame->bones;

		if ( ent->e.uselegs ) {
			if ( numblends == 3 ) {
				for ( i = 0; i < skelmodel->numbones; i++, newbone++, oldbone++, crossblend_bone++ ) {
					if ( bp[i].flags != TIKI_BONEFLAG_LEG ) {
						SlerpQuaternion( oldbone->quat, newbone->quat, torso_frontlerp, quat );
						SlerpQuaternion( crossblend_bone->quat, quat, torso_flerp, outbones[i].quat );
						outbones[i].offset[0] = ( ( torso_backlerp * oldbone->offset[0] + torso_frontlerp * newbone->offset[0] ) * torso_flerp ) + torso_blerp * crossblend_bone->offset[0];
						outbones[i].offset[1] = ( ( torso_backlerp * oldbone->offset[1] + torso_frontlerp * newbone->offset[1] ) * torso_flerp ) + torso_blerp * crossblend_bone->offset[1];
						outbones[i].offset[2] = ( ( torso_backlerp * oldbone->offset[2] + torso_frontlerp * newbone->offset[2] ) * torso_flerp ) + torso_blerp * crossblend_bone->offset[2];
					}
				}
			} else if ( numblends == 2 ) {
				for ( i = 0; i < skelmodel->numbones; i++, newbone++, oldbone++ ) {
					if ( bp[i].flags != TIKI_BONEFLAG_LEG ) {
						SlerpQuaternion( oldbone->quat, newbone->quat, torso_frontlerp, outbones[i].quat );
						outbones[i].offset[0] = torso_backlerp * oldbone->offset[0] + torso_frontlerp * newbone->offset[0];
						outbones[i].offset[1] = torso_backlerp * oldbone->offset[1] + torso_frontlerp * newbone->offset[1];
						outbones[i].offset[2] = torso_backlerp * oldbone->offset[2] + torso_frontlerp * newbone->offset[2];
					}
				}
			} else if ( numblends == 1 ) {
				for ( i = 0; i < skelmodel->numbones; i++, newbone++ ) {
					if ( bp[i].flags != TIKI_BONEFLAG_LEG ) {
						VectorCopy( newbone->offset, outbones[i].offset );
						Vector4Copy( newbone->quat, outbones[i].quat );
					}
				}
			}
		} else {
			if ( numblends == 3 ) {
				for ( i = 0; i < skelmodel->numbones; i++, newbone++, oldbone++, crossblend_bone++ ) {
					SlerpQuaternion( oldbone->quat, newbone->quat, torso_frontlerp, quat );
					SlerpQuaternion( crossblend_bone->quat, quat, torso_flerp, outbones[i].quat );
					outbones[i].offset[0] = ( ( ( torso_backlerp * oldbone->offset[0] ) + ( torso_frontlerp * newbone->offset[0] ) ) * torso_flerp ) + ( torso_blerp * crossblend_bone->offset[0] );
					outbones[i].offset[1] = ( ( ( torso_backlerp * oldbone->offset[1] ) + ( torso_frontlerp * newbone->offset[1] ) ) * torso_flerp ) + ( torso_blerp * crossblend_bone->offset[1] );
					outbones[i].offset[2] = ( ( ( torso_backlerp * oldbone->offset[2] ) + ( torso_frontlerp * newbone->offset[2] ) ) * torso_flerp ) + ( torso_blerp * crossblend_bone->offset[2] );
				}
			} else if ( numblends == 2 ) {
				for ( i = 0; i < skelmodel->numbones; i++, newbone++, oldbone++ ) {
					SlerpQuaternion( oldbone->quat, newbone->quat, torso_frontlerp, outbones[i].quat );
					outbones[i].offset[0] = ( torso_backlerp * oldbone->offset[0] ) + torso_frontlerp * newbone->offset[0];
					outbones[i].offset[1] = ( torso_backlerp * oldbone->offset[1] ) + torso_frontlerp * newbone->offset[1];
					outbones[i].offset[2] = ( torso_backlerp * oldbone->offset[2] ) + torso_frontlerp * newbone->offset[2];
				}
			} else if ( numblends == 1 ) {
				for ( i = 0; i < skelmodel->numbones; i++, newbone++ ) {
					VectorCopy( newbone->offset, outbones[i].offset );
					Vector4Copy( newbone->quat, outbones[i].quat );
				}
			}
		}
	}

	for ( i = 0; i < skelmodel->numbones; i++, bp++ ) {
		outbone = &outbones[i];
		if ( bp->parent >= 0 ) {
			bonescale[i] = bonescale[bp->parent];
			QuatMult( outbone->quat, outbones[bp->parent].quat, quat );
			MatrixTransformVector( outbone->offset, outbones[bp->parent].matrix, offset );
			VectorAdd( outbones[bp->parent].offset, offset, outbone->offset );
			if ( modifier[i] ) {
				bonescale[i] *= ent->e.bonemod[modifier[i] - 1].scale;
				QuatMult( quat, ent->e.bonemod[modifier[i] - 1].quat, outbone->quat );
				ScaleQuatToMat( outbone->quat, outbone->matrix, bonescale[i] );
				modifier[i] = 0;
			} else {
				ScaleQuatToMat( quat, outbone->matrix, bonescale[i] );
				Vector4Copy( quat, outbone->quat );
			}
		} else {
			if ( modifier[i] ) {
				bonescale[i] = ent->e.bonemod[modifier[i] - 1].scale;
				QuatMult( outbone->quat, ent->e.bonemod[modifier[i] - 1].quat, quat );
				Vector4Copy( quat, outbone->quat );
				modifier[i] = 0;
			} else {
				bonescale[i] = 1.0;
			}
			QuatToMat( outbone->quat, outbone->matrix );
		}
	}

	surface = (skelSurface_t *)( (byte *)skelmodel + skelmodel->ofsSurfaces );
	dsurf = (dtikisurface_t *)( (byte *)tiki + tiki->ofs_surfaces );
	for ( j = 0; j < tiki->num_surfaces; j++ ) {
		if ( ent->e.surfaces[j] & MDL_SURFACE_NODRAW ) {
			surface = (skelSurface_t *)( (byte *)surface + surface->ofsEnd );
			dsurf += 1;
			continue;
		}

		skinNum = ( ent->e.surfaces[j] & ( MDL_SURFACE_SKINOFFSET_BIT0 | MDL_SURFACE_SKINOFFSET_BIT1 ) ) + ent->e.skinNum;
		if ( ent->e.customShader && !( ent->e.renderfx & RF_CUSTOMSHADERPASS ) ) {
			shader = R_GetShaderByHandle( ent->e.customShader );
		} else if ( ent->e.customSkin > 0 && ent->e.customSkin < tr.numSkins ) {
			skin_t *skin;

			skin = tr.skins[ent->e.customSkin];
			shader = skin->surfaces[j % skin->numSurfaces]->shader;
		} else if ( skinNum < dsurf->numskins ) {
			shader = tr.shaders[dsurf->hShader[skinNum]];
		} else {
			shader = tr.shaders[dsurf->hShader[0]];
		}

		surface->ident = SF_SKEL_MESH;

		// we will add shadows even if the main object isn't visible in the view

		// stencil shadows can't do personal models unless I polyhedron clip
		if ( !personalModel && r_shadows->integer == 2 && fogNum == 0 && !( ent->e.renderfx & RF_DEPTHHACK ) && ( ent->e.renderfx & RF_SHADOW ) && ( ent->e.renderfx & RF_SHADOW_PRECISE ) && shader->sort == SS_OPAQUE ) {
			R_AddDrawSurf( (void *)surface, tr.shadowShader, 0, qfalse );
		}

		// projection shadows work fine with personal models
		if ( r_shadows->integer == 3 && fogNum == 0 && ( ent->e.renderfx & RF_SHADOW_PLANE ) && ( ent->e.renderfx & RF_SHADOW_PRECISE ) && shader->sort == SS_OPAQUE ) {
			R_AddDrawSurf( (void *)surface, tr.projectionShadowShader, 0, qfalse );
		}

		// don't add third_person objects if not viewing through a portal
		if ( !personalModel ) {
			if ( ( ent->e.surfaces[j] & MDL_SURFACE_CROSSFADE_SKINS ) && dsurf->numskins > 1 && ( ent->e.surfaces[j] & MDL_SURFACE_SKINOFFSET_BIT1 ) + ent->e.skinNum < MAX_TIKI_SKINS - 1 ) {
				skinNum = ( ent->e.surfaces[j] & MDL_SURFACE_SKINOFFSET_BIT1 ) + ent->e.skinNum;
				R_AddDrawSurf( (void *)surface, tr.shaders[dsurf->hShader[skinNum]], fogNum, qfalse );
				R_AddDrawSurf( (void *)surface, tr.shaders[dsurf->hShader[skinNum + 1]], fogNum, qfalse );
			} else {
				R_AddDrawSurf( (void *)surface, shader, fogNum, qfalse );
			}
		}

		if ( ent->e.customShader && ( ent->e.renderfx & RF_CUSTOMSHADERPASS ) ) {
			shader = R_GetShaderByHandle( ent->e.customShader );
			R_AddDrawSurf( (void *)surface, shader, fogNum, qfalse );
		}

		surface = (skelSurface_t *)( (byte *)surface + surface->ofsEnd );
		dsurf += 1;
	}

	ent->e.tiki = tiki;
#ifdef ALICE_VITA
	ent->e.bonestart = TIKI_Skel_boneindex[tr.smpFrame];
	TIKI_Skel_boneindex[tr.smpFrame] += skelmodel->numbones;
#else
	ent->e.bonestart = TIKI_Skel_boneindex;
	TIKI_Skel_boneindex += skelmodel->numbones;
#endif

	if ( r_showlod->integer ) {
		float  number;
		int    render_count;
		int    total_tris;
		vec3_t org;
		int    precision;

		org[0] = ent->e.origin[0];
		org[1] = ent->e.origin[1];
		org[2] = ent->e.origin[2] + 100.0;
		R_CountTikiLodTris( &ent->e, ent->lodpercentage, &render_count, &total_tris, qtrue );
		if ( total_tris < 10 ) {
			number = render_count + total_tris / 10.0;
			precision = 1;
		} else if ( total_tris < 100 ) {
			number = render_count + total_tris / 100.0;
			precision = 2;
		} else if ( total_tris < 1000 ) {
			number = render_count + total_tris / 1000.0;
			precision = 3;
		} else {
			precision = 4;
			number = render_count + total_tris / 10000.0;
		}
		R_DrawDebugNumber( org, number, 1.0f / ent->lodpercentage, 1.0f, 1.0f, 0.0f, precision );
	}
}

#ifdef ALICE_VITA
#include "tr_vita_actor.h"
#endif

void R_AddSkelSurfaces( trRefEntity_t *ent, model_t *model, dtiki_t *tiki, qboolean personalModel ) {
	static int       modifier[TIKI_SKEL_MAXBONES];
	skelHeader_t    *skelmodel;
	skelBoneName_t  *bp;
	skelBoneCache_t *outbones;
	skelFrame_t     *newFrame = NULL, *oldFrame = NULL, *crossblend_frame;
	skelFrame_t     *torso_newFrame = NULL, *torso_oldFrame = NULL, *torso_crossblend_frame = NULL;
	skelBoneCache_t  oldbone, bone, crossblend_bone;
	skelBoneCache_t *outbone;
	skelSurface_t   *surface;
	dtikisurface_t  *dsurf;
	shader_t        *shader;
	float            backlerp, frontlerp, blerp, flerp;
	float            torso_backlerp, torso_frontlerp, torso_blerp, torso_flerp;
	float            radius;
	int              fogNum;
	vec3_t           localOrigin;
	float            bonescale[TIKI_SKEL_MAXBONES];
	float            quat[4];
	vec3_t           offset;
	int              numblends;
	int              skinNum;
	int              i, j;

	if ( !ent->e.uselegs && !ent->e.usetorso ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddSkelSurfaces: model '%s' with no torso or leg anim set\n", model->name );
		return;
	}

	skelmodel = TIKI_GetSkel( tiki->skelIndex );
	if ( !skelmodel ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddSkelSurfaces: couldn't get skel model in '%s'\n", model->name );
		return;
	}

	if ( skelmodel->version == 2 ) {
		R_AddSkelSurfaces_V2( ent, model, tiki, personalModel );
		return;
	}

#ifdef ALICE_VITA
	if ( TIKI_Skel_boneindex[tr.smpFrame] + skelmodel->numbones > TIKI_BONE_CACHE ) {
#else
	if ( TIKI_Skel_boneindex + skelmodel->numbones > TIKI_BONE_CACHE ) {
#endif
		ri.Printf( PRINT_DEVELOPER, "R_AddSkelSurfaces: too many skeleton models visible on '%s'\n", model->name );
		return;
	}

	tiki_scale = tiki->load_scale * ent->e.scale;
	radius = 0;
	VectorScale( tiki->load_origin, tiki_scale, tiki_localorigin );

	if ( ent->e.uselegs ) {
		newFrame = R_ValidateSkelFrame( model, tiki, &ent->e.anim, &ent->e.frame );
		if ( !newFrame ) {
			return;
		}
		oldFrame = R_ValidateSkelFrame( model, tiki, &ent->e.oldanim, &ent->e.oldframe );
		if ( R_CullSkelModel( tiki, &ent->e, newFrame, oldFrame ) == CULL_OUT ) {
			if ( ent->e.crossblend_lerp < 0.0f ) {
				return;
			}
			crossblend_frame = R_ValidateSkelFrame( model, tiki, &ent->e.crossblend_anim, &ent->e.crossblend_frame );
			if ( !crossblend_frame || R_CullSkelModel( tiki, &ent->e, newFrame, crossblend_frame ) == CULL_OUT ) {
				return;
			}
		}
		radius = newFrame->radius * tiki_scale;
		ent->e.of = (float *)oldFrame;
		ent->e.nf = (float *)newFrame;
	}

	if ( ent->e.usetorso ) {
		torso_newFrame = R_ValidateSkelFrame( model, tiki, &ent->e.torso_anim, &ent->e.torso_frame );
		if ( !torso_newFrame ) {
			return;
		}
		torso_oldFrame = R_ValidateSkelFrame( model, tiki, &ent->e.torso_oldanim, &ent->e.torso_oldframe );
		torso_crossblend_frame = R_ValidateSkelFrame( model, tiki, &ent->e.torso_crossblend_anim, &ent->e.torso_crossblend_frame );
		if ( !ent->e.uselegs ) {
			if ( R_CullSkelModel( tiki, &ent->e, torso_newFrame, torso_oldFrame ) == CULL_OUT ) {
				return;
			}
			radius = torso_newFrame->radius * tiki_scale;
			ent->e.of = (float *)torso_oldFrame;
			ent->e.nf = (float *)torso_newFrame;
		}
	}

	localOrigin[0] = ( ent->e.origin[0] + tiki_localorigin[0] );
	localOrigin[1] = ( ent->e.origin[1] + tiki_localorigin[1] );
	localOrigin[2] = ( ent->e.origin[2] + tiki_localorigin[2] );

	if ( tr.viewParms.isPortal ) {
		ent->portal_lodpercentage = R_TikiCalcLod( localOrigin, tiki, radius );
	} else {
		ent->lodpercentage = R_TikiCalcLod( localOrigin, tiki, radius );
	}
	fogNum = R_CalcFogNum( localOrigin, radius );

	if ( ent->e.useAngles ) {
		for ( i = 0; i < NUM_BONE_CONTROLLERS; i++ ) {
			if ( ent->e.bonemod[i].tag >= 0 ) {
				modifier[ent->e.bonemod[i].tag] = i + 1;
			}
		}
	}

#ifdef ALICE_VITA
	outbones = &TIKI_Skel_Bones[tr.smpFrame][TIKI_Skel_boneindex[tr.smpFrame]];
#else
	outbones = &TIKI_Skel_Bones[TIKI_Skel_boneindex];
#endif
	bp = (skelBoneName_t *)( (byte *)skelmodel + skelmodel->ofsBones );

	if ( ent->e.uselegs ) {
		if ( !r_lerpmodels->integer || oldFrame == newFrame || !oldFrame ) {
			backlerp = 0;
			frontlerp = 1;
		} else {
			backlerp = ent->e.backlerp;
			frontlerp = 1.0 - backlerp;
		}

		if ( ent->e.crossblend_lerp >= 0.0f ) {
			crossblend_frame = R_ValidateSkelFrame( model, tiki, &ent->e.crossblend_anim, &ent->e.crossblend_frame );
			flerp = ent->e.crossblend_lerp;
			blerp = 1.0 - flerp;
			if ( backlerp != 0 ) {
				numblends = 3;
			} else {
				backlerp = blerp;
				frontlerp = flerp;
				numblends = 2;
				oldFrame = crossblend_frame;
			}
			if ( !crossblend_frame ) {
				numblends--;
			}
		} else {
			crossblend_frame = NULL;
			flerp = 0;
			blerp = 0;
			if ( backlerp != 0 ) {
				numblends = 2;
			} else {
				numblends = 1;
			}
		}

#ifdef ALICE_VITA
		if ( R_VitaTryActor( ent, skelmodel, bp, modifier, numblends, newFrame, oldFrame,
		                     crossblend_frame, backlerp, frontlerp, flerp, blerp,
		                     torso_newFrame, torso_oldFrame, torso_crossblend_frame ) )
			goto submitSurfaces;
#endif

		if ( ent->e.usetorso ) {
			if ( numblends == 3 ) {
				for ( i = 0; i < skelmodel->numbones; i++ ) {
					if ( bp[i].flags == TIKI_BONEFLAG_LEG ) {
						R_GetBone( i, oldFrame, &bp[i], oldbone.quat );
						R_GetBone( i, newFrame, &bp[i], bone.quat );
						R_GetBone( i, crossblend_frame, &bp[i], crossblend_bone.quat );
						SlerpQuaternion( oldbone.quat, bone.quat, frontlerp, quat );
						SlerpQuaternion( crossblend_bone.quat, quat, flerp, outbones[i].quat );
						outbones[i].offset[0] = ( ( backlerp * oldbone.offset[0] + frontlerp * bone.offset[0] ) * flerp ) + blerp * crossblend_bone.offset[0];
						outbones[i].offset[1] = ( ( backlerp * oldbone.offset[1] + frontlerp * bone.offset[1] ) * flerp ) + blerp * crossblend_bone.offset[1];
						outbones[i].offset[2] = ( ( backlerp * oldbone.offset[2] + frontlerp * bone.offset[2] ) * flerp ) + blerp * crossblend_bone.offset[2];
					}
				}
			} else if ( numblends == 2 ) {
				for ( i = 0; i < skelmodel->numbones; i++ ) {
					if ( bp[i].flags == TIKI_BONEFLAG_LEG ) {
						R_GetBone( i, oldFrame, &bp[i], oldbone.quat );
						R_GetBone( i, newFrame, &bp[i], bone.quat );
						SlerpQuaternion( oldbone.quat, bone.quat, frontlerp, outbones[i].quat );
						outbones[i].offset[0] = backlerp * oldbone.offset[0] + frontlerp * bone.offset[0];
						outbones[i].offset[1] = backlerp * oldbone.offset[1] + frontlerp * bone.offset[1];
						outbones[i].offset[2] = backlerp * oldbone.offset[2] + frontlerp * bone.offset[2];
					}
				}
			} else if ( numblends == 1 ) {
				for ( i = 0; i < skelmodel->numbones; i++ ) {
					if ( bp[i].flags == TIKI_BONEFLAG_LEG ) {
						R_GetBone( i, newFrame, &bp[i], bone.quat );
						VectorCopy( bone.offset, outbones[i].offset );
						Vector4Copy( bone.quat, outbones[i].quat );
					}
				}
			}
		} else {
			if ( numblends == 3 ) {
				for ( i = 0; i < skelmodel->numbones; i++ ) {
					R_GetBone( i, oldFrame, &bp[i], oldbone.quat );
					R_GetBone( i, newFrame, &bp[i], bone.quat );
					R_GetBone( i, crossblend_frame, &bp[i], crossblend_bone.quat );
					SlerpQuaternion( oldbone.quat, bone.quat, frontlerp, quat );
					SlerpQuaternion( crossblend_bone.quat, quat, flerp, outbones[i].quat );
					outbones[i].offset[0] = ( ( backlerp * oldbone.offset[0] + frontlerp * bone.offset[0] ) * flerp ) + blerp * crossblend_bone.offset[0];
					outbones[i].offset[1] = ( ( backlerp * oldbone.offset[1] + frontlerp * bone.offset[1] ) * flerp ) + blerp * crossblend_bone.offset[1];
					outbones[i].offset[2] = ( ( backlerp * oldbone.offset[2] + frontlerp * bone.offset[2] ) * flerp ) + blerp * crossblend_bone.offset[2];
				}
			} else if ( numblends == 2 ) {
				for ( i = 0; i < skelmodel->numbones; i++ ) {
					R_GetBone( i, oldFrame, &bp[i], oldbone.quat );
					R_GetBone( i, newFrame, &bp[i], bone.quat );
					SlerpQuaternion( oldbone.quat, bone.quat, frontlerp, outbones[i].quat );
					outbones[i].offset[0] = backlerp * oldbone.offset[0] + frontlerp * bone.offset[0];
					outbones[i].offset[1] = backlerp * oldbone.offset[1] + frontlerp * bone.offset[1];
					outbones[i].offset[2] = backlerp * oldbone.offset[2] + frontlerp * bone.offset[2];
				}
			} else if ( numblends == 1 ) {
				for ( i = 0; i < skelmodel->numbones; i++ ) {
					R_GetBone( i, newFrame, &bp[i], bone.quat );
					VectorCopy( bone.offset, outbones[i].offset );
					Vector4Copy( bone.quat, outbones[i].quat );
				}
			}
		}
	}

	if ( ent->e.usetorso ) {
		if ( !r_lerpmodels->integer || torso_oldFrame == torso_newFrame || !torso_oldFrame ) {
			torso_backlerp = 0;
			torso_frontlerp = 1;
		} else {
			torso_backlerp = ent->e.torso_backlerp;
			torso_frontlerp = 1.0 - torso_backlerp;
		}

		if ( ent->e.torso_crossblend_lerp >= 0.0f ) {
			torso_flerp = ent->e.torso_crossblend_lerp;
			torso_blerp = 1.0 - torso_flerp;
			if ( torso_backlerp != 0 ) {
				numblends = 3;
			} else {
				torso_backlerp = torso_blerp;
				torso_frontlerp = torso_flerp;
				numblends = 2;
				torso_oldFrame = torso_crossblend_frame;
			}
			if ( !torso_crossblend_frame ) {
				numblends--;
			}
		} else {
			torso_crossblend_frame = NULL;
			torso_flerp = 0;
			torso_blerp = 0;
			if ( torso_backlerp != 0 ) {
				numblends = 2;
			} else {
				numblends = 1;
			}
		}

#ifdef ALICE_VITA
		if ( !ent->e.uselegs &&
		     R_VitaTryActor( ent, skelmodel, bp, modifier, numblends, torso_newFrame, torso_oldFrame,
		                     torso_crossblend_frame, torso_backlerp, torso_frontlerp, torso_flerp,
		                     torso_blerp, NULL, NULL, NULL ) )
			goto submitSurfaces;
#endif

		if ( ent->e.uselegs ) {
			if ( numblends == 3 ) {
				for ( i = 0; i < skelmodel->numbones; i++ ) {
					if ( bp[i].flags != TIKI_BONEFLAG_LEG ) {
						R_GetBone( i, torso_oldFrame, &bp[i], oldbone.quat );
						R_GetBone( i, torso_newFrame, &bp[i], bone.quat );
						R_GetBone( i, torso_crossblend_frame, &bp[i], crossblend_bone.quat );
						SlerpQuaternion( oldbone.quat, bone.quat, torso_frontlerp, quat );
						SlerpQuaternion( crossblend_bone.quat, quat, torso_flerp, outbones[i].quat );
						outbones[i].offset[0] = ( ( torso_backlerp * oldbone.offset[0] + torso_frontlerp * bone.offset[0] ) * torso_flerp ) + torso_blerp * crossblend_bone.offset[0];
						outbones[i].offset[1] = ( ( torso_backlerp * oldbone.offset[1] + torso_frontlerp * bone.offset[1] ) * torso_flerp ) + torso_blerp * crossblend_bone.offset[1];
						outbones[i].offset[2] = ( ( torso_backlerp * oldbone.offset[2] + torso_frontlerp * bone.offset[2] ) * torso_flerp ) + torso_blerp * crossblend_bone.offset[2];
					}
				}
			} else if ( numblends == 2 ) {
				for ( i = 0; i < skelmodel->numbones; i++ ) {
					if ( bp[i].flags != TIKI_BONEFLAG_LEG ) {
						R_GetBone( i, torso_oldFrame, &bp[i], oldbone.quat );
						R_GetBone( i, torso_newFrame, &bp[i], bone.quat );
						SlerpQuaternion( oldbone.quat, bone.quat, torso_frontlerp, outbones[i].quat );
						outbones[i].offset[0] = torso_backlerp * oldbone.offset[0] + torso_frontlerp * bone.offset[0];
						outbones[i].offset[1] = torso_backlerp * oldbone.offset[1] + torso_frontlerp * bone.offset[1];
						outbones[i].offset[2] = torso_backlerp * oldbone.offset[2] + torso_frontlerp * bone.offset[2];
					}
				}
			} else if ( numblends == 1 ) {
				for ( i = 0; i < skelmodel->numbones; i++ ) {
					if ( bp[i].flags != TIKI_BONEFLAG_LEG ) {
						R_GetBone( i, torso_newFrame, &bp[i], bone.quat );
						VectorCopy( bone.offset, outbones[i].offset );
						Vector4Copy( bone.quat, outbones[i].quat );
					}
				}
			}
		} else {
			if ( numblends == 3 ) {
				for ( i = 0; i < skelmodel->numbones; i++ ) {
					R_GetBone( i, torso_oldFrame, &bp[i], oldbone.quat );
					R_GetBone( i, torso_newFrame, &bp[i], bone.quat );
					R_GetBone( i, torso_crossblend_frame, &bp[i], crossblend_bone.quat );
					SlerpQuaternion( oldbone.quat, bone.quat, torso_frontlerp, quat );
					SlerpQuaternion( crossblend_bone.quat, quat, torso_flerp, outbones[i].quat );
					outbones[i].offset[0] = ( ( torso_backlerp * oldbone.offset[0] + torso_frontlerp * bone.offset[0] ) * torso_flerp ) + torso_blerp * crossblend_bone.offset[0];
					outbones[i].offset[1] = ( ( torso_backlerp * oldbone.offset[1] + torso_frontlerp * bone.offset[1] ) * torso_flerp ) + torso_blerp * crossblend_bone.offset[1];
					outbones[i].offset[2] = ( ( torso_backlerp * oldbone.offset[2] + torso_frontlerp * bone.offset[2] ) * torso_flerp ) + torso_blerp * crossblend_bone.offset[2];
				}
			} else if ( numblends == 2 ) {
				for ( i = 0; i < skelmodel->numbones; i++ ) {
					R_GetBone( i, torso_oldFrame, &bp[i], oldbone.quat );
					R_GetBone( i, torso_newFrame, &bp[i], bone.quat );
					SlerpQuaternion( oldbone.quat, bone.quat, torso_frontlerp, outbones[i].quat );
					outbones[i].offset[0] = torso_backlerp * oldbone.offset[0] + torso_frontlerp * bone.offset[0];
					outbones[i].offset[1] = torso_backlerp * oldbone.offset[1] + torso_frontlerp * bone.offset[1];
					outbones[i].offset[2] = torso_backlerp * oldbone.offset[2] + torso_frontlerp * bone.offset[2];
				}
			} else if ( numblends == 1 ) {
				for ( i = 0; i < skelmodel->numbones; i++ ) {
					R_GetBone( i, torso_newFrame, &bp[i], bone.quat );
					VectorCopy( bone.offset, outbones[i].offset );
					Vector4Copy( bone.quat, outbones[i].quat );
				}
			}
		}
	}

	for ( i = 0; i < skelmodel->numbones; i++, bp++ ) {
		outbone = &outbones[i];
		if ( bp->parent >= 0 ) {
			bonescale[i] = bonescale[bp->parent];
			QuatMult( outbone->quat, outbones[bp->parent].quat, quat );
			MatrixTransformVector( outbone->offset, outbones[bp->parent].matrix, offset );
			VectorAdd( outbones[bp->parent].offset, offset, outbone->offset );
			if ( modifier[i] ) {
				bonescale[i] *= ent->e.bonemod[modifier[i] - 1].scale;
				QuatMult( quat, ent->e.bonemod[modifier[i] - 1].quat, outbone->quat );
				ScaleQuatToMat( outbone->quat, outbone->matrix, bonescale[i] );
				modifier[i] = 0;
			} else {
				ScaleQuatToMat( quat, outbone->matrix, bonescale[i] );
				Vector4Copy( quat, outbone->quat );
			}
		} else {
			if ( modifier[i] ) {
				bonescale[i] = ent->e.bonemod[modifier[i] - 1].scale;
				QuatMult( outbone->quat, ent->e.bonemod[modifier[i] - 1].quat, quat );
				Vector4Copy( quat, outbone->quat );
				modifier[i] = 0;
			} else {
				bonescale[i] = 1.0;
			}
			QuatToMat( outbone->quat, outbone->matrix );
		}
	}

#ifdef ALICE_VITA
submitSurfaces:
#endif
	surface = (skelSurface_t *)( (byte *)skelmodel + skelmodel->ofsSurfaces );
	dsurf = (dtikisurface_t *)( (byte *)tiki + tiki->ofs_surfaces );
	for ( j = 0; j < tiki->num_surfaces; j++ ) {
		if ( ent->e.surfaces[j] & MDL_SURFACE_NODRAW ) {
			surface = (skelSurface_t *)( (byte *)surface + surface->ofsEnd );
			dsurf++;
			continue;
		}

		skinNum = ( ent->e.surfaces[j] & ( MDL_SURFACE_SKINOFFSET_BIT0 | MDL_SURFACE_SKINOFFSET_BIT1 ) ) + ent->e.skinNum;
		if ( ent->e.customShader && !( ent->e.renderfx & RF_CUSTOMSHADERPASS ) ) {
			shader = R_GetShaderByHandle( ent->e.customShader );
		} else if ( ent->e.customSkin > 0 && ent->e.customSkin < tr.numSkins ) {
			skin_t *skin;

			skin = tr.skins[ent->e.customSkin];
			shader = skin->surfaces[j % skin->numSurfaces]->shader;
		} else if ( skinNum < dsurf->numskins ) {
			shader = tr.shaders[dsurf->hShader[skinNum]];
		} else {
			shader = tr.shaders[dsurf->hShader[0]];
		}

		surface->ident = SF_SKEL_MESH;

		// we will add shadows even if the main object isn't visible in the view

		// stencil shadows can't do personal models unless I polyhedron clip
		if ( !personalModel && r_shadows->integer == 2 && fogNum == 0 && !( ent->e.renderfx & RF_DEPTHHACK ) && ( ent->e.renderfx & RF_SHADOW ) && ( ent->e.renderfx & RF_SHADOW_PRECISE ) && shader->sort == SS_OPAQUE ) {
			R_AddDrawSurf( (void *)surface, tr.shadowShader, 0, qfalse );
		}

		// projection shadows work fine with personal models
		if ( r_shadows->integer == 3 && fogNum == 0 && ( ent->e.renderfx & RF_SHADOW_PLANE ) && ( ent->e.renderfx & RF_SHADOW_PRECISE ) && shader->sort == SS_OPAQUE ) {
			R_AddDrawSurf( (void *)surface, tr.projectionShadowShader, 0, qfalse );
		}

		// don't add third_person objects if not viewing through a portal
		if ( !personalModel ) {
			if ( ( ent->e.surfaces[j] & MDL_SURFACE_CROSSFADE_SKINS ) && dsurf->numskins > 1 && ( ent->e.surfaces[j] & MDL_SURFACE_SKINOFFSET_BIT1 ) + ent->e.skinNum < MAX_TIKI_SKINS - 1 ) {
				skinNum = ( ent->e.surfaces[j] & MDL_SURFACE_SKINOFFSET_BIT1 ) + ent->e.skinNum;
				R_AddDrawSurf( (void *)surface, tr.shaders[dsurf->hShader[skinNum]], fogNum, qfalse );
				R_AddDrawSurf( (void *)surface, tr.shaders[dsurf->hShader[skinNum + 1]], fogNum, qfalse );
			} else {
				R_AddDrawSurf( (void *)surface, shader, fogNum, qfalse );
			}
		}

		if ( ent->e.customShader && ( ent->e.renderfx & RF_CUSTOMSHADERPASS ) ) {
			shader = R_GetShaderByHandle( ent->e.customShader );
			R_AddDrawSurf( (void *)surface, shader, fogNum, qfalse );
		}

		surface = (skelSurface_t *)( (byte *)surface + surface->ofsEnd );
		dsurf++;
	}

	ent->e.tiki = tiki;
#ifdef ALICE_VITA
	ent->e.bonestart = TIKI_Skel_boneindex[tr.smpFrame];
	TIKI_Skel_boneindex[tr.smpFrame] += skelmodel->numbones;
#else
	ent->e.bonestart = TIKI_Skel_boneindex;
	TIKI_Skel_boneindex += skelmodel->numbones;
#endif

	if ( r_showlod->integer ) {
		int    render_count;
		int    total_tris;
		float  number;
		vec3_t org;
		int    precision;

		org[0] = ent->e.origin[0];
		org[1] = ent->e.origin[1];
		org[2] = ent->e.origin[2] + 100.0;
		R_CountTikiLodTris( &ent->e, ent->lodpercentage, &render_count, &total_tris, qtrue );
		if ( total_tris < 10 ) {
			number = render_count + total_tris / 10.0;
			precision = 1;
		} else if ( total_tris < 100 ) {
			number = render_count + total_tris / 100.0;
			precision = 2;
		} else if ( total_tris < 1000 ) {
			number = render_count + total_tris / 1000.0;
			precision = 3;
		} else {
			number = render_count + total_tris / 10000.0;
			precision = 4;
		}
		R_DrawDebugNumber( org, number, 1.0f / ent->lodpercentage, 1.0f, 1.0f, 0.0f, precision );
	}
}

void R_AddTikiSurfaces( trRefEntity_t *ent ) {
	trRefEntity_t  *ent_a = ent;
	vec3_t          localOrigin;
	int             fogNum;
	float           radius;
	tikiSurface_t  *oldSurface;
	dtiki_t        *tiki;
	tikiSurface_t  *surface;
	qboolean        personalModel;
	model_t        *model;
	dtikianimdef_t *animdef;
	tikiHeader_t   *newAnim;
	tikiHeader_t   *oldAnim;
	dtikisurface_t *dsurf;
	shader_t       *shader;
	int             skinNum;
	int             i;

	// don't add third_person objects if not in a portal
	personalModel = ( ent->e.renderfx & RF_THIRD_PERSON ) && !tr.viewParms.isPortal;

	model = R_GetModelByHandle( ent_a->e.hModel );
	tiki = ri.TIKI_GetTiki( model->tikiHandle );
	if ( !tiki ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddTikiSurfaces: couldn't get tiki '%s'\n", model->name );
		return;
	}

	if ( tiki->skelIndex >= 0 ) {
		R_AddSkelSurfaces( ent, model, tiki, personalModel );
		return;
	}

	if ( ent->e.anim >= tiki->num_anims || ent->e.anim < 0 ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddTikiSurfaces: no such anim %d for '%s'\n", ent->e.anim, model->name );
		ent->e.anim = 0;
		ent->e.frame = 0;
	}
	animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[ent->e.anim] );
	newAnim = TIKI_GetAnim( animdef->handle );
	if ( !newAnim ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddTikiSurfaces: couldn't get anim %d in '%s'\n", ent_a->e.anim, model->name );
		return;
	}
	if ( ent->e.frame >= newAnim->numFrames || ent->e.frame < 0 ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddTikiSurfaces: no such frame %d in anim %d for '%s'\n", ent->e.frame, ent->e.anim, model->name );
		ent->e.frame = 0;
	}
	newFrame = (tikiFrame_t *)( (byte *)newAnim + newAnim->ofsFrames ) + ent->e.frame;

	if ( ent->e.oldanim >= tiki->num_anims || ent_a->e.oldanim < 0 ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddTikiSurfaces: no such oldanim %d for '%s'\n", ent->e.anim, model->name );
		ent_a->e.oldanim = 0;
		ent->e.oldframe = 0;
	}
	animdef = (dtikianimdef_t *)( (byte *)tiki + tiki->ofs_animdefs[ent->e.oldanim] );
	oldAnim = TIKI_GetAnim( animdef->handle );
	if ( !oldAnim ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddTikiSurfaces: couldn't get anim %d in '%s'\n", ent->e.oldanim, model->name );
		return;
	}
	if ( ent->e.oldframe >= oldAnim->numFrames || ent_a->e.oldframe < 0 ) {
		ri.Printf( PRINT_DEVELOPER, "R_AddTikiSurfaces: no such oldframe %d in anim %d for '%s'\n", ent->e.oldframe, ent->e.oldanim, model->name );
		ent->e.oldframe = 0;
	}

	tiki_scale = tiki->load_scale * ent->e.scale;
	oldFrame = (tikiFrame_t *)( (byte *)oldAnim + oldAnim->ofsFrames ) + ent->e.oldframe;
	VectorScale( tiki->load_origin, tiki_scale, tiki_localorigin );

	if ( R_CullTikiModel( tiki, &ent->e ) == CULL_OUT ) {
		return;
	}

	radius = newFrame->radius * tiki_scale;
	VectorAdd( ent_a->e.origin, tiki_localorigin, localOrigin );
	if ( tr.viewParms.isPortal ) {
		ent->portal_lodpercentage = R_TikiCalcLod( localOrigin, tiki, radius );
	} else {
		ent->lodpercentage = R_TikiCalcLod( localOrigin, tiki, radius );
	}
	fogNum = R_CalcFogNum( localOrigin, radius );

	surface = (tikiSurface_t *)( (byte *)newAnim + newAnim->ofsSurfaces );
	oldSurface = (tikiSurface_t *)( (byte *)oldAnim + oldAnim->ofsSurfaces );
	dsurf = (dtikisurface_t *)( (byte *)tiki + tiki->ofs_surfaces );
	for ( i = 0; i < tiki->num_surfaces; i++ ) {
		if ( ent->e.surfaces[i] & MDL_SURFACE_NODRAW ) {
			oldSurface = (tikiSurface_t *)( (byte *)oldSurface + oldSurface->ofsEnd );
			surface = (tikiSurface_t *)( (byte *)surface + surface->ofsEnd );
			dsurf++;
			continue;
		}

		skinNum = ( ent_a->e.surfaces[i] & ( MDL_SURFACE_SKINOFFSET_BIT0 | MDL_SURFACE_SKINOFFSET_BIT1 ) ) + ent->e.skinNum;
		if ( ent->e.customShader && !( ent->e.renderfx & RF_CUSTOMSHADERPASS ) ) {
			shader = R_GetShaderByHandle( ent->e.customShader );
		} else if ( ent_a->e.customSkin > 0 && ent->e.customSkin < tr.numSkins ) {
			skin_t *skin;

			skin = tr.skins[ent->e.customSkin];
			shader = skin->surfaces[i % skin->numSurfaces]->shader;
		} else if ( skinNum < dsurf->numskins ) {
			shader = tr.shaders[dsurf->hShader[skinNum]];
		} else {
			shader = tr.shaders[dsurf->hShader[0]];
		}

		tess_surfaces[tess_surface_index].surfaceType = SF_TIKI_MESH;
		tess_surfaces[tess_surface_index].surface = surface;
		tess_surfaces[tess_surface_index].oldSurface = oldSurface;

		// we will add shadows even if the main object isn't visible in the view

		// stencil shadows can't do personal models unless I polyhedron clip
		if ( !personalModel && r_shadows->integer == 2 && fogNum == 0 && !( ent->e.renderfx & RF_DEPTHHACK ) && ( ent_a->e.renderfx & RF_SHADOW ) && ( ent->e.renderfx & RF_SHADOW_PRECISE ) && shader->sort == SS_OPAQUE ) {
			R_AddDrawSurf( (void *)&tess_surfaces[tess_surface_index], tr.shadowShader, 0, qfalse );
		}

		// projection shadows work fine with personal models
		if ( r_shadows->integer == 3 && fogNum == 0 && ( ent->e.renderfx & RF_SHADOW_PLANE ) && ( ent->e.renderfx & RF_SHADOW_PRECISE ) && shader->sort == SS_OPAQUE ) {
			R_AddDrawSurf( (void *)&tess_surfaces[tess_surface_index], tr.projectionShadowShader, 0, qfalse );
		}

		// don't add third_person objects if not viewing through a portal
		if ( !personalModel ) {
			if ( ( ent->e.surfaces[i] & MDL_SURFACE_CROSSFADE_SKINS ) && dsurf->numskins > 1 && ( ent->e.surfaces[i] & MDL_SURFACE_SKINOFFSET_BIT1 ) + ent->e.skinNum < MAX_TIKI_SKINS - 1 ) {
				skinNum = ( ent->e.surfaces[i] & MDL_SURFACE_SKINOFFSET_BIT1 ) + ent->e.skinNum;
				R_AddDrawSurf( (void *)&tess_surfaces[tess_surface_index], tr.shaders[dsurf->hShader[skinNum]], fogNum, qfalse );
				R_AddDrawSurf( (void *)&tess_surfaces[tess_surface_index], tr.shaders[dsurf->hShader[skinNum + 1]], fogNum, qfalse );
			} else {
				R_AddDrawSurf( (void *)&tess_surfaces[tess_surface_index], shader, fogNum, qfalse );
			}
		}

		if ( ent->e.customShader && ( ent->e.renderfx & RF_CUSTOMSHADERPASS ) ) {
			shader = R_GetShaderByHandle( ent->e.customShader );
			R_AddDrawSurf( (void *)&tess_surfaces[tess_surface_index], shader, fogNum, qfalse );
		}

		tess_surface_index = ( tess_surface_index + 1 ) & 0x7ff;

		oldSurface = (tikiSurface_t *)( (byte *)oldSurface + oldSurface->ofsEnd );
		surface = (tikiSurface_t *)( (byte *)surface + surface->ofsEnd );
		dsurf++;
	}

	ent->e.of = (float *)oldFrame;
	ent->e.nf = (float *)newFrame;
	ent->e.tiki = tiki;

	if ( r_showlod->integer ) {
		int    render_count;
		int    total_tris;
		float  number;
		vec3_t org;
		int    precision;

		org[0] = ent->e.origin[0];
		org[1] = ent_a->e.origin[1];
		org[2] = ent_a->e.origin[2] + 100.0;
		R_CountTikiLodTris( &ent->e, ent->lodpercentage, &render_count, &total_tris, qfalse );
		if ( total_tris < 10 ) {
			number = render_count + total_tris / 10.0;
			precision = 1;
		} else if ( total_tris < 100 ) {
			number = render_count + total_tris / 100.0;
			precision = 2;
		} else if ( total_tris < 1000 ) {
			number = render_count + total_tris / 1000.0;
			precision = 3;
		} else {
			number = render_count + total_tris / 10000.0;
			precision = 4;
		}
		R_DrawDebugNumber( org, number, 1.0f / ent->lodpercentage, 1.0f, 1.0f, 0.0f, precision );
	}
}
