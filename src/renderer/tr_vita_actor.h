// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// One complete, independently animated V3 skeleton per main view. The
// geometry worker sees neither live entities nor the hunk, refdef or
// bone palette. All inputs are copied before publication. In particular
// the two leg animations can point to the same compressed frame.
static struct {
	int start, count, blends;
	float back, front, cross, inverse;
	int parent[TIKI_SKEL_MAXBONES], control[TIKI_SKEL_MAXBONES];
	bonemod_t mod[NUM_BONE_CONTROLLERS];
	skelBone_t now[TIKI_SKEL_MAXBONES], old[TIKI_SKEL_MAXBONES], third[TIKI_SKEL_MAXBONES];
	skelBoneCache_t result[TIKI_SKEL_MAXBONES];
} actorPose;

static int R_VitaTryActor( const trRefEntity_t *ent, const skelHeader_t *model,
		const skelBoneName_t *bp, int *modifier, int blends,
		const skelFrame_t *now, const skelFrame_t *old, const skelFrame_t *third,
		float back, float front, float cross, float inverse ) {
	int n = model->numbones;
	if ( n < 112 || n > TIKI_SKEL_MAXBONES || model->version != 3 ||
	     TIKI_Skel_boneindex < 0 || TIKI_Skel_boneindex > TIKI_BONE_CACHE - n ||
	     tr.skyRendering || tr.viewParms.isPortal || (tr.refdef.rdflags & RDF_NOWORLDMODEL) ||
	     !ent->e.uselegs || ent->e.usetorso || !now || blends < 1 || blends > 3 ||
	     (blends >= 2 && !old) || (blends == 3 && !third) || !RB_VitaActorIdle() )
		return 0;

	for ( int i = 0; i < n; ++i ) {
		if ( bp[i].parent >= i || (unsigned)modifier[i] > NUM_BONE_CONTROLLERS ) return 0;
		actorPose.parent[i] = bp[i].parent;
		actorPose.control[i] = modifier[i];
	}
	actorPose.start = TIKI_Skel_boneindex;
	actorPose.count = n;
	actorPose.blends = blends;
	actorPose.back = back;
	actorPose.front = front;
	actorPose.cross = cross;
	actorPose.inverse = inverse;
	memcpy( actorPose.mod, ent->e.bonemod, sizeof( actorPose.mod ) );
	memcpy( actorPose.now, now->bones, n * sizeof(skelBone_t) );
	if ( blends >= 2 ) memcpy( actorPose.old, old->bones, n * sizeof(skelBone_t) );
	if ( blends == 3 ) memcpy( actorPose.third, third->bones, n * sizeof(skelBone_t) );

	if ( !RB_VitaQueueActor() ) return 0;
	// Consume exactly the same controller slots as the synchronous walk.
	memset( modifier, 0, n * sizeof(*modifier) );
	return 1;
}

// Same operation order as the whole-body case in R_AddSkelSurfaces.
// Decode into disjoint arrays rather than the live palette. The worker
// has a separate cache for the double-precision slerp coefficients.
void R_VitaComputeActor( void ) {
	float scale[TIKI_SKEL_MAXBONES];
	for ( int i = 0; i < actorPose.count; ++i ) {
		float now[7], old[7], third[7], q[4];
		skelBoneCache_t *out = &actorPose.result[i];
		Vita_DecodeBone( &actorPose.now[i], now );
		if ( actorPose.blends == 1 ) {
			Vector4Copy( now, out->quat );
			VectorCopy( now + 4, out->offset );
		} else {
			Vita_DecodeBone( &actorPose.old[i], old );
			if ( actorPose.blends == 3 ) {
				Vita_DecodeBone( &actorPose.third[i], third );
				R_VitaActorSlerp( old, now, actorPose.front, q );
				R_VitaActorSlerp( third, q, actorPose.cross, out->quat );
				for ( int j = 0; j < 3; ++j )
					out->offset[j] = (actorPose.back * old[4+j] + actorPose.front * now[4+j]) *
					                 actorPose.cross + actorPose.inverse * third[4+j];
			} else {
				R_VitaActorSlerp( old, now, actorPose.front, out->quat );
				for ( int j = 0; j < 3; ++j )
					out->offset[j] = actorPose.back * old[4+j] + actorPose.front * now[4+j];
			}
		}

		int parent = actorPose.parent[i], control = actorPose.control[i];
		const bonemod_t *mod = control ? &actorPose.mod[control - 1] : NULL;
		if ( parent >= 0 ) {
			skelBoneCache_t *p = &actorPose.result[parent];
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

// Main thread only, after the worker completed, before any nested view.
void R_VitaPublishActor( void ) {
	memcpy( TIKI_Skel_Bones + actorPose.start, actorPose.result,
	        actorPose.count * sizeof(skelBoneCache_t) );
}
