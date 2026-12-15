//-----------------------------------------------------------------------------
//
// Copyright (C) 1998 by Ritual Entertainment, Inc.
// All rights reserved.
//
// DESCRIPTION:
// Player combat system and combat utility functions
//

#include "spawners.h"
#include "player.h"
#include "weapon.h"
#include "weaputils.h"
#include "jacks.h"
#include "worldspawn.h"
#include "actor.h"

static Entity *FindClosestEntityInRadius( Vector origin, Vector forward, float fov, float maxdist ) {
	float    dist, dot;
	float    fovdot = cos( fov * 0.5 * M_PI / 180.0 );
	Entity  *ent;
	Entity  *bestent = NULL;
	int      bestdist = 999999;
	qboolean valid_entity;

	// Find closest enemy in radius
	ent = findradius( NULL, origin, maxdist );

	while ( ent ) {
		valid_entity = qfalse;

		if ( ent->flags & FL_AUTOAIM ) {
			valid_entity = qtrue;
		} else if ( ent->isSubclassOf( Actor ) && !ent->deadflag ) {
			Actor *actor = (Actor *)ent;

			if ( actor->actortype == IS_ENEMY && actor->CanTarget() && !actor->bindmaster && actor->edict->s.parent == ENTITYNUM_NONE )
				valid_entity = qtrue;
		}

		if ( valid_entity ) {
			// Check to see if the enemy is closest to us
			Vector delta = ( ent->centroid ) - origin;

			dist = delta.length();

			if ( dist < bestdist ) {
				delta.normalize();

				// It's close, now check to see if it's in our FOV.
				dot = DotProduct( forward, delta );

				if ( dot > fovdot ) {
					trace_t trace;
					// Do a trace to see if we can get to it
					trace = G_Trace( origin,
						vec_zero,
						vec_zero,
						ent->centroid,
						NULL,
						MASK_OPAQUE,
						qfalse,
						"FindClosestEntityInRadius" );

					if ( ( trace.ent && trace.entityNum == ent->entnum ) || ( trace.fraction == 1 ) ) {
						// dir = delta;
						bestent = ent;
						bestdist = dist;
					}
				}
			}
		}
		ent = findradius( ent, origin, maxdist );
	}
	return bestent;
}

Entity *Player::FindEnemyInFOVFromTagWithOffset( float fov, float maxdist, str tagname, Vector offset ) {
	vec3_t        mat[3];
	orientation_t tag_or;

	GetTagPositionAndOrientation( gi.Tag_NumForName( edict->s.modelindex, tagname ), &tag_or );

	AnglesToAxis( torsoAngles, mat );

	//G_DebugLine( tag_or.origin + offset, tag_or.origin + offset + Vector( mat[0] ) * 100, 1,1,1,1 );

	return FindClosestEntityInRadius( tag_or.origin + offset, mat[0], fov, maxdist );
}

//====================
//FindEnemyInFOV
//Returns entity if an enemy is in the player's FOV
//====================
Entity *Player::FindEnemyInFOV( float fov, float maxdist ) {
	vec3_t mat[3];

	AnglesToAxis( headAngles, mat );
	return FindClosestEntityInRadius( this->centroid, mat[0], fov, maxdist );
}

Sentient *Player::BuildTargetList( Vector origin, Vector forward, float fov, float maxdist, qboolean ascending ) {
	float     dot;
	float     fovdot = cos( fov * 0.5 * M_PI / 180.0 );
	Entity   *ent;
	Sentient *list = NULL;

	// Find closest enemy in radius
	ent = findradius( NULL, origin, maxdist );

	while ( ent ) {
		if ( ent->isSubclassOf( Actor ) && !ent->deadflag ) {
			Actor *actor = (Actor *)ent;

			if ( actor->actortype == IS_ENEMY && actor->CanTarget() && !ent->bindmaster ) {
				Vector delta = ( ent->centroid ) - origin;

				delta *= 1.0f / delta.length();
				dot = DotProduct( forward, delta );

				if ( dot > fovdot ) {
					float   value = 1.0f - dot;
					bool clear;
#ifdef ALICE_VITA
					if ( sv_traceinfo->integer <= 1 && !sv_drawtrace->integer ) {
						clear = gi.ClearLine( origin, ent->centroid, edict->s.number, MASK_OPAQUE ) == qtrue;
						++sv_numtraces;
					} else
#endif
					{
						trace_t trace = G_Trace( origin, vec_zero, vec_zero, ent->centroid, this, MASK_OPAQUE, qfalse, "FindClosestEnemyInRadius" );
						clear = trace.fraction == 1;
					}

					if ( clear ) {
						Sentient *target = (Sentient *)ent;
						Sentient *prev = NULL;
						Sentient *node = list;

						target->target_value = value;
						if ( ascending ) {
							while ( node ) {
								if ( node->target_value < value )
									break;
								prev = node;
								node = node->next_target;
							}
						} else {
							while ( node ) {
								if ( node->target_value > value )
									break;
								prev = node;
								node = node->next_target;
							}
						}

						if ( prev ) {
							target->next_target = prev->next_target;
							prev->next_target = target;
						} else {
							target->next_target = list;
							list = target;
						}
					}
				}
			}
		}
		ent = findradius( ent, origin, maxdist );
	}
	return list;
}

//====================
//AdjustAnglesForAttack
//Adjust the player angles toward an enemy if they are attacking it
//====================
void Player::AdjustAnglesForAttack( void ) {
	/*
   Vector dir;
   Vector newAngles;
   Vector moveToAngles;

   if ( FindEnemyInFOV( 180, 1000 ) )
      {
      G_DrawCoordSystem( origin, dir,dir,dir,100 );

      if ( buttons & ( BUTTON_ATTACKRIGHT|BUTTON_ATTACKLEFT ) )
         {
         // Adjust for a percentage of the total
         float deltayaw = AngleSubtract( dir.toYaw(), v_angle[YAW] );

         if ( fabs( deltayaw ) > 5 )
            {
            v_angle[YAW] += deltayaw * 0.1f;
     		   client->ps.delta_angles[YAW] += ANGLE2SHORT( deltayaw * 0.1f );
            }
         }
      }
      */
}

//====================
//ActivateNewWeapon
//====================
void Player::ActivateNewWeapon( Event *ev ) {
	// Change the weapon to the currently active weapon as specified by useWeapon
	ChangeWeapon( newActiveWeapon.weapon, WEAPON_RIGHT );

	// Check for water and ammo
	UpdateWeapons();

	// Clear out the newActiveWeapon
	ClearNewActiveWeapon();

	// Clear out the holstered weapons
	holsteredWeapons[WEAPON_RIGHT] = NULL;

	// let the player know that our weapons are not holstered
	WeaponsNotHolstered();
}

//====================
//DeactivateWeapon
//====================
void Player::DeactivateWeapon( Event *ev ) {
	// Deactivate the weapon
	Sentient::DeactivateWeapon( WEAPON_RIGHT );
	if ( GetActiveWeapon( WEAPON_RIGHT ) ) {
		WeaponsHolstered();
	}
}

//====================
//PutawayWeapon
//====================
void Player::PutawayWeapon( Event *ev ) {
	Weapon      *weapon;
	weaponhand_t hand;
	str          side;

	side = ev->GetString( 1 );

	hand = WeaponHandNameToNum( side );

	if ( hand == WEAPON_ERROR )
		return;

	weapon = GetActiveWeapon( hand );

	if ( weapon && weapon->isSubclassOf( Weapon ) ) {
		weapon->RandomAnimate( "putaway" );
	}
}

//====================
//useWeapon
//====================
void Player::useWeapon( const char *weaponname, weaponhand_t hand ) {
	Weapon *weapon;
	Weapon *activeWeapon;

	activeWeapon = GetActiveWeapon( WEAPON_RIGHT );
	weapon = (Weapon *)FindItem( weaponname );

	if ( mock_turtle_shell && weapon_to_restore && waterlevel ) {
		if ( Q_stricmp( weaponname, "knife" ) ) {
			return;
		}

		if ( activeWeapon ) {
			if ( !Q_stricmp( activeWeapon->getName().c_str(), "knife" ) ) {
				return;
			}
		}
	}

	if ( activeWeapon && !Q_stricmp( activeWeapon->getName().c_str(), weaponname ) ) {
		return;
	}

	// Check to see if player has the weapon
	if ( !weapon || !weapon->isSubclassOf( Weapon ) ) {
		warning( "Player::useWeapon", "Player does not have weapon %s", weaponname );
		return;
	}

	useWeapon( weapon, hand );
}

void Player::IceWandAttackEvent( Event *ev ) {
	Vector  start;
	Vector  end;
	Vector  forward;
	Weapon *weapon;
	trace_t trace;

	if ( mana <= 0 ) {
		return;
	}

	weapon = GetActiveWeapon( WEAPON_RIGHT );
	if ( !weapon ) {
		return;
	}

	BroadcastSound( SOUND_RADIUS );

	if ( ( waterlevel > 1 ) && !( watertype & CONTENTS_LAVA ) ) {
		Animate *ball;
		Event   *event;

		mana = 0;
		ball = new Animate;
		ball->attach( entnum, gi.Tag_NumForName( edict->s.modelindex, "origin" ), qfalse, vec_zero );
		ball->setModel( "fx_iceball.tik" );
		ball->setOrigin( origin );

		event = new Event( EV_Anim );
		event->AddString( "up" );
		ball->PostEvent( event, level.fixedframetime * 2 );
		event = new Event( EV_Anim );
		event->AddString( "down" );
		ball->PostEvent( event, 6.5f );
		event = new Event( EV_Anim );
		event->AddString( "down" );
		ball->PostEvent( event, 8.0f );
		ball->PostEvent( EV_Remove, 11.0f );
		ball->PostEvent( EV_Detach, 0.6f );

		event = new Event( EV_Actor_Freeze );
		event->AddInteger( 1 );
		PostEvent( event, 0.65f );
		event = new Event( EV_Actor_Freeze );
		event->AddInteger( 0 );
		PostEvent( event, 7.5f );
	}

	if ( ev->NumArgs() > 0 ) {
		v_angle.AngleVectors( &forward );
		if ( forward.z < 0 ) {
			forward.z = 0;
			forward.normalize();
		}

		start = weapon->origin + forward * 64;
		end = start - Vector( 0, 0, 96 );

		trace = G_Trace( centroid, Vector( -8, -8, -8 ), Vector( 8, 8, 8 ), start, this, MASK_SHOT, qfalse, "IceWallAttack" );
		if ( trace.fraction == 1.0f ) {
			trace = G_Trace( start, Vector( -8, -8, -8 ), Vector( 8, 8, 8 ), end, this, MASK_SHOT, qfalse, "IceWallAttack" );
			if ( trace.fraction < 1.0f ) {
				SafeSpawn icewall;

				icewall.ModelName( "fx_icewall.tik" );
				icewall.SetSpawnAngles( angles );
				icewall.SetSpawnPoint( trace.endpos );
				if ( icewall.CheckSpawnPoint() ) {
					icewall.DoSpawn( NULL );
					weapon->UseAmmo( weapon->ammorequired[FIRE_ALTERNATE], FIRE_ALTERNATE );
				}
			}
		}
	} else {
		weapon->GetMuzzlePosition( &start, &forward );
		end = start + forward * 400;

		trace = G_Trace( centroid, Vector( -15, -15, -15 ), Vector( 15, 15, 15 ), start, this, MASK_SHOT, qfalse, "IceWandAttack" );
		if ( trace.fraction < 1.0f ) {
			start = trace.endpos;
		}

		trace = G_Trace( start, Vector( -15, -15, -15 ), Vector( 15, 15, 15 ), end, this, MASK_SHOT, qfalse, "IceWandAttack" );
		if ( trace.ent ) {
			Entity *ent;

			ent = trace.ent->entity;
			if ( ent && ent->takedamage ) {
				ent->Damage( NULL, this, ( 1.0 - trace.fraction ) * 5.0, trace.endpos, forward, trace.plane.normal, 5, 0, MOD_ICEWAND );
			}

			ent = G_GetEntity( trace.entityNum );
			if ( ent ) {
				if ( ( ent == world ) || !ent->takedamage || !ent->health ) {
					weapon->Sound( "impact_world", CHAN_AUTO );
				} else {
					weapon->Sound( "impact_flesh", CHAN_AUTO );
				}
			}
		}
	}
}

void Player::DeadTimeWatch( Event *ev ) {
	Weapon *weapon = GetActiveWeapon( WEAPON_RIGHT );

	if ( !level.cinematic && weapon ) {
		Event *ev1;

		weapon->throwWeapon();
		ev1 = new Event( EV_Player_DeadTime );
		ev1->AddFloat( 20 );
		ProcessEvent( ev1 );
	}
}

void Player::useWeapon( Weapon *weapon, weaponhand_t hand ) {
	Weapon *activeWeapon;

	if ( !weapon ) {
		warning( "Player::useWeapon", "Null weapon used.\n" );
		return;
	}

	// Check to see if we are already in the process of using a new weapon.
	if ( newActiveWeapon.weapon ) {
		return;
	}

	activeWeapon = GetActiveWeapon( WEAPON_RIGHT );
	if ( activeWeapon ) {
		if ( activeWeapon == weapon ) {
			return;
		}
		activeWeapon->PutAway();
	}

	// Set the newActiveWeapon as the weapon specified, the state machine will play the appropriate animation and
	// trigger when to attach it to the player model.
	newActiveWeapon.weapon = weapon;
}

void Player::MalletAttackEvent( Event *ev ) {
	Vector  end;
	Vector  forward;
	Vector  pos;
	Weapon *weapon;

	weapon = GetActiveWeapon( WEAPON_RIGHT );
	if ( weapon ) {
		v_angle.AngleVectors( &forward );
		end = weapon->origin + forward * 50;

		if ( !MeleeAttack( weapon->origin, end, 24, this, MOD_ELECTRIC, 15, 0, 24, 100, qtrue ) ) {
			trace_t trace;
			Entity *ent;

			trace = G_Trace( weapon->origin, Vector( -8, -8, -8 ), Vector( 8, 8, 8 ), end, this, MASK_SHOT, qfalse, "malletattack" );
			ent = G_GetEntity( trace.entityNum );
			if ( ent && ( ( ent == world ) || !ent->takedamage || !ent->health ) ) {
				Animate      *fx;
				orientation_t tag_or;
				vec3_t        angs;

				fx = new Animate;
				fx->setModel( "fx_sparkhit.tik" );
				GetTagPositionAndOrientation( gi.Tag_NumForName( edict->s.modelindex, "tag_weapon" ), &tag_or );
				vectoangles( trace.plane.normal, angs );
				fx->setAngles( angs );

				v_angle.AngleVectors( &forward );
				forward = Vector( tag_or.origin ) - forward * 60;
				pos = tag_or.origin;

				trace = G_Trace( weapon->origin, vec_zero, vec_zero, pos, this, MASK_SHOT, qfalse, "SparkIntercept" );
				fx->setOrigin( trace.endpos );
				fx->PostEvent( EV_Remove, 0.1f );

				weapon->Sound( "impact_world", CHAN_AUTO );
				BroadcastSound( SOUND_RADIUS );
			}
		} else {
			weapon->Sound( "impact_flesh", CHAN_AUTO );
			BroadcastSound( SOUND_RADIUS );
		}
	}
}

void Player::KnifeAttackEvent( Event *ev ) {
	Vector  end;
	Vector  forward;
	Vector  pos;
	Weapon *weapon;

	weapon = GetActiveWeapon( WEAPON_RIGHT );
	if ( weapon ) {
		v_angle.AngleVectors( &forward );
		end = weapon->origin + forward * 40;

		if ( !MeleeAttack( weapon->origin, end, 25, this, MOD_KNIFE, 15, 0, 24, 0, qtrue ) ) {
			trace_t trace;
			Entity *ent;

			trace = G_Trace( weapon->origin, Vector( -8, -8, -8 ), Vector( 8, 8, 8 ), end, this, MASK_SHOT, qfalse, "KnifeAttack" );
			ent = G_GetEntity( trace.entityNum );
			if ( ent && ( ( ent == world ) || !ent->takedamage || !ent->health ) ) {
				Animate      *fx;
				orientation_t tag_or;
				vec3_t        angs;

				fx = new Animate;
				fx->setModel( "fx_sparkhit.tik" );
				GetTagPositionAndOrientation( gi.Tag_NumForName( edict->s.modelindex, "tag_weapon" ), &tag_or );
				vectoangles( trace.plane.normal, angs );
				fx->setAngles( angs );

				v_angle.AngleVectors( &forward );
				forward = Vector( tag_or.origin ) - forward * 60;
				pos = tag_or.origin;

				trace = G_Trace( weapon->origin, vec_zero, vec_zero, pos, this, MASK_SHOT, qfalse, "SparkIntercept" );
				fx->setOrigin( trace.endpos );
				fx->PostEvent( EV_Remove, 0.1f );

				weapon->Sound( "impact_world", CHAN_AUTO );
				BroadcastSound( SOUND_RADIUS );
			}
		} else {
			weapon->Sound( "impact_flesh", CHAN_AUTO );
			BroadcastSound( SOUND_RADIUS );
		}
	}
}

void Player::JacksAttackEvent( Event *ev ) {
	Vector        forward;
	Weapon       *weapon;
	orientation_t tag_or;
	Jacks        *jacks;
	trace_t       trace;

	weapon = GetActiveWeapon( WEAPON_RIGHT );
	if ( weapon && ( !( mana < weapon->ammorequired[FIRE_PRIMARY] ) ) ) {
		if ( !( level.time < weapon->next_noise_time ) ) {
			weapon->next_noise_time = level.time + 5.0;

			GetTagPositionAndOrientation( gi.Tag_NumForName( edict->s.modelindex, "tag_weapon" ), &tag_or );

			jacks = new Jacks;
			jacks->setModel( weapon->projectileModel[FIRE_PRIMARY].c_str() );
			jacks->gravity = 0.6f;
			jacks->flags |= FL_FLY;
			jacks->setMoveType( MOVETYPE_BOUNCETOUCH );
			jacks->CancelEventsOfType( EV_ProcessInitCommands );
			jacks->ProcessInitCommands( jacks->edict->s.modelindex );
			jacks->owner = entnum;
			jacks->edict->ownerNum = entnum;
			if ( right_arm_target ) {
				jacks->enemy = right_arm_target;
			} else {
				v_angle.AngleVectors( &forward );
				trace = G_Trace( EyePosition(), vec_zero, vec_zero, EyePosition() + forward * 640, this, MASK_PLAYERSOLID, qfalse, "player:jacksattack" );
				jump_reticule->setOrigin( trace.endpos );
				jacks->enemy = jump_reticule;
			}

			jacks->setSolidType( SOLID_BBOX );
			jacks->edict->clipmask = MASK_SHOT;
			jacks->setSize( jacks->mins, jacks->maxs );

			trace = G_Trace( centroid, jacks->mins, jacks->maxs, Vector( tag_or.origin ), this, MASK_SHOT, qfalse, "player:jacksattack" );
			jacks->setOrigin( trace.endpos );
			jacks->origin.copyTo( jacks->edict->s.origin2 );

			v_angle.AngleVectors( &forward );
			jacks->velocity = forward * 200;
			jacks->velocity.z += 250;
			jacks->avelocity = Vector( 0, 400, 0 );

			jacks->RandomAnimate( "idle", EV_StopAnimating );
			jacks->PostEvent( new Event( EV_Child_Spawn ), 0.1f );

			BroadcastSound( SOUND_RADIUS );
			weapon->UseAmmo( weapon->ammorequired[FIRE_PRIMARY], FIRE_PRIMARY );
			weapon->firemodeindex = FIRE_PRIMARY;
			weapon->throwWeapon();
		}
	}
}

void Player::JacksSecondaryAttackEvent( Event *ev ) {
	Vector        forward;
	Weapon       *weapon;
	orientation_t tag_or;
	Jacks        *jacks;
	trace_t       trace;
	int           i;

	weapon = GetActiveWeapon( WEAPON_RIGHT );
	if ( weapon && ( !( mana < weapon->ammorequired[FIRE_ALTERNATE] ) ) ) {
		GetTagPositionAndOrientation( gi.Tag_NumForName( edict->s.modelindex, "tag_weapon" ), &tag_or );

		for ( i = 0; i < 16; i++ ) {
			jacks = new Jacks;
			if ( !i ) {
				jacks->setModel( weapon->projectileModel[FIRE_PRIMARY].c_str() );
			} else {
				jacks->setModel( weapon->projectileModel[FIRE_ALTERNATE].c_str() );
			}

			jacks->flags |= FL_FLY;
			jacks->setMoveType( MOVETYPE_BOUNCETOUCH );
			jacks->setScale( 0.5f );
			jacks->CancelEventsOfType( EV_ProcessInitCommands );
			jacks->ProcessInitCommands( jacks->edict->s.modelindex );
			jacks->owner = entnum;
			jacks->edict->ownerNum = entnum;
			if ( right_arm_target ) {
				jacks->enemy = right_arm_target;
			} else {
				jacks->enemy = NULL;
			}

			jacks->setSolidType( SOLID_BBOX );
			jacks->edict->clipmask = MASK_SHOT;
			jacks->setSize( jacks->mins, jacks->maxs );

			trace = G_Trace( centroid, jacks->mins, jacks->maxs, Vector( tag_or.origin ), this, MASK_SHOT, qfalse, "player:jacksattack2" );
			jacks->setOrigin( trace.endpos );
			jacks->origin.copyTo( jacks->edict->s.origin2 );

			v_angle.AngleVectors( &forward );
			jacks->velocity = forward;

			jacks->RandomAnimate( "idle", EV_StopAnimating );
			jacks->PostEvent( EV_Jacks_MoveToTrace, 0.1f );
		}

		BroadcastSound( SOUND_RADIUS );
		weapon->UseAmmo( weapon->ammorequired[FIRE_ALTERNATE], FIRE_ALTERNATE );
		weapon->firemodeindex = FIRE_ALTERNATE;
		weapon->throwWeapon();
	}
}

//====================
//SwipeOn
//====================
void Player::SwipeOn( Event *ev ) {
	Weapon      *weapon;
	weaponhand_t hand;

	hand = WeaponHandNameToNum( ev->GetString( 1 ) );

	if ( hand == WEAPON_ERROR )
		return;

	weapon = GetActiveWeapon( hand );
	if ( weapon ) {
		weapon->RandomAnimate( "swipeon", NULL );
	}
}

//====================
//SwipeOff
//====================
void Player::SwipeOff( Event *ev ) {
	Weapon      *weapon;
	weaponhand_t hand;

	hand = WeaponHandNameToNum( ev->GetString( 1 ) );

	if ( hand == WEAPON_ERROR )
		return;

	weapon = GetActiveWeapon( hand );
	if ( weapon ) {
		weapon->RandomAnimate( "swipeoff", NULL );
	}
}

//====================
//ActivateShield
//====================
void Player::ActivateShield( Event *ev ) {
	shield_active = qtrue;
}

//====================
//DeactivateShield
//====================
void Player::DeactivateShield( Event *ev ) {
	shield_active = qfalse;
}

//====================
//ShieldActive
//====================
qboolean Player::ShieldActive( void ) {
	return shield_active;
}
