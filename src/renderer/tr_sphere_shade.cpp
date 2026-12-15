#include "tr_local.h"

#ifdef ALICE_VITA
extern "C" int CM_VitaLightBlocked( const vec3_t start, const vec3_t end );
extern "C" int CM_VitaReadLightSafe( const vec3_t a, const vec3_t b, int noCurves );
extern "C" int CM_VitaReadSunSky( const vec3_t a, const vec3_t b, int noCurves );
#endif

void RB_Light_Sphere( unsigned char *colors );
void RB_Light_Sphere_ExactDLights( unsigned char *colors );
void RB_Light_FullbrightSphere( unsigned char *colors );

static const vec3_t spheredef[6] = {
	{ 1, 0, 0 },
	{ -1, 0, 0 },
	{ 0, 1, 0 },
	{ 0, -1, 0 },
	{ 0, 0, 1 },
	{ 0, 0, -1 }
};

typedef struct suninfo_s {
	vec3_t color;
	vec3_t direction;
	bool   exists;
} suninfo_t;

typedef struct spherecache_s {
	byte   lights[MAX_MAP_SPHERE_LIGHTS];
	byte   sun;
	vec3_t origin;
	int    time;
} spherecache_t;

static suninfo_t s_sun;
static vec3_t    ambientlight;
static int       light_reference_count;

static spherecache_t  s_spherecache[MAX_GENTITIES];
static spherecache_t *s_cache;
static int            s_cachefade;

void R_Sphere_SetupCache( void ) {
	vec3_t delta;

	s_cache = &s_spherecache[backEnd.currentEntity->e.entityNumber & ( MAX_GENTITIES - 1 )];
	VectorSubtract( backEnd.sphereOrigin, s_cache->origin, delta );

	if ( ( backEnd.refdef.time < s_cache->time ) || ( backEnd.refdef.time > s_cache->time + 250 ) || ( VectorLength( delta ) > 64 ) ) {
		s_cachefade = 255;
	} else {
		s_cachefade = ( ( backEnd.refdef.time - s_cache->time ) * 255 + 150 ) / 300;
	}

	VectorCopy( backEnd.sphereOrigin, s_cache->origin );
	s_cache->time = backEnd.refdef.time;
}

float R_Sphere_FadeLight( byte *visible, int lit ) {
	int value;

	value = *visible;
	if ( lit ) {
		value += s_cachefade;
		if ( value > 255 ) {
			value = 255;
		}
	} else {
		value -= s_cachefade;
		if ( value < 0 ) {
			value = 0;
		}
	}
	*visible = value;

#ifdef ALICE_VITA
	// Fully hidden and fully lit are exact endpoints of the fade.
	if ( !value || value == 255 ) return value != 0;
#endif
	return value / 255.0;
}

void R_Sphere_Light_Sun( void ) {
	vec3_t  end;
	trace_t trace;
	int     hitsky;
	float   visible;
	int     i;

	if ( !s_sun.exists ) {
		return;
	}

	VectorMA( backEnd.sphereOrigin, 16384.0, s_sun.direction, end );
#ifdef ALICE_VITA
	if ( glConfig.smpActive && !r_light_sun_line->integer ) {
		hitsky = backEnd.cmNoCurves >= 0 ? CM_VitaReadSunSky( backEnd.sphereOrigin, end, backEnd.cmNoCurves ) : 0;
	} else {
#endif
	ri.CM_BoxTrace( &trace, backEnd.sphereOrigin, end, NULL, NULL, 0, CONTENTS_SOLID, qfalse );
	hitsky = ( trace.surfaceFlags & SURF_SKY ) != 0;

	if ( r_light_sun_line->integer ) {
		vec3_t transpos;
		vec3_t temppos;

		VectorSubtract( trace.endpos, backEnd.currentEntity->e.origin, temppos );
		transpos[0] = DotProduct( temppos, backEnd.currentEntity->e.axis[0] );
		transpos[1] = DotProduct( temppos, backEnd.currentEntity->e.axis[1] );
		transpos[2] = DotProduct( temppos, backEnd.currentEntity->e.axis[2] );

		GL_State( GLS_DEPTHMASK_TRUE | GLS_POLYMODE_LINE );
		qglPushMatrix();
		qglLoadMatrixf( backEnd.or.modelMatrix );
		qglDepthRange( 0, 0 );
		qglDisable( GL_TEXTURE_2D );

		qglBegin( GL_LINES );
		if ( hitsky )
			qglColor3f( 1, 1, 0 );
		else
			qglColor3f( 0, 0, 0 );
		qglVertex3fv( backEnd.sphereLocalOrigin );
		qglColor3f( 1, 1, 1 );
		qglVertex3fv( transpos );
		qglEnd();

		qglEnable( GL_TEXTURE_2D );
		qglDepthRange( 0, 1 );
		qglPopMatrix();
	}
#ifdef ALICE_VITA
	}
#endif

	visible = R_Sphere_FadeLight( &s_cache->sun, hitsky );
	if ( visible ) {
		vec3_t sunnormal;
		float  f;

		sunnormal[0] = DotProduct( s_sun.direction, backEnd.currentEntity->e.axis[0] );
		sunnormal[1] = DotProduct( s_sun.direction, backEnd.currentEntity->e.axis[1] );
		sunnormal[2] = DotProduct( s_sun.direction, backEnd.currentEntity->e.axis[2] );
		VectorNormalizeFast( sunnormal );

		for ( i = 0; i < 6; i++ ) {
			f = DotProduct( sunnormal, spheredef[i] );
			if ( f > 0 ) {
				VectorMA( backEnd.sphereAmbient[i], f * visible, s_sun.color, backEnd.sphereAmbient[i] );
			}
		}
	}
}

static bool R_Sphere_DeriveOrigin( const trRefEntity_t *ent, vec3_t world, vec3_t local, float *extent ) {
	dtiki_t       *data;
	float         *bounds;
	vec3_t         center;
	vec3_t         origin;
	vec3_t         lightOrigin;

	data = ent->e.tiki;
	if ( !data || !ent->e.nf ) {
		return false;
	}

	if ( data->skelIndex < 0 ) {
		bounds = ent->e.nf;
		float radius = ( (tikiFrame_t *)bounds )->radius * ent->e.scale * data->load_scale;
		*extent = radius * 0.5;
	} else {
		bounds = ent->e.nf;
		float radius = ( (skelFrame_t *)bounds )->radius * ent->e.scale * data->load_scale;
		*extent = radius * 0.5;
	}

	if ( ent->e.renderfx & RF_LIGHTING_ORIGIN ) {
		VectorCopy( ent->e.lightingOrigin, lightOrigin );
	} else {
		VectorCopy( ent->e.origin, lightOrigin );
	}

	VectorAdd( bounds + 3, bounds, center );
	if ( r_lerpmodels->integer && ent->e.of && ent->e.of != ent->e.nf ) {
		vec3_t oldCenter;

		VectorAdd( ent->e.of + 3, ent->e.of, oldCenter );
		VectorSubtract( oldCenter, center, oldCenter );
		VectorMA( center, ent->e.backlerp, oldCenter, center );
	}
	VectorMA( data->load_origin, 0.5, center, center );
	VectorAdd( data->light_offset, center, center );
	VectorScale( center, ent->e.scale * data->load_scale, center );

	VectorScale( ent->e.axis[0], center[0], origin );
	VectorMA( origin, center[1], ent->e.axis[1], origin );
	VectorMA( origin, center[2], ent->e.axis[2], origin );
	VectorAdd( origin, lightOrigin, origin );

	VectorCopy( origin, world );
	VectorCopy( center, local );

	return true;
}
bool R_Sphere_CalculateSphereOrigin( void ) {
	return R_Sphere_DeriveOrigin( backEnd.currentEntity, backEnd.sphereOrigin,
								  backEnd.sphereLocalOrigin, &backEnd.sphereRadius );
}

static void R_Sphere_FindLeaves( const vec3_t center, float radius, mnode_t **leaves ) {
	vec3_t leafOffsets[9] = {
		{ 0, 0, 0 },
		{ 0, 0, 1 },
		{ 1, 0, 0 },
		{ 0, 1, 0 },
		{ -1, 0, 0 },
		{ 0, -1, 0 },
		{ 1, 1, 0 },
		{ -1, -1, 0 },
		{ 0, 0, -1 }
	};
	vec3_t   origin;
	mnode_t *leaf;
	int      numLeafs;
	int      i;
	int      j;

	numLeafs = 0;
	memset( leaves, 0, 4 * sizeof( mnode_t * ) );

	for ( i = 0; i < 9 && numLeafs < 4; i++ ) {
		VectorMA( center, radius, leafOffsets[i], origin );
		leaf = R_PointInLeaf( origin );
		if ( leaf->area == -1 ) {
			continue;
		}

		for ( j = 0; j < 4; j++ ) {
			if ( leaves[j] == leaf ) {
				break;
			}
		}

		if ( j == 4 ) {
			leaves[numLeafs++] = leaf;
		}
	}
}

#ifdef ALICE_VITA
#include "tr_vita_ray.h"
#endif

bool R_Sphere_SetupGlobals( void ) {
	int i;
	if ( ( backEnd.refdef.rdflags & RDF_NOWORLDMODEL ) || ( backEnd.currentEntity && ( backEnd.currentEntity->e.renderfx & RF_FULLBRIGHT ) ) ) {
		for ( i = 0; i < 6; i++ ) {
			VectorSet( backEnd.sphereAmbient[i], tr.identityLightByte, tr.identityLightByte, tr.identityLightByte );
		}
		return false;
	}

	if ( !R_Sphere_CalculateSphereOrigin() ) {
		return false;
	}

	light_reference_count++;

	R_Sphere_FindLeaves( backEnd.sphereOrigin, backEnd.sphereRadius, backEnd.sphereLeafs );

	backEnd.numSphereLights = 0;
	backEnd.sphereLightFunc = RB_Light_Sphere;

	return true;
}

bool R_Sphere_ResetPointColors( void ) {
	int            i;
	vec3_t         light_offset;
	float          value;
	bool           hasColor;
	trRefEntity_t *ent;

	hasColor = false;
	ent = backEnd.currentEntity;
	if ( ent ) {
		if ( ent->e.renderfx & RF_LIGHTOFFSET ) {
			hasColor = true;
			light_offset[0] = ent->e.shaderRGBA[0];
			light_offset[1] = ent->e.shaderRGBA[1];
			light_offset[2] = ent->e.shaderRGBA[2];
		} else if ( ent->e.renderfx & RF_MINLIGHT ) {
			hasColor = true;
			value = tr.identityLight * 32.0;
			light_offset[0] = value;
			light_offset[1] = value;
			light_offset[2] = value;
		}
	}

	if ( tr.numSLights && !r_fullbright->integer && backEnd.sphereLeafs[0] ) {
		if ( hasColor ) {
			for ( i = 0; i < 6; i++ ) {
				backEnd.sphereAmbient[i][0] = ambientlight[0] + light_offset[0];
				backEnd.sphereAmbient[i][1] = ambientlight[1] + light_offset[1];
				backEnd.sphereAmbient[i][2] = ambientlight[2] + light_offset[2];
			}
		} else {
			for ( i = 0; i < 6; i++ ) {
				backEnd.sphereAmbient[i][0] = ambientlight[0];
				backEnd.sphereAmbient[i][1] = ambientlight[1];
				backEnd.sphereAmbient[i][2] = ambientlight[2];
			}
		}

		return true;
	}

	for ( i = 0; i < 6; i++ ) {
		backEnd.sphereAmbient[i][0] = tr.identityLightByte;
		backEnd.sphereAmbient[i][1] = tr.identityLightByte;
		backEnd.sphereAmbient[i][2] = tr.identityLightByte;
		if ( hasColor ) {
			backEnd.sphereAmbient[i][0] += light_offset[0];
			backEnd.sphereAmbient[i][1] += light_offset[1];
			backEnd.sphereAmbient[i][2] += light_offset[2];
		}
	}

	return false;
}

void R_Sphere_BuildStaticLights( spherel_t **lights ) {
	int        i;
	int        j;
	int        refcount;
	int        area;
	mnode_t   *leaf;
	spherel_t *light;

	if ( tr.world->vis ) {
		refcount = light_reference_count;
		for ( j = 0; j < 4; j++ ) {
			leaf = backEnd.sphereLeafs[j];
			if ( !leaf ) {
				break;
			}

			for ( i = 0; i < leaf->numlights; i++ ) {
				light = leaf->lights[i];
				if ( light->reference_count == refcount ) {
					continue;
				}

				// Adjacent leaves share lights. Only look up the area on
				// first use. A solid leaf (-1 in pandemonium) has no mask bit.
				area = light->leaf->area;
				if ( (unsigned)area < MAX_MAP_AREA_BYTES * 8 &&
				     ( backEnd.refdef.areamask[area >> 3] & ( 1 << ( area & 7 ) ) ) ) {
					continue;
				}
				lights[backEnd.numSphereLights++] = light;
				light->reference_count = refcount;
			}
		}
	} else {
		for ( i = 0; i < tr.numSLights; i++ ) {
			lights[backEnd.numSphereLights++] = &tr.sLights[i];
		}
	}
}

void R_Sphere_BuildDLights( spherel_t **lights ) {
	vec3_t     delta;
	vec3_t     lightorigin;
	dlight_t  *dl;
	spherel_t *light;
	int        i;

	backEnd.sphereExactDlights = backEnd.refdef.num_dlights > 0;
	backEnd.numSphereDlights = 0;

	if ( !backEnd.sphereExactDlights ) {
		backEnd.sphereLightFunc = RB_Light_Sphere;

		for ( i = 0; i < backEnd.refdef.num_dlights; i++ ) {
			dl = &backEnd.refdef.dlights[i];
			light = &tr.sLights[tr.numSLights + i];
			VectorCopy( dl->origin, light->origin );
			VectorCopy( dl->color, light->color );
			light->intensity = dl->radius;
			light->leaf = R_PointInLeaf( dl->origin );
			light->needs_trace = qfalse;
			light->spot_light = qfalse;
			lights[backEnd.numSphereLights++] = light;
		}
		return;
	}

	backEnd.sphereLightFunc = RB_Light_Sphere_ExactDLights;

	for ( i = 0; i < backEnd.refdef.num_dlights; i++ ) {
		if ( backEnd.numSphereDlights == MAX_DLIGHTS ) {
			break;
		}

		VectorSubtract( backEnd.refdef.dlights[i].origin, backEnd.sphereOrigin, delta );
		if ( VectorLength( delta ) > backEnd.refdef.dlights[i].radius + backEnd.sphereRadius * 2 ) {
			continue;
		}

		dl = &backEnd.refdef.dlights[i];

		VectorSubtract( dl->origin, backEnd.currentEntity->e.origin, lightorigin );
		backEnd.sphereDlights[backEnd.numSphereDlights].transformed[0] = DotProduct( lightorigin, backEnd.currentEntity->e.axis[0] );
		backEnd.sphereDlights[backEnd.numSphereDlights].transformed[1] = DotProduct( lightorigin, backEnd.currentEntity->e.axis[1] );
		backEnd.sphereDlights[backEnd.numSphereDlights].transformed[2] = DotProduct( lightorigin, backEnd.currentEntity->e.axis[2] );
		backEnd.sphereDlights[backEnd.numSphereDlights].index = i;
		backEnd.numSphereDlights++;
	}
}

void R_Sphere_DrawDebugLine( spherel_t *thislight, float falloff, vec3_t origin ) {
	vec3_t newColor;
	vec3_t fakeLine;
	int    i;

	if ( r_light_lines->integer && ( falloff >= r_light_lines->value ) ) {
		qglPushMatrix();
		qglLoadMatrixf( backEnd.or.modelMatrix );
		GL_State( GLS_DEPTHMASK_TRUE | GLS_POLYMODE_LINE );
		qglDepthRange( 0, 0 );
		qglDisable( GL_TEXTURE_2D );

		VectorScale( thislight->color, falloff / 255.0, newColor );
		if ( ( newColor[0] > 1 ) || ( newColor[1] > 1 ) || ( newColor[2] > 1 ) ) {
			NormalizeColor( newColor, newColor );
		}

		qglColor3fv( newColor );
		qglBegin( GL_LINES );
		qglVertex3fv( origin );
		qglVertex3fv( backEnd.sphereLocalOrigin );

		for ( i = 0; i < 6; i++ ) {
			VectorMA( origin, backEnd.sphereRadius, spheredef[i], fakeLine );
			qglVertex3fv( origin );
			qglVertex3fv( fakeLine );
		}

		qglEnd();

		qglEnable( GL_TEXTURE_2D );
		qglDepthRange( 0, 1 );

		qglPopMatrix();
	}
}

void R_Sphere_AddSpotLight( spherel_t *thislight, float visible ) {
	float  oosqLightDist;
	vec3_t lightorigin;
	vec3_t newlight;
	float  radiusByDistance;
	vec3_t lightline;
	float  falloff;
	vec3_t newdir;
	int    i;

	if ( thislight->spot_radiusbydistance < 0 ) {
		float  distfromcentroid;
		vec3_t delta;
		float  dist;
		vec3_t proj;
		float  root;

		dist = DotProduct( backEnd.sphereOrigin, thislight->spot_dir ) - DotProduct( thislight->origin, thislight->spot_dir );
		VectorMA( backEnd.sphereOrigin, -dist, thislight->spot_dir, proj );
		VectorSubtract( proj, thislight->origin, delta );
		distfromcentroid = DotProduct( delta, delta );
		if ( distfromcentroid > thislight->spot_radiusbydistance * thislight->spot_radiusbydistance ) {
			root = Q_rsqrt( distfromcentroid ) * -thislight->spot_radiusbydistance;
			VectorScale( delta, root, delta );
		}
		VectorSubtract( thislight->origin, backEnd.currentEntity->e.origin, lightorigin );
		VectorAdd( lightorigin, delta, lightorigin );
		radiusByDistance = 1.25f;
	} else {
		VectorSubtract( thislight->origin, backEnd.currentEntity->e.origin, lightorigin );
		radiusByDistance = thislight->spot_radiusbydistance;
	}

	lightline[0] = DotProduct( lightorigin, backEnd.currentEntity->e.axis[0] );
	lightline[1] = DotProduct( lightorigin, backEnd.currentEntity->e.axis[1] );
	lightline[2] = DotProduct( lightorigin, backEnd.currentEntity->e.axis[2] );
	VectorSubtract( lightline, backEnd.sphereLocalOrigin, newlight );
#ifdef ALICE_VITA
	oosqLightDist = Q_VitaInvSqrt( DotProduct( newlight, newlight ) );
#else
	oosqLightDist = Q_rsqrt( DotProduct( newlight, newlight ) );
#endif
	oosqLightDist *= oosqLightDist;
	falloff = oosqLightDist * ( thislight->intensity * 30000.0 );
	if ( falloff < 1 ) {
		return;
	}

	newdir[0] = DotProduct( thislight->spot_dir, backEnd.currentEntity->e.axis[0] );
	newdir[1] = DotProduct( thislight->spot_dir, backEnd.currentEntity->e.axis[1] );
	newdir[2] = DotProduct( thislight->spot_dir, backEnd.currentEntity->e.axis[2] );

	// The distance to the cone axis, aperture and edge attenuation
	// are identical for all six faces. Only the direction term changes.
	const float distByNormal = (float)-DotProduct( newlight, newdir );
	if ( distByNormal < -backEnd.sphereRadius ) {
		return;
	}

	if ( distByNormal >= 0 ) {
		vec3_t pointAtDist;
		VectorMA( newlight, distByNormal, newdir, pointAtDist );
		const float radiusAtDist = distByNormal * radiusByDistance;
		const float sampleRadius = VectorLength( pointAtDist );
		if ( sampleRadius < radiusAtDist ) {
			const float coneScale = radiusAtDist - 32.0 >= sampleRadius
			                        ? 1.f : ( radiusAtDist - sampleRadius ) / 32.0;

			for ( i = 0; i < 6; i++ ) {
				float f = -DotProduct( newdir, spheredef[i] );
				if ( f < 0 ) {
					continue;
				}
				f = f * falloff * coneScale * visible;
				if ( f <= 0 ) {
					continue;
				}

				VectorMA( backEnd.sphereAmbient[i], f, thislight->color, backEnd.sphereAmbient[i] );
			}
		}
	}

	R_Sphere_DrawDebugLine( thislight, falloff, lightline );
}

#ifdef ALICE_VITA
// Each sphere direction is an axis with sign. Only that component
// changes when offsetting the sample, and only its normalized value
// contributes. Preserve the x + y + z order of the original dot product.
static inline float R_Sphere_Axis( const vec3_t v, const vec3_t squares, float radius, int side ) {
	const int axis = side >> 1;
	const float offset = (side & 1) ? v[axis] - radius : v[axis] + radius;
	const float component = (side & 1) ? -offset : offset;
	if ( component < 0.f ) return -1.f;
	const float changed = offset * offset;
	const float distance = (axis == 0 ? changed : squares[0])
	                     + (axis == 1 ? changed : squares[1])
	                     + (axis == 2 ? changed : squares[2]);
	return component * Q_VitaInvSqrt( distance );
}
#endif

void R_Sphere_AddLight( spherel_t *thislight, bool lit ) {
	float  oosqLightDist;
	vec3_t lightorigin;
	vec3_t newlight;
	float  intensity;
	float  f;
	float  falloff;
	float  visible;
	vec3_t lightline;
	int    i;

	if ( ( thislight->intensity > 0 ) && ( backEnd.currentEntity->e.renderfx & RF_INVISIBLE ) ) {
		return;
	}

	if ( ( thislight->intensity < 0 ) && !( backEnd.currentEntity->e.renderfx & RF_INVISIBLE ) ) {
		return;
	}

	// With no elapsed fade time either visibility result adds or subtracts
	// zero from the same cached byte. The light's color still contributes.
#ifdef ALICE_VITA
	if ( lit && thislight->needs_trace && s_cachefade != 0 ) {
		if ( glConfig.smpActive ) {
			lit = backEnd.cmNoCurves >= 0
			      ? !CM_VitaReadLightSafe( backEnd.sphereOrigin, thislight->origin, backEnd.cmNoCurves )
			      : true;
		} else {
			lit = !CM_VitaLightBlocked( backEnd.sphereOrigin, thislight->origin );
		}
	}
#else
	if ( lit && thislight->needs_trace ) {
		trace_t trace;

		ri.CM_BoxTrace( &trace, backEnd.sphereOrigin, thislight->origin, NULL, NULL, 0, CONTENTS_SOLID, qfalse );
		if ( trace.fraction < 1 ) {
			lit = false;
		}
	}
#endif

	visible = 1;
	if ( thislight < &tr.sLights[tr.numSLights] ) {
		visible = R_Sphere_FadeLight( &s_cache->lights[thislight - tr.sLights], lit );
		if ( !visible ) {
			return;
		}
	}

	if ( thislight->spot_light ) {
		R_Sphere_AddSpotLight( thislight, visible );
		return;
	}

	VectorSubtract( thislight->origin, backEnd.currentEntity->e.origin, lightorigin );
	lightline[0] = DotProduct( lightorigin, backEnd.currentEntity->e.axis[0] );
	lightline[1] = DotProduct( lightorigin, backEnd.currentEntity->e.axis[1] );
	lightline[2] = DotProduct( lightorigin, backEnd.currentEntity->e.axis[2] );
	VectorSubtract( lightline, backEnd.sphereLocalOrigin, newlight );
#ifdef ALICE_VITA
	oosqLightDist = Q_VitaInvSqrt( DotProduct( newlight, newlight ) );
#else
	oosqLightDist = Q_rsqrt( DotProduct( newlight, newlight ) );
#endif
	oosqLightDist *= oosqLightDist;

	intensity = thislight->intensity;
	if ( intensity < 0 ) {
		intensity *= -1.0;
	}

	falloff = intensity * 30000.0 * oosqLightDist;
	if ( falloff < 1 ) {
		return;
	}

	if ( thislight->falloff && ( thislight->falloff < falloff ) ) {
		falloff = thislight->falloff;
	}

	R_Sphere_DrawDebugLine( thislight, falloff, lightline );

#ifdef ALICE_VITA
	const vec3_t squares = { newlight[0] * newlight[0], newlight[1] * newlight[1], newlight[2] * newlight[2] };
	// Specialize the axis and sign. Keep all six projections and their
	// accumulation order; runtime indexing otherwise spills the squares.
#pragma GCC unroll 6
#endif
	for ( i = 0; i < 6; i++ ) {
#ifdef ALICE_VITA
		f = R_Sphere_Axis( newlight, squares, backEnd.sphereRadius, i );
#endif
#if !defined(ALICE_VITA) || defined(ALICE_VITA_VERIFY_TRACES)
		vec3_t fakelight;

		VectorMA( newlight, backEnd.sphereRadius, spheredef[i], fakelight );
		VectorNormalizeFast( fakelight );
#ifdef ALICE_VITA
		const float expected = DotProduct( fakelight, spheredef[i] );
		if ( !(f < 0 && expected < 0) && f != expected )
			ri.Error( ERR_FATAL, "Light projection %d: %.9g != %.9g", i, f, expected );
		static unsigned count;
		++count;
		if ( count >= 65536 && !(count & (count - 1)) )
			ri.Printf( PRINT_ALL, "AXIS PROOF: count=%u\n", count );
#else
		f = DotProduct( fakelight, spheredef[i] );
#endif
#endif
		if ( f < 0 ) {
			continue;
		}

		f *= falloff * visible;
		VectorMA( backEnd.sphereAmbient[i], f, thislight->color, backEnd.sphereAmbient[i] );
	}
}

void R_Sphere_SetupLightDir( void ) {
	vec3_t sum;
	float  mag;
	int    i;

	VectorClear( sum );
	for ( i = 0; i < 6; i++ ) {
		mag = VectorLength( backEnd.sphereAmbient[i] );
		VectorMA( sum, mag, spheredef[i], sum );
	}

	VectorNormalize( sum );
	VectorCopy( sum, backEnd.currentEntity->lightDir );
}

void R_Sphere_NormalizeColors( void ) {
	float amount;
	int   i;

	amount = 1 << tr.overbrightBits;
	for ( i = 0; i < 6; i++ ) {
		if ( amount ) {
			VectorScale( backEnd.sphereAmbient[i], amount, backEnd.sphereAmbient[i] );
		}

		if ( ( backEnd.sphereAmbient[i][0] > 255.0 ) || ( backEnd.sphereAmbient[i][1] > 255.0 ) || ( backEnd.sphereAmbient[i][2] > 255.0 ) ) {
			NormalizeColor( backEnd.sphereAmbient[i], backEnd.sphereAmbient[i] );
			VectorScale( backEnd.sphereAmbient[i], 255.0, backEnd.sphereAmbient[i] );
		}
	}
}

static void EmphasizeSphereColors( void ) {
	int   i;
	float percent;

	if ( r_light_emphasizePercent->integer ) {
		percent = r_light_emphasizePercent->value * 0.01f + 1.0;
		for ( i = 0; i < 6; i++ ) {
			backEnd.sphereAmbient[i][0] *= percent;
			backEnd.sphereAmbient[i][1] *= percent;
			backEnd.sphereAmbient[i][2] *= percent;
		}
	}

	if ( r_light_emphasize->integer > 1 ) {
		for ( i = 0; i < 6; i++ ) {
			backEnd.sphereAmbient[i][0] += r_light_emphasize->value;
			backEnd.sphereAmbient[i][1] += r_light_emphasize->value;
			backEnd.sphereAmbient[i][2] += r_light_emphasize->value;
		}
	}
}

#ifdef ALICE_VITA
// Repeated passes of one model need the same static illumination, even
// across an intervening entity or a second view. Only reuse the last
// result for each visibility slot. With no elapsed fade time its bytes
// cannot change. Dynamic lights and the final exposure stay live.
struct vitaSphereSample_t {
	vec3_t origin, local, position, axis[3], ambient;
	float radius;
	int invisible;
	byte areas[MAX_MAP_AREA_BYTES];
};

struct vitaSphereEntry_t {
	const spherecache_t *slot;
	vitaSphereSample_t sample;
	int lights;
	vec3_t result[6], direction;
};

static vitaSphereEntry_t sphereEntries[64];

static bool R_Sphere_Repeated( vitaSphereEntry_t *entry ) {
	const refEntity_t &e = backEnd.currentEntity->e;
	vitaSphereSample_t key;
	VectorCopy( backEnd.sphereOrigin, key.origin );
	VectorCopy( backEnd.sphereLocalOrigin, key.local );
	VectorCopy( e.origin, key.position );
	memcpy( key.axis, e.axis, sizeof( key.axis ) );
	VectorCopy( backEnd.sphereAmbient[0], key.ambient );
	key.radius = backEnd.sphereRadius;
	key.invisible = e.renderfx & RF_INVISIBLE;
	memcpy( key.areas, backEnd.refdef.areamask, sizeof( key.areas ) );

	if ( entry->slot == s_cache && !s_cachefade && !r_light_lines->integer &&
	     !r_light_sun_line->integer && !memcmp( &key, &entry->sample, sizeof( key ) ) ) {
		return true;
	}
	entry->slot = NULL;
	entry->sample = key;
	return false;
}
#endif

void R_Sphere_SetupEntity( void ) {
	spherel_t *lights[MAX_MAP_SPHERE_LIGHTS];
	int        i;

	if ( !( backEnd.currentEntity->e.renderfx & ( RF_INVISIBLE | RF_EXTRALIGHT ) ) ) {
		backEnd.sphereLightFunc = RB_CalcDiffuseColor;
		R_Sphere_CalculateSphereOrigin();
		R_SetupEntityLighting( &backEnd.refdef, backEnd.currentEntity, backEnd.sphereOrigin );
		return;
	}

	if ( ( backEnd.currentEntity->e.renderfx & RF_FULLBRIGHT ) || r_light_nolight->integer ) {
		backEnd.sphereLightFunc = RB_Light_FullbrightSphere;
		return;
	}

	if ( !R_Sphere_SetupGlobals() ) {
		return;
	}

	if ( !R_Sphere_ResetPointColors() ) {
		return;
	}

	R_Sphere_SetupCache();

#ifdef ALICE_VITA
	unsigned id = (unsigned)( s_cache - s_spherecache );
	vitaSphereEntry_t *entry = &sphereEntries[(id * 2654435761u) >> 26];
	const bool repeat = R_Sphere_Repeated( entry );
#ifndef ALICE_VITA_VERIFY_LIGHTS
	if ( repeat ) {
		backEnd.numSphereLights = entry->lights;
		R_Sphere_BuildDLights( lights );
		backEnd.pc.c_sphereLights += backEnd.numSphereLights;
		memcpy( backEnd.sphereAmbient, entry->result, sizeof( entry->result ) );
		VectorCopy( entry->direction, backEnd.currentEntity->lightDir );
		EmphasizeSphereColors();
		R_Sphere_NormalizeColors();
		return;
	}
#endif
#endif

	if ( s_sun.exists ) {
		R_Sphere_Light_Sun();
	}

#ifdef ALICE_VITA
	const vitaProbe_t *prepared = RB_VitaProbe();
#ifndef ALICE_VITA_VERIFY_PROBES
	if ( prepared ) {
		for ( unsigned k = 0; k < prepared->count; ++k ) {
			spherel_t *source = prepared->lights[k].source;
			source->reference_count = light_reference_count;
			lights[backEnd.numSphereLights++] = source;
		}
	} else
#endif
#endif
	{
		R_Sphere_BuildStaticLights( lights );
	}
#ifdef ALICE_VITA
	if ( backEnd.numSphereLights >= 12 )
		probes.wanted[RB_VitaProbeSlot(backEnd.currentEntity)] = probes.frame;
#ifdef ALICE_VITA_VERIFY_PROBES
	if ( prepared ) {
		++probes.hits;
		if ( prepared->count != (unsigned)backEnd.numSphereLights )
			ri.Error( ERR_FATAL, "Static light count mismatch" );
		for ( unsigned k = 0; k < prepared->count; ++k )
			if ( prepared->lights[k].source != lights[k] )
				ri.Error( ERR_FATAL, "Static light order mismatch" );
	} else ++probes.missed;
#endif
#endif
	R_Sphere_BuildDLights( lights );

	backEnd.pc.c_sphereLights += backEnd.numSphereLights;

	for ( i = 0; i < backEnd.numSphereLights; i++ ) {
#ifdef ALICE_VITA
		if ( prepared && (unsigned)i < prepared->count && !lights[i]->spot_light ) {
#ifdef ALICE_VITA_VERIFY_PROBES
			byte *sample = &s_cache->lights[lights[i] - tr.sLights];
			const byte initial = *sample;
			vec3_t before[6], after[6];
			memcpy( before, backEnd.sphereAmbient, sizeof( before ) );
#endif
			RB_VitaAddProjection( prepared->lights[i] );
#ifdef ALICE_VITA_VERIFY_PROBES
			const byte computed = *sample;
			memcpy( after, backEnd.sphereAmbient, sizeof( after ) );
			memcpy( backEnd.sphereAmbient, before, sizeof( before ) );
			*sample = initial;
			R_Sphere_AddLight( lights[i], true );
			if ( *sample != computed || memcmp( after, backEnd.sphereAmbient, sizeof( after ) ) )
				ri.Error( ERR_FATAL, "Static projection mismatch" );
			if ( !(++probes.checked & 32767) )
				ri.Printf( PRINT_ALL, "PROJECTION_PROOF: prepared=%u matched=%u serial=%u checked=%u\n",
					probes.planned, probes.hits, probes.missed, probes.checked );
#endif
		} else
#endif
		{
			R_Sphere_AddLight( lights[i], true );
		}
	}

	if ( tr.world->vis ) {
		i = 0;
#ifdef ALICE_VITA
		// Only previously visible lights outside the current list can fade.
		// Walk nonempty words in the original order. Each call updates just
		// its own byte. Never read a partial word from the tail or the sun.
		for ( ; i + 16 <= tr.numSLights; i += 16 ) {
			unsigned int words[4];
			memcpy( words, s_cache->lights + i, sizeof( words ) );
			if ( !( words[0] | words[1] | words[2] | words[3] ) ) continue;
			for ( int k = 0; k < 4; ++k ) {
				if ( !words[k] ) continue;
				const int first = i + k * 4;
				for ( int j = first; j < first + 4; ++j ) {
					if ( s_cache->lights[j] && tr.sLights[j].reference_count != light_reference_count )
						R_Sphere_AddLight( &tr.sLights[j], false );
				}
			}
		}
#endif
		for ( ; i < tr.numSLights; i++ ) {
			if ( s_cache->lights[i] && ( tr.sLights[i].reference_count != light_reference_count ) ) {
				R_Sphere_AddLight( &tr.sLights[i], false );
			}
		}
	}

	R_Sphere_SetupLightDir();
#ifdef ALICE_VITA
#ifdef ALICE_VITA_VERIFY_LIGHTS
	if ( repeat ) {
		if ( entry->lights != backEnd.numSphereLights ||
		     memcmp( entry->result, backEnd.sphereAmbient, sizeof( entry->result ) ) ||
		     memcmp( entry->direction, backEnd.currentEntity->lightDir, sizeof( entry->direction ) ) ) {
			ri.Error( ERR_FATAL, "Repeated sphere light mismatch on entity %u", id );
		}
		static unsigned verified;
		if ( !(++verified & 255) ) ri.Printf( PRINT_ALL, "SPHERE REPEAT: verified=%u\n", verified );
	}
#endif
	entry->slot = s_cache;
	entry->lights = backEnd.numSphereLights;
	memcpy( entry->result, backEnd.sphereAmbient, sizeof( entry->result ) );
	VectorCopy( backEnd.currentEntity->lightDir, entry->direction );
#endif
	EmphasizeSphereColors();
	R_Sphere_NormalizeColors();
}

float q_fabs( float f ) {
	union {
		float f;
		int   i;
	} outs;

	outs.f = f;
	outs.i &= 0x7fffffff;

	return outs.f;
}

#ifdef ALICE_VITA
#include "tr_vita_sphere.h"
#endif

void RB_Light_Sphere_ExactDLights( unsigned char *colors ) {
	int            r;
	int            g;
	int            b;
	USES_CLAMP_ZERO;
	int            i;
	int            max;
	dlight_t      *dl;
	unsigned char *out;

	out = colors;

	int first = 0;
#ifdef ALICE_VITA
	int prefix = R_VitaSphereAmbient( out, tess.normal, backEnd.sphereAmbient, tess.numVertexes );
	if ( !backEnd.numSphereDlights ) first = prefix;
#endif
	for ( i = first; i < tess.numVertexes; i++ ) {
		int    j;
		vec3_t colorout;

#ifdef ALICE_VITA
		if ( i < prefix ) {
			// Consume the exact rounded integers before adding live lights.
			r = out[i * 4 + 0];
			g = out[i * 4 + 1];
			b = out[i * 4 + 2];
		} else
#endif
		{
			out[i * 4 + 3] = 255;

			VectorScale( backEnd.sphereAmbient[IsNegative( tess.normal[i][0] )], q_fabs( tess.normal[i][0] ), colorout );
			VectorMA( colorout, q_fabs( tess.normal[i][1] ), backEnd.sphereAmbient[2 + IsNegative( tess.normal[i][1] )], colorout );
			VectorMA( colorout, q_fabs( tess.normal[i][2] ), backEnd.sphereAmbient[4 + IsNegative( tess.normal[i][2] )], colorout );

			SetHighestFloat( colorout[0], 255.0 );
			SetHighestFloat( colorout[1], 255.0 );
			SetHighestFloat( colorout[2], 255.0 );

			r = myftol( colorout[0] );
			g = myftol( colorout[1] );
			b = myftol( colorout[2] );
		}

		for ( j = 0; j < backEnd.numSphereDlights; j++ ) {
			vec3_t diff;
			float  ooLightDist;
			float  dot;
			float  power;

			dl = &backEnd.refdef.dlights[backEnd.sphereDlights[j].index];

			float *nrm = tess.normal[i];

			VectorSubtract( backEnd.sphereDlights[j].transformed, tess.xyz[i], diff );
			dot = diff[0] * nrm[0] + diff[1] * nrm[1] + diff[2] * nrm[2];
			if ( dot < 0 ) {
				continue;
			}

			power = DotProduct( diff, diff ) / ( dl->radius * dl->radius );
			if ( power >= 1 ) {
				continue;
			}

			ooLightDist = Q_rsqrt( DotProduct( diff, diff ) );
			dot *= ooLightDist * (float)( dl->radius * 30000.0 * ooLightDist * ooLightDist ) * ( 1 - power * power );
			r += dl->color[0] * dot;
			g += dl->color[1] * dot;
			b += dl->color[2] * dot;
		}

		if ( ( r | g | b ) & 0xffffff00 ) {
			max = r - g;
			ClampZero( max );
			max = max - b + g;
			ClampZero( max );
			max += b;

			float t;

			t = 255.0 / max;
			r *= t;
			g *= t;
			b *= t;
		}

		out[i * 4 + 0] = r;
		out[i * 4 + 1] = g;
		out[i * 4 + 2] = b;
	}
}

void RB_Light_Sphere( unsigned char *colors ) {
	int            i;
	int            x;
	int            y;
	int            z;
	unsigned char *out;
	float         *normal;
	USES_CLAMP_ZERO;

	out = colors;
	int first = 0;
#ifdef ALICE_VITA
	first = R_VitaSphereAmbient( out, tess.normal, backEnd.sphereAmbient, tess.numVertexes );
#endif
	for ( i = first; i < tess.numVertexes; i++ ) {
		float  anormal0;
		float  anormal1;
		float  anormal2;
		vec3_t colorout;

		normal = tess.normal[i];
		x = IsNegative( normal[0] );
		y = 2 + IsNegative( normal[1] );
		z = 4 + IsNegative( normal[2] );

		anormal0 = q_fabs( normal[0] );
		anormal1 = q_fabs( normal[1] );
		anormal2 = q_fabs( normal[2] );

		colorout[0] = backEnd.sphereAmbient[x][0] * anormal0 + backEnd.sphereAmbient[y][0] * anormal1 + backEnd.sphereAmbient[z][0] * anormal2;
		colorout[1] = backEnd.sphereAmbient[x][1] * anormal0 + backEnd.sphereAmbient[y][1] * anormal1 + backEnd.sphereAmbient[z][1] * anormal2;
		colorout[2] = backEnd.sphereAmbient[x][2] * anormal0 + backEnd.sphereAmbient[y][2] * anormal1 + backEnd.sphereAmbient[z][2] * anormal2;

		SetHighestFloat( colorout[0], 255.0 );
		SetHighestFloat( colorout[1], 255.0 );
		SetHighestFloat( colorout[2], 255.0 );

		out[i * 4 + 0] = myftol( colorout[0] );
		out[i * 4 + 1] = myftol( colorout[1] );
		out[i * 4 + 2] = myftol( colorout[2] );
		out[i * 4 + 3] = 255;
	}
}

void RB_Light_FullbrightSphere( unsigned char *colors ) {
	int i;

	for ( i = 0; i < tess.numVertexes; i++ ) {
		colors[i * 4 + 0] = 255;
		colors[i * 4 + 1] = 255;
		colors[i * 4 + 2] = 255;
		colors[i * 4 + 3] = 255;
	}
}

void R_Sphere_InitLights( void ) {
	const char *ents = ri.CM_EntityString();
	int         overbrightamount;
	const char *token;

	VectorClear( ambientlight );
	memset( s_spherecache, 0, sizeof( s_spherecache ) );
#ifdef ALICE_VITA
	memset( sphereEntries, 0, sizeof( sphereEntries ) );
#endif
	s_sun.exists = false;
	backEnd.sphereExactDlights = qfalse;
	backEnd.sphereLightFunc = RB_Light_Sphere;

	while ( ents ) {
		token = COM_Parse( &ents );
		if ( !strcmp( token, "suncolor" ) ) {
			VectorFromString( COM_Parse( &ents ), s_sun.color );

			overbrightamount = (float)( 1 << tr.overbrightBits );
			VectorScale( s_sun.color, overbrightamount, s_sun.color );
			s_sun.exists = true;
		} else if ( !strcmp( token, "sundirection" ) ) {
			vec3_t dir;

			VectorFromString( COM_Parse( &ents ), dir );
			AngleVectors( dir, s_sun.direction, NULL, NULL );
			s_sun.exists = true;
		} else if ( !strcmp( token, "sunflare" ) ) {
			vec3_t dir;

			VectorFromString( COM_Parse( &ents ), dir );
			R_SetSunFlare( dir );
		} else if ( !strcmp( token, "sunflare_inportalsky" ) ) {
			if ( atof( COM_Parse( &ents ) ) ) {
				R_SunFlareInPortalSky();
			}
		} else if ( !strcmp( token, "ambientlight" ) ) {
			VectorFromString( COM_Parse( &ents ), ambientlight );
		}
	}
}
