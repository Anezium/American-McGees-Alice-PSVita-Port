//-----------------------------------------------------------------------------
//
// Copyright (C) 1998 by Ritual Entertainment, Inc.
// All rights reserved.
//
// DESCRIPTION:
// General Weapon Utility Functions
//

#include "weaputils.h"
#include "sentient.h"
#include "actor.h"
#include "decals.h"
#include "weapon.h"
#include "player.h"
#include "worldspawn.h"
#include "beam.h"
#include "game.h"
#include "debuglines.h"
#include "g_spawn.h"
#include "misc.h"
qboolean MeleeAttack( Vector pos, Vector end, float damage, Entity *attacker, meansOfDeath_t means_of_death, float attack_width, float attack_min_height, float attack_max_height, float knockback, qboolean hit_dead, Container<Entity *> *victimlist ) {
	trace_t             trace;
	Entity             *victim;
	Vector              dir;
	float               world_dist;
	Vector              new_pos;
	Entity             *skip_ent;
	qboolean            hit_something = qfalse;
	Vector              mins;
	Vector              maxs;
	Container<Entity *> potential_victimlist;
	int                 i;
	int                 num_traces;


	/* if ( attack_width == 0 )
		attack_width = 15;
	if ( attack_min_height == 0 )
		attack_min_height = -15;
	if ( attack_max_height == 0 )
		attack_max_height = 15; */

	// See how far the world is away

	dir = end - pos;
	world_dist = dir.length();

	new_pos = pos;

	skip_ent = attacker;

	num_traces = 0;

	while ( new_pos != end ) {
		trace = G_Trace( pos, vec_zero, vec_zero, end, skip_ent, MASK_SOLID, qfalse, "MeleeAttack - World test" );

		num_traces++;

		if ( trace.fraction < 1 ) {
			if ( ( trace.entityNum == ENTITYNUM_WORLD ) || ( trace.ent && trace.ent->entity && !trace.ent->entity->takedamage ) ) {
				dir = trace.endpos - pos;
				world_dist = dir.length();
				break;
			} else {
				// Make sure we don't go backwards any in our trace
				if ( Vector( new_pos - pos ).length() + 0.001 >= Vector( trace.endpos - pos ).length() )
					break;

				if ( num_traces > 10 ) {
					// We have done too many traces, stop here
					dir = trace.endpos - pos;
					world_dist = dir.length();
					break;
				}

				new_pos = trace.endpos;

				if ( trace.ent )
					skip_ent = trace.ent->entity;
			}
		} else {
			break;
		}
	}

	// Find things hit

	dir = end - pos;
	dir.normalize();
	end = pos + dir * world_dist;

	victim = NULL;

	mins = Vector( -attack_width, -attack_width, attack_min_height );
	maxs = Vector( attack_width, attack_width, attack_max_height );

	G_TraceEntities( pos, mins, maxs, end, &potential_victimlist, MASK_MELEE );

	for ( i = 1; i <= potential_victimlist.NumObjects(); i++ ) {
		victim = potential_victimlist.ObjectAt( i );

		if ( !strcmp( victim->getClassname(), "BoundingBox" ) )
			victim = ( (BoundingBox *)victim )->owner;

		if ( victim && victim->takedamage && victim != attacker ) {
			dir = end - pos;
			dir.normalize();

			if ( dir == vec_zero ) {
				dir = victim->centroid - pos;
				dir.normalize();
			}

			if ( victim->isSubclassOf( Sentient ) && victim->health > 0 )
				hit_something = qtrue;


			if ( victim->health > 0 || hit_dead ) {
				if ( victimlist && victim->isSubclassOf( Sentient ) && victim->health > 0 )
					victimlist->AddObject( victim );

				victim->Damage( attacker, attacker, damage, pos, dir, vec_zero, knockback, 0, means_of_death );
			}
		}
	}

	return hit_something;
}


Event EV_Projectile_Speed
	(
	"speed",
	EV_DEFAULT,
	"f",
	"projectileSpeed",
	"set the speed of the projectile"
	);

Event EV_Projectile_MinSpeed
	(
	"minspeed",
	EV_DEFAULT,
	"f",
	"minspeed",
	"set the minimum speed of the projectile (this is for charge up weapons)"
	);

Event EV_Projectile_ChargeSpeed
	(
	"chargespeed",
	EV_DEFAULT,
	NULL,
	NULL,
	"set the projectile's speed to be determined by the charge time"
	);

Event EV_Projectile_Damage
	(
	"hitdamage",
	EV_DEFAULT,
	"f",
	"projectileHitDamage",
	"set the damage a projectile does when it hits something"
	);

Event EV_Projectile_Life
	(
	"life",
	EV_DEFAULT,
	"f",
	"projectileLife",
	"set the life of the projectile"
	);

Event EV_Projectile_MinLife
	(
	"minlife",
	EV_DEFAULT,
	"f",
	"minProjectileLife",
	"set the minimum life of the projectile (this is for charge up weapons)"
	);

Event EV_Projectile_ChargeLife
	(
	"chargelife",
	EV_DEFAULT,
	NULL,
	NULL,
	"set the projectile's life to be determined by the charge time"
	);

Event EV_Projectile_Knockback
	(
	"knockback",
	EV_DEFAULT,
	"f",
	"projectileKnockback",
	"set the knockback of the projectile when it hits something"
	);

Event EV_Projectile_DLight
	(
	"dlight",
	EV_DEFAULT,
	"ffff",
	"red green blue intensity",
	"set the color and intensity of the dynamic light on the projectile"
	);

Event EV_Projectile_Avelocity
	(
	"avelocity",
	EV_DEFAULT,
	"SFSFSF",
	"[random|crandom] yaw [random|crandom] pitch [random|crandom] roll",
	"set the angular velocity of the projectile"
	);

Event EV_Projectile_MeansOfDeath
	(
	"meansofdeath",
	EV_DEFAULT,
	"s",
	"meansOfDeath",
	"set the meansOfDeath of the projectile"
	);

Event EV_Projectile_BeamCommand
	(
	"beam",
	EV_DEFAULT,
	"sSSSSSS",
	"command arg1 arg2 arg3 arg4 arg5 arg6",
	"send a command to the beam of this projectile"
	);

Event EV_Projectile_UpdateBeam
	(
	"updatebeam",
	EV_DEFAULT,
	NULL,
	NULL,
	"Update the attached beam"
	);

Event EV_Projectile_BounceTouch
	(
	"bouncetouch",
	EV_DEFAULT,
	NULL,
	NULL,
	"Make the projectile bounce when it hits a non-damageable solid"
	);

Event EV_Projectile_BounceSound
	(
	"bouncesound",
	EV_DEFAULT,
	NULL,
	NULL,
	"Set the name of the sound that is played when the projectile bounces"
	);

Event EV_Projectile_Explode
	(
	"explode",
	EV_DEFAULT,
	NULL,
	NULL,
	"Make the projectile explode"
	);

Event EV_Projectile_ImpactMarkShader
	(
	"impactmarkshader",
	EV_DEFAULT,
	"s",
	"shader",
	"Set the impact mark of the shader"
	);

Event EV_Projectile_ImpactMarkRadius
	(
	"impactmarkradius",
	EV_DEFAULT,
	"f",
	"radius",
	"Set the radius of the impact mark"
	);

Event EV_Projectile_ImpactMarkOrientation
	(
	"impactmarkorientation",
	EV_DEFAULT,
	"f",
	"degrees",
	"Set the orientation of the impact mark"
	);

Event EV_Projectile_SetExplosionModel
	(
	"explosionmodel",
	EV_DEFAULT,
	"s",
	"modelname",
	"Set the modelname of the explosion to be spawned"
	);

Event EV_Projectile_SetAddVelocity
	(
	"addvelocity",
	EV_DEFAULT,
	"fff",
	"velocity_x velocity_y velocity_z",
	"Set a velocity to be added to the projectile when it is created"
	);

Event EV_Projectile_AddOwnerVelocity
	(
	"addownervelocity",
	EV_DEFAULT,
	"b",
	"bool",
	"Set whether or not the owner's velocity is added to the projectile's velocity"
	);

Event EV_Projectile_HeatSeek
	(
	"heatseek",
	EV_DEFAULT,
	NULL,
	NULL,
	"Make the projectile heat seek"
	);

Event EV_Projectile_Drunk
	(
	"drunk",
	EV_DEFAULT,
	NULL,
	NULL,
	"Make the projectile drunk"
	);

Event EV_Projectile_Prethink
	(
	"prethink",
	EV_DEFAULT,
	NULL,
	NULL,
	"Make the projectile think to update it's velocity"
	);

Event EV_Projectile_SetCanHitOwner
	(
	"canhitowner",
	EV_DEFAULT,
	NULL,
	NULL,
	"Make the projectile be able to hit its owner"
	);

Event EV_Projectile_ClearOwner
	(
	"clearowner",
	EV_DEFAULT,
	NULL,
	NULL,
	"Make the projectile be able to hit its owner now"
	);

Event EV_Projectile_RemoveWhenStopped
	(
	"removewhenstopped",
	EV_DEFAULT,
	NULL,
	NULL,
	"Make the projectile get removed when it stops"
	);

Event EV_Projectile_Fragment
	(
	"dofragment",
	EV_DEFAULT,
	NULL,
	NULL,
	"Make the projectile spawn its fragments"
	);

Event EV_Projectile_SetFragmenting
	(
	"fragment",
	EV_DEFAULT,
	"sff",
	"model time_until_fragment number_of_pieces",
	"Set the projectile to spawn additional fragment pieces at a certain time"
	);

Event EV_Projectile_Seek
	(
	"seek",
	EV_DEFAULT,
	NULL,
	NULL,
	"Not for use in script or TIKI"
	);

Event EV_Projectile_SetSeeker
	(
	"seeker",
	EV_DEFAULT,
	"f",
	"max_turnspeed",
	"Make the projectile seek out its owners current enemy"
	);

Event EV_Projectile_SetBounceAlways
	(
	"bouncealways",
	EV_DEFAULT,
	NULL,
	NULL,
	"make the projectile bounce off all objects"
	);

Event EV_Projectile_DamageOverTime
	(
	"damageovertime",
	EV_DEFAULT,
	"ii",
	"frames frequency",
	"make the damage specified occur for X frames every Y frames"
	);

Event EV_Explosion_Radius
	(
	"radius",
	EV_DEFAULT,
	"f",
	"projectileRadius",
	"set the radius for the explosion"
	);

Event EV_Explosion_ConstantDamage
	(
	"constantdamage",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the explosion do constant damage over the radius"
	);

Event EV_Explosion_DamageEveryFrame
	(
	"damageeveryframe",
	EV_DEFAULT,
	NULL,
	NULL,
	"Makes the explosion damage every frame"
	);

Event EV_Explosion_DamageAgain
	(
	"damageagain",
	EV_DEFAULT,
	NULL,
	NULL,
	"This event is generated each frame if explosion is set to damage each frame"
	);

Event EV_Explosion_Flash
	(
	"flash",
	EV_DEFAULT,
	"fffff",
	"time r g b radius",
	"Flash player screens"
	);

CLASS_DECLARATION( Animate, Projectile, "projectile" ) {
	{ &EV_Touch, &Projectile::Touch },
	{ &EV_Projectile_Speed, &Projectile::SetSpeed },
	{ &EV_Projectile_MinSpeed, &Projectile::SetMinSpeed },
	{ &EV_Projectile_ChargeSpeed, &Projectile::SetChargeSpeed },
	{ &EV_Projectile_Damage, &Projectile::SetDamage },
	{ &EV_Projectile_Life, &Projectile::SetLife },
	{ &EV_Projectile_MinLife, &Projectile::SetMinLife },
	{ &EV_Projectile_ChargeLife, &Projectile::SetChargeLife },
	{ &EV_Projectile_Knockback, &Projectile::SetKnockback },
	{ &EV_Projectile_DLight, &Projectile::SetDLight },
	{ &EV_Projectile_Avelocity, &Projectile::SetAvelocity },
	{ &EV_Projectile_MeansOfDeath, &Projectile::SetMeansOfDeath },
	{ &EV_Projectile_BounceTouch, &Projectile::SetBounceTouch },
	{ &EV_Projectile_BounceSound, &Projectile::SetBounceSound },
	{ &EV_Projectile_BeamCommand, &Projectile::BeamCommand },
	{ &EV_Projectile_UpdateBeam, &Projectile::UpdateBeam },
	{ &EV_Projectile_Explode, &Projectile::Explode },
	{ &EV_Projectile_ImpactMarkShader, &Projectile::SetImpactMarkShader },
	{ &EV_Projectile_ImpactMarkRadius, &Projectile::SetImpactMarkRadius },
	{ &EV_Projectile_ImpactMarkOrientation, &Projectile::SetImpactMarkOrientation },
	{ &EV_Projectile_SetExplosionModel, &Projectile::SetExplosionModel },
	{ &EV_Projectile_SetAddVelocity, &Projectile::SetAddVelocity },
	{ &EV_Projectile_AddOwnerVelocity, &Projectile::AddOwnerVelocity },
	{ &EV_Projectile_HeatSeek, &Projectile::HeatSeek },
	{ &EV_Projectile_Drunk, &Projectile::Drunk },
	{ &EV_Projectile_Prethink, &Projectile::Prethink },
	{ &EV_Projectile_SetCanHitOwner, &Projectile::SetCanHitOwner },
	{ &EV_Projectile_ClearOwner, &Projectile::ClearOwner },
	{ &EV_Projectile_RemoveWhenStopped, &Projectile::RemoveWhenStopped },
	{ &EV_Killed, &Projectile::Explode },
	{ &EV_Stop, &Projectile::Stopped },
	{ &EV_Projectile_Fragment, &Projectile::Fragment },
	{ &EV_Projectile_SetFragmenting, &Projectile::SetFragment },
	{ &EV_Projectile_Seek, &Projectile::Seek },
	{ &EV_Projectile_SetSeeker, &Projectile::SetSeeker },
	{ &EV_Projectile_SetBounceAlways, &Projectile::SetBounceAlways },
	{ &EV_Projectile_DamageOverTime, &Projectile::SetDamageOverTime },
	{ NULL, NULL }
};
Projectile::Projectile() {
	if ( LoadingSavegame ) {
		// Archive function will setup all necessary data
		return;
	}

	m_beam = NULL;
	speed = 0;
	minspeed = 0;
	damage = 0;
	life = 5;
	knockback = 0;
	dlight_radius = 0;
	dlight_color = Vector( 1, 1, 1 );
	avelocity = Vector( 0, 0, 0 );
	mins = Vector( -1, -1, -1 );
	maxs = Vector( 1, 1, 1 );
	meansofdeath = (meansOfDeath_t)0;
	projFlags = 0;
	gravity = 0;
	impactmarkradius = 10;
	charge_fraction = 1.0;
	target = NULL;
	addownervelocity = qtrue;
	drunk = qfalse;
	can_hit_owner = false;
	remove_when_stopped = false;
	takedamage = DAMAGE_NO;

	setContents( 0x200000 );

	//
	// touch triggers by default
	//
	flags |= FL_TOUCH_TRIGGERS;

	dot_frames = 0;
	dot_frequency = 0;
	fragment_model = "";
	fragment_time = 0;
	fragment_pieces = 0;
	target = NULL;
	max_turnspeed = 5;
}

float Projectile::ResolveMinimumDistance( Entity *potential_target, float currmin ) {
	float  currdist;
	float  dot;
	Vector angle;
	Vector delta;
	Vector norm;
	float  sine = 0.4f;

	delta = potential_target->centroid - this->origin;

	norm = delta;
	norm.normalize();

	// Test if the target is in front of the missile
	dot = norm * orientation[0];
	if ( dot < 0 ) {
		return currmin;
	}

	// Test if we're within the rocket's viewcone (45 degree cone)
	dot = norm * orientation[1];
	if ( fabs( dot ) > sine ) {
		return currmin;
	}

	dot = norm * orientation[2];
	if ( fabs( dot ) > sine ) {
		return currmin;
	}

	currdist = delta.length();
	if ( currdist < currmin ) {
		currmin = currdist;
		target = potential_target;
	}

	return currmin;
}

float Projectile::AdjustAngle( float maxadjust, float currangle, float targetangle ) {
	float dangle;
	float magangle;

	dangle = currangle - targetangle;

	if ( dangle ) {
		magangle = (float)fabs( dangle );

		while ( magangle >= 360.0f ) {
			magangle -= 360.0f;
		}

		if ( magangle < maxadjust ) {
			currangle = targetangle;
		} else {
			if ( magangle > 180.0f ) {
				maxadjust = -maxadjust;
			}
			if ( dangle > 0 ) {
				maxadjust = -maxadjust;
			}
			currangle += maxadjust;
		}
	}

	while ( currangle >= 360.0f ) {
		currangle -= 360.0f;
	}

	while ( currangle < 0.0f ) {
		currangle += 360.0f;
	}

	return currangle;
}

void Projectile::Drunk( Event *ev ) {
	drunk = ev->GetBoolean( 1 );
	PostEvent( EV_Projectile_Prethink, 0 );
}

void Projectile::HeatSeek( Event *ev ) {
	float   mindist;
	Entity *ent;
	trace_t trace;
	Vector  delta;
	Vector  v;
	int     n;
	int     i;

	if ( ( !target ) || ( target == world ) ) {
		mindist = 8192.0f;

		n = SentientList.NumObjects();
		for ( i = 1; i <= n; i++ ) {
			ent = SentientList.ObjectAt( i );
			if ( ent->entnum == owner ) {
				continue;
			}

			if ( ( ( ent->takedamage != DAMAGE_AIM ) || ( ent->health <= 0 ) ) && !( edict->svflags & SVF_MONSTER ) ) {
				continue;
			}

			trace = G_Trace( this->origin, vec_zero, vec_zero, ent->centroid, this, MASK_SHOT, qfalse, "DrunkMissile::HeatSeek" );
			if ( ( trace.fraction != 1.0 ) && ( trace.ent != ent->edict ) ) {
				continue;
			}

			mindist = ResolveMinimumDistance( ent, mindist );
		}
	} else {
		float angspeed;

		delta = target->centroid - this->origin;
		v = delta.toAngles();

		angspeed = 5.0f;
		angles.x = AdjustAngle( angspeed, angles.x, v.x );
		angles.y = AdjustAngle( angspeed, angles.y, v.y );
		angles.z = AdjustAngle( angspeed, angles.z, v.z );
	}
}

void Projectile::Prethink( Event *ev ) {
	Vector end;

	if ( drunk )
		angles += Vector( G_CRandom( 3 ), G_CRandom( 5 ), 0 );

	setAngles( angles );
	velocity = Vector( orientation[0] ) * speed;
	PostEvent( EV_Projectile_Prethink, 0.15f );
}

void Projectile::Seek( Event *ev ) {
	if ( target ) {
		Vector ang;
		Vector goal;
		float  dyaw;
		float  dpitch;

		ang = velocity.toAngles();
		goal = ( target->centroid - origin ).toAngles();

		dyaw = goal.y - ang.y;
		if ( dyaw < -180 )
			dyaw += 360;
		if ( dyaw > 180 )
			dyaw -= 360;

		if ( Q_fabs( dyaw ) > max_turnspeed ) {
			if ( dyaw < 0 )
				dyaw = -max_turnspeed;
			else
				dyaw = max_turnspeed;
		}

		dpitch = goal.x - ang.x;
		if ( dpitch < -180 )
			dpitch += 360;
		if ( dpitch > 180 )
			dpitch -= 360;

		if ( Q_fabs( dpitch ) > max_turnspeed ) {
			if ( dpitch < 0 )
				dpitch = -max_turnspeed;
			else
				dpitch = max_turnspeed;
		}

		ang.x += dpitch;
		ang.y += dyaw;
		ang.AngleVectors( &velocity, NULL, NULL );
		velocity *= speed;

		PostEvent( EV_Projectile_Seek, 0.1f );
	}
}

void Projectile::SetBounceAlways( Event *ev ) {
	projFlags |= P_BOUNCE_ALWAYS;
}

void Projectile::AddOwnerVelocity( Event *ev ) {
	addownervelocity = ev->GetBoolean( 1 );
}

void Projectile::SetAddVelocity( Event *ev ) {
	addvelocity.x = ev->GetFloat( 1 );
	addvelocity.y = ev->GetFloat( 2 );
	addvelocity.z = ev->GetFloat( 3 );
}

void Projectile::SetExplosionModel( Event *ev ) {
	explosionmodel = ev->GetString( 1 );
}

void Projectile::SetImpactMarkShader( Event *ev ) {
	impactmarkshader = ev->GetString( 1 );
}

void Projectile::SetImpactMarkRadius( Event *ev ) {
	impactmarkradius = ev->GetFloat( 1 );
}

void Projectile::SetImpactMarkOrientation( Event *ev ) {
	impactmarkorientation = ev->GetString( 1 );
}

void Projectile::SetFragment( Event *ev ) {
	fragment_model = ev->GetString( 1 );
	fragment_time = ev->GetFloat( 2 );
	fragment_pieces = ev->GetFloat( 3 );
}

void Projectile::SetSeeker( Event *ev ) {
	projFlags |= P_SEEKER;
	if ( ev->NumArgs() > 0 ) {
		max_turnspeed = ev->GetInteger( 1 );
	}
}

void Projectile::Explode( Event *ev ) {
	Entity *owner;
	Entity *ignoreEnt = NULL;

	if ( ev->NumArgs() == 1 )
		ignoreEnt = ev->GetEntity( 1 );

	// Get the owner of this projectile
	owner = G_GetEntity( this->owner );

	// If the owner's not here, make the world the owner
	if ( !owner )
		owner = world;

	takedamage = DAMAGE_NO;

	// Spawn an explosion model
	if ( explosionmodel.length() ) {
		// Move the projectile back off the surface a bit so we can see
		// explosion effects.
		Vector dir, v;
		v = velocity;
		v.normalize();
		dir = v;
		v = origin - v * 36;
		setOrigin( v );

		ExplosionAttack( v, owner, explosionmodel, dir, ignoreEnt );
	}

	CancelEventsOfType( EV_Projectile_UpdateBeam );

	// Kill the beam
	if ( m_beam ) {
		m_beam->ProcessEvent( EV_Remove );
		m_beam = NULL;
	}

	// Remove the projectile
	ProperRemove();
}

void Projectile::SetBounceTouch( Event *ev ) {
	projFlags |= P_BOUNCE_TOUCH;
	if ( !ev->NumArgs() ) {
		setMoveType( MOVETYPE_BOUNCE );
	} else {
		setMoveType( MOVETYPE_BOUNCETOUCH );
		mass = 10;
	}
}

void Projectile::SetDamageOverTime( Event *ev ) {
	if ( ev->NumArgs() >= 2 ) {
		dot_frames = ev->GetInteger( 1 );
		dot_frequency = ev->GetInteger( 2 );
	} else {
		warning( "Projectile::SetDamageOverTime", "not enough arguments to damageovertime!" );
	}
}

void Projectile::BeamCommand( Event *ev ) {
	int i;

	if ( !m_beam ) {
		m_beam = new FuncBeam;

		m_beam->setOrigin( this->origin );
		m_beam->Ghost( NULL );
	}

	Event *beamev = new Event( ev->GetToken( 1 ) );

	for ( i = 2; i <= ev->NumArgs(); i++ ) {
		beamev->AddToken( ev->GetToken( i ) );
	}

	m_beam->ProcessEvent( beamev );
	PostEvent( EV_Projectile_UpdateBeam, level.frametime );
}

void Projectile::UpdateBeam( Event *ev ) {
	if ( m_beam ) {
		m_beam->setOrigin( this->origin );
		PostEvent( EV_Projectile_UpdateBeam, level.frametime );
	}
}

void Projectile::SetBounceSound( Event *ev ) {
	bouncesound = ev->GetString( 1 );
}

void Projectile::SetChargeLife( Event *ev ) {
	projFlags |= P_CHARGE_LIFE;
}

void Projectile::SetMinLife( Event *ev ) {
	minlife = ev->GetFloat( 1 );
	projFlags |= P_CHARGE_LIFE;
}

void Projectile::SetLife( Event *ev ) {
	life = ev->GetFloat( 1 );
}

void Projectile::SetSpeed( Event *ev ) {
	speed = ev->GetFloat( 1 );
}

void Projectile::SetMinSpeed( Event *ev ) {
	minspeed = ev->GetFloat( 1 );
	projFlags |= P_CHARGE_SPEED;
}

void Projectile::SetChargeSpeed( Event *ev ) {
	projFlags |= P_CHARGE_SPEED;
}

void Projectile::ProperRemove( void ) {
	if ( HasAnim( "remove" ) ) {
		edict->svflags |= SVF_BROADCAST;
		RandomAnimate( "remove", EV_Remove );
	} else {
		PostEvent( EV_Remove, 0 );
	}
}

void Projectile::SetAvelocity( Event *ev ) {
	int i = 1;
	int j = 0;
	str vel;

	if ( ev->NumArgs() < 3 ) {
		warning( "ClientGameCommandManager::SetAngularVelocity", "Expecting at least 3 args for command randvel" );
	}

	while ( j < 3 ) {
		vel = ev->GetString( i++ );
		if ( vel == "crandom" ) {
			avelocity[j++] = ev->GetFloat( i++ ) * crandom();
		} else if ( vel == "random" ) {
			avelocity[j++] = ev->GetFloat( i++ ) * random();
		} else {
			avelocity[j++] = atof( vel.c_str() );
		}
	}
}

void Projectile::SetDamage( Event *ev ) {
	damage = ev->GetFloat( 1 );
}

void Projectile::SetKnockback( Event *ev ) {
	knockback = ev->GetFloat( 1 );
}

void Projectile::SetDLight( Event *ev ) {
	dlight_color[0] = ev->GetFloat( 1 );
	dlight_color[1] = ev->GetFloat( 2 );
	dlight_color[2] = ev->GetFloat( 3 );
	dlight_radius = ev->GetFloat( 4 );
}

void Projectile::SetMeansOfDeath( Event *ev ) {
	meansofdeath = (meansOfDeath_t)MOD_string_to_int( ev->GetString( 1 ) );
}

void Projectile::DoDecal( void ) {
	if ( impactmarkshader.length() ) {
		Decal *decal = new Decal;
		decal->setShader( impactmarkshader );
		decal->setOrigin( level.impact_trace.endpos );
		decal->setDirection( level.impact_trace.plane.normal );
		decal->setOrientation( impactmarkorientation );
		decal->setRadius( impactmarkradius );
	}
}

void Projectile::Touch( Event *ev ) {
	Entity *other;
	Entity *owner;
	str     realname;

	// Other is what got hit
	other = ev->GetEntity( 1 );
	assert( other );
	if ( !other ) {
		return;
	}

	// Don't touch teleporters
	if ( other->isSubclassOf( Teleporter ) ) {
		return;
	}

	// Can't hit yourself with a projectile
	if ( other->entnum == this->owner ) {
		return;
	}

	// Remove it if we hit the sky
	if ( HitSky() ) {
		ProperRemove();
		return;
	}

	// Bouncy Projectile
	if ( ( projFlags & P_BOUNCE_ALWAYS ) || ( ( projFlags & P_BOUNCE_TOUCH ) && ( !other->takedamage || other->health <= 0 ) ) ) {
		// Play a bouncy sound
		if ( bouncesound.length() )
			this->Sound( bouncesound, CHAN_BODY );
		BroadcastSound();
		return;
	}

	// See if we should bounce off object
	if ( other->isSubclassOf( Actor ) ) {
		Actor *act = (Actor *)other;

		if ( act->GetActorFlag( ACTOR_FLAG_BOUNCE_OFF ) && act->Immune( meansofdeath ) ) {
			// Remove the owner so it can be hit after the bounce
			this->owner = ENTITYNUM_NONE;
			edict->ownerNum = ENTITYNUM_NONE;

			if ( bouncesound.length() )
				Sound( bouncesound, CHAN_BODY );

			// Tell the actor something just bounced off of it

			Event *event = new Event( EV_Actor_BounceOff );
			event->AddVector( origin );
			act->PostEvent( event, 0 );
			return;
		}
	}

	// Make the projectile not solid
	setSolidType( SOLID_NOT );
	setMoveType( MOVETYPE_NONE );
	edict->s.renderfx |= RF_DONTDRAW;

	// Do a decal
	DoDecal();

	// Get the owner of this projectile
	owner = G_GetEntity( this->owner );

	// If the owner's not here, make the world the owner
	if ( !owner )
		owner = world;

	if ( other->isSubclassOf( Sentient ) )
		realname = this->GetRandomAlias( "impact_flesh" );
	else
		realname = this->GetRandomAlias( "impact_world" );

	if ( realname.length() > 1 )
		this->Sound( realname, CHAN_VOICE );

	// Damage the thing that got hit
	if ( other->takedamage ) {
		if ( dot_frames ) {
			DamageOverTime *dot;

			dot = new DamageOverTime;
			dot->damage = damage;
			dot->frames = dot_frames;
			dot->frequency = dot_frequency;
			dot->meansofdeath = meansofdeath;
			dot->attacker = owner;
			dot->victim = other;
		} else {
			Vector dir = other->centroid - origin;

			dir.normalize();
			dir = dir * velocity.length();

			other->Damage( this,
				owner,
				damage,
				origin,
				dir,
				level.impact_trace.plane.normal,
				knockback,
				0,
				meansofdeath );
		}
	}

	BroadcastSound();

	// Call the explosion event
	Event *explEv;
	explEv = new Event( EV_Projectile_Explode );
	explEv->AddEntity( other );
	ProcessEvent( explEv );

	// Remove the projectile
	ProperRemove();
}

void Projectile::SetCanHitOwner( Event *ev ) {
	can_hit_owner = true;
}

void Projectile::ClearOwner( Event *ev ) {
	this->owner = ENTITYNUM_NONE;
	edict->ownerNum = ENTITYNUM_NONE;
}

void Projectile::RemoveWhenStopped( Event *ev ) {
	remove_when_stopped = true;
}

void Projectile::Stopped( Event *ev ) {
	if ( remove_when_stopped )
		PostEvent( EV_Remove, 0 );
}

bool Projectile::allowDeadTime( void ) {
	return allow_deadtime;
}



Event EV_Explosion_RadiusDamage
	(
	"radiusdamage",
	EV_DEFAULT,
	"f",
	"radiusDamage",
	"set the radius damage an explosion does"
	);

CLASS_DECLARATION( Projectile, Explosion, "explosion" ) {
	{ &EV_Explosion_Radius, &Explosion::SetRadius },
	{ &EV_Explosion_ConstantDamage, &Explosion::SetConstantDamage },
	{ &EV_Explosion_DamageEveryFrame, &Explosion::SetDamageEveryFrame },
	{ &EV_Explosion_DamageAgain, &Explosion::DamageAgain },
	{ &EV_Explosion_Flash, &Explosion::SetFlash },
	{ &EV_Explosion_RadiusDamage, &Explosion::SetRadiusDamage },
	{ NULL, NULL }
};
Explosion::Explosion() {
	if ( LoadingSavegame ) {
		// Archive function will setup all necessary data
		return;
	}

	radius_damage = 0;
	radius = 0;
	constant_damage = qfalse;
	damage_every_frame = qfalse;
	flash_time = 0;
	flash_type = 0;
}

void Explosion::SetFlash( Event *ev ) {
	flash_time = ev->GetFloat( 1 );
	flash_r = ev->GetFloat( 2 );
	flash_g = ev->GetFloat( 3 );
	flash_b = ev->GetFloat( 4 );
	flash_a = ev->GetFloat( 5 );
	flash_radius = ev->GetFloat( 6 );
	flash_type = 0;

	if ( ev->NumArgs() > 6 ) {
		str t = ev->GetString( 7 );

		if ( !t.icmp( "addblend" ) )
			flash_type = 1;
		else if ( !t.icmp( "alphablend" ) )
			flash_type = 0;
	}
}

void Explosion::SetRadius( Event *ev ) {
	radius = ev->GetFloat( 1 );
}

void Explosion::SetRadiusDamage( Event *ev ) {
	radius_damage = ev->GetFloat( 1 );
}

void Explosion::SetConstantDamage( Event *ev ) {
	constant_damage = qtrue;
}

void Explosion::SetDamageEveryFrame( Event *ev ) {
	damage_every_frame = qtrue;
}

void Explosion::DamageAgain( Event *ev ) {
	Entity *owner_ent;

	owner_ent = G_GetEntity( owner );
	RadiusDamage( this, owner_ent, radius_damage, NULL, meansofdeath, radius, constant_damage );

	PostEvent( EV_Explosion_DamageAgain, FRAMETIME );
}

Projectile *ProjectileAttack( Vector start, Vector dir, Entity *owner, str projectileModel, float fraction, float real_speed ) {
	Event      *ev;
	Projectile *proj = NULL;
	float       newspeed, newlife;
	SpawnArgs   args;
	Entity     *obj;
	float       dot = 0;
	trace_t     trace;

	if ( !projectileModel.length() ) {
		gi.DPrintf( "ProjectileAttack : No model specified for ProjectileAttack" );
		return NULL;
	}

	args.setArg( "model", projectileModel );
	obj = args.Spawn();

	if ( !obj ) {
		gi.DPrintf( "projectile model '%s' not found\n", projectileModel.c_str() );
		return NULL;
	}

	if ( obj->isSubclassOf( Projectile ) )
		proj = (Projectile *)obj;
	else
		gi.DPrintf( "%s is not of class projectile\n", projectileModel.c_str() );

	if ( !proj )
		return NULL;

	// Create a new projectile entity and set it off
	proj->setModel( projectileModel );
	proj->setMoveType( MOVETYPE_BOUNCE );
	proj->CancelEventsOfType( EV_ProcessInitCommands );
	proj->ProcessInitCommands( proj->edict->s.modelindex );
	proj->owner = owner->entnum;
	proj->edict->ownerNum = owner->entnum;
	proj->angles = dir.toAngles();
	proj->charge_fraction = fraction;

	if ( proj->projFlags & P_CHARGE_SPEED ) {
		newspeed = proj->speed * fraction;

		if ( newspeed < proj->minspeed )
			newspeed = proj->minspeed;
	} else {
		newspeed = proj->speed;
	}

	if ( real_speed )
		newspeed = real_speed;

	if ( proj->addownervelocity ) {
		dot = DotProduct( owner->velocity, dir );
		if ( dot < 0 )
			dot = 0;
	}

	proj->velocity = dir * ( newspeed + dot );
	proj->velocity += proj->addvelocity;
	proj->setAngles( proj->angles );
	proj->setSolidType( SOLID_BBOX );

	proj->edict->clipmask = MASK_PROJECTILE;

	proj->setSize( proj->mins, proj->maxs );

	trace = G_Trace( owner->centroid, proj->mins, proj->maxs, start, owner, MASK_PROJECTILE, qfalse, "ProjectileAttack" );
	if ( trace.fraction < 1 ) {
		start = trace.endpos;
	}

	proj->setOrigin( start );
	proj->origin.copyTo( proj->edict->s.origin2 );

	trace = G_Trace( proj->origin, proj->mins, proj->maxs, proj->origin, owner, MASK_PROJECTILE, qfalse, "ProjectileAttack" );
	if ( trace.startsolid || ( trace.fraction < 1 ) ) {
		Vector pos = proj->origin;

		pos.z += proj->maxs.z * 2;
		trace = G_Trace( pos, proj->mins, proj->maxs, proj->origin, owner, MASK_PROJECTILE, qfalse, "ProjectileAttack" );
		if ( trace.startsolid ) {
			pos.z += proj->maxs.z * 2;
			trace = G_Trace( pos, proj->mins, proj->maxs, proj->origin, owner, MASK_PROJECTILE, qfalse, "ProjectileAttack" );
		}

		proj->setOrigin( trace.endpos );
		proj->origin.copyTo( proj->edict->s.origin2 );
	}

	if ( proj->m_beam ) {
		proj->m_beam->setOrigin( start );
		proj->m_beam->origin.copyTo( proj->m_beam->edict->s.origin2 );
	}

	if ( proj->dlight_radius ) {
		G_SetConstantLight( &proj->edict->s.constantLight,
			&proj->dlight_color[0],
			&proj->dlight_color[1],
			&proj->dlight_color[2],
			&proj->dlight_radius );
	}

	// Calc the life of the projectile
	if ( proj->projFlags & P_CHARGE_LIFE ) {
		newlife = proj->life * fraction;

		if ( newlife < proj->minlife )
			newlife = proj->minlife;
	} else {
		newlife = proj->life;
	}

	if ( proj->projFlags & P_SEEKER ) {
		if ( owner->client )
			proj->target = ( (Player *)owner )->right_arm_target;
		else
			proj->target = ( (Actor *)owner )->currentEnemy;

		if ( proj->target ) {
			proj->PostEvent( new Event( EV_Projectile_Seek ), 0.2f );
		}
	}

	if ( proj->fragment_pieces ) {
		proj->PostEvent( new Event( EV_Projectile_Fragment ), proj->fragment_time );
	}

	// Remove the projectile after it's life expires
	ev = new Event( EV_Projectile_Explode );
	proj->PostEvent( ev, newlife );

	if ( owner->edict->s.renderfx2 & RF2_QUEEN2 ) {
		proj->edict->s.renderfx2 |= RF2_QUEEN2;

		ev = new Event( EV_Resize );
		ev->AddFloat( 0 );
		if ( newlife > 1 )
			ev->AddFloat( 1 );
		else
			ev->AddFloat( newlife );
		ev->AddFloat( 1 );
		ev->AddFloat( 3 );
		ev->AddInteger( 1 );
		proj->ProcessEvent( ev );
	}

	proj->RandomAnimate( "idle", EV_StopAnimating );

	// If can hit owner clear the owner of this projectile in a second

	if ( proj->can_hit_owner )
		proj->PostEvent( EV_Projectile_ClearOwner, 1 );

	// Notify any actor that is in way of projectile
	Vector  end_pos;
	Event  *event;
	Entity *victim;

	end_pos = dir * 1000 + start;
	trace = G_Trace( start, vec_zero, vec_zero, end_pos, owner, MASK_PROJECTILE, qfalse, "ProjectileAttack" );

	if ( trace.entityNum != ENTITYNUM_NONE ) {
		event = new Event( EV_ActorIncomingProjectile );
		event->AddEntity( proj );
		victim = G_GetEntity( trace.entityNum );
		victim->PostEvent( event, 0 );
	}

	return proj;
}

void Projectile::Fragment( Event *ev ) {
	int    i;
	float  angle;
	float  delta;
	float  dist;
	Vector start;
	Vector dir;
	Vector v;

	angle = 0;
	delta = 360.0 / fragment_pieces;
	dist = maxs.x * 2;

	for ( i = 0; i < fragment_pieces; i++ ) {
		RotatePointAroundVector( dir, orientation[0], orientation[1], angle );
		start = origin + dir * dist;
		v = orientation[0] + dir * 0.25f;
		v.normalize();

		ProjectileAttack( start, v, G_GetEntity( owner ), fragment_model, 1.0f );

		angle += delta;
	}
}

float BulletAttack( Vector start, Vector dir, Vector right, Vector up, float range, float damage, float knockback, int dflags, int meansofdeath, Vector spread, int count, Entity *owner ) {
	Vector  end;
	int     i;
	trace_t trace;
	Entity *ent;

	for ( i = 0; i < count; i++ ) {
		end = start + dir * range +
			right * G_CRandom() * spread.x +
			up * G_CRandom() * spread.y;

		trace = G_Trace( start, vec_zero, vec_zero, end, owner, MASK_SHOT, qfalse, "BulletAttack" );

		if ( trace.ent ) {
			ent = trace.ent->entity;

			// See if bullet should bounce off of entity

			if ( meansofdeath == MOD_BULLET && ent->isSubclassOf( Actor ) ) {
				Actor *act = (Actor *)ent;
				Vector real_dir;
				Vector bounce_start;
				Vector angles;
				Vector left;
				Vector up;

				if ( act->GetActorFlag( ACTOR_FLAG_BOUNCE_OFF ) && act->Immune( meansofdeath ) ) {
					// Play sound

					if ( owner )
						owner->Sound( "snd_ricochet", 0 );

					real_dir = trace.endpos - start;

					real_dir = real_dir * -1;

					angles = real_dir.toAngles();

					angles.AngleVectors( NULL, &left, &up );

					real_dir.normalize();
					real_dir *= range;

					real_dir += left * G_CRandom() * 100 + up * G_CRandom() * 100;

					bounce_start = trace.endpos;

					trace = G_Trace( bounce_start, vec_zero, vec_zero, bounce_start + real_dir, (Entity *)NULL, MASK_SHOT, qfalse, "BulletAttack2" );

					// Add tracer

					if ( G_Random( 1 ) < .2 ) {
						FuncBeam *beam = CreateBeam( NULL, "tracer", bounce_start, trace.endpos, 1, 1, .1, 0 );
						beam->PostEvent( EV_Remove, 1 );
					}

					if ( trace.ent ) {
						ent = trace.ent->entity;

						if ( ent == world ) {
							// Add bullet hole
							Decal *decal = new Decal;
							decal->setShader( "bullethole" );
							decal->setOrigin( trace.endpos );
							decal->setDirection( trace.plane.normal );
							decal->setOrientation( "random" );
							decal->setRadius( 2 );

							// Add smoke
							Animate *smoke = new Animate;

							smoke->setModel( "fx_bulletsmoke.tik" );
							smoke->setOrigin( trace.endpos );
							smoke->RandomAnimate( "idle" );
							smoke->PostEvent( EV_Remove, 2 );
						}
					} else {
						ent = NULL;
					}
				}
			}
		} else {
			ent = NULL;
		}

		if ( ent && ent->takedamage ) {
			ent->Damage( NULL,
				owner,
				damage,
				trace.endpos,
				dir,
				trace.plane.normal,
				knockback,
				dflags,
				meansofdeath );
		}

		// Draw a debug trace line to show bullet fire
		if ( g_showbullettrace->integer )
			G_DebugLine( start, end, 1, 1, 1, 1 );
	}

	return 0;
}

DamageOverTime::DamageOverTime() {
	victim = NULL;
	damage = 0;
	frames = 0;
	framecount = 1;
	frequency = 0;
	meansofdeath = (meansOfDeath_t)0;
	attacker = world;
	flags |= FL_THINK;
}

void StunAttack( Vector pos, Entity *attacker, Entity *inflictor, float radius, float time, Entity *ignore ) {
	Entity *ent;

	ent = findradius( NULL, inflictor->origin, radius );

	while ( ent ) {
		if ( ( ent != ignore ) && ( ( ent->takedamage ) || ent->isSubclassOf( Actor ) ) ) {
			if ( inflictor->CanDamage( ent, attacker ) ) {
				// Fixme : Add in knockback
				ent->Stun( time );
			}
		}
		ent = findradius( ent, inflictor->origin, radius );
	}
}

void RadiusDamage( Entity *inflictor, Entity *attacker, float damage, Entity *ignore, int mod, float radius, float knockback, qboolean constant_damage ) {
	float   points;
	Entity *ent;
	Vector  org;
	Vector  dir;
	float   dist = 0;
	float   rad;
	float   mindist;
	trace_t trace;

	if ( radius )
		rad = radius;
	else
		rad = (float)( damage + 60 );

	ent = findradius( NULL, inflictor->origin, rad );

	while ( ent ) {
		if ( ( ent != ignore ) && ( ent->takedamage ) && ent->edict->solid != SOLID_NOT ) {
			if ( constant_damage ) {
				points = damage;
			} else {
				org = ent->centroid;
				dir = org - inflictor->origin;

				dist = dir.length();

				points = damage - damage * ( dist / rad );

				knockback -= knockback * ( dist / rad );

				if ( points < 0 )
					points = 0;

				if ( knockback < 0 )
					knockback = 0;
			}

			if ( ent == attacker ) {
				points *= 0.5;
			}

			if ( points > 0 ) {
				if ( ent->isSubclassOf( Player ) )
					mindist = rad * 0.25;
				else
					mindist = rad * 0.5;

				if ( dist < mindist ) {
					ent->Damage( inflictor,
						attacker,
						points,
						org,
						dir,
						vec_zero,
						knockback,
						DAMAGE_RADIUS,
						mod );
				} else {
					trace = G_Trace( inflictor->origin, vec_zero, vec_zero, org, inflictor, MASK_SOLID, qfalse, "RadiusDamage" );
					if ( ( ( trace.fraction == 1.0 ) || ( trace.ent == ent->edict ) ) &&
						( !ent->isSubclassOf( Player ) || inflictor->CanDamage( ent, attacker ) ) ) {
						ent->Damage( inflictor,
							attacker,
							points,
							org,
							dir,
							vec_zero,
							knockback,
							DAMAGE_RADIUS,
							mod );
					}
				}
			}
		}
		ent = findradius( ent, inflictor->origin, rad );
	}
}

static void FlashPlayers( Vector org, float r, float g, float b, float a, float radius, float time, int type ) {
	trace_t    trace;
	Vector     delta;
	float      length;
	Player    *player;
	gentity_t *ed;
	int        i;
	Entity    *ent;
	float      newa = 1;

	if ( level.died_already || level.intermissiontime ) {
		return;
	}

	for ( i = 0; i < game.maxclients; i++ ) {
		ed = &g_entities[i];
		if ( !ed->inuse || !ed->entity )
			continue;

		ent = ed->entity;
		if ( !ent->isSubclassOf( Player ) )
			continue;

		player = (Player *)ent;

		if ( !player->WithinDistance( org, radius ) )
			continue;

		trace = G_Trace( org, vec_zero, vec_zero, player->origin, player, MASK_OPAQUE, qfalse, "FlashPlayers" );
		if ( trace.fraction != 1.0 )
			continue;

		delta = org - trace.endpos;
		length = delta.length();

		// If alpha is specified, then modify it by the amount of distance away from the flash the player is
		if ( a != -1 )
			newa = a * ( 1 - length / radius );

		level.m_fade_alpha = newa;
		level.m_fade_color[0] = r;
		level.m_fade_color[1] = g;
		level.m_fade_color[2] = b;
		level.m_fade_time = time;
		level.m_fade_time_start = time;

		if ( level.m_fade_style == drug )
			level.m_fade_type = fadein;

		if ( type == 1 )
			level.m_fade_style = additive;
		else
			level.m_fade_style = alphablend;

//      gi.SendServerCommand( NULL, va( "fadein %0.2f %0.2f %0.2f %0.2f %i",time*1000,r*newa,g*newa,b*newa,type ) );
	}
}

void ExplosionAttack( Vector pos, Entity *owner, str explosionModel, Vector dir, Entity *ignore, float scale ) {
	Explosion *explosion;
	Event     *ev;


	if ( !owner )
		owner = world;

	if ( explosionModel.length() ) {
		explosion = new Explosion;

		// Create a new explosion entity and set it off
		explosion->setModel( explosionModel );

		explosion->setSolidType( SOLID_NOT );
		explosion->CancelEventsOfType( EV_ProcessInitCommands );

		// Process the INIT commands right away
		explosion->ProcessInitCommands( explosion->edict->s.modelindex );

		explosion->owner = owner->entnum;
		explosion->edict->ownerNum = owner->entnum;
		explosion->angles = dir.toAngles();
		explosion->velocity = dir * explosion->speed;
		explosion->edict->s.scale = scale;
		explosion->setAngles( explosion->angles );
		explosion->setMoveType( MOVETYPE_FLYMISSILE );
		explosion->edict->clipmask = MASK_PROJECTILE;
		explosion->setSize( explosion->mins, explosion->maxs );
		explosion->setOrigin( pos );
		explosion->origin.copyTo( explosion->edict->s.origin2 );

		if ( explosion->dlight_radius ) {
			G_SetConstantLight( &explosion->edict->s.constantLight,
				&explosion->dlight_color[0],
				&explosion->dlight_color[1],
				&explosion->dlight_color[2],
				&explosion->dlight_radius );
		}

		explosion->BroadcastSound();
		explosion->RandomAnimate( "idle", EV_StopAnimating );

		RadiusDamage( explosion,
			owner,
			explosion->radius_damage * scale,
			ignore,
			explosion->meansofdeath,
			explosion->radius * scale,
			explosion->knockback,
			explosion->constant_damage );

		if ( explosion->flash_radius ) {
			FlashPlayers( explosion->origin,
				explosion->flash_r,
				explosion->flash_g,
				explosion->flash_b,
				explosion->flash_a,
				explosion->flash_radius * scale,
				explosion->flash_time,
				explosion->flash_type );
		}

		if ( explosion->damage_every_frame ) {
			explosion->PostEvent( EV_Explosion_DamageAgain, FRAMETIME );
		}

		// Remove explosion after the life has expired

		if ( explosion->life ) {
			ev = new Event( EV_Remove );
			explosion->PostEvent( ev, explosion->life );
		}
	}
}

void BeamAttack( Vector start, Vector dir, float range, float life, float damage, int meansofdeath, Entity *owner, const char *beamshader ) {
	Vector    end;
	trace_t   trace;
	FuncBeam *beam;

	end = start + dir * range;
	trace = G_Trace( start, vec_zero, vec_zero, end, owner, MASK_SHOT, qfalse, "BeamAttack" );
	if ( trace.ent ) {
		Entity *ent = trace.ent->entity;

		if ( ent && ent->takedamage ) {
			ent->Damage( NULL, owner, damage, trace.endpos, dir, trace.plane.normal, 0, 0, meansofdeath );
		} else if ( trace.fraction < 1.0f ) {
			Animate *hit;
			vec3_t   ang;

			hit = new Animate;
			hit->setModel( "fx_lightning_hit.tik" );
			hit->setOrigin( trace.endpos );
			vectoangles( trace.plane.normal, ang );
			hit->setAngles( ang );
			hit->PostEvent( EV_Remove, 0.1f );
		}
	}

	beam = CreateBeam( NULL, beamshader, start, end, 20, 1.5f, 0.1f );
	beam->PostEvent( EV_Remove, 0.3f );
}

void QualifiedBeamAttack( Vector start, Vector dir, float range, float life, float damage, int meansofdeath, Entity *owner, const char *beamshader, int numsegments, float beamlife, float scale, const char *interceptmodel ) {
	Vector    end;
	trace_t   trace;
	FuncBeam *beam;

	end = start + dir * range;
	trace = G_Trace( start, vec_zero, vec_zero, end, owner, MASK_SHOT, qfalse, "BeamAttack" );
	if ( trace.ent ) {
		Entity *ent = trace.ent->entity;

		if ( ent && ent->takedamage ) {
			ent->Damage( NULL, owner, damage, trace.endpos, dir, trace.plane.normal, 0, 0, meansofdeath );
		} else if ( ( trace.fraction < 1.0f ) && strcmp( interceptmodel, "none" ) ) {
			Animate *hit;
			vec3_t   ang;

			hit = new Animate;
			hit->setModel( interceptmodel );
			hit->setOrigin( trace.endpos );
			vectoangles( trace.plane.normal, ang );
			hit->setAngles( ang );
			hit->PostEvent( EV_Remove, 0.1f );
		}
	}

	beam = CreateBeam( NULL, beamshader, start, end, numsegments, scale, beamlife );
	beam->PostEvent( EV_Remove, 0.3f );
}

CLASS_DECLARATION( Entity, DamageOverTime, NULL ) {
	{ NULL, NULL }
};
void DamageOverTime::Think( void ) {
	if ( !victim || victim->deadflag || ( victim->health < 1 ) || !frames ) {
		flags &= ~FL_THINK;
		PostEvent( EV_Remove, 0.1f );
	} else if ( !( framecount % frequency ) ) {
		victim->Damage( attacker, attacker, damage, vec_zero, vec_zero, vec_zero, 0, dflags, meansofdeath );
		frames--;
	}

	framecount++;
}

