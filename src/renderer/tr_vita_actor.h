// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stdatomic.h>

// One wake-up per main view. Only a large V3 skeleton can start the
// worker. While it runs the front end may append a few smaller poses.
// Each slot contains exclusively owned input and output, even if several
// animations use the same frame. Nothing on the worker points into the
// entity list, renderer, hunk or live bone palette.
enum { VITA_ACTOR_SLOTS = 4, VITA_ACTOR_BONES = 256 };
typedef struct {
	int blends;
	float back, front, cross, inverse;
} vitaActorMix_t;

typedef struct {
	int start, base, count;
	vitaActorMix_t mix[2];
	bonemod_t mod[NUM_BONE_CONTROLLERS];
} vitaActorTask_t;

static struct {
	atomic_int offered; // Positive while the worker accepts another slot.
	int completed;
	vitaActorTask_t task[VITA_ACTOR_SLOTS];
	int parent[VITA_ACTOR_BONES];
	unsigned char control[VITA_ACTOR_BONES], torso[VITA_ACTOR_BONES];
	skelBone_t now[VITA_ACTOR_BONES], old[VITA_ACTOR_BONES], third[VITA_ACTOR_BONES];
	skelBoneCache_t result[VITA_ACTOR_BONES];
} actorPose;

// Same weights and frame substitution as the torso section of
// R_AddSkelSurfaces. All frame lookups have already run on the front end.
static vitaActorMix_t R_VitaTorsoMix( const trRefEntity_t *ent, const skelFrame_t *now,
                                      const skelFrame_t **old, const skelFrame_t *third ) {
	vitaActorMix_t mix;
	mix.back = !r_lerpmodels->integer || *old == now || !*old ? 0 : ent->e.torso_backlerp;
	mix.front = 1.0 - mix.back;
	mix.cross = mix.inverse = 0;
	mix.blends = mix.back != 0 ? 2 : 1;
	if ( ent->e.torso_crossblend_lerp >= 0.0f ) {
		mix.cross = ent->e.torso_crossblend_lerp;
		mix.inverse = 1.0 - mix.cross;
		if ( mix.back == 0 ) {
			mix.back = mix.inverse;
			mix.front = mix.cross;
			*old = third;
		}
		if ( third ) ++mix.blends;
	}
	return mix;
}

static int R_VitaTryActor( const trRefEntity_t *ent, const skelHeader_t *model,
		const skelBoneName_t *bp, int *modifier, int blends,
		const skelFrame_t *now, const skelFrame_t *old, const skelFrame_t *third,
		float back, float front, float cross, float inverse,
		const skelFrame_t *torsoNow, const skelFrame_t *torsoOld, const skelFrame_t *torsoThird ) {
	int n = model->numbones;
	if ( glConfig.smpActive || n < 32 || n > TIKI_SKEL_MAXBONES || model->version != 3 ||
	     TIKI_Skel_boneindex[tr.smpFrame] < 0 || TIKI_Skel_boneindex[tr.smpFrame] > TIKI_BONE_CACHE - n ||
	     tr.skyRendering || tr.viewParms.isPortal || (tr.refdef.rdflags & RDF_NOWORLDMODEL) ||
	     (!ent->e.uselegs && !ent->e.usetorso) || !now || blends < 1 || blends > 3 ||
	     (blends >= 2 && !old) || (blends == 3 && !third) )
		return 0;

	int slot = 0, base = 0;
	if ( RB_VitaActorIdle() ) {
		if ( n < 112 ) return 0;
	} else {
		slot = atomic_load_explicit( &actorPose.offered, memory_order_acquire );
		if ( slot <= 0 || slot >= VITA_ACTOR_SLOTS ) return 0;
		const vitaActorTask_t *last = &actorPose.task[slot - 1];
		base = last->base + last->count;
		if ( base > VITA_ACTOR_BONES - n || TIKI_Skel_boneindex[tr.smpFrame] < last->start + last->count )
			return 0;
	}

	vitaActorTask_t *task = &actorPose.task[slot];
	task->start = TIKI_Skel_boneindex[tr.smpFrame];
	task->count = n;
	task->base = base;
	task->mix[0] = (vitaActorMix_t){ blends, back, front, cross, inverse };
	int split = ent->e.uselegs && ent->e.usetorso;
	if ( split ) {
		if ( !torsoNow ) return 0;
		task->mix[1] = R_VitaTorsoMix( ent, torsoNow, &torsoOld, torsoThird );
	}

	for ( int i = 0; i < n; ++i ) {
		if ( bp[i].parent >= i || (unsigned)modifier[i] > NUM_BONE_CONTROLLERS ) return 0;
		actorPose.parent[base+i] = bp[i].parent;
		actorPose.control[base+i] = modifier[i];
		actorPose.torso[base+i] = split && bp[i].flags != TIKI_BONEFLAG_LEG;
	}
	memcpy( task->mod, ent->e.bonemod, sizeof( task->mod ) );
	// The common case is a single run covering the whole skeleton.
	for ( int i = 0; i < n; ) {
		int group = actorPose.torso[base+i];
		int end = n;
		if ( split ) {
			end = i + 1;
			while ( end < n && actorPose.torso[base+end] == group ) ++end;
		}
		size_t bytes = (end - i) * sizeof(skelBone_t);
		memcpy( actorPose.now + base+i, (group ? torsoNow : now)->bones + i, bytes );
		if ( task->mix[group].blends >= 2 )
			memcpy( actorPose.old + base+i, (group ? torsoOld : old)->bones + i, bytes );
		if ( task->mix[group].blends == 3 )
			memcpy( actorPose.third + base+i, (group ? torsoThird : third)->bones + i, bytes );
		i = end;
	}

	if ( !slot ) {
		atomic_store_explicit( &actorPose.offered, 1, memory_order_release );
		if ( !RB_VitaQueueActor() ) {
			atomic_store_explicit( &actorPose.offered, 0, memory_order_relaxed );
			return 0;
		}
	} else {
		// If the worker closed the list while copying, the slot was never
		// visible. Leave all controllers intact for the scalar walk.
		int next = slot + 1;
		if ( !atomic_compare_exchange_strong_explicit( &actorPose.offered, &slot, next,
		                                              memory_order_release, memory_order_relaxed ) )
			return 0;
	}
	memset( modifier, 0, n * sizeof(*modifier) );
	return 1;
}

static void R_VitaComputeTask( const vitaActorTask_t *task ) {
	float scale[TIKI_SKEL_MAXBONES];
	for ( int i = 0; i < task->count; ++i ) {
		int k = task->base + i;
		const vitaActorMix_t *mix = &task->mix[actorPose.torso[k]];
		float now[7], old[7], third[7], q[4];
		skelBoneCache_t *out = &actorPose.result[k];
		Vita_DecodeBone( &actorPose.now[k], now );
		if ( mix->blends == 1 ) {
			Vector4Copy( now, out->quat );
			VectorCopy( now + 4, out->offset );
		} else {
			Vita_DecodeBone( &actorPose.old[k], old );
			if ( mix->blends == 3 ) {
				Vita_DecodeBone( &actorPose.third[k], third );
				R_VitaActorSlerp( old, now, mix->front, q );
				R_VitaActorSlerp( third, q, mix->cross, out->quat );
				for ( int j = 0; j < 3; ++j )
					out->offset[j] = (mix->back * old[4+j] + mix->front * now[4+j]) *
					                 mix->cross + mix->inverse * third[4+j];
			} else {
				R_VitaActorSlerp( old, now, mix->front, out->quat );
				for ( int j = 0; j < 3; ++j )
					out->offset[j] = mix->back * old[4+j] + mix->front * now[4+j];
			}
		}

		int parent = actorPose.parent[k], control = actorPose.control[k];
		const bonemod_t *mod = control ? &task->mod[control - 1] : NULL;
		if ( parent >= 0 ) {
			skelBoneCache_t *p = &actorPose.result[task->base+parent];
			float moved[3];
			scale[i] = scale[parent];
			QuatMult( out->quat, p->quat, q );
			MatrixTransformVector( out->offset, p->matrix, moved );
			VectorAdd( p->offset, moved, out->offset );
			if ( mod ) {
				scale[i] *= mod->scale;
				QuatMult( q, mod->quat, out->quat );
			} else {
				Vector4Copy( q, out->quat );
			}
			ScaleQuatToMat( out->quat, out->matrix, scale[i] );
		} else {
			if ( mod ) {
				scale[i] = mod->scale;
				QuatMult( out->quat, mod->quat, q );
				Vector4Copy( q, out->quat );
			} else {
				scale[i] = 1.0f;
			}
			QuatToMat( out->quat, out->matrix );
		}
	}
}

// Consume each accepted prefix, then close only if it is still the
// complete list. A failed compare-exchange acquires another published
// task. This loop cannot spin on an idle producer or wait for work.
void R_VitaComputeActor( void ) {
	int end = 1, i = 0;
	do {
		while ( i < end ) R_VitaComputeTask( &actorPose.task[i++] );
	} while ( !atomic_compare_exchange_strong_explicit( &actorPose.offered, &end, 0,
	                                                  memory_order_acq_rel, memory_order_acquire ) );
	actorPose.completed = i;
}

// The existing actor join acquires the worker completion before nested
// views, error unwinding or any consumer of the live palette.
void R_VitaPublishActor( void ) {
	for ( int i = 0; i < actorPose.completed; ++i ) {
		const vitaActorTask_t *task = &actorPose.task[i];
		memcpy( TIKI_Skel_Bones[tr.smpFrame] + task->start, actorPose.result + task->base,
		        task->count * sizeof(skelBoneCache_t) );
	}
}
