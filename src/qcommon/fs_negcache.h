// SPDX-License-Identifier: GPL-2.0-only
// Generalized 4-way set-associative negative lookup cache for missing VFS paths.
// Prevents repeated flash/SD fopen() syscalls on absent sidecars (.lip, .cik,
// extension probes, missing aliases) while bypassing writable/save paths and
// invalidating in O(1) on any filesystem write, copy, or restart.
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum {
	FS_NEG_SETS = 1024,
	FS_NEG_WAYS = 4,
	FS_NEG_MAX_PATH = 96
};

typedef struct {
	uint32_t hash;
	uint32_t gen;
	char     path[FS_NEG_MAX_PATH];
} FsNegEntry;

typedef struct {
	FsNegEntry ways[FS_NEG_WAYS];
	uint8_t    nextWay;
} FsNegSet;

typedef struct {
	uint32_t gen;
	uint32_t hits;
	uint32_t inserts;
	uint32_t invalidations;
	FsNegSet sets[FS_NEG_SETS];
} FsNegCache;

static inline int fs_neg_ends_with( const char *s, size_t len, const char *suffix ) {
	size_t slen = strlen( suffix );
	return len >= slen && memcmp( s + len - slen, suffix, slen ) == 0;
}

static inline int fs_neg_normalize( const char *in, char *out, size_t cap ) {
	if ( !in || !in[0] || cap < 2 ) return 0;
	if ( in[0] == '/' || in[0] == '\\' ) ++in;
	if ( !in[0] ) return 0;
	if ( in[1] == ':' ) return 0; // absolute OS path

	size_t n = 0;
	for ( const char *p = in; *p; ++p ) {
		if ( n + 1 >= cap ) return 0;
		unsigned char ch = (unsigned char)*p;
		if ( ch >= 'A' && ch <= 'Z' ) ch = (unsigned char)( ch + ( 'a' - 'A' ) );
		else if ( ch == '\\' || ch == ':' ) ch = '/';
		if ( ch == '.' && p[1] == '.' ) return 0;
		if ( *p == ':' && p[1] == ':' ) return 0;
		out[n++] = (char)ch;
	}
	out[n] = '\0';
	return (int)n;
}

static inline int fs_neg_cacheable( const char *norm, size_t len ) {
	if ( !norm || !len ) return 0;
	// Never cache misses in save/ or for writable/runtime-generated files.
	if ( len >= 5 && memcmp( norm, "save/", 5 ) == 0 ) return 0;
	if ( strstr( norm, "/save/" ) != NULL ) return 0;
	if ( fs_neg_ends_with( norm, len, ".sav" ) ||
	     fs_neg_ends_with( norm, len, ".ssv" ) ||
	     fs_neg_ends_with( norm, len, ".tsav" ) ||
	     fs_neg_ends_with( norm, len, ".cfg" ) ||
	     fs_neg_ends_with( norm, len, ".log" ) ||
	     fs_neg_ends_with( norm, len, ".dat" ) ||
	     fs_neg_ends_with( norm, len, ".pth" ) ||
	     fs_neg_ends_with( norm, len, ".nav" ) ||
	     fs_neg_ends_with( norm, len, ".dm3" ) ||
	     fs_neg_ends_with( norm, len, ".tmp" ) )
		return 0;
	return 1;
}

static inline uint32_t fs_neg_hash( const char *norm ) {
	uint32_t h = 2166136261u;
	for ( const unsigned char *p = (const unsigned char *)norm; *p; ++p ) {
		h ^= *p;
		h *= 16777619u;
	}
	h ^= h >> 16;
	h *= 0x85ebca6bu;
	h ^= h >> 13;
	return h ? h : 1u;
}

static inline void fs_neg_invalidate( FsNegCache *c ) {
	if ( !c ) return;
	++c->invalidations;
	if ( ++c->gen == 0 ) {
		memset( c->sets, 0, sizeof( c->sets ) );
		c->gen = 1;
	}
}

static inline void fs_neg_invalidate_for_write( FsNegCache *c, const char *rawPath ) {
	char norm[FS_NEG_MAX_PATH];
	if ( !c || !rawPath ) return;
	// Writes to non-cacheable targets (save/, .cfg, .log, etc.) cannot affect
	// cached negative entries; keep the cache warm across autosaves.
	int len = fs_neg_normalize( rawPath, norm, sizeof( norm ) );
	if ( len > 0 && !fs_neg_cacheable( norm, (size_t)len ) ) return;
	fs_neg_invalidate( c );
}

static inline int fs_neg_lookup( FsNegCache *c, const char *rawPath ) {
	char norm[FS_NEG_MAX_PATH];
	if ( !c || !c->gen ) return 0;
	int len = fs_neg_normalize( rawPath, norm, sizeof( norm ) );
	if ( len <= 0 || !fs_neg_cacheable( norm, (size_t)len ) ) return 0;

	uint32_t h = fs_neg_hash( norm );
	const FsNegSet *set = &c->sets[h & ( FS_NEG_SETS - 1 )];
	for ( int w = 0; w < FS_NEG_WAYS; ++w ) {
		const FsNegEntry *e = &set->ways[w];
		if ( e->gen == c->gen && e->hash == h && strcmp( e->path, norm ) == 0 ) {
			++c->hits;
			return 1;
		}
	}
	return 0;
}

static inline void fs_neg_insert( FsNegCache *c, const char *rawPath ) {
	char norm[FS_NEG_MAX_PATH];
	if ( !c ) return;
	if ( !c->gen ) c->gen = 1;
	int len = fs_neg_normalize( rawPath, norm, sizeof( norm ) );
	if ( len <= 0 || !fs_neg_cacheable( norm, (size_t)len ) ) return;

	uint32_t h = fs_neg_hash( norm );
	FsNegSet *set = &c->sets[h & ( FS_NEG_SETS - 1 )];
	int freeWay = -1;
	for ( int w = 0; w < FS_NEG_WAYS; ++w ) {
		FsNegEntry *e = &set->ways[w];
		if ( e->gen == c->gen && e->hash == h && strcmp( e->path, norm ) == 0 )
			return;
		if ( freeWay < 0 && e->gen != c->gen )
			freeWay = w;
	}
	int slot = freeWay >= 0 ? freeWay : (int)set->nextWay;
	set->nextWay = (uint8_t)( ( slot + 1 ) & ( FS_NEG_WAYS - 1 ) );
	FsNegEntry *dst = &set->ways[slot];
	dst->hash = h;
	dst->gen = c->gen;
	memcpy( dst->path, norm, (size_t)len + 1 );
	++c->inserts;
}
