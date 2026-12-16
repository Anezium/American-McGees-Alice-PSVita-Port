// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <ctype.h>
#include <string.h>

typedef enum {
	CG_PRECACHE_NONE = 0,
	CG_PRECACHE_SHADER,
	CG_PRECACHE_SPRITE,
	CG_PRECACHE_TIKI
} cgPrecacheKind_t;

typedef void ( *cgPrecacheEmitFn )( cgPrecacheKind_t kind, const char *name, void *ctx );

static inline int CG_PrecacheIcmp( const char *a, const char *b ) {
	while ( *a && *b ) {
		int ca = tolower( (unsigned char)*a++ );
		int cb = tolower( (unsigned char)*b++ );
		if ( ca != cb ) return ca - cb;
	}
	return tolower( (unsigned char)*a ) - tolower( (unsigned char)*b );
}

static inline int CG_PrecacheHasExt( const char *name, const char *ext ) {
	size_t nlen = strlen( name );
	size_t elen = strlen( ext );
	if ( nlen < elen ) return 0;
	return CG_PrecacheIcmp( name + nlen - elen, ext ) == 0;
}

// Classify a single TIKI render resource string (skipping audio files so sound
// precaching remains completely unchanged).
static inline cgPrecacheKind_t CG_ClassifyRenderResource( const char *name ) {
	if ( !name || !name[0] ) return CG_PRECACHE_NONE;
	if ( CG_PrecacheHasExt( name, ".wav" ) || CG_PrecacheHasExt( name, ".mp3" ) ) {
		return CG_PRECACHE_NONE;
	}
	if ( CG_PrecacheHasExt( name, ".tik" ) ) {
		return CG_PRECACHE_TIKI;
	}
	if ( CG_PrecacheHasExt( name, ".spr" ) ) {
		return CG_PRECACHE_SPRITE;
	}
	if ( !strchr( name, '.' ) || CG_PrecacheHasExt( name, ".tga" ) ||
	     CG_PrecacheHasExt( name, ".ftx" ) ) {
		return CG_PRECACHE_SHADER;
	}
	return CG_PRECACHE_NONE;
}

// Extract pure render-asset precache requests from a TIKI client frame command
// without executing events, allocating emitters, or touching PRNG/audio state.
static inline void CG_ExtractTikiRenderAssets( int num_args, const char *const *args,
                                               cgPrecacheEmitFn emit, void *ctx ) {
	int start = 0;

	if ( !args || num_args < 2 || !emit ) return;
	if ( args[0] && CG_PrecacheIcmp( args[0], "client" ) == 0 ) {
		start = 1;
	}
	if ( num_args - start < 2 || !args[start] ) return;

	const char *cmd = args[start];
	if ( CG_PrecacheIcmp( cmd, "model" ) == 0 ) {
		for ( int i = start + 1; i < num_args; ++i ) {
			cgPrecacheKind_t kind = CG_ClassifyRenderResource( args[i] );
			if ( kind != CG_PRECACHE_NONE ) emit( kind, args[i], ctx );
		}
	} else if ( CG_PrecacheIcmp( cmd, "swipeon" ) == 0 ||
	            CG_PrecacheIcmp( cmd, "beamshader" ) == 0 ||
	            CG_PrecacheIcmp( cmd, "decalshader" ) == 0 ) {
		const char *shader = args[start + 1];
		if ( shader && shader[0] ) emit( CG_PRECACHE_SHADER, shader, ctx );
	} else if ( CG_PrecacheIcmp( cmd, "cache" ) == 0 ) {
		cgPrecacheKind_t kind = CG_ClassifyRenderResource( args[start + 1] );
		if ( kind != CG_PRECACHE_NONE ) emit( kind, args[start + 1], ctx );
	}
}
