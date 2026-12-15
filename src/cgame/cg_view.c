#include "cg_local.h"

//============================================================================

/*
=================
CG_CalcVrect

Sets the coordinates of the rendered window
=================
*/
static void CG_CalcVrect( void ) {
	int size;

	// the intermission should allways be full screen
	if ( cg.snap->ps.pm_flags & PMF_INTERMISSION ) {
		size = 100;
	} else {
		// bound normal viewsize
		if ( cg_viewsize->integer < 30 ) {
			cgi.Cvar_Set( "viewsize", "30" );
			size = 30;
		} else if ( cg_viewsize->integer > 100 ) {
			cgi.Cvar_Set( "viewsize", "100" );
			size = 100;
		} else {
			size = cg_viewsize->integer;
		}
	}
	cg.refdef.width = cgs.glconfig.vidWidth * size / 100;
	cg.refdef.height = cgs.glconfig.vidHeight * size / 100;
	if ( size < 100 ) {
		cg.refdef.width &= ~1;
		cg.refdef.height &= ~1;
	}

	cg.refdef.x = ( cgs.glconfig.vidWidth - cg.refdef.width ) / 2;
	cg.refdef.y = ( cgs.glconfig.vidHeight - cg.refdef.height ) / 2;
}

//==============================================================================


/*
===============
CG_OffsetThirdPersonView

===============
*/
static void CG_OffsetThirdPersonView( void ) {
	vec3_t        forward;
	vec3_t        new_vieworg;
	trace_t       trace;
	vec3_t        min, max;
	float        *look_offset;
	float        *target_angles;
	float        *target_position;
	vec3_t        delta;
	qboolean      lookactive, resetview;
	vec3_t        start;
	float         height;
	float         scale;
	int           contents;
	int           mask;
	qshared_t    *view;
	static vec3_t lastGoodPoint;
	static vec3_t saved_look_offset;
	vec3_t        camera_offset;

	target_angles = cg.refdefViewAngles;
	target_position = cg.refdef.vieworg;

	contents = CG_PointContents( target_position, -1 );

	if ( cg.predicted_player_state.camera_flags & CF_CAMERA_SWIM_BEHIND ) {
		target_position[0] = cg.predicted_player_state.origin[0];
		target_position[1] = cg.predicted_player_state.origin[1];
		target_position[2] = cg.predicted_player_state.origin[2] + 32;
	}

	if (
		( cg.predicted_player_state.camera_flags & CF_CAMERA_BULLETCAM ) &&
		( cg.snap->ps.pm_type != PM_NOCLIP ) &&
		!( contents & CONTENTS_LAVA ) ) {
		VectorCopy( cg.camera_angles, target_angles );
		VectorCopy( cg.camera_origin, target_position );
	} else {
		// see if angles are absolute
		if ( cg.predicted_player_state.camera_flags & CF_CAMERA_ANGLES_ABSOLUTE ) {
			VectorClear( target_angles );
		}

		// see if we need to ignore yaw
		if ( cg.predicted_player_state.camera_flags & CF_CAMERA_ANGLES_IGNORE_YAW ) {
			target_angles[YAW] = 0;
		}

		// see if we need to ignore pitch
		if ( cg.predicted_player_state.camera_flags & CF_CAMERA_ANGLES_IGNORE_PITCH ) {
			target_angles[PITCH] = 0;
		}

		// offset the current angles by the camera offset
		VectorSubtract( target_angles, cg.predicted_player_state.camera_offset, target_angles );

		// Get the position of the camera after any needed rotation
		look_offset = cgi.get_camera_offset( &lookactive, &resetview );

		if (
			( !resetview ) && ( cg.lastCameraTime != -1 ) && ( ( cg.predicted_player_state.camera_flags & CF_CAMERA_ANGLES_ALLOWOFFSET ) || ( lookactive ) ) ) {
			VectorSubtract( look_offset, saved_look_offset, camera_offset );
			VectorAdd( target_angles, camera_offset, target_angles );
			if ( target_angles[PITCH] > 90 ) {
				saved_look_offset[PITCH] += target_angles[PITCH] - 90;
				target_angles[PITCH] = 90;
			} else if ( target_angles[PITCH] < -90 ) {
				saved_look_offset[PITCH] += target_angles[PITCH] + 90;
				target_angles[PITCH] = -90;
			}
		} else {
			VectorCopy( look_offset, saved_look_offset );
		}

		target_angles[YAW] = AngleNormalize360( target_angles[YAW] );
		target_angles[PITCH] = AngleNormalize180( target_angles[PITCH] );

		// Move reference point up

		target_position[2] += cg_cameraheight->value;

		// Move camera back from reference point

		AngleVectors( target_angles, forward, NULL, NULL );

		VectorMA( target_position, -cg_cameradist->value, forward, new_vieworg );

		new_vieworg[2] += cg_cameraverticaldisplacement->value;

		if ( cg.snap->ps.pm_type == PM_NOCLIP ) {
			VectorCopy( new_vieworg, target_position );
			view = cgi.GetSharedHandle();
			VectorCopy( target_angles, view->cameraAngles );
			VectorCopy( target_position, view->cameraOrigin );
			return;
		}

		// Create a bounding box for our camera

		min[0] = -5;
		min[1] = -5;
		min[2] = -5;

		max[0] = 5;
		max[1] = 5;
		max[2] = 5;

		if ( contents & MASK_WATER )
			mask = MASK_CAMERASOLID & ~( CONTENTS_WATER | CONTENTS_SLIME );
		else
			mask = MASK_CAMERASOLID;

		VectorCopy( new_vieworg, target_position );
		while ( CG_PointContents( target_position, -1 ) & CONTENTS_LAVA ) {
			if ( target_position[2] - new_vieworg[2] > 384 ) {
				target_position[2] = new_vieworg[2];
				break;
			}
			target_position[2] += 64;
		}

		VectorCopy( cg.playerHeadPos, start );
		start[2] += 16;
		CG_Trace( &trace, cg.playerHeadPos, min, max, start, 0, mask, qfalse, CLIP_ENTITIES | CLIP_BMODELS_ONLY, "ThirdPersonStartTrace" );
		if ( trace.fraction < 1.0f ) {
			VectorCopy( cg.playerHeadPos, start );
		}

		if ( ( target_position[2] < start[2] ) && !( contents & MASK_WATER ) ) {
			height = start[2] - target_position[2];
			target_position[2] = start[2];
			VectorSubtract( start, target_position, delta );
			scale = 0 - sin( DEG2RAD( target_angles[PITCH] ) );
			if ( scale > 0.9 )
				scale = 0.9f;
			VectorMA( target_position, scale, delta, target_position );
			target_position[2] -= ( 0.9 - scale ) * height;
			CG_Trace( &trace, start, min, max, target_position, 0, mask, qfalse, CLIP_ENTITIES, "ThirdPersonTrace 1a" );
			if ( trace.fraction < 1.0f ) {
				CG_Trace( &trace, start, vec3_origin, vec3_origin, target_position, 0, mask, qfalse, CLIP_ENTITIES, "ThirdPersonTrace 2a" );
				CG_Trace( &trace, start, min, max, trace.endpos, 0, mask, qfalse, CLIP_ENTITIES, "ThirdPersonTrace 3" );
				VectorCopy( trace.endpos, target_position );
			}
		} else {
			if ( CG_PointContents( start, -1 ) & mask ) {
				VectorCopy( cg.playerHeadPos, start );
				while ( CG_PointContents( start, -1 ) & CONTENTS_LAVA ) {
					if ( start[2] - cg.playerHeadPos[2] > 384 ) {
						start[2] = cg.playerHeadPos[2];
						break;
					}
					start[2] += 64;
				}
			}
			CG_Trace( &trace, start, vec3_origin, vec3_origin, target_position, 0, mask, qfalse, CLIP_ENTITIES, "ThirdPersonTrace 1b" );
			if ( trace.allsolid ) {
				vec3_t pos;

				VectorCopy( target_position, pos );
				pos[2] += 128;
				CG_Trace( &trace, pos, min, max, target_position, 0, mask, qfalse, CLIP_ENTITIES, "ThirdPersonSolidTrace1" );
				if ( !trace.startsolid ) {
					VectorCopy( trace.endpos, target_position );
					CG_Trace( &trace, start, vec3_origin, vec3_origin, target_position, 0, mask, qfalse, CLIP_ENTITIES, "ThirdPersonTrace 1b" );
				} else {
					VectorCopy( lastGoodPoint, target_position );
				}
			}
			CG_Trace( &trace, start, min, max, trace.endpos, 0, mask, qfalse, CLIP_ENTITIES, "ThirdPersonTrace 2b" );
			VectorCopy( trace.endpos, target_position );
		}
	}

	view = cgi.GetSharedHandle();
	VectorCopy( target_angles, view->cameraAngles );
	VectorCopy( target_position, view->cameraOrigin );
	VectorCopy( target_position, lastGoodPoint );
}

/*
===============
CG_OffsetFirstPersonView

===============
*/
static void CG_OffsetFirstPersonView( void ) {
	float *origin;
	float *angles;
#if 0
	float delta;
	float f;
#endif

	// FIXME, rewrite this to just use what we need

	origin = cg.refdef.vieworg;
	angles = cg.refdefViewAngles;

	// if dead, fix the angle and don't add any kick
	if ( cg.snap->ps.stats[STAT_HEALTH] <= 0 ) {
		angles[ROLL] = 40;
		angles[PITCH] = -15;
		angles[YAW] = cg.snap->ps.stats[STAT_DEAD_YAW];
		origin[2] += cg.predicted_player_state.viewheight;
		return;
	}

	//===================================


#if 0
	// smooth out duck height changes
	delta = cg.time - cg.duckTime;
	if (delta < DUCK_TIME) {
		cg.refdef.vieworg[2] -= cg.duckChange
			* (DUCK_TIME - delta) / DUCK_TIME;
	}

	// add fall height
	delta = cg.time - cg.landTime;
	if ( delta < LAND_DEFLECT_TIME ) {
		f = delta / LAND_DEFLECT_TIME;
		cg.refdef.vieworg[2] += cg.landChange * f;
	} else if ( delta < LAND_DEFLECT_TIME + LAND_RETURN_TIME ) {
		delta -= LAND_DEFLECT_TIME;
		f = 1.0 - ( delta / LAND_RETURN_TIME );
		cg.refdef.vieworg[2] += cg.landChange * f;
	}
#endif

	// add kick offset
	VectorAdd( origin, cg.kick_origin, origin );
}

/*
===============
CG_InterpolateView

===============
*/
static void CG_InterpolateView( void ) {
	float  timedelta;
	float  scale;
	vec3_t target_angles;
	vec3_t target_position;
	vec3_t delta_angles;
	vec3_t delta_position;
	qboolean reset;

	reset = ( cg.lastCameraTime == -1 );

	// if we just started out, or there is a camera cut, cut!
	if (
		reset ||
		( ( cg.predicted_player_state.camera_flags & CF_CAMERA_CUT_BIT ) !=
			( cg.lastCameraFlags & CF_CAMERA_CUT_BIT ) ) ) {
		// if we reset just set scale to 1
		timedelta = 0;
		scale = 1;
	} else {
		timedelta = ( cg.time - cg.lastCameraTime ) / 1000.0f;
		if ( paused->integer ) {
			scale = cg_camerascale->value;
		} else {
			scale = timedelta * cg_camerascale->value * 30.0f;
			if ( scale > 1.0f )
				scale = 1.0f;
			if ( scale < 0 )
				scale = 0;
		}
	}

	// save off cameraFlags
	cg.lastCameraFlags = cg.predicted_player_state.camera_flags;

	// save off cameraTime
	cg.lastCameraTime = cg.time;

	if ( cg.predicted_player_state.pm_flags & PMF_CAMERA_VIEW ) {
		if ( !cg.inCameraView ) {
			// we just entered camera view
			cg.inCameraView = qtrue;
			if ( !reset ) {
				cg.lerpCameraTime = cg.predicted_player_state.camera_time;
			}
		}
		// copy off target_angles and target_origin
		VectorCopy( cg.camera_origin, target_position );
		VectorCopy( cg.camera_angles, target_angles );
	} else {
		if ( cg.inCameraView ) {
			// we just left camera view
			cg.inCameraView = qfalse;
			cg.lerpCameraTime = cg.predicted_player_state.camera_time;
		}
		// copy off target_angles and target_origin
		VectorCopy( cg.refdefViewAngles, target_angles );
		VectorCopy( cg.refdef.vieworg, target_position );
	}

	if ( cg.lerpCameraTime ) {
		scale = cg.lerpCameraTime / cg.predicted_player_state.camera_time;
		cg.lerpCameraTime -= timedelta;
		if ( cg.lerpCameraTime < 0 )
			cg.lerpCameraTime = 0;
		if ( scale > 1.0f )
			scale = 1.0f;
		scale = 1.0f - scale;
	}

	if ( cg.lerpCameraTime || ( !( cg.predicted_player_state.pm_flags & PMF_CAMERA_VIEW ) ) ) {
		// interpolate the camera
		VectorAdd( cg.currentViewAngles, cg.currentViewDelta, delta_angles );
		AnglesSubtract( target_angles, delta_angles, delta_angles );
		VectorAdd( cg.currentViewDelta, delta_angles, delta_angles );
		if ( cg.lerpCameraTime ) {
			VectorCopy( delta_angles, cg.currentViewDelta );
		} else {
			VectorScale( delta_angles, 1.0f - scale, cg.currentViewDelta );
		}
		VectorSubtract( target_position, cg.currentViewPos, delta_position );

		VectorMA( cg.currentViewAngles, scale, delta_angles, cg.refdefViewAngles );
		VectorMA( cg.currentViewPos, scale, delta_position, cg.refdef.vieworg );

		if ( cg.renderingThirdPerson && !cg.lerpCameraTime && !( cg.predicted_player_state.camera_flags & CF_CAMERA_BULLETCAM ) &&
			( cg.snap->ps.pm_type != PM_NOCLIP ) ) {
			trace_t trace;
			vec3_t  start;
			vec3_t  min, max;
			int     mask;

			if ( ( CG_PointContents( cg.playerHeadPos, -1 ) | CG_PointContents( cg.refdef.vieworg, -1 ) ) & MASK_WATER )
				mask = MASK_CAMERASOLID & ~( CONTENTS_WATER | CONTENTS_SLIME );
			else
				mask = MASK_CAMERASOLID;

			VectorSet( min, -5, -5, -5 );
			VectorSet( max, 5, 5, 5 );
			VectorCopy( cg.playerHeadPos, start );
			start[2] += 16;
			CG_Trace( &trace, cg.playerHeadPos, min, max, start, 0, mask, qfalse, CLIP_ENTITIES | CLIP_BMODELS_ONLY, "ThirdPersonLerpStartTrace" );
			if ( trace.fraction < 1.0f )
				VectorCopy( cg.playerHeadPos, start );

			CG_Trace( &trace, start, min, max, cg.refdef.vieworg, 0, mask, qfalse, CLIP_ENTITIES | CLIP_BMODELS_ONLY, "ThirdPersonLerpTrace" );
			if ( !trace.allsolid ) {
				VectorCopy( trace.endpos, cg.refdef.vieworg );
			}
		}

#if 0
      // if we are in the normal 3rd person camera make sure we are looking at the player
      if ( !cg.lerpCameraTime )
         {
         VectorSubtract( cg.playerHeadPos, cg.refdef.vieworg, delta_position );
         vectoangles( delta_position, cg.refdefViewAngles );
         }
#endif

		if ( cg_cameranosolid->integer ) {
			int mask;
			int frac;

			if ( CG_PointContents( cg.playerHeadPos, -1 ) & MASK_WATER )
				mask = MASK_CAMERASOLID & ~( CONTENTS_WATER | CONTENTS_SLIME );
			else
				mask = MASK_CAMERASOLID;
			frac = scale;
			while ( CG_PointContents( cg.refdef.vieworg, -1 ) & mask ) {
				if ( frac >= 1.0 ) {
					VectorCopy( target_position, cg.refdef.vieworg );
					break;
				}
				VectorMA( cg.refdef.vieworg, 0.1, delta_position, cg.refdef.vieworg );
				frac += 0.1;
			}
		}

		cg.refdefViewAngles[0] = AngleMod( cg.refdefViewAngles[0] );
		cg.refdefViewAngles[1] = AngleMod( cg.refdefViewAngles[1] );
		cg.refdefViewAngles[2] = AngleMod( cg.refdefViewAngles[2] );
	} else {
		// just a normal camera view
		VectorCopy( cg.camera_origin, cg.refdef.vieworg );
		VectorCopy( cg.camera_angles, cg.refdefViewAngles );
		VectorClear( cg.currentViewDelta );
	}

	if ( !cg.lerpCameraTime ) {
		// save off the current position and view
		VectorCopy( cg.refdef.vieworg, cg.currentViewPos );
		VectorCopy( cg.refdefViewAngles, cg.currentViewAngles );
	}
}


/*
====================
CG_CalcFov

Fixed fov at intermissions, otherwise account for fov variable and zooms.
====================
*/
#define	WAVE_AMPLITUDE	1
#define	WAVE_FREQUENCY	0.4

static int CG_CalcFov( void ) {
	float x;
	float phase;
	float v;
	int   contents;
	float fov_x, fov_y;
	int   inwater;

	fov_x = cg.camera_fov;
	x = cg.refdef.height * 4.0 / 3.0 / tan( fov_x / 360 * M_PI );
	if ( cg.refdef.width * 3 > cg.refdef.height * 4 ) {
		fov_x = atan2( cg.refdef.width, x );
		fov_x = fov_x * 360 / M_PI;
	}

	if ( !cg_letterbox->integer && cg.predicted_player_state.stats[STAT_CINEMATIC] ) {
		if ( cg.refdef.width * 9 > cg.refdef.height * 16 ) {
			x = cg.refdef.height * 16.0 / 9.0 / tan( atan2( cg.refdef.height * 16.0 / 9.0, x ) / 1.11f );
			fov_x = atan2( cg.refdef.width, x );
			fov_x = fov_x * 360 / M_PI;
		} else {
			fov_x /= 1.11f;
		}
	}

	x = cg.refdef.width / tan( fov_x / 360 * M_PI );
	fov_y = atan2( cg.refdef.height, x );
	fov_y = fov_y * 360 / M_PI;

	// warp if underwater
	contents = CG_PointContents( cg.refdef.vieworg, -1 );
	if ( contents & ( CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) ) {
		inwater = qtrue;
	} else {
		inwater = qfalse;
	}

	if ( cg.predicted_player_state.pm_flags & PMF_DRUGVIEW ) {
		phase = cg.time / 1000.0 * 0.23 * M_PI * 2;
		v = sin( phase ) * 18;
		if ( cg.refdef.width * 3 > cg.refdef.height * 4 ) {
			fov_x = atan2( cg.refdef.width * tan( atan2( cg.refdef.height * 4.0 / 3.0, x ) + v / 360 * M_PI ), cg.refdef.height * 4.0 / 3.0 );
			fov_x = fov_x * 360 / M_PI;
		} else {
			fov_x += v;
		}
		v = sin( phase * 0.5 ) * -21;
		fov_y += v;
	} else if ( inwater ) {
		phase = cg.time / 1000.0 * WAVE_FREQUENCY * M_PI * 2;
		v = WAVE_AMPLITUDE * sin( phase );
		fov_x += v;
		fov_y -= v;
	}


	// set it
	cg.refdef.fov_x = fov_x;
	cg.refdef.fov_y = fov_y;

	if ( !cg.zoomed ) {
		cg.zoomSensitivity = 1;
	} else {
		cg.zoomSensitivity = cg.refdef.fov_y / 75.0;
	}
	return inwater;
}


/*
===============
CG_CalcViewValues

Sets cg.refdef view values
===============
*/
static int CG_CalcViewValues( void ) {
	playerState_t *ps;
	float          SoundAngles[3];
	float          phase;

	memset( &cg.refdef, 0, sizeof( cg.refdef ) );

	// calculate size of 3D view
	CG_CalcVrect();

	// setup fog and far clipping plane
	cg.refdef.farplane_distance = cg.farplane_distance;
	VectorCopy( cg.farplane_color, cg.refdef.farplane_color );
	cg.refdef.farplane_cull = cg.farplane_cull;
	if ( cg.farplane_pulse ) {
		phase = 0.001f / cg.farplane_pulseFrequency * cg.time;
		cg.refdef.farplane_distance -= ( sin( phase ) * 0.5 + 0.5 ) * cg.farplane_pulse;
	}

	// setup portal sky
	cg.refdef.sky_alpha = cg.sky_alpha;
	cg.refdef.sky_portal = cg.sky_portal;

	ps = &cg.predicted_player_state;

	cg.bobcycle = ( ps->bobCycle & 128 ) >> 7;
	cg.bobfracsin = fabs( sin( ( ps->bobCycle & 127 ) / 127.0 * M_PI ) );
	cg.xyspeed = sqrt( ps->velocity[0] * ps->velocity[0] +
		ps->velocity[1] * ps->velocity[1] );

	VectorCopy( ps->origin, cg.refdef.vieworg );
	VectorCopy( ps->viewangles, cg.refdefViewAngles );

	// add error decay
	if ( cg_errorDecay->value > 0 ) {
		int   t;
		float f;

		t = cg.time - cg.predictedErrorTime;
		f = ( cg_errorDecay->value - t ) / cg_errorDecay->value;
		if ( f > 0 && f < 1 ) {
			VectorMA( cg.refdef.vieworg, f, cg.predictedError, cg.refdef.vieworg );
		} else {
			cg.predictedErrorTime = 0;
		}
	}

	// calculate position of player's head
	cg.refdef.vieworg[2] += cg.predicted_player_state.viewheight;
	// save off the position of the player's head
	VectorCopy( cg.refdef.vieworg, cg.playerHeadPos );

	// Set the aural position of the player
	VectorCopy( cg.playerHeadPos, cg.SoundOrg );

	// Set the aural axis of the player
	VectorCopy( cg.refdefViewAngles, SoundAngles );
	// yaw is purposely inverted because of the miles sound system
	SoundAngles[YAW] = -SoundAngles[YAW];
	AnglesToAxis( SoundAngles, cg.SoundAxis );

	// decide on third person view
	cg.renderingThirdPerson = cg_3rd_person->integer || ( cg.snap->ps.stats[STAT_HEALTH] <= 0 );

	if ( cg.renderingThirdPerson ) {
		// back away from character
		CG_OffsetThirdPersonView();
	} else {
		CG_OffsetFirstPersonView();
		// offset for local bobbing and kicks
		cg.crosshair_offset = 0.0f;
	}

	// interpolate the view as necessary
	CG_InterpolateView();

	// if we are in a camera view, we take our audio cues directly from the camera
	if ( cg.inCameraView ) {
		// Set the aural position to that of the camera
		VectorCopy( cg.refdef.vieworg, cg.SoundOrg );

		// Set the aural axis to the camera's angles
		VectorCopy( cg.refdefViewAngles, SoundAngles );
		// yaw is purposely inverted because of the miles sound system
		SoundAngles[YAW] = -SoundAngles[YAW];
		AnglesToAxis( SoundAngles, cg.SoundAxis );
	}

	// offset the current angles by the damage angles
	VectorSubtract( cg.refdefViewAngles, cg.predicted_player_state.damage_angles, cg.refdefViewAngles );

	// position eye reletive to origin
	AnglesToAxis( cg.refdefViewAngles, cg.refdef.viewaxis );

	if ( cg.hyperspace ) {
		cg.refdef.rdflags |= RDF_NOWORLDMODEL | RDF_HYPERSPACE;
	}

	// field of view
	return CG_CalcFov();
}

//=========================================================================

/*
=================
CG_DrawActiveFrame

Generates and draws a game scene and status information at the given time.
=================
*/
void CG_DrawActiveFrame( int serverTime, stereoFrame_t stereoView, qboolean demoPlayback ) {
	cg.time = serverTime;
	cg.demoPlayback = demoPlayback;

	// if we are only updating the screen as a loading
	// pacifier, don't even try to read snapshots
	if ( cg.infoScreenText[0] != 0 ) {
		return;
	}

	// any looped sounds will be respecified as entities
	// are added to the render list
	cgi.S_ClearLoopingSounds();

	// clear all the render lists
	cgi.R_ClearScene();

	// set up cg.snap and possibly cg.nextSnap
	CG_ProcessSnapshots();

	// if we haven't received any snapshots yet, all
	// we can draw is the information screen
	if ( !cg.snap || ( cg.snap->snapFlags & SNAPFLAG_NOT_ACTIVE ) ) {
		return;
	}

	// this counter will be bumped for every valid scene we generate
	cg.clientFrame++;

	// set cg.frameInterpolation
	if ( cg.nextSnap && r_lerpmodels->integer ) {
		int delta;

		delta = ( cg.nextSnap->serverTime - cg.snap->serverTime );
		if ( delta == 0 ) {
			cg.frameInterpolation = 0;
		} else {
			cg.frameInterpolation = (float)( cg.time - cg.snap->serverTime ) / delta;
		}
	} else {
		cg.frameInterpolation = 0; // actually, it should never be used, because
								   // no entities should be marked as interpolating
	}

#ifdef ALICE_VITA
	// Snapshot membership is final now. Poses are still interpolated below.
	extern void CG_EffectSolidList( int enable );
	CG_EffectSolidList( 1 );
#endif
	// update cg.predicted_player_state
	CG_PredictPlayerState();

	// build cg.refdef
	CG_CalcViewValues();
#ifdef ALICE_VITA
	extern void R_VitaBeginWorld( const refdef_t *, const byte * );
	if ( !cg.hyperspace && stereoView == STEREO_CENTER )
		R_VitaBeginWorld( &cg.refdef, cg.snap->areamask );
#endif

	// build the render lists
	if ( !cg.hyperspace ) {
		CG_AddPacketEntities(); // after calcViewValues, so predicted player state is correct
		CG_AddMarks();
	}

	// finish up the rest of the refdef
#if 0
	if ( cg.testModelEntity.hModel )
      {
		CG_AddTestModel();
	   }
#endif

	cg.refdef.time = cg.time;
	memcpy( cg.refdef.areamask, cg.snap->areamask, sizeof( cg.refdef.areamask ) );
	memcpy( cg.refdef.sky_axis, cg.sky_axis, sizeof( cg.sky_axis ) );
	VectorCopy( cg.sky_origin, cg.refdef.sky_origin );

	// update audio positions
	cgi.S_Respatialize( cg.snap->ps.clientNum, cg.SoundOrg, cg.SoundAxis );

	// make sure the lagometerSample and frame timing isn't done twice when in stereo
	if ( stereoView != STEREO_RIGHT ) {
		cg.frametime = cg.time - cg.oldTime;
		if ( cg.frametime < 0 ) {
			cg.frametime = 0;
		}
		cg.oldTime = cg.time;
	}

	CG_UpdateTestEmitter();

	if ( !cg_hidetempmodels->integer )
		CG_AddTempModels();

	CG_AddBeams();
#ifdef ALICE_VITA
	CG_EffectSolidList( 0 );
#endif

	// actually issue the rendering calls
	CG_DrawActive( stereoView );
#ifdef ALICE_VITA
	// An overlay can skip the world draw entirely.
	extern int RB_VitaFinishWorld( void );
	RB_VitaFinishWorld();
#endif

	if ( cg_stats->integer ) {
		cgi.Printf( "cg.clientFrame:%i\n", cg.clientFrame );
	}
}
