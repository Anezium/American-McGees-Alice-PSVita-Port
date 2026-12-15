// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stdint.h>

// Static TIKI surfaces are often drawn repeatedly across entities and
// frames. The mesh lookup is only a hint. Compare both the transform and
// the complete packed frame, even when an asset address has been recycled.
// The only other input is the renderer's constant sine table.
enum { VITA_TIKI_ROWS = 4096, VITA_TIKI_SLOTS = 128 };
typedef struct {
	vec3_t scale, move, offset;
} vitaTikiTransform_t;
typedef struct {
	vitaTikiTransform_t transform;
	unsigned start, count;
} vitaTikiRange_t;
typedef struct {
	vec3_t xyz, normal;
} vitaTikiVertex_t;

static vitaTikiRange_t vitaTikiRanges[VITA_TIKI_SLOTS];
static vitaTikiVertex_t vitaTikiVertices[VITA_TIKI_ROWS];
static unsigned short vitaTikiSource[VITA_TIKI_ROWS][4];
static unsigned vitaTikiCursor;

static vitaTikiRange_t *R_VitaTikiSlot( const void *source ) {
	unsigned hash = (unsigned)( (uintptr_t)source >> 2 ) * 2654435761u;
	return &vitaTikiRanges[hash >> 25];
}

static const vitaTikiVertex_t *R_VitaTikiLookup( const unsigned short *source, int count,
                                                 const vitaTikiTransform_t *transform ) {
	const vitaTikiRange_t *r = R_VitaTikiSlot( source );
	if ( count <= 0 || (unsigned)count > r->count || vitaTikiCursor - r->start > VITA_TIKI_ROWS ||
	     memcmp( transform, &r->transform, sizeof(*transform) ) ) {
		return NULL;
	}

	unsigned start = r->start % VITA_TIKI_ROWS;
	if ( memcmp( source, vitaTikiSource[start], (unsigned)count * sizeof(vitaTikiSource[0]) ) ) {
		return NULL;
	}
	return vitaTikiVertices + start;
}

static void R_VitaTikiRemember( const unsigned short *source, int count,
                               const vitaTikiTransform_t *transform,
                               const float *xyz, const float *normal ) {
	if ( count <= 0 || count > VITA_TIKI_ROWS ) return;
	// Each stored prefix fits in one contiguous interval. Expire every
	// interval that overlaps a later write, including a partial overwrite.
	if ( vitaTikiCursor >= 0x80000000u ) {
		memset( vitaTikiRanges, 0, sizeof(vitaTikiRanges) );
		vitaTikiCursor = 0;
	}
	unsigned start = vitaTikiCursor % VITA_TIKI_ROWS;
	if ( start + count > VITA_TIKI_ROWS ) {
		vitaTikiCursor += VITA_TIKI_ROWS - start;
		start = 0;
	}
	vitaTikiRange_t *r = R_VitaTikiSlot( source );
	r->transform = *transform;
	r->start = vitaTikiCursor;
	r->count = count;
	vitaTikiCursor += count;

	memcpy( vitaTikiSource[start], source, (unsigned)count * sizeof(vitaTikiSource[0]) );
	vitaTikiVertex_t *out = vitaTikiVertices + start;
	for ( int i = 0; i < count; ++i ) {
		VectorCopy( xyz + 4*i, out[i].xyz );
		VectorCopy( normal + 4*i, out[i].normal );
	}
}

static void R_VitaTikiRestore( const vitaTikiVertex_t *v, int count, float *xyz, float *normal ) {
	// Leave the fourth lane alone, as in the original TIKI path.
	for ( int i = 0; i < count; ++i ) {
		VectorCopy( v[i].xyz, xyz + 4*i );
		VectorCopy( v[i].normal, normal + 4*i );
	}
}
