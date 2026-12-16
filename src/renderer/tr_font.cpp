#include "tr_local.h"
#ifdef ALICE_VITA
#include "../../vita/jp_dialog_font.h"
extern "C" {
qboolean FS_FileInLanguagePak( const char *filename );
int      Loc_GetTextEncoding( void );
}
#endif

#define MAX_LOADFONTS	255

static fontheader_t s_loadedFonts[MAX_LOADFONTS];
static int          s_numLoadedFonts;
static float        s_fontHeightScale = 1.0f;
static float        s_fontGeneralScale = 1.0f;
static float        s_fontZ;

extern "C" {

void R_SetFontHeightScale( float scale ) {
	s_fontHeightScale = scale;
}

void R_SetFontScale( float scale ) {
	s_fontGeneralScale = scale;
}

void R_SetFontZ( float zed ) {
	s_fontZ = zed;
}
}

void R_LoadFontShader( fontheader_t *font ) {
	int       i;
	int       save;
	char      filename[MAX_QPATH];
	shader_t *shader;
	int       lightmapIndex = LIGHTMAP_NONE;

	save = r_sequencenumber;
	r_sequencenumber = -1;
#ifdef ALICE_VITA
	// Support community packs (e.g. Russian Cyrillic) that place replacement font
	// textures in either PC retail gfx/fonts/<name>.tga or gfx/2d/fonts/<name>.tga.
	// Use LIGHTMAP_2D for gfx/2d/fonts/ because scripts/fonts.shader only defines
	// gfx/fonts/<name>; LIGHTMAP_NONE would create a diffuse-lit 3D shader that
	// crashes in RB_CalcDiffuseColor during 2D draws.
	if ( !FS_FileInLanguagePak( va( "gfx/fonts/%s.tga", font->name ) ) &&
	     !FS_FileInLanguagePak( va( "gfx/fonts/%s.ftx", font->name ) ) &&
	     ( FS_FileInLanguagePak( va( "gfx/2d/fonts/%s.tga", font->name ) ) ||
	       FS_FileInLanguagePak( va( "gfx/2d/fonts/%s.ftx", font->name ) ) ) ) {
		Com_sprintf( filename, sizeof( filename ), "gfx/2d/fonts/%s.tga", font->name );
		lightmapIndex = LIGHTMAP_2D;
	} else {
		Com_sprintf( filename, sizeof( filename ), "gfx/fonts/%s", font->name );
	}
#else
	Com_sprintf( filename, sizeof( filename ), "gfx/fonts/%s", font->name );
#endif
	font->shader = R_FindShader( filename, lightmapIndex, qfalse, qfalse, qfalse );
	r_sequencenumber = save;
	if ( !font->shader ) {
		ri.Error( ERR_DROP, "Could not load font shader for %s\n", filename );
	}

	shader = (shader_t *)font->shader;
	for ( i = 0; i < shader->numUnfoggedPasses; i++ ) {
		if ( shader->stages[i] && shader->stages[i]->active ) {
			shader->stages[i]->rgbGen = CGEN_GLOBAL_COLOR;
			shader->stages[i]->alphaGen = AGEN_GLOBAL_ALPHA;
		}
	}

	font->trhandle = r_sequencenumber;
}

#ifdef ALICE_VITA
static bool VitaGlyphVertices( const letterloc_t *loc, float x, float y, float width, float height,
                               float z, float angle ) {
	float x1 = x + width, y1 = y + height;
	float u = loc->pos[0], v = loc->pos[1];
	float u1 = u + loc->size[0], v1 = v + loc->size[1];
	if ( !angle && backEnd.scissor2D.active &&
	     !vita_scissor2d_clip_quad( &backEnd.scissor2D, &x, &y, &x1, &y1, &u, &v, &u1, &v1 ) )
		return false;

	RB_CheckOverflow( 4, 6 );
	for ( int j = 0; j < 4; ++j ) {
		int i = tess.numVertexes + j;
		tess.texCoords[i][0][0] = ( j & 1 ) ? u1 : u;
		tess.texCoords[i][0][1] = ( j & 2 ) ? v1 : v;
		tess.xyz[i][0] = ( j & 1 ) ? x1 : x;
		tess.xyz[i][1] = ( j & 2 ) ? y1 : y;
		tess.xyz[i][2] = z;
	}
	return true;
}

extern "C" void RB_ExecuteDrawString( const drawStringCommand_t *cmd, const char *text ) {
	fontheader_t *font = cmd->font;
	float x = cmd->x, y = cmd->y;
	float startx = x, starty = y, rotatex = x, rotatey = y;
	float charHeight = cmd->generalScale * cmd->heightScale * font->height * cmd->scaley;
	vec3_t dir = { 0, 0, -1 };
	vec3_t pt;

	RB_BeginSurface( cmd->shader, 0 );
	for ( int i = 0; i < cmd->len; i++ ) {
		unsigned char c = (unsigned char)text[i];
		switch ( c ) {
		case '\t': {
			int indirected = font->indirection[' '];
			if ( indirected != -1 ) {
				x += font->locations[indirected].size[0] * 256.0 * cmd->generalScale * 3.0;
			}
			break;
		}
		case '\n':
			starty += charHeight + cmd->vspacing;
			x = startx;
			y = starty;
			break;
		case '\r':
			x = startx;
			break;
		default: {
			int indirected = font->indirection[c];
			if ( indirected == -1 ) break;
			letterloc_t *loc = &font->locations[indirected];
			float charWidth = loc->size[0] * 256.0 * cmd->generalScale * cmd->scalex;
			bool visible = VitaGlyphVertices( loc, x, y, charWidth, charHeight, cmd->fontZ, cmd->angle );
			x += charWidth + cmd->hspacing;
			if ( !visible ) break;
			if ( cmd->angle ) {
				for ( int j = 0; j < 4; j++ ) {
					VectorCopy( tess.xyz[tess.numVertexes + j], pt );
					pt[0] -= rotatex;
					pt[1] -= rotatey;
					RotatePointAroundVector( tess.xyz[tess.numVertexes + j], dir, pt, cmd->angle );
					tess.xyz[tess.numVertexes + j][0] += rotatex;
					tess.xyz[tess.numVertexes + j][1] += rotatey;
				}
			}
			tess.indexes[tess.numIndexes] = tess.numVertexes;
			tess.indexes[tess.numIndexes + 1] = tess.numVertexes + 1;
			tess.indexes[tess.numIndexes + 2] = tess.numVertexes + 2;
			tess.indexes[tess.numIndexes + 3] = tess.numVertexes + 1;
			tess.indexes[tess.numIndexes + 4] = tess.numVertexes + 3;
			tess.indexes[tess.numIndexes + 5] = tess.numVertexes + 2;
			tess.numVertexes += 4;
			tess.numIndexes += 6;
			break;
		}
		}
	}
	RB_EndSurface();
}
#endif

void R_DrawString( fontheader_t *font, const char *text, float x, float y, float angle, float hspacing,
	float vspacing, float scalex, float scaley, int maxlen ) {
	int           i;
	int           j;
	int           indirected;
	unsigned char c;
	float         startx = x;
	float         starty = y;
	float         rotatex = x;
	float         rotatey = y;
	float         charWidth;
	float         charHeight;
	letterloc_t  *loc;
	vec3_t        dir = { 0, 0, -1 };
	vec3_t        pt;

	if ( !font ) {
		return;
	}

#ifdef ALICE_VITA
	if ( glConfig.smpActive ) {
		if ( font->trhandle != r_sequencenumber ) {
			font->shader = NULL;
		}
		if ( !font->shader ) {
			R_SyncRenderThread();
			R_LoadFontShader( font );
		}
		int len = 0;
		while ( text[len] && ( maxlen == -1 || len < maxlen ) ) {
			++len;
		}
		int total = (int)( sizeof( drawStringCommand_t ) + len + 1 );
		total = ( total + 7 ) & ~7;
		drawStringCommand_t *cmd = (drawStringCommand_t *)R_GetCommandBuffer( total );
		if ( cmd ) {
			cmd->commandId = RC_DRAW_STRING;
			cmd->font = font;
			cmd->shader = (shader_t *)font->shader;
			cmd->x = x; cmd->y = y; cmd->angle = angle;
			cmd->hspacing = hspacing; cmd->vspacing = vspacing;
			cmd->scalex = scalex; cmd->scaley = scaley;
			cmd->heightScale = s_fontHeightScale;
			cmd->generalScale = s_fontGeneralScale;
			cmd->fontZ = s_fontZ;
			cmd->maxlen = maxlen;
			cmd->len = len;
			cmd->paddedBytes = total;
			char *dst = (char *)( cmd + 1 );
			memcpy( dst, text, len );
			dst[len] = '\0';
			return;
		}
	}
#endif

	R_SyncRenderThread();

	if ( font->trhandle != r_sequencenumber ) {
		font->shader = NULL;
	}
	if ( !font->shader ) {
		R_LoadFontShader( font );
	}

	charHeight = R_GetFontHeight( font ) * scaley;

	RB_BeginSurface( (shader_t *)font->shader, 0 );

	for ( i = 0; text[i]; i++ ) {
		c = text[i];
		if ( maxlen != -1 && i >= maxlen ) {
			break;
		}

		switch ( c ) {
		case '\t':
			indirected = font->indirection[' '];
			if ( indirected != -1 ) {
				x += font->locations[indirected].size[0] * 256.0 * s_fontGeneralScale * 3.0;
			}
			break;

		case '\n':
			starty += charHeight + vspacing;
			x = startx;
			y = starty;
			break;

		case '\r':
			x = startx;
			break;

		default:
			indirected = font->indirection[c];
			if ( indirected == -1 ) {
				break;
			}

			loc = &font->locations[indirected];

			charWidth = loc->size[0] * 256.0 * s_fontGeneralScale;
			charWidth *= scalex;

#ifdef ALICE_VITA
			bool visible = VitaGlyphVertices( loc, x, y, charWidth, charHeight, s_fontZ, angle );
			x += charWidth + hspacing;
			if ( !visible ) break;
#else
			RB_CheckOverflow( 4, 6 );
			tess.texCoords[tess.numVertexes][0][0] = loc->pos[0];
			tess.texCoords[tess.numVertexes][0][1] = loc->pos[1];
			tess.texCoords[tess.numVertexes + 1][0][0] = loc->pos[0] + loc->size[0];
			tess.texCoords[tess.numVertexes + 1][0][1] = loc->pos[1];
			tess.texCoords[tess.numVertexes + 2][0][0] = loc->pos[0];
			tess.texCoords[tess.numVertexes + 2][0][1] = loc->pos[1] + loc->size[1];
			tess.texCoords[tess.numVertexes + 3][0][0] = loc->pos[0] + loc->size[0];
			tess.texCoords[tess.numVertexes + 3][0][1] = loc->pos[1] + loc->size[1];

			tess.xyz[tess.numVertexes][0] = x;
			tess.xyz[tess.numVertexes][1] = y;
			tess.xyz[tess.numVertexes][2] = s_fontZ;
			tess.xyz[tess.numVertexes + 1][0] = x + charWidth;
			tess.xyz[tess.numVertexes + 1][1] = y;
			tess.xyz[tess.numVertexes + 1][2] = s_fontZ;
			tess.xyz[tess.numVertexes + 2][0] = x;
			tess.xyz[tess.numVertexes + 2][1] = y + charHeight;
			tess.xyz[tess.numVertexes + 2][2] = s_fontZ;
			tess.xyz[tess.numVertexes + 3][0] = x + charWidth;
			tess.xyz[tess.numVertexes + 3][1] = y + charHeight;
			tess.xyz[tess.numVertexes + 3][2] = s_fontZ;
#endif

			if ( angle ) {
				for ( j = 0; j < 4; j++ ) {
					VectorCopy( tess.xyz[tess.numVertexes + j], pt );
					pt[0] -= rotatex;
					pt[1] -= rotatey;
					RotatePointAroundVector( tess.xyz[tess.numVertexes + j], dir, pt, angle );
					tess.xyz[tess.numVertexes + j][0] += rotatex;
					tess.xyz[tess.numVertexes + j][1] += rotatey;
				}
			}

			tess.indexes[tess.numIndexes] = tess.numVertexes;
			tess.indexes[tess.numIndexes + 1] = tess.numVertexes + 1;
			tess.indexes[tess.numIndexes + 2] = tess.numVertexes + 2;
			tess.indexes[tess.numIndexes + 3] = tess.numVertexes + 1;
			tess.indexes[tess.numIndexes + 4] = tess.numVertexes + 3;
			tess.indexes[tess.numIndexes + 5] = tess.numVertexes + 2;

#ifndef ALICE_VITA
			x += charWidth + hspacing;
#endif

			tess.numVertexes += 4;
			tess.numIndexes += 6;
			break;
		}
	}

	RB_EndSurface();
	GLimp_Suspend();
}

float R_GetFontHeight( fontheader_t *font ) {
	if ( !font ) {
		return 0;
	}
	return s_fontGeneralScale * s_fontHeightScale * font->height;
}

float R_GetFontStringWidth( fontheader_t *font, const char *s ) {
	float widths = 0.0f;

	if ( !font ) {
		return 0;
	}

	while ( *s ) {
		if ( *s == '\t' ) {
			if ( font->indirection[' '] != -1 ) {
				widths += font->locations[font->indirection[' ']].size[0] * 3;
			}
		} else if ( font->indirection[*(unsigned char *)s] != -1 ) {
			widths += font->locations[font->indirection[*(unsigned char *)s]].size[0];
		}
		s++;
	}

	return s_fontGeneralScale * 256.0 * widths;
}

fontheader_t *R_LoadFont( const char *name ) {
	int           i;
	char         *theFile;
	const char   *ref;
	const char   *token;
	fontheader_t *header;
	qboolean      error = qfalse;

	for ( i = 0; i < s_numLoadedFonts; i++ ) {
		if ( !Q_stricmp( name, s_loadedFonts[i].name ) ) {
			return &s_loadedFonts[i];
		}
	}

	if ( s_numLoadedFonts >= MAX_LOADFONTS ) {
		ri.Printf( PRINT_WARNING, "LoadFont: Too many fonts loaded!  Couldn't load %s\n", name );
		return NULL;
	}

	if ( ri.FS_ReadFile( va( "fonts/%s.RitualFont", name ), (void **)&theFile ) == -1 ) {
		ri.Printf( PRINT_WARNING, "LoadFont: Couldn't load font %s\n", name );
		return NULL;
	}

	header = &s_loadedFonts[s_numLoadedFonts];
	header->height = 0;
	header->aspectRatio = 0;
	strcpy( header->name, name );

	ref = theFile;
	while ( ref ) {
		token = COM_Parse( &ref );
		if ( !Q_stricmp( token, "RitFont" ) ) {
			continue;
		} else if ( !Q_stricmp( token, "indirections" ) ) {
			token = COM_Parse( &ref );
			if ( Q_stricmp( token, "{" ) ) {
				error = qtrue;
				break;
			}
			for ( i = 0; i < 256; i++ ) {
				token = COM_Parse( &ref );
				if ( !*token ) {
					error = qtrue;
					break;
				}
				header->indirection[i] = atoi( token );
				if ( header->indirection[i] < -1 || header->indirection[i] > 255 ) {
					header->indirection[i] = -1;
				}
			}
			if ( error ) {
				break;
			}
			if ( Q_stricmp( COM_Parse( &ref ), "}" ) ) {
				error = qtrue;
				break;
			}
		} else if ( !Q_stricmp( token, "locations" ) ) {
			if ( Q_stricmp( COM_Parse( &ref ), "{" ) ) {
				error = qtrue;
				break;
			}
			for ( i = 0; i < 256; i++ ) {
				if ( Q_stricmp( COM_Parse( &ref ), "{" ) ) {
					error = qtrue;
					break;
				}
				if ( !header->aspectRatio ) {
					ri.Printf( PRINT_WARNING, "WARNING: aspect decl must be before locations in font '%s'", name );
					error = qtrue;
					break;
				}
				header->locations[i].pos[0] = atof( COM_Parse( &ref ) ) / 256.0;
				header->locations[i].pos[1] = atof( COM_Parse( &ref ) ) * header->aspectRatio / 256.0;
				header->locations[i].size[0] = atof( COM_Parse( &ref ) ) / 256.0;
				header->locations[i].size[1] = atof( COM_Parse( &ref ) ) * header->aspectRatio / 256.0;
				token = COM_Parse( &ref );
				if ( Q_stricmp( token, "}" ) ) {
					error = qtrue;
					break;
				}
			}
			if ( error ) {
				break;
			}
			if ( Q_stricmp( COM_Parse( &ref ), "}" ) ) {
				error = qtrue;
				break;
			}
		} else if ( !Q_stricmp( token, "height" ) ) {
			header->height = atof( COM_Parse( &ref ) );
		} else if ( !Q_stricmp( token, "aspect" ) ) {
			header->aspectRatio = atof( COM_Parse( &ref ) );
		} else {
			if ( !*token ) {
				break;
			}
			ri.Printf( PRINT_WARNING, "WARNING: Unknown token '%s' parsing font '%s'\n", token, name );
			error = qtrue;
			break;
		}
	}

#ifdef ALICE_VITA
	R_SyncRenderThread();
#endif
	R_LoadFontShader( header );

#ifdef ALICE_VITA
	// For stock Latin-1 fonts (never overwriting a CP1251 Russian font, a Japanese
	// glyph-indexed font, or any slot that already defines a glyph), alias missing
	// high slots so NBSP (\240), uppercase Ç/Å/Æ, and smart punctuation never drop.
	{
		bool customFont = vita_jp_is_custom_font_name( name ) != 0;
		bool cp1251Font = !customFont && ( Loc_GetTextEncoding() == 2 ) &&
		                  ( FS_FileInLanguagePak( va( "fonts/%s.RitualFont", name ) ) ||
		                    FS_FileInLanguagePak( va( "gfx/fonts/%s.tga", name ) ) ||
		                    FS_FileInLanguagePak( va( "gfx/fonts/%s.ftx", name ) ) ||
		                    FS_FileInLanguagePak( va( "gfx/2d/fonts/%s.tga", name ) ) ||
		                    FS_FileInLanguagePak( va( "gfx/2d/fonts/%s.ftx", name ) ) );
		if ( !customFont && !cp1251Font ) {
			static const unsigned char aliases[][2] = {
				{ 0xA0, ' ' },
				{ 0xC5, 0xE5 },
				{ 0xC6, 0xE6 },
				{ 0xC7, 0xE7 },
				{ 0xD0, 'D' },
				{ 0xA1, '!' },
				{ 0x91, '\'' }, { 0x92, '\'' },
				{ 0x93, '"' },  { 0x94, '"' },
				{ 0x96, '-' },  { 0x97, '-' },
				{ 0xAB, '<' },  { 0xBB, '>' }
			};
			for ( size_t k = 0; k < sizeof( aliases ) / sizeof( aliases[0] ); k++ ) {
				unsigned char dst = aliases[k][0];
				unsigned char src = aliases[k][1];
				if ( header->indirection[dst] == -1 && header->indirection[src] != -1 ) {
					header->indirection[dst] = header->indirection[src];
				}
			}
		}
	}
#endif

	if ( !header->height || !header->aspectRatio ) {
		error = qtrue;
	}

	ri.FS_FreeFile( theFile );

	if ( error ) {
		ri.Printf( PRINT_WARNING, "WARNING: Error parsing font %s.\n", name );
		return NULL;
	}

	s_numLoadedFonts++;
	return header;
}
