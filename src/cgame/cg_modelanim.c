//-----------------------------------------------------------------------------
//
// Copyright (C) 1998 by Ritual Entertainment, Inc.
// All rights reserved.
//
// DESCRIPTION:
// Functions for doing model animation and attachments

#include "cg_local.h"

/*
===============
CG_EntityTargeted
===============
*/
#define  TARGET_GROUND_DISTANCE 32
void CG_EntityTargeted( int tikihandle, centity_t *cent, refEntity_t *model ) {
	vec3_t   start, end;
	trace_t  trace;
	qboolean ground;
	float    radius;

#ifdef ALICE_VITA
	// Only the pentagram and a hidden, selected target emit a mark here.
	// An unrelated flag (including OUTOFRANGE by itself) cannot use the
	// trace, the model radius or the bounds. Keep normal shadow work intact.
	if ( !( model->renderfx2 & RF2_PENTAGRAM ) &&
	     ( model->renderfx2 & ( RF2_HIDDEN | RF2_TARGETED ) ) != ( RF2_HIDDEN | RF2_TARGETED ) )
		return;
#endif

	// send a trace down from the player to the ground
	VectorCopy( cent->lerpOrigin, start );
	start[2] += 5;
	VectorCopy( start, end );
	end[2] -= TARGET_GROUND_DISTANCE;

	CG_Trace( &trace, start, NULL, NULL, end, 0, MASK_PLAYERSOLID, qfalse, CLIP_ENTITIES | CLIP_BMODELS_ONLY, "CG_EntityTargeted" );

	// no shadow if too high
	if ( trace.fraction == 1.0 ) {
		ground = qfalse;
	} else {
		if ( trace.contents & MASK_WATER ) {
			ground = qfalse;
		} else {
			ground = qtrue;
		}
	}

	//
	// get the bounds of the current frame
	//
	if ( ground ) {
		radius = cgi.R_ModelRadius( model->hModel ) * model->scale * 1.25f;
	} else {
		vec3_t mins, maxs;

		if ( tikihandle >= 0 ) {
			radius = cgi.R_ModelRadius( model->hModel ) * model->scale * 2.0f;
		} else {
			cgi.R_ModelBounds( model->hModel, mins, maxs );
			radius = ( maxs[2] - mins[2] ) * 0.5f;
		}
	}


	if ( radius < 1 ) {
		return;
	}

	if ( ground ) {
		if ( model->renderfx2 & RF2_PENTAGRAM ) {
			CG_ImpactMark( cgs.media.pentagramDecalShader, trace.endpos, trace.plane.normal,
				( cg.time % 3000 ) * 0.12f, 1, 1, 1, 1, qfalse, radius, qtrue, -1, qfalse, 0 );
		} else if ( ( model->renderfx2 & RF2_HIDDEN ) && ( model->renderfx2 & RF2_TARGETED ) ) {
			CG_ImpactMark( cgs.media.targetedShader, trace.endpos, trace.plane.normal,
				( cg.time % 3000 ) * 0.12f, 1, 1, 1, cent->currentState.alpha, qfalse, radius, qtrue, -1, qfalse, 0 );
		}
	}

	return;
}

/*
===============
CG_EntityShadow

Returns the Z component of the surface being shadowed

  should it return a full plane instead of a Z?
===============
*/
#define  SHADOW_DISTANCE      130
qboolean CG_EntityShadow( centity_t *cent, refEntity_t *model ) {
	vec3_t  start, end;
	trace_t trace;
	float   alpha, radius;

	VectorCopy( cent->lerpAngles, model->angles );

	model->shadowPlane = 0;

	if ( cg_shadows->integer == 0 ) {
		return qfalse;
	}

	if ( model->renderfx & RF_SKYENTITY ) {
		// no shadows on sky entities
		return qfalse;
	}

	// send a trace down from the player to the ground
	VectorCopy( cent->lerpOrigin, start );
	start[2] += 5;
	VectorCopy( start, end );
	end[2] -= SHADOW_DISTANCE;

	CG_Trace( &trace, start, NULL, NULL, end, 0, MASK_PLAYERSOLID, qfalse, CLIP_ENTITIES | CLIP_BMODELS_ONLY, "CG_EntityShadow" );

	// no shadow if too high
	if ( trace.fraction == 1.0 ) {
		return qfalse;
	}

	model->shadowPlane = trace.endpos[2] + 1;

	if ( ( cg_shadows->integer == 2 ) && ( model->renderfx & RF_SHADOW_PRECISE ) ) {
		return qtrue;
	}

	//
	// get the bounds of the current frame
	//
	radius = model->scale * cgi.R_ModelRadius( model->hModel );

	if ( radius < 1 ) {
		return qfalse;
	}

	// fade the shadow out with height
	alpha = ( 1.0 - trace.fraction ) * 0.7f;

	if ( cent->currentState.alpha < 1.0f ) {
		alpha *= cent->currentState.alpha;
	}

	if ( ( cg_shadows->integer == 3 ) && ( model->renderfx & RF_SHADOW_PRECISE ) ) {
		if ( model->shaderRGBA[3] == 255 ) {
			model->shaderRGBA[3] = alpha * 255;
		}
		return qtrue;
	}

	// add the mark as a temporary, so it goes directly to the renderer
	// without taking a spot in the cg_marks array
	CG_ImpactMark( cgs.media.shadowMarkShader, trace.endpos, trace.plane.normal,
		cent->lerpAngles[YAW], alpha, alpha, alpha, 1, qfalse, radius, qtrue, -1, qfalse, 0 );

	return qtrue;
}

//
//
// NEW ANIMATION AND THREE PART MODEL SYSTEM
//
//

//=================
//CG_AnimationDebugMessage
//=================
void CG_AnimationDebugMessage( int number, const char *fmt, ... ) {
#ifndef NDEBUG
	if ( cg_debugAnim->integer ) {
		va_list argptr;
		char    msg[1024];

		va_start( argptr, fmt );
		vsprintf( msg, fmt, argptr );
		va_end( argptr );

		if ( ( !cg_debugAnimWatch->integer ) || ( ( cg_debugAnimWatch->integer - 1 ) == number ) ) {
			if ( cg_debugAnim->integer == 2 ) {
				cgi.DebugPrintf( msg );
			} else {
				cgi.Printf( msg );
			}
		}
	}
#endif
}

/*
===============
CG_SetModelAnimation

may include ANIM_TOGGLEBIT
===============
*/
void CG_SetModelAnimation( int tikihandle, animstate_t *state, animstate_t *altstate, int newAnimation, int time, vec3_t origin, int entnum, qboolean timecheck ) {
	int      numframes;
	int      flags;
	qboolean driven;

	numframes = cgi.Anim_NumFrames( tikihandle, newAnimation & ANIM_MASK );
	if ( !numframes ) {
		cgi.DPrintf( "Can't find animation %i\n", newAnimation & ANIM_MASK );
		return;
	}
	flags = cgi.Anim_Flags( tikihandle, newAnimation & ANIM_MASK );
	if ( flags & MDL_ANIM_DELTA_DRIVEN )
		driven = qtrue;
	else
		driven = qfalse;

	state->time_per_frame = 1000.0f * cgi.Frame_Time( tikihandle, newAnimation & ANIM_MASK, 0 );
	if ( !state->time_per_frame ) {
		cgi.DPrintf( "Animation %i has no time information\n", newAnimation & ANIM_MASK );
		return;
	}

#if 0
   // set the oldanim
   state->base.oldanim = state->base.anim;
   // set the oldframe
   state->base.oldframe = state->base.frame;
#else
	// We are blending from the last state so set the oldanim and frame from it
	if ( state->base.anim & ANIM_BLEND ) {
		// set the oldanim
		state->base.oldanim = state->base.anim;
		// set the oldframe
		state->base.oldframe = state->base.frame;
	} else { // We are not blending, so get the oldanim and oldframe from the alternate state
		// set the oldanim
		state->base.oldanim = altstate->base.oldanim;
		// set the oldframe
		state->base.oldframe = altstate->base.oldframe;
	}
#endif

	// if the anims are different and we aren't crossblending than crossblend from the previous animation
	if (
		( ( newAnimation & ANIM_MASK ) != ( state->base.anim & ANIM_MASK ) ) &&
		( ( ( time - state->crossblend.starttime ) >= state->crossblend_totaltime ) || !timecheck || ( flags & MDL_ANIM_NO_TIMECHECK ) ) ) {
		// if we didn't have an anim last state then use the alternate state for the crossblend
		if ( state->base.anim & ANIM_BLEND ) {
			// copy the previous state over
			state->crossblend = state->base;
#if 0
			cgi.DPrintf( "Setting crossblend:%s\n", cgi.Anim_NameForNum( tikihandle, state->base.anim & ANIM_MASK ) );
#endif
		} else {
			// copy the previous state over from the alternate state
			state->crossblend = altstate->base;
#if 0
			cgi.DPrintf( "Setting crossblend (alt):%s\n", cgi.Anim_NameForNum( tikihandle, altstate->base.anim & ANIM_MASK ) );
#endif
		}
		// start crossblending from the nearest serverTime so it is synced with the other animations
		state->crossblend.starttime = time;
		// total time is determined by the animation
		state->crossblend_totaltime = cgi.Anim_CrossblendTime( tikihandle, newAnimation & ANIM_MASK );
	}

	// if we went from a non-driven to a driven or vice versa reset certain variables
	if ( driven != state->driven ) {
		if ( driven ) {
			// reset our position
			VectorCopy( origin, state->last_origin );
			// reset the last time we animated for driven animations
			state->last_driven_time = cg.time;
			// reset our current distance
			state->current_distance = 0;
			// reset our frame number so that we start at the beginning of the animation
			state->base.frame = 0;
		} else {
			// we don't want to process commands from the previous delta-driven animation any more, so we skip over them
			// by making it look like we are at the beginning of this animation
			state->last_cmd_frame = 0;
		}
	}
	// if we were driving last animatino, and our anim change, reset the frame number
	else if ( driven && ( newAnimation & ANIM_MASK ) != ( state->base.anim & ANIM_MASK ) ) {
		state->base.frame = 0;
	}

	// special case for single frame animations
	// this makes sure that we replay any events on the first frame
	if ( ( state->numframes == numframes ) && ( numframes < 3 ) )
		state->last_cmd_frame = 0;

	state->driven = driven;

	state->base.anim = newAnimation;

	newAnimation &= ANIM_MASK;

	if ( state->driven ) {
		cgi.Anim_Delta( tikihandle, newAnimation, state->frame_delta );
		VectorScale( state->frame_delta, 1.0f / (float)numframes, state->frame_delta );
		state->frame_distance = VectorLength( state->frame_delta );
		VectorNormalize( state->frame_delta );
		if ( state->frame_distance < 0.1f ) {
			cgi.DPrintf( "Animation has no delta information, canceling delta.\n" );
			state->driven = qfalse;
		}
	} else {
		// reset our frame number so that we start at the beginning of the animation
		state->base.frame = 0;
	}

	state->has_commands = cgi.Anim_HasCommands( tikihandle, newAnimation );

	state->numframes = numframes;

	state->base.starttime = time;

	assert( cg.time >= time );

	state->next_evaluate_time = time + state->time_per_frame;

#ifndef NDEBUG
	if ( state->driven ) {
		CG_AnimationDebugMessage( entnum, "cg.time: %d Entity: %3d Anim: %s(#%i) (%i) driven\n",
			cg.time, entnum, cgi.Anim_NameForNum( tikihandle, newAnimation ), newAnimation, state->base.starttime );
	} else {
		CG_AnimationDebugMessage( entnum, "cg.time: %d Entity: %3d Anim: %s(#%i) (%i) not-driven\n",
			cg.time, entnum, cgi.Anim_NameForNum( tikihandle, newAnimation ), newAnimation, state->base.starttime );
	}
#endif
}

/*
===============
CG_RunModelAnimation
===============
*/
void CG_RunModelAnimation( int tikihandle, animstate_t *state, animstate_t *altstate, int newAnimation, int animtime, vec3_t origin, vec3_t or[3], centity_t *cent, qboolean timecheck ) {
	int f;
	int timedelta;

	// must not be a tiki model
	if ( tikihandle < 0 )
		return;

	// debugging tool to get no animations
	if ( cg_animSpeed->value == 0 ) {
		state->base.oldframe = state->base.frame = state->base.framelerp = 0;
		return;
	}

	// see if the animation sequence is switching
	if ( newAnimation != state->base.anim ) {
		CG_SetModelAnimation( tikihandle, state, altstate, newAnimation, animtime, origin, cent->currentState.number, timecheck );
	}

	// This is here to bullet proof this proc (prevents possible divide by 0 errors farther down)

	if ( !state->time_per_frame )
		return;

	if ( state->driven ) {
		vec3_t tmp;
		vec3_t delta;
		float  dot;
		float  delta_length;

		// calculate distance since last time and time elapsed
		VectorSubtract( origin, state->last_origin, tmp );
		VectorCopy( origin, state->last_origin );
		timedelta = cg.time - state->last_driven_time;
		state->last_driven_time = cg.time;

		// transform the delta into our local coordinate system
		delta[0] = DotProduct( tmp, or[0] );
		delta[1] = DotProduct( tmp, or[1] );
		delta[2] = DotProduct( tmp, or[2] );

		delta_length = VectorNormalize( delta );
		dot = DotProduct( state->frame_delta, delta );
		delta_length *= dot;

		// add our distance along the direction of movement to our current distance
		state->current_distance += delta_length;
		// if we passed the distance for one frame in the forward direction, switch frames
		while ( state->current_distance > state->frame_distance ) {
			state->base.oldanim = state->base.anim & ANIM_MASK;
			state->base.oldframe = state->base.frame;
			state->base.frame++;
			state->current_distance -= state->frame_distance;
			if ( state->base.frame >= state->numframes )
				state->base.frame -= state->numframes;
		}
		// if we passed the distance for one frame in the backwards direction, switch frames
		while ( state->current_distance < -state->frame_distance ) {
			state->base.oldanim = state->base.anim & ANIM_MASK;
			state->base.oldframe = state->base.frame;
			state->base.frame--;
			state->current_distance += state->frame_distance;
			if ( state->base.frame < 0 )
				state->base.frame += state->numframes;
		}
		// calculate the lerp for this frame
		if ( state->current_distance >= 0 ) {
			state->base.framelerp = ( ( state->frame_distance - state->current_distance ) / state->frame_distance );
		} else {
			state->base.framelerp = ( ( state->current_distance + state->frame_distance ) / state->frame_distance );
		}
	} else {
		if ( cg.time >= state->next_evaluate_time ) {
			state->next_evaluate_time += state->time_per_frame;

			// calculate the current frame based on the starttime of the animation
			timedelta = cg.time - state->base.starttime;
			f = timedelta / state->time_per_frame;

			// make sure frame is not negative
			if ( f < 0 ) {
				f = 0;
			}

			// don't let frame wrap around numframes
			if ( f >= state->numframes ) {
				f = state->numframes - 1;
			}

#ifndef NDEBUG
			CG_AnimationDebugMessage( cent->currentState.number, "cg.time: %d Entity: %3d anim %s frame %d\n",
				cg.time, cent->currentState.number, cgi.Anim_NameForNum( tikihandle, state->base.anim & ANIM_MASK ), f );
#endif
			state->base.oldframe = state->base.frame;
			state->base.oldanim = state->base.anim & ANIM_MASK;

			state->base.frame = f;
		}

		state->base.framelerp = 1.0f - (float)( cg.time - state->base.starttime - ( state->base.frame * state->time_per_frame ) ) / (float)state->time_per_frame;

		if ( state->base.framelerp < 0 ) {
			state->base.framelerp = 0;
		}
	}

	if ( state->crossblend_totaltime ) {
		state->crossblend_lerp = (float)( cg.time - state->crossblend.starttime ) / (float)state->crossblend_totaltime;
		if ( state->crossblend_lerp < 0 ) {
			state->crossblend_lerp = 0;
		}
		if ( state->crossblend_lerp > 1.0f ) {
			// < 0 means no crossfade
			state->crossblend_lerp = -1.0f;
		}
	} else {
		// < 0 means no crossfade
		state->crossblend_lerp = -1.0f;
	}
}


/*
===============
CG_ClearModelAnimation
===============
*/
void CG_ClearModelAnimation( int tikihandle, animstate_t *state, int animationNumber, int time, vec3_t origin, int entnum ) {
	memset( &state->base, 0, sizeof( state->base ) );
	if ( tikihandle >= 0 ) {
		CG_SetModelAnimation( tikihandle, state, state, animationNumber, time, origin, entnum, qtrue );
		//
		// we set this hear to prevent unwanted crossfading when we first start
		//
		// set the oldanim
		state->base.oldanim = state->base.anim;
		// set the oldframe
		state->base.oldframe = state->base.frame;
	}

	memset( &state->crossblend, 0, sizeof( state->crossblend ) );
	state->crossblend.starttime = time;
	state->crossblend_totaltime = 0;
	state->crossblend_lerp = -1.0f;

	state->last_cmd_anim = state->last_cmd_frame = state->last_cmd_time = 0;
}

/*
======================
CG_AttachEntity

Modifies the entities position and axis by the given
tag location
======================
*/
static void CG_AttachEntityHinted( refEntity_t *entity, refEntity_t *parent, int tikihandle, int tagnum, qboolean use_angles, vec3_t attach_offset, const cgTagHint_t *hint ) {
	int           i;
	orientation_t or;
	vec3_t        tempAxis[3];

	// lerp the tag
	if ( r_lerpmodels->integer ) {
#ifdef ALICE_VITA
		// Include signed zeros, bone controllers, torso, old pose and all
		// blend inputs, even when the parent entity number is unchanged.
		if ( hint && hint->parent == parent && hint->handle == tikihandle &&
		     hint->tagnum == tagnum && !memcmp( &hint->pose, parent, sizeof(*parent) ) ) {
			or = hint->orientation;
#ifdef ALICE_VITA_VERIFY_TAGS
			static unsigned reused;
			orientation_t ref = cgi.Tag_LerpedOrientation( tikihandle, parent, tagnum );
			if ( memcmp( &ref, &or, sizeof(or) ) || memcmp( &hint->pose, parent, sizeof(*parent) ) )
				cgi.Error( ERR_DROP, "Attachment orientation mismatch %d %d", tikihandle, tagnum );
			if ( !( ++reused & 1023u ) ) cgi.Printf( "TAG PROOF: count=%u\n", reused );
#endif
		} else
#endif
		{
			or = cgi.Tag_LerpedOrientation( tikihandle, parent, tagnum );
		}
	} else {
		//FIXME
		// doesn't handle torso animations
		or = cgi.Tag_Orientation(
			tikihandle,
			parent->anim,
			parent->frame,
			tagnum,
			parent->scale,
			parent->bonemod );
	}

	VectorCopy( parent->origin, entity->origin );

	for ( i = 0; i < 3; i++ ) {
		VectorMA( entity->origin, or.origin[i], parent->axis[i], entity->origin );
	}

	VectorCopy( entity->origin, entity->oldorigin );

	VectorAdd( entity->origin, attach_offset, entity->origin );

	if ( use_angles ) {
		MatrixMultiply( entity->axis, parent->axis, tempAxis );
		MatrixMultiply( or.axis, tempAxis, entity->axis );
	}

	entity->scale *= parent->scale;
	entity->renderfx |= ( parent->renderfx & ~( RF_FLAGS_NOT_INHERITED | RF_LIGHTING_ORIGIN ) );
	entity->renderfx |= ( parent->renderfx & RF_EXTRALIGHT );
	entity->renderfx2 |= ( parent->renderfx2 & ~( RF2_TARGETED | RF2_OUTOFRANGE | RF2_SKINCOLOR | RF2_PENTAGRAM | RF2_HIDDEN ) );
	entity->shadowPlane = parent->shadowPlane;
	VectorCopy( parent->lightingOrigin, entity->lightingOrigin );
}

void CG_AttachEntity( refEntity_t *entity, refEntity_t *parent, int tikihandle, int tagnum, qboolean use_angles, vec3_t attach_offset ) {
	CG_AttachEntityHinted( entity, parent, tikihandle, tagnum, use_angles, attach_offset, NULL );
}

void CG_ModelAnim( centity_t *cent ) {
	CG_ModelAnimHinted( cent, NULL );
}

void CG_ModelAnimHinted( centity_t *cent, const cgTagHint_t *hint ) {
	entityState_t *s1;
	refEntity_t    model;
	int            thandle;
	int            i;
	qboolean       dolegs;
	qboolean       dotorso;

	memset( &model, 0, sizeof( model ) );

	s1 = &cent->currentState;

	// add loop sound only if it is not attached
	if ( s1->loopSound && ( s1->parent == ENTITYNUM_NONE ) ) {
		cgi.S_AddLoopingSound( cent->lerpOrigin, vec3_origin, cgs.sound_precache[s1->loopSound], s1->loopSoundVolume, s1->loopSoundMinDist );
	}
	if ( cent->tikiLoopSound && ( s1->parent == ENTITYNUM_NONE ) )
		cgi.S_AddLoopingSound( cent->lerpOrigin, vec3_origin, cent->tikiLoopSound, cent->tikiLoopSoundVolume, cent->tikiLoopSoundMinDist );

	// if set to invisible, skip
	if ( !s1->modelindex ) {
		return;
	}

	// take the results of CL_InterpolateEntities
	VectorCopy( cent->lerpOrigin, model.origin );
	VectorCopy( cent->lerpOrigin, model.oldorigin );

	// convert angles to axis
	AnglesToAxis( cent->lerpAngles, model.axis );

	// set the entity number
	model.entityNumber = s1->number;

	// copy shader specific data
	model.shader_data[0] = s1->tag_num;
	model.shader_data[1] = s1->skinNum;

	// set and lerp the bone controllers
	model.useAngles = qfalse;
	for ( i = 0; i < NUM_BONE_CONTROLLERS; i++ ) {
		model.bonemod[i].tag = s1->bonemod[i].tag;
		if ( model.bonemod[i].tag >= 0 ) {
			model.useAngles = qtrue;
			if ( ( cent->interpolate ) && ( cent->nextState.bonemod[i].tag == cent->currentState.bonemod[i].tag ) ) {
				SlerpQuaternion( cent->currentState.bonemod[i].quat, cent->nextState.bonemod[i].quat,
					cg.frameInterpolation, model.bonemod[i].quat );
				model.bonemod[i].scale = s1->bonemod[i].scale + cg.frameInterpolation * ( cent->nextState.bonemod[i].scale - s1->bonemod[i].scale );
			} else {
				model.bonemod[i].quat[0] = s1->bonemod[i].quat[0];
				model.bonemod[i].quat[1] = s1->bonemod[i].quat[1];
				model.bonemod[i].quat[2] = s1->bonemod[i].quat[2];
				model.bonemod[i].quat[3] = s1->bonemod[i].quat[3];
				model.bonemod[i].scale = s1->bonemod[i].scale;
			}
		}
	}

	// Interpolated state variables
	if ( cent->interpolate ) {
		model.scale = s1->scale + cg.frameInterpolation * ( cent->nextState.scale - s1->scale );
	} else {
		model.scale = s1->scale;
	}

#if 0
   if ( s1->parent != ENTITYNUM_NONE )
      {
      refEntity_t *parent;
      int         tikihandle;

      parent = cgi.R_GetRenderEntity( s1->parent );

      if ( !parent )
         {
         cgi.DPrintf( "CG_ModelAnim: Could not find parent entity\n" );
         return;
         }

      tikihandle = cgi.TIKI_GetHandle( parent->hModel );
      CG_AttachEntity( &model, parent, tikihandle, s1->tag_num & TAG_MASK, s1->attach_use_angles, s1->attach_offset );

	   if ( s1->loopSound )
         {
		   cgi.S_AddLoopingSound( model.origin, vec3_origin, cgs.sound_precache[s1->loopSound], s1->loopSoundVolume, s1->loopSoundMinDist );
	      }
		if ( cent->tikiLoopSound )
			cgi.S_AddLoopingSound( cent->lerpOrigin, vec3_origin, cent->tikiLoopSound, cent->tikiLoopSoundVolume, cent->tikiLoopSoundMinDist );
      }
#endif

	//
	// add the model
	//
	thandle = cgs.model_tiki[s1->modelindex];

	dolegs = ( s1->anim & ANIM_BLEND );
	dotorso = ( s1->torso_anim & ANIM_BLEND );

	if ( !dolegs && !dotorso ) {
		// always do a leg anim if we don't have a torso
		dolegs = qtrue;
	}

	if ( dolegs ) {
		model.uselegs = qtrue;

		if ( ( thandle == -1 ) || ( s1->frame & FRAME_EXPLICIT ) ) {
			// explicit frame
			model.anim = model.oldanim = s1->anim & ANIM_MASK;
			model.frame = model.oldframe = s1->frame & FRAME_MASK;
			model.backlerp = 0;

			// < 0 means no crossfade
			model.crossblend_lerp = -1.0f;

			if ( cent->am.time_per_frame && ( s1->anim == cent->am.base.anim ) ) {
				cent->am.base.frame = cent->am.base.oldframe = model.frame;
				cent->am.base.starttime = cg.time - model.frame * cent->am.time_per_frame;
				cent->am.next_evaluate_time = cg.time + cent->am.time_per_frame;
			}

		} else {
			// run the animation
			CG_RunModelAnimation(
				thandle,
				&cent->am,
				&cent->torso_am,
				s1->anim,
				cg.snap->serverTime,
				cent->lerpOrigin,
				model.axis,
				cent,
				qtrue );

			model.anim = cent->am.base.anim & ANIM_MASK;
			model.frame = cent->am.base.frame;

			model.oldanim = cent->am.base.oldanim & ANIM_MASK;
			model.oldframe = cent->am.base.oldframe;
			model.backlerp = cent->am.base.framelerp;

			model.crossblend_anim = cent->am.crossblend.anim & ANIM_MASK;
			model.crossblend_frame = cent->am.crossblend.frame;
			model.crossblend_oldframe = cent->am.crossblend.oldframe;
			model.crossblend_backlerp = cent->am.crossblend.framelerp;
			model.crossblend_lerp = cent->am.crossblend_lerp;

#if 0
			cgi.DPrintf( "Crossblending to Legs Anim: %s from %s\n", cgi.Anim_NameForNum( thandle, model.anim ),
				cgi.Anim_NameForNum( thandle, model.crossblend_anim ) );
#endif

		}
	}

	//
	// add the torso animation
	//
	if ( dotorso ) {
		int flags = cgi.Anim_Flags( thandle, cent->torso_am.base.anim & ANIM_MASK );

		model.usetorso = qtrue;

		// if we're just switching to a torso animation and we don't have a crossblend going,
		// set the crossblend to be from the base animation
		if (
			!( cent->torso_am.base.anim & ANIM_BLEND ) &&
			( ( ( cg.time - cent->torso_am.crossblend.starttime ) >= cent->torso_am.crossblend_totaltime ) || ( flags & MDL_ANIM_NO_TIMECHECK ) ) ) {
			cent->torso_am.crossblend = cent->am.crossblend;
		}

		// if we have a torso anim, we explicitly set the current anim and let CG_RunModelAnimation handle crossblending
		if ( ( thandle == -1 ) || s1->torso_frame & FRAME_EXPLICIT ) {
			// explicit frame
			model.torso_anim = model.torso_oldanim = s1->torso_anim & ANIM_MASK;
			model.torso_frame = model.torso_oldframe = s1->torso_frame & FRAME_MASK;
			model.torso_backlerp = 0;

			// < 0 means no crossfade
			model.torso_crossblend_lerp = -1.0f;

			if ( cent->torso_am.time_per_frame && ( s1->torso_anim == cent->torso_am.base.anim ) ) {
				cent->torso_am.base.frame = cent->torso_am.base.oldframe = model.torso_frame;
				cent->torso_am.base.starttime = cg.time - model.torso_frame * cent->torso_am.time_per_frame;
				cent->torso_am.next_evaluate_time = cg.time + cent->torso_am.time_per_frame;
			}
		} else {
			// run the animation
			CG_RunModelAnimation(
				thandle,
				&cent->torso_am,
				&cent->am,
				s1->torso_anim,
				cg.snap->serverTime,
				cent->lerpOrigin,
				model.axis,
				cent,
				qfalse );

			model.torso_anim = cent->torso_am.base.anim & ANIM_MASK;
			model.torso_frame = cent->torso_am.base.frame;
			model.torso_oldanim = cent->torso_am.base.oldanim & ANIM_MASK;
			model.torso_oldframe = cent->torso_am.base.oldframe;
			model.torso_backlerp = cent->torso_am.base.framelerp;

			model.torso_crossblend_anim = cent->torso_am.crossblend.anim & ANIM_MASK;
			model.torso_crossblend_frame = cent->torso_am.crossblend.frame;
			model.torso_crossblend_oldframe = cent->torso_am.crossblend.oldframe;
			model.torso_crossblend_backlerp = cent->torso_am.crossblend.framelerp;
			model.torso_crossblend_lerp = cent->torso_am.crossblend_lerp;
		}

#if 0
		cgi.DPrintf( "Animating Torso: %s from %s\n", cgi.Anim_NameForNum( thandle, model.torso_anim ),
			cgi.Anim_NameForNum( thandle, model.torso_crossblend_anim ) );
#endif

	} else {
		// we don't have a torso anim, so crossblend from whatever the torso is currently doing
#if 1
		if (
			( cent->torso_am.base.anim & ANIM_BLEND ) // This is a hack for the torso, don't do any crossblend time checking
		)
#else
		if (
			( cent->torso_am.base.anim & ANIM_BLEND ) &&
			( ( cg.time - cent->torso_am.crossblend.starttime ) >= cent->torso_am.crossblend_totaltime )
		)
#endif
		{
			CG_AnimationDebugMessage( cent->currentState.number, "TORSO_AM_BASE: %s\n", cgi.Anim_NameForNum( thandle, cent->torso_am.base.anim & ANIM_MASK ) );

#if 0
			cgi.DPrintf( "TORSO_AM_BASE: %s\n", cgi.Anim_NameForNum( thandle, cent->torso_am.base.anim & ANIM_MASK ) );
#endif

			// only crossblend when the previous torso anim has it's flag set.
			// set the crossblend information directly from the current animation
			cent->torso_am.crossblend = cent->torso_am.base;
			cent->torso_am.crossblend.starttime = cg.snap->serverTime;
			cent->torso_am.crossblend_totaltime = cgi.Anim_CrossblendTime( thandle, cent->torso_am.crossblend.anim & ANIM_MASK );

			// clear out the torso flag so that we only copy this when the torso animation goes away and there's no crossblending
			cent->torso_am.base.anim &= ~ANIM_BLEND;
		}

		// only set the torso information if we're crossblending from an anim
		if ( ( cg.time - cent->torso_am.crossblend.starttime ) <= cent->torso_am.crossblend_totaltime ) {
			if ( cent->torso_am.crossblend_totaltime ) {
				cent->torso_am.crossblend_lerp = (float)( cg.time - cent->torso_am.crossblend.starttime ) /
					(float)cent->torso_am.crossblend_totaltime;
				if ( cent->torso_am.crossblend_lerp < 0 ) {
					cent->torso_am.crossblend_lerp = 0;
				}
				if ( cent->torso_am.crossblend_lerp > 1.0f ) {
					// < 0 means no crossfade
					cent->torso_am.crossblend_lerp = -1.0f;
				}
			} else {
				// < 0 means no crossfade
				cent->torso_am.crossblend_lerp = -1.0f;
			}

			model.usetorso = qtrue;

			model.torso_crossblend_anim = cent->torso_am.crossblend.anim & ANIM_MASK;
			model.torso_crossblend_frame = cent->torso_am.crossblend.frame;
			model.torso_crossblend_oldframe = cent->torso_am.crossblend.oldframe;
			model.torso_crossblend_backlerp = cent->torso_am.crossblend.framelerp;
			model.torso_crossblend_lerp = cent->torso_am.crossblend_lerp;

			// this isn't set if we don't have a leg anim
			if ( s1->anim & ANIM_BLEND ) {
				model.torso_anim = model.anim;
				model.torso_frame = model.frame;
				model.torso_oldanim = model.oldanim;
				model.torso_oldframe = model.oldframe;
				model.torso_backlerp = model.backlerp;
			} else {
				// put in some valid frame info
				model.torso_anim = model.torso_crossblend_anim;
				model.torso_frame = model.torso_crossblend_frame;
				model.torso_oldanim = model.torso_crossblend_anim;
				model.torso_oldframe = model.torso_crossblend_oldframe;
				model.torso_backlerp = model.torso_crossblend_backlerp;
			}
#if 0
			cgi.DPrintf( "Crossblending to Torso Anim: %s from %s\n", cgi.Anim_NameForNum( thandle, model.torso_anim ),
				cgi.Anim_NameForNum( thandle, model.torso_crossblend_anim ) );
#endif
		}
	}

	// if we don't have a leg anim
	if ( !dolegs ) {
		// we don't have a leg anim, so crossblend from whatever the leg is currently doing
		if (
			( cent->am.base.anim & ANIM_BLEND ) &&
			( ( cg.time - cent->am.crossblend.starttime ) >= cent->am.crossblend_totaltime ) ) {
			// only crossblend when the previous leg anim has it's flag set.
			// set the crossblend information directly from the current animation
			cent->am.crossblend = cent->am.base;
			cent->am.crossblend.starttime = cg.snap->serverTime;
			cent->am.crossblend_totaltime = cgi.Anim_CrossblendTime( thandle, cent->am.crossblend.anim & ANIM_MASK );

			// clear out the leg flag so that we only copy this when the leg animation goes away and there's no crossblending
			cent->am.base.anim &= ~ANIM_BLEND;
		}

		// only set the leg information if we're crossblending from an anim
		if ( ( cg.time - cent->am.crossblend.starttime ) <= cent->am.crossblend_totaltime ) {
			if ( cent->am.crossblend_totaltime ) {
				cent->am.crossblend_lerp = (float)( cg.time - cent->am.crossblend.starttime ) /
					(float)cent->am.crossblend_totaltime;
				if ( cent->am.crossblend_lerp < 0 ) {
					cent->am.crossblend_lerp = 0;
				}
				if ( cent->am.crossblend_lerp > 1.0f ) {
					// < 0 means no crossfade
					cent->am.crossblend_lerp = -1.0f;
				}
			} else {
				// < 0 means no crossfade
				cent->am.crossblend_lerp = -1.0f;
			}

			model.uselegs = qtrue;

			model.crossblend_anim = cent->am.crossblend.anim & ANIM_MASK;
			model.crossblend_frame = cent->am.crossblend.frame;
			model.crossblend_oldframe = cent->am.crossblend.oldframe;
			model.crossblend_backlerp = cent->am.crossblend.framelerp;
			model.crossblend_lerp = cent->am.crossblend_lerp;

			model.anim = model.torso_anim;
			model.frame = model.torso_frame;
			model.oldanim = model.torso_oldanim;
			model.oldframe = model.torso_oldframe;
			model.backlerp = model.torso_backlerp;
		}
	}

	if ( s1->parent != ENTITYNUM_NONE ) {
		refEntity_t *parent;
		int          tikihandle;

		parent = cgi.R_GetRenderEntity( s1->parent );

		if ( !parent ) {
			cgi.DPrintf( "CG_ModelAnim: Could not find parent entity\n" );
			return;
		}

		tikihandle = cgi.TIKI_GetHandle( parent->hModel );
		CG_AttachEntityHinted( &model, parent, tikihandle, s1->tag_num & TAG_MASK, s1->attach_use_angles, s1->attach_offset, hint );

		if ( s1->loopSound ) {
			cgi.S_AddLoopingSound( model.origin, vec3_origin, cgs.sound_precache[s1->loopSound], s1->loopSoundVolume, s1->loopSoundMinDist );
		}
		if ( cent->tikiLoopSound )
			cgi.S_AddLoopingSound( model.origin, vec3_origin, cent->tikiLoopSound, cent->tikiLoopSoundVolume, cent->tikiLoopSoundMinDist );
	}

	// set skin
	model.skinNum = s1->skinNum;
	model.renderfx |= s1->renderfx;
	model.renderfx2 |= s1->renderfx2;
	model.customSkin = 0;
	model.hModel = cgs.model_draw[s1->modelindex];

	for ( i = 0; i < 3; i++ ) {
		model.shaderRGBA[i] = cent->color[i] * 255;
	}
	model.shaderRGBA[3] = s1->alpha * 255;

	// set surfaces
	memcpy( model.surfaces, s1->surfaces, MAX_MODEL_SURFACES );

	// get the player model information
	if (
		!( s1->renderfx & RF_DONTDRAW ) &&
		( model.renderfx & RF_SHADOW ) &&
		!( model.renderfx & RF_DEPTHHACK ) &&
		!( ( s1->number == cg.snap->ps.clientNum ) && ( !cg_3rd_person->integer ) ) ) {
		qboolean shadow;

		// add the shadow
		shadow = CG_EntityShadow( cent, &model );
		if (
			shadow &&
			( cg_shadows->integer == 3 ) &&
			( model.renderfx & RF_SHADOW_PRECISE ) ) {
			model.renderfx |= RF_SHADOW_PLANE;
		}
	}

	if ( model.renderfx2 & ( RF2_TARGETED | RF2_OUTOFRANGE | RF2_PENTAGRAM | RF2_HIDDEN ) ) {
		CG_EntityTargeted( thandle, cent, &model );
	}

	if ( s1->number == cg.snap->ps.clientNum ) {
		if ( !cg_3rd_person->integer )
			model.renderfx |= RF_THIRD_PERSON; // In 1st person, only draw self in mirrors
	}

	if ( model.renderfx & RF_SKYORIGIN ) {
		memcpy( cg.sky_axis, model.axis, sizeof( cg.sky_axis ) );
		VectorCopy( model.origin, cg.sky_origin );
	}

	if ( s1->eFlags & EF_ANTISBJUICE ) {
		model.customShader = cgi.R_RegisterShader( "antisuckshader" );
		model.renderfx |= RF_CUSTOMSHADERPASS;
	}

	if ( ( model.renderfx2 & RF2_FROZEN ) || ( cent->freezeFrac > 0.01 ) ) {
		float frac;

		if ( model.renderfx2 & RF2_FROZEN )
			frac = cent->freezeFrac + ( 1.0 - cent->freezeFrac ) * cg.frameInterpolation * 0.04;
		else
			frac = cent->freezeFrac + ( 0.0 - cent->freezeFrac ) * cg.frameInterpolation * 0.04;
		cent->freezeFrac = frac;
		switch ( cg_freezetype->integer ) {
		case 2:
			model.customShader = cgi.R_RegisterShader( "powerups/iceblock1" );
			model.shaderRGBA[2] = model.shaderRGBA[1] = model.shaderRGBA[0] = frac * 255;
			model.renderfx |= RF_CUSTOMSHADERPASS;
			cgi.R_AddRefEntityToScene( &model );
			model.renderfx &= ~RF_CUSTOMSHADERPASS;
			model.customShader = cgi.R_RegisterShader( "powerups/iceblock2" );
			model.shaderRGBA[0] = frac * 80;
			model.shaderRGBA[1] = frac * 80;
			model.shaderRGBA[2] = frac * 80;
			model.shaderRGBA[3] = frac * 76;
			break;
		case 1:
			model.renderfx |= RF_CUSTOMSHADERPASS;
		default:
			model.customShader = cgi.R_RegisterShader( "powerups/iceblock2" );
			model.shaderRGBA[2] = model.shaderRGBA[1] = model.shaderRGBA[0] = frac * 80;
			model.shaderRGBA[3] = frac * 76;
			break;
		}
	}

	if ( model.renderfx2 & RF2_STEALTH ) {
		model.customShader = cgi.R_RegisterShader( "powerups/stealth" );
	}

	if ( model.renderfx2 & RF2_SHOCK ) {
		model.customShader = cgi.R_RegisterShader( "powerups/shock1" );
		model.renderfx |= RF_CUSTOMSHADERPASS;
	}

	if ( model.renderfx2 & RF2_RAGE ) {
		model.customShader = cgi.R_RegisterShader( "powerups/rage" );
		model.renderfx |= RF_CUSTOMSHADERPASS;
	}

	if ( model.renderfx2 & RF2_QUEEN2 ) {
		model.customShader = cgi.R_RegisterShader( "powerups/queen2" );
		model.renderfx |= RF_CUSTOMSHADERPASS;
	}

	if ( model.renderfx2 & RF2_GRYPHON ) {
		model.customShader = cgi.R_RegisterShader( "powerups/gryphon" );
	}

	if ( !( s1->renderfx & RF_DONTDRAW ) ) {
		// add to refresh list
		cgi.R_AddRefEntityToScene( &model );
	}

	// Run any client frame commands
	if ( thandle != -1 ) {
		// update any emitter's...
		CG_UpdateEntity( thandle, &model, cent );

		CG_ClientCommands(
			thandle,
			model.frame,
			model.anim,
			&cent->am,
			&model,
			cent );

		if ( s1->torso_anim & ANIM_BLEND ) {
			// Run any client frame commands
			CG_ClientCommands(
				thandle,
				model.torso_frame,
				model.torso_anim,
				&cent->torso_am,
				&model,
				cent );
		}
	}
}
