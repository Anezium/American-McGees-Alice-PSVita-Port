// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// A TIKI surface interpolates between two packed frames. Snapshot all
// transform inputs on the draw thread. Only packed model data and the
// renderer's constant sine table are read from the worker.
typedef struct {
	const unsigned short *xyz, *old;
	vec3_t move, scale, oldScale;
	float front, back;
} vitaBlend_t;

static vitaBlend_t vitaBlends[POSE_REQUESTS];

static int R_VitaQueueBlend( const trRefEntity_t *ent, const tiki_tess_data_t *part, int base ) {
	const tikiSurface_t *s = part->surface, *old = part->oldSurface;
	const tikiFrame_t *f = (const tikiFrame_t *)ent->e.nf, *prev = (const tikiFrame_t *)ent->e.of;
	const dtiki_t *tiki = ent->e.tiki;
	float back = ent->e.backlerp;
	if ( !tiki || !f || !prev || !s || !old || !back || (s == old && f == prev) ||
	     !r_lerpmodels->integer || ent->e.frame < 0 || ent->e.oldframe < 0 ) return 0;

	float lod = backEnd.viewParms.isPortal ? ent->portal_lodpercentage : ent->lodpercentage;
	int count = lod * s->numVerts;
	if ( count < s->minLod ) count = s->minLod;
	if ( count > s->numVerts || s->numVerts > VITA_SKEL_COLLAPSE ) count = s->numVerts;
	if ( count < 16 || count > old->numVerts || count > POSE_LIMIT - base ) return 0;

	vitaBlend_t *b = &vitaBlends[prep.count];
	b->xyz = (const unsigned short *)((const byte *)s + s->ofsXyzNormals) + 4*ent->e.frame*s->numVerts;
	b->old = (const unsigned short *)((const byte *)old + old->ofsXyzNormals) + 4*ent->e.oldframe*old->numVerts;
	float scale = ent->e.scale * tiki->load_scale;
	b->back = back;
	b->front = 1.0 - back;
	for ( int i = 0; i < 3; ++i ) {
		b->scale[i] = f->scale[i] * b->front * scale;
		b->oldScale[i] = prev->scale[i] * back * scale;
		b->move[i] = tiki->load_origin[i] * scale;
		b->move[i] += prev->offset[i] * (back * scale) + f->offset[i] * (b->front * scale);
	}
	// A skeletal job always has a vertex pointer. NULL denotes a blend.
	prep.jobs[prep.count++] = (vitaRequest_t){ NULL, NULL, 0, count, base };
	return count;
}

static void R_VitaDecodeNormal( vec3_t n, unsigned packed ) {
	unsigned lat = (packed >> 8) * (FUNCTABLE_SIZE/256);
	unsigned lng = (packed & 255) * (FUNCTABLE_SIZE/256);
	n[0] = tr.sinTable[(lat + FUNCTABLE_SIZE/4) & FUNCTABLE_MASK] * tr.sinTable[lng];
	n[1] = tr.sinTable[lat] * tr.sinTable[lng];
	n[2] = tr.sinTable[(lng + FUNCTABLE_SIZE/4) & FUNCTABLE_MASK];
}

static void R_VitaBlendTiki( const vitaBlend_t *b, int count, vec4_t *xyz, vec4_t *normal ) {
	const unsigned short *v = b->xyz, *old = b->old;
	for ( int i = 0; i < count; ++i, v += 4, old += 4 ) {
		vec3_t a, c;
		R_VitaDecodeNormal( a, old[3] );
		R_VitaDecodeNormal( c, v[3] );
		for ( int k = 0; k < 3; ++k ) {
			xyz[i][k] = old[k]*b->oldScale[k] + b->move[k] + v[k]*b->scale[k];
			normal[i][k] = a[k]*b->back + c[k]*b->front;
		}
	}
	R_VitaNormalizeNormals( normal, count, 1 );
}

static int R_VitaReadBlend( const unsigned short *v, const unsigned short *old,
		const vec3_t scale, const vec3_t oldScale, const vec3_t move, float front, float back,
		int count, vec4_t *xyz, vec4_t *normal ) {
	if ( prep.pending != 1 || count < 16 ) return 0;
	int ready = atomic_load_explicit( &prep.available, memory_order_acquire );
	for ( int i = 0; i < ready; ++i ) {
		const vitaRequest_t *job = &prep.jobs[i];
		const vitaBlend_t *b = &vitaBlends[i];
		if ( job->vertices || job->count != count || b->xyz != v || b->old != old ||
			 memcmp( &b->back, &back, sizeof(back) ) || memcmp( &b->front, &front, sizeof(front) ) ||
			 memcmp( b->scale, scale, sizeof(vec3_t) ) || memcmp( b->oldScale, oldScale, sizeof(vec3_t) ) ||
			 memcmp( b->move, move, sizeof(vec3_t) ) ) continue;
		for ( int j = 0; j < count; ++j ) {
			// The scalar TIKI loop leaves the fourth lanes untouched.
			VectorCopy( prep.xyz[job->base+j], xyz[j] );
			VectorCopy( prep.normals[job->base+j], normal[j] );
		}
		return 1;
	}
	return 0;
}
