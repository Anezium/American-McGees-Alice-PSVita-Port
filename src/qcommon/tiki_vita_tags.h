// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// A server movement step can relink every child several times. Only
// remember the joint transform in model space. The caller still applies
// current entity axes, translation and offsets, and relinks in order.
// This is for discrete skeletal frames on the game thread only, never
// crossblends, interpolated client poses or asynchronous palette jobs.
struct vitaTagPose_t {
	unsigned epoch;
	int handle, anim, frame, joint;
	float scale;
	bool modified;
	bonemod_t controls[NUM_BONE_CONTROLLERS];
	orientation_t local;
};

static unsigned vitaTagEpoch = 1;
static vitaTagPose_t vitaTags[64];

// The same numeric handles can name different data after registration.
static void TIKI_ClearTagPoses( void ) {
	if ( ++vitaTagEpoch == 0 ) {
		memset( vitaTags, 0, sizeof( vitaTags ) );
		vitaTagEpoch = 1;
	}
}

static vitaTagPose_t *TIKI_TagSlot( int handle, int anim, int frame, int joint ) {
	unsigned key = ((unsigned)handle * 31 + (unsigned)joint) * 67;
	key += (unsigned)anim * 13 + (unsigned)frame;
	return &vitaTags[(key * 2654435761u) >> 26];
}

static bool TIKI_TagHit( const vitaTagPose_t *slot, int handle, int anim, int frame,
                         int joint, float scale, const bonemod_t *controls ) {
	return slot->epoch == vitaTagEpoch && slot->handle == handle &&
	       slot->anim == anim && slot->frame == frame && slot->joint == joint &&
	       !memcmp( &slot->scale, &scale, sizeof(scale) ) &&
	       slot->modified == (controls != NULL) &&
	       (!controls || !memcmp( slot->controls, controls, sizeof(slot->controls) ));
}

static void TIKI_StoreTag( vitaTagPose_t *slot, int handle, int anim, int frame, int joint,
                           float scale, const bonemod_t *controls, const orientation_t &local ) {
	slot->epoch = vitaTagEpoch;
	slot->handle = handle;
	slot->anim = anim;
	slot->frame = frame;
	slot->joint = joint;
	slot->scale = scale;
	slot->modified = controls != NULL;
	if ( controls ) memcpy( slot->controls, controls, sizeof(slot->controls) );
	slot->local = local;
}
