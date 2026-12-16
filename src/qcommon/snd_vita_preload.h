// SPDX-License-Identifier: GPL-2.0-only
// General, priority-tiered, RAM-budgeted map asset preloader for PS Vita.
// Pure C99 logic using callback ops so host unit tests can validate script/TIKI
// scanning, macro expansion, deduplication, and strict RAM/slot budget ceilings.
#pragma once

#include <ctype.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum {
	VITA_PL_MAX_PATH    = 96,
	VITA_PL_MAX_TIER1   = 96,
	VITA_PL_MAX_TIER2   = 512,
	VITA_PL_MAX_TIER3   = 256,
	VITA_PL_MAX_TIER4A  = 192,
	VITA_PL_MAX_TIER4B  = 128,
	VITA_PL_MAX_TIER4C  = 64,
	VITA_PL_MAX_SCRIPTS = 32,
	VITA_PL_MAX_TIKIS   = 96,
	VITA_PL_MAX_SPRITES = 128,
	VITA_PL_MAX_SHADERS = 64,
	VITA_PL_MAX_ALIASES = 96,
	VITA_PL_MAX_DEFINES = 32,
	VITA_PL_SPRITE_CAP  = 96,
	VITA_PL_SHADER_CAP  = 48,
	VITA_PL_DEFAULT_BUDGET_BYTES = 40u * 1024u * 1024u
};

typedef enum {
	VITA_PL_TIER_1_CORE = 0,
	VITA_PL_TIER_2_TIKI = 1,
	VITA_PL_TIER_3_SCRIPT_SFX = 2,
	VITA_PL_TIER_4A_SCRIPT_VO = 3,
	VITA_PL_TIER_4B_TLK_VO = 4,
	VITA_PL_TIER_4C_IDLE_VO = 5
} VitaPreloadTier;

typedef struct {
	unsigned loaded_sounds;
	unsigned loaded_bytes;
	unsigned resident_sounds;
	unsigned resident_bytes;
	unsigned skipped_budget;
	unsigned skipped_missing;
	unsigned sprites_warmed;
	unsigned shaders_warmed;
	unsigned scripts_scanned;
	unsigned tikis_scanned;
} VitaPreloadStats;

typedef struct VitaPreloadState VitaPreloadState;

typedef struct {
	void *ctx;
	// Read entire file into newly allocated/temp buffer; returns length or -1.
	int      (*read_file)( void *ctx, const char *path, void **out );
	void     (*free_file)( void *ctx, void *buf );
	// Fast estimate of uncompressed WAV bytes (e.g. FS_VitaPackedFileSize); <=0 if absent.
	int      (*estimate_wav_bytes)( void *ctx, const char *path );
	// Query current resident sound memory and active slot count.
	unsigned (*resident_bytes)( void *ctx, unsigned *resident_count );
	// Returns 1 if sound is already loaded (or negatively cached) for current registration.
	int      (*is_sound_resident)( void *ctx, const char *path );
	// Register a sound; returns resident PCM bytes allocated (0 if already loaded or missing).
	unsigned (*register_sound)( void *ctx, const char *path );
	// Optional renderer warm hooks for sprites (.spr) and shaders.
	void     (*register_sprite)( void *ctx, const char *path );
	void     (*register_shader)( void *ctx, const char *path );
	// Optional alias resolver callback: should call vita_pl_add_wav() for matches.
	void     (*resolve_alias)( void *ctx, VitaPreloadState *st, const char *alias, VitaPreloadTier tier );
} VitaPreloadOps;

typedef struct {
	char     items[VITA_PL_MAX_TIER2][VITA_PL_MAX_PATH];
	unsigned count;
	unsigned cap;
} VitaPathListLarge;

typedef struct {
	char     items[VITA_PL_MAX_TIER3][VITA_PL_MAX_PATH];
	unsigned count;
	unsigned cap;
} VitaPathListMed;

typedef struct {
	char     items[VITA_PL_MAX_TIER4B][VITA_PL_MAX_PATH];
	unsigned count;
	unsigned cap;
} VitaPathListSmall;

typedef struct {
	char     items[VITA_PL_MAX_TIER1][VITA_PL_MAX_PATH];
	unsigned count;
	unsigned cap;
} VitaPathListTiny;

struct VitaPreloadState {
	VitaPathListTiny  tier1;
	VitaPathListLarge tier2;
	VitaPathListMed   tier3;
	VitaPathListMed   tier4a;
	VitaPathListSmall tier4b;
	VitaPathListTiny  tier4c;

	char     scripts[VITA_PL_MAX_SCRIPTS][VITA_PL_MAX_PATH];
	unsigned script_count;
	uint8_t  script_tier[VITA_PL_MAX_SCRIPTS];
	uint8_t  script_is_tlk[VITA_PL_MAX_SCRIPTS];

	char     tikis[VITA_PL_MAX_TIKIS][VITA_PL_MAX_PATH];
	unsigned tiki_count;
	uint8_t  tiki_depth[VITA_PL_MAX_TIKIS];

	char     sprites[VITA_PL_MAX_SPRITES][VITA_PL_MAX_PATH];
	unsigned sprite_count;

	char     shaders[VITA_PL_MAX_SHADERS][VITA_PL_MAX_PATH];
	unsigned shader_count;

	char     aliases[VITA_PL_MAX_ALIASES][VITA_PL_MAX_PATH];
	uint8_t  alias_tier[VITA_PL_MAX_ALIASES];
	unsigned alias_count;
};

static inline int vita_pl_stricmp( const char *a, const char *b ) {
	while ( *a && *b ) {
		int ca = tolower( (unsigned char)*a++ );
		int cb = tolower( (unsigned char)*b++ );
		if ( ca != cb ) return ca - cb;
	}
	return tolower( (unsigned char)*a ) - tolower( (unsigned char)*b );
}

static inline int vita_pl_strnicmp( const char *a, const char *b, size_t n ) {
	for ( size_t i = 0; i < n; ++i ) {
		int ca = tolower( (unsigned char)a[i] );
		int cb = tolower( (unsigned char)b[i] );
		if ( ca != cb || !ca ) return ca - cb;
	}
	return 0;
}

static inline int vita_pl_ends_with( const char *s, const char *ext ) {
	size_t sl = strlen( s ), el = strlen( ext );
	return sl >= el && vita_pl_stricmp( s + sl - el, ext ) == 0;
}

static inline int vita_pl_contains_ci( const char *s, const char *needle ) {
	size_t nl = strlen( needle );
	if ( !nl ) return 1;
	for ( const char *p = s; *p; ++p ) {
		if ( vita_pl_strnicmp( p, needle, nl ) == 0 ) return 1;
	}
	return 0;
}

static inline int vita_pl_norm_path( const char *in, char *out, size_t cap, int prepend_models ) {
	if ( !in || !cap ) return 0;
	while ( *in == ' ' || *in == '\t' || *in == '"' ) ++in;
	if ( *in == '/' || *in == '\\' ) ++in;
	size_t len = strlen( in );
	while ( len > 0 && ( in[len - 1] == ' ' || in[len - 1] == '\t' || in[len - 1] == '"' ||
	                     in[len - 1] == ';' || in[len - 1] == ',' || in[len - 1] == ')' ||
	                     in[len - 1] == '\r' || in[len - 1] == '\n' ) )
		--len;
	if ( !len || len >= cap ) return 0;
	int has_slash = 0;
	for ( size_t i = 0; i < len; ++i ) {
		if ( in[i] == '/' || in[i] == '\\' ) {
			has_slash = 1;
			break;
		}
	}
	size_t pos = 0;
	if ( prepend_models && !has_slash ) {
		if ( len + 7 >= cap ) return 0;
		memcpy( out, "models/", 7 );
		pos = 7;
	}
	for ( size_t i = 0; i < len; ++i ) {
		unsigned char ch = (unsigned char)in[i];
		if ( ch == '\\' ) ch = '/';
		else if ( ch >= 'A' && ch <= 'Z' ) ch = (unsigned char)( ch + ( 'a' - 'A' ) );
		if ( ch < 0x20 ) return 0;
		out[pos++] = (char)ch;
	}
	out[pos] = '\0';
	if ( strstr( out, ".." ) || strstr( out, "::" ) ) return 0;
	return 1;
}

static inline void vita_pl_init( VitaPreloadState *st ) {
	memset( st, 0, sizeof( *st ) );
	st->tier1.cap  = VITA_PL_MAX_TIER1;
	st->tier2.cap  = VITA_PL_MAX_TIER2;
	st->tier3.cap  = VITA_PL_MAX_TIER3;
	st->tier4a.cap = VITA_PL_MAX_TIER4A;
	st->tier4b.cap = VITA_PL_MAX_TIER4B;
	st->tier4c.cap = VITA_PL_MAX_TIER4C;
}

static inline int vita_pl_list_has( const char (*items)[VITA_PL_MAX_PATH], unsigned count, const char *p ) {
	for ( unsigned i = 0; i < count; ++i ) {
		if ( strcmp( items[i], p ) == 0 ) return 1;
	}
	return 0;
}

static inline int vita_pl_any_wav_has( const VitaPreloadState *st, const char *p ) {
	return vita_pl_list_has( st->tier1.items,  st->tier1.count,  p ) ||
	       vita_pl_list_has( st->tier2.items,  st->tier2.count,  p ) ||
	       vita_pl_list_has( st->tier3.items,  st->tier3.count,  p ) ||
	       vita_pl_list_has( st->tier4a.items, st->tier4a.count, p ) ||
	       vita_pl_list_has( st->tier4b.items, st->tier4b.count, p ) ||
	       vita_pl_list_has( st->tier4c.items, st->tier4c.count, p );
}

static inline void vita_pl_add_wav( VitaPreloadState *st, const char *raw, VitaPreloadTier tier ) {
	char norm[VITA_PL_MAX_PATH];
	if ( !vita_pl_norm_path( raw, norm, sizeof( norm ), 0 ) ) return;
	if ( vita_pl_any_wav_has( st, norm ) ) return;
	char (*items)[VITA_PL_MAX_PATH] = NULL;
	unsigned *count = NULL;
	unsigned cap = 0;
	switch ( tier ) {
	case VITA_PL_TIER_1_CORE:       items = st->tier1.items;  count = &st->tier1.count;  cap = st->tier1.cap;  break;
	case VITA_PL_TIER_2_TIKI:       items = st->tier2.items;  count = &st->tier2.count;  cap = st->tier2.cap;  break;
	case VITA_PL_TIER_3_SCRIPT_SFX: items = st->tier3.items;  count = &st->tier3.count;  cap = st->tier3.cap;  break;
	case VITA_PL_TIER_4A_SCRIPT_VO: items = st->tier4a.items; count = &st->tier4a.count; cap = st->tier4a.cap; break;
	case VITA_PL_TIER_4B_TLK_VO:    items = st->tier4b.items; count = &st->tier4b.count; cap = st->tier4b.cap; break;
	case VITA_PL_TIER_4C_IDLE_VO:   items = st->tier4c.items; count = &st->tier4c.count; cap = st->tier4c.cap; break;
	}
	if ( items && *count < cap ) {
		strcpy( items[( *count )++], norm );
	}
}

static inline void vita_pl_add_script( VitaPreloadState *st, const char *raw,
                                       VitaPreloadTier defaultTier, int is_tlk ) {
	char norm[VITA_PL_MAX_PATH];
	if ( !vita_pl_norm_path( raw, norm, sizeof( norm ), 0 ) ) return;
	if ( vita_pl_list_has( st->scripts, st->script_count, norm ) ) return;
	if ( st->script_count < VITA_PL_MAX_SCRIPTS ) {
		unsigned idx = st->script_count++;
		strcpy( st->scripts[idx], norm );
		st->script_tier[idx] = (uint8_t)defaultTier;
		st->script_is_tlk[idx] = (uint8_t)( is_tlk ? 1 : 0 );
	}
}

static inline void vita_pl_add_tiki( VitaPreloadState *st, const char *raw, unsigned depth ) {
	char norm[VITA_PL_MAX_PATH];
	if ( depth > 2 ) return;
	if ( !vita_pl_norm_path( raw, norm, sizeof( norm ), 1 ) ) return;
	if ( !vita_pl_ends_with( norm, ".tik" ) ) return;
	if ( vita_pl_list_has( st->tikis, st->tiki_count, norm ) ) return;
	if ( st->tiki_count < VITA_PL_MAX_TIKIS ) {
		unsigned idx = st->tiki_count++;
		strcpy( st->tikis[idx], norm );
		st->tiki_depth[idx] = (uint8_t)depth;
	}
}

static inline void vita_pl_add_sprite( VitaPreloadState *st, const char *raw ) {
	char norm[VITA_PL_MAX_PATH];
	if ( !vita_pl_norm_path( raw, norm, sizeof( norm ), 0 ) ) return;
	if ( !vita_pl_ends_with( norm, ".spr" ) ) return;
	if ( vita_pl_list_has( st->sprites, st->sprite_count, norm ) ) return;
	if ( st->sprite_count < VITA_PL_MAX_SPRITES ) {
		strcpy( st->sprites[st->sprite_count++], norm );
	}
}

static inline void vita_pl_add_shader( VitaPreloadState *st, const char *raw ) {
	char norm[VITA_PL_MAX_PATH];
	if ( !vita_pl_norm_path( raw, norm, sizeof( norm ), 0 ) ) return;
	if ( !norm[0] || norm[0] == '$' || norm[0] == '*' ) return;
	// Ignore numeric tokens accidentally following "shader"
	if ( ( norm[0] >= '0' && norm[0] <= '9' ) || norm[0] == '-' || norm[0] == '.' ) return;
	if ( vita_pl_list_has( st->shaders, st->shader_count, norm ) ) return;
	if ( st->shader_count < VITA_PL_MAX_SHADERS ) {
		strcpy( st->shaders[st->shader_count++], norm );
	}
}

static inline void vita_pl_add_alias( VitaPreloadState *st, const char *raw, VitaPreloadTier tier ) {
	char norm[VITA_PL_MAX_PATH];
	if ( !vita_pl_norm_path( raw, norm, sizeof( norm ), 0 ) ) return;
	if ( !norm[0] || strchr( norm, '.' ) || strchr( norm, '/' ) || norm[0] == '$' ) return;
	if ( ( norm[0] >= '0' && norm[0] <= '9' ) || norm[0] == '-' ) return;
	if ( vita_pl_list_has( st->aliases, st->alias_count, norm ) ) return;
	if ( st->alias_count < VITA_PL_MAX_ALIASES ) {
		unsigned idx = st->alias_count++;
		strcpy( st->aliases[idx], norm );
		st->alias_tier[idx] = (uint8_t)tier;
	}
}

static inline int vita_pl_is_sound_cmd( const char *tok ) {
	return vita_pl_stricmp( tok, "playsound" ) == 0 ||
	       vita_pl_stricmp( tok, "loopsound" ) == 0 ||
	       vita_pl_stricmp( tok, "sound" ) == 0 ||
	       vita_pl_stricmp( tok, "playdialog" ) == 0 ||
	       vita_pl_stricmp( tok, "dialog" ) == 0;
}

static inline int vita_pl_is_vo_path( const char *path ) {
	return vita_pl_contains_ci( path, "/vo/" );
}

// Scan a .scr, .snd, or .tlk text buffer, stripping // and /* */ comments,
// following #include, and harvesting .wav, .tik, .spr, and sound alias tokens.
static inline void vita_pl_scan_script_text( VitaPreloadState *st, const char *text, int len,
                                             VitaPreloadTier defaultTier, int is_tlk ) {
	int i = 0;
	int expect_include = 0;
	int expect_sound_arg = 0;
	char tok[VITA_PL_MAX_PATH];

	while ( i < len ) {
		char c = text[i];
		if ( c == '/' && i + 1 < len && text[i + 1] == '/' ) {
			i += 2;
			while ( i < len && text[i] != '\n' ) ++i;
			expect_include = 0;
			expect_sound_arg = 0;
			continue;
		}
		if ( c == '/' && i + 1 < len && text[i + 1] == '*' ) {
			i += 2;
			while ( i + 1 < len && !( text[i] == '*' && text[i + 1] == '/' ) ) ++i;
			if ( i + 1 < len ) i += 2;
			continue;
		}
		if ( c == '\n' || c == ';' ) {
			expect_include = 0;
			expect_sound_arg = 0;
			++i;
			continue;
		}
		if ( isspace( (unsigned char)c ) || c == '(' || c == ')' || c == ',' || c == '{' || c == '}' ) {
			++i;
			continue;
		}

		int quoted = 0;
		size_t tlen = 0;
		if ( c == '"' ) {
			quoted = 1;
			++i;
			while ( i < len && text[i] != '"' && text[i] != '\n' ) {
				if ( tlen + 1 < sizeof( tok ) ) tok[tlen++] = text[i];
				++i;
			}
			if ( i < len && text[i] == '"' ) ++i;
		} else {
			while ( i < len && !isspace( (unsigned char)text[i] ) &&
			        text[i] != '"' && text[i] != '(' && text[i] != ')' &&
			        text[i] != ',' && text[i] != ';' && text[i] != '{' && text[i] != '}' ) {
				if ( text[i] == '/' && i + 1 < len && ( text[i + 1] == '/' || text[i + 1] == '*' ) )
					break;
				if ( tlen + 1 < sizeof( tok ) ) tok[tlen++] = text[i];
				++i;
			}
		}
		tok[tlen] = '\0';
		if ( !tlen ) continue;

		if ( expect_include ) {
			expect_include = 0;
			if ( vita_pl_ends_with( tok, ".scr" ) ) {
				vita_pl_add_script( st, tok, defaultTier, 0 );
			}
			continue;
		}

		if ( !quoted && vita_pl_stricmp( tok, "#include" ) == 0 ) {
			expect_include = 1;
			expect_sound_arg = 0;
			continue;
		}

		// Handle "$ent.playsound" style method tokens
		const char *cmdPart = tok;
		if ( !quoted && tok[0] == '$' ) {
			const char *dot = strrchr( tok, '.' );
			if ( dot && dot[1] ) cmdPart = dot + 1;
		}

		if ( !is_tlk && !quoted && vita_pl_is_sound_cmd( cmdPart ) ) {
			expect_sound_arg = 1;
			continue;
		}

		if ( vita_pl_ends_with( tok, ".wav" ) ) {
			VitaPreloadTier tier = defaultTier;
			if ( is_tlk ) {
				tier = VITA_PL_TIER_4B_TLK_VO;
			} else if ( defaultTier >= VITA_PL_TIER_3_SCRIPT_SFX && vita_pl_is_vo_path( tok ) ) {
				tier = VITA_PL_TIER_4A_SCRIPT_VO;
			}
			vita_pl_add_wav( st, tok, tier );
			expect_sound_arg = 0;
		} else if ( !is_tlk && vita_pl_ends_with( tok, ".tik" ) ) {
			vita_pl_add_tiki( st, tok, 0 );
			expect_sound_arg = 0;
		} else if ( !is_tlk && vita_pl_ends_with( tok, ".spr" ) ) {
			vita_pl_add_sprite( st, tok );
			expect_sound_arg = 0;
		} else if ( expect_sound_arg ) {
			vita_pl_add_alias( st, tok, defaultTier );
			expect_sound_arg = 0;
		}
	}
}

typedef struct {
	char key[40];
	char val[VITA_PL_MAX_PATH];
} VitaTikiDefine;

static inline void vita_pl_expand_defines( const char *in, char *out, size_t cap,
                                           const VitaTikiDefine *defs, unsigned numDefs ) {
	size_t pos = 0;
	for ( const char *p = in; *p && pos + 1 < cap; ) {
		if ( *p == '$' ) {
			const char *end = strchr( p + 1, '$' );
			if ( end && end > p + 1 && (size_t)( end - ( p + 1 ) ) < sizeof( defs[0].key ) ) {
				size_t klen = (size_t)( end - ( p + 1 ) );
				int matched = 0;
				for ( unsigned d = 0; d < numDefs; ++d ) {
					if ( strlen( defs[d].key ) == klen &&
					     vita_pl_strnicmp( defs[d].key, p + 1, klen ) == 0 ) {
						size_t vlen = strlen( defs[d].val );
						if ( pos + vlen >= cap ) vlen = cap - 1 - pos;
						memcpy( out + pos, defs[d].val, vlen );
						pos += vlen;
						p = end + 1;
						matched = 1;
						break;
					}
				}
				if ( matched ) continue;
			}
		}
		out[pos++] = *p++;
	}
	out[pos] = '\0';
}

// Read-only .tik text scan with $define and $include expansion.
// Harvests .wav and .spr references WITHOUT registering TIKI handles early.
static inline void vita_pl_scan_tiki_text_rec( VitaPreloadState *st, const VitaPreloadOps *ops,
                                               const char *tikiPath, const char *text, int len,
                                               unsigned tikiDepth, unsigned incDepth,
                                               VitaTikiDefine *defs, unsigned *numDefs ) {
	if ( incDepth > 3 ) return;
	char curDir[VITA_PL_MAX_PATH];
	curDir[0] = '\0';
	const char *slash = strrchr( tikiPath, '/' );
	if ( slash && (size_t)( slash - tikiPath ) < sizeof( curDir ) ) {
		size_t dl = (size_t)( slash - tikiPath );
		memcpy( curDir, tikiPath, dl );
		curDir[dl] = '\0';
	}

	int i = 0;
	int lineStart = 1;
	int isSurfaceLine = 0;
	int allowCmd = 1;
	int expectDefineKey = 0, expectDefineVal = 0, expectInclude = 0;
	int expectShader = 0, expectChildTiki = 0;
	char pendingKey[40];
	pendingKey[0] = '\0';
	char rawTok[VITA_PL_MAX_PATH], expTok[VITA_PL_MAX_PATH];

	while ( i < len ) {
		char c = text[i];
		if ( c == '/' && i + 1 < len && text[i + 1] == '/' ) {
			i += 2;
			while ( i < len && text[i] != '\n' ) ++i;
			continue;
		}
		if ( c == '/' && i + 1 < len && text[i + 1] == '*' ) {
			i += 2;
			while ( i + 1 < len && !( text[i] == '*' && text[i + 1] == '/' ) ) ++i;
			if ( i + 1 < len ) i += 2;
			continue;
		}
		if ( c == '\n' ) {
			lineStart = 1;
			isSurfaceLine = 0;
			allowCmd = 1;
			expectDefineKey = expectDefineVal = expectInclude = expectShader = expectChildTiki = 0;
			++i;
			continue;
		}
		if ( isspace( (unsigned char)c ) || c == '{' || c == '}' || c == '(' || c == ')' ) {
			++i;
			continue;
		}

		size_t tlen = 0;
		if ( c == '"' ) {
			++i;
			while ( i < len && text[i] != '"' && text[i] != '\n' ) {
				if ( tlen + 1 < sizeof( rawTok ) ) rawTok[tlen++] = text[i];
				++i;
			}
			if ( i < len && text[i] == '"' ) ++i;
		} else {
			while ( i < len && !isspace( (unsigned char)text[i] ) &&
			        text[i] != '"' && text[i] != '{' && text[i] != '}' &&
			        text[i] != '(' && text[i] != ')' ) {
				if ( text[i] == '/' && i + 1 < len && ( text[i + 1] == '/' || text[i + 1] == '*' ) )
					break;
				if ( tlen + 1 < sizeof( rawTok ) ) rawTok[tlen++] = text[i];
				++i;
			}
		}
		rawTok[tlen] = '\0';
		if ( !tlen ) continue;

		if ( expectDefineKey ) {
			expectDefineKey = 0;
			size_t kl = tlen < sizeof( pendingKey ) - 1 ? tlen : sizeof( pendingKey ) - 1;
			memcpy( pendingKey, rawTok, kl );
			pendingKey[kl] = '\0';
			expectDefineVal = 1;
			continue;
		}
		if ( expectDefineVal ) {
			expectDefineVal = 0;
			vita_pl_expand_defines( rawTok, expTok, sizeof( expTok ), defs, *numDefs );
			// Update existing or add new
			unsigned slot = *numDefs;
			for ( unsigned d = 0; d < *numDefs; ++d ) {
				if ( vita_pl_stricmp( defs[d].key, pendingKey ) == 0 ) {
					slot = d;
					break;
				}
			}
			if ( slot < VITA_PL_MAX_DEFINES ) {
				strcpy( defs[slot].key, pendingKey );
				strcpy( defs[slot].val, expTok );
				if ( slot == *numDefs ) ++( *numDefs );
			}
			continue;
		}
		if ( expectInclude ) {
			expectInclude = 0;
			vita_pl_expand_defines( rawTok, expTok, sizeof( expTok ), defs, *numDefs );
			char incPath[VITA_PL_MAX_PATH];
			if ( vita_pl_norm_path( expTok, incPath, sizeof( incPath ), 0 ) ) {
				void *buf = NULL;
				int ilen = ops->read_file( ops->ctx, incPath, &buf );
				if ( ( ilen <= 0 || !buf ) && curDir[0] ) {
					char joined[VITA_PL_MAX_PATH];
					size_t dl = strlen( curDir ), il = strlen( incPath );
					if ( dl + 1 + il < sizeof( joined ) ) {
						memcpy( joined, curDir, dl );
						joined[dl] = '/';
						memcpy( joined + dl + 1, incPath, il + 1 );
						ilen = ops->read_file( ops->ctx, joined, &buf );
						if ( ilen > 0 && buf ) strcpy( incPath, joined );
					}
				}
				if ( ilen > 0 && buf ) {
					vita_pl_scan_tiki_text_rec( st, ops, incPath, (const char *)buf, ilen,
					                            tikiDepth, incDepth + 1, defs, numDefs );
					ops->free_file( ops->ctx, buf );
				}
			}
			continue;
		}

		if ( lineStart && vita_pl_stricmp( rawTok, "$define" ) == 0 ) {
			expectDefineKey = 1;
			lineStart = 0;
			allowCmd = 0;
			continue;
		}
		if ( lineStart && vita_pl_stricmp( rawTok, "$include" ) == 0 ) {
			expectInclude = 1;
			lineStart = 0;
			allowCmd = 0;
			continue;
		}
		if ( lineStart && vita_pl_stricmp( rawTok, "surface" ) == 0 ) {
			isSurfaceLine = 1;
			lineStart = 0;
			allowCmd = 0;
			continue;
		}

		// Frame prefixes ("0", "12", "entry", "exit", "first", "last", "every") keep allowCmd=1.
		int isFramePrefix = 0;
		if ( lineStart ) {
			if ( isdigit( (unsigned char)rawTok[0] ) ||
			     vita_pl_stricmp( rawTok, "entry" ) == 0 ||
			     vita_pl_stricmp( rawTok, "exit" ) == 0 ||
			     vita_pl_stricmp( rawTok, "first" ) == 0 ||
			     vita_pl_stricmp( rawTok, "last" ) == 0 ||
			     vita_pl_stricmp( rawTok, "every" ) == 0 ) {
				isFramePrefix = 1;
			}
		}
		lineStart = 0;
		if ( isFramePrefix ) {
			allowCmd = 1;
			continue;
		}

		vita_pl_expand_defines( rawTok, expTok, sizeof( expTok ), defs, *numDefs );

		if ( !isSurfaceLine &&
		     ( vita_pl_stricmp( expTok, "beamshader" ) == 0 ||
		       ( allowCmd && ( vita_pl_stricmp( expTok, "swipeon" ) == 0 ||
		                       vita_pl_stricmp( expTok, "shader" ) == 0 ) ) ) ) {
			expectShader = 1;
			allowCmd = 0;
			continue;
		}
		if ( allowCmd && ( vita_pl_stricmp( expTok, "projectile" ) == 0 ||
		                   vita_pl_stricmp( expTok, "cache" ) == 0 ) ) {
			expectChildTiki = 1;
			allowCmd = 0;
			continue;
		}
		allowCmd = 0;

		if ( vita_pl_ends_with( expTok, ".wav" ) ) {
			VitaPreloadTier tier = vita_pl_is_vo_path( expTok )
				? VITA_PL_TIER_4A_SCRIPT_VO
				: ( tikiDepth == 0 ? VITA_PL_TIER_2_TIKI : VITA_PL_TIER_3_SCRIPT_SFX );
			vita_pl_add_wav( st, expTok, tier );
			expectShader = expectChildTiki = 0;
		} else if ( vita_pl_ends_with( expTok, ".spr" ) ) {
			vita_pl_add_sprite( st, expTok );
			expectShader = expectChildTiki = 0;
		} else if ( expectChildTiki && vita_pl_ends_with( expTok, ".tik" ) ) {
			vita_pl_add_tiki( st, expTok, tikiDepth + 1 );
			expectChildTiki = 0;
		} else if ( expectShader ) {
			if ( strchr( expTok, '/' ) != NULL ||
			     ( !vita_pl_ends_with( expTok, ".tga" ) && !vita_pl_ends_with( expTok, ".ftx" ) ) ) {
				vita_pl_add_shader( st, expTok );
			}
			expectShader = 0;
		} else {
			expectChildTiki = 0;
		}
	}
}

static inline void vita_pl_process_script_queue( VitaPreloadState *st, const VitaPreloadOps *ops,
                                                 VitaPreloadStats *stats ) {
	for ( unsigned idx = 0; idx < st->script_count; ++idx ) {
		void *buf = NULL;
		int len = ops->read_file( ops->ctx, st->scripts[idx], &buf );
		if ( len > 0 && buf ) {
			++stats->scripts_scanned;
			vita_pl_scan_script_text( st, (const char *)buf, len,
			                          (VitaPreloadTier)st->script_tier[idx],
			                          st->script_is_tlk[idx] );
			ops->free_file( ops->ctx, buf );
		}
	}
}

static inline void vita_pl_process_tiki_queue( VitaPreloadState *st, const VitaPreloadOps *ops,
                                               VitaPreloadStats *stats ) {
	for ( unsigned idx = 0; idx < st->tiki_count; ++idx ) {
		void *buf = NULL;
		int len = ops->read_file( ops->ctx, st->tikis[idx], &buf );
		if ( len > 0 && buf ) {
			VitaTikiDefine defs[VITA_PL_MAX_DEFINES];
			unsigned numDefs = 0;
			++stats->tikis_scanned;
			vita_pl_scan_tiki_text_rec( st, ops, st->tikis[idx], (const char *)buf, len,
			                            st->tiki_depth[idx], 0, defs, &numDefs );
			ops->free_file( ops->ctx, buf );
		}
	}
}

static inline void vita_pl_execute_tier( const char (*items)[VITA_PL_MAX_PATH], unsigned count,
                                         const VitaPreloadOps *ops, unsigned budgetBytes,
                                         unsigned slotLimit, unsigned *usedBytes,
                                         unsigned *usedSlots, VitaPreloadStats *stats ) {
	for ( unsigned i = 0; i < count; ++i ) {
		const char *path = items[i];
		if ( !path[0] ) continue;
		if ( ops->is_sound_resident( ops->ctx, path ) ) continue;
		if ( *usedSlots >= slotLimit ) {
			++stats->skipped_budget;
			continue;
		}
		if ( vita_pl_ends_with( path, ".wav" ) ) {
			int est = ops->estimate_wav_bytes( ops->ctx, path );
			if ( est <= 0 ) {
				++stats->skipped_missing;
				continue;
			}
			if ( (uint64_t)*usedBytes + (uint64_t)est > (uint64_t)budgetBytes ) {
				++stats->skipped_budget;
				continue;
			}
		}
		unsigned added = ops->register_sound( ops->ctx, path );
		if ( added > 0 ) {
			*usedBytes += added;
			++( *usedSlots );
			++stats->loaded_sounds;
			stats->loaded_bytes += added;
		}
	}
}

static inline void vita_pl_execute( VitaPreloadState *st, const VitaPreloadOps *ops,
                                    unsigned budgetBytes, unsigned slotLimit,
                                    VitaPreloadStats *stats ) {
	// 1. Scan queued scripts (.scr, .snd, .tlk) and their #include trees.
	vita_pl_process_script_queue( st, ops, stats );

	// 2. Read-only scan queued referenced .tik files (projectiles, script-spawned tikis).
	vita_pl_process_tiki_queue( st, ops, stats );

	// 3. Resolve queued sound alias tokens.
	if ( ops->resolve_alias ) {
		for ( unsigned i = 0; i < st->alias_count; ++i ) {
			ops->resolve_alias( ops->ctx, st, st->aliases[i], (VitaPreloadTier)st->alias_tier[i] );
		}
	}

	// 4. Register sounds strictly by priority tier under RAM and SFX-slot ceilings.
	unsigned usedSlots = 0;
	unsigned usedBytes = ops->resident_bytes( ops->ctx, &usedSlots );

	vita_pl_execute_tier( st->tier1.items,  st->tier1.count,  ops, budgetBytes, slotLimit, &usedBytes, &usedSlots, stats );
	vita_pl_execute_tier( st->tier2.items,  st->tier2.count,  ops, budgetBytes, slotLimit, &usedBytes, &usedSlots, stats );
	vita_pl_execute_tier( st->tier3.items,  st->tier3.count,  ops, budgetBytes, slotLimit, &usedBytes, &usedSlots, stats );
	vita_pl_execute_tier( st->tier4a.items, st->tier4a.count, ops, budgetBytes, slotLimit, &usedBytes, &usedSlots, stats );
	vita_pl_execute_tier( st->tier4b.items, st->tier4b.count, ops, budgetBytes, slotLimit, &usedBytes, &usedSlots, stats );
	vita_pl_execute_tier( st->tier4c.items, st->tier4c.count, ops, budgetBytes, slotLimit, &usedBytes, &usedSlots, stats );

	stats->resident_bytes = ops->resident_bytes( ops->ctx, &stats->resident_sounds );

	// 5. Warm discovered sprites (.spr) and shaders with strict per-map caps.
	if ( ops->register_sprite ) {
		unsigned cap = st->sprite_count < VITA_PL_SPRITE_CAP ? st->sprite_count : VITA_PL_SPRITE_CAP;
		for ( unsigned i = 0; i < cap; ++i ) {
			ops->register_sprite( ops->ctx, st->sprites[i] );
			++stats->sprites_warmed;
		}
	}
	if ( ops->register_shader ) {
		unsigned cap = st->shader_count < VITA_PL_SHADER_CAP ? st->shader_count : VITA_PL_SHADER_CAP;
		for ( unsigned i = 0; i < cap; ++i ) {
			ops->register_shader( ops->ctx, st->shaders[i] );
			++stats->shaders_warmed;
		}
	}
}
