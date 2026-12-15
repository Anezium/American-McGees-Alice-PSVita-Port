#include "tr_local.h"
#ifdef ALICE_VITA
#include "../qcommon/vita_lens.h"
#endif

class lens_flare {
public:
	struct flare_s {
		float     size;
		float     dist;
		shader_t *shader;
		float     alpha;
	};

	static const int max_flares = 20;

	float     dot_min;
	float     fullscale;
	int       num_flares;
	flare_s   flares[max_flares];
	shader_t *fullscreen;
	int       fullfade;
	int       blend_active;
	vec3_t    trace_end;
	vec3_t    flare_origin;
	vec3_t    color;
	float     intensity;
	float     screen_x;
	float     screen_y;
	float     view_dot;
	int       blend_time;
	float     blend_alpha;
	bool      in_portal_sky;
	qboolean  loaded;
#ifdef ALICE_VITA
	// Shared only by the lens and corona of one light in one view.
	int       ray;
#endif

	lens_flare() {
		VectorSet( color, 1, 1, 1 );
		intensity = 1;
	}

	virtual ~lens_flare() {}

	void SetColor( const vec3_t c ) { VectorCopy( c, color ); }
	void SetVect( const vec3_t vect );
	void InPortalSky( void );
	void NotInPortalSky( void );
	bool CheckRange( void );
	bool CheckRay( void );
	bool ScreenCalc( void );
	void ScreenBlend( void );

	virtual void Try( void );
	virtual void Init( const char *which );
};

const int lens_flare::max_flares;

class dlight_lens_flare : public lens_flare {
public:
	shader_t *corona;

	virtual void Try( void );
	virtual void Init( const char *which ) {
		lens_flare::Init( which );
		corona = R_FindShader( "textures/sprites/corona", LIGHTMAP_NONE, qfalse, qfalse, qfalse );
	}
};

lens_flare        lens;
lens_flare        torches;
dlight_lens_flare dlights;

static vec3_t sunflare_position;
static bool   sunflare_active;

void lens_flare::SetVect( const vec3_t vect ) {
	if ( in_portal_sky ) {
		vec3_t offset, rot_offset;

		VectorSubtract( vect, tr.refdef.sky_origin, offset );
		VectorRotate( offset, tr.refdef.sky_axis, rot_offset );
		VectorAdd( tr.refdef.vieworg, rot_offset, flare_origin );
		VectorNormalize( offset );
		VectorMA( tr.refdef.vieworg, 16384.0, offset, trace_end );
	} else {
		VectorCopy( vect, flare_origin );
		VectorCopy( vect, trace_end );
	}
}

void lens_flare::InPortalSky( void ) {
	in_portal_sky = true;
}

void lens_flare::NotInPortalSky( void ) {
	in_portal_sky = false;
}

#ifdef ALICE_VITA
static void VitaRecordFlareQuad( shader_t *shader, float r, float g, float b, float a,
                                 float x0, float y0, float x1, float y1, qboolean textured ) {
	backEndData_t *data = backEndData[tr.smpFrame];
	if ( data->numLensQuads >= VITA_MAX_LENS_QUADS ) {
		return;
	}
	vitaLensQuad_t *q = &data->lensQuads[data->numLensQuads++];
	q->shader = shader;
	q->rgba[0] = r;
	q->rgba[1] = g;
	q->rgba[2] = b;
	q->rgba[3] = a;
	q->x0 = x0;
	q->y0 = y0;
	q->x1 = x1;
	q->y1 = y1;
	q->textured = textured;
}

static bool s_vitaPrepFlares;
static const viewParms_t *s_vitaFlareView;
static const trRefdef_t *s_vitaFlareRefdef;
#endif

bool lens_flare::CheckRange( void ) {
	vec3_t diff;
#ifdef ALICE_VITA
	const viewParms_t *vp = s_vitaPrepFlares ? s_vitaFlareView : &backEnd.viewParms;
#else
	const viewParms_t *vp = &backEnd.viewParms;
#endif

	VectorSubtract( flare_origin, vp->or.origin, diff );
	VectorNormalizeFast( diff );
	view_dot = DotProduct( vp->or.axis[0], diff );

	return view_dot > dot_min;
}

bool lens_flare::CheckRay( void ) {
	trace_t trace;
	int clip = CLIP_ENTITIES;
#ifdef ALICE_VITA
	if ( !in_portal_sky ) clip = VITA_CLIP_LENS;
	const viewParms_t *vp = s_vitaPrepFlares ? s_vitaFlareView : &backEnd.viewParms;
#else
	const viewParms_t *vp = &backEnd.viewParms;
#endif

	ri.GetSharedHandle()->clientTrace( &trace, vp->or.origin, NULL, NULL, trace_end, -1, CONTENTS_SOLID | CONTENTS_PLAYERCLIP | CONTENTS_BODY, qfalse, clip, "lens_flare::CheckRay" );

	if ( trace.contents & CONTENTS_BODY ) {
		return false;
	}

	if ( in_portal_sky ) {
		return ( (byte)trace.surfaceFlags & SURF_SKY ) ? true : false;
	}

	return trace.fraction == 1.0f;
}

bool lens_flare::ScreenCalc( void ) {
	int    i, j;
	bool   onscreen;
	vec4_t point;
	vec4_t eye;
	vec4_t clip;
	float *projectionMatrix;

	onscreen = true;
	projectionMatrix = tr.viewParms.projectionMatrix;

	VectorCopy( flare_origin, point );
	point[3] = 1;

	eye[0] = eye[1] = eye[2] = eye[3] = 0;
	for ( i = 0; i < 4; i++ ) {
		for ( j = 0; j < 4; j++ ) {
			eye[i] += point[j] * tr.or.modelMatrix[i + j * 4];
		}
	}

	clip[0] = clip[1] = clip[2] = clip[3] = 0;
	for ( i = 0; i < 4; i++ ) {
		for ( j = 0; j < 4; j++ ) {
			clip[i] += eye[j] * projectionMatrix[i + j * 4];
		}
	}

	if ( clip[0] >= clip[3] || clip[0] <= -clip[3] ) {
		onscreen = false;
	}
	if ( clip[1] >= clip[3] || clip[1] <= -clip[3] ) {
		onscreen = false;
	}
	if ( clip[2] >= clip[3] || clip[2] <= -clip[3] ) {
		onscreen = false;
	}

	screen_x = clip[0] / clip[3];
	screen_y = clip[1] / clip[3];

	return onscreen;
}

void lens_flare::Try( void ) {
	vec2_t   diff;
	float    alpha;
	vec2_t   point;
	float    sizex;
	int      i;
	flare_s *f;

#ifdef ALICE_VITA
	ray = -1;
#endif
	if ( !ScreenCalc() ) {
		return;
	}

	if ( !CheckRange() ) {
		return;
	}

#ifdef ALICE_VITA
	ray = CheckRay();
	if ( !ray ) {
#else
	if ( !CheckRay() ) {
#endif
		return;
	}

	diff[0] = screen_x * -2.0;
	diff[1] = screen_y * -2.0;
	alpha = ( view_dot - dot_min ) / ( 1 - dot_min );

	for ( i = 0; i < num_flares; i++ ) {
		f = &flares[i];
		point[0] = f->dist * diff[0] + screen_x;
		point[1] = f->dist * diff[1] + screen_y;
#ifdef ALICE_VITA
		const viewParms_t *vp = s_vitaPrepFlares ? s_vitaFlareView : &backEnd.viewParms;
		sizex = f->size * vp->viewportHeight * 4 / ( vp->viewportWidth * 3.0f );
		if ( s_vitaPrepFlares ) {
			VitaRecordFlareQuad( f->shader, color[0], color[1], color[2], intensity * alpha * f->alpha,
			                     point[0] - sizex, point[1] - f->size, sizex + point[0], f->size + point[1], qtrue );
			continue;
		}
#else
		sizex = f->size * backEnd.viewParms.viewportHeight * 4 / ( backEnd.viewParms.viewportWidth * 3.0f );
#endif

		RB_Color4f( color[0], color[1], color[2], intensity * alpha * f->alpha );
		RB_StreamBegin( f->shader, 0 );

		RB_Texcoord2f( 0, 0 );
		RB_Vertex2f( point[0] - sizex, f->size + point[1] );
		RB_Texcoord2f( 1, 0 );
		RB_Vertex2f( sizex + point[0], f->size + point[1] );
		RB_Texcoord2f( 0, 1 );
		RB_Vertex2f( point[0] - sizex, point[1] - f->size );
		RB_Texcoord2f( 1, 1 );
		RB_Vertex2f( sizex + point[0], point[1] - f->size );

		RB_StreamEnd();
	}

#ifdef ALICE_VITA
	blend_time = s_vitaPrepFlares ? s_vitaFlareRefdef->time : backEnd.refdef.time;
#else
	blend_time = backEnd.refdef.time;
#endif
	blend_active = 1;
	alpha *= alpha;
	alpha *= alpha;
	blend_alpha = alpha * fullscale;
}

void dlight_lens_flare::Try( void ) {
	float size;
	float sizex;

	size = r_lightcoronasize->value;
#ifdef ALICE_VITA
	const viewParms_t *vp = s_vitaPrepFlares ? s_vitaFlareView : &backEnd.viewParms;
	sizex = size * vp->viewportHeight * 4 / ( vp->viewportWidth * 3.0f );
#else
	sizex = size * backEnd.viewParms.viewportHeight * 4 / ( backEnd.viewParms.viewportWidth * 3.0f );
#endif

	lens_flare::Try();

#ifdef ALICE_VITA
	// A corona can extend beyond the screen even if its center failed
	// ScreenCalc. Preserve that case and only avoid redundant traces.
	CheckRange();
	if ( view_dot <= 0 || !( ray < 0 ? CheckRay() : ray ) ) {
		return;
	}
	if ( s_vitaPrepFlares ) {
		VitaRecordFlareQuad( corona, color[0], color[1], color[2], intensity,
		                     screen_x - sizex, screen_y - size, screen_x + sizex, screen_y + size, qtrue );
		return;
	}
#else
	if ( !CheckRay() ) {
		return;
	}

	CheckRange();
	if ( view_dot <= 0 ) {
		return;
	}
#endif

	RB_Color4f( color[0], color[1], color[2], intensity );
	RB_StreamBegin( corona, 0 );

	RB_Texcoord2f( 0, 0 );
	RB_Vertex2f( screen_x - sizex, screen_y + size );
	RB_Texcoord2f( 1, 0 );
	RB_Vertex2f( screen_x + sizex, screen_y + size );
	RB_Texcoord2f( 0, 1 );
	RB_Vertex2f( screen_x - sizex, screen_y - size );
	RB_Texcoord2f( 1, 1 );
	RB_Vertex2f( screen_x + sizex, screen_y - size );

	RB_StreamEnd();
}

void lens_flare::ScreenBlend( void ) {
	float alpha;
	int   time;

	if ( !fullscreen || !blend_active ) {
		return;
	}

#ifdef ALICE_VITA
	time = ( s_vitaPrepFlares ? s_vitaFlareRefdef->time : backEnd.refdef.time ) - blend_time;
#else
	time = backEnd.refdef.time - blend_time;
#endif
	if ( time > fullfade ) {
		blend_active = 0;
		return;
	}

	alpha = (float)( fullfade - time ) / fullfade;
	alpha *= blend_alpha;
	if ( alpha <= 0.0001f ) {
		blend_active = 0;
		return;
	}

#ifdef ALICE_VITA
	if ( s_vitaPrepFlares ) {
		VitaRecordFlareQuad( fullscreen, 1, 1, 1, alpha, -1, -1, 1, 1, qfalse );
		return;
	}
#endif

	RB_Color4f( 1, 1, 1, alpha );
	RB_StreamBegin( fullscreen, 0 );
	RB_Vertex2f( -1, -1 );
	RB_Vertex2f( 1, -1 );
	RB_Vertex2f( -1, 1 );
	RB_Vertex2f( 1, 1 );
	RB_StreamEnd();
}

class tmpRiFile {
private:
	bool  m_exists;
	void *buf;

public:
	tmpRiFile() {
		buf = NULL;
		m_exists = false;
	}
	~tmpRiFile() { close(); }

	int open( const char *name, void **where ) {
		int len;

		close();
		len = ri.FS_ReadFile( name, where );
		if ( len + 1 ) {
			m_exists = true;
			buf = *where;
		}
		return len;
	}
	bool exists( void ) { return m_exists; }
	void close( void ) {
		if ( m_exists ) {
			ri.FS_FreeFile( buf );
			m_exists = false;
		}
	}
};

void lens_flare::Init( const char *which ) {
	tmpRiFile theFile;
	char     *file;
	char     *token;

	loaded = qfalse;
	theFile.open( "scripts/lensflare2.txt", (void **)&file );
	if ( !theFile.exists() ) {
		ri.Printf( PRINT_WARNING, "WARNING: Could not open lens flare info file!\n" );
		return;
	}

	for ( token = COM_ParseExt( &file, qtrue ); token; token = COM_ParseExt( &file, qtrue ) ) {
		if ( !file ) {
			ri.Printf( PRINT_WARNING, "WARNING: could not find begin for section '%s' in lensflares\n", which );
			return;
		}

		if ( !Q_stricmp( token, "begin" ) ) {
			token = COM_ParseExt( &file, qfalse );
			if ( !Q_stricmp( token, which ) ) {
				break;
			}
		}
	}

	dot_min = 0.8f;
	fullscale = 0.7f;
	num_flares = 0;
	fullscreen = NULL;
	loaded = qtrue;
	fullfade = 0;
	blend_active = 0;

	for ( token = COM_ParseExt( &file, qtrue ); token; token = COM_ParseExt( &file, qtrue ) ) {
		if ( !file ) {
			ri.Printf( PRINT_WARNING, "WARNING: could not find end for section '%s' in lensflares\n", which );
			break;
		}

		if ( !Q_stricmp( token, "dot_min" ) ) {
			token = COM_ParseExt( &file, qfalse );
			if ( !token[0] ) {
				ri.Printf( PRINT_WARNING, "WARNING: invalid dot_min in lensflares\n" );
				continue;
			}
			dot_min = atof( token );
		} else if ( !Q_stricmp( token, "flare" ) ) {
			flares[num_flares].alpha = 1;

			token = COM_ParseExt( &file, qfalse );
			if ( !token[0] ) {
				ri.Printf( PRINT_WARNING, "WARNING: no flare arg 1 for flare '%d' in lensflares\n", num_flares );
				continue;
			}
			flares[num_flares].size = atof( token );

			token = COM_ParseExt( &file, qfalse );
			if ( !token[0] ) {
				ri.Printf( PRINT_WARNING, "WARNING: no flare arg 2 for flare '%d' in lensflares\n", num_flares );
				continue;
			}
			flares[num_flares].dist = atof( token );

			token = COM_ParseExt( &file, qfalse );
			if ( !token[0] ) {
				ri.Printf( PRINT_WARNING, "WARNING: no flare arg 3 for flare '%d' in lensflares\n", num_flares );
				continue;
			}
			flares[num_flares].shader = R_FindShader( token, LIGHTMAP_NONE, qfalse, qfalse, qfalse );

			token = COM_ParseExt( &file, qfalse );
			if ( token[0] ) {
				flares[num_flares].alpha = atof( token );
			}

			num_flares++;
		} else if ( !Q_stricmp( token, "fullscale" ) ) {
			token = COM_ParseExt( &file, qfalse );
			if ( !token[0] ) {
				ri.Printf( PRINT_WARNING, "WARNING: no arg for fullscale, assuming default (in lensflares)\n" );
				continue;
			}
			fullscale = atof( token );
		} else if ( !Q_stricmp( token, "fullscreen" ) ) {
			token = COM_ParseExt( &file, qfalse );
			if ( !token[0] ) {
				ri.Printf( PRINT_WARNING, "WARNING: no arg for fullsreen in lensflares\n" );
				continue;
			}
			fullscreen = R_FindShader( token, LIGHTMAP_NONE, qfalse, qfalse, qfalse );
		} else if ( !Q_stricmp( token, "fullfade" ) ) {
			token = COM_ParseExt( &file, qfalse );
			if ( !token[0] ) {
				ri.Printf( PRINT_WARNING, "WARNING: no arg for fullfade in lensflares\n" );
				continue;
			}
			fullfade = atoi( token );
		} else if ( !Q_stricmp( token, "end" ) ) {
			break;
		}
	}

	if ( !num_flares ) {
		ri.Printf( PRINT_WARNING, "WARNING: no lensflares defined!\n" );
	}

	if ( !fullscreen && !Q_stricmp( "sun", which ) ) {
		ri.Printf( PRINT_WARNING, "WARNING: no full screen blend shader!\n" );
	}

	blend_time = backEnd.refdef.time - fullfade;
}

void R_DrawLensFlares( void ) {
	int i;

	if ( !lens.num_flares || tr.skyRendering || !lens.loaded ) {
		return;
	}

	R_RotateForViewer();

	if ( r_place_sunflare->integer ) {
		trace_t trace;
		vec3_t  flare;

		VectorMA( backEnd.viewParms.or.origin, 16384.0, backEnd.viewParms.or.axis[0], flare );
		ri.CM_BoxTrace( &trace, backEnd.viewParms.or.origin, flare, NULL, NULL, 0, CONTENTS_SOLID, qfalse );
		VectorMA( trace.endpos, -0.01, backEnd.viewParms.or.axis[0], flare );
		ri.Cvar_Set( "r_sunflare", va( "%f %f %f", flare[0], flare[1], flare[2] ) );
	}

	qglPushMatrix();
	qglLoadIdentity();
	qglMatrixMode( GL_PROJECTION );
	qglPushMatrix();
	qglLoadIdentity();
	qglOrtho( -1, 1, -1, 1, -99999, 99999 );

	if ( Q_stricmp( r_sunflare->string, "0" ) ) {
		vec3_t sunFlare;

		lens.in_portal_sky = r_sunflare_inportalsky->integer != 0;
		VectorFromString( r_sunflare->string, sunFlare );
		lens.SetVect( sunFlare );
		lens.Try();
	} else if ( sunflare_active ) {
		lens.SetVect( sunflare_position );
		lens.Try();
	}

	tess.noFarplaneFog = 1;

	for ( i = 0; i < backEnd.refdef.num_entities; i++ ) {
		int portal;

		if ( tr.skyRendering ) {
			portal = backEnd.refdef.entities[i].e.renderfx & RF_SKYENTITY;
			if ( !portal ) {
				continue;
			}
		} else {
			portal = backEnd.refdef.entities[i].e.renderfx & RF_SKYENTITY;
			if ( portal ) {
				continue;
			}
		}

		if ( backEnd.refdef.entities[i].e.renderfx & RF_LENSFLARE ) {
			vec3_t rgb;

			dlights.in_portal_sky = portal != 0;
			dlights.SetVect( backEnd.refdef.entities[i].e.origin );
			rgb[0] = backEnd.refdef.entities[i].e.shaderRGBA[0] / 255.0;
			rgb[1] = backEnd.refdef.entities[i].e.shaderRGBA[1] / 255.0;
			rgb[2] = backEnd.refdef.entities[i].e.shaderRGBA[2] / 255.0;
			dlights.SetColor( rgb );
			dlights.Try();
		}

		if ( backEnd.refdef.entities[i].e.renderfx & RF_VIEWLENSFLARE ) {
			vec3_t rgb;

			torches.in_portal_sky = ( backEnd.refdef.entities[i].e.renderfx & RF_SKYENTITY ) != 0;
			torches.SetVect( backEnd.refdef.entities[i].e.origin );
			rgb[0] = backEnd.refdef.entities[i].e.shaderRGBA[0] / 255.0;
			rgb[1] = backEnd.refdef.entities[i].e.shaderRGBA[1] / 255.0;
			rgb[2] = backEnd.refdef.entities[i].e.shaderRGBA[2] / 255.0;
			torches.SetColor( rgb );
			torches.Try();
		}
	}

	for ( i = 0; i < backEnd.refdef.num_dlights; i++ ) {
		if ( backEnd.refdef.dlights[i].type & ( lensflare | viewlensflare ) ) {
			dlights.NotInPortalSky();
			dlights.SetVect( backEnd.refdef.dlights[i].origin );
			dlights.SetColor( backEnd.refdef.dlights[i].color );
			dlights.Try();
		}
	}

	if ( !r_place_sunflare->integer ) {
		lens.ScreenBlend();
	}

	tess.noFarplaneFog = 0;

	qglPopMatrix();
	qglMatrixMode( GL_MODELVIEW );
	qglPopMatrix();
}

void R_SetSunFlare( vec3_t pos ) {
	VectorCopy( pos, sunflare_position );
	sunflare_active = true;
}

void R_SunFlareInPortalSky( void ) {
	lens.InPortalSky();
}

void R_InitLensFlare( void ) {
	sunflare_active = false;
	lens.Init( "sun" );
	torches.Init( "entity" );
	dlights.Init( "dlight" );
}

#ifdef ALICE_VITA
extern "C" void R_PrepareLensFlares( int *first, int *count ) {
	if ( !glConfig.smpActive ) {
		*first = 0;
		*count = -1;
		return;
	}
	int start = backEndData[tr.smpFrame]->numLensQuads;
	*first = start;
	*count = 0;
	if ( !lens.num_flares || tr.skyRendering || !lens.loaded ) {
		return;
	}

	R_RotateForViewer();
	s_vitaPrepFlares = true;
	s_vitaFlareView = &tr.viewParms;
	s_vitaFlareRefdef = &tr.refdef;

	if ( r_place_sunflare->integer ) {
		trace_t trace;
		vec3_t  flare;

		VectorMA( tr.viewParms.or.origin, 16384.0, tr.viewParms.or.axis[0], flare );
		ri.CM_BoxTrace( &trace, tr.viewParms.or.origin, flare, NULL, NULL, 0, CONTENTS_SOLID, qfalse );
		VectorMA( trace.endpos, -0.01, tr.viewParms.or.axis[0], flare );
		ri.Cvar_Set( "r_sunflare", va( "%f %f %f", flare[0], flare[1], flare[2] ) );
	}

	if ( Q_stricmp( r_sunflare->string, "0" ) ) {
		vec3_t sunFlare;
		lens.in_portal_sky = r_sunflare_inportalsky->integer != 0;
		VectorFromString( r_sunflare->string, sunFlare );
		lens.SetVect( sunFlare );
		lens.Try();
	} else if ( sunflare_active ) {
		lens.SetVect( sunflare_position );
		lens.Try();
	}

	for ( int i = 0; i < tr.refdef.num_entities; i++ ) {
		int portal = tr.refdef.entities[i].e.renderfx & RF_SKYENTITY;
		if ( portal ) {
			continue;
		}
		if ( tr.refdef.entities[i].e.renderfx & RF_LENSFLARE ) {
			vec3_t rgb;
			dlights.in_portal_sky = false;
			dlights.SetVect( tr.refdef.entities[i].e.origin );
			rgb[0] = tr.refdef.entities[i].e.shaderRGBA[0] / 255.0;
			rgb[1] = tr.refdef.entities[i].e.shaderRGBA[1] / 255.0;
			rgb[2] = tr.refdef.entities[i].e.shaderRGBA[2] / 255.0;
			dlights.SetColor( rgb );
			dlights.Try();
		}
		if ( tr.refdef.entities[i].e.renderfx & RF_VIEWLENSFLARE ) {
			vec3_t rgb;
			torches.in_portal_sky = false;
			torches.SetVect( tr.refdef.entities[i].e.origin );
			rgb[0] = tr.refdef.entities[i].e.shaderRGBA[0] / 255.0;
			rgb[1] = tr.refdef.entities[i].e.shaderRGBA[1] / 255.0;
			rgb[2] = tr.refdef.entities[i].e.shaderRGBA[2] / 255.0;
			torches.SetColor( rgb );
			torches.Try();
		}
	}

	for ( int i = 0; i < tr.refdef.num_dlights; i++ ) {
		if ( tr.refdef.dlights[i].type & ( lensflare | viewlensflare ) ) {
			dlights.NotInPortalSky();
			dlights.SetVect( tr.refdef.dlights[i].origin );
			dlights.SetColor( tr.refdef.dlights[i].color );
			dlights.Try();
		}
	}

	if ( !r_place_sunflare->integer ) {
		lens.ScreenBlend();
	}

	s_vitaPrepFlares = false;
	*count = backEndData[tr.smpFrame]->numLensQuads - start;
}

extern "C" void RB_DrawPreparedLensFlares( int first, int count ) {
	if ( count < 0 ) {
		R_DrawLensFlares();
		return;
	}
	if ( count == 0 ) {
		return;
	}
	const vitaLensQuad_t *quads = backEndData[backEnd.smpFrame]->lensQuads + first;
	qglPushMatrix();
	qglLoadIdentity();
	qglMatrixMode( GL_PROJECTION );
	qglPushMatrix();
	qglLoadIdentity();
	qglOrtho( -1, 1, -1, 1, -99999, 99999 );
	tess.noFarplaneFog = 1;
	for ( int i = 0; i < count; ++i ) {
		const vitaLensQuad_t *q = &quads[i];
		RB_Color4f( q->rgba[0], q->rgba[1], q->rgba[2], q->rgba[3] );
		RB_StreamBegin( q->shader, 0 );
		if ( q->textured ) {
			RB_Texcoord2f( 0, 0 );
			RB_Vertex2f( q->x0, q->y1 );
			RB_Texcoord2f( 1, 0 );
			RB_Vertex2f( q->x1, q->y1 );
			RB_Texcoord2f( 0, 1 );
			RB_Vertex2f( q->x0, q->y0 );
			RB_Texcoord2f( 1, 1 );
			RB_Vertex2f( q->x1, q->y0 );
		} else {
			RB_Vertex2f( q->x0, q->y0 );
			RB_Vertex2f( q->x1, q->y0 );
			RB_Vertex2f( q->x0, q->y1 );
			RB_Vertex2f( q->x1, q->y1 );
		}
		RB_StreamEnd();
	}
	tess.noFarplaneFog = 0;
	qglPopMatrix();
	qglMatrixMode( GL_MODELVIEW );
	qglPopMatrix();
}
#endif
