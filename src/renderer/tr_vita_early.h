// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// A local BSP walk can overlap client entity updates. Only traverse a
// previously marked cluster. Lights, model culling, shaders, sky portals
// and submission still use the final scene on the main thread.
enum { EARLY_MARKS = 8192, EARLY_SURFACES = 131072 };
typedef struct {
	msurface_t *surface;
	mnode_t *leaf; // NULL for an already culled face
} earlyMark_t;
static struct {
	world_t *world;
	unsigned pvs;
	vitaPvsKey_t key;
	int planeCull, count, leaves, complete;
	viewParms_t camera;
	worldFrustum_t frustum;
	mnode_t *last;
	byte seen[EARLY_SURFACES / 8];
	earlyMark_t marks[EARLY_MARKS];
} early;

static int R_EarlyVisit( mnode_t *node, int bits, unsigned depth ) {
	while ( node->visframe & early.pvs ) {
		if ( bits & 15 ) {
			bits = R_VitaClipNodeFrom( &early.frustum, node->mins, node->maxs, bits );
			if ( bits < 0 ) break;
		}
		if ( early.camera.extraFrustumPlanes && (bits & 16) ) {
			int side = BoxOnPlaneSide( node->mins, node->maxs, &early.camera.frustum[4] );
			if ( side == 2 ) break;
			if ( side == 1 ) bits &= ~16;
		}
		if ( node->contents == -1 ) {
			if ( depth >= 96 || !R_EarlyVisit( node->children[0], bits, depth + 1 ) ) return 0;
			node = node->children[1];
			continue;
		}

		++early.leaves;
		for ( int i = 0; i < 3; ++i ) {
			if ( node->mins[i] < early.camera.visBounds[0][i] ) early.camera.visBounds[0][i] = node->mins[i];
			if ( node->maxs[i] > early.camera.visBounds[1][i] ) early.camera.visBounds[1][i] = node->maxs[i];
		}
		early.last = node;
		for ( int i = 0; i < node->nummarksurfaces; ++i ) {
			msurface_t *s = node->firstmarksurface[i];
			// Marks point into the world's surface lump.
			unsigned k = (unsigned)( s - early.world->surfaces );
			if ( k >= (unsigned)early.world->numsurfaces ) return 0;
			unsigned mask = 1u << (k & 7);
			if ( early.seen[k >> 3] & mask ) continue;
			early.seen[k >> 3] |= mask;
			if ( early.count == EARLY_MARKS ) return 0;
			earlyMark_t *mark = &early.marks[early.count++];
			mark->surface = s;
			mark->leaf = node;
			if ( *s->data == SF_FACE ) {
				const srfSurfaceFace_t *face = (const srfSurfaceFace_t *)s->data;
				if ( R_FaceBack( face, s->shader, early.camera.or.origin, early.planeCull ) ||
				     ( R_VitaMayClip( s->shader ) && R_VitaClipFaceFrom( &early.frustum, face->bounds ) ) ) {
					mark->leaf = NULL;
				}
			}
		}
		break;
	}
	return 1;
}

void R_VitaWalkWorld( void ) {
	early.count = early.leaves = 0;
	early.last = NULL;
	memset( early.seen, 0, (early.world->numsurfaces + 7) >> 3 );
	ClearBounds( early.camera.visBounds[0], early.camera.visBounds[1] );
	early.complete = R_EarlyVisit( early.world->nodes, 31, 0 );
}

void R_VitaBeginWorld( const refdef_t *view, const byte *areas ) {
#ifdef ALICE_VITA_VERIFY_WORLD
	// The scalar reference reads the final view from the main thread.
	return;
#endif
	if ( !tr.registered || !tr.world || tr.world->numsurfaces <= 0 ||
	     tr.world->numsurfaces > EARLY_SURFACES || r_lockpvs->integer ||
	     !r_drawworld->integer || r_nocull->integer || tr.skyRendering ||
	     (view->rdflags & RDF_NOWORLDMODEL) || r_farplane_pulse->value ) return;
	const vitaPvs_t *pvs = &tr.world->pvs;
	if ( !pvs->used ) return;
	int cluster = R_PointInLeaf( view->vieworg )->cluster;
	for ( unsigned i = 0; i < pvs->used; ++i ) {
		const vitaPvsKey_t *key = &pvs->keys[i];
		if ( key->cluster != cluster || key->noVis != !!r_novis->integer ||
		     memcmp( key->areas, areas, sizeof( key->areas ) ) ) continue;
		RB_VitaJoinFront();
		early.world = tr.world;
		early.pvs = 1u << i;
		early.key = *key;
		early.planeCull = r_facePlaneCull->integer;
		early.camera.fovX = view->fov_x;
		early.camera.fovY = view->fov_y;
		VectorCopy( view->vieworg, early.camera.or.origin );
		memcpy( early.camera.or.axis, view->viewaxis, sizeof( early.camera.or.axis ) );
		R_ViewSidePlanes( &early.camera );
		early.camera.farplane_distance = r_farplane->integer ? r_farplane->value : view->farplane_distance;
		early.camera.extraFrustumPlanes = early.camera.farplane_distance != 0 &&
			( r_farplane->integer ? !r_farplane_nocull->integer : view->farplane_cull );
		if ( early.camera.extraFrustumPlanes ) R_ViewFarPlane( &early.camera );
		R_VitaWorldFrustumTo( &early.frustum, early.camera.frustum );
		RB_VitaQueueWorld();
		return;
	}
}

// A changed view, even by one bit, reverts to the ordinary walk before
// any world state is changed. The main thread has already drained the
// worker before the PVS is updated.
static int R_VitaReplayWorld( int lights ) {
	if ( !early.complete || tr.world != early.world || tr.world->pvs.current != early.pvs ) return 0;
	// The PVS table can wrap and assign the same bit to a new key.
	const vitaPvsKey_t *live = &tr.world->pvs.keys[__builtin_ctz( early.pvs )];
	if ( live->cluster != early.key.cluster || live->noVis != early.key.noVis ||
	     memcmp( live->areas, early.key.areas, sizeof( live->areas ) ) ||
	     tr.skyRendering || tr.viewParms.isPortal || r_nocull->integer ||
	     r_facePlaneCull->integer != early.planeCull ||
	     memcmp( tr.or.viewOrigin, early.camera.or.origin, sizeof(vec3_t) ) ||
	     !!tr.viewParms.extraFrustumPlanes != !!early.camera.extraFrustumPlanes ) return 0;
	for ( int i = 0; i < (tr.viewParms.extraFrustumPlanes ? 5 : 4); ++i ) {
		cplane_t *a = &early.camera.frustum[i], *b = &tr.viewParms.frustum[i];
		if ( memcmp( a->normal, b->normal, sizeof(vec3_t) ) ||
		     memcmp( &a->dist, &b->dist, sizeof(float) ) ||
		     a->type != b->type || a->signbits != b->signbits ) return 0;
	}

	tr.pc.c_leafs += early.leaves;
	memcpy( tr.viewParms.visBounds, early.camera.visBounds, sizeof( tr.viewParms.visBounds ) );
	for ( int i = 0; i < early.count; ++i ) {
		const earlyMark_t *m = &early.marks[i];
		msurface_t *s = m->surface;
		if ( s->viewCount == tr.viewCount ) continue;
		s->viewCount = tr.viewCount;
		if ( !m->leaf ) continue;
		if ( *s->data != SF_FACE && R_CullSurface( s->data, s->shader ) ) continue;
		tr.currentLeaf = m->leaf;
		R_SubmitWorldSurface( s, lights );
	}
	if ( early.last ) tr.currentLeaf = early.last;
#ifdef ALICE_VITA_VERIFY_EARLY
	static unsigned hit;
	if ( (++hit % 120) == 1 ) ri.Printf( PRINT_ALL, "EARLY: queued=%u leaves=%d marks=%d\n", hit, early.leaves, early.count );
#endif
	return 1;
}