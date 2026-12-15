// tr_models.c -- model loading and caching

#include "tr_local.h"

#define	LL(x) x=LittleLong(x)

model_t	*loadmodel;

int		r_sequencenumber = 1;
int		r_registration_active = 0;

#ifdef ALICE_VITA
// Particle spawns request the same handful of sprites over and over. Hints
// contain indices only. Check each name against live storage and preserve
// the normal MOD_BAD and registration bookkeeping on a match.
static unsigned short modelHints[256][2];

static void R_ClearModelHints( void ) {
	memset( modelHints, 0, sizeof( modelHints ) );
}

static unsigned short *R_ModelHints( const char *name ) {
	unsigned hash = 2166136261u;
	for ( const unsigned char *p = (const unsigned char *)name; *p; ++p )
		hash = ( hash ^ ( *p | 32u ) ) * 16777619u;
	return modelHints[hash >> 24];
}

static int R_ModelHint( const unsigned short *slot, const char *name ) {
	for ( int i = 0; i < 2; ++i ) {
		int h = slot[i];
		if ( h && h < tr.numModels && !Q_stricmp( tr.models[h].name, name ) )
			return h;
	}
	return 0;
}
#endif

/*
** R_GetModelByHandle
*/
model_t	*R_GetModelByHandle( qhandle_t index ) {
	model_t		*mod;

	// out of range gets the defualt model
	if ( index < 1 || index >= tr.numModels ) {
		return &tr.models[ 0 ];
	}

	mod = &tr.models[ index ];

	return mod;
}

void R_FreeModel( model_t *mod ) {
	if ( mod->type == MOD_TIKI ) {
		ri.TIKI_FreeTiki( mod->tikiHandle );
	}
	memset( mod, 0, sizeof( model_t ) );
#ifdef ALICE_VITA
	R_ClearModelHints();
#endif
}

/*
** R_AllocModel
*/
model_t *R_AllocModel( void ) {
	int			i;

	for ( i = 0; i < tr.numModels; i++ ) {
		if ( !tr.models[ i ].name[ 0 ] ) {
			break;
		}
	}

	if ( i == tr.numModels ) {
		if ( tr.numModels == MAX_MOD_KNOWN ) {
			return NULL;
		}
		tr.numModels++;
	}
#ifdef ALICE_VITA
	else {
		// A reused lower slot may precede the cached first match.
		R_ClearModelHints();
	}
#endif

	tr.models[ i ].index = i;
	tr.models[ i ].r_sequence = r_sequencenumber;

	return &tr.models[ i ];
}

void R_FreeModels( void ) {
	int		i;
#ifdef ALICE_VITA
	R_ClearModelHints();
#endif

	for ( i = 0; i < tr.numModels; i++ ) {
		if ( tr.models[ i ].name[ 0 ] && tr.models[ i ].type != MOD_TIKI ) {
			memset( &tr.models[ i ], 0, sizeof( model_t ) );
		}
	}
}

void R_CacheModel( model_t *mod ) {
	dtiki_t			*tiki;
	dtikisurface_t	*surf;
	int				i, j;
	qboolean		mipmap, picmip;
	shader_t		*sh;

	if ( mod->r_sequence != -1 ) {
		mod->r_sequence = r_sequencenumber;
	}

	if ( mod->type != MOD_TIKI || mod->tikiHandle < 0 ) {
		return;
	}

	tiki = ri.TIKI_GetTiki( mod->tikiHandle );
	if ( !tiki ) {
		return;
	}

	for ( i = 0; i < tiki->num_surfaces; i++ ) {
		surf = ( dtikisurface_t * )( ( byte * )tiki + tiki->ofs_surfaces ) + i;
		for ( j = 0; j < surf->numskins; j++ ) {
			if ( surf->shader[ j ][ 0 ] ) {
				mipmap = qtrue;
				picmip = qtrue;
				if ( surf->flags & MDL_SURFACE_NOMIPMAPS ) {
					mipmap = qfalse;
				}
				if ( surf->flags & MDL_SURFACE_NOPICMIP ) {
					picmip = qfalse;
				}
				sh = R_FindShader( surf->shader[ j ], LIGHTMAP_NONE, mipmap, picmip, qtrue );
				surf->hShader[ j ] = sh->index;
			}
		}
	}
}

/*
=================
R_LoadMD3
=================
*/
static qboolean R_LoadMD3 (model_t *mod, int lod, void *buffer, int length, const char *mod_name ) {
	int					i, j;
	md3Header_t			*pinmodel;
    md3Frame_t			*frame;
	md3Surface_t		*surf;
	md3Shader_t			*shader;
	md3Triangle_t		*tri;
	md3St_t				*st;
	md3XyzNormal_t		*xyz;
	md3Tag_t			*tag;
	int					version;
	int					size;

	pinmodel = (md3Header_t *)buffer;

	version = LittleLong (pinmodel->version);
	if (version != MD3_VERSION) {
		ri.Printf( PRINT_WARNING, "R_LoadMD3: %s has wrong version (%i should be %i)\n",
				 mod_name, version, MD3_VERSION);
		return qfalse;
	}

	mod->type = MOD_MESH;
	size = LittleLong(pinmodel->ofsEnd);
	if ( size < (int)sizeof( md3Header_t ) || size > length ) {
		ri.Printf( PRINT_WARNING, "R_LoadMD3: %s has a bad size\n", mod_name );
		return qfalse;
	}
	mod->dataSize += size;
	mod->md3[lod] = ri.Hunk_Alloc( size );

	Com_Memcpy (mod->md3[lod], buffer, LittleLong(pinmodel->ofsEnd) );

    LL(mod->md3[lod]->ident);
    LL(mod->md3[lod]->version);
    LL(mod->md3[lod]->numFrames);
    LL(mod->md3[lod]->numTags);
    LL(mod->md3[lod]->numSurfaces);
    LL(mod->md3[lod]->ofsFrames);
    LL(mod->md3[lod]->ofsTags);
    LL(mod->md3[lod]->ofsSurfaces);
    LL(mod->md3[lod]->ofsEnd);

	if ( mod->md3[lod]->numFrames < 1 ) {
		ri.Printf( PRINT_WARNING, "R_LoadMD3: %s has no frames\n", mod_name );
		return qfalse;
	}

	if ( mod->md3[lod]->ofsFrames < 0 || mod->md3[lod]->numFrames > ( size - mod->md3[lod]->ofsFrames ) / (int)sizeof( md3Frame_t ) ||
		mod->md3[lod]->ofsTags < 0 || mod->md3[lod]->numTags < 0 || mod->md3[lod]->numTags > ( size - mod->md3[lod]->ofsTags ) / (int)sizeof( md3Tag_t ) / mod->md3[lod]->numFrames ||
		mod->md3[lod]->ofsSurfaces < 0 || mod->md3[lod]->ofsSurfaces > size ) {
		ri.Printf( PRINT_WARNING, "R_LoadMD3: %s has bad offsets\n", mod_name );
		return qfalse;
	}

	// swap all the frames
    frame = (md3Frame_t *) ( (byte *)mod->md3[lod] + mod->md3[lod]->ofsFrames );
    for ( i = 0 ; i < mod->md3[lod]->numFrames ; i++, frame++) {
		frame->radius = LittleFloat( &frame->radius );
        for ( j = 0 ; j < 3 ; j++ ) {
            frame->bounds[0][j] = LittleFloat( &frame->bounds[0][j] );
            frame->bounds[1][j] = LittleFloat( &frame->bounds[1][j] );
			frame->localOrigin[j] = LittleFloat( &frame->localOrigin[j] );
        }
	}

	// swap all the tags
    tag = (md3Tag_t *) ( (byte *)mod->md3[lod] + mod->md3[lod]->ofsTags );
    for ( i = 0 ; i < mod->md3[lod]->numTags * mod->md3[lod]->numFrames ; i++, tag++) {
        for ( j = 0 ; j < 3 ; j++ ) {
			tag->origin[j] = LittleFloat( &tag->origin[j] );
			tag->axis[0][j] = LittleFloat( &tag->axis[0][j] );
			tag->axis[1][j] = LittleFloat( &tag->axis[1][j] );
			tag->axis[2][j] = LittleFloat( &tag->axis[2][j] );
        }
	}

	// swap all the surfaces
	surf = (md3Surface_t *) ( (byte *)mod->md3[lod] + mod->md3[lod]->ofsSurfaces );
	for ( i = 0 ; i < mod->md3[lod]->numSurfaces ; i++) {

        LL(surf->ident);
        LL(surf->flags);
        LL(surf->numFrames);
        LL(surf->numShaders);
        LL(surf->numTriangles);
        LL(surf->ofsTriangles);
        LL(surf->numVerts);
        LL(surf->ofsShaders);
        LL(surf->ofsSt);
        LL(surf->ofsXyzNormals);
        LL(surf->ofsEnd);

		if ( surf->numVerts > SHADER_MAX_VERTEXES ) {
			ri.Error (ERR_DROP, "R_LoadMD3: %s has more than %i verts on a surface (%i)",
				mod_name, SHADER_MAX_VERTEXES, surf->numVerts );
		}
		if ( surf->numTriangles*3 > SHADER_MAX_INDEXES ) {
			ri.Error (ERR_DROP, "R_LoadMD3: %s has more than %i triangles on a surface (%i)",
				mod_name, SHADER_MAX_INDEXES / 3, surf->numTriangles );
		}

		if ( (byte *)mod->md3[lod] + size - (byte *)surf < (int)sizeof( *surf ) || !memchr( surf->name, 0, sizeof( surf->name ) ) ||
			surf->ofsEnd <= 0 || surf->ofsEnd > (byte *)mod->md3[lod] + size - (byte *)surf ||
			surf->ofsShaders < 0 || surf->numShaders < 0 || surf->numShaders > ( surf->ofsEnd - surf->ofsShaders ) / (int)sizeof( md3Shader_t ) ) {
			ri.Printf( PRINT_WARNING, "R_LoadMD3: %s has a bad surface\n", mod_name );
			return qfalse;
		}

		// change to surface identifier
		surf->ident = SF_MD3;

		// lowercase the surface name so skin compares are faster
		Q_strlwr( surf->name );

		// strip off a trailing _1 or _2
		// this is a crutch for q3data being a mess
		j = strlen( surf->name );
		if ( j > 2 && surf->name[j-2] == '_' ) {
			surf->name[j-2] = 0;
		}

        // register the shaders
        shader = (md3Shader_t *) ( (byte *)surf + surf->ofsShaders );
        for ( j = 0 ; j < surf->numShaders ; j++, shader++ ) {
            shader_t	*sh;

            sh = R_FindShader( shader->name, LIGHTMAP_NONE, qtrue, qtrue, qtrue );
			if ( sh->defaultShader ) {
				shader->shaderIndex = 0;
			} else {
				shader->shaderIndex = sh->index;
			}
        }

		// swap all the triangles
		tri = (md3Triangle_t *) ( (byte *)surf + surf->ofsTriangles );
		for ( j = 0 ; j < surf->numTriangles ; j++, tri++ ) {
			LL(tri->indexes[0]);
			LL(tri->indexes[1]);
			LL(tri->indexes[2]);
		}

		// swap all the ST
        st = (md3St_t *) ( (byte *)surf + surf->ofsSt );
        for ( j = 0 ; j < surf->numVerts ; j++, st++ ) {
            st->st[0] = LittleFloat( &st->st[0] );
            st->st[1] = LittleFloat( &st->st[1] );
        }

		// swap all the XyzNormals
        xyz = (md3XyzNormal_t *) ( (byte *)surf + surf->ofsXyzNormals );
        for ( j = 0 ; j < surf->numVerts * surf->numFrames ; j++, xyz++ )
		{
            xyz->xyz[0] = LittleShort( xyz->xyz[0] );
            xyz->xyz[1] = LittleShort( xyz->xyz[1] );
            xyz->xyz[2] = LittleShort( xyz->xyz[2] );

            xyz->normal = LittleShort( xyz->normal );
        }


		// find the next surface
		surf = (md3Surface_t *)( (byte *)surf + surf->ofsEnd );
	}

	return qtrue;
}


/*
=================
R_LoadMD4
=================
*/
static qboolean R_LoadMD4( model_t *mod, void *buffer, int length, const char *mod_name ) {
	int					i, j, k;
	md4Header_t			*pinmodel, *md4;
    md4Frame_t			*frame;
	md4LOD_t			*lod;
	md4Surface_t		*surf;
	md4Triangle_t		*tri;
	md4Vertex_t			*v;
	int					version;
	int					size;
	shader_t			*sh;
	int					frameSize;

	pinmodel = (md4Header_t *)buffer;

	version = LittleLong (pinmodel->version);
	if (version != MD4_VERSION) {
		ri.Printf( PRINT_WARNING, "R_LoadMD4: %s has wrong version (%i should be %i)\n",
				 mod_name, version, MD4_VERSION);
		return qfalse;
	}

	mod->type = MOD_MD4;
	size = LittleLong(pinmodel->ofsEnd);
	if ( size < (int)sizeof( md4Header_t ) || size > length ) {
		ri.Printf( PRINT_WARNING, "R_LoadMD4: %s has a bad size\n", mod_name );
		return qfalse;
	}
	mod->dataSize += size;
	md4 = mod->md4 = ri.Hunk_Alloc( size );

	Com_Memcpy( md4, buffer, LittleLong(pinmodel->ofsEnd) );

    LL(md4->ident);
    LL(md4->version);
    LL(md4->numFrames);
    LL(md4->numBones);
    LL(md4->numLODs);
    LL(md4->ofsFrames);
    LL(md4->ofsLODs);
    LL(md4->ofsEnd);

	if ( md4->numFrames < 1 ) {
		ri.Printf( PRINT_WARNING, "R_LoadMD4: %s has no frames\n", mod_name );
		return qfalse;
	}

    // we don't need to swap tags in the renderer, they aren't used

	// swap all the frames
	frameSize = (int)( &((md4Frame_t *)0)->bones[ md4->numBones ] );
    for ( i = 0 ; i < md4->numFrames ; i++, frame++) {
	    frame = (md4Frame_t *) ( (byte *)md4 + md4->ofsFrames + i * frameSize );
		frame->radius = LittleFloat( &frame->radius );
        for ( j = 0 ; j < 3 ; j++ ) {
            frame->bounds[0][j] = LittleFloat( &frame->bounds[0][j] );
            frame->bounds[1][j] = LittleFloat( &frame->bounds[1][j] );
			frame->localOrigin[j] = LittleFloat( &frame->localOrigin[j] );
        }
		for ( j = 0 ; j < md4->numBones * sizeof( md4Bone_t ) / 4 ; j++ ) {
			((float *)frame->bones)[j] = LittleFloat( &((float *)frame->bones)[j] );
		}
	}

	// swap all the LOD's
	lod = (md4LOD_t *) ( (byte *)md4 + md4->ofsLODs );
	for ( i = 0 ; i < md4->numLODs ; i++ ) {

		// swap all the surfaces
		surf = (md4Surface_t *) ( (byte *)lod + lod->ofsSurfaces );
		for ( i = 0 ; i < lod->numSurfaces ; i++) {
			LL(surf->ident);
			LL(surf->numTriangles);
			LL(surf->ofsTriangles);
			LL(surf->numVerts);
			LL(surf->ofsVerts);
			LL(surf->ofsEnd);

			if ( surf->numVerts > SHADER_MAX_VERTEXES ) {
				ri.Error (ERR_DROP, "R_LoadMD3: %s has more than %i verts on a surface (%i)",
					mod_name, SHADER_MAX_VERTEXES, surf->numVerts );
			}
			if ( surf->numTriangles*3 > SHADER_MAX_INDEXES ) {
				ri.Error (ERR_DROP, "R_LoadMD3: %s has more than %i triangles on a surface (%i)",
					mod_name, SHADER_MAX_INDEXES / 3, surf->numTriangles );
			}

			// register the shaders
			sh = R_FindShader( surf->shader, LIGHTMAP_NONE, qtrue, qtrue, qtrue );
			if ( sh->defaultShader ) {
				surf->shaderIndex = 0;
			} else {
				surf->shaderIndex = sh->index;
			}

			// swap all the triangles
			tri = (md4Triangle_t *) ( (byte *)surf + surf->ofsTriangles );
			for ( j = 0 ; j < surf->numTriangles ; j++, tri++ ) {
				LL(tri->indexes[0]);
				LL(tri->indexes[1]);
				LL(tri->indexes[2]);
			}

			// swap all the vertexes
			// FIXME
			// This makes TFC's skeletons work.  Shouldn't be necessary anymore, but left
			// in for reference.
			//v = (md4Vertex_t *) ( (byte *)surf + surf->ofsVerts + 12);
			v = (md4Vertex_t *) ( (byte *)surf + surf->ofsVerts);
			for ( j = 0 ; j < surf->numVerts ; j++ ) {
				v->normal[0] = LittleFloat( &v->normal[0] );
				v->normal[1] = LittleFloat( &v->normal[1] );
				v->normal[2] = LittleFloat( &v->normal[2] );

				v->texCoords[0] = LittleFloat( &v->texCoords[0] );
				v->texCoords[1] = LittleFloat( &v->texCoords[1] );

				v->numWeights = LittleLong( v->numWeights );

				for ( k = 0 ; k < v->numWeights ; k++ ) {
					v->weights[k].boneIndex = LittleLong( v->weights[k].boneIndex );
					v->weights[k].boneWeight = LittleFloat( &v->weights[k].boneWeight );
				   v->weights[k].offset[0] = LittleFloat( &v->weights[k].offset[0] );
				   v->weights[k].offset[1] = LittleFloat( &v->weights[k].offset[1] );
				   v->weights[k].offset[2] = LittleFloat( &v->weights[k].offset[2] );
				}
				// FIXME
				// This makes TFC's skeletons work.  Shouldn't be necessary anymore, but left
				// in for reference.
				//v = (md4Vertex_t *)( ( byte * )&v->weights[v->numWeights] + 12 );
				v = (md4Vertex_t *)( ( byte * )&v->weights[v->numWeights]);
			}

			// find the next surface
			surf = (md4Surface_t *)( (byte *)surf + surf->ofsEnd );
		}

		// find the next LOD
		lod = (md4LOD_t *)( (byte *)lod + lod->ofsEnd );
	}

	return qtrue;
}


//=============================================================================

/*
** RE_BeginRegistration
*/
void RE_BeginRegistration( glconfig_t *glconfigOut ) {
	int		i;
	model_t	*mod;

	R_SyncRenderThread();
#ifdef ALICE_VITA
	R_ClearModelHints();
#endif

	for ( i = 1; i < tr.numModels; i++ ) {
		mod = &tr.models[ i ];
		if ( mod->name[ 0 ] && mod->type != MOD_TIKI ) {
			R_FreeModel( mod );
		}
	}

	ri.StaticClear();

	Com_Memcpy( glconfigOut, &glConfig, sizeof( glConfig ) );

	r_sequencenumber++;
	r_registration_active = qtrue;

	tr.viewCluster = -1;		// force markleafs to regenerate
	R_ClearFlares();
	RE_ClearScene();
	R_SetupShaders();
	R_InitLensFlare();

	tr.registered = qtrue;

	GLimp_Suspend();
}

/*
=============
RE_EndRegistration

Touch all images to make sure they are resident
=============
*/
void RE_EndRegistration( void ) {
	int		i;
	model_t	*mod;

	r_registration_active = qfalse;
	R_SyncRenderThread();
#ifndef ALICE_VITA
	// The PC driver can page textures in on first use. Vita keeps the
	// uploaded pages resident. Drawing the contact sheet during a load
	// would enqueue even the previous map's images just before freeing them.
	RB_ShowImages( qtrue );
#endif

	for ( i = 1; i < tr.numModels; i++ ) {
		mod = &tr.models[ i ];
		if ( mod->name[ 0 ] && mod->r_sequence != r_sequencenumber && mod->r_sequence != -1 ) {
			R_FreeModel( mod );
		}
	}

	R_FreeUnusedImages();
#ifdef ALICE_VITA
	// Load pixels only, once the previous map's images are gone. Keep all
	// model, shader and TIKI registrations in their original gameplay order.
	// These explicit map stages use mipmaps, picmip, no force32bit and REPEAT.
	if ( tr.world && !Q_stricmp( tr.world->name, "maps/qlair.bsp" ) ) {
		static const char *const names[] = {
			"textures/special/rsmoke_02.tga", // rsmoke2 through rsmoke4
			"textures/special/rsmoke_03.tga",
			"textures/special/rsmoke_04.tga",
			"textures/decals/ice_splotch.tga", // boojum_impact_decal
			"models/fx/icewall/skin01.tga"     // powerups/iceblock2
		};
		// At the image limit R_CreateImage fails even if there are holes.
		// Leave room for later requests or use ordinary on-demand loading.
		const int count = (int)( sizeof( names ) / sizeof( names[0] ) );
		if ( tr.numImages < MAX_DRAWIMAGES - count ) {
			for ( i = 0; i < count; ++i )
				R_FindImageFile( names[i], qtrue, qtrue, qfalse, GL_REPEAT );
		}
	}
#endif
	GLimp_Suspend();
}

//=============================================================================

/*
===============
R_ModelInit
===============
*/
void R_ModelInit( void ) {
	model_t		*mod;
#ifdef ALICE_VITA
	R_ClearModelHints();
#endif

	// leave a space for NULL model
	tr.numModels = 0;

	mod = R_AllocModel();
	strcpy( mod->name, "** BAD MODEL **" );
	mod->type = MOD_BAD;
}


/*
================
R_Modellist_f
================
*/
void R_Modellist_f( void ) {
	int		i, j;
	model_t	*mod;
	int		total;
	int		lods;

	total = 0;
	for ( i = 1 ; i < tr.numModels; i++ ) {
		mod = &tr.models[ i ];
		lods = 1;
		for ( j = 1 ; j < MD3_MAX_LODS ; j++ ) {
			if ( mod->md3[j] && mod->md3[j] != mod->md3[j-1] ) {
				lods++;
			}
		}
		ri.Printf( PRINT_ALL, "%8i : (%i) %s\n",mod->dataSize, lods, mod->name );
		total += mod->dataSize;
	}
	ri.Printf( PRINT_ALL, "%8i : Total models\n", total );

#if	0		// not working right with new hunk
	if ( tr.world ) {
		ri.Printf( PRINT_ALL, "\n%8i : %s\n", tr.world->dataSize, tr.world->name );
	}
#endif
}


//=============================================================================


/*
================
R_GetTag
================
*/
static md3Tag_t *R_GetTag( md3Header_t *mod, int frame, const char *tagName ) {
	md3Tag_t		*tag;
	int				i;

	if ( frame >= mod->numFrames ) {
		// it is possible to have a bad frame while changing models, so don't error
		frame = mod->numFrames - 1;
	}

	tag = (md3Tag_t *)((byte *)mod + mod->ofsTags) + frame * mod->numTags;
	for ( i = 0 ; i < mod->numTags ; i++, tag++ ) {
		if ( !strcmp( tag->name, tagName ) ) {
			return tag;	// found it
		}
	}

	return NULL;
}

/*
================
R_LerpTag
================
*/
void R_LerpTag( orientation_t *tag, qhandle_t handle, int startFrame, int endFrame,
					 float frac, const char *tagName ) {
	md3Tag_t	*start, *end;
	int		i;
	float		frontLerp, backLerp;
	model_t		*model;

	model = R_GetModelByHandle( handle );
	if ( !model->md3[0] ) {
		AxisClear( tag->axis );
		VectorClear( tag->origin );
		return;
	}

	start = R_GetTag( model->md3[0], startFrame, tagName );
	end = R_GetTag( model->md3[0], endFrame, tagName );
	if ( !start || !end ) {
		AxisClear( tag->axis );
		VectorClear( tag->origin );
		return;
	}

	frontLerp = frac;
	backLerp = 1.0f - frac;

	for ( i = 0 ; i < 3 ; i++ ) {
		tag->origin[i] = start->origin[i] * backLerp +  end->origin[i] * frontLerp;
		tag->axis[0][i] = start->axis[0][i] * backLerp +  end->axis[0][i] * frontLerp;
		tag->axis[1][i] = start->axis[1][i] * backLerp +  end->axis[1][i] * frontLerp;
		tag->axis[2][i] = start->axis[2][i] * backLerp +  end->axis[2][i] * frontLerp;
	}
	VectorNormalize( tag->axis[0] );
	VectorNormalize( tag->axis[1] );
	VectorNormalize( tag->axis[2] );
}


/*
====================
R_ModelBounds
====================
*/
void R_ModelBounds( qhandle_t handle, vec3_t mins, vec3_t maxs ) {
	model_t		*model;
	md3Header_t	*header;
	md3Frame_t	*frame;

	model = R_GetModelByHandle( handle );

	if ( model->bmodel ) {
		VectorCopy( model->bmodel->bounds[0], mins );
		VectorCopy( model->bmodel->bounds[1], maxs );
		return;
	}

	if ( model->type == MOD_TIKI ) {
		ri.TIKI_CalculateBounds( model->tikiHandle, 1.0f, mins, maxs );
		return;
	}

	if ( model->type == MOD_SPRITE ) {
		float	w, h;

		w = model->sprite->scale * model->sprite->width * 0.5;
		h = model->sprite->height * model->sprite->scale * 0.5;
		mins[0] = -w;
		mins[1] = -h;
		mins[2] = 0;
		maxs[0] = w;
		maxs[1] = h;
		maxs[2] = 0;
		return;
	}

	if ( !model->md3[0] ) {
		VectorClear( mins );
		VectorClear( maxs );
		return;
	}

	header = model->md3[0];

	frame = (md3Frame_t *)( (byte *)header + header->ofsFrames );

	VectorCopy( frame->bounds[0], mins );
	VectorCopy( frame->bounds[1], maxs );
}


float R_ModelRadius( qhandle_t handle ) {
	model_t		*model;
	md3Header_t	*header;
	md3Frame_t	*frame;
	vec3_t		bounds[2];
	float		maxRadius;
	int			i;

	model = R_GetModelByHandle( handle );

	if ( model->bmodel ) {
		VectorCopy( model->bmodel->bounds[0], bounds[0] );
		VectorCopy( model->bmodel->bounds[1], bounds[1] );
	} else if ( model->type == MOD_TIKI ) {
		return ri.TIKI_GlobalRadius( model->tikiHandle );
	} else if ( model->type == MOD_SPRITE ) {
		float	w, h;

		w = model->sprite->width * model->sprite->scale * 0.5;
		h = model->sprite->height * model->sprite->scale * 0.5;
		if ( w > h ) {
			return w;
		}
		return h;
	} else if ( model->md3[0] ) {
		header = model->md3[0];

		frame = (md3Frame_t *)( (byte *)header + header->ofsFrames );

		VectorCopy( frame->bounds[0], bounds[0] );
		VectorCopy( frame->bounds[1], bounds[1] );
	} else {
		return 0;
	}

	maxRadius = 0;
	for ( i = 0 ; i < 8 ; i++ ) {
		vec3_t	tmpVec;
		float	radius;

		tmpVec[0] = bounds[i&1][0];
		tmpVec[1] = bounds[( i & 2 ) != 0][1];
		tmpVec[2] = bounds[( i & 4 ) != 0][2];
		radius = VectorLength( tmpVec );
		if ( radius > maxRadius ) {
			maxRadius = radius;
		}
	}

	return maxRadius;
}

int TIKI_GetHandle( qhandle_t handle ) {
	model_t		*model;

	model = R_GetModelByHandle( handle );
	if ( !model ) {
		return -1;
	}
	if ( model->type == MOD_TIKI ) {
		return model->tikiHandle;
	}
	return -1;
}


static qhandle_t R_RegisteredModel( const char *name ) {
#ifdef ALICE_VITA
	unsigned short *slot = r_registration_active ? NULL : R_ModelHints( name );
	int hint = slot ? R_ModelHint( slot, name ) : 0;
#ifndef ALICE_VITA_VERIFY_MODEL_HINTS
	if ( hint ) return hint;
#endif
#endif
	int h;
	for ( h = 1; h < tr.numModels; ++h )
		if ( !Q_stricmp( tr.models[h].name, name ) ) break;
#ifdef ALICE_VITA
#ifdef ALICE_VITA_VERIFY_MODEL_HINTS
	if ( slot ) {
		static unsigned queries, hits, skipped;
		if ( hint && hint != h )
			ri.Error( ERR_DROP, "Model hint mismatch %s %d != %d", name, hint, h );
		if ( hint ) {
			++hits;
			skipped += h - 1;
		}
		if ( !( ++queries & 1023u ) )
			ri.Printf( PRINT_ALL, "MODEL PROOF: queries=%u hits=%u skipped=%u\n", queries, hits, skipped );
	}
#endif
	if ( slot && !hint && h < tr.numModels ) {
		slot[1] = slot[0];
		slot[0] = h;
	}
#endif
	return h < tr.numModels ? h : 0;
}

/*
====================
RE_RegisterModel

Loads in a model for the given name

Zero will be returned if the model fails to load.
An entry will be retained for failed models as an
optimization to prevent disk rescanning if they are
asked for again.
====================
*/
qhandle_t RE_RegisterModel( const char *name ) {
	model_t		*mod;
	unsigned	*buf;
	int			length;
	int			lod;
	int			ident;
	qboolean	loaded;
	qhandle_t	hModel;
	int			numLoaded;
	char		*ext;
	dtiki_t		*tiki;
	dtikisurface_t	*surf;
	int			i, j;
	qboolean	mipmap, picmip;
	shader_t	*sh;

	if ( !name || !name[0] ) {
		ri.Printf( PRINT_ALL, "RE_RegisterModel: NULL name\n" );
		return 0;
	}

	if ( strlen( name ) >= MAX_QPATH ) {
		Com_Printf( "Model name exceeds MAX_QPATH\n" );
		return 0;
	}

	//
	// search the currently loaded models
	//
	hModel = R_RegisteredModel( name );
	if ( hModel ) {
		mod = &tr.models[hModel];
		if ( r_registration_active && mod->r_sequence != r_sequencenumber ) {
			R_CacheModel( mod );
		}
		if ( mod->type == MOD_BAD ) {
			return 0;
		}
		return hModel;
	}

	// allocate a new model_t

	if ( ( mod = R_AllocModel() ) == NULL ) {
		ri.Printf( PRINT_WARNING, "RE_RegisterModel: R_AllocModel() failed for '%s'\n", name);
		return 0;
	}

	// only set the name after the model has been successfully loaded
	Q_strncpyz( mod->name, name, sizeof( mod->name ) );


	// make sure the render thread is stopped
	R_SyncRenderThread();

	hModel = mod->index;
	mod->r_sequence = r_sequencenumber;

	ext = strrchr( name, '.' );
	if ( ext && ++ext ) {
		if ( !Q_stricmp( ext, "spr" ) ) {
			mod->sprite = SPR_RegisterSprite( name );
			strcpy( mod->name, name );
			if ( !mod->sprite ) {
				goto fail;
			}
			mod->dataSize = 0;
			mod->type = MOD_SPRITE;
			GLimp_Suspend();
			return hModel;
		}

		if ( !Q_stricmp( ext, "tik" ) ) {
			mod->tikiHandle = ri.TIKI_RegisterTiki( name );
			strcpy( mod->name, name );
			if ( mod->tikiHandle < 0 ) {
				goto fail;
			}

			tiki = ri.TIKI_GetTiki( mod->tikiHandle );
			if ( tiki ) {
				for ( i = 0; i < tiki->num_surfaces; i++ ) {
					surf = ( dtikisurface_t * )( ( byte * )tiki + tiki->ofs_surfaces ) + i;
					for ( j = 0; j < surf->numskins; j++ ) {
						if ( !surf->shader[ j ][ 0 ] ) {
							surf->hShader[ j ] = 0;
						} else {
							mipmap = qtrue;
							if ( surf->flags & MDL_SURFACE_NOMIPMAPS ) {
								mipmap = qfalse;
							}
							picmip = qtrue;
							if ( surf->flags & MDL_SURFACE_NOPICMIP ) {
								picmip = qfalse;
							}
							sh = R_FindShader( surf->shader[ j ], LIGHTMAP_NONE, mipmap, picmip, qtrue );
							surf->hShader[ j ] = sh->index;
						}
					}
				}
			}

			mod->type = MOD_TIKI;
			mod->dataSize = 0;
			GLimp_Suspend();
			return hModel;
		}
	}

	mod->numLods = 0;

	//
	// load the files
	//
	numLoaded = 0;

	for ( lod = MD3_MAX_LODS - 1 ; lod >= 0 ; lod-- ) {
		char filename[1024];

		strcpy( filename, name );

		if ( lod != 0 ) {
			char namebuf[80];

			if ( strrchr( filename, '.' ) ) {
				*strrchr( filename, '.' ) = 0;
			}
			sprintf( namebuf, "_%d.md3", lod );
			strcat( filename, namebuf );
		}

		length = ri.FS_ReadFile( filename, (void **)&buf );
		if ( !buf ) {
			continue;
		}

		loadmodel = mod;

		ident = LittleLong(*(unsigned *)buf);
		if ( ident == MD4_IDENT ) {
			loaded = R_LoadMD4( mod, buf, length, name );
			lod = MD3_MAX_LODS;
		} else {
			if ( ident != MD3_IDENT ) {
				ri.Printf (PRINT_WARNING,"RE_RegisterModel: unknown fileid for %s\n", name);
				goto fail;
			}

			loaded = R_LoadMD3( mod, lod, buf, length, name );
		}

		ri.FS_FreeFile (buf);

		if ( !loaded ) {
			if ( lod == 0 ) {
				goto fail;
			} else {
				break;
			}
		} else {
			mod->numLods++;
			numLoaded++;
			// if we have a valid model and are biased
			// so that we won't see any higher detail ones,
			// stop loading them
			if ( lod <= r_lodbias->integer ) {
				break;
			}
		}
	}

	if ( numLoaded ) {
		// duplicate into higher lod spots that weren't
		// loaded, in case the user changes r_lodbias on the fly
		for ( lod-- ; lod >= 0 ; lod-- ) {
			mod->numLods++;
			mod->md3[lod] = mod->md3[lod+1];
		}

		GLimp_Suspend();
		return mod->index;
	}
#ifdef _DEBUG
	else {
		ri.Printf (PRINT_WARNING,"RE_RegisterModel: couldn't load %s\n", name);
	}
#endif

fail:
	// we still keep the model_t around, so if the model name is asked for
	// again, we won't bother scanning the filesystem
	mod->type = MOD_BAD;
	GLimp_Suspend();
	return 0;
}

void TIKI_FlushAll( void ) {
	int		i;
	model_t	*mod;
	char	name[ 128 ];

	for ( i = 1; i < tr.numModels; i++ ) {
		mod = &tr.models[ i ];
		if ( mod->name[ 0 ] && mod->type == MOD_TIKI ) {
			strcpy( name, mod->name );
			R_FreeModel( mod );
			RE_RegisterModel( name );
		}
	}
}
