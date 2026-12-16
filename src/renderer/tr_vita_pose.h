// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <psp2/kernel/threadmgr.h>
#include <stdatomic.h>

// The command's skeleton palette and packed meshes are immutable until
// RB_RenderDrawSurfList returns. Work on a private destination while
// the main thread draws the world. A late or oversized request takes
// the ordinary synchronous path. Neither path waits for the other to
// produce a particular mesh, and no data crosses a view boundary.
enum { POSE_LIMIT = 8192, POSE_REQUESTS = 96, VITA_SKEL_COLLAPSE = 4800 };
typedef struct {
	const skelVertex_t *vertices;
	const skelBoneCache_t *bones;
	float scale;
	int count, base;
} vitaRequest_t;

static struct {
	SceUID worker, gate, done;
	int initialized, pending, nextPose;
	int count;
	vitaRequest_t jobs[POSE_REQUESTS];
	atomic_int available;
	atomic_int published;
	const drawSurfsCommand_t *sprites;
	atomic_int stopSprites, projected;
	vec4_t xyz[POSE_LIMIT], normals[POSE_LIMIT];
	vec2_t uv[POSE_LIMIT][2];
#ifdef ALICE_VITA_VERIFY_SKIN
	unsigned runs, total, hits, misses, recovered, covering;
#endif
} prep;

#include "tr_vita_blend.h"

static int R_VitaPrepThread( SceSize size, void *unused ) {
	(void)size; (void)unused;
	for (;;) {
		if ( sceKernelWaitSema( prep.gate, 1, NULL ) < 0 ) return -1;
		int n = atomic_exchange_explicit( &prep.published, 0, memory_order_acquire );
		if ( n == -1 ) return 0;
		if ( n == -3 ) {
			R_VitaComputeActor();
			atomic_store_explicit( &prep.available, -3, memory_order_release );
		}
		if ( n == -2 ) {
			R_VitaWalkWorld();
			atomic_store_explicit( &prep.available, -2, memory_order_release );
		}
		for ( int i = 0; i < n; ++i ) {
			const vitaRequest_t *job = &prep.jobs[i];
			if ( job->vertices ) {
				R_VitaSkinVertices( job->vertices, job->bones, job->scale, job->count,
								   prep.xyz + job->base, prep.normals + job->base, prep.uv + job->base );
			} else {
				R_VitaBlendTiki( &vitaBlends[i], job->count, prep.xyz + job->base, prep.normals + job->base );
			}
			atomic_store_explicit( &prep.available, i + 1, memory_order_release );
		}
		// Lower priority than the last mesh. Stop at a short block
		// boundary when the main thread finishes drawing the world.
		if ( n > 0 ) {
			for ( unsigned i = 0; !atomic_load_explicit( &prep.stopSprites, memory_order_acquire ); ++i )
				if ( !RB_VitaTraceLights( i ) ) break;
		}
		if ( n > 0 && prep.sprites ) {
			int count = prep.sprites->numDrawSurfs;
			if ( count > VITA_SPRITE_LIMIT ) count = VITA_SPRITE_LIMIT;
			int i = 0;
			while ( i < count && !atomic_load_explicit( &prep.stopSprites, memory_order_acquire ) ) {
				int end = i + 8 < count ? i + 8 : count;
				RB_VitaProjectSprites( prep.sprites, i, end );
				i = end;
			}
			atomic_store_explicit( &prep.projected, i, memory_order_release );
		}
		if ( sceKernelSignalSema( prep.done, 1 ) < 0 ) return -1;
	}
}

static void R_VitaStartPrep( void ) {
	if ( prep.initialized ) return;
	prep.initialized = 1;
	prep.worker = -1;
	prep.gate = sceKernelCreateSema( "AlicePoseNew", 0, 0, 1, NULL );
	prep.done = sceKernelCreateSema( "AlicePoseEnd", 0, 0, 1, NULL );
	if ( prep.gate >= 0 && prep.done >= 0 )
		prep.worker = sceKernelCreateThread( "AlicePose", R_VitaPrepThread, 0x10000104, 65536, 0,
		                                     glConfig.smpActive ? SCE_KERNEL_CPU_MASK_USER_2 : 0, NULL );
	if ( prep.worker >= 0 && sceKernelStartThread( prep.worker, 0, NULL ) >= 0 ) return;
	if ( prep.worker >= 0 ) sceKernelDeleteThread( prep.worker );
	if ( prep.gate >= 0 ) sceKernelDeleteSema( prep.gate );
	if ( prep.done >= 0 ) sceKernelDeleteSema( prep.done );
	prep.worker = -1;
}

void RB_VitaJoinSkin( void ) {
	if ( !prep.pending ) return;
	if ( prep.pending == 1 ) atomic_store_explicit( &prep.stopSprites, 1, memory_order_release );
	// A worker failure must not block a level transition indefinitely.
	unsigned timeout = 10000000;
	int wait = sceKernelWaitSema( prep.done, 1, &timeout );
	prep.pending = 0;
	if ( wait < 0 || atomic_load_explicit( &prep.available, memory_order_acquire ) != prep.count )
		ri.Error( ERR_FATAL, "Geometry worker failed to drain" );
	if ( prep.count == -3 ) R_VitaPublishActor();
#ifdef ALICE_VITA_VERIFY_SKIN
	if ( prep.count >= 0 && ++prep.runs % 180 == 1 )
		ri.Printf( PRINT_ALL, "SKIN: batches=%u total=%u hits=%u misses=%u served=%u offered=%u\n", prep.runs,
			prep.total, prep.hits, prep.misses, prep.recovered, prep.covering );
#endif
}

// Dedicated Core 0 front-end helper when SMP is active so world visibility
// and actor bone setup never share state or synchronization with Core 1's
// back-end AlicePose worker. Pinned to Core 2 at strictly lower priority
// (0x10000105) than AlicePose/AliceGxm (0x10000104) so back-end helpers are
// never preempted.
static struct {
	SceUID worker, gate, done;
	int initialized, pending, count;
	atomic_int available;
	atomic_int published;
} front;

static int R_VitaFrontThread( SceSize size, void *unused ) {
	(void)size; (void)unused;
	for (;;) {
		if ( sceKernelWaitSema( front.gate, 1, NULL ) < 0 ) return -1;
		int n = atomic_exchange_explicit( &front.published, 0, memory_order_acquire );
		if ( n == -1 ) return 0;
		if ( n == -3 ) {
			R_VitaComputeActor();
			atomic_store_explicit( &front.available, -3, memory_order_release );
		} else if ( n == -2 ) {
			R_VitaWalkWorld();
			atomic_store_explicit( &front.available, -2, memory_order_release );
		}
		if ( sceKernelSignalSema( front.done, 1 ) < 0 ) return -1;
	}
}

static void R_VitaStartFront( void ) {
	if ( front.initialized ) return;
	front.initialized = 1;
	front.worker = -1;
	front.gate = sceKernelCreateSema( "AliceFrontNew", 0, 0, 1, NULL );
	front.done = sceKernelCreateSema( "AliceFrontEnd", 0, 0, 1, NULL );
	if ( front.gate >= 0 && front.done >= 0 )
		front.worker = sceKernelCreateThread( "AliceFront", R_VitaFrontThread, 0x10000105, 65536, 0,
		                                      SCE_KERNEL_CPU_MASK_USER_2, NULL );
	if ( front.worker >= 0 && sceKernelStartThread( front.worker, 0, NULL ) >= 0 ) return;
	if ( front.worker >= 0 ) sceKernelDeleteThread( front.worker );
	if ( front.gate >= 0 ) sceKernelDeleteSema( front.gate );
	if ( front.done >= 0 ) sceKernelDeleteSema( front.done );
	front.worker = -1;
}

static void R_VitaDrainFront( void ) {
	if ( !front.pending ) return;
	unsigned timeout = 10000000;
	int wait = sceKernelWaitSema( front.done, 1, &timeout );
	front.pending = 0;
	if ( wait < 0 || atomic_load_explicit( &front.available, memory_order_acquire ) != front.count )
		ri.Error( ERR_FATAL, "Frontend worker failed to drain" );
	if ( front.count == -3 ) R_VitaPublishActor();
}

static void RB_VitaStopFront( void ) {
	if ( !front.initialized ) return;
	R_VitaDrainFront();
	if ( front.worker >= 0 ) {
		unsigned timeout = 10000000;
		atomic_store_explicit( &front.published, -1, memory_order_release );
		if ( sceKernelSignalSema( front.gate, 1 ) < 0 || sceKernelWaitThreadEnd( front.worker, NULL, &timeout ) < 0 )
			ri.Error( ERR_FATAL, "Frontend worker failed to stop" );
		sceKernelDeleteThread( front.worker );
		sceKernelDeleteSema( front.gate );
		sceKernelDeleteSema( front.done );
	}
	front.initialized = 0;
}

void RB_VitaJoinFront( void ) {
	if ( glConfig.smpActive ) {
		R_VitaDrainFront();
		return;
	}
	RB_VitaJoinSkin();
}

// Front-end pose generation uses the front-end worker (or idle AlicePose
// when non-SMP). Never wait for a visibility walk, mesh or another pose.
int RB_VitaActorIdle( void ) {
	if ( glConfig.smpActive ) {
		R_VitaStartFront();
		return front.initialized && front.worker >= 0 && !front.pending;
	}
	return prep.initialized && prep.worker >= 0 && !prep.pending;
}

int RB_VitaQueueActor( void ) {
	if ( !RB_VitaActorIdle() ) return 0;
	if ( glConfig.smpActive ) {
		front.count = -3;
		atomic_store_explicit( &front.available, 0, memory_order_relaxed );
		atomic_store_explicit( &front.published, -3, memory_order_release );
		if ( sceKernelSignalSema( front.gate, 1 ) < 0 ) {
			atomic_store_explicit( &front.published, 0, memory_order_relaxed );
			return 0;
		}
		front.pending = 3;
		return 1;
	}
	prep.count = -3;
	atomic_store_explicit( &prep.available, 0, memory_order_relaxed );
	atomic_store_explicit( &prep.published, -3, memory_order_release );
	if ( sceKernelSignalSema( prep.gate, 1 ) < 0 ) {
		atomic_store_explicit( &prep.published, 0, memory_order_relaxed );
		return 0;
	}
	prep.pending = 3;
	return 1;
}

void RB_VitaFinishActor( void ) {
	if ( glConfig.smpActive ) {
		if ( front.pending == 3 ) R_VitaDrainFront();
		return;
	}
	if ( prep.pending == 3 ) RB_VitaJoinSkin();
}

// World visibility and skeletal setup cannot overlap each other.
void RB_VitaQueueWorld( void ) {
	if ( glConfig.smpActive ) {
		R_VitaStartFront();
		if ( front.worker < 0 ) return;
		front.count = -2;
		atomic_store_explicit( &front.available, 0, memory_order_relaxed );
		atomic_store_explicit( &front.published, -2, memory_order_release );
		if ( sceKernelSignalSema( front.gate, 1 ) >= 0 ) front.pending = 2;
		return;
	}
	R_VitaStartPrep();
	if ( prep.worker < 0 ) return;
	prep.count = -2;
	atomic_store_explicit( &prep.available, 0, memory_order_relaxed );
	atomic_store_explicit( &prep.published, -2, memory_order_release );
	if ( sceKernelSignalSema( prep.gate, 1 ) >= 0 ) prep.pending = 2;
}

int RB_VitaFinishWorld( void ) {
	if ( glConfig.smpActive ) {
		if ( front.pending != 2 ) return 0;
		R_VitaDrainFront();
		return 1;
	}
	if ( prep.pending != 2 ) return 0;
	RB_VitaJoinSkin();
	return 1;
}

void RB_VitaStopSkin( void ) {
	RB_VitaStopFront();
	if ( !prep.initialized ) return;
	RB_VitaJoinSkin();
	if ( prep.worker >= 0 ) {
		unsigned timeout = 10000000;
		atomic_store_explicit( &prep.published, -1, memory_order_release );
		if ( sceKernelSignalSema( prep.gate, 1 ) < 0 || sceKernelWaitThreadEnd( prep.worker, NULL, &timeout ) < 0 )
			ri.Error( ERR_FATAL, "Bone worker failed to stop" );
		sceKernelDeleteThread( prep.worker );
		sceKernelDeleteSema( prep.gate );
		sceKernelDeleteSema( prep.done );
	}
	prep.initialized = 0;
}

int RB_VitaSpriteCount( const void *cmd ) {
	if ( cmd != prep.sprites ) return 0;
	return atomic_exchange_explicit( &prep.projected, 0, memory_order_acquire );
}

void RB_VitaQueueSkin( const drawSurf_t *surfs, int n, const drawSurfsCommand_t *sprites ) {
	RB_VitaJoinSkin();
	const int wantLights = RB_VitaBeginLightPrep();
	prep.sprites = NULL;
	atomic_store_explicit( &prep.projected, 0, memory_order_relaxed );
	if ( r_showskel->integer || backEnd.refdef.num_entities < 1 ) return;
	R_VitaStartPrep();
	if ( prep.worker < 0 ) return;
	prep.count = 0;
	int used = 0;
	for ( int i = 0; i < n && prep.count < POSE_REQUESTS; ++i ) {
		// The entity field matches R_DecomposeSort.
		int entity = (surfs[i].sort >> QSORT_ENTITYNUM_SHIFT) & 1023;
		if ( entity == ENTITYNUM_WORLD || entity >= backEnd.refdef.num_entities ) continue;
		const trRefEntity_t *ent = &backEnd.refdef.entities[entity];
		surfaceType_t type = *(const surfaceType_t *)surfs[i].surface;
		if ( wantLights && ( type == SF_TIKI_MESH || type == SF_SKEL_MESH ) &&
			 ( ent->e.renderfx & ( RF_INVISIBLE | RF_EXTRALIGHT ) ) )
			RB_VitaOfferLights( ent );
		if ( type == SF_TIKI_MESH ) {
			used += R_VitaQueueBlend( ent, surfs[i].surface, used );
			continue;
		}
		if ( type != SF_SKEL_MESH ) continue;
		const skelSurface_t *surf = surfs[i].surface;
		if ( !ent->e.tiki || ent->e.bonestart < 0 || ent->e.bonestart >= TIKI_Skel_boneindex[backEnd.smpFrame] ) continue;
		float lod = backEnd.viewParms.isPortal ? ent->portal_lodpercentage : ent->lodpercentage;
		int count = lod * surf->numVerts;
		if ( count < surf->minLod ) count = surf->minLod;
		if ( count > surf->numVerts || surf->numVerts > VITA_SKEL_COLLAPSE ) count = surf->numVerts;
		if ( count < 48 || count > POSE_LIMIT - used ) continue;
		prep.jobs[prep.count++] = (vitaRequest_t) {
			(const skelVertex_t *)((const byte *)surf + surf->ofsVerts),
			&TIKI_Skel_Bones[backEnd.smpFrame][ent->e.bonestart], ent->e.scale * ent->e.tiki->load_scale,
			count, used
		};
		used += count;
	}
	if ( used < 256 ) return;
	if ( sprites && sprites->numDrawSurfs >= 48 ) prep.sprites = sprites;
	atomic_store_explicit( &prep.stopSprites, 0, memory_order_relaxed );
	// Acquire the next immutable list in the worker. It publishes only a
	// complete prefix, so the reader never touches a partial mesh.
	atomic_store_explicit( &prep.available, 0, memory_order_relaxed );
	atomic_store_explicit( &prep.published, prep.count, memory_order_release );
	if ( sceKernelSignalSema( prep.gate, 1 ) < 0 ) return;
	prep.nextPose = 0;
	prep.pending = 1;
#ifdef ALICE_VITA_VERIFY_SKIN
	prep.covering += used;
#endif
}

static int R_VitaReadPose( const skelVertex_t *v, const skelBoneCache_t *b, float scale, int count,
							vec4_t *xyz, vec4_t *normals, vec2_t (*uv)[2] ) {
#ifdef ALICE_VITA_VERIFY_SKIN
	prep.total += count;
#endif
	if ( prep.pending != 1 || count < 48 ) return 0;
	int ready = atomic_load_explicit( &prep.available, memory_order_acquire );
	int i = prep.nextPose;
	for ( int left = ready; left > 0; --left, ++i ) {
		if ( i >= ready ) i = 0;
		const vitaRequest_t *job = &prep.jobs[i];
		if ( job->vertices != v || job->bones != b || job->count != count ||
			 memcmp(&job->scale, &scale, sizeof(scale)) ) continue;
		// Usually the next mesh is the very next pose in draw order.
		// Duplicate keys have identical immutable sources in this view.
		prep.nextPose = i + 1;
		const vec4_t *p = prep.xyz + job->base;
		const vec4_t *n = prep.normals + job->base;
		const vec2_t (*st)[2] = prep.uv + job->base;
		int k = 0;
		// Copy two complete positions and normals; only the base texture
		// coordinates belong to this mesh. Preserve the secondary UV.
		for ( ; count - k >= 2; k += 2 ) {
			float32x4_t p0 = vld1q_f32( p[k] ), p1 = vld1q_f32( p[k+1] );
			float32x4_t n0 = vld1q_f32( n[k] ), n1 = vld1q_f32( n[k+1] );
			float32x2_t t0 = vld1_f32( st[k][0] ), t1 = vld1_f32( st[k+1][0] );
			vst1q_f32( xyz[k], p0 );
			vst1q_f32( xyz[k+1], p1 );
			vst1q_f32( normals[k], n0 );
			vst1q_f32( normals[k+1], n1 );
			vst1_f32( uv[k][0], t0 );
			vst1_f32( uv[k+1][0], t1 );
		}
		if ( k < count ) {
			vst1q_f32( xyz[k], vld1q_f32(p[k]) );
			vst1q_f32( normals[k], vld1q_f32(n[k]) );
			vst1_f32( uv[k][0], vld1_f32(st[k][0]) );
		}
#ifdef ALICE_VITA_VERIFY_SKIN
		++prep.hits;
		prep.recovered += count;
#endif
		return 1;
	}
#ifdef ALICE_VITA_VERIFY_SKIN
	++prep.misses;
#endif
	return 0;
}
