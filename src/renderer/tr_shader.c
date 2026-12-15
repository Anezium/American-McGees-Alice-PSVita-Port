#include "tr_local.h"

// tr_shader.c -- this file deals with the parsing and definition of shaders

static char *s_shaderText;

// the shader is parsed into these global variables, then copied into
// dynamically allocated memory if it is valid.
static	shaderStage_t	unfoggedStages[MAX_SHADER_STAGES];
static	shaderStage_t	foggedStages[MAX_SHADER_STAGES];
static	shaderStage_t	alphaFoggedStages[MAX_SHADER_STAGES];
static	texModInfo_t	texMods[NUM_TEXTURE_BUNDLES][MAX_SHADER_STAGES][TR_MAX_TEXMODS];
static	shader_t		shader;
static	qboolean		fogOnly;
static	qboolean		shader_noPicMip;
static	qboolean		shader_noMipMaps;
static	qboolean		shader_force32bit;

typedef struct shadertext_s {
	char				name[MAX_QPATH];
	char				*text;
	shader_t			*shader;
	struct shadertext_s	*next;
} shadertext_t;

static	shadertext_t	*currentShader;

#define FILE_HASH_SIZE		1024
static	shadertext_t*		hashTable[FILE_HASH_SIZE];

/*
================
return a hash value for the filename
================
*/
static long generateHashValue( const char *fname ) {
	int		i;
	long	hash;
	char	letter;

	hash = 0;
	i = 0;
	while (fname[i] != '\0') {
		letter = tolower(fname[i]);
		if (letter =='.') break;				// don't include extension
		if (letter =='\\') letter = '/';		// damn path names
		hash+=(long)(letter)*(i+119);
		i++;
	}
	hash &= (FILE_HASH_SIZE-1);
	return hash;
}

static shadertext_t *AddShaderTextToHash( const char *name, int hash ) {
	shadertext_t	*st;

	st = ri.Malloc( sizeof( shadertext_t ) );
	memset( st, 0, sizeof( shadertext_t ) );
	strncpy( st->name, name, sizeof( st->name ) );
	st->next = hashTable[hash];
	hashTable[hash] = st;

	return st;
}

static shadertext_t *AllocShaderText( const char *name ) {
	int		hash;

	hash = generateHashValue( name );
	return AddShaderTextToHash( name, hash );
}

static shadertext_t *FindShaderText( const char *name ) {
	int				hash;
	shadertext_t	*st;

	hash = generateHashValue( name );

	for ( st = hashTable[hash]; st; st = st->next ) {
		if ( !Q_stricmp( st->name, name ) ) {
			return st;
		}
	}

	return AddShaderTextToHash( name, hash );
}

/*
===============
ParseVector
===============
*/
static qboolean ParseVector( char **text, int count, float *v ) {
	char	*token;
	int		i;

	for ( i = 0 ; i < count ; i++ ) {
		token = COM_ParseExt( text, qfalse );
		if ( !token[0] ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing vector element in shader '%s'\n", shader.name );
			return qfalse;
		}
		v[i] = atof( token );
	}

	return qtrue;
}

void InitStaticShaders( void ) {
	char	*text;
	char	*buf;
	char	shadername[MAX_QPATH];
	char	*token;

	if ( ri.FS_ReadFile( "scripts/static_shaders.txt", ( void ** )&buf ) == -1 ) {
		ri.Printf( PRINT_WARNING, "Couldn't find static shaders file: scripts/static_shaders.txt\n" );
		return;
	}

	text = buf;
	token = COM_ParseExt( &text, qtrue );
	while ( token[0] ) {
		strncpy( shadername, token, sizeof( shadername ) );
		if ( !R_FindShader( shadername, LIGHTMAP_NONE, qtrue, qtrue, qtrue ) ) {
			ri.Printf( PRINT_WARNING, "InitStaticShaders: Couldn't find shader: %s\n", shadername );
		}
		token = COM_ParseExt( &text, qtrue );
	}

	ri.FS_FreeFile( buf );
}

/*
===============
NameToAFunc
===============
*/
static unsigned NameToAFunc( const char *funcname )
{
	if ( !Q_stricmp( funcname, "GT0" ) )
	{
		return GLS_ATEST_GT_0;
	}
	else if ( !Q_stricmp( funcname, "LT128" ) )
	{
		return GLS_ATEST_LT_80;
	}
	else if ( !Q_stricmp( funcname, "GE128" ) )
	{
		return GLS_ATEST_GE_80;
	}

	ri.Printf( PRINT_WARNING, "WARNING: invalid alphaFunc name '%s' in shader '%s'\n", funcname, shader.name );
	return 0;
}


/*
===============
NameToSrcBlendMode
===============
*/
static int NameToSrcBlendMode( const char *name )
{
	if ( !Q_stricmp( name, "GL_ONE" ) )
	{
		return GLS_SRCBLEND_ONE;
	}
	else if ( !Q_stricmp( name, "GL_ZERO" ) )
	{
		return GLS_SRCBLEND_ZERO;
	}
	else if ( !Q_stricmp( name, "GL_DST_COLOR" ) )
	{
		return GLS_SRCBLEND_DST_COLOR;
	}
	else if ( !Q_stricmp( name, "GL_ONE_MINUS_DST_COLOR" ) )
	{
		return GLS_SRCBLEND_ONE_MINUS_DST_COLOR;
	}
	else if ( !Q_stricmp( name, "GL_SRC_ALPHA" ) )
	{
		return GLS_SRCBLEND_SRC_ALPHA;
	}
	else if ( !Q_stricmp( name, "GL_ONE_MINUS_SRC_ALPHA" ) )
	{
		return GLS_SRCBLEND_ONE_MINUS_SRC_ALPHA;
	}
	else if ( !Q_stricmp( name, "GL_DST_ALPHA" ) )
	{
		return GLS_SRCBLEND_DST_ALPHA;
	}
	else if ( !Q_stricmp( name, "GL_ONE_MINUS_DST_ALPHA" ) )
	{
		return GLS_SRCBLEND_ONE_MINUS_DST_ALPHA;
	}
	else if ( !Q_stricmp( name, "GL_SRC_ALPHA_SATURATE" ) )
	{
		return GLS_SRCBLEND_ALPHA_SATURATE;
	}

	ri.Printf( PRINT_WARNING, "WARNING: unknown blend mode '%s' in shader '%s', substituting GL_ONE\n", name, shader.name );
	return GLS_SRCBLEND_ONE;
}

/*
===============
NameToDstBlendMode
===============
*/
static int NameToDstBlendMode( const char *name )
{
	if ( !Q_stricmp( name, "GL_ONE" ) )
	{
		return GLS_DSTBLEND_ONE;
	}
	else if ( !Q_stricmp( name, "GL_ZERO" ) )
	{
		return GLS_DSTBLEND_ZERO;
	}
	else if ( !Q_stricmp( name, "GL_SRC_ALPHA" ) )
	{
		return GLS_DSTBLEND_SRC_ALPHA;
	}
	else if ( !Q_stricmp( name, "GL_ONE_MINUS_SRC_ALPHA" ) )
	{
		return GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA;
	}
	else if ( !Q_stricmp( name, "GL_DST_ALPHA" ) )
	{
		return GLS_DSTBLEND_DST_ALPHA;
	}
	else if ( !Q_stricmp( name, "GL_ONE_MINUS_DST_ALPHA" ) )
	{
		return GLS_DSTBLEND_ONE_MINUS_DST_ALPHA;
	}
	else if ( !Q_stricmp( name, "GL_SRC_COLOR" ) )
	{
		return GLS_DSTBLEND_SRC_COLOR;
	}
	else if ( !Q_stricmp( name, "GL_ONE_MINUS_SRC_COLOR" ) )
	{
		return GLS_DSTBLEND_ONE_MINUS_SRC_COLOR;
	}

	ri.Printf( PRINT_WARNING, "WARNING: unknown blend mode '%s' in shader '%s', substituting GL_ONE\n", name, shader.name );
	return GLS_DSTBLEND_ONE;
}

/*
===============
NameToGenFunc
===============
*/
static genFunc_t NameToGenFunc( const char *funcname )
{
	if ( !Q_stricmp( funcname, "sin" ) )
	{
		return GF_SIN;
	}
	else if ( !Q_stricmp( funcname, "square" ) )
	{
		return GF_SQUARE;
	}
	else if ( !Q_stricmp( funcname, "triangle" ) )
	{
		return GF_TRIANGLE;
	}
	else if ( !Q_stricmp( funcname, "sawtooth" ) )
	{
		return GF_SAWTOOTH;
	}
	else if ( !Q_stricmp( funcname, "inversesawtooth" ) )
	{
		return GF_INVERSE_SAWTOOTH;
	}
	else if ( !Q_stricmp( funcname, "noise" ) )
	{
		return GF_NOISE;
	}

	ri.Printf( PRINT_WARNING, "WARNING: invalid genfunc name '%s' in shader '%s'\n", funcname, shader.name );
	return GF_SIN;
}


/*
===================
ParseWaveForm
===================
*/
static void ParseWaveForm( char **text, waveForm_t *wave )
{
	char *token;

	token = COM_ParseExt( text, qfalse );
	if ( token[0] == 0 )
	{
		ri.Printf( PRINT_WARNING, "WARNING: missing waveform parm in shader '%s'\n", shader.name );
		return;
	}
	wave->func = NameToGenFunc( token );

	// BASE, AMP, PHASE, FREQ
	token = COM_ParseExt( text, qfalse );
	if ( token[0] == 0 )
	{
		ri.Printf( PRINT_WARNING, "WARNING: missing BASE waveform parm in shader '%s'\n", shader.name );
		return;
	}
	if ( !Q_stricmp( token, "fromEntity" ) )
	{
		wave->base = SHADER_FROM_ENTITY;
	}
	else
	{
		wave->base = atof( token );
	}

	token = COM_ParseExt( text, qfalse );
	if ( token[0] == 0 )
	{
		ri.Printf( PRINT_WARNING, "WARNING: missing AMPLITUDE waveform parm in shader '%s'\n", shader.name );
		return;
	}
	if ( !Q_stricmp( token, "fromEntity" ) )
	{
		wave->amplitude = SHADER_FROM_ENTITY;
	}
	else
	{
		wave->amplitude = atof( token );
	}

	token = COM_ParseExt( text, qfalse );
	if ( token[0] == 0 )
	{
		ri.Printf( PRINT_WARNING, "WARNING: missing PHASE waveform parm in shader '%s'\n", shader.name );
		return;
	}
	if ( !Q_stricmp( token, "fromEntity" ) )
	{
		wave->phase = SHADER_FROM_ENTITY;
	}
	else if ( !Q_stricmp( token, "random" ) )
	{
		wave->amplitude = random();
	}
	else
	{
		wave->phase = atof( token );
	}

	token = COM_ParseExt( text, qfalse );
	if ( token[0] == 0 )
	{
		ri.Printf( PRINT_WARNING, "WARNING: missing FREQUENCY waveform parm in shader '%s'\n", shader.name );
		return;
	}
	if ( !Q_stricmp( token, "fromEntity" ) )
	{
		wave->frequency = SHADER_FROM_ENTITY;
	}
	else
	{
		wave->frequency = atof( token );
	}
}


/*
===================
ParseTexMod
===================
*/
static void ParseTexMod( char *_text, shaderStage_t *stage, int cntBundle )
{
	const char *token;
	char **text = &_text;
	texModInfo_t *tmi;

	if ( stage->bundle[cntBundle].numTexMods == TR_MAX_TEXMODS ) {
		ri.Error( ERR_DROP, "ERROR: too many tcMod stages in shader '%s'\n", shader.name );
		return;
	}

	tmi = &stage->bundle[cntBundle].texMods[stage->bundle[cntBundle].numTexMods];
	stage->bundle[cntBundle].numTexMods++;

	token = COM_ParseExt( text, qfalse );

	//
	// turb
	//
	if ( !Q_stricmp( token, "turb" ) )
	{
		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing tcMod turb parms in shader '%s'\n", shader.name );
			return;
		}
		tmi->wave.base = atof( token );
		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing tcMod turb in shader '%s'\n", shader.name );
			return;
		}
		tmi->wave.amplitude = atof( token );
		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing tcMod turb in shader '%s'\n", shader.name );
			return;
		}
		tmi->wave.phase = atof( token );
		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing tcMod turb in shader '%s'\n", shader.name );
			return;
		}
		tmi->wave.frequency = atof( token );

		tmi->type = TMOD_TURBULENT;
	}
	//
	// scale
	//
	else if ( !Q_stricmp( token, "scale" ) )
	{
		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing scale parms in shader '%s'\n", shader.name );
			return;
		}
		tmi->scale[0] = atof( token );

		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing scale parms in shader '%s'\n", shader.name );
			return;
		}
		tmi->scale[1] = atof( token );
		tmi->type = TMOD_SCALE;
	}
	//
	// scroll
	//
	else if ( !Q_stricmp( token, "scroll" ) )
	{
		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing scale scroll parms in shader '%s'\n", shader.name );
			return;
		}
		if ( !Q_stricmp( token, "fromEntity" ) )
		{
			tmi->scroll[0] = SHADER_FROM_ENTITY;
		}
		else
		{
			tmi->scroll[0] = atof( token );
		}
		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing scale scroll parms in shader '%s'\n", shader.name );
			return;
		}
		if ( !Q_stricmp( token, "fromEntity" ) )
		{
			tmi->scroll[1] = SHADER_FROM_ENTITY;
		}
		else
		{
			tmi->scroll[1] = atof( token );
		}
		tmi->type = TMOD_SCROLL;
	}
	//
	// stretch
	//
	else if ( !Q_stricmp( token, "stretch" ) )
	{
		ParseWaveForm( text, &tmi->wave );
		tmi->type = TMOD_STRETCH;
	}
	//
	// transform
	//
	else if ( !Q_stricmp( token, "transform" ) )
	{
		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing transform parms in shader '%s'\n", shader.name );
			return;
		}
		tmi->matrix[0][0] = atof( token );

		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing transform parms in shader '%s'\n", shader.name );
			return;
		}
		tmi->matrix[0][1] = atof( token );

		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing transform parms in shader '%s'\n", shader.name );
			return;
		}
		tmi->matrix[1][0] = atof( token );

		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing transform parms in shader '%s'\n", shader.name );
			return;
		}
		tmi->matrix[1][1] = atof( token );

		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing transform parms in shader '%s'\n", shader.name );
			return;
		}
		tmi->translate[0] = atof( token );

		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing transform parms in shader '%s'\n", shader.name );
			return;
		}
		tmi->translate[1] = atof( token );

		tmi->type = TMOD_TRANSFORM;
	}
	//
	// rotate
	//
	else if ( !Q_stricmp( token, "rotate" ) )
	{
		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing tcMod rotate parms in shader '%s'\n", shader.name );
			return;
		}
		if ( !Q_stricmp( token, "fromEntity" ) )
		{
			tmi->rotateSpeed = SHADER_FROM_ENTITY;
		}
		else
		{
			tmi->rotateSpeed = atof( token );
		}
		tmi->type = TMOD_ROTATE;
	}
	else if ( !Q_stricmp( token, "offset" ) )
	{
		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing offset parms in shader '%s'\n", shader.name );
			return;
		}
		if ( !Q_stricmp( token, "fromEntity" ) )
		{
			tmi->scroll[0] = SHADER_FROM_ENTITY;
		}
		else
		{
			tmi->scroll[0] = atof( token );
		}
		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing offset parms in shader '%s'\n", shader.name );
			return;
		}
		if ( !Q_stricmp( token, "fromEntity" ) )
		{
			tmi->scroll[1] = SHADER_FROM_ENTITY;
		}
		else
		{
			tmi->scroll[1] = atof( token );
		}
		tmi->type = TMOD_OFFSET;
	}
	//
	// entityTranslate
	//
	else if ( !Q_stricmp( token, "entityTranslate" ) )
	{
		tmi->type = TMOD_ENTITY_TRANSLATE;
	}
	else if ( !Q_stricmp( token, "parallax" ) )
	{
		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing rate parms in shader '%s'\n", shader.name );
			return;
		}
		tmi->rate[0] = atof( token );

		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing rate parms in shader '%s'\n", shader.name );
			return;
		}
		tmi->rate[1] = atof( token );
		tmi->type = TMOD_PARALLAX;
	}
	else if ( !Q_stricmp( token, "macro" ) )
	{
		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing scale parms in shader '%s' for macro definition\n", shader.name );
			return;
		}
		tmi->scale[0] = 1.0f / atof( token );

		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing scale parms in shader '%s' for macro definition\n", shader.name );
			return;
		}
		tmi->scale[1] = 1.0f / atof( token );
		tmi->type = TMOD_MACRO;
		shader.needsNormal = qtrue;
	}
	else
	{
		ri.Printf( PRINT_WARNING, "WARNING: unknown tcMod '%s' in shader '%s'\n", token, shader.name );
	}
}


/*
===================
ParseStage
===================
*/
static qboolean ParseStage( shaderStage_t *stage, char **text )
{
	char *token;
	int depthMaskBits = GLS_DEPTHMASK_TRUE, blendSrcBits = 0, blendDstBits = 0, atestBits = 0, depthFuncBits = 0;
	qboolean depthMaskExplicit = qfalse;
	int cntBundle = 0;
	int depthTestBits = 0;

	stage->active = qtrue;
	stage->noMipMaps = shader_noMipMaps;
	stage->noPicMip = shader_noPicMip;
	stage->force32bit = shader_force32bit;

	while ( 1 )
	{
		token = COM_ParseExt( text, qtrue );
		if ( !token[0] )
		{
			ri.Printf( PRINT_WARNING, "WARNING: no matching '}' found\n" );
			return qfalse;
		}

		if ( token[0] == '}' )
		{
			break;
		}
		else if ( !Q_stricmp( token, "nomipmaps" ) )
		{
			stage->noMipMaps = qtrue;
			continue;
		}
		else if ( !Q_stricmp( token, "nopicmip" ) )
		{
			stage->noPicMip = qtrue;
			continue;
		}
		else if ( !Q_stricmp( token, "force32bit" ) )
		{
			stage->force32bit = qtrue;
			continue;
		}
		//
		// map <name>
		//
		else if ( !Q_stricmp( token, "map" ) )
		{
			token = COM_ParseExt( text, qfalse );
			if ( !token[0] )
			{
				ri.Printf( PRINT_WARNING, "WARNING: missing parameter for 'map' keyword in shader '%s'\n", shader.name );
				return qfalse;
			}

			if ( !Q_stricmp( token, "$whiteimage" ) )
			{
				stage->bundle[cntBundle].image[0] = tr.whiteImage;
				continue;
			}
			else if ( !Q_stricmp( token, "$lightmap" ) )
			{
				stage->bundle[cntBundle].isLightmap = qtrue;
				if ( shader.lightmapIndex < 0 ) {
					stage->bundle[cntBundle].image[0] = tr.whiteImage;
				} else {
					stage->bundle[cntBundle].image[0] = tr.lightmaps[shader.lightmapIndex];
				}
				continue;
			}
			else
			{
				stage->bundle[cntBundle].image[0] = R_FindImageFile( token, !stage->noMipMaps, !stage->noPicMip, stage->force32bit, GL_REPEAT );
				if ( !stage->bundle[cntBundle].image[0] )
				{
					ri.Printf( PRINT_WARNING, "WARNING: R_FindImageFile could not find '%s' in shader '%s'\n", token, shader.name );
					return qfalse;
				}
			}
		}
		//
		// clampmap <name>
		//
		else if ( !Q_stricmp( token, "clampmap" ) )
		{
			token = COM_ParseExt( text, qfalse );
			if ( !token[0] )
			{
				ri.Printf( PRINT_WARNING, "WARNING: missing parameter for 'clampmap' keyword in shader '%s'\n", shader.name );
				return qfalse;
			}

			stage->bundle[cntBundle].image[0] = R_FindImageFile( token, !stage->noMipMaps, !stage->noPicMip, stage->force32bit, GL_CLAMP_TO_EDGE );
			if ( !stage->bundle[cntBundle].image[0] )
			{
				ri.Printf( PRINT_WARNING, "WARNING: R_FindImageFile could not find '%s' in shader '%s'\n", token, shader.name );
				return qfalse;
			}
		}
		//
		// animMap <frequency> <image1> .... <imageN>
		//
		else if ( !Q_stricmp( token, "animMap" ) || !Q_stricmp( token, "animMapOnce" ) )
		{
			shader.flags |= SHADER_ANIMMAP;
			if ( !Q_stricmp( token, "animMapOnce" ) )
			{
				stage->bundle[cntBundle].flags |= BUNDLE_ANIMATE_ONCE;
			}
			token = COM_ParseExt( text, qfalse );
			if ( !token[0] )
			{
				ri.Printf( PRINT_WARNING, "WARNING: missing parameter for 'animMmap' keyword in shader '%s'\n", shader.name );
				return qfalse;
			}
			stage->bundle[cntBundle].imageAnimationSpeed = atof( token );

			// parse up to MAX_IMAGE_ANIMATIONS animations
			while ( 1 ) {
				int		num;

				token = COM_ParseExt( text, qfalse );
				if ( !token[0] ) {
					break;
				}
				num = stage->bundle[cntBundle].numImageAnimations;
				if ( num < MAX_IMAGE_ANIMATIONS ) {
					stage->bundle[cntBundle].image[num] = R_FindImageFile( token, !stage->noMipMaps, !stage->noPicMip, stage->force32bit, GL_REPEAT );
					if ( !stage->bundle[cntBundle].image[num] )
					{
						ri.Printf( PRINT_WARNING, "WARNING: R_FindImageFile could not find '%s' in shader '%s'\n", token, shader.name );
						return qfalse;
					}
					stage->bundle[cntBundle].numImageAnimations++;
				}
				else
				{
					ri.Printf( PRINT_WARNING, "WARNING: mapanim - too many animated textures specified for shader '%s'\n", shader.name );
				}
			}
		}
		else if ( !Q_stricmp( token, "alphatest" ) )
		{
			token = COM_ParseExt( text, qfalse );
			if ( token[0] )
			{
				if ( !Q_stricmp( token, "equal" ) )
				{
					atestBits = ATEST_FUNC_EQUAL;
				}
				else if ( !Q_stricmp( token, "notequal" ) )
				{
					atestBits = ATEST_FUNC_NOTEQUAL;
				}
				else if ( !Q_stricmp( token, "greater" ) )
				{
					atestBits = ATEST_FUNC_GREATER;
				}
				else if ( !Q_stricmp( token, "less" ) )
				{
					atestBits = ATEST_FUNC_LESS;
				}
				else if ( !Q_stricmp( token, "greaterequal" ) )
				{
					atestBits = ATEST_FUNC_GEQUAL;
				}
				else if ( !Q_stricmp( token, "lessequal" ) )
				{
					atestBits = ATEST_FUNC_LEQUAL;
				}
				atestBits <<= GLS_ATEST_FUNC_SHIFT;

				token = COM_ParseExt( text, qfalse );
				if ( token[0] )
				{
					atestBits |= ( unsigned )( atof( token ) * 255.0 ) << GLS_ATEST_REF_SHIFT;
				}
				else
				{
					ri.Printf( PRINT_WARNING, "WARNING: missing constant for 'alphaTest' keyword in shader %s\n", shader.name );
				}
			}
			else
			{
				ri.Printf( PRINT_WARNING, "WARNING: missing parameter for 'alphaTest' keyword in shader %s\n", shader.name );
			}
		}
		//
		// alphafunc <func>
		//
		else if ( !Q_stricmp( token, "alphaFunc" ) )
		{
			token = COM_ParseExt( text, qfalse );
			if ( !token[0] )
			{
				ri.Printf( PRINT_WARNING, "WARNING: missing parameter for 'alphaFunc' keyword in shader '%s'\n", shader.name );
				return qfalse;
			}

			atestBits = NameToAFunc( token );
		}
		//
		// depthFunc <func>
		//
		else if ( !Q_stricmp( token, "depthfunc" ) )
		{
			token = COM_ParseExt( text, qfalse );

			if ( !token[0] )
			{
				ri.Printf( PRINT_WARNING, "WARNING: missing parameter for 'depthfunc' keyword in shader '%s'\n", shader.name );
				return qfalse;
			}

			if ( !Q_stricmp( token, "lequal" ) )
			{
				depthFuncBits = 0;
			}
			else if ( !Q_stricmp( token, "equal" ) )
			{
				depthFuncBits = GLS_DEPTHFUNC_EQUAL;
			}
			else
			{
				ri.Printf( PRINT_WARNING, "WARNING: unknown depthfunc '%s' in shader '%s'\n", token, shader.name );
				continue;
			}
		}
		//
		// detail
		//
		else if ( !Q_stricmp( token, "detail" ) )
		{
			stage->isDetail = qtrue;
		}
		//
		// blendfunc <srcFactor> <dstFactor>
		// or blendfunc <add|filter|blend>
		//
		else if ( !Q_stricmp( token, "blendfunc" ) )
		{
			token = COM_ParseExt( text, qfalse );
			if ( token[0] == 0 )
			{
				ri.Printf( PRINT_WARNING, "WARNING: missing parm for blendFunc in shader '%s'\n", shader.name );
				continue;
			}
			// check for "simple" blends first
			if ( !Q_stricmp( token, "add" ) ) {
				blendSrcBits = GLS_SRCBLEND_ONE;
				blendDstBits = GLS_DSTBLEND_ONE;
			} else if ( !Q_stricmp( token, "filter" ) ) {
				blendSrcBits = GLS_SRCBLEND_DST_COLOR;
				blendDstBits = GLS_DSTBLEND_ZERO;
			} else if ( !Q_stricmp( token, "blend" ) ) {
				blendSrcBits = GLS_SRCBLEND_SRC_ALPHA;
				blendDstBits = GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA;
			} else {
				// complex double blends
				blendSrcBits = NameToSrcBlendMode( token );

				token = COM_ParseExt( text, qfalse );
				if ( token[0] == 0 )
				{
					ri.Printf( PRINT_WARNING, "WARNING: missing parm for blendFunc in shader '%s'\n", shader.name );
					continue;
				}
				blendDstBits = NameToDstBlendMode( token );
			}

			// clear depth mask for blended surfaces
			if ( !depthMaskExplicit )
			{
				depthMaskBits = 0;
			}
		}
		//
		// rgbGen
		//
		else if ( !Q_stricmp( token, "rgbGen" ) )
		{
			token = COM_ParseExt( text, qfalse );
			if ( token[0] == 0 )
			{
				ri.Printf( PRINT_WARNING, "WARNING: missing parameters for rgbGen in shader '%s'\n", shader.name );
				continue;
			}

			if ( !Q_stricmp( token, "wave" ) )
			{
				ParseWaveForm( text, &stage->rgbWave );
				stage->rgbGen = CGEN_WAVEFORM;
			}
			else if ( !Q_stricmp( token, "colorwave" ) )
			{
				vec3_t	color;

				ParseVector( text, 3, color );
				stage->constantColor[0] = color[0] * 255.0;
				stage->constantColor[1] = color[1] * 255.0;
				stage->constantColor[2] = color[2] * 255.0;

				ParseWaveForm( text, &stage->rgbWave );
				stage->rgbGen = CGEN_MULTIPLY_BY_WAVEFORM;
			}
			else if ( !Q_stricmp( token, "identity" ) )
			{
				stage->rgbGen = CGEN_IDENTITY;
			}
			else if ( !Q_stricmp( token, "identityLighting" ) )
			{
				stage->rgbGen = CGEN_IDENTITY_LIGHTING;
			}
			else if ( !Q_stricmp( token, "global" ) )
			{
				stage->rgbGen = CGEN_GLOBAL_COLOR;
			}
			else if ( !Q_stricmp( token, "entity" ) || !Q_stricmp( token, "fromentity" ) )
			{
				stage->rgbGen = CGEN_ENTITY;
			}
			else if ( !Q_stricmp( token, "oneMinusEntity" ) )
			{
				stage->rgbGen = CGEN_ONE_MINUS_ENTITY;
			}
			else if ( !Q_stricmp( token, "vertex" ) || !Q_stricmp( token, "fromclient" ) )
			{
				stage->rgbGen = CGEN_VERTEX;
				if ( stage->alphaGen == 0 ) {
					stage->alphaGen = AGEN_VERTEX;
				}
			}
			else if ( !Q_stricmp( token, "exactVertex" ) )
			{
				stage->rgbGen = CGEN_EXACT_VERTEX;
			}
			else if ( !Q_stricmp( token, "lightingDiffuse" ) )
			{
				stage->rgbGen = CGEN_LIGHTING_DIFFUSE;
			}
			else if ( !Q_stricmp( token, "oneMinusVertex" ) )
			{
				stage->rgbGen = CGEN_ONE_MINUS_VERTEX;
			}
			else if ( !Q_stricmp( token, "globalColor" ) )
			{
				stage->rgbGen = CGEN_GLOBAL_COLOR;
			}
			else if ( !Q_stricmp( token, "const" ) || !Q_stricmp( token, "constant" ) )
			{
				vec3_t	color;

				ParseVector( text, 3, color );
				stage->rgbGen = CGEN_CONSTANT;
				stage->constantColor[0] = color[0] * 255.0;
				stage->constantColor[1] = color[1] * 255.0;
				stage->constantColor[2] = color[2] * 255.0;
			}
			else
			{
				ri.Printf( PRINT_WARNING, "WARNING: unknown rgbGen parameter '%s' in shader '%s'\n", token, shader.name );
				continue;
			}
		}
		//
		// alphaGen
		//
		else if ( !Q_stricmp( token, "alphaGen" ) )
		{
			token = COM_ParseExt( text, qfalse );
			if ( token[0] == 0 )
			{
				ri.Printf( PRINT_WARNING, "WARNING: missing parameters for alphaGen in shader '%s'\n", shader.name );
				continue;
			}

			if ( !Q_stricmp( token, "wave" ) )
			{
				ParseWaveForm( text, &stage->alphaWave );
				stage->alphaGen = AGEN_WAVEFORM;
			}
			else if ( !Q_stricmp( token, "identity" ) )
			{
				stage->alphaGen = AGEN_IDENTITY;
			}
			else if ( !Q_stricmp( token, "global" ) )
			{
				stage->alphaGen = AGEN_GLOBAL_ALPHA;
			}
			else if ( !Q_stricmp( token, "entity" ) || !Q_stricmp( token, "fromentity" ) )
			{
				stage->alphaGen = AGEN_ENTITY;
			}
			else if ( !Q_stricmp( token, "oneMinusEntity" ) )
			{
				stage->alphaGen = AGEN_ONE_MINUS_ENTITY;
			}
			else if ( !Q_stricmp( token, "vertex" ) || !Q_stricmp( token, "fromclient" ) )
			{
				stage->alphaGen = AGEN_VERTEX;
			}
			else if ( !Q_stricmp( token, "lightingSpecular" ) )
			{
				shader.needsNormal = qtrue;
				stage->alphaMax = 255;
				VectorSet( stage->specOrigin, -960, 1980, 96 );
				stage->alphaGen = AGEN_LIGHTING_SPECULAR;
				token = COM_ParseExt( text, qfalse );
				if ( token[0] )
				{
					stage->alphaMax = atof( token ) * 255.0;
					ParseVector( text, 3, stage->specOrigin );
				}
			}
			else if ( !Q_stricmp( token, "oneMinusVertex" ) )
			{
				stage->alphaGen = AGEN_ONE_MINUS_VERTEX;
			}
			else if ( !Q_stricmp( token, "portal" ) )
			{
				stage->alphaGen = AGEN_PORTAL;
				token = COM_ParseExt( text, qfalse );
				if ( token[0] == 0 )
				{
					shader.portalRange = 256;
					ri.Printf( PRINT_WARNING, "WARNING: missing range parameter for alphaGen portal in shader '%s', defaulting to 256\n", shader.name );
				}
				else
				{
					shader.portalRange = atof( token );
				}
			}
			else if ( !Q_stricmp( token, "dot" ) )
			{
				shader.needsNormal = qtrue;
				stage->alphaMin = 0;
				stage->alphaMax = 1;
				stage->alphaGen = AGEN_DOT;
				token = COM_ParseExt( text, qfalse );
				if ( token[0] )
				{
					stage->alphaMin = atof( token );
					token = COM_ParseExt( text, qfalse );
					if ( token[0] )
					{
						stage->alphaMax = atof( token );
					}
				}
			}
			else if ( !Q_stricmp( token, "oneMinusDot" ) )
			{
				shader.needsNormal = qtrue;
				stage->alphaMin = 0;
				stage->alphaMax = 1;
				stage->alphaGen = AGEN_ONE_MINUS_DOT;
				token = COM_ParseExt( text, qfalse );
				if ( token[0] )
				{
					stage->alphaMin = atof( token );
					token = COM_ParseExt( text, qfalse );
					if ( token[0] )
					{
						stage->alphaMax = atof( token );
					}
				}
			}
			else if ( !Q_stricmp( token, "globalAlpha" ) )
			{
				stage->alphaGen = AGEN_GLOBAL_ALPHA;
			}
			else if ( !Q_stricmp( token, "const" ) || !Q_stricmp( token, "constant" ) )
			{
				token = COM_ParseExt( text, qfalse );
				if ( token[0] )
				{
					int		alpha;

					alpha = ( float )atof( token ) * 255.0;
					if ( alpha < 0 || alpha > 255 )
					{
						ri.Printf( PRINT_WARNING, "WARNING: alphaGen constant %d out of [0..1] range in shader '%s'\n", alpha, shader.name );
					}
					else
					{
						stage->alphaGen = AGEN_CONSTANT;
						stage->constantColor[3] = alpha;
					}
				}
				else
				{
					ri.Printf( PRINT_WARNING, "WARNING: no alphaGen constant specified in shader '%s'\n", shader.name );
				}
			}
			else if ( !Q_stricmp( token, "skyAlpha" ) )
			{
				stage->alphaGen = AGEN_SKYALPHA;
			}
			else if ( !Q_stricmp( token, "oneMinusSkyAlpha" ) )
			{
				stage->alphaGen = AGEN_ONE_MINUS_SKYALPHA;
			}
			else
			{
				ri.Printf( PRINT_WARNING, "WARNING: unknown alphaGen parameter '%s' in shader '%s'\n", token, shader.name );
				continue;
			}
		}
		//
		// tcGen <function>
		//
		else if ( !Q_stricmp(token, "texgen") || !Q_stricmp( token, "tcGen" ) )
		{
			token = COM_ParseExt( text, qfalse );
			if ( token[0] == 0 )
			{
				ri.Printf( PRINT_WARNING, "WARNING: missing texgen parm in shader '%s'\n", shader.name );
				continue;
			}

			if ( !Q_stricmp( token, "environment" ) )
			{
				shader.needsNormal = qtrue;
				stage->bundle[cntBundle].tcGen = TCGEN_ENVIRONMENT_MAPPED;
			}
			else if ( !Q_stricmp( token, "lightmap" ) )
			{
				stage->bundle[cntBundle].tcGen = TCGEN_LIGHTMAP;
			}
			else if ( !Q_stricmp( token, "texture" ) || !Q_stricmp( token, "base" ) )
			{
				stage->bundle[cntBundle].tcGen = TCGEN_TEXTURE;
			}
			else if ( !Q_stricmp( token, "vector" ) )
			{
				ParseVector( text, 3, stage->bundle[0].tcGenVectors[0] );
				ParseVector( text, 3, stage->bundle[0].tcGenVectors[1] );

				stage->bundle[cntBundle].tcGen = TCGEN_VECTOR;
			}
			else
			{
				ri.Printf( PRINT_WARNING, "WARNING: unknown texgen parm in shader '%s'\n", shader.name );
			}
		}
		//
		// tcMod <type> <...>
		//
		else if ( !Q_stricmp( token, "tcMod" ) )
		{
			char buffer[1024] = "";

			while ( 1 )
			{
				token = COM_ParseExt( text, qfalse );
				if ( token[0] == 0 )
					break;
				Q_strcat( buffer, sizeof( buffer ), token );
				Q_strcat( buffer, sizeof( buffer ), " " );
			}

			ParseTexMod( buffer, stage, cntBundle );

			continue;
		}
		//
		// depthmask
		//
		else if ( !Q_stricmp( token, "depthwrite" ) || !Q_stricmp( token, "depthmask" ) )
		{
			depthMaskBits = GLS_DEPTHMASK_TRUE;
			depthMaskExplicit = qtrue;

			continue;
		}
		else if ( !Q_stricmp( token, "noDepthTest" ) )
		{
			depthTestBits = GLS_DEPTHTEST_DISABLE;
			continue;
		}
		else if ( !Q_stricmp( token, "nextBundle" ) )
		{
			if ( !qglActiveTextureARB )
			{
				ri.Printf( PRINT_WARNING, "WARNING: nextBundle on a card without multitexturing in shader '%s'\n", shader.name );
				return qfalse;
			}

			cntBundle++;
			stage->multitextureEnv &= ~MTENV_ADD;
			stage->multitextureEnv |= MTENV_MODULATE;
			if ( cntBundle + 1 > NUM_TEXTURE_BUNDLES )
			{
				ri.Printf( PRINT_WARNING, "WARNING: too many nextBundle commands in shader '%s'\n", shader.name );
				return qfalse;
			}
			continue;
		}
		else if ( !Q_stricmp( token, "frameFromEntity" ) )
		{
			stage->bundle[cntBundle].frameFromEntity = qtrue;
			continue;
		}
		else
		{
			ri.Printf( PRINT_WARNING, "WARNING: unknown parameter '%s' in shader '%s'\n", token, shader.name );
			return qfalse;
		}
	}

	//
	// if cgen isn't explicitly specified, use either identity or identitylighting
	//
	if ( stage->rgbGen == CGEN_BAD ) {
		if ( ( cntBundle > 0 || !stage->bundle[0].isLightmap ) &&
			( blendSrcBits == 0 ||
			blendSrcBits == GLS_SRCBLEND_ONE ||
			blendSrcBits == GLS_SRCBLEND_SRC_ALPHA ) ) {
			stage->rgbGen = CGEN_IDENTITY_LIGHTING;
		} else {
			stage->rgbGen = CGEN_IDENTITY;
		}
	}


	//
	// implicitly assume that a GL_ONE GL_ZERO blend mask disables blending
	//
	if ( ( blendSrcBits == GLS_SRCBLEND_ONE ) &&
		 ( blendDstBits == GLS_DSTBLEND_ZERO ) )
	{
		blendDstBits = blendSrcBits = 0;
		depthMaskBits = GLS_DEPTHMASK_TRUE;
	}

	if ( depthTestBits == GLS_DEPTHTEST_DISABLE )
	{
		depthMaskBits = 0;
	}

	// decide which agens we can skip
	if ( stage->alphaGen == CGEN_IDENTITY ) {
		if ( stage->rgbGen == CGEN_IDENTITY
			|| stage->rgbGen == CGEN_LIGHTING_DIFFUSE ) {
			stage->alphaGen = AGEN_SKIP;
		}
	}

	//
	// compute state bits
	//
	stage->stateBits = depthMaskBits |
		               blendSrcBits | blendDstBits |
					   atestBits |
					   depthFuncBits |
					   depthTestBits;

	return qtrue;
}

/*
===============
ParseDeform

deformVertexes wave <spread> <waveform> <base> <amplitude> <phase> <frequency>
deformVertexes normal <frequency> <amplitude>
deformVertexes move <vector> <waveform> <base> <amplitude> <phase> <frequency>
deformVertexes bulge <bulgeWidth> <bulgeHeight> <bulgeSpeed>
deformVertexes projectionShadow
deformVertexes autoSprite
deformVertexes autoSprite2
deformVertexes text[0-7]
===============
*/
static void ParseDeform( char **text ) {
	char	*token;
	deformStage_t	*ds;

	token = COM_ParseExt( text, qfalse );
	if ( token[0] == 0 )
	{
		ri.Printf( PRINT_WARNING, "WARNING: missing deform parm in shader '%s'\n", shader.name );
		return;
	}

	if ( shader.numDeforms == MAX_SHADER_DEFORMS ) {
		ri.Printf( PRINT_WARNING, "WARNING: MAX_SHADER_DEFORMS in '%s'\n", shader.name );
		return;
	}

	ds = &shader.deforms[ shader.numDeforms ];
	shader.numDeforms++;

	if ( !Q_stricmp( token, "projectionShadow" ) ) {
		ds->deformation = DEFORM_PROJECTION_SHADOW;
		return;
	}

	if ( !Q_stricmp( token, "autosprite" ) ) {
		ds->deformation = DEFORM_AUTOSPRITE;
		return;
	}

	if ( !Q_stricmp( token, "autosprite2" ) ) {
		ds->deformation = DEFORM_AUTOSPRITE2;
		return;
	}

	if ( !Q_stricmpn( token, "text", 4 ) ) {
		int		n;

		n = token[4] - '0';
		if ( n < 0 || n > 7 ) {
			n = 0;
		}
		ds->deformation = DEFORM_TEXT0 + n;
		shader.needsNormal = qtrue;
		return;
	}

	if ( !Q_stricmp( token, "bulge" ) )	{
		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing deformVertexes bulge parm in shader '%s'\n", shader.name );
			return;
		}
		ds->bulgeWidth = atof( token );

		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing deformVertexes bulge parm in shader '%s'\n", shader.name );
			return;
		}
		ds->bulgeHeight = atof( token );

		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing deformVertexes bulge parm in shader '%s'\n", shader.name );
			return;
		}
		ds->bulgeSpeed = atof( token );

		ds->deformation = DEFORM_BULGE;
		shader.needsNormal = qtrue;
		return;
	}

	if ( !Q_stricmp( token, "wave" ) )
	{
		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing deformVertexes parm in shader '%s'\n", shader.name );
			return;
		}

		if ( atof( token ) != 0 )
		{
			ds->deformationSpread = 1.0f / atof( token );
		}
		else
		{
			ds->deformationSpread = 100.0f;
			ri.Printf( PRINT_WARNING, "WARNING: illegal div value of 0 in deformVertexes command for shader '%s'\n", shader.name );
		}

		ParseWaveForm( text, &ds->deformationWave );
		ds->deformation = DEFORM_WAVE;
		shader.needsNormal = qtrue;
		return;
	}

	if ( !Q_stricmp( token, "normal" ) )
	{
		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing deformVertexes parm in shader '%s'\n", shader.name );
			return;
		}
		ds->deformationWave.amplitude = atof( token );

		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing deformVertexes parm in shader '%s'\n", shader.name );
			return;
		}
		ds->deformationWave.frequency = atof( token );

		ds->deformation = DEFORM_NORMALS;
		shader.needsNormal = qtrue;
		return;
	}

	if ( !Q_stricmp( token, "wavenormal" ) )
	{
		token = COM_ParseExt( text, qfalse );
		if ( token[0] == 0 )
		{
			ri.Printf( PRINT_WARNING, "WARNING: missing deformVertexes parm in shader '%s'\n", shader.name );
			return;
		}

		if ( atof( token ) != 0 )
		{
			ds->deformationSpread = 1.0f / atof( token );
		}
		else
		{
			ds->deformationSpread = 100.0f;
			ri.Printf( PRINT_WARNING, "WARNING: illegal div value of 0 in deformVertexes command for shader '%s'\n", shader.name );
		}

		ParseVector( text, 3, ds->moveVector );
		ParseWaveForm( text, &ds->deformationWave );
		ds->deformation = DEFORM_WAVENORMALS;
		shader.needsNormal = qtrue;
		return;
	}

	if ( !Q_stricmp( token, "move" ) ) {
		ParseVector( text, 3, ds->moveVector );
		ParseWaveForm( text, &ds->deformationWave );
		ds->deformation = DEFORM_MOVE;
		return;
	}

	ri.Printf( PRINT_WARNING, "WARNING: unknown deformVertexes subtype '%s' found in shader '%s'\n", token, shader.name );
}


/*
===============
ParseSkyParms

skyParms <outerbox> <cloudheight> <innerbox>
===============
*/
static void ParseSkyParms( char **text ) {
	char		*token;
	static char	*suf[6] = {"rt", "bk", "lf", "ft", "up", "dn"};
	char		pathname[MAX_QPATH];
	int			i;

	// outerbox
	token = COM_ParseExt( text, qfalse );
	if ( token[0] == 0 ) {
		ri.Printf( PRINT_WARNING, "WARNING: 'skyParms' missing parameter in shader '%s'\n", shader.name );
		return;
	}
	if ( strcmp( token, "-" ) ) {
		for (i=0 ; i<6 ; i++) {
			Com_sprintf( pathname, sizeof(pathname), "%s_%s.tga"
				, token, suf[i] );
			shader.sky.outerbox[i] = R_FindImageFile( ( char * ) pathname, qtrue, qtrue, shader_force32bit, GL_CLAMP_TO_EDGE );
			if ( !shader.sky.outerbox[i] ) {
				shader.sky.outerbox[i] = tr.defaultImage;
			}
		}
	}

	// cloudheight
	token = COM_ParseExt( text, qfalse );
	if ( token[0] == 0 ) {
		ri.Printf( PRINT_WARNING, "WARNING: 'skyParms' missing parameter in shader '%s'\n", shader.name );
		return;
	}
	shader.sky.cloudHeight = atof( token );
	if ( !shader.sky.cloudHeight ) {
		shader.sky.cloudHeight = 512;
	}
	R_InitSkyTexCoords( shader.sky.cloudHeight );


	// innerbox
	token = COM_ParseExt( text, qfalse );
	if ( token[0] == 0 ) {
		ri.Printf( PRINT_WARNING, "WARNING: 'skyParms' missing parameter in shader '%s'\n", shader.name );
		return;
	}
	if ( strcmp( token, "-" ) ) {
		for (i=0 ; i<6 ; i++) {
			Com_sprintf( pathname, sizeof(pathname), "%s_%s.tga"
				, token, suf[i] );
			shader.sky.innerbox[i] = R_FindImageFile( ( char * ) pathname, qtrue, qtrue, shader_force32bit, GL_CLAMP_TO_EDGE );
			if ( !shader.sky.innerbox[i] ) {
				shader.sky.innerbox[i] = tr.defaultImage;
			}
		}
	}

	shader.isSky = qtrue;
}


/*
=================
ParseSort
=================
*/
void ParseSort( char **text ) {
	char	*token;

	token = COM_ParseExt( text, qfalse );
	if ( token[0] == 0 ) {
		ri.Printf( PRINT_WARNING, "WARNING: missing sort parameter in shader '%s'\n", shader.name );
		return;
	}

	if ( !Q_stricmp( token, "portal" ) ) {
		shader.sort = SS_PORTAL;
	} else if ( !Q_stricmp( token, "sky" ) ) {
		shader.sort = SS_ENVIRONMENT;
	} else if ( !Q_stricmp( token, "opaque" ) ) {
		shader.sort = SS_OPAQUE;
	}else if ( !Q_stricmp( token, "decal" ) ) {
		shader.sort = SS_DECAL;
	} else if ( !Q_stricmp( token, "seeThrough" ) ) {
		shader.sort = SS_SEE_THROUGH;
	} else if ( !Q_stricmp( token, "banner" ) ) {
		shader.sort = SS_BANNER;
	} else if ( !Q_stricmp( token, "additive" ) ) {
		shader.sort = SS_BLEND1;
	} else if ( !Q_stricmp( token, "nearest" ) ) {
		shader.sort = SS_NEAREST;
	} else if ( !Q_stricmp( token, "underwater" ) ) {
		shader.sort = SS_UNDERWATER;
	} else {
		shader.sort = atof( token );
	}
}

/*
=================
ParseShader

The current text pointer is at the explicit text definition of the
shader.  Parse it into the global shader variable.  Later functions
will optimize it.
=================
*/
static qboolean ParseShader( char **text )
{
	char *token;
	int s;
	int matchingendifs;

	matchingendifs = 0;
	s = 0;

	token = COM_ParseExt( text, qtrue );
	if ( token[0] != '{' )
	{
		ri.Printf( PRINT_WARNING, "WARNING: expecting '{', found '%s' instead in shader '%s'\n", token, shader.name );
		return qfalse;
	}

	while ( 1 )
	{
		token = COM_ParseExt( text, qtrue );
		if ( !token[0] )
		{
			ri.Printf( PRINT_WARNING, "WARNING: no concluding '}' in shader %s\n", shader.name );
			return qfalse;
		}

		// end of shader definition
		if ( token[0] == '}' )
		{
			break;
		}
		// stage definition
		else if ( token[0] == '{' )
		{
			if ( s >= MAX_SHADER_STAGES )
			{
				ri.Printf( PRINT_WARNING, "WARNING: too many stages in shader %s\n", shader.name );
				return qfalse;
			}
			if ( !ParseStage( &unfoggedStages[s], text ) )
			{
				return qfalse;
			}
			unfoggedStages[s].active = qtrue;
			if ( s > 0 )
			{
				if ( !( unfoggedStages[s].stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS ) ) )
				{
					ri.Printf( PRINT_WARNING, "WARNING: shader '%s' has opaque maps defined after stage 0!!!\n", shader.name );
				}
				if ( unfoggedStages[s].stateBits & GLS_DEPTHMASK_TRUE )
				{
					ri.Printf( PRINT_WARNING, "WARNING: shader '%s' has depthmask enabled after stage 0!!!\n", shader.name );
				}
			}
			s++;
			continue;
		}
		// skip stuff that only the QuakeEdRadient needs
		else if ( !Q_stricmpn( token, "qer", 3 ) ) {
			SkipRestOfLine( text );
			continue;
		}
		// skip stuff that only q3map or the server needs
		else if ( !Q_stricmp( token, "surfaceParm" ) || !Q_stricmp( token, "surfaceLight" ) || !Q_stricmp( token, "surfaceColor" ) ||
				  !Q_stricmp( token, "surfaceAngle" ) || !Q_stricmp( token, "surfaceDensity" ) ) {
			if ( !Q_stricmp( token, "surfaceParm" ) ) {
				token = COM_ParseExt( text, qfalse );
				ParseSurfaceParm( token, &shader.surfaceFlags, &shader.contentFlags );
			} else {
				SkipRestOfLine( text );
			}
			continue;
		}
		// sun parms
		else if ( !Q_stricmp( token, "q3map_sun" ) ) {
			float	a, b;

			token = COM_ParseExt( text, qfalse );
			tr.sunLight[0] = atof( token );
			token = COM_ParseExt( text, qfalse );
			tr.sunLight[1] = atof( token );
			token = COM_ParseExt( text, qfalse );
			tr.sunLight[2] = atof( token );

			VectorNormalize( tr.sunLight );

			token = COM_ParseExt( text, qfalse );
			a = atof( token );
			VectorScale( tr.sunLight, a, tr.sunLight);

			token = COM_ParseExt( text, qfalse );
			a = atof( token );
			a = a / 180 * M_PI;

			token = COM_ParseExt( text, qfalse );
			b = atof( token );
			b = b / 180 * M_PI;

			tr.sunDirection[0] = cos( a ) * cos( b );
			tr.sunDirection[1] = sin( a ) * cos( b );
			tr.sunDirection[2] = sin( b );
		}
		// skip stuff that only the q3map needs
		else if ( !Q_stricmpn( token, "q3map", 5 ) ) {
			SkipRestOfLine( text );
			continue;
		}
		else if ( !Q_stricmp( token, "deformVertexes" ) ) {
			ParseDeform( text );
			continue;
		}
		else if ( !Q_stricmp( token, "tesssize" ) ) {
			SkipRestOfLine( text );
			continue;
		}
		else if ( !Q_stricmp( token, "subdivisions" ) ) {
			token = COM_ParseExt( text, qfalse );
			if ( !token[0] )
			{
				ri.Printf( PRINT_WARNING, "WARNING: missing subdivisions parms in shader '%s'\n", shader.name );
				continue;
			}
			shader.subdivisions = atof( token );
			continue;
		}
		// no mip maps
		else if ( !Q_stricmp( token, "nomipmaps" ) )
		{
			shader_noMipMaps = qtrue;
			continue;
		}
		// no picmip adjustment
		else if ( !Q_stricmp( token, "nopicmip" ) )
		{
			shader_noPicMip = qtrue;
			continue;
		}
		else if ( !Q_stricmp( token, "force32bit" ) )
		{
			shader_force32bit = qtrue;
			continue;
		}
		// polygonOffset
		else if ( !Q_stricmp( token, "polygonOffset" ) )
		{
			shader.polygonOffset = qtrue;
			continue;
		}
		// entityMergable, allowing sprite surfaces from multiple entities
		// to be merged into one batch.  This is a savings for smoke
		// puffs and blood, but can't be used for anything where the
		// shader calcs (not the surface function) reference the entity color or scroll
		else if ( !Q_stricmp( token, "entityMergable" ) )
		{
			shader.entityMergable = qtrue;
			continue;
		}
		// fogParms
		else if ( !Q_stricmp( token, "fogParms" ) )
		{
			if ( !ParseVector( text, 3, shader.fogParms.color ) ) {
				return qfalse;
			}

			token = COM_ParseExt( text, qfalse );
			if ( !token[0] )
			{
				ri.Printf( PRINT_WARNING, "WARNING: missing depth for opaque parm for 'fogParms' keyword in shader '%s'\n", shader.name );
				continue;
			}
			shader.fogParms.depthForOpaque = atof( token );

			// skip any old gradient directions
			SkipRestOfLine( text );
			continue;
		}
		else if ( !Q_stricmp( token, "foggen" ) )
		{
			ParseWaveForm( text, &shader.fogParms.fogGen );
			continue;
		}
		// portal
		else if ( !Q_stricmp(token, "portal") )
		{
			shader.sort = SS_PORTAL;
			continue;
		}
		// skyparms <cloudheight> <outerbox> <innerbox>
		else if ( !Q_stricmp( token, "skyparms" ) )
		{
			ParseSkyParms( text );
			continue;
		}
		else if ( !Q_stricmp( token, "portalsky" ) )
		{
			shader.sort = SS_PORTALSKY;
			shader.isPortalSky = qtrue;
			continue;
		}
		// light <value> determines flaring in q3map, not needed here
		else if ( !Q_stricmp(token, "light") )
		{
			token = COM_ParseExt( text, qfalse );
			continue;
		}
		else if ( !Q_stricmp( token, "spritegen" ) )
		{
			token = COM_ParseExt( text, qfalse );
			if ( token[0] == 0 )
			{
				ri.Printf( PRINT_WARNING, "WARNING: missing spritegen parm in shader '%s'\n", shader.name );
				continue;
			}

			if ( !Q_stricmp( token, "parallel" ) )
			{
				shader.sprite.type = SPRITE_PARALLEL;
			}
			else if ( !Q_stricmp( token, "parallel_oriented" ) )
			{
				shader.sprite.type = SPRITE_PARALLEL_ORIENTED;
			}
			else if ( !Q_stricmp( token, "parallel_upright" ) )
			{
				shader.sprite.type = SPRITE_PARALLEL_UPRIGHT;
			}
			else if ( !Q_stricmp( token, "oriented" ) )
			{
				shader.sprite.type = SPRITE_ORIENTED;
			}
			shader.sprite.scale = 1.0f;
			continue;
		}
		else if ( !Q_stricmp( token, "spritescale" ) )
		{
			token = COM_ParseExt( text, qfalse );
			if ( token[0] == 0 )
			{
				ri.Printf( PRINT_WARNING, "WARNING: missing spritescale parm in shader '%s'\n", shader.name );
				continue;
			}
			shader.sprite.scale = atof( token );
			continue;
		}
		// cull <face>
		else if ( !Q_stricmp( token, "cull") )
		{
			token = COM_ParseExt( text, qfalse );
			if ( token[0] == 0 )
			{
				ri.Printf( PRINT_WARNING, "WARNING: missing cull parms in shader '%s'\n", shader.name );
				continue;
			}

			if ( !Q_stricmp( token, "none" ) || !Q_stricmp( token, "twosided" ) || !Q_stricmp( token, "disable" ) )
			{
				shader.cullType = CT_TWO_SIDED;
			}
			else if ( !Q_stricmp( token, "back" ) || !Q_stricmp( token, "backside" ) || !Q_stricmp( token, "backsided" ) )
			{
				shader.cullType = CT_BACK_SIDED;
			}
			else
			{
				ri.Printf( PRINT_WARNING, "WARNING: invalid cull parm '%s' in shader '%s'\n", token, shader.name );
			}
			continue;
		}
		else if ( !Q_stricmp( token, "fogonly" ) )
		{
			unfoggedStages[0].active = qtrue;
			unfoggedStages[0].bundle[0].image[0] = tr.whiteImage;
			unfoggedStages[0].stateBits = GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA;
			foggedStages[0] = unfoggedStages[0];
			fogOnly = qtrue;
			continue;
		}
		// sort
		else if ( !Q_stricmp( token, "sort" ) )
		{
			ParseSort( text );
			continue;
		}
		else if ( !Q_stricmp( token, "if" ) )
		{
			qboolean	passed;

			token = COM_ParseExt( text, qfalse );
			if ( !Q_stricmp( token, "mtex" ) )
			{
				passed = qglActiveTextureARB != NULL;
			}
			else if ( !Q_stricmp( token, "no_mtex" ) )
			{
				passed = qglActiveTextureARB == NULL;
			}
			else if ( !Q_stricmp( token, "shaderlod" ) )
			{
				token = COM_ParseExt( text, qtrue );
				passed = atof( token ) < r_shaderlod->value;
			}
			else if ( !Q_stricmp( token, "0" ) )
			{
				passed = qfalse;
			}
			else if ( !Q_stricmp( token, "1" ) )
			{
				passed = qtrue;
			}
			else
			{
				ri.Printf( PRINT_WARNING, "WARNING: invalid if argument '%s' in shader '%s', not passing.\n", token, shader.name );
				passed = qfalse;
			}

			if ( passed )
			{
				matchingendifs++;
			}
			else
			{
				int		nest;

				SkipRestOfLine( text );
				nest = 1;
				do
				{
					token = COM_ParseExt( text, qtrue );
					if ( !token[0] )
					{
						ri.Printf( PRINT_WARNING, "WARNING: no matching endif in shader '%s'\n", shader.name );
						break;
					}
					if ( !Q_stricmp( token, "if" ) )
					{
						nest++;
					}
					else if ( !Q_stricmp( token, "endif" ) )
					{
						nest--;
						continue;
					}
					SkipRestOfLine( text );
				} while ( nest );
			}
			continue;
		}
		else if ( !Q_stricmp( token, "endif" ) )
		{
			if ( --matchingendifs < 0 )
			{
				ri.Printf( PRINT_WARNING, "WARNING: unmatched endif in shader '%s'\n", shader.name );
			}
			continue;
		}
		else
		{
			ri.Printf( PRINT_WARNING, "WARNING: unknown general shader parameter '%s' in '%s'\n", token, shader.name );
			return qfalse;
		}
	}

	//
	// ignore shaders that don't have any stages, unless it is a sky or fog
	//
	if ( s == 0 && !shader.isSky && !fogOnly && !(shader.contentFlags & CONTENTS_FOG ) && !( shader.surfaceFlags & SURF_NODRAW ) ) {
		return qfalse;
	}

	shader.explicitlyDefined = qtrue;

	if ( s && fogOnly )
	{
		ri.Printf( PRINT_WARNING, "WARNING: shader '%s' is marked as fogonly in addition to having regular stages\n", shader.name );
	}

	return qtrue;
}

/*
========================================================================================

SHADER OPTIMIZATION AND FOGGING

========================================================================================
*/

#ifdef ALICE_VITA
// Only the unmodified RGBA and primary UV arrays. The runtime iterator
// also checks the actual view, lighting and client state of this batch.
static qboolean VitaVertexStage( const shader_t *s, const shaderStage_t *p ) {
	return s->numUnfoggedPasses == 1 && !s->numDeforms && !s->polygonOffset &&
		!s->isSky && p->active && !p->isDetail && !p->adjustColorsForFog &&
		!p->multitextureEnv && !p->bundle[1].image[0] &&
		p->bundle[0].image[0] && !p->bundle[0].vertexLightmap &&
		p->bundle[0].tcGen == TCGEN_TEXTURE && !p->bundle[0].numTexMods &&
		( p->rgbGen == CGEN_VERTEX || p->rgbGen == CGEN_EXACT_VERTEX ) &&
		( p->alphaGen == AGEN_VERTEX || p->alphaGen == AGEN_SKIP );
}
#endif

/*
===================
ComputeStageIteratorFunc

See if we can use on of the simple fastpath stage functions,
otherwise set to the generic stage function
===================
*/
void ComputeStageIteratorFunc( void )
{
	shader.optimalStageIteratorFunc = RB_StageIteratorGeneric;

	//
	// see if this should go into the sky path
	//
	if ( shader.isSky )
	{
		shader.optimalStageIteratorFunc = RB_StageIteratorSky;
		goto done;
	}

	if ( r_ignoreFastPath->integer )
	{
		return;
	}

#ifdef ALICE_VITA
	if ( rbVitaDrawVertexStage && VitaVertexStage( &shader, unfoggedStages ) ) {
		shader.optimalStageIteratorFunc = RB_StageIteratorVitaVertex;
		return;
	}
#endif

	//
	// see if this can go into the vertex lit fast path
	//
	if ( shader.numUnfoggedPasses == 1 )
	{
		if ( unfoggedStages[0].rgbGen == CGEN_LIGHTING_DIFFUSE )
		{
			if ( unfoggedStages[0].alphaGen == AGEN_IDENTITY )
			{
				if ( unfoggedStages[0].bundle[0].tcGen == TCGEN_TEXTURE )
				{
					if ( !shader.polygonOffset )
					{
						if ( !unfoggedStages[0].multitextureEnv )
						{
							if ( !shader.numDeforms )
							{
								shader.optimalStageIteratorFunc = RB_StageIteratorVertexLitTextureUnfogged;
								goto done;
							}
						}
					}
				}
			}
		}
	}

	//
	// see if this can go into an optimized LM, multitextured path
	//
	if ( shader.numUnfoggedPasses == 1 )
	{
		if ( ( unfoggedStages[0].rgbGen == CGEN_IDENTITY ) && ( unfoggedStages[0].alphaGen == AGEN_IDENTITY ) )
		{
			if ( unfoggedStages[0].bundle[0].tcGen == TCGEN_TEXTURE &&
				unfoggedStages[0].bundle[1].tcGen == TCGEN_LIGHTMAP )
			{
				if ( !shader.polygonOffset )
				{
					if ( !shader.numDeforms )
					{
						if ( unfoggedStages[0].multitextureEnv )
						{
							shader.optimalStageIteratorFunc = RB_StageIteratorLightmappedMultitextureUnfogged;
							goto done;
						}
					}
				}
			}
		}
	}

done:
	return;
}

typedef struct {
	int		blend;
	int		multitextureEnv;
} mtexcollapse_t;

/*
================
CollapseMultitexture

Attempt to combine two stages into a single multitexture stage
FIXME: I think modulated add + modulated add collapses incorrectly
=================
*/
static void CollapseMultitexture( int *stagecounter ) {
	int stagenum;
	int abits, bbits;
	int astate, bstate;
	int i, j;
	static mtexcollapse_t mtexBlends[] = {
		{ GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ZERO, MTENV_MODULATE },
		{ GLS_SRCBLEND_ZERO | GLS_DSTBLEND_SRC_COLOR, MTENV_MODULATE },
		{ GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE, MTENV_ADD },
		{ 0, 0 }
	};

	for ( stagenum = 0; stagenum < *stagecounter - 1; stagenum++ ) {
		shaderStage_t	*stage = &unfoggedStages[stagenum];

		// make sure both stages are active
		if ( !stage->active || !stage[1].active ) {
			break;
		}

		if ( stage->multitextureEnv ) {
			continue;
		}

		// on voodoo2, don't combine different tmus
		if ( glConfig.driverType == GLDRV_VOODOO ) {
			if ( stage->bundle[0].image[0]->TMU ==
				 stage[1].bundle[0].image[0]->TMU ) {
				continue;
			}
		}

		astate = stage->stateBits;
		bstate = stage[1].stateBits;
		abits = astate & ( GLS_DSTBLEND_BITS | GLS_SRCBLEND_BITS );
		bbits = bstate & ( GLS_DSTBLEND_BITS | GLS_SRCBLEND_BITS );

		if ( abits == ( GLS_SRCBLEND_ONE | GLS_DSTBLEND_ZERO ) ) {
			abits = 0;
		}

		// make sure that both stages have identical state other than blend modes
		if ( ( astate ^ bstate ) & ~( GLS_DSTBLEND_BITS | GLS_SRCBLEND_BITS | GLS_DEPTHMASK_TRUE ) ) {
			continue;
		}

		if ( abits != bbits && abits ) {
			continue;
		}

		// search for a valid multitexture blend function
		for ( i = 0; mtexBlends[i].blend && bbits != mtexBlends[i].blend; i++ ) {
		}

		// nothing found
		if ( !mtexBlends[i].blend ) {
			continue;
		}

		// GL_ADD is a separate extension
		if ( mtexBlends[i].multitextureEnv == MTENV_ADD && !glConfig.textureEnvAddAvailable ) {
			continue;
		}

		// make sure waveforms have identical parameters
		if ( ( stage->rgbGen != stage[1].rgbGen ) ||
			( stage->alphaGen != stage[1].alphaGen ) )  {
			continue;
		}

		if ( stage->rgbGen == CGEN_WAVEFORM || stage->rgbGen == CGEN_MULTIPLY_BY_WAVEFORM )
		{
			if ( memcmp( &stage->rgbWave,
						 &stage[1].rgbWave,
						 sizeof( stage->rgbWave ) ) )
			{
				continue;
			}
		}
		if ( stage->alphaGen == AGEN_WAVEFORM )
		{
			if ( memcmp( &stage->alphaWave,
						 &stage[1].alphaWave,
						 sizeof( stage->alphaWave ) ) )
			{
				continue;
			}
		}

		stage->multitextureEnv &= ~MTENV_MASK;
		stage->multitextureEnv |= mtexBlends[i].multitextureEnv;

		// All four components belong to the surviving stage. Writing
		// stage[j] here would also overwrite subsequent, unrelated passes.
		for ( j = 0; j < 4; j++ ) {
			int a = stage[0].constantColor[j];
			int b = stage[1].constantColor[j];
			if ( ( stage->multitextureEnv & MTENV_MASK ) == MTENV_ADD ) {
				stage->constantColor[j] = (byte)( a + b > 255 ? 255 : a + b );
			} else {
				stage->constantColor[j] = (byte)( a * b / 255 );
			}
		}

		// make sure that lightmaps are in bundle 1 for 3dfx
		if ( stage->bundle[0].isLightmap )
		{
			stage->bundle[1] = stage->bundle[0];
			stage->bundle[0] = stage[1].bundle[0];
		}
		else
		{
			stage->bundle[1] = stage[1].bundle[0];
		}

		//
		// move down subsequent shaders
		//
		if ( stagenum + 2 < MAX_SHADER_STAGES ) {
			memmove( &unfoggedStages[stagenum + 1], &unfoggedStages[stagenum + 2], sizeof( unfoggedStages[0] ) * ( MAX_SHADER_STAGES - 2 - stagenum ) );
		}
		memset( &unfoggedStages[MAX_SHADER_STAGES-1], 0, sizeof( unfoggedStages[0] ) );

		( *stagecounter )--;
	}
}

/*
==============
SortNewShader

Positions the most recently created shader in the tr.sortedShaders[]
array so that the shader->sort key is sorted reletive to the other
shaders.

Sets shader->sortedIndex
==============
*/
static void SortNewShader( void ) {
	int		i;
	float	sort;
	shader_t	*newShader;

	newShader = tr.shaders[ tr.numShaders - 1 ];
	sort = newShader->sort;

	for ( i = tr.numShaders - 2 ; i >= 0 ; i-- ) {
		if ( tr.sortedShaders[ i ]->sort <= sort ) {
			break;
		}
		tr.sortedShaders[i+1] = tr.sortedShaders[i];
		tr.sortedShaders[i+1]->sortedIndex++;
	}

	newShader->sortedIndex = i+1;
	tr.sortedShaders[i+1] = newShader;
}

/*
====================
GeneratePermanentShader
====================
*/
static shader_t *GeneratePermanentShader( void ) {
	shader_t	*newShader;
	int			i, b;
	int			size;

	if ( tr.numShaders == MAX_SHADERS ) {
		ri.Printf( PRINT_WARNING, "WARNING: GeneratePermanentShader - MAX_SHADERS hit\n");
		currentShader->shader = tr.defaultShader;
		currentShader = NULL;
		return tr.defaultShader;
	}

	newShader = ri.Hunk_Alloc( sizeof( shader_t ) );

	*newShader = shader;

	newShader->next = currentShader->shader;
	currentShader->shader = newShader;

	tr.shaders[ tr.numShaders ] = newShader;
	newShader->index = tr.numShaders;

	tr.sortedShaders[ tr.numShaders ] = newShader;
	newShader->sortedIndex = tr.numShaders;

	tr.numShaders++;

	for ( i = 0 ; i < newShader->numUnfoggedPasses ; i++ ) {
		if ( !unfoggedStages[i].active ) {
			newShader->numUnfoggedPasses = i;
			break;
		}
		newShader->stages[i] = ri.Hunk_Alloc( sizeof( unfoggedStages[i] ) );
		*newShader->stages[i] = unfoggedStages[i];

		for ( b = 0 ; b < NUM_TEXTURE_BUNDLES ; b++ ) {
			size = newShader->stages[i]->bundle[b].numTexMods * sizeof( texModInfo_t );
			if ( size ) {
				newShader->stages[i]->bundle[b].texMods = ri.Hunk_Alloc( size );
				memcpy( newShader->stages[i]->bundle[b].texMods, unfoggedStages[i].bundle[b].texMods, size );
			}
		}
	}

	for ( i = 0 ; i < newShader->numFogPasses ; i++ ) {
		if ( !foggedStages[i].active ) {
			newShader->numFogPasses = i;
			break;
		}
		newShader->fogStages[i] = ri.Hunk_Alloc( sizeof( foggedStages[i] ) );
		*newShader->fogStages[i] = foggedStages[i];

		for ( b = 0 ; b < NUM_TEXTURE_BUNDLES ; b++ ) {
			size = newShader->fogStages[i]->bundle[b].numTexMods * sizeof( texModInfo_t );
			if ( size ) {
				newShader->fogStages[i]->bundle[b].texMods = ri.Hunk_Alloc( size );
				memcpy( newShader->fogStages[i]->bundle[b].texMods, foggedStages[i].bundle[b].texMods, size );
			}
		}
	}

	for ( i = 0 ; i < newShader->numNoGlFogPasses ; i++ ) {
		if ( !alphaFoggedStages[i].active ) {
			newShader->numNoGlFogPasses = i;
			break;
		}
		newShader->noGlFogStages[i] = ri.Hunk_Alloc( sizeof( alphaFoggedStages[i] ) );
		*newShader->noGlFogStages[i] = alphaFoggedStages[i];

		for ( b = 0 ; b < NUM_TEXTURE_BUNDLES ; b++ ) {
			size = newShader->noGlFogStages[i]->bundle[b].numTexMods * sizeof( texModInfo_t );
			if ( size ) {
				newShader->noGlFogStages[i]->bundle[b].texMods = ri.Hunk_Alloc( size );
				memcpy( newShader->noGlFogStages[i]->bundle[b].texMods, alphaFoggedStages[i].bundle[b].texMods, size );
			}
		}
	}

	SortNewShader();

	currentShader = NULL;

	return newShader;
}

/*
=================
VertexLightingCollapse

If vertex lighting is enabled, only render a single
pass, trying to guess which is the correct one to best aproximate
what it is supposed to look like.
=================
*/
static void VertexLightingCollapse( void ) {
	int		stage;
	shaderStage_t	*bestStage;
	int		bestImageRank;
	int		rank;

	// if we aren't opaque, just use the first pass
	if ( shader.sort == SS_OPAQUE ) {

		// pick the best texture for the single pass
		bestStage = &unfoggedStages[0];
		bestImageRank = -999999;

		for ( stage = 0; stage < MAX_SHADER_STAGES; stage++ ) {
			shaderStage_t *pStage = &unfoggedStages[stage];

			if ( !pStage->active ) {
				break;
			}
			rank = 0;

			if ( pStage->bundle[0].isLightmap ) {
				rank -= 100;
			}
			if ( pStage->bundle[0].tcGen != TCGEN_TEXTURE ) {
				rank -= 5;
			}
			if ( pStage->bundle[0].numTexMods ) {
				rank -= 5;
			}
			if ( pStage->rgbGen != CGEN_IDENTITY && pStage->rgbGen != CGEN_IDENTITY_LIGHTING ) {
				rank -= 3;
			}

			if ( rank > bestImageRank  ) {
				bestImageRank = rank;
				bestStage = pStage;
			}
		}

		unfoggedStages[0].bundle[0] = bestStage->bundle[0];
		unfoggedStages[0].stateBits &= ~( GLS_DSTBLEND_BITS | GLS_SRCBLEND_BITS );
		unfoggedStages[0].stateBits |= GLS_DEPTHMASK_TRUE;
		if ( shader.lightmapIndex == LIGHTMAP_NONE ) {
			unfoggedStages[0].rgbGen = CGEN_LIGHTING_DIFFUSE;
		} else {
			unfoggedStages[0].rgbGen = CGEN_EXACT_VERTEX;
		}
		unfoggedStages[0].alphaGen = AGEN_SKIP;
	} else {
		// don't use a lightmap (tesla coils)
		if ( unfoggedStages[0].bundle[0].isLightmap ) {
			unfoggedStages[0] = unfoggedStages[1];
		}

		// if we were in a cross-fade cgen, hack it to normal
		if ( unfoggedStages[0].rgbGen == CGEN_ONE_MINUS_ENTITY || unfoggedStages[1].rgbGen == CGEN_ONE_MINUS_ENTITY ) {
			unfoggedStages[0].rgbGen = CGEN_IDENTITY_LIGHTING;
		}
		if ( ( unfoggedStages[0].rgbGen == CGEN_WAVEFORM && unfoggedStages[0].rgbWave.func == GF_SAWTOOTH )
			&& ( unfoggedStages[1].rgbGen == CGEN_WAVEFORM && unfoggedStages[1].rgbWave.func == GF_INVERSE_SAWTOOTH ) ) {
			unfoggedStages[0].rgbGen = CGEN_IDENTITY_LIGHTING;
		}
		if ( ( unfoggedStages[0].rgbGen == CGEN_WAVEFORM && unfoggedStages[0].rgbWave.func == GF_INVERSE_SAWTOOTH )
			&& ( unfoggedStages[1].rgbGen == CGEN_WAVEFORM && unfoggedStages[1].rgbWave.func == GF_SAWTOOTH ) ) {
			unfoggedStages[0].rgbGen = CGEN_IDENTITY_LIGHTING;
		}
	}

	for ( stage = 1; stage < MAX_SHADER_STAGES; stage++ ) {
		shaderStage_t *pStage = &unfoggedStages[stage];

		if ( !pStage->active ) {
			break;
		}

		memset( pStage, 0, sizeof( *pStage ) );
	}
}

/*
=========================
FinishShader

Returns a freshly allocated shader with all the needed info
from the current global working shader
=========================
*/
static shader_t *FinishShader( void ) {
	int stage;
	qboolean		hasLightmapStage;
	int				i, b;

	if ( !currentShader ) {
		currentShader = FindShaderText( shader.name );
	}

	hasLightmapStage = qfalse;

	if ( shader.defaultShader ) {
		currentShader->shader = tr.defaultShader;
		currentShader = NULL;
		return tr.defaultShader;
	}

	//
	// set sky stuff appropriate
	//
	if ( shader.isPortalSky ) {
		shader.sort = SS_PORTALSKY;
	}
	if ( shader.isSky ) {
		shader.sort = SS_ENVIRONMENT;
	}

	//
	// set polygon offset
	//
	if ( shader.polygonOffset && !shader.sort ) {
		shader.sort = SS_DECAL;
	}

	if ( fogOnly ) {
		shader.sort = SS_FOG;
		foggedStages[0] = unfoggedStages[0];
		unfoggedStages[0].active = qfalse;
	}

	shader.needsLighting = qfalse;

	//
	// set appropriate stage information
	//
	for ( stage = 0; stage < MAX_SHADER_STAGES; stage++ ) {
		shaderStage_t *pStage = &unfoggedStages[stage];

		if ( !pStage->active ) {
			break;
		}

		// check for a missing texture
		if ( !pStage->bundle[0].image[0] ) {
			ri.Printf( PRINT_WARNING, "Shader %s has a stage with no image\n", shader.name );
			pStage->active = qfalse;
			continue;
		}

		if ( pStage->rgbGen == CGEN_LIGHTING_DIFFUSE ) {
			shader.needsLighting = qtrue;
		}

		//
		// default texture coordinate generation
		//
		for ( b = 0 ; b < NUM_TEXTURE_BUNDLES ; b++ ) {
			if ( pStage->bundle[b].isLightmap ) {
				if ( pStage->bundle[b].tcGen == TCGEN_BAD ) {
					pStage->bundle[b].tcGen = TCGEN_LIGHTMAP;
				}
				hasLightmapStage = qtrue;
			} else {
				if ( pStage->bundle[b].tcGen == TCGEN_BAD ) {
					pStage->bundle[b].tcGen = TCGEN_TEXTURE;
				}
			}
		}

		//
		// determine sort order and fog color adjustment
		//
		if ( ( pStage->stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS ) ) &&
			 ( unfoggedStages[0].stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS ) ) ) {
			int blendSrcBits = pStage->stateBits & GLS_SRCBLEND_BITS;
			int blendDstBits = pStage->stateBits & GLS_DSTBLEND_BITS;

			// fog color adjustment only works for blend modes that have a contribution
			// that aproaches 0 as the modulate values aproach 0 --
			// GL_ONE, GL_ONE
			// GL_ZERO, GL_ONE_MINUS_SRC_COLOR
			// GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA

			if ( !fogOnly ) {
				// modulate, additive
				if ( ( ( blendSrcBits != GLS_SRCBLEND_ZERO ) && ( blendSrcBits != GLS_SRCBLEND_SRC_ALPHA ) && ( blendDstBits == GLS_DSTBLEND_ONE ) ) ||
					( ( blendSrcBits == GLS_SRCBLEND_ZERO ) && ( blendDstBits == GLS_DSTBLEND_ONE_MINUS_SRC_COLOR ) ) ) {
					pStage->adjustColorsForFog = ACFF_MODULATE_RGB;
				}
				// strict blend
				else if ( ( blendSrcBits == GLS_SRCBLEND_SRC_ALPHA ) && ( blendDstBits == GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA || blendDstBits == GLS_DSTBLEND_ONE ) &&
					!( ( pStage->stateBits & GLS_DEPTHMASK_TRUE ) && ( pStage->stateBits & ( GLS_ATEST_GE_80 | GLS_ATEST_REF_BITS ) ) ) )
				{
					pStage->adjustColorsForFog = ACFF_MODULATE_ALPHA;
				}
				// premultiplied alpha
				else if ( ( blendSrcBits == GLS_SRCBLEND_ONE ) && ( blendDstBits == GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA ) )
				{
					pStage->adjustColorsForFog = ACFF_MODULATE_RGBA;
				} else {
					// we can't adjust this one correctly, so it won't be exactly correct in fog
				}
			}

			// don't screw with sort order if this is a portal or environment
			if ( !shader.sort ) {
				// see through item, like a grill or grate
				if ( pStage->stateBits & GLS_DEPTHMASK_TRUE ) {
					shader.sort = SS_SEE_THROUGH;
				} else {
					shader.sort = SS_BLEND0;
				}
			}
		}
	}

	// there are times when you will need to manually apply a sort to
	// opaque alpha tested shaders that have later blend passes
	if ( !shader.sort ) {
		shader.sort = SS_OPAQUE;
	}

	//
	// if we are in r_vertexLight mode, never use a lightmap texture
	//
	if ( stage > 1 && ( r_vertexLight->integer || glConfig.hardwareType == GLHW_PERMEDIA2 ) ) {
		VertexLightingCollapse();
		stage = 1;
		hasLightmapStage = qfalse;
	}

	//
	// look for multitexture potential
	//
	if ( stage > 1 && qglActiveTextureARB ) {
		CollapseMultitexture( &stage );
	}

	if ( shader.lightmapIndex >= 0 && !hasLightmapStage ) {
		ri.Printf( PRINT_WARNING, "WARNING: shader '%s' has lightmap but no lightmap stage!\n", shader.name );
		shader.lightmapIndex = LIGHTMAP_NONE;
	}

	if ( qglTextureEnvCombineExists && unfoggedStages[0].active && !unfoggedStages[1].active &&
		unfoggedStages[0].rgbGen == CGEN_IDENTITY && unfoggedStages[0].alphaGen == AGEN_IDENTITY ) {
		int		blendBits;

		blendBits = unfoggedStages[0].stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS );
		if ( !blendBits || ( blendBits & ( GLS_SRCBLEND_ONE | GLS_DSTBLEND_ZERO ) ) == ( GLS_SRCBLEND_ONE | GLS_DSTBLEND_ZERO ) ) {
			unfoggedStages[0].rgbGen = CGEN_FOG_EXT;
			unfoggedStages[0].alphaGen = AGEN_FOG_EXT;
		}
	}

	if ( shader.lightmapIndex >= 0 && !hasLightmapStage ) {
		ri.Printf( PRINT_WARNING, "WARNING: shader '%s' has lightmap but no lightmap stage!\n", shader.name );
		shader.lightmapIndex = LIGHTMAP_NONE;
	}

	if ( !fogOnly ) {
		memcpy( foggedStages, unfoggedStages, sizeof( unfoggedStages ) );
		memcpy( alphaFoggedStages, unfoggedStages, sizeof( unfoggedStages ) );
	}

	if ( stage < MAX_SHADER_STAGES ) {
		int		depthBits;

		depthBits = 0;
		if ( stage > 0 ) {
			depthBits = unfoggedStages[stage - 1].stateBits & ( GLS_DEPTHMASK_TRUE | GLS_DEPTHTEST_DISABLE | GLS_DEPTHFUNC_EQUAL );
			if ( ( unfoggedStages[0].stateBits & GLS_DEPTHMASK_TRUE ) && ( unfoggedStages[0].stateBits & ( GLS_ATEST_GE_80 | GLS_ATEST_REF_BITS ) ) ) {
				depthBits |= GLS_DEPTHFUNC_EQUAL;
			}
		}

		if ( !foggedStages[stage].fogStageInitialized ) {
			foggedStages[stage].active = qtrue;
			foggedStages[stage].rgbGen = CGEN_FOG;
			foggedStages[stage].alphaGen = AGEN_IDENTITY;
			foggedStages[stage].stateBits = depthBits | GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA;
			foggedStages[stage].bundle[0].image[0] = tr.fogImage;
			foggedStages[stage].fogStageInitialized = qtrue;
			foggedStages[stage].bundle[0].tcGen = TCGEN_FOG;
		}

		if ( !alphaFoggedStages[stage].fogStageInitialized ) {
			alphaFoggedStages[stage].active = qtrue;
			alphaFoggedStages[stage].rgbGen = CGEN_ALPHA_FOG;
			alphaFoggedStages[stage].alphaGen = AGEN_ALPHA_FOG;
			alphaFoggedStages[stage].stateBits = depthBits | GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA;
			alphaFoggedStages[stage].fogStageInitialized = qtrue;
			alphaFoggedStages[stage].bundle[0].image[0] = tr.whiteImage;
			alphaFoggedStages[stage].bundle[0].tcGen = TCGEN_IDENTITY;
		}
	} else {
		ri.Error( ERR_DROP, "WARNING: overflowed shader stages in shader '%s'\n", shader.name );
	}

	for ( i = 0; i < MAX_SHADER_STAGES; i++ ) {
		unfoggedStages[i].adjustColorsForFog = ACFF_NONE;
		if ( unfoggedStages[i].rgbGen == CGEN_FOG_EXT ) {
			unfoggedStages[i].rgbGen = CGEN_IDENTITY;
		}
		if ( unfoggedStages[i].alphaGen == AGEN_FOG_EXT ) {
			unfoggedStages[i].alphaGen = AGEN_IDENTITY;
		}
	}

	shader.numFogPasses = 0;
	shader.numUnfoggedPasses = 0;
	shader.numNoGlFogPasses = 0;
	for ( i = 0; i < MAX_SHADER_STAGES; i++ ) {
		if ( foggedStages[i].active ) {
			shader.numFogPasses++;
		}
		if ( unfoggedStages[i].active ) {
			shader.numUnfoggedPasses++;
		}
		if ( alphaFoggedStages[i].active ) {
			shader.numNoGlFogPasses++;
		}
	}

	for ( i = 0; i < MAX_SHADER_STAGES; i++ ) {
		if ( foggedStages[i].rgbGen == CGEN_FOG_EXT ) {
			if ( foggedStages[i].multitextureEnv ) {
				foggedStages[i].stateBits |= GLS_TEXENV_COMBINE4;
			} else {
				foggedStages[i].stateBits |= GLS_TEXENV_COMBINE;
			}
		}
		if ( alphaFoggedStages[i].rgbGen == CGEN_FOG_EXT ) {
			if ( alphaFoggedStages[i].multitextureEnv ) {
				alphaFoggedStages[i].stateBits |= GLS_TEXENV_COMBINE4;
			} else {
				alphaFoggedStages[i].stateBits |= GLS_TEXENV_COMBINE;
			}
		}
	}

	if ( !fogOnly ) {
		if ( foggedStages[0].rgbGen == CGEN_FOG_EXT ) {
			shader.numFogPasses--;
		} else if ( ( foggedStages[0].stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS ) ) && ( foggedStages[0].adjustColorsForFog || shader.sort == SS_DECAL ) ) {
			shader.numFogPasses--;
		}
		if ( alphaFoggedStages[0].rgbGen == CGEN_FOG_EXT ) {
			shader.numNoGlFogPasses--;
		} else if ( ( alphaFoggedStages[0].stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS ) ) && ( alphaFoggedStages[0].adjustColorsForFog || shader.sort == SS_DECAL ) ) {
			shader.numNoGlFogPasses--;
		}
	}

	if ( !shader.isSky && qglActiveTextureARB && shader.numNoGlFogPasses > stage && stage + 1 < MAX_SHADER_STAGES ) {
		alphaFoggedStages[stage + 1].active = qtrue;
		alphaFoggedStages[stage + 1].rgbGen = CGEN_ALPHA_FOG;
		alphaFoggedStages[stage + 1].alphaGen = AGEN_IDENTITY;
		alphaFoggedStages[stage + 1].stateBits = ( alphaFoggedStages[stage].stateBits & ~( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS | GLS_DEPTHMASK_TRUE ) ) |
			( ATEST_FUNC_LESS << GLS_ATEST_FUNC_SHIFT ) | ( 128 << GLS_ATEST_REF_SHIFT );
		alphaFoggedStages[stage + 1].multitextureEnv = MTENV_MODULATE;
		alphaFoggedStages[stage + 1].bundle[0].image[0] = tr.farplaneFogImage;
		alphaFoggedStages[stage + 1].bundle[0].tcGen = TCGEN_FARPLANE_FOG;
		alphaFoggedStages[stage + 1].bundle[1].image[0] = tr.farplaneFogImage;
		alphaFoggedStages[stage + 1].bundle[1].tcGen = TCGEN_FARPLANE_FOG;
		shader.numNoGlFogPasses++;
	}

	shader.fogPassFlags = 0;
	for ( i = 0; i < MAX_SHADER_STAGES; i++ ) {
		if ( alphaFoggedStages[i].active ) {
			alphaFoggedStages[i].useAlphaFog = qtrue;
			shader.fogPassFlags |= FOGPASS_GLFOG_ALPHA;
		}
		if ( shader.numUnfoggedPasses == shader.numFogPasses && foggedStages[i].active ) {
			foggedStages[i].useAlphaFog = qtrue;
			shader.fogPassFlags |= FOGPASS_FOG_ALPHA;
		}
	}

	// determine which stage iterator function is appropriate
	ComputeStageIteratorFunc();

	shader.useGLFog = r_toggle->integer != 0;
	if ( shader.numUnfoggedPasses == 1 && unfoggedStages[0].rgbGen == CGEN_LIGHTING_DIFFUSE &&
		( unfoggedStages[0].alphaGen == AGEN_IDENTITY || unfoggedStages[0].alphaGen == AGEN_ENTITY ) ) {
		shader.useGLFog = qtrue;
	}

	return GeneratePermanentShader();
}

//========================================================================================

void R_CacheShaderStage( shaderStage_t *pStage ) {
	textureBundle_t	*bundle;
	image_t			**p;
	image_t			*image;
	int				i, j;
	int				num;

	for ( i = 0; i < NUM_TEXTURE_BUNDLES; i++ ) {
		bundle = &pStage->bundle[i];
		if ( !bundle->isLightmap && !bundle->vertexLightmap ) {
			num = bundle->numImageAnimations;
			if ( num < 1 ) {
				num = 1;
			}
			if ( num > 0 ) {
				p = bundle->image;
				j = num;
				do {
					image = *p;
					if ( image && image->r_sequence != -1 && image->imgName[0] != '*' ) {
						image->r_sequence = r_sequencenumber;
					}
					p++;
				} while ( --j );
			}
		}
	}
}

void R_CacheShader( shader_t *shader ) {
	int		i;

	for ( i = 0; i < shader->numUnfoggedPasses; i++ ) {
		if ( shader->stages[i]->active ) {
			R_CacheShaderStage( shader->stages[i] );
		}
	}

	for ( i = 0; i < shader->numFogPasses; i++ ) {
		if ( shader->fogStages[i]->active ) {
			R_CacheShaderStage( shader->fogStages[i] );
		}
	}

	for ( i = 0; i < shader->numNoGlFogPasses; i++ ) {
		if ( shader->noGlFogStages[i]->active ) {
			R_CacheShaderStage( shader->noGlFogStages[i] );
		}
	}
}

/*
===============
R_FindShader

Will always return a valid shader, but it might be the
default shader if the real one can't be found.

In the interest of not requiring an explicit shader text entry to
be defined for every single image used in the game, three default
shader behaviors can be auto-created for any image:

If lightmapIndex == LIGHTMAP_NONE, then the image will have
dynamic diffuse lighting applied to it, as apropriate for most
entity skin surfaces.

If lightmapIndex == LIGHTMAP_2D, then the image will be used
for 2D rendering unless an explicit shader is found

If lightmapIndex == LIGHTMAP_BY_VERTEX, then the image will use
the vertex rgba modulate values, as apropriate for misc_model
pre-lit surfaces.

Other lightmapIndex values will have a lightmap stage created
and src*dest blending applied with the texture, as apropriate for
most world construction surfaces.

===============
*/
shader_t *R_FindShader( const char *name, int lightmapIndex, int mipRawImage, int picmip, int wrap ) {
	char		strippedName[MAX_QPATH];
	char		fileName[MAX_QPATH];
	int			i, b, hash;
	char		*shaderText;
	image_t		*image;
	shader_t	*sh;

	if ( name[0] == 0 ) {
		return tr.defaultShader;
	}

	// use (fullbright) vertex lighting if the bsp file doesn't have
	// lightmaps
	if ( lightmapIndex >= 0 && lightmapIndex >= tr.numLightmaps ) {
		lightmapIndex = LIGHTMAP_BY_VERTEX;
	}

	COM_StripExtension( name, strippedName );

	hash = generateHashValue( strippedName );

	//
	// see if the shader is already loaded
	//
	for ( currentShader = hashTable[hash]; currentShader; currentShader = currentShader->next ) {
		if ( !Q_stricmp( currentShader->name, strippedName ) ) {
			break;
		}
	}

	if ( currentShader ) {
		for ( sh = currentShader->shader; sh; sh = sh->next ) {
			// NOTE: if there was no shader or image available with the name strippedName
			// then a default shader is created with lightmapIndex == LIGHTMAP_NONE, so we
			// have to check all default shaders otherwise for every call to R_FindShader
			// with that same strippedName a new default shader is created.
			if ( sh->lightmapIndex == lightmapIndex || sh == tr.defaultShader ) {
				// match found
				return sh;
			}
		}
	} else {
		currentShader = AddShaderTextToHash( strippedName, hash );
	}

	// make sure the render thread is stopped, because we are probably
	// going to have to upload an image
	R_SyncRenderThread();

	// clear the global shader
	memset( &shader, 0, sizeof( shader ) );
	memset( &foggedStages, 0, sizeof( foggedStages ) );
	memset( &unfoggedStages, 0, sizeof( unfoggedStages ) );
	memset( &alphaFoggedStages, 0, sizeof( alphaFoggedStages ) );
	memset( &texMods, 0, sizeof( texMods ) );
	shader.sprite.scale = 1.0f;
	shader_noPicMip = qfalse;
	shader_noMipMaps = qfalse;
	shader_force32bit = qfalse;
	fogOnly = qfalse;
	Q_strncpyz( shader.name, strippedName, sizeof( shader.name ) );
	shader.lightmapIndex = lightmapIndex;
	for ( i = 0 ; i < MAX_SHADER_STAGES ; i++ ) {
		for ( b = 0 ; b < NUM_TEXTURE_BUNDLES ; b++ ) {
			unfoggedStages[i].bundle[b].texMods = texMods[b][i];
		}
	}

	// FIXME: set these "need" values apropriately
	shader.needsNormal = qfalse;
	shader.needsST1 = qtrue;
	shader.needsST2 = qtrue;
	shader.needsColor = qtrue;

	//
	// attempt to define shader from an explicit parameter file
	//
	if ( currentShader->text ) {
		shaderText = currentShader->text;

		// enable this when building a pak file to get a global list
		// of all explicit shaders
		if ( r_printShaders->integer ) {
			ri.Printf( PRINT_ALL, "*SHADER* %s\n", name );
		}

		if ( !ParseShader( &shaderText ) ) {
			// had errors, so use default shader
			shader.defaultShader = qtrue;
		}

		if ( shader.lightmapIndex == LIGHTMAP_BY_VERTEX && !( shader.surfaceFlags & SURF_NOLIGHTMAP ) ) {
			unfoggedStages[0].rgbGen = CGEN_EXACT_VERTEX;
		}
	} else {
		//
		// if not defined in the in-memory shader descriptions,
		// look for a single TGA, BMP, or PCX
		//
		Q_strncpyz( fileName, name, sizeof( fileName ) );
		COM_DefaultExtension( fileName, sizeof( fileName ), ".tga" );
		image = R_FindImageFile( fileName, mipRawImage, picmip, shader.lightmapIndex == LIGHTMAP_2D, wrap ? GL_REPEAT : GL_CLAMP_TO_EDGE );
		if ( !image ) {
			ri.Printf( PRINT_WARNING, "Couldn't find image for shader %s\n", name );
			shader.defaultShader = qtrue;
		}

		//
		// create the default shading commands
		//
		else if ( shader.lightmapIndex == LIGHTMAP_NONE ) {
			// dynamic colors at vertexes
			unfoggedStages[0].bundle[0].image[0] = image;
			unfoggedStages[0].active = qtrue;
			unfoggedStages[0].rgbGen = CGEN_LIGHTING_DIFFUSE;
			unfoggedStages[0].stateBits = GLS_DEFAULT;
		} else if ( shader.lightmapIndex == LIGHTMAP_BY_VERTEX ) {
			// explicit colors at vertexes
			unfoggedStages[0].bundle[0].image[0] = image;
			unfoggedStages[0].active = qtrue;
			unfoggedStages[0].rgbGen = CGEN_EXACT_VERTEX;
			unfoggedStages[0].alphaGen = AGEN_SKIP;
			unfoggedStages[0].stateBits = GLS_DEFAULT;
		} else if ( shader.lightmapIndex == LIGHTMAP_2D ) {
			// GUI elements
			unfoggedStages[0].bundle[0].image[0] = image;
			unfoggedStages[0].active = qtrue;
			unfoggedStages[0].force32bit = qtrue;
			unfoggedStages[0].rgbGen = CGEN_GLOBAL_COLOR;
			unfoggedStages[0].alphaGen = AGEN_GLOBAL_ALPHA;
			unfoggedStages[0].stateBits = GLS_DEPTHTEST_DISABLE |
				  GLS_SRCBLEND_SRC_ALPHA |
				  GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA;
		} else if ( shader.lightmapIndex == LIGHTMAP_WHITEIMAGE ) {
			// fullbright level
			unfoggedStages[0].bundle[0].image[0] = tr.whiteImage;
			unfoggedStages[0].active = qtrue;
			unfoggedStages[0].rgbGen = CGEN_IDENTITY_LIGHTING;
			unfoggedStages[0].stateBits = GLS_DEFAULT;

			unfoggedStages[1].bundle[0].image[0] = image;
			unfoggedStages[1].active = qtrue;
			unfoggedStages[1].rgbGen = CGEN_IDENTITY;
			unfoggedStages[1].stateBits |= GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ZERO;
		} else {
			// two pass lightmap
			unfoggedStages[0].bundle[0].image[0] = tr.lightmaps[shader.lightmapIndex];
			unfoggedStages[0].active = qtrue;
			unfoggedStages[0].rgbGen = CGEN_IDENTITY;	// lightmaps are scaled on creation
														// for identitylight
			unfoggedStages[0].bundle[0].isLightmap = qtrue;
			unfoggedStages[0].stateBits = GLS_DEFAULT;

			unfoggedStages[1].bundle[0].image[0] = image;
			unfoggedStages[1].active = qtrue;
			unfoggedStages[1].rgbGen = CGEN_IDENTITY;
			unfoggedStages[1].stateBits |= GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ZERO;
		}
	}

	GLimp_Suspend();

	return FinishShader();
}


/*
====================
RE_RegisterShader

This is the exported shader entry point for the rest of the system
It will always return an index that will be valid.

This should really only be used for explicit shaders, because there is no
way to ask for different implicit lighting modes (vertex, lightmap, etc)
====================
*/
qhandle_t RE_RegisterShader( const char *name ) {
	shader_t	*sh;

	if ( strlen( name ) >= MAX_QPATH ) {
		Com_Printf( "Shader name exceeds MAX_QPATH\n" );
		return 0;
	}

	sh = R_FindShader( name, LIGHTMAP_2D, qtrue, qtrue, qtrue );

	// we want to return 0 if the shader failed to
	// load for some reason, but R_FindShader should
	// still keep a name allocated for it, so if
	// something calls RE_RegisterShader again with
	// the same name, we don't try looking for it again
	if ( sh->defaultShader ) {
		return 0;
	}

	return sh->index;
}


/*
====================
RE_RegisterShaderNoMip

For menu graphics that should never be picmiped
====================
*/
qhandle_t RE_RegisterShaderNoMip( const char *name ) {
	shader_t	*sh;

	if ( strlen( name ) >= MAX_QPATH ) {
		Com_Printf( "Shader name exceeds MAX_QPATH\n" );
		return 0;
	}

	sh = R_FindShader( name, LIGHTMAP_2D, qfalse, qfalse, qfalse );

	// we want to return 0 if the shader failed to
	// load for some reason, but R_FindShader should
	// still keep a name allocated for it, so if
	// something calls RE_RegisterShader again with
	// the same name, we don't try looking for it again
	if ( sh->defaultShader ) {
		return 0;
	}

	return sh->index;
}

qhandle_t RE_RefreshShaderNoMip( const char *name ) {
	char		strippedName[MAX_QPATH];
	shader_t	*sh;
	image_t		*image;

	if ( !name || !name[0] ) {
		return 0;
	}

	COM_StripExtension( name, strippedName );

	for ( currentShader = hashTable[generateHashValue( strippedName )]; currentShader; currentShader = currentShader->next ) {
		if ( !Q_stricmp( currentShader->name, strippedName ) ) {
			break;
		}
	}

	if ( currentShader ) {
		sh = currentShader->shader;
		image = sh->stages[0]->bundle[0].image[0];
		currentShader = NULL;
		if ( image ) {
			sh->stages[0]->bundle[0].image[0] = R_RefreshImageFile( image->imgName, image->mipmap, image->allowPicmip, image->force32bit, image->wrapClampMode );
		}

		return sh->index;
	}

	sh = R_FindShader( name, LIGHTMAP_2D, qfalse, qfalse, qfalse );
	if ( sh->defaultShader ) {
		return 0;
	}
	return sh->index;
}

qhandle_t RE_RefreshStaticShaderNoMip( const char *name, const char *newimage ) {
	char		strippedName[MAX_QPATH];
	char		fileName[MAX_QPATH];
	shader_t	*sh;
	image_t		*image;

	if ( !name || !name[0] ) {
		return 0;
	}

	COM_StripExtension( name, strippedName );

	for ( currentShader = hashTable[generateHashValue( strippedName )]; currentShader; currentShader = currentShader->next ) {
		if ( !Q_stricmp( currentShader->name, strippedName ) ) {
			break;
		}
	}

	if ( currentShader ) {
		sh = currentShader->shader;
		image = sh->stages[0]->bundle[0].image[0];
		currentShader = NULL;
		Q_strncpyz( fileName, newimage, sizeof( fileName ) );
		COM_DefaultExtension( fileName, sizeof( fileName ), ".tga" );
		if ( image ) {
			if ( !Q_stricmp( image->imgName, fileName ) ) {
				return sh->index;
			}
			if ( image != tr.whiteImage ) {
				image->useCount--;
				if ( !strcmp( image->imgName, "title_bg.tga" ) ) {
					image->useCount++;
				}
				if ( image->useCount <= 0 ) {
					R_FreeImage( image );
				}
			}
		}

		sh->stages[0]->bundle[0].image[0] = NULL;
		image = R_FindImageFile( fileName, qfalse, qfalse, qtrue, GL_CLAMP_TO_EDGE );
		if ( image ) {
			image->useCount++;
		}
		sh->stages[0]->bundle[0].image[0] = image;
		if ( !image ) {
			ri.Printf( PRINT_WARNING, "Couldn't find image for shader %s\n", newimage );
			sh->defaultShader = qtrue;
			return sh->index;
		}

		sh->defaultShader = qfalse;
		return sh->index;
	}

	sh = R_FindShader( name, LIGHTMAP_2D, qfalse, qfalse, qfalse );
	if ( sh->defaultShader ) {
		return 0;
	}
	return sh->index;
}

/*
====================
R_GetShaderByHandle

When a handle is passed in by another module, this range checks
it and returns a valid (possibly default) shader_t to be used internally.
====================
*/
shader_t *R_GetShaderByHandle( qhandle_t hShader ) {
	if ( hShader < 0 ) {
	  ri.Printf( PRINT_WARNING, "R_GetShaderByHandle: out of range hShader '%d'\n", hShader );
		return tr.defaultShader;
	}
	if ( hShader >= tr.numShaders ) {
		ri.Printf( PRINT_WARNING, "R_GetShaderByHandle: out of range hShader '%d'\n", hShader );
		return tr.defaultShader;
	}
	return tr.shaders[hShader];
}

/*
===============
R_ShaderList_f

Dump information on all valid shaders to the console
A second parameter will cause it to print in sorted order
===============
*/
void	R_ShaderList_f (void) {
	int			i, j;
	int			count;
	shader_t	*shader;
	qboolean	add, modulate;

	ri.Printf (PRINT_ALL, "-----------------------\n");

	count = 0;
	for ( i = 0 ; i < tr.numShaders ; i++ ) {
		add = modulate = qfalse;

		if ( ri.Cmd_Argc() > 1 ) {
			shader = tr.sortedShaders[i];
		} else {
			shader = tr.shaders[i];
		}

		ri.Printf( PRINT_ALL, "%i ", shader->numUnfoggedPasses );

		if (shader->lightmapIndex >= 0 ) {
			ri.Printf (PRINT_ALL, "L ");
		} else {
			ri.Printf (PRINT_ALL, "  ");
		}

		for ( j = 0; shader->stages[j]; j++ ) {
			if ( !shader->stages[j]->active ) {
				break;
			}
			if ( shader->stages[j]->multitextureEnv & MTENV_ADD ) {
				add = qtrue;
			}
			if ( shader->stages[j]->multitextureEnv & MTENV_MODULATE ) {
				modulate = qtrue;
			}
		}
		if ( add || modulate ) {
			ri.Printf( PRINT_ALL, "MT(%s%s) ", add ? "+" : " ", modulate ? "*" : " " );
		} else {
			ri.Printf( PRINT_ALL, "       " );
		}

		if ( shader->explicitlyDefined ) {
			ri.Printf( PRINT_ALL, "E " );
		} else {
			ri.Printf( PRINT_ALL, "  " );
		}

		if ( shader->optimalStageIteratorFunc == RB_StageIteratorGeneric ) {
			ri.Printf( PRINT_ALL, "gen " );
		} else if ( shader->optimalStageIteratorFunc == RB_StageIteratorSky ) {
			ri.Printf( PRINT_ALL, "sky " );
		} else if ( shader->optimalStageIteratorFunc == RB_StageIteratorLightmappedMultitextureUnfogged ) {
			ri.Printf( PRINT_ALL, "lmmt" );
		} else if ( shader->optimalStageIteratorFunc == RB_StageIteratorVertexLitTextureUnfogged ) {
			ri.Printf( PRINT_ALL, "vlt " );
#ifdef ALICE_VITA
		} else if ( shader->optimalStageIteratorFunc == RB_StageIteratorVitaVertex ) {
			ri.Printf( PRINT_ALL, "rgba" );
#endif
		} else {
			ri.Printf( PRINT_ALL, "    " );
		}

		if ( shader->defaultShader ) {
			ri.Printf (PRINT_ALL,  ": %s (DEFAULTED)\n", shader->name);
		} else {
			ri.Printf (PRINT_ALL,  ": %s\n", shader->name);
		}
		count++;
	}
	ri.Printf (PRINT_ALL, "%i total shaders\n", count);
	ri.Printf (PRINT_ALL, "------------------\n");
}


/*
====================
ScanAndLoadShaderFiles

Finds and loads all .shader files, combining them into
a single large text block that can be scanned for shader names
=====================
*/
#define	MAX_SHADER_FILES	1024
static void ScanAndLoadShaderFiles( void )
{
	char **shaderFiles;
	char *buffers[MAX_SHADER_FILES];
	char *p;
	int numShaders;
	int i;
	char *oldp, *token;

	long sum = 0;
	// scan for shader files
	shaderFiles = ri.FS_ListFiles( "scripts", ".shader", &numShaders );

	if ( !shaderFiles || !numShaders )
	{
		ri.Printf( PRINT_WARNING, "WARNING: no shader files found\n" );
		return;
	}

	if ( numShaders > MAX_SHADER_FILES ) {
		numShaders = MAX_SHADER_FILES;
	}

	// load and parse shader files
	for ( i = 0; i < numShaders; i++ )
	{
		char filename[MAX_QPATH];

		Com_sprintf( filename, sizeof( filename ), "scripts/%s", shaderFiles[i] );
		ri.Printf( PRINT_DEVELOPER_2, "...loading '%s'\n", filename );
		sum += ri.FS_ReadFile( filename, (void **)&buffers[i] );
		if ( !buffers[i] ) {
			ri.Error( ERR_DROP, "Couldn't load %s", filename );
		}
	}

	for ( i = 0; i < numShaders; i++ ) {
		p = buffers[i];
		while ( *p ) {
			oldp = p;
			token = COM_ParseExt( &p, qtrue );
			if ( !token[0] ) {
				break;
			}
			if ( token[0] == '}' ) {
				ri.Error( ERR_DROP, "Extra } in %s\n", shaderFiles[i] );
			} else if ( token[0] == '{' ) {
				p = oldp;
				if ( !SkipBracedSection( &p ) ) {
					ri.Error( ERR_DROP, "Missing } in %s\n", shaderFiles[i] );
				}
			}
		}
	}

	// build single large buffer
	s_shaderText = ri.Malloc( sum + numShaders*2 );
	s_shaderText[ 0 ] = '\0';

	// free in reverse order, so the temp files are all dumped
	for ( i = numShaders - 1; i >= 0 ; i-- ) {
		strcat( s_shaderText, "\n" );
		strcat( s_shaderText, buffers[i] );
		ri.FS_FreeFile( buffers[i] );
	}

	// free up memory
	ri.FS_FreeFileList( shaderFiles );
}

static void FindShadersInShaderText( void ) {
	char	*p, *oldp;
	char	*token;

	p = s_shaderText;
	if ( !p ) {
		return;
	}

	while ( 1 ) {
		oldp = p;
		token = COM_ParseExt( &p, qtrue );
		if ( !token[0] ) {
			break;
		}

		if ( token[0] == '{' ) {
			p = oldp;
			SkipBracedSection( &p );
		} else {
			currentShader = AllocShaderText( token );
			currentShader->text = p;
		}
	}
}


/*
====================
CreateInternalShaders
====================
*/
static void CreateInternalShaders( void ) {
	int		i;

	tr.numShaders = 0;

	// init the default shader
	memset( &shader, 0, sizeof( shader ) );
	memset( &foggedStages, 0, sizeof( foggedStages ) );
	memset( &unfoggedStages, 0, sizeof( unfoggedStages ) );
	fogOnly = qfalse;

	Q_strncpyz( shader.name, "<default>", sizeof( shader.name ) );

	shader.lightmapIndex = LIGHTMAP_NONE;
	unfoggedStages[0].bundle[0].image[0] = tr.defaultImage;
	unfoggedStages[0].active = qtrue;
	unfoggedStages[0].stateBits = GLS_DEFAULT;
	currentShader = FindShaderText( shader.name );
	tr.defaultShader = FinishShader();

	for ( i = 0; i < 20; i++ ) {
		sprintf( shader.name, "<static%d>", i );
		shader.lightmapIndex = LIGHTMAP_2D;
		unfoggedStages[0].bundle[0].image[0] = tr.whiteImage;
		unfoggedStages[0].active = qtrue;
		unfoggedStages[0].rgbGen = CGEN_CONSTANT;
		memset( unfoggedStages[0].constantColor, 255, sizeof( unfoggedStages[0].constantColor ) );
		unfoggedStages[0].alphaGen = AGEN_CONSTANT;
		unfoggedStages[0].staticColor[0] = 127;
		unfoggedStages[0].stateBits = GLS_DEPTHMASK_TRUE | GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA;
		currentShader = FindShaderText( shader.name );
		FinishShader();
	}

	Q_strncpyz( shader.name, "<white>", sizeof( shader.name ) );
	shader.lightmapIndex = LIGHTMAP_NONE;
	unfoggedStages[0].bundle[0].image[0] = tr.whiteImage;
	unfoggedStages[0].active = qtrue;
	unfoggedStages[0].stateBits = GLS_DEFAULT;
	currentShader = FindShaderText( shader.name );
	FinishShader();

	// shadow shader is just a marker
	Q_strncpyz( shader.name, "<stencil shadow>", sizeof( shader.name ) );
	shader.sort = SS_STENCIL_SHADOW;
	shader.lightmapIndex = LIGHTMAP_NONE;
	currentShader = FindShaderText( shader.name );
	tr.shadowShader = FinishShader();
}

static void CreateExternalShaders( void ) {
	tr.projectionShadowShader = R_FindShader( "projectionShadow", LIGHTMAP_NONE, qtrue, qtrue, qtrue );
	tr.flareShader = R_FindShader( "flare", LIGHTMAP_NONE, qtrue, qtrue, qtrue );
}

void R_StartupShaders( void ) {
	ri.Printf( PRINT_ALL, "Initializing Shaders\n" );

	currentShader = NULL;
	s_shaderText = NULL;
	memset( hashTable, 0, sizeof( hashTable ) );

	ScanAndLoadShaderFiles();

	FindShadersInShaderText();

	R_SetupShaders();
}

void R_ShutdownShaders( void ) {
	int					i;
	shadertext_t		*entry, *next;

	if ( s_shaderText ) {
		ri.Free( s_shaderText );
	}
	s_shaderText = NULL;

	for ( i = 0; i < FILE_HASH_SIZE; i++ ) {
		for ( entry = hashTable[i]; entry; entry = next ) {
			next = entry->next;
			ri.Free( entry );
		}
		hashTable[i] = NULL;
	}
}

void R_SetupShaders( void ) {
	int				i;
	shadertext_t	*st;

	ri.Printf( PRINT_ALL, "Setting up Shaders\n" );

	currentShader = NULL;
	for ( i = 0; i < FILE_HASH_SIZE; i++ ) {
		for ( st = hashTable[i]; st; st = st->next ) {
			st->shader = NULL;
		}
	}

	CreateInternalShaders();

	InitStaticShaders();

	CreateExternalShaders();
}
