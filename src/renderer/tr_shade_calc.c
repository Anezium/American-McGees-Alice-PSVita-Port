// tr_shade_calc.c

#include "tr_local.h"

#define	WAVEVALUE( table, base, amplitude, phase, freq )  ((base) + table[ myftol( ( ( (phase) + backEnd.refdef.floatTime * (freq) ) * FUNCTABLE_SIZE ) ) & FUNCTABLE_MASK ] * (amplitude))

static float *TableForFunc( genFunc_t func )
{
	switch ( func )
	{
	case GF_SIN:
		return tr.sinTable;
	case GF_TRIANGLE:
		return tr.triangleTable;
	case GF_SQUARE:
		return tr.squareTable;
	case GF_SAWTOOTH:
		return tr.sawToothTable;
	case GF_INVERSE_SAWTOOTH:
		return tr.inverseSawToothTable;
	case GF_NONE:
	default:
		break;
	}

	ri.Error( ERR_DROP, "TableForFunc called with invalid function '%d' in shader '%s'\n", func, tess.shader->name );
	return NULL;
}

/*
** EvalWaveForm
**
** Evaluates a given waveForm_t, referencing backEnd.refdef.time directly
*/
static float EvalWaveForm( const waveForm_t *wf )
{
	float	*table;
	float	base, amplitude, phase, frequency;

	table = TableForFunc( wf->func );

	if ( wf->base == SHADER_FROM_ENTITY ) {
		base = backEnd.currentEntity->e.surfaces[0] / 16.0 - 8.0;
	} else {
		base = wf->base;
	}
	if ( wf->amplitude == SHADER_FROM_ENTITY ) {
		amplitude = backEnd.currentEntity->e.surfaces[1] / 16.0;
	} else {
		amplitude = wf->amplitude;
	}
	if ( wf->phase == SHADER_FROM_ENTITY ) {
		phase = backEnd.currentEntity->e.surfaces[2] / 16.0 - 8.0;
	} else {
		phase = wf->phase;
	}
	if ( wf->frequency == SHADER_FROM_ENTITY ) {
		frequency = backEnd.currentEntity->e.surfaces[3];
		frequency /= 16.0;
	} else {
		frequency = wf->frequency;
	}

	return WAVEVALUE( table, base, amplitude, phase, frequency );
}

static float EvalWaveFormClamped( const waveForm_t *wf )
{
	float glow  = EvalWaveForm( wf );

	if ( glow < 0 )
	{
		return 0;
	}

	if ( glow > 1 )
	{
		return 1;
	}

	return glow;
}

/*
** RB_CalcStretchTexCoords
*/
void RB_CalcStretchTexCoords( const waveForm_t *wf, float *st )
{
	float p;
	texModInfo_t tmi;

	p = 1.0f / EvalWaveForm( wf );

	tmi.matrix[0][0] = p;
	tmi.matrix[1][0] = 0;
	tmi.translate[0] = 0.5f - 0.5f * p;

	tmi.matrix[0][1] = 0;
	tmi.matrix[1][1] = p;
	tmi.translate[1] = 0.5f - 0.5f * p;

	RB_CalcTransformTexCoords( &tmi, st );
}

/*
========================
RB_CalcDeformVertexes

========================
*/
void RB_CalcDeformVertexes( deformStage_t *ds )
{
	int i;
	vec3_t	offset;
	float	scale;
	float	*xyz = ( float * ) tess.xyz;
	float	*normal = ( float * ) tess.normal;
	float	*table;
	float	base, amplitude, phase, frequency;

	if ( ds->deformationWave.base == SHADER_FROM_ENTITY ) {
		base = backEnd.currentEntity->e.surfaces[0] / 16.0 - 8.0;
	} else {
		base = ds->deformationWave.base;
	}
	if ( ds->deformationWave.amplitude == SHADER_FROM_ENTITY ) {
		amplitude = backEnd.currentEntity->e.surfaces[1];
		amplitude /= 16.0;
	} else {
		amplitude = ds->deformationWave.amplitude;
	}
	if ( ds->deformationWave.phase == SHADER_FROM_ENTITY ) {
		phase = backEnd.currentEntity->e.surfaces[2] / 16.0 - 8.0;
	} else {
		phase = ds->deformationWave.phase;
	}
	if ( ds->deformationWave.frequency == SHADER_FROM_ENTITY ) {
		frequency = backEnd.currentEntity->e.surfaces[3];
		frequency /= 16.0;
	} else {
		frequency = ds->deformationWave.frequency;
	}

	if ( frequency == 0 )
	{
		scale = EvalWaveForm( &ds->deformationWave );

		for ( i = 0; i < tess.numVertexes; i++, xyz += 4, normal += 4 )
		{
			VectorScale( normal, scale, offset );

			xyz[0] += offset[0];
			xyz[1] += offset[1];
			xyz[2] += offset[2];
		}
	}
	else
	{
		table = TableForFunc( ds->deformationWave.func );

		for ( i = 0; i < tess.numVertexes; i++, xyz += 4, normal += 4 )
		{
			float off = ( xyz[0] + xyz[1] + xyz[2] ) * ds->deformationSpread;

			scale = WAVEVALUE( table, base, amplitude, phase + off, frequency );

			VectorScale( normal, scale, offset );

			xyz[0] += offset[0];
			xyz[1] += offset[1];
			xyz[2] += offset[2];
		}
	}
}

void RB_CalcDeformWaveNormals( deformStage_t *ds )
{
	int i;
	float	scale;
	float	*xyz = ( float * ) tess.xyz;
	float	*normal = ( float * ) tess.normal;
	float	*table;
	float	base, amplitude, phase, frequency;

	table = TableForFunc( ds->deformationWave.func );

	base = ds->deformationWave.base;
	amplitude = ds->deformationWave.amplitude;
	phase = ds->deformationWave.phase;
	frequency = ds->deformationWave.frequency;

	for ( i = 0; i < tess.numVertexes; i++, xyz += 4, normal += 4 )
	{
		float off = ( xyz[0] + xyz[1] + xyz[2] ) * ds->deformationSpread;

		scale = WAVEVALUE( table, base, amplitude, off + phase, frequency );
		normal[0] += scale * ds->moveVector[0];

		scale = WAVEVALUE( table, base, amplitude, off + phase, frequency );
		normal[1] += scale * ds->moveVector[1];

		scale = WAVEVALUE( table, base, amplitude, off + phase, frequency );
		normal[2] += scale * ds->moveVector[2];

		VectorNormalizeFast( normal );
	}
}

/*
=========================
RB_CalcDeformNormals

Wiggle the normals for wavy environment mapping
=========================
*/
void RB_CalcDeformNormals( deformStage_t *ds ) {
	int i;
	float	scale;
	float	*xyz = ( float * ) tess.xyz;
	float	*normal = ( float * ) tess.normal;

	for ( i = 0; i < tess.numVertexes; i++, xyz += 4, normal += 4 ) {
		scale = 0.98f;
		scale = R_NoiseGet4f( xyz[0] * scale, xyz[1] * scale, xyz[2] * scale,
			backEnd.refdef.floatTime * ds->deformationWave.frequency );
		normal[ 0 ] += ds->deformationWave.amplitude * scale;

		scale = 0.98f;
		scale = R_NoiseGet4f( 100 + xyz[0] * scale, xyz[1] * scale, xyz[2] * scale,
			backEnd.refdef.floatTime * ds->deformationWave.frequency );
		normal[ 1 ] += ds->deformationWave.amplitude * scale;

		scale = 0.98f;
		scale = R_NoiseGet4f( 200 + xyz[0] * scale, xyz[1] * scale, xyz[2] * scale,
			backEnd.refdef.floatTime * ds->deformationWave.frequency );
		normal[ 2 ] += ds->deformationWave.amplitude * scale;

		VectorNormalizeFast( normal );
	}
}

/*
========================
RB_CalcBulgeVertexes

========================
*/
void RB_CalcBulgeVertexes( deformStage_t *ds ) {
	int i;
	const float *st = ( const float * ) tess.texCoords[0];
	float		*xyz = ( float * ) tess.xyz;
	float		*normal = ( float * ) tess.normal;
	float		now;

	now = backEnd.refdef.time * ds->bulgeSpeed * 0.001;

	for ( i = 0; i < tess.numVertexes; i++, xyz += 4, st += 4, normal += 4 ) {
		int		off;
		float scale;

		off = (float)( FUNCTABLE_SIZE / (M_PI*2) ) * ( st[0] * ds->bulgeWidth + now );

		scale = tr.sinTable[ off & FUNCTABLE_MASK ] * ds->bulgeHeight;

		xyz[0] += normal[0] * scale;
		xyz[1] += normal[1] * scale;
		xyz[2] += normal[2] * scale;
	}
}

/*
======================
RB_CalcMoveVertexes

A deformation that can move an entire surface along a wave path
======================
*/
void RB_CalcMoveVertexes( deformStage_t *ds ) {
	int			i;
	float		*xyz;
	float		scale;
	vec3_t		offset;

	scale = EvalWaveForm( &ds->deformationWave );

	VectorScale( ds->moveVector, scale, offset );

	xyz = ( float * ) tess.xyz;
	for ( i = 0; i < tess.numVertexes; i++, xyz += 4 ) {
		VectorAdd( xyz, offset, xyz );
	}
}

/*
=============
DeformText

Change a polygon into a bunch of text polygons
=============
*/
void DeformText( const char *text ) {
	int		i;
	vec3_t	origin, width, height;
	int		len;
	int		ch;
	byte	color[4];
	float	bottom, top;
	vec3_t	mid;

	height[0] = 0;
	height[1] = 0;
	height[2] = -1;
	CrossProduct( tess.normal[0], height, width );

	// find the midpoint of the box
	VectorClear( mid );
	bottom = 999999;
	top = -999999;
	for ( i = 0 ; i < 4 ; i++ ) {
		VectorAdd( tess.xyz[i], mid, mid );
		if ( tess.xyz[i][2] < bottom ) {
			bottom = tess.xyz[i][2];
		}
		if ( tess.xyz[i][2] > top ) {
			top = tess.xyz[i][2];
		}
	}
	VectorScale( mid, 0.25f, origin );

	// determine the individual character size
	height[0] = 0;
	height[1] = 0;
	height[2] = ( top - bottom ) * 0.5f;

	VectorScale( width, height[2] * -0.75f, width );

	// determine the starting position
	len = strlen( text );
	VectorMA( origin, (len-1), width, origin );

	// clear the shader indexes
	tess.numIndexes = 0;
	tess.numVertexes = 0;

	color[0] = color[1] = color[2] = color[3] = 255;

	// draw each character
	for ( i = 0 ; i < len ; i++ ) {
		ch = text[i];
		ch &= 255;

		if ( ch != ' ' ) {
			int		row, col;
			float	frow, fcol, size;

			row = ch>>4;
			col = ch&15;

			frow = row*0.0625f;
			fcol = col*0.0625f;
			size = 0.0625f;

			RB_AddQuadStampExt( origin, width, height, color, fcol, frow, fcol + size, frow + size );
		}
		VectorMA( origin, -2, width, origin );
	}
}

/*
==================
GlobalVectorToLocal
==================
*/
static void GlobalVectorToLocal( const vec3_t in, vec3_t out ) {
	out[0] = DotProduct( in, backEnd.or.axis[0] );
	out[1] = DotProduct( in, backEnd.or.axis[1] );
	out[2] = DotProduct( in, backEnd.or.axis[2] );
}

/*
=====================
AutospriteDeform

Assuming all the triangles for this shader are independant
quads, rebuild them as forward facing sprites
=====================
*/
static void AutospriteDeform( void ) {
	int		i;
	int		oldVerts;
	float	*xyz;
	vec3_t	mid, delta;
	float	radius;
	vec3_t	left, up;
	vec3_t	leftDir, upDir;

	if ( tess.numVertexes & 3 ) {
		ri.Error( ERR_DROP, "Autosprite shader %s had odd vertex count", tess.shader->name );
	}
	if ( tess.numIndexes != ( tess.numVertexes >> 2 ) * 6 ) {
		ri.Error( ERR_DROP, "Autosprite shader %s had odd index count", tess.shader->name );
	}

	oldVerts = tess.numVertexes;
	tess.numVertexes = 0;
	tess.numIndexes = 0;

	if ( backEnd.currentEntity != &tr.worldEntity ) {
		GlobalVectorToLocal( backEnd.viewParms.or.axis[1], leftDir );
		GlobalVectorToLocal( backEnd.viewParms.or.axis[2], upDir );
	} else {
		VectorCopy( backEnd.viewParms.or.axis[1], leftDir );
		VectorCopy( backEnd.viewParms.or.axis[2], upDir );
	}

	for ( i = 0 ; i < oldVerts ; i+=4 ) {
		// find the midpoint
		xyz = tess.xyz[i];

		mid[0] = 0.25 * (xyz[0] + xyz[4] + xyz[8] + xyz[12]);
		mid[1] = 0.25 * (xyz[1] + xyz[5] + xyz[9] + xyz[13]);
		mid[2] = 0.25 * (xyz[2] + xyz[6] + xyz[10] + xyz[14]);

		VectorSubtract( xyz, mid, delta );
		radius = VectorLength( delta ) * 0.707;		// / sqrt(2)

		VectorScale( leftDir, radius, left );
		VectorScale( upDir, radius, up );

		if ( backEnd.viewParms.isMirror ) {
			VectorSubtract( vec3_origin, left, left );
		}

		RB_AddQuadStamp( mid, left, up, tess.vertexColors[i] );
	}
}

static void InterpolateNormal3( vec3_t out, const vec3_t N1, const vec3_t N2, const vec3_t N3, float u, float v )
{
	float	w;

	w = 1.0f - u - v;

	out[0] = w * N1[0] + u * N2[0] + v * N3[0];
	out[1] = w * N1[1] + u * N2[1] + v * N3[1];
	out[2] = w * N1[2] + u * N2[2] + v * N3[2];

	VectorNormalize( out );
}

/*
=====================
Autosprite2Deform

Autosprite2 will pivot a rectangular quad along the center of its long axis
=====================
*/
int edgeVerts[6][2] = {
	{ 0, 1 },
	{ 0, 2 },
	{ 0, 3 },
	{ 1, 2 },
	{ 1, 3 },
	{ 2, 3 }
};

static void Autosprite2Deform( void ) {
	int		i, j, k;
	int		indexes;
	float	*xyz;
	vec3_t	forward;

	if ( tess.numVertexes & 3 ) {
		ri.Printf( PRINT_WARNING, "Autosprite shader %s had odd vertex count", tess.shader->name );
	}
	if ( tess.numIndexes != ( tess.numVertexes >> 2 ) * 6 ) {
		ri.Printf( PRINT_WARNING, "Autosprite shader %s had odd index count", tess.shader->name );
	}

	if ( backEnd.currentEntity != &tr.worldEntity ) {
		GlobalVectorToLocal( backEnd.viewParms.or.axis[0], forward );
	} else {
		VectorCopy( backEnd.viewParms.or.axis[0], forward );
	}

	// this is a lot of work for two triangles...
	// we could precalculate a lot of it is an issue, but it would mess up
	// the shader abstraction
	for ( i = 0, indexes = 0 ; i < tess.numVertexes ; i+=4, indexes+=6 ) {
		float	lengths[2];
		int		nums[2];
		vec3_t	mid[2];
		vec3_t	major, minor;
		float	*v1, *v2;

		// find the midpoint
		xyz = tess.xyz[i];

		// identify the two shortest edges
		nums[0] = nums[1] = 0;
		lengths[0] = lengths[1] = 999999;

		for ( j = 0 ; j < 6 ; j++ ) {
			float	l;
			vec3_t	temp;

			v1 = xyz + 4 * edgeVerts[j][0];
			v2 = xyz + 4 * edgeVerts[j][1];

			VectorSubtract( v1, v2, temp );

			l = DotProduct( temp, temp );
			if ( l < lengths[0] ) {
				nums[1] = nums[0];
				lengths[1] = lengths[0];
				nums[0] = j;
				lengths[0] = l;
			} else if ( l < lengths[1] ) {
				nums[1] = j;
				lengths[1] = l;
			}
		}

		for ( j = 0 ; j < 2 ; j++ ) {
			v1 = xyz + 4 * edgeVerts[nums[j]][0];
			v2 = xyz + 4 * edgeVerts[nums[j]][1];

			mid[j][0] = 0.5f * (v1[0] + v2[0]);
			mid[j][1] = 0.5f * (v1[1] + v2[1]);
			mid[j][2] = 0.5f * (v1[2] + v2[2]);
		}

		// find the vector of the major axis
		VectorSubtract( mid[1], mid[0], major );

		// cross this with the view direction to get minor axis
		CrossProduct( major, forward, minor );
		VectorNormalize( minor );

		// re-project the points
		for ( j = 0 ; j < 2 ; j++ ) {
			float	l;

			v1 = xyz + 4 * edgeVerts[nums[j]][0];
			v2 = xyz + 4 * edgeVerts[nums[j]][1];

			l = 0.5 * sqrt( lengths[j] );

			// we need to see which direction this edge
			// is used to determine direction of projection
			for ( k = 0 ; k < 5 ; k++ ) {
				if ( tess.indexes[ indexes + k ] == ( glIndex_t )( i + edgeVerts[nums[j]][0] )
					&& tess.indexes[ indexes + k + 1 ] == ( glIndex_t )( i + edgeVerts[nums[j]][1] ) ) {
					break;
				}
			}

			if ( k == 5 ) {
				VectorMA( mid[j], l, minor, v1 );
				VectorMA( mid[j], -l, minor, v2 );
			} else {
				VectorMA( mid[j], -l, minor, v1 );
				VectorMA( mid[j], l, minor, v2 );
			}
		}
	}
}

/*
=====================
RB_DeformTessGeometry

=====================
*/
void RB_DeformTessGeometry( void ) {
	int		i;
	deformStage_t	*ds;

	for ( i = 0 ; i < tess.shader->numDeforms ; i++ ) {
		ds = &tess.shader->deforms[ i ];

		switch ( ds->deformation ) {
        case DEFORM_NONE:
            break;
		case DEFORM_NORMALS:
			RB_CalcDeformNormals( ds );
			break;
		case DEFORM_WAVENORMALS:
			RB_CalcDeformWaveNormals( ds );
			break;
		case DEFORM_WAVE:
			RB_CalcDeformVertexes( ds );
			break;
		case DEFORM_BULGE:
			RB_CalcBulgeVertexes( ds );
			break;
		case DEFORM_MOVE:
			RB_CalcMoveVertexes( ds );
			break;
		case DEFORM_PROJECTION_SHADOW:
			RB_ProjectionShadowDeform();
			break;
		case DEFORM_AUTOSPRITE:
			AutospriteDeform();
			break;
		case DEFORM_AUTOSPRITE2:
			Autosprite2Deform();
			break;
		case DEFORM_TEXT0:
		case DEFORM_TEXT1:
		case DEFORM_TEXT2:
		case DEFORM_TEXT3:
		case DEFORM_TEXT4:
		case DEFORM_TEXT5:
		case DEFORM_TEXT6:
		case DEFORM_TEXT7:
			DeformText( backEnd.refdef.text[ds->deformation - DEFORM_TEXT0] );
			break;
		}
	}
}

/*
** RB_CalcColorFromEntity
*/
void RB_CalcColorFromEntity( unsigned char *dstColors )
{
	int	i;
	int *pColors = ( int * ) dstColors;
	int c;
	byte	color[4];

	if ( !backEnd.currentEntity )
		return;

	color[0] = backEnd.currentEntity->e.shaderRGBA[0] * tr.identityLight;
	color[1] = backEnd.currentEntity->e.shaderRGBA[1] * tr.identityLight;
	color[2] = backEnd.currentEntity->e.shaderRGBA[2] * tr.identityLight;
	color[3] = backEnd.currentEntity->e.shaderRGBA[3];
	c = * ( int * ) color;

	for ( i = 0; i < tess.numVertexes; i++, pColors++ )
	{
		*pColors = c;
	}
}

/*
** RB_CalcColorFromOneMinusEntity
*/
void RB_CalcColorFromOneMinusEntity( unsigned char *dstColors )
{
	int	i;
	int *pColors = ( int * ) dstColors;
	unsigned char invModulate[3];
	int c;

	if ( !backEnd.currentEntity )
		return;

	invModulate[0] = 255 - backEnd.currentEntity->e.shaderRGBA[0];
	invModulate[1] = 255 - backEnd.currentEntity->e.shaderRGBA[1];
	invModulate[2] = 255 - backEnd.currentEntity->e.shaderRGBA[2];
	invModulate[3] = 255 - backEnd.currentEntity->e.shaderRGBA[3];	// this trashes alpha, but the AGEN block fixes it

	c = * ( int * ) invModulate;

	for ( i = 0; i < tess.numVertexes; i++, pColors++ )
	{
		*pColors = * ( int * ) invModulate;
	}
}

void RB_CalcColorFromConstant( unsigned char *dstColors, unsigned char *constantColor )
{
	int	i;
	int *pColors = ( int * ) dstColors;

	for ( i = 0; i < tess.numVertexes; i++, pColors++ )
	{
		*pColors = *( int * ) constantColor;
	}
}

void RB_CalcAlphaFromConstant( unsigned char *dstColors, int constantAlpha )
{
	int i;

	for ( i = 0; i < tess.numVertexes; i++, dstColors += 4 )
	{
		dstColors[3] = constantAlpha;
	}
}

void RB_CalcAlphaFromDot( unsigned char *colors, float alphaMin, float alphaMax )
{
	int		i;
	vec3_t	viewInModel;
	float	f;
	USES_CLAMP_ZERO;

	for ( i = 0; i < tess.numVertexes; i++, colors += 4 ) {
		VectorSubtract( backEnd.or.viewOrigin, tess.xyz[i], viewInModel );
		VectorNormalizeFast( viewInModel );
		f = DotProduct( viewInModel, tess.normal[i] );
		ClampZero( f );
		colors[3] = ( ( alphaMax - alphaMin ) * f + alphaMin ) * 255;
	}
}

void RB_CalcAlphaFromOneMinusDot( unsigned char *colors, float alphaMin, float alphaMax )
{
	int		i;
	vec3_t	viewInModel;
	float	f;
	USES_CLAMP_ZERO;

	for ( i = 0; i < tess.numVertexes; i++, colors += 4 ) {
		VectorSubtract( backEnd.or.viewOrigin, tess.xyz[i], viewInModel );
		VectorNormalizeFast( viewInModel );
		f = 1.0 - DotProduct( viewInModel, tess.normal[i] );
		f *= f;
		SetHighestFloat( f, 1 );
		colors[3] = ( ( alphaMax - alphaMin ) * f + alphaMin ) * 255;
	}
}

/*
** RB_CalcAlphaFromEntity
*/
void RB_CalcAlphaFromEntity( unsigned char *dstColors )
{
	int	i;

	if ( !backEnd.currentEntity )
		return;

	dstColors += 3;

	for ( i = 0; i < tess.numVertexes; i++, dstColors += 4 )
	{
		*dstColors = backEnd.currentEntity->e.shaderRGBA[3];
	}
}

/*
** RB_CalcAlphaFromOneMinusEntity
*/
void RB_CalcAlphaFromOneMinusEntity( unsigned char *dstColors )
{
	int	i;

	if ( !backEnd.currentEntity )
		return;

	dstColors += 3;

	for ( i = 0; i < tess.numVertexes; i++, dstColors += 4 )
	{
		*dstColors = 0xff - backEnd.currentEntity->e.shaderRGBA[3];
	}
}

void RB_CalcModulateRGBAsByFog_Alpha( unsigned char *colors ) {
	int		i;

	for ( i = 0; i < tess.numVertexes; i++, colors += 4 ) {
		float f = 1.0 - tess.alphaFogDensities[i];
		colors[0] *= f;
		colors[1] *= f;
		colors[2] *= f;
		colors[3] *= f;
	}
}

void RB_CalcModulateColorsByFog_Alpha( unsigned char *colors ) {
	int		i;

	for ( i = 0; i < tess.numVertexes; i++, colors += 4 ) {
		float f = 1.0 - tess.alphaFogDensities[i];
		colors[0] *= f;
		colors[1] *= f;
		colors[2] *= f;
	}
}

void RB_CalcModulateAlphasByFog_Alpha( unsigned char *colors ) {
	int		i;

	for ( i = 0; i < tess.numVertexes; i++, colors += 4 ) {
		float f = 1.0 - tess.alphaFogDensities[i];
		colors[3] *= f;
	}
}

#ifdef ALICE_VITA
#include "tr_vita_fogblend.h"
#endif

void RB_CalcAlphaFogBlend( unsigned char *colors ) {
	fog_t		*fog;
	int			i;

	if ( tess.fogNum == GLFOG_FOGNUM ) {
		fog = &backEnd.viewParms.farplane_fog;
	} else {
		fog = tr.world->fogs + tess.fogNum;
	}

	i = 0;
#ifdef ALICE_VITA
	if ( colors == (unsigned char *)tess.svars.colors && tess.numVertexes >= 8 ) {
		i = R_VitaFogBlend( tess.numVertexes, tess.alphaFogDensities, fog->colorInt, colors );
		colors += i * 4;
	}
#endif
	for ( ; i < tess.numVertexes; i++, colors += 4 ) {
		* ( int * )colors = fog->colorInt;
		colors[3] = tess.alphaFogDensities[i] * 255.0;
	}
}

#ifdef ALICE_VITA
#include "tr_vita_farplane.h"
#endif

void RB_CalcAlphaFogFarPlaneDensities( void )
{
	int		i;
	vec3_t	diff;
	float	ooend;
	float	dist;
	float	*xyz;
	float	a;
	USES_CLAMP_ZERO;

	ooend = backEnd.viewParms.farplane_invDistance;
	tess.numFarplaneFoggedVertexes = 0;

	i = 0;
#ifdef ALICE_VITA
	i = R_VitaFarplane( tess.numVertexes, ooend, backEnd.or.viewOrigin, tess.xyz,
	                   tess.alphaFogDensities, &tess.numFarplaneFoggedVertexes );
#endif
	xyz = (float *)( tess.xyz + i );
	for ( ; i < tess.numVertexes; i++, xyz += 4 ) {
		VectorSubtract( xyz, backEnd.or.viewOrigin, diff );
		dist = DotProduct( diff, diff );
		a = dist * Q_rsqrt( dist ) * ooend;
		if ( a >= 1.0f ) {
			tess.numFarplaneFoggedVertexes++;
		}
		SetHighestFloat( a, 1.0 );
		tess.alphaFogDensities[i] = a;
	}
}

void RB_CalcFarplaneFogTexCoords( float *st, int bundle )
{
	int		i;
	vec3_t	diff;
	float	scale;
	float	*xyz;

	scale = backEnd.viewParms.farplane_invDistance * 0.25f;

	xyz = tess.xyz[0];
	for ( i = 0; i < tess.numVertexes; i++, xyz += 4, st += 2 ) {
		VectorSubtract( xyz, backEnd.or.viewOrigin, diff );
		if ( bundle ) {
			st[0] = 0.5f + diff[2] * scale;
			st[1] = 0.5f;
		} else {
			st[0] = 0.5f + diff[0] * scale;
			st[1] = 0.5f + diff[1] * scale;
		}
	}
}

/*
** RB_CalcWaveColor
*/
void RB_CalcWaveColor( const waveForm_t *wf, unsigned char *dstColors, unsigned char *constantColor )
{
	int i;
	int v;
	float glow;
	int *colors = ( int * ) dstColors;
	byte	color[4];


  if ( wf->func == GF_NOISE ) {
		glow = wf->base + R_NoiseGet4f( 0, 0, 0, ( backEnd.refdef.floatTime + wf->phase ) * wf->frequency ) * wf->amplitude;
	} else {
		glow = EvalWaveForm( wf ) * tr.identityLight;
	}

	if ( glow < 0 ) {
		glow = 0;
	}
	else if ( glow > 1 ) {
		glow = 1;
	}

	if ( constantColor ) {
		color[0] = constantColor[0] * glow;
		color[1] = constantColor[1] * glow;
		color[2] = constantColor[2] * glow;
	} else {
		v = myftol( 255 * glow );
		color[0] = color[1] = color[2] = v;
	}
	color[3] = 255;
	v = *(int *)color;

	for ( i = 0; i < tess.numVertexes; i++, colors++ ) {
		*colors = v;
	}
}

/*
** RB_CalcWaveAlpha
*/
void RB_CalcWaveAlpha( const waveForm_t *wf, unsigned char *dstColors )
{
	int i;
	int v;
	float glow;

	if ( wf->func == GF_NOISE ) {
		glow = wf->base + R_NoiseGet4f( 0, 0, 0, ( backEnd.refdef.floatTime + wf->phase ) * wf->frequency ) * wf->amplitude;
	} else {
		glow = EvalWaveFormClamped( wf );
	}

	if ( glow < 0 ) {
		glow = 0;
	}
	else if ( glow > 1 ) {
		glow = 1;
	}

	v = 255 * glow;

	for ( i = 0; i < tess.numVertexes; i++, dstColors += 4 )
	{
		dstColors[3] = v;
	}
}

void RB_CalcAlphaFogDensities( void )
{
	int			i;
	float		*v;
	float		endDensity, l, a;
	float		startDensity;
	qboolean	eyeOutside;
	fog_t		*fog;
	float		*xyz;
	vec4_t		density;
	USES_CLAMP_ZERO;

	if ( tess.fogNum == GLFOG_FOGNUM ) {
		RB_CalcAlphaFogFarPlaneDensities();
		return;
	}

	fog = tr.world->fogs + tess.fogNum;

	if ( fog->parms.fogGen.func ) {
		a = EvalWaveForm( &fog->parms.fogGen );
		SetLowestFloat( a, 1.0 );
		fog->tcScale = 8.0 / a;
	}

	// rotate the gradient vector for this orientation
	density[0] = fog->surface[0] * backEnd.or.axis[0][0] +
		fog->surface[1] * backEnd.or.axis[0][1] + fog->surface[2] * backEnd.or.axis[0][2];
	density[1] = fog->surface[0] * backEnd.or.axis[1][0] +
		fog->surface[1] * backEnd.or.axis[1][1] + fog->surface[2] * backEnd.or.axis[1][2];
	density[2] = fog->surface[0] * backEnd.or.axis[2][0] +
		fog->surface[1] * backEnd.or.axis[2][1] + fog->surface[2] * backEnd.or.axis[2][2];
	density[3] = fog->surface[3] - DotProduct( fog->surface, backEnd.or.origin );

	// scale the fog vectors based on the fog's thickness
	density[0] *= fog->tcScale;
	density[1] *= fog->tcScale;
	density[2] *= fog->tcScale;
	density[3] *= fog->tcScale;

	startDensity = DotProduct( backEnd.or.viewOrigin, density ) - density[3];

	if ( startDensity < 0 ) {
		eyeOutside = qtrue;
	} else {
		eyeOutside = qfalse;
	}

	i = 0;
	if ( eyeOutside ) {
		for ( i = 0, v = tess.xyz[0]; i < tess.numVertexes; i++, v += 4 ) {
			vec3_t	inside;

			endDensity = ( DotProduct( v, density ) ) - density[3];
			if ( endDensity < 0 ) {
				tess.alphaFogDensities[i] = 0;
				continue;
			}
			VectorSubtract( backEnd.or.viewOrigin, v, inside );
			l = ( DotProduct( inside, inside ) );
			l *= Q_rsqrt( l );
			a = l * endDensity * ( 0.5 * endDensity + 0.0 ) / ( endDensity - startDensity );
			SetHighestFloat( a, 1.0 );
			tess.alphaFogDensities[i] = a;
		}
	} else {
		for ( xyz = tess.xyz[0]; i < tess.numVertexes; i++, xyz += 4 ) {
			vec3_t	inside;

			endDensity = DotProduct( xyz, density ) - density[3];
			if ( endDensity < 0 ) {
				tess.alphaFogDensities[i] = 0;
				continue;
			}
			VectorSubtract( backEnd.or.viewOrigin, xyz, inside );
			l = DotProduct( inside, inside );
			l *= Q_rsqrt( l );
			a = l * 0.5 * ( endDensity + startDensity );
			SetHighestFloat( a, 1.0 );
			tess.alphaFogDensities[i] = a;
		}
	}
}

float	fogTexCoords[SHADER_MAX_VERTEXES][2];

/*
** RB_CalcModulateColorsByFog
*/
void RB_CalcModulateColorsByFog( unsigned char *colors ) {
	int		i;

	// calculate texcoords so we can derive density
	// this is not wasted, because it would only have
	// been previously called if the surface was opaque
	RB_CalcFogTexCoords( fogTexCoords[0] );

	for ( i = 0; i < tess.numVertexes; i++, colors += 4 ) {
		float f = 1.0 - R_FogFactor( fogTexCoords[i][0], fogTexCoords[i][1] );
		colors[0] *= f;
		colors[1] *= f;
		colors[2] *= f;
	}
}

/*
** RB_CalcModulateAlphasByFog
*/
void RB_CalcModulateAlphasByFog( unsigned char *colors ) {
	int		i;

	// calculate texcoords so we can derive density
	// this is not wasted, because it would only have
	// been previously called if the surface was opaque
	RB_CalcFogTexCoords( fogTexCoords[0] );

	for ( i = 0; i < tess.numVertexes; i++, colors += 4 ) {
		float f = 1.0 - R_FogFactor( fogTexCoords[i][0], fogTexCoords[i][1] );
		colors[3] *= f;
	}
}

/*
** RB_CalcModulateRGBAsByFog
*/
void RB_CalcModulateRGBAsByFog( unsigned char *colors ) {
	int		i;

	// calculate texcoords so we can derive density
	// this is not wasted, because it would only have
	// been previously called if the surface was opaque
	RB_CalcFogTexCoords( fogTexCoords[0] );

	for ( i = 0; i < tess.numVertexes; i++, colors += 4 ) {
		float f = 1.0 - R_FogFactor( fogTexCoords[i][0], fogTexCoords[i][1] );
		colors[0] *= f;
		colors[1] *= f;
		colors[2] *= f;
		colors[3] *= f;
	}
}

/*
========================
RB_CalcFogTexCoords

To do the clipped fog plane really correctly, we should use
projected textures, but I don't trust the drivers and it
doesn't fit our shader data.
========================
*/
void RB_CalcFogTexCoords( float *st ) {
	int			i;
	float		*v;
	float		s, t;
	float		eyeT;
	float		level;
	qboolean	eyeOutside;
	fog_t		*fog;
	vec3_t		local;
	vec4_t		fogDistanceVector, fogDepthVector;

	fog = tr.world->fogs + tess.fogNum;

	if ( fog->parms.fogGen.func ) {
		level = EvalWaveForm( &fog->parms.fogGen );
		if ( level < 1.0 ) {
			level = 1.0;
		}
		fog->tcScale = 8.0 / level;
	}

	// all fogging distance is based on world Z units
	VectorSubtract( backEnd.or.origin, backEnd.viewParms.or.origin, local );
	fogDistanceVector[0] = -backEnd.or.modelMatrix[2];
	fogDistanceVector[1] = -backEnd.or.modelMatrix[6];
	fogDistanceVector[2] = -backEnd.or.modelMatrix[10];
	fogDistanceVector[3] = DotProduct( local, backEnd.viewParms.or.axis[0] );

	// scale the fog vectors based on the fog's thickness
	fogDistanceVector[0] *= fog->tcScale;
	fogDistanceVector[1] *= fog->tcScale;
	fogDistanceVector[2] *= fog->tcScale;
	fogDistanceVector[3] *= fog->tcScale;

	// rotate the gradient vector for this orientation
	if ( fog->hasSurface ) {
		fogDepthVector[0] = fog->surface[0] * backEnd.or.axis[0][0] +
			fog->surface[1] * backEnd.or.axis[0][1] + fog->surface[2] * backEnd.or.axis[0][2];
		fogDepthVector[1] = fog->surface[0] * backEnd.or.axis[1][0] +
			fog->surface[1] * backEnd.or.axis[1][1] + fog->surface[2] * backEnd.or.axis[1][2];
		fogDepthVector[2] = fog->surface[0] * backEnd.or.axis[2][0] +
			fog->surface[1] * backEnd.or.axis[2][1] + fog->surface[2] * backEnd.or.axis[2][2];
		fogDepthVector[3] = -fog->surface[3] + DotProduct( backEnd.or.origin, fog->surface );

		eyeT = DotProduct( backEnd.or.viewOrigin, fogDepthVector ) + fogDepthVector[3];
	} else {
		eyeT = 1;	// non-surface fog always has eye inside
	}

	// see if the viewpoint is outside
	// this is needed for clipping distance even for constant fog

	if ( eyeT < 0 ) {
		eyeOutside = qtrue;
	} else {
		eyeOutside = qfalse;
	}

	fogDistanceVector[3] += 1.0/512;

	// calculate density for each point
	for (i = 0 ; i < tess.numVertexes ; i++) {
		v = tess.xyz[i];
		// calculate the length in fog
		s = DotProduct( v, fogDistanceVector ) + fogDistanceVector[3];
		t = DotProduct( v, fogDepthVector ) + fogDepthVector[3];

		// partially clipped fogs use the T axis
		if ( eyeOutside ) {
			if ( t < 1.0 ) {
				t = 1.0/32;	// point is outside, so no fogging
			} else {
				t = 1.0/32 + 30.0/32 * t / ( t - eyeT );	// cut the distance at the fog plane
			}
		} else {
			if ( t < 0 ) {
				t = 1.0/32;	// point is outside, so no fogging
			} else {
				t = 31.0/32;
			}
		}

		st[0] = s;
		st[1] = t;
		st += 2;
	}
}

#ifdef ALICE_VITA
#include "tr_vita_env.h"
#endif

/*
** RB_CalcEnvironmentTexCoords
*/
void RB_CalcEnvironmentTexCoords( float *st )
{
	int			i;
	float		*v, *normal;
	vec3_t		viewer, reflected;
	float		d;

	i = 0;
#ifdef ALICE_VITA
	if ( st == tess.svars.texcoords[0][0] || st == tess.svars.texcoords[1][0] )
		i = R_VitaEnvCoords( tess.numVertexes, backEnd.or.viewOrigin, tess.xyz, tess.normal, st );
#endif
	v = (float *)( tess.xyz + i );
	normal = (float *)( tess.normal + i );
	if ( i ) st += 2 * i;

	for ( ; i < tess.numVertexes ; i++, v += 4, normal += 4, st += 2 )
	{
		VectorSubtract (backEnd.or.viewOrigin, v, viewer);
		VectorNormalizeFast (viewer);

		d = DotProduct (normal, viewer);

		reflected[0] = normal[0]*2*d - viewer[0];
		reflected[1] = normal[1]*2*d - viewer[1];
		reflected[2] = normal[2]*2*d - viewer[2];

		st[0] = 0.5 + reflected[1] * 0.5;
		st[1] = 0.5 - reflected[2] * 0.5;
	}
}

/*
** RB_CalcTurbulentTexCoords
*/
void RB_CalcTurbulentTexCoords( const waveForm_t *wf, float *st )
{
	int i;
	float now;

	now = ( wf->phase + backEnd.refdef.floatTime * wf->frequency );

	for ( i = 0; i < tess.numVertexes; i++, st += 2 )
	{
		float s = st[0];
		float t = st[1];

		st[0] = s + tr.sinTable[ ( ( int ) ( ( ( tess.xyz[i][0] + tess.xyz[i][2] )* 1.0/128 * 0.125 + now ) * FUNCTABLE_SIZE ) ) & ( FUNCTABLE_MASK ) ] * wf->amplitude;
		st[1] = t + tr.sinTable[ ( ( int ) ( ( tess.xyz[i][1] * 1.0/128 * 0.125 + now ) * FUNCTABLE_SIZE ) ) & ( FUNCTABLE_MASK ) ] * wf->amplitude;
	}
}

/*
** RB_CalcScaleTexCoords
*/
void RB_CalcScaleTexCoords( const float scale[2], float *st )
{
	int i;

	for ( i = 0; i < tess.numVertexes; i++, st += 2 )
	{
		st[0] *= scale[0];
		st[1] *= scale[1];
	}
}

void RB_CalcOffsetTexCoords( const float *offset, float *st )
{
	int i;
	float offsetS, offsetT;

	if ( offset[0] == SHADER_FROM_ENTITY ) {
		offsetS = backEnd.currentEntity->e.shader_data[ 0 ] * ( 1.0 / 16384.0 );
	} else {
		offsetS = offset[0];
	}
	if ( offset[1] == SHADER_FROM_ENTITY ) {
		offsetT = backEnd.currentEntity->e.shader_data[ 1 ];
		offsetT *= ( 1.0 / 16384.0 );
	} else {
		offsetT = offset[1];
	}

	for ( i = 0; i < tess.numVertexes; i++, st += 2 )
	{
		st[0] += offsetS;
		st[1] += offsetT;
	}
}

void RB_CalcParallaxTexCoords( const float *rate, float *st )
{
	int i;
	float offsetS, offsetT;

	offsetS = rate[0] * backEnd.refdef.vieworg[0];
	offsetT = rate[1] * backEnd.refdef.vieworg[1];

	for ( i = 0; i < tess.numVertexes; i++, st += 2 )
	{
		st[0] += offsetS;
		st[1] += offsetT;
	}
}

vec3_t	rb_baseaxis[18] =
{
{0,0,1}, {1,0,0}, {0,-1,0},			// floor
{0,0,-1}, {1,0,0}, {0,-1,0},		// ceiling
{1,0,0}, {0,1,0}, {0,0,-1},			// west wall
{-1,0,0}, {0,1,0}, {0,0,-1},		// east wall
{0,1,0}, {1,0,0}, {0,0,-1},			// south wall
{0,-1,0}, {1,0,0}, {0,0,-1}			// north wall
};

void RB_TextureAxisFromPlane( const vec3_t normal, vec3_t xv, vec3_t yv )
{
	int		bestaxis;
	float	dot,best;
	int		i;

	if ( normal[0] == 1.0f )
	{
		bestaxis = 2;
	}
	else if ( normal[0] == -1.0f )
	{
		bestaxis = 3;
	}
	else if ( normal[1] == 1.0f )
	{
		bestaxis = 4;
	}
	else if ( normal[1] == -1.0f )
	{
		bestaxis = 5;
	}
	else if ( normal[2] == 1.0f )
	{
		bestaxis = 0;
	}
	else if ( normal[2] == -1.0f )
	{
		bestaxis = 1;
	}
	else
	{
		best = 0;
		bestaxis = 0;

		for (i=0 ; i<6 ; i++)
		{
			dot = DotProduct (normal, rb_baseaxis[i*3]);
			if (dot > best)
			{
				best = dot;
				bestaxis = i;
			}
		}
	}

	VectorCopy (rb_baseaxis[bestaxis*3+1], xv);
	VectorCopy (rb_baseaxis[bestaxis*3+2], yv);
}

void RB_QuakeTextureVecs( const vec3_t normal, const float scale[2], vec3_t mappingVecs[2] )
{
	RB_TextureAxisFromPlane( normal, mappingVecs[0], mappingVecs[1] );
	mappingVecs[0][0] *= scale[0];
	mappingVecs[0][1] *= scale[0];
	mappingVecs[0][2] *= scale[0];
	mappingVecs[1][0] *= scale[1];
	mappingVecs[1][1] *= scale[1];
	mappingVecs[1][2] *= scale[1];
}

void RB_CalcMacroTexCoords( const float *rate, float *st )
{
	int		i;
	vec3_t	vecs[2];
	float	width, height;
	image_t	*image;

	image = tess.shader->stages[0]->bundle[0].image[0];
	width = image->uploadWidth;
	height = image->uploadHeight;

	for ( i = 0; i < tess.numVertexes; i++, st += 2 ) {
		RB_QuakeTextureVecs( tess.normal[i], rate, vecs );
		st[0] = DotProduct( tess.xyz[i], vecs[0] ) / width;
		st[1] = DotProduct( tess.xyz[i], vecs[1] ) / height;
	}
}

/*
** RB_CalcScrollTexCoords
*/
void RB_CalcScrollTexCoords( const float scrollSpeed[2], float *st )
{
	int i;
	float timeScale = backEnd.refdef.floatTime;
	float adjustedScrollS, adjustedScrollT;

	if ( scrollSpeed[0] == SHADER_FROM_ENTITY ) {
		adjustedScrollS = backEnd.currentEntity->e.shader_data[ 0 ];
		adjustedScrollS = adjustedScrollS * ( 1.0 / 2048.0 ) * timeScale;
	} else {
		adjustedScrollS = scrollSpeed[0] * timeScale;
	}
	if ( scrollSpeed[1] == SHADER_FROM_ENTITY ) {
		adjustedScrollT = backEnd.currentEntity->e.shader_data[ 1 ];
		adjustedScrollT = adjustedScrollT * ( 1.0 / 2048.0 ) * timeScale;
	} else {
		adjustedScrollT = scrollSpeed[1] * timeScale;
	}

	// clamp so coordinates don't continuously get larger, causing problems
	// with hardware limits
	adjustedScrollS = adjustedScrollS - floor( adjustedScrollS );
	adjustedScrollT = adjustedScrollT - floor( adjustedScrollT );

	for ( i = 0; i < tess.numVertexes; i++, st += 2 )
	{
		st[0] += adjustedScrollS;
		st[1] += adjustedScrollT;
	}
}

/*
** RB_CalcTransformTexCoords
*/
void RB_CalcTransformTexCoords( const texModInfo_t *tmi, float *st  )
{
	int i;

	for ( i = 0; i < tess.numVertexes; i++, st += 2 )
	{
		float s = st[0];
		float t = st[1];

		st[0] = s * tmi->matrix[0][0] + t * tmi->matrix[1][0] + tmi->translate[0];
		st[1] = s * tmi->matrix[0][1] + t * tmi->matrix[1][1] + tmi->translate[1];
	}
}

/*
** RB_CalcRotateTexCoords
*/
void RB_CalcRotateTexCoords( float degsPerSecond, float *st )
{
	float timeScale = backEnd.refdef.floatTime;
	float degs;
	int index;
	float sinValue, cosValue;
	texModInfo_t tmi;

	if ( degsPerSecond == SHADER_FROM_ENTITY ) {
		degs = -( backEnd.currentEntity->e.shader_data[ 0 ] * ( 1.0 / 64.0 ) * timeScale );
	} else {
		degs = -degsPerSecond * timeScale;
	}
	index = degs * ( FUNCTABLE_SIZE / 360.0f );

	sinValue = tr.sinTable[ index & FUNCTABLE_MASK ];
	cosValue = tr.sinTable[ ( index + FUNCTABLE_SIZE / 4 ) & FUNCTABLE_MASK ];

	tmi.matrix[0][0] = cosValue;
	tmi.matrix[1][0] = -sinValue;
	tmi.translate[0] = 0.5 - 0.5 * cosValue + 0.5 * sinValue;

	tmi.matrix[0][1] = sinValue;
	tmi.matrix[1][1] = cosValue;
	tmi.translate[1] = 0.5 - 0.5 * sinValue - 0.5 * cosValue;

	RB_CalcTransformTexCoords( &tmi, st );
}

#ifdef ALICE_VITA
#include "tr_vita_tiki.h"
#include "tr_vita_skin.h"
#include "tr_vita_face.h"
#include "tr_vita_pose.h"
#endif

void RB_LerpTikiVertexes( tikiSurface_t *surf, tikiSurface_t *oldsurf, tikiFrame_t *frame, tikiFrame_t *oldframe,
	float backlerp, vec3_t lerpMove, float scale, int render_count )
{
	tikiSurface_t *surf_a = surf;
	tikiFrame_t *frame_a = frame;
	unsigned short	*oldXyz, *newXyz;
	short	*oldNormals, *newNormals;
	float	*outXyz, *outNormal;
	vec3_t	oldXyzScale, newXyzScale;
	float	oldNormalScale, frontlerp;
	int		vertNum;
	unsigned lat, lng;

	outXyz = tess.xyz[tess.numVertexes];
	outNormal = tess.normal[tess.numVertexes];

	newXyz = (unsigned short *)((byte *)surf + surf_a->ofsXyzNormals)
		+ (backEnd.currentEntity->e.frame * surf->numVerts * 4);
	newNormals = (short *)newXyz + 3;

	frontlerp = 1.0 - backlerp;
	newXyzScale[0] = frame_a->scale[0] * frontlerp * scale;
	newXyzScale[1] = frame->scale[1] * frontlerp * scale;
	newXyzScale[2] = frame->scale[2] * frontlerp * scale;

	if ( backlerp == 0 ) {
#ifdef ALICE_VITA
		const unsigned short *packed = newXyz;
		float *positions = outXyz, *normals = outNormal;
		vitaTikiTransform_t transform;
		VectorCopy( newXyzScale, transform.scale );
		VectorCopy( lerpMove, transform.move );
		VectorScale( frame->offset, scale, transform.offset );
		const vitaTikiVertex_t *cached = R_VitaTikiLookup( packed, render_count, &transform );
#ifndef ALICE_VITA_VERIFY_TIKI
		if ( cached ) {
			R_VitaTikiRestore( cached, render_count, positions, normals );
			return;
		}
#endif
#endif
		//
		// just copy the vertexes
		//
		for (vertNum=0 ; vertNum < render_count ; vertNum++,
			newXyz += 4, newNormals += 4,
			outXyz += 4, outNormal += 4)
		{

			outXyz[0] = ( newXyz[0] * newXyzScale[0] + lerpMove[0] ) + frame->offset[0] * scale;
			outXyz[1] = newXyz[1] * newXyzScale[1] + lerpMove[1] + ( frame->offset[1] * scale );
			outXyz[2] = newXyz[2] * newXyzScale[2] + lerpMove[2] + frame->offset[2] * scale;

			lat = ( newNormals[0] >> 8 ) & 0xff;
			lng = ( newNormals[0] & 0xff );
			lat *= (FUNCTABLE_SIZE/256);
			lng *= (FUNCTABLE_SIZE/256);

			// decode X as cos( lat ) * sin( long )
			// decode Y as sin( lat ) * sin( long )
			// decode Z as cos( long )

			outNormal[0] = tr.sinTable[(lat+(FUNCTABLE_SIZE/4))&FUNCTABLE_MASK] * tr.sinTable[lng];
			outNormal[1] = tr.sinTable[lat] * tr.sinTable[lng];
			outNormal[2] = tr.sinTable[(lng+(FUNCTABLE_SIZE/4))&FUNCTABLE_MASK];
		}
#ifdef ALICE_VITA
#ifdef ALICE_VITA_VERIFY_TIKI
		if ( cached ) {
			static unsigned verified;
			for ( int i = 0; i < render_count; ++i ) {
				if ( memcmp( cached[i].xyz, positions + 4*i, sizeof(vec3_t) ) ||
				     memcmp( cached[i].normal, normals + 4*i, sizeof(vec3_t) ) )
					ri.Error( ERR_FATAL, "TIKI pose mismatch at vertex %d", i );
				if ( !(++verified & 131071u) )
					ri.Printf( PRINT_ALL, "TIKI PROOF: vertices=%u\n", verified );
			}
			return;
		}
#endif
		R_VitaTikiRemember( packed, render_count, &transform, positions, normals );
#endif
	} else {
		//
		// interpolate and copy the vertex and normal
		//
		oldXyz = (unsigned short *)((byte *)oldsurf + oldsurf->ofsXyzNormals)
			+ (backEnd.currentEntity->e.oldframe * oldsurf->numVerts * 4);
		oldNormals = (short *)oldXyz + 3;

		oldNormalScale = backlerp;
		oldXyzScale[0] = oldframe->scale[0] * backlerp * scale;
		lerpMove[0] += oldframe->offset[0] * ( backlerp * scale ) + frame->offset[0] * ( frontlerp * scale );
		oldXyzScale[1] = oldframe->scale[1] * backlerp * scale;
		lerpMove[1] += oldframe->offset[1] * ( backlerp * scale ) + frame->offset[1] * ( frontlerp * scale );
		oldXyzScale[2] = oldframe->scale[2] * backlerp * scale;
		lerpMove[2] += oldframe->offset[2] * ( backlerp * scale ) + frame->offset[2] * ( frontlerp * scale );
#ifdef ALICE_VITA
		if ( R_VitaReadBlend( newXyz, oldXyz, newXyzScale, oldXyzScale, lerpMove, frontlerp, backlerp,
		                     render_count, tess.xyz + tess.numVertexes, tess.normal + tess.numVertexes ) ) {
			return;
		}
#endif

		for (vertNum=0 ; vertNum < render_count ; vertNum++,
			oldXyz += 4, newXyz += 4, oldNormals += 4, newNormals += 4,
			outXyz += 4, outNormal += 4)
		{
			vec3_t uncompressedOldNormal, uncompressedNewNormal;

			// interpolate the xyz
			outXyz[0] = oldXyz[0] * oldXyzScale[0] + lerpMove[0] + newXyz[0] * newXyzScale[0];
			outXyz[1] = oldXyz[1] * oldXyzScale[1] + lerpMove[1] + newXyz[1] * newXyzScale[1];
			outXyz[2] = oldXyz[2] * oldXyzScale[2] + lerpMove[2] + newXyz[2] * newXyzScale[2];

			// FIXME: interpolate lat/long instead?
			lat = ( newNormals[0] >> 8 ) & 0xff;
			lng = ( newNormals[0] & 0xff );
			lat *= 4;
			lng *= 4;
			uncompressedNewNormal[0] = tr.sinTable[(lat+(FUNCTABLE_SIZE/4))&FUNCTABLE_MASK] * tr.sinTable[lng];
			uncompressedNewNormal[1] = tr.sinTable[lat] * tr.sinTable[lng];
			uncompressedNewNormal[2] = tr.sinTable[(lng+(FUNCTABLE_SIZE/4))&FUNCTABLE_MASK];

			lat = ( oldNormals[0] >> 8 ) & 0xff;
			lng = ( oldNormals[0] & 0xff );
			lat *= 4;
			lng *= 4;

			uncompressedOldNormal[0] = tr.sinTable[(lat+(FUNCTABLE_SIZE/4))&FUNCTABLE_MASK] * tr.sinTable[lng];
			uncompressedOldNormal[1] = tr.sinTable[lat] * tr.sinTable[lng];
			uncompressedOldNormal[2] = tr.sinTable[(lng+(FUNCTABLE_SIZE/4))&FUNCTABLE_MASK];

			outNormal[0] = uncompressedOldNormal[0] * oldNormalScale + uncompressedNewNormal[0] * frontlerp;
			outNormal[1] = uncompressedOldNormal[1] * oldNormalScale + uncompressedNewNormal[1] * frontlerp;
			outNormal[2] = uncompressedOldNormal[2] * oldNormalScale + uncompressedNewNormal[2] * frontlerp;

#ifndef ALICE_VITA
			VectorNormalize (outNormal);
#endif
		}
#ifdef ALICE_VITA
		vec4_t *normals = tess.normal + tess.numVertexes;
#ifdef ALICE_VITA_VERIFY_TIKI
		static unsigned verifiedNormals;
		for ( int i = 0; i < render_count; i += 4 ) {
			vec3_t reference[4];
			int n = render_count - i < 4 ? render_count - i : 4;
			for ( int j = 0; j < n; ++j ) {
				VectorCopy( normals[i+j], reference[j] );
				VectorNormalize( reference[j] );
			}
			R_VitaNormalizeNormals( normals + i, n, 1 );
			for ( int j = 0; j < n; ++j ) {
				if ( memcmp( reference[j], normals[i+j], sizeof(vec3_t) ) )
					ri.Error( ERR_FATAL, "TIKI normal mismatch at vertex %d", i+j );
				if ( !(++verifiedNormals & 65535u) )
					ri.Printf( PRINT_ALL, "TIKI NORMALS: verified=%u\n", verifiedNormals );
			}
		}
#else
		R_VitaNormalizeNormals( normals, render_count, 1 );
#endif
#endif
	}
}

#ifdef ALICE_VITA
#include <arm_neon.h>
// These three buffers are disjoint. Leave the second coordinate pair
// (used by other stages) untouched, as in the original TIKI loop.
static inline void R_VitaTikiAttributes( int count, const float *source, const byte *rgba,
                                         vec2_t (*uv)[2], color4ub_t *colors ) {
	unsigned color;
	memcpy( &color, rgba, sizeof(color) );
	uint8x16_t packed = vreinterpretq_u8_u32( vdupq_n_u32( color ) );
	int i = 0;
	for ( ; count - i >= 4; i += 4 ) {
		float32x4_t a = vld1q_f32( source + 2*i );
		float32x4_t b = vld1q_f32( source + 2*i + 4 );
		vst1_f32( uv[i][0], vget_low_f32( a ) );
		vst1_f32( uv[i+1][0], vget_high_f32( a ) );
		vst1_f32( uv[i+2][0], vget_low_f32( b ) );
		vst1_f32( uv[i+3][0], vget_high_f32( b ) );
		vst1q_u8( (byte *)colors + 4*i, packed );
	}
	for ( ; i < count; ++i ) {
		vst1_f32( uv[i][0], vld1_f32( source + 2*i ) );
		memcpy( colors[i], &color, sizeof(color) );
	}
}
#endif

void RB_TikiMesh( tiki_tess_data_t *tiki_tess ) {
	int				i;
	trRefEntity_t	*ent;
	dtiki_t			*tiki;
	tikiFrame_t		*newFrame, *oldFrame;
	tikiSurface_t	*surface, *oldSurface;
	float			backlerp;
	float			tiki_scale;
	vec3_t			tiki_localorigin;
	int				numVerts;
	int				indexes;
	int				*triangles;
	int				*collapseMap;
	glIndex_t		*tessIndexes;
	float			*texCoords;
	int				collapse[4800];

	ent = backEnd.currentEntity;
	tiki = ent->e.tiki;
	oldFrame = ( tikiFrame_t * )ent->e.of;
	newFrame = ( tikiFrame_t * )ent->e.nf;
	if ( !tiki || !oldFrame || !newFrame ) {
		return;
	}

	surface = tiki_tess->surface;
	oldSurface = tiki_tess->oldSurface;

	if ( r_lerpmodels->integer && ( surface != oldSurface || oldFrame != newFrame ) ) {
		backlerp = ent->e.backlerp;
	} else {
		backlerp = 0;
	}

	tiki_scale = backEnd.currentEntity->e.scale * tiki->load_scale;
	VectorScale( tiki->load_origin, tiki_scale, tiki_localorigin );

	if ( backEnd.viewParms.isPortal ) {
		numVerts = ent->portal_lodpercentage * surface->numVerts;
	} else {
		numVerts = ent->lodpercentage * surface->numVerts;
	}
	if ( numVerts < surface->minLod ) {
		numVerts = surface->minLod;
		if ( numVerts <= 0 ) {
			return;
		}
	}
	if ( numVerts > surface->numVerts || surface->numVerts > (int)( sizeof( collapse ) / sizeof( collapse[0] ) ) ) {
		numVerts = surface->numVerts;
	}

	RB_CheckOverflow( numVerts, surface->numTriangles * 3 );

	RB_LerpTikiVertexes( surface, oldSurface, newFrame, oldFrame, backlerp, tiki_localorigin, tiki_scale, numVerts );

	triangles = (int *) ((byte *)surface + surface->ofsTriangles);
	collapseMap = (int *) ((byte *)surface + surface->ofsCollapseMap);
	indexes = surface->numTriangles * 3;

	if ( numVerts == surface->numVerts ) {
		tessIndexes = tess.indexes + tess.numIndexes;
#ifdef ALICE_VITA
		R_VitaFaceIndices( tessIndexes, (const unsigned *)triangles, indexes, tess.numVertexes );
#else
		for ( i = 0 ; i < indexes ; i++ ) {
			tessIndexes[ i ] = triangles[ i ] + tess.numVertexes;
		}
#endif
		tess.numIndexes += indexes;
	} else {
		for ( i = 0 ; i < numVerts ; i++ ) {
			collapse[i] = i;
		}
		for ( i = numVerts ; i < surface->numVerts ; i++ ) {
			collapse[i] = collapse[ collapseMap[i] ];
		}
		for ( i = 0 ; i < indexes ; i += 3 ) {
			int		a, b, c;

			a = collapse[ triangles[ i + 0 ] ];
			b = collapse[ triangles[ i + 1 ] ];
			c = collapse[ triangles[ i + 2 ] ];
			if ( a != b && b != c && c != a ) {
				tess.indexes[ tess.numIndexes + 0 ] = tess.numVertexes + a;
				tess.indexes[ tess.numIndexes + 1 ] = tess.numVertexes + b;
				tess.indexes[ tess.numIndexes + 2 ] = tess.numVertexes + c;
				tess.numIndexes += 3;
			}
		}
	}

	texCoords = (float *) ((byte *)surface + surface->ofsSt);
#ifdef ALICE_VITA
	R_VitaTikiAttributes( numVerts, texCoords, ent->e.shaderRGBA,
	                      tess.texCoords + tess.numVertexes, tess.vertexColors + tess.numVertexes );
#ifdef ALICE_VITA_VERIFY_TIKI
	static unsigned checkedAttributes;
	for ( i = 0; i < numVerts; ++i ) {
		if ( memcmp( tess.texCoords[tess.numVertexes + i][0], texCoords + 2*i, sizeof(vec2_t) ) ||
		     memcmp( tess.vertexColors[tess.numVertexes + i], ent->e.shaderRGBA, sizeof(color4ub_t) ) )
			ri.Error( ERR_FATAL, "TIKI attribute mismatch at vertex %d", i );
		if ( !(++checkedAttributes & 262143u) )
			ri.Printf( PRINT_ALL, "TIKI ATTRIBUTES: verified=%u\n", checkedAttributes );
	}
#endif
#else
	for ( i = 0; i < numVerts; i++ ) {
		tess.texCoords[tess.numVertexes + i][0][0] = texCoords[i*2+0];
		tess.texCoords[tess.numVertexes + i][0][1] = texCoords[i*2+1];
		* ( unsigned int * ) &tess.vertexColors[tess.numVertexes + i] = * ( unsigned int * ) ent->e.shaderRGBA;
	}
#endif

	tess.vertexColorValid = 1;
	tess.numVertexes += numVerts;
}

void LocalMatrixTransformVector( vec3_t in, vec3_t mat[ 3 ], vec3_t out ) {
	out[ 0 ] = in[ 0 ] * mat[ 0 ][ 0 ] + in[ 1 ] * mat[ 1 ][ 0 ] + in[ 2 ] * mat[ 2 ][ 0 ];
	out[ 1 ] = in[ 0 ] * mat[ 0 ][ 1 ] + in[ 1 ] * mat[ 1 ][ 1 ] + in[ 2 ] * mat[ 2 ][ 1 ];
	out[ 2 ] = in[ 0 ] * mat[ 0 ][ 2 ] + in[ 1 ] * mat[ 1 ][ 2 ] + in[ 2 ] * mat[ 2 ][ 2 ];
}

static void B( vec3_t out, const vec3_t *points, float u, float v )
{
	float	w;
	vec3_t	temp;

	w = 1.0f - u - v;

	VectorClear( out );

	VectorScale( points[0], w * w * w, temp );
	VectorAdd( out, temp, out );

	VectorScale( points[1], u * u * u, temp );
	VectorAdd( out, temp, out );

	VectorScale( points[2], v * v * v, temp );
	VectorAdd( out, temp, out );

	VectorScale( points[3], 3.0 * w * w * u, temp );
	VectorAdd( out, temp, out );

	VectorScale( points[4], 3.0 * w * u * u, temp );
	VectorAdd( out, temp, out );

	VectorScale( points[5], 3.0 * w * w * v, temp );
	VectorAdd( out, temp, out );

	VectorScale( points[6], 3.0 * u * u * v, temp );
	VectorAdd( out, temp, out );

	VectorScale( points[7], 3.0 * w * v * v, temp );
	VectorAdd( out, temp, out );

	VectorScale( points[8], 3.0 * u * v * v, temp );
	VectorAdd( out, temp, out );

	VectorScale( points[9], 6.0 * w * u * v, temp );
	VectorAdd( out, temp, out );
}

static void InterpolateTexcoord( float *out, const vec2_t *in, float u, float v )
{
	float	w;

	w = 1.0f - u - v;

	out[0] = u * in[1][0] + w * in[0][0] + v * in[2][0];
	out[1] = u * in[1][1] + w * in[0][1] + v * in[2][1];
}

static void InterpolateNormal( vec3_t out, const vec3_t *in, float u, float v )
{
	float	w;

	w = 1.0f - u - v;

	out[0] = w * in[0][0] + u * in[1][0] + v * in[2][0];
	out[1] = w * in[0][1] + u * in[1][1] + v * in[2][1];
	out[2] = w * in[0][2] + u * in[1][2] + v * in[2][2];

	VectorNormalize( out );
}

static void CurvedPNTriangle( int lod, int baseIndex, int indexCount, int baseVertex )
{
	int		k, i1, i2, i3;
	glIndex_t	*ip;
	float	*tp, *pp;
	int		u, v;
	int		sq;
	int		numTris, numVerts;
	int		newVertexCount, newIndexCount;
	int		startVertex, startIndex;
	float	factor;
	float	uu, vv;
	float	w;
	vec3_t	P1, P2, P3;
	vec3_t	N1, N2, N3;
	vec2_t	T[3];
	vec3_t	b[10];
	vec3_t	temp1, temp2;
	vec3_t	E, V;

	if ( 0 ) {
		InterpolateNormal( tess.normal[ 0 ], ( const vec3_t * )N1, 0, 0 );
	}
	numTris = indexCount / 3;
	numVerts = 3 * numTris;
	sq = ( lod + 1 ) * ( lod + 1 );
	newIndexCount = sq * numVerts;
	newVertexCount = numVerts * ( sq + 1 );
	factor = 1.0f / ( lod + 1 );
	startIndex = tess.numIndexes;
	startVertex = tess.numVertexes;
	RB_CheckOverflow( newVertexCount, newIndexCount );

	for ( k = 0; k < indexCount; k += 3 ) {
		i1 = tess.indexes[ baseIndex + k + 0 ];
		i2 = tess.indexes[ baseIndex + k + 1 ];
		i3 = tess.indexes[ baseIndex + k + 2 ];

		pp = P1;
		VectorCopy( tess.xyz[i1], pp );
		pp = P2;
		VectorCopy( tess.xyz[i2], pp );
		pp = P3;
		VectorCopy( tess.xyz[i3], pp );
		VectorCopy( tess.normal[i1], N1 );
		VectorCopy( tess.normal[i2], N2 );
		VectorCopy( tess.normal[i3], N3 );
		ip = &tess.indexes[ baseIndex + k ];
		tp = &T[0][0];
		tp[0] = tess.texCoords[ *ip ][0][0];
		tp[1] = tess.texCoords[ *ip++ ][0][1];
		tp += 2;
		tp[0] = tess.texCoords[ *ip ][0][0];
		tp[1] = tess.texCoords[ *ip++ ][0][1];
		tp += 2;
		tp[0] = tess.texCoords[ *ip ][0][0];
		tp[1] = tess.texCoords[ *ip++ ][0][1];
		tp += 2;

		VectorCopy( P1, b[0] );
		VectorCopy( P2, b[1] );
		VectorCopy( P3, b[2] );

		VectorSubtract( P2, P1, temp1 );
		w = DotProduct( temp1, N1 );
		VectorScale( P1, 2.0, temp1 );
		VectorAdd( temp1, P2, temp1 );
		VectorScale( N1, w, temp2 );
		VectorSubtract( temp1, temp2, temp1 );
		VectorScale( temp1, ( 1.0f / 3.0f ), b[3] );

		VectorSubtract( P1, P2, temp1 );
		w = DotProduct( temp1, N2 );
		VectorScale( P2, 2.0, temp1 );
		VectorAdd( temp1, P1, temp1 );
		VectorScale( N2, w, temp2 );
		VectorSubtract( temp1, temp2, temp1 );
		VectorScale( temp1, ( 1.0f / 3.0f ), b[4] );

		VectorSubtract( P3, P2, temp1 );
		w = DotProduct( temp1, N2 );
		VectorScale( P2, 2.0, temp1 );
		VectorAdd( temp1, P3, temp1 );
		VectorScale( N2, w, temp2 );
		VectorSubtract( temp1, temp2, temp1 );
		VectorScale( temp1, ( 1.0f / 3.0f ), b[6] );

		VectorSubtract( P2, P3, temp1 );
		w = DotProduct( temp1, N3 );
		VectorScale( P3, 2.0, temp1 );
		VectorAdd( temp1, P2, temp1 );
		VectorScale( N3, w, temp2 );
		VectorSubtract( temp1, temp2, temp1 );
		VectorScale( temp1, ( 1.0f / 3.0f ), b[8] );

		VectorSubtract( P1, P3, temp1 );
		w = DotProduct( temp1, N3 );
		VectorScale( P3, 2.0, temp1 );
		VectorAdd( temp1, P1, temp1 );
		VectorScale( N3, w, temp2 );
		VectorSubtract( temp1, temp2, temp1 );
		VectorScale( temp1, ( 1.0f / 3.0f ), b[7] );

		VectorSubtract( P3, P1, temp1 );
		w = DotProduct( temp1, N1 );
		VectorScale( P1, 2.0, temp1 );
		VectorAdd( temp1, P3, temp1 );
		VectorScale( N1, w, temp2 );
		VectorSubtract( temp1, temp2, temp1 );
		VectorScale( temp1, ( 1.0f / 3.0f ), b[5] );

		VectorAdd( b[3], b[4], E );
		VectorAdd( E, b[6], E );
		VectorAdd( E, b[8], E );
		VectorAdd( E, b[7], E );
		VectorAdd( E, b[5], E );
		VectorScale( E, ( 1.0f / 6.0f ), E );
		VectorAdd( P1, P2, V );
		VectorAdd( V, P3, V );
		VectorScale( V, ( 1.0f / 3.0f ), V );
		VectorSubtract( E, V, temp1 );
		VectorScale( temp1, 0.5, temp1 );
		VectorAdd( E, temp1, b[9] );

		for ( u = 0; u <= lod + 1; u++ ) {
			vv = u * factor;
			for ( v = 0; v <= lod + 1 - u; v++ ) {
				uu = v * factor;
				B( tess.xyz[ tess.numVertexes ], b, uu, vv );
				InterpolateNormal3( tess.normal[ tess.numVertexes ], N1, N2, N3, uu, vv );
				InterpolateTexcoord( tess.texCoords[ tess.numVertexes ][0], T, uu, vv );
				if ( v < lod + 1 - u ) {
					tess.indexes[ tess.numIndexes ] = tess.numVertexes;
					tess.indexes[ ++tess.numIndexes ] = tess.numVertexes + 1;
					tess.indexes[ ++tess.numIndexes ] = tess.numVertexes - u + lod + 2;
					tess.numIndexes++;
				}
				if ( v < lod + 1 - u - 1 ) {
					tess.indexes[ tess.numIndexes ] = tess.numVertexes + 1;
					tess.indexes[ ++tess.numIndexes ] = tess.numVertexes - u + lod + 3;
					tess.indexes[ ++tess.numIndexes ] = tess.numVertexes - u + lod + 2;
					tess.numIndexes++;
				}
				tess.numVertexes++;
			}
		}
	}

	memmove( &tess.indexes[ baseIndex ], &tess.indexes[ startIndex ], newIndexCount * sizeof( int ) );
	tess.numIndexes -= indexCount;
	memmove( tess.xyz[ baseVertex ], tess.xyz[ startVertex ], newVertexCount * sizeof( vec4_t ) );
	memmove( tess.normal[ baseVertex ], tess.normal[ startVertex ], newVertexCount * sizeof( vec4_t ) );
	memmove( tess.texCoords[ baseVertex ], tess.texCoords[ startVertex ], newVertexCount * sizeof( vec4_t ) );
	tess.numVertexes += baseVertex - startVertex;
	for ( k = baseIndex; k < tess.numIndexes + baseIndex; k++ ) {
		tess.indexes[k] += baseVertex - startVertex;
	}
}

#ifdef ALICE_VITA
#endif

void RB_SkelMesh( skelSurface_t *surf ) {
	int				i;
	int				render_count;
	int				indexes;
	int				numIndexes;
	int				baseIndexOriginal;
	int				baseVertex;
	int				*triangles;
	int				*collapseMap;
	float			tiki_scale;
	dtiki_t			*tiki;
	skelHeader_t	*skelmodel;
	skelBoneName_t	*boneName;
	skelBoneCache_t	*bones, *bone, *pbone;
	skelVertex_t	*v;
#if !defined(ALICE_VITA) || defined(ALICE_VITA_VERIFY_SKIN)
	int				j;
	skelWeight_t	*weight, *weight2;
	vec3_t			*matrix;
	int				boneIndex;
	vec3_t			tempVert, temp;
#endif
#ifdef ALICE_VITA
	int				collapse[VITA_SKEL_COLLAPSE];
#else
	int				collapse[4800];
#endif

	tiki = backEnd.currentEntity->e.tiki;
	skelmodel = TIKI_GetSkel( tiki->skelIndex );
#ifdef ALICE_VITA
	bones = &TIKI_Skel_Bones[backEnd.smpFrame][ backEnd.currentEntity->e.bonestart ];
#else
	bones = &TIKI_Skel_Bones[ backEnd.currentEntity->e.bonestart ];
#endif

	if ( backEnd.viewParms.isPortal ) {
		render_count = backEnd.currentEntity->portal_lodpercentage * surf->numVerts;
	} else {
		render_count = backEnd.currentEntity->lodpercentage * surf->numVerts;
	}
	if ( render_count < surf->minLod ) {
		render_count = surf->minLod;
		if ( render_count <= 0 ) {
			return;
		}
	}
	if ( render_count > surf->numVerts || surf->numVerts > (int)( sizeof( collapse ) / sizeof( collapse[0] ) ) ) {
		render_count = surf->numVerts;
	}

	RB_CheckOverflow( render_count, surf->numTriangles * 4 );

	tiki_scale = backEnd.currentEntity->e.scale * tiki->load_scale;
	collapseMap = (int *) ((byte *)surf + surf->ofsCollapse);
	triangles = (int *) ((byte *)surf + surf->ofsTriangles);
	indexes = surf->numTriangles * 3;
	baseVertex = tess.numVertexes;
	numIndexes = tess.numIndexes;
	baseIndexOriginal = numIndexes;

	if ( !r_showskel->integer ) {
		tess.numVertexes += render_count;

		if ( render_count == surf->numVerts ) {
#ifdef ALICE_VITA
			R_VitaFaceIndices( tess.indexes + numIndexes, (const unsigned *)triangles, indexes, baseVertex );
#else
			for ( i = 0 ; i < indexes ; i++ ) {
				tess.indexes[ numIndexes + i ] = triangles[ i ] + baseVertex;
			}
#endif
			tess.numIndexes += indexes;
		} else {
			for ( i = 0 ; i < render_count ; i++ ) {
				collapse[i] = i;
			}
			for ( i = render_count ; i < surf->numVerts ; i++ ) {
				collapse[i] = collapse[ collapseMap[i] ];
			}
			for ( i = 0 ; i < indexes ; i += 3 ) {
				int		a, b, c;

				a = collapse[ triangles[ i + 0 ] ];
				b = collapse[ triangles[ i + 1 ] ];
				c = collapse[ triangles[ i + 2 ] ];
				if ( a != b && b != c && c != a ) {
					tess.indexes[ numIndexes + 0 ] = baseVertex + a;
					tess.indexes[ numIndexes + 1 ] = baseVertex + b;
					tess.indexes[ numIndexes + 2 ] = baseVertex + c;
					numIndexes += 3;
				}
			}
			tess.numIndexes = numIndexes;
		}

		v = (skelVertex_t *) ((byte *)surf + surf->ofsVerts);
#ifdef ALICE_VITA
		if ( !R_VitaReadPose( v, bones, tiki_scale, render_count, tess.xyz + baseVertex,
		                      tess.normal + baseVertex, tess.texCoords + baseVertex ) ) {
			R_VitaSkinVertices( v, bones, tiki_scale, render_count, tess.xyz + baseVertex,
			                    tess.normal + baseVertex, tess.texCoords + baseVertex );
		}
#endif
#if !defined(ALICE_VITA) || defined(ALICE_VITA_VERIFY_SKIN)
		for ( i = 0; i < render_count; i++ ) {
#ifdef ALICE_VITA_VERIFY_SKIN
			static unsigned verified;
			vec3_t n, p;
			VectorCopy( tess.normal[baseVertex + i], n );
			VectorCopy( tess.xyz[baseVertex + i], p );
			if ( memcmp( v->texCoords, tess.texCoords[baseVertex + i][0], sizeof(vec2_t) ) )
				ri.Error( ERR_FATAL, "Skin UV mismatch at vertex %d", i );
#endif
			VectorClear( tempVert );
			weight = v->weights;
			for ( j = 0; j < v->numWeights; j++, weight++ ) {
				bone = &bones[ weight->boneIndex ];
				weight2 = weight;
				LocalMatrixTransformVector( weight2->offset, bone->matrix, temp );
				tempVert[0] += ( bone->offset[0] + temp[0] ) * weight2->boneWeight;
				tempVert[1] += ( bone->offset[1] + temp[1] ) * weight2->boneWeight;
				tempVert[2] += ( bone->offset[2] + temp[2] ) * weight2->boneWeight;
			}
			boneIndex = v->weights[0].boneIndex;
			matrix = bones[ boneIndex ].matrix;
			LocalMatrixTransformVector( v->normal, matrix, tess.normal[ baseVertex + i ] );
			VectorNormalize( tess.normal[ baseVertex + i ] );
			VectorScale( tempVert, tiki_scale, tess.xyz[ baseVertex + i ] );
			tess.texCoords[ baseVertex + i ][0][0] = v->texCoords[0];
			tess.texCoords[ baseVertex + i ][0][1] = v->texCoords[1];
#ifdef ALICE_VITA_VERIFY_SKIN
			if ( memcmp( n, tess.normal[baseVertex + i], sizeof(n) ) ||
			     memcmp( p, tess.xyz[baseVertex + i], sizeof(p) ) )
				ri.Error( ERR_FATAL, "Skin pose mismatch at vertex %d, weights %d", i, v->numWeights );
			if ( ++verified % 1048576 == 0 )
				ri.Printf( PRINT_ALL, "SKIN PROOF: vertices=%u\n", verified );
#endif
			v = (skelVertex_t *)weight;
		}
#endif

		if ( r_skelsubdivision->integer > 0 ) {
			CurvedPNTriangle( r_skelsubdivision->integer, baseIndexOriginal, tess.numIndexes - baseIndexOriginal, baseVertex );
		}
	} else if ( backEnd.currentEntity->lodpercentage != -1.0f ) {
		backEnd.currentEntity->lodpercentage = -1.0f;
		GL_Bind( tr.whiteImage );
		qglColor3f( 0, 1, 1 );
		qglBegin( GL_LINES );
		boneName = ( skelBoneName_t * )( ( byte * )skelmodel + skelmodel->ofsBones );
		for ( i = 0; i < skelmodel->numbones; i++, boneName++ ) {
			bone = &bones[ i ];
			qglColor3f( 1, 0, 0 );
			qglVertex3f( bone->offset[0], bone->offset[1], bone->offset[2] );
			qglVertex3f( bone->offset[0] + bone->matrix[0][0] * 4.0, bone->offset[1] + bone->matrix[0][1] * 4.0, bone->offset[2] + bone->matrix[0][2] * 4.0 );
			qglColor3f( 0, 1, 0 );
			qglVertex3f( bone->offset[0], bone->offset[1], bone->offset[2] );
			qglVertex3f( bone->offset[0] + bone->matrix[1][0] * 4.0, bone->offset[1] + bone->matrix[1][1] * 4.0, bone->offset[2] + bone->matrix[1][2] * 4.0 );
			qglColor3f( 0, 0, 1 );
			qglVertex3f( bone->offset[0], bone->offset[1], bone->offset[2] );
			qglVertex3f( bone->offset[0] + bone->matrix[2][0] * 4.0, bone->offset[1] + bone->matrix[2][1] * 4.0, bone->offset[2] + bone->matrix[2][2] * 4.0 );
			if ( boneName->parent != TIKI_SKEL_PARENTBONE ) {
				qglColor3f( 0, 1, 1 );
				pbone = &bones[ boneName->parent ];
				qglVertex3f( pbone->offset[0], pbone->offset[1], pbone->offset[2] );
				qglVertex3f( bone->offset[0], bone->offset[1], bone->offset[2] );
			}
		}
		qglEnd();
	}
}

#if defined(ALICE_VITA) && defined(__arm__)
#ifdef ALICE_VITA_VERIFY_ROUND
void R_VerifyRounded( float f, long rounded ) {
	static unsigned count;
	long expected = lrintf( f );
	if ( expected != rounded )
		ri.Error( ERR_FATAL, "Light rounding: %.9g produced %ld, expected %ld", f, rounded, expected );
	++count;
	if ( count >= 65536 && !(count & (count - 1)) )
		ri.Printf( PRINT_ALL, "ROUND PROOF: values=%u\n", count );
}
#endif
#else
long myftol( float f ) {
#ifdef ALICE_VITA
	return lrintf( f );
#else
	static int tmp;
	__asm fld f
	__asm fistp tmp
	__asm mov eax, tmp
#endif
}
#endif

/*
** RB_CalcSpecularAlpha
**
** Calculates specular coefficient and places it in the alpha channel
*/
void RB_CalcSpecularAlpha( unsigned char *alphas, float alphaMax, vec3_t lightOrigin ) {
	int			i;
	float		*v, *normal;
	vec3_t		viewer,  reflected;
	float		l, d;
	int			b;
	vec3_t		lightDir;
	int			iAlphaMax, over;
	USES_CLAMP_ZERO;

	iAlphaMax = alphaMax;

	v = tess.xyz[0];
	normal = tess.normal[0];

	alphas += 3;

	for (i = 0 ; i < tess.numVertexes ; i++, v += 4, normal += 4, alphas += 4) {
		float ilength;

		VectorSubtract( lightOrigin, v, lightDir );
//		ilength = Q_rsqrt( DotProduct( lightDir, lightDir ) );
		VectorNormalizeFast( lightDir );

		// calculate the specular color
		d = DotProduct (normal, lightDir);
//		d *= ilength;

		// we don't optimize for the d < 0 case since this tends to
		// cause visual artifacts such as faceted "snapping"
		reflected[0] = normal[0]*2*d - lightDir[0];
		reflected[1] = normal[1]*2*d - lightDir[1];
		reflected[2] = normal[2]*2*d - lightDir[2];

		VectorSubtract (backEnd.or.viewOrigin, v, viewer);
		ilength = Q_rsqrt( DotProduct( viewer, viewer ) );
		l = DotProduct (reflected, viewer);
		l *= ilength;

		ClampZero( l );
		l = l*l;
		l = l*l;
		b = l * alphaMax;
		over = b - iAlphaMax;
		ClampZero( over );
		*alphas = b - over;
	}
}

/*
** RB_CalcDiffuseColor
**
** The basic vertex lighting calc
*/
#ifdef ALICE_VITA
#include "tr_vita_diffuse.h"
#endif

static void RB_DiffuseRange( unsigned char *colors, int first )
{
	int				i, k;
	float			*v, *normal;
	float			incoming;
	trRefEntity_t	*ent;
	int				ambientLightInt;
	vec3_t			ambientLight;
	vec3_t			lightDir;
	vec3_t			directedLight;
	vec3_t			colorFragment;
	int				numVertexes;
	float			j;

	ent = backEnd.currentEntity;
	ambientLightInt = ent->ambientLightInt;
	VectorCopy( ent->ambientLight, ambientLight );
	VectorCopy( ent->directedLight, directedLight );
	VectorCopy( ent->lightDir, lightDir );

	v = tess.xyz[first];
	normal = tess.normal[first];
	numVertexes = tess.numVertexes;

	if ( ent->numLights ) {
		for ( i = first ; i < numVertexes ; i++, v += 4, normal += 4 ) {
			colorFragment[0] = colorFragment[1] = colorFragment[2] = 0;
			for ( k = 0 ; k < ent->numLights ; k++ ) {
				VectorCopy( ent->lightDirs[k], lightDir );
				VectorCopy( ent->lightColors[k], directedLight );
				incoming = DotProduct( normal, lightDir );
				if ( incoming <= 0 ) {
					continue;
				}

				j = incoming * directedLight[0] + ambientLight[0];
				if ( j > 255 ) {
					j = 255;
				}
				colorFragment[0] += j;

				j = incoming * directedLight[1] + ambientLight[1];
				if ( j > 255 ) {
					j = 255;
				}
				colorFragment[1] += j;

				j = incoming * directedLight[2] + ambientLight[2];
				if ( j > 255 ) {
					j = 255;
				}
				colorFragment[2] += j;
			}

			if ( colorFragment[0] > 255 ) {
				colorFragment[0] = 255;
			}
			if ( colorFragment[1] > 255 ) {
				colorFragment[1] = 255;
			}
			if ( colorFragment[2] > 255 ) {
				colorFragment[2] = 255;
			}

			colors[i*4+0] = myftol( colorFragment[0] );
			colors[i*4+1] = myftol( colorFragment[1] );
			colors[i*4+2] = myftol( colorFragment[2] );
			colors[i*4+3] = 255;
		}
		return;
	}

	for ( i = first ; i < numVertexes ; i++, v += 4, normal += 4 ) {
		incoming = DotProduct( normal, lightDir );
		if ( incoming <= 0 ) {
			*( int * )&colors[i*4] = ambientLightInt;
			continue;
		}

		j = myftol( ambientLight[0] + incoming * directedLight[0] );
		if ( j > 255 ) {
			j = 255;
		}
		colors[i*4+0] = j;

		j = myftol( ambientLight[1] + incoming * directedLight[1] );
		if ( j > 255 ) {
			j = 255;
		}
		colors[i*4+1] = j;

		j = myftol( ambientLight[2] + incoming * directedLight[2] );
		if ( j > 255 ) {
			j = 255;
		}
		colors[i*4+2] = j;

		colors[i*4+3] = 255;
	}
}

void RB_CalcDiffuseColor( unsigned char *colors ) {
	int first = 0;
#ifdef ALICE_VITA
	first = R_VitaDiffuse( backEnd.currentEntity, colors, tess.numVertexes );
#ifdef ALICE_VITA_VERIFY_COLORS
	static unsigned char reference[SHADER_MAX_VERTEXES * 4];
	static unsigned count;
	RB_DiffuseRange( reference, 0 );
	if ( memcmp( reference, colors, first * 4 ) )
		ri.Error( ERR_FATAL, "Diffuse lighting changed in %s", tess.shader->name );
	if ( (count >> 19) != ((count + first) >> 19) )
		ri.Printf( PRINT_ALL, "COLOR PROOF: diffuse=%u\n", count + first );
	count += first;
#endif
#endif
	if ( first < tess.numVertexes ) RB_DiffuseRange( colors, first );
}
