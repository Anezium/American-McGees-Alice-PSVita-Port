//-----------------------------------------------------------------------------
//
// Copyright (C) 1998 by Ritual Entertainment, Inc.
// All rights reserved.
//
// DESCRIPTION:
//

#include "g_local.h"
#include "entity.h"
#include "g_utils.h"
#include <ctype.h>
#include <stddef.h>
#include "level.h"
#include "bg_public.h"
#include "game.h"
#include "player.h"
#include "worldspawn.h"
#include "debuglines.h"
#include "scriptmaster.h"
#include "globalcmd.h"
#include "PlayerStart.h"
#include "actor.h"
#ifdef ALICE_VITA
#include "spawners.h"
#endif

char means_of_death_strings[MOD_TOTAL_NUMBER][32] = {
	"none",
	"drown",
	"suicide",
	"crush",
	"crush_every_frame",
	"telefrag",
	"lava",
	"slime",
	"falling",
	"last_self_inflicted",
	"explosion",
	"explodewall",
	"electric",
	"electricwater",
	"thrownobject",
	"beam",
	"rocket",
	"impact",
	"gas",
	"gas_blockable",
	"acid",
	"sword",
	"plasma",
	"plasmabeam",
	"plasmashotgun",
	"sting",
	"sting2",
	"sling",
	"bullet",
	"fast_bullet",
	"vehicle",
	"fire",
	"fire_blockable",
	"blunderbuss",
	"lifedrain",
	"knife",
	"icewand",
	"eyebeam",
	"cards",
	"frozen",
	"axe",
	"chainsword",
	"on_fire",
	"firesword",
	"electricsword",
	"circleofprotection",
	"radiation",
	"lightsword",
	"gib",
	"impale",
	"uppercut",
	"poison",
	"eat"
};

int MOD_string_to_int( str immune_string ) {
	int i;

	for ( i = 0; i < MOD_TOTAL_NUMBER; i++ ) {
		if ( !immune_string.icmp( means_of_death_strings[i] ) )
			return i;
	}

	gi.DPrintf( "Unknown means of death - %s\n", immune_string.c_str() );
	return -1;
}

qboolean MOD_matches( int incoming_damage, int damage_type ) {
	if ( damage_type == -1 ) {
		return qtrue;
	}

	// special case the sword
	if ( damage_type == MOD_SWORD ) {
		if (
			( incoming_damage == MOD_SWORD ) ||
			( incoming_damage == MOD_ELECTRICSWORD ) ||
			( incoming_damage == MOD_LIGHTSWORD ) ||
			( incoming_damage == MOD_FIRESWORD ) ) {
			return qtrue;
		}
	} else if ( damage_type == incoming_damage ) {
		return qtrue;
	}

	return qfalse;
}

/*
============
G_TouchTriggers

============
*/
void G_TouchTriggers( Entity *ent ) {
	int        i;
	int        num;
	int        touch[MAX_GENTITIES];
	gentity_t *hit;
	Event     *ev;

	// dead things don't activate triggers!
	if ( ( ent->client || ( ent->edict->svflags & SVF_MONSTER ) ) && ( ent->health <= 0 ) ) {
		return;
	}

	num = gi.AreaEntities( ent->absmin, ent->absmax, touch, MAX_GENTITIES );

	// be careful, it is possible to have an entity in this
	// list removed before we get to it (killtriggered)
	for ( i = 0; i < num; i++ ) {
		hit = &g_entities[touch[i]];
		if ( !hit->inuse || ( hit->entity == ent ) || ( hit->solid != SOLID_TRIGGER ) ) {
			continue;
		}

		assert( hit->entity );

		// FIXME
		// should we post the events on the list with zero time
		ev = new Event( EV_Touch );
		ev->AddEntity( ent );
		hit->entity->ProcessEvent( ev );
	}
}

/*
============
G_TouchSolids

Call after linking a new trigger in during gameplay
to force all entities it covers to immediately touch it
============
*/
void G_TouchSolids( Entity *ent ) {
	int        i;
	int        num;
	int        touch[MAX_GENTITIES];
	gentity_t *hit;
	Event     *ev;

	num = gi.AreaEntities( ent->absmin, ent->absmax, touch, MAX_GENTITIES );

	// be careful, it is possible to have an entity in this
	// list removed before we get to it (killtriggered)
	for ( i = 0; i < num; i++ ) {
		hit = &g_entities[touch[i]];
		if ( !hit->inuse ) {
			continue;
		}

		assert( hit->entity );

		//FIXME
		// should we post the events so that we don't have to worry about any entities going away
		ev = new Event( EV_Touch );
		ev->AddEntity( ent );
		hit->entity->ProcessEvent( ev );
	}
}

void G_ShowTrace( trace_t *trace, gentity_t *passent, const char *reason ) {
	str text;
	str pass;
	str hit;

	assert( reason );
	assert( trace );

	if ( passent ) {
		pass = va( "'%s'(%d)", passent->entname, passent->s.number );
	} else {
		pass = "NULL";
	}

	if ( trace->ent ) {
		hit = va( "'%s'(%d)", trace->ent->entname, trace->ent->s.number );
	} else {
		hit = "NULL";
	}

	text = va( "%0.2f : Pass %s Frac %f Hit %s : '%s'\n",
		level.time, pass.c_str(), trace->fraction, hit.c_str(), reason ? reason : "" );

	if ( sv_traceinfo->integer == 3 ) {
		gi.DebugPrintf( "%s", text.c_str() );
	} else {
		gi.DPrintf( "%s", text.c_str() );
	}
}

void G_CalcBoundsOfMove( Vector &start, Vector &end, Vector &mins, Vector &maxs, Vector *minbounds, Vector *maxbounds ) {
	Vector bmin;
	Vector bmax;

	ClearBounds( bmin, bmax );
	AddPointToBounds( start, bmin, bmax );
	AddPointToBounds( end, bmin, bmax );
	bmin += mins;
	bmax += maxs;

	if ( minbounds ) {
		*minbounds = bmin;
	}

	if ( maxbounds ) {
		*maxbounds = bmax;
	}
}

trace_t G_Trace( vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end, gentity_t *passent, int contentmask, qboolean cylinder, const char *reason ) {
	int     entnum;
	trace_t trace;

	if ( passent ) {
		entnum = passent->s.number;
	} else {
		entnum = ENTITYNUM_NONE;
	}

	gi.trace( &trace, start, mins, maxs, end, entnum, contentmask, cylinder );

	if ( trace.entityNum == ENTITYNUM_NONE ) {
		trace.ent = NULL;
	} else {
		trace.ent = &g_entities[trace.entityNum];
	}

	if ( sv_traceinfo->integer > 1 ) {
		G_ShowTrace( &trace, passent, reason );
	}
	sv_numtraces++;

	if ( sv_drawtrace->integer ) {
		G_DebugLine( Vector( start ), Vector( end ), 1, 1, 0, 1 );
	}

	return trace;
}

trace_t G_Trace( vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end, int contentmask, qboolean cylinder, const char *reason ) {
	int     entnum;
	trace_t trace;

	entnum = ENTITYNUM_NONE;

	gi.trace( &trace, start, mins, maxs, end, entnum, contentmask, cylinder );

	if ( trace.entityNum == ENTITYNUM_NONE ) {
		trace.ent = NULL;
	} else {
		trace.ent = &g_entities[trace.entityNum];
	}

	if ( sv_traceinfo->integer > 1 ) {
		G_ShowTrace( &trace, NULL, reason );
	}
	sv_numtraces++;

	if ( sv_drawtrace->integer ) {
		G_DebugLine( Vector( start ), Vector( end ), 1, 1, 0, 1 );
	}

	return trace;
}

trace_t G_Trace( const Vector &start, const Vector &mins, const Vector &maxs, const Vector &end, Entity *passent, int contentmask, qboolean cylinder, const char *reason ) {
	gentity_t *ent;
	int        entnum;
	trace_t    trace;

	assert( reason );

	if ( passent == NULL ) {
		ent = NULL;
		entnum = ENTITYNUM_NONE;
	} else {
		ent = passent->edict;
		entnum = ent->s.number;
	}

	gi.trace( &trace, start, mins, maxs, end, entnum, contentmask, cylinder );

	if ( trace.entityNum == ENTITYNUM_NONE ) {
		trace.ent = NULL;
	} else {
		trace.ent = &g_entities[trace.entityNum];
	}

	if ( sv_traceinfo->integer > 1 ) {
		G_ShowTrace( &trace, ent, reason );
	}

	sv_numtraces++;

	if ( sv_drawtrace->integer ) {
		G_DebugLine( start, end, 1, 1, 0, 1 );
	}

	return trace;
}

void G_TraceEntities( Vector &start, Vector &mins, Vector &maxs, Vector &end, Container<Entity *> *victimlist, int contentmask ) {
	trace_t    trace;
	vec3_t     boxmins;
	vec3_t     boxmaxs;
	int        num;
	int        touchlist[MAX_GENTITIES];
	gentity_t *touch;
	int        i;


	// Find the bounding box

	for ( i = 0; i < 3; i++ ) {
		if ( end[i] > start[i] ) {
			boxmins[i] = start[i] + mins[i] - 1;
			boxmaxs[i] = end[i] + maxs[i] + 1;
		} else {
			boxmins[i] = end[i] + mins[i] - 1;
			boxmaxs[i] = start[i] + maxs[i] + 1;
		}
	}

	// Find the list of entites

	num = gi.AreaEntities( boxmins, boxmaxs, touchlist, MAX_GENTITIES );

	for ( i = 0; i < num; i++ ) {
		touch = &g_entities[touchlist[i]];

		// see if we should ignore this entity
		if ( touch->solid == SOLID_NOT )
			continue;
		if ( touch->solid == SOLID_TRIGGER )
			continue;

		gi.ClipToEntity( &trace, start, mins, maxs, end, touchlist[i], contentmask );

		if ( trace.entityNum == touchlist[i] )
			victimlist->AddObject( touch->entity );
	}
}

/*
=======================================================================

  SelectSpawnPoint

=======================================================================
*/

/*
================
PlayersRangeFromSpot

Returns the distance to the nearest player from the given spot
================
*/
float PlayersRangeFromSpot( Entity *spot ) {
	Entity *player;
	float   bestplayerdistance;
	Vector  v;
	int     n;
	float   playerdistance;

	bestplayerdistance = 9999999;
	for ( n = 0; n < maxclients->integer; n++ ) {
		if ( !g_entities[n].inuse || !g_entities[n].entity ) {
			continue;
		}

		player = g_entities[n].entity;
		if ( player->health <= 0 ) {
			continue;
		}

		v = spot->origin - player->origin;
		playerdistance = v.length();

		if ( playerdistance < bestplayerdistance ) {
			bestplayerdistance = playerdistance;
		}
	}

	return bestplayerdistance;
}

/*
================
SelectRandomDeathmatchSpawnPoint

go to a random point, but NOT the two points closest
to other players
================
*/
Entity *SelectRandomDeathmatchSpawnPoint( void ) {
	Entity *spot, *spot1, *spot2;
	int     count = 0;
	int     selection;
	float   range, range1, range2;

	spot = NULL;
	range1 = range2 = 99999;
	spot1 = spot2 = NULL;

	for ( spot = G_FindClass( spot, "info_player_deathmatch" ); spot; spot = G_FindClass( spot, "info_player_deathmatch" ) ) {
		count++;
		range = PlayersRangeFromSpot( spot );
		if ( range < range1 ) {
			range1 = range;
			spot1 = spot;
		} else if ( range < range2 ) {
			range2 = range;
			spot2 = spot;
		}
	}

	if ( !count ) {
		return NULL;
	}

	if ( count <= 2 ) {
		spot1 = spot2 = NULL;
	} else {
		count -= 2;
	}

	selection = rand() % count;

	spot = NULL;
	do {
		spot = G_FindClass( spot, "info_player_deathmatch" );

		// if there are no more, break out
		if ( !spot )
			break;

		if ( spot == spot1 || spot == spot2 ) {
			selection++;
		}
	} while ( selection-- );

	return spot;
}

/*
================
SelectFarthestDeathmatchSpawnPoint

================
*/
Entity *SelectFarthestDeathmatchSpawnPoint( void ) {
	Entity *bestspot;
	float   bestdistance;
	float   bestplayerdistance;
	Entity *spot;

	spot = NULL;
	bestspot = NULL;
	bestdistance = 0;
	for ( spot = G_FindClass( spot, "info_player_deathmatch" ); spot; spot = G_FindClass( spot, "info_player_deathmatch" ) ) {
		bestplayerdistance = PlayersRangeFromSpot( spot );
		if ( bestplayerdistance > bestdistance ) {
			bestspot = spot;
			bestdistance = bestplayerdistance;
		}
	}

	if ( bestspot ) {
		return bestspot;
	}

	// if there is a player just spawned on each and every start spot
	// we have no choice to turn one into a telefrag meltdown
	spot = G_FindClass( NULL, "info_player_deathmatch" );

	return spot;
}

Entity *SelectDeathmatchSpawnPoint( void ) {
	if ( DM_FLAG( DF_SPAWN_FARTHEST ) ) {
		return SelectFarthestDeathmatchSpawnPoint();
	} else {
		return SelectRandomDeathmatchSpawnPoint();
	}
}

/*
===========
SelectSpawnPoint

Chooses a player start, deathmatch start, etc
============
*/
void SelectSpawnPoint( Vector &org, Vector &ang, str &thread ) {
	Entity *spot = NULL;

	if ( deathmatch->integer ) {
		spot = SelectDeathmatchSpawnPoint();
	}

	// find a single player start spot
	if ( !spot ) {
		while ( ( spot = G_FindClass( spot, "info_player_start" ) ) != NULL ) {
			if ( level.spawnpoint.icmp( spot->TargetName() ) == 0 ) {
				break;
			}
		}

		if ( !spot && !level.spawnpoint.length() ) {
			// there wasn't a spawnpoint without a target, so use any
			spot = G_FindClass( NULL, "info_player_start" );
		}

		if ( !spot ) {
			gi.Error( ERR_DROP, "No player spawn position named '%s'.  Can't spawn player.\n", level.spawnpoint.c_str() );
		}
	}

	org = spot->origin;
	ang = spot->angles;
	//
	// see if we have a thread
	//
	if ( spot->isSubclassOf( PlayerStart ) ) {
		thread = ( (PlayerStart *)spot )->getThread();
	}
}

/*
=============
M_CheckBottom

Returns false if any part of the bottom of the entity is off an edge that
is not a staircase.

=============
*/
int c_yes, c_no;

qboolean M_CheckBottom( Entity *ent ) {
	Vector  mins, maxs, start, stop;
	trace_t trace;
	int     x, y;
	float   mid, bottom;

	mins = ent->origin + ent->mins * 0.5;
	maxs = ent->origin + ent->maxs * 0.5;

	// if all of the points under the corners are solid world, don't bother
	// with the tougher checks
	// the corners must be within 16 of the midpoint
	start[2] = mins[2] - 1;

#ifdef ALICE_VITA
	if ( !gi.SolidFoot( mins, maxs, start[2] ) ) goto realcheck;
#else
	for ( x = 0; x <= 1; x++ ) {
		for ( y = 0; y <= 1; y++ ) {
			start[0] = x ? maxs[0] : mins[0];
			start[1] = y ? maxs[1] : mins[1];
			if ( gi.pointcontents( start, 0 ) != CONTENTS_SOLID ) {
				goto realcheck;
			}
		}
	}
#endif

	c_yes++;
	return qtrue; // we got out easy

realcheck:

	c_no++;

	//
	// check it for real...
	//
	start[2] = mins[2];

	// the midpoint must be within 16 of the bottom
	start[0] = stop[0] = ( mins[0] + maxs[0] ) * 0.5;
	start[1] = stop[1] = ( mins[1] + maxs[1] ) * 0.5;
	stop[2] = start[2] - 3 * STEPSIZE; //2 * STEPSIZE;

	trace = G_Trace( start, vec_zero, vec_zero, stop, ent, MASK_MONSTERSOLID, qfalse, "M_CheckBottom 1" );

	if ( trace.fraction == 1.0 ) {
		return qfalse;
	}

	mid = bottom = trace.endpos[2];

	// the corners must be within 16 of the midpoint
	for ( x = 0; x <= 1; x++ ) {
		for ( y = 0; y <= 1; y++ ) {
			start[0] = stop[0] = x ? maxs[0] : mins[0];
			start[1] = stop[1] = y ? maxs[1] : mins[1];

			trace = G_Trace( start, vec_zero, vec_zero, stop, ent, MASK_MONSTERSOLID, qfalse, "M_CheckBottom 2" );

			if ( trace.fraction != 1.0 && trace.endpos[2] > bottom ) {
				bottom = trace.endpos[2];
			}

			if ( trace.fraction == 1.0 || mid - trace.endpos[2] > STEPSIZE ) {
				return qfalse;
			}
		}
	}

	c_yes++;
	return qtrue;
}

Entity *G_FindClass( Entity *ent, const char *classname ) {
	int        entnum;
	gentity_t *from;

	if ( ent ) {
		entnum = ent->entnum;
	} else {
		entnum = -1;
	}

	for ( from = &g_entities[entnum + 1]; from < &g_entities[globals.num_entities]; from++ ) {
		if ( !from->inuse ) {
			continue;
		}
		if ( !Q_stricmp( from->entity->getClassID(), classname ) ) {
			return from->entity;
		}
	}

	return NULL;
}

Entity *G_FindTarget( Entity *ent, const char *name ) {
	Entity *next;

	if ( name && name[0] ) {
		next = world->GetNextEntity( str( name ), ent );
		if ( next ) {
			return next;
		}
	}

	return NULL;
}

Entity *G_NextEntity( Entity *ent ) {
	gentity_t *from;

	if ( !g_entities ) {
		return NULL;
	}

	if ( !ent ) {
		from = g_entities;
	} else {
		from = ent->edict + 1;
	}

	if ( !from ) {
		return NULL;
	}

	for ( ; from < &g_entities[globals.num_entities]; from++ ) {
		if ( !from->inuse || !from->entity ) {
			continue;
		}

		return from->entity;
	}

	return NULL;
}

//
// QuakeEd only writes a single float for angles (bad idea), so up and down are
// just constant angles.
//
Vector G_GetMovedir( float angle ) {
	if ( angle == -1 ) {
		return Vector( 0, 0, 1 );
	} else if ( angle == -2 ) {
		return Vector( 0, 0, -1 );
	}

	angle *= ( M_PI * 2 / 360 );
	return Vector( cos( angle ), sin( angle ), 0 );
}

void G_GetMovedir( float angle, vec3_t movedir ) {
	if ( angle == -1 ) {
		VectorSet( movedir, 0, 0, 1 );
	} else if ( angle == -2 ) {
		VectorSet( movedir, 0, 0, -1 );
	}

	angle *= ( M_PI * 2 / 360 );
	movedir[0] = cos( angle );
	movedir[1] = sin( angle );
	movedir[2] = 0;
}

/*
=================
KillBox

Kills all entities that would touch the proposed new positioning
of ent.  Ent should be unlinked before calling this!
=================
*/
qboolean KillBox( Entity *ent ) {
	int        i;
	int        num;
	int        touch[MAX_GENTITIES];
	gentity_t *hit;
	Vector     min;
	Vector     max;
	int        fail;

	fail = 0;

	min = ent->origin + ent->mins;
	max = ent->origin + ent->maxs;

	num = gi.AreaEntities( min, max, touch, MAX_GENTITIES );

	for ( i = 0; i < num; i++ ) {
		hit = &g_entities[touch[i]];

		if ( !hit->inuse || ( hit->entity == ent ) || !hit->entity || ( hit->entity == world ) || ( !hit->entity->edict->solid ) ) {
			continue;
		}

		hit->entity->Damage( ent, ent, hit->entity->health + 100000, ent->origin, vec_zero, vec_zero,
			0, DAMAGE_NO_PROTECTION, MOD_TELEFRAG );

		//
		// if we didn't kill it, fail
		//
		if ( hit->entity->getSolidType() != SOLID_NOT ) {
			fail++;
		}
	}

	//
	// all clear
	//
	return (qboolean)!fail;
}

qboolean IsNumeric( const char *str ) {
	int      len;
	int      i;
	qboolean dot;

	if ( *str == '-' ) {
		str++;
	}

	dot = qfalse;
	len = strlen( str );
	for ( i = 0; i < len; i++ ) {
		if ( !isdigit( str[i] ) ) {
			if ( ( str[i] == '.' ) && !dot ) {
				dot = qtrue;
				continue;
			}
			return qfalse;
		}
	}

	return qtrue;
}

/*
=================
findradius

Returns entities that have origins within a spherical area

findradius (org, radius)
=================
*/
Entity *findradius( Entity *startent, Vector org, float rad ) {
	Vector     eorg;
	gentity_t *from;
	float      r2, distance;

	if ( !startent ) {
		from = active_edicts.next;
	} else {
		from = startent->edict->next;
	}

	assert( from );
	if ( !from ) {
		return NULL;
	}

	assert( ( from == &active_edicts ) || ( from->inuse ) );

	// square the radius so that we don't have to do a square root
	r2 = rad * rad;

	for ( ; from != &active_edicts; from = from->next ) {
		assert( from->inuse );
		assert( from->entity );

		eorg = org - from->entity->centroid;

		// dot product returns length squared
		distance = eorg * eorg;

		if ( distance <= r2 ) {
			return from->entity;
		} else {
			// subtract the object's own radius from this distance
			distance -= from->radius2;
			if ( distance <= r2 ) {
				return from->entity;
			}
		}
	}

	return NULL;
}

Entity *findclassradius( Entity *startent, Vector org, float rad, const char *classname ) {
	Vector     eorg;
	gentity_t *from;
	float      r2, distance;

	if ( !startent ) {
		from = active_edicts.next;
	} else {
		from = startent->edict->next;
	}

	if ( !from ) {
		return NULL;
	}

	// square the radius so that we don't have to do a square root
	r2 = rad * rad;

	for ( ; from != &active_edicts; from = from->next ) {
		eorg = org - from->entity->centroid;

		// dot product returns length squared
		distance = eorg * eorg;

		if ( distance <= r2 ) {
			if ( !Q_stricmp( from->entity->getClassID(), classname ) ) {
				return from->entity;
			}
		} else {
			// subtract the object's own radius from this distance
			distance -= from->radius2;
			if ( distance <= r2 ) {
				return from->entity;
			}
		}
	}

	return NULL;
}

/*
=================
findclientinradius

Returns clients that have origins within a spherical area

findclientinradius (org, radius)
=================
*/
Entity *findclientsinradius( Entity *startent, Vector org, float rad ) {
	Vector     eorg;
	gentity_t *ed;
	float      r2;
	int        i;

	// square the radius so that we don't have to do a square root
	r2 = rad * rad;

	if ( !startent ) {
		i = 0;
	} else {
		i = startent->entnum + 1;
	}

	for ( ; i < game.maxclients; i++ ) {
		ed = &g_entities[i];

		if ( !ed->inuse || !ed->entity ) {
			continue;
		}

		eorg = org - ed->entity->centroid;

		// dot product returns length squared
		if ( ( eorg * eorg ) <= r2 ) {
			return ed->entity;
		}
	}

	return NULL;
}

Vector G_CalculateImpulse( Vector start, Vector end, float speed, float gravity ) {
	float  traveltime, vertical_speed;
	Vector dir, xydir, velocity;

	dir = end - start;
	xydir = dir;
	xydir.z = 0;
	traveltime = xydir.length() / speed;
	vertical_speed = ( dir.z / traveltime ) + ( 0.5f * gravity * sv_gravity->value * traveltime );
	xydir.normalize();

	velocity = speed * xydir;
	velocity.z = vertical_speed;
	return velocity;
}

Vector G_PredictPosition( Vector start, Vector target, Vector targetvelocity, float speed ) {
	Vector projected;
	float  traveltime;
	Vector dir, xydir;

	dir = target - start;
	xydir = dir;
	xydir.z = 0;
	traveltime = xydir.length() / speed;
	projected = target + ( targetvelocity * traveltime );

	return projected;
}

char *ClientTeam( gentity_t *ent ) {
	static char value[512];

	value[0] = 0;

	if ( !ent->client )
		return value;

	if ( DM_FLAG( DF_MODELTEAMS ) )
		Q_strncpyz( value, Info_ValueForKey( ent->client->pers.userinfo, "model" ), sizeof( value ) );
	else if ( DM_FLAG( DF_SKINTEAMS ) )
		Q_strncpyz( value, Info_ValueForKey( ent->client->pers.userinfo, "skin" ), sizeof( value ) );

	COM_StripExtension( value, value );

	return ( value );
}

qboolean OnSameTeam( Entity *ent1, Entity *ent2 ) {
	char ent1Team[512];
	char ent2Team[512];

	if ( !DM_FLAG( DF_MODELTEAMS | DF_SKINTEAMS ) )
		return qfalse;

	strcpy( ent1Team, ClientTeam( ent1->edict ) );
	strcpy( ent2Team, ClientTeam( ent2->edict ) );

	if ( !strcmp( ent1Team, ent2Team ) )
		return qtrue;

	return qfalse;
}

/*
==============
G_LoadAndExecScript

Like the man says...
==============
*/
qboolean G_LoadAndExecScript( const char *filename, const char *label, qboolean quiet ) {
	CThread *pThread;

	if ( gi.FS_ReadFile( filename, NULL, quiet ) != -1 ) {
		pThread = Director.CreateThread( label );
		if ( pThread ) {
			// start right away
			pThread->Start();
			return qtrue;
		} else {
			gi.DPrintf( "G_LoadAndExecScript : %s could not create thread.\n", filename );
			return qfalse;
		}
	}

	return qfalse;
}

CThread *ExecuteThread( str thread_name, qboolean start ) {
	CThread *pThread;

	if ( thread_name.length() ) {
		pThread = Director.CreateThread( thread_name.c_str() );
		if ( pThread ) {
			if ( start ) {
				// start right away
				pThread->Start();
			}
		} else {
			gi.DPrintf( "StartThread::unable to go to %s\n", thread_name.c_str() );
			return NULL;
		}
		return pThread;
	}
	return NULL;
}

#if defined(ALICE_VITA) && !defined(ARCHIVE_USE_TYPES)
// The v1 writer visits these runs in declaration order. Copy their object
// representations directly on the little-endian Vita. No pointers, padding
// or unsaved fields (number, loopSound, areanum, entity, radius2) may enter
// the stream. The reader still uses the individual fields and validators.
static void G_WriteEdict( Archiver &arc, gentity_t *edict ) {
	static_assert( sizeof( int ) == 4 &&
	               sizeof( solid_t ) == 4 && sizeof( qboolean ) == 4 &&
	               sizeof( bonemod_t ) == 9 * 4, "archive v1 field sizes" );
	constexpr size_t beforeSound = offsetof( entityState_t, loopSound ) - offsetof( entityState_t, eType );
	constexpr size_t afterSound = sizeof( entityState_t ) - offsetof( entityState_t, loopSoundVolume );
	constexpr size_t bounds = offsetof( gentity_t, areanum ) - offsetof( gentity_t, mins );
	constexpr size_t pose = offsetof( gentity_t, solid ) + sizeof( solid_t ) - offsetof( gentity_t, currentOrigin );
	static_assert( beforeSound == 18 * 4 + 2 * sizeof( trajectory_t ) &&
	               afterSound == (37 + 9 * NUM_BONE_CONTROLLERS) * 4 + MAX_MODEL_SURFACES &&
	               bounds == 17 * 4 && pose == 8 * 4 &&
	               offsetof( gentity_t, radius2 ) - offsetof( gentity_t, freetime ) == 8,
	               "archive v1 requires contiguous edict runs" );

	if ( edict->client ) arc.ArchiveRaw( edict->client, sizeof( *edict->client ) );

	byte *state = reinterpret_cast<byte *>( &edict->s );
	arc.ArchiveRaw( state + offsetof( entityState_t, eType ), beforeSound );
	char *sound = edict->s.loopSound ? gi.getConfigstring( CS_SOUNDS + edict->s.loopSound ) : NULL;
	uint32_t soundLength = sound ? strlen( sound ) : 0;
	arc.ArchiveRaw( &soundLength, sizeof( soundLength ) );
	if ( soundLength ) arc.ArchiveRaw( sound, soundLength );
	arc.ArchiveRaw( state + offsetof( entityState_t, loopSoundVolume ), afterSound );
	arc.ArchiveInteger( &edict->svflags );

	byte *data = reinterpret_cast<byte *>( edict );
	arc.ArchiveRaw( data + offsetof( gentity_t, mins ), bounds );
	arc.ArchiveRaw( data + offsetof( gentity_t, currentOrigin ), pose );
	arc.ArchiveRaw( data + offsetof( gentity_t, freetime ), 8 );

	uint32_t nameLength = strlen( edict->entname );
	arc.ArchiveRaw( &nameLength, sizeof( nameLength ) );
	if ( nameLength ) arc.ArchiveRaw( edict->entname, nameLength );
	// Preserve the original strncpy's zero padding, including the untouched
	// final byte. The prefix is already present in the destination.
	if ( nameLength < sizeof( edict->entname ) - 1 )
		memset( edict->entname + nameLength, 0, sizeof( edict->entname ) - 1 - nameLength );
	arc.ArchiveInteger( &edict->clipmask );
}
#endif

/*
==============
G_ArchiveEdict
==============
*/
void G_ArchiveEdict( Archiver &arc, gentity_t *edict ) {
#if defined(ALICE_VITA) && !defined(ARCHIVE_USE_TYPES)
	if ( arc.Saving() ) {
		G_WriteEdict( arc, edict );
		return;
	}
#endif
	int i;
	str tempStr;

	assert( edict );

	//
	// this is written funny because it is used for both saving and loading
	//

	if ( edict->client ) {
		arc.ArchiveRaw( edict->client, sizeof( *edict->client ) );
	}

	arc.ArchiveInteger( &edict->s.eType );
	arc.ArchiveInteger( &edict->s.eFlags );

	arc.ArchiveRaw( &edict->s.pos, sizeof( edict->s.pos ) );
	arc.ArchiveRaw( &edict->s.apos, sizeof( edict->s.apos ) );

	arc.ArchiveVec3( edict->s.netorigin );
	arc.ArchiveVec3( edict->s.origin );
	arc.ArchiveVec3( edict->s.origin2 );
	arc.ArchiveVec3( edict->s.netangles );
	arc.ArchiveVec3( edict->s.angles );

	arc.ArchiveInteger( &edict->s.constantLight );

	if ( arc.Saving() ) {
		if ( edict->s.loopSound )
			tempStr = gi.getConfigstring( CS_SOUNDS + edict->s.loopSound );
		else
			tempStr = "";

		arc.ArchiveString( &tempStr );
	} else {
		arc.ArchiveString( &tempStr );

		if ( tempStr.length() )
			edict->s.loopSound = gi.soundindex( tempStr.c_str() );
		else
			edict->s.loopSound = 0;
	}

	arc.ArchiveFloat( &edict->s.loopSoundVolume );
	arc.ArchiveFloat( &edict->s.loopSoundMinDist );

	arc.ArchiveInteger( &edict->s.parent );
	arc.ArchiveInteger( &edict->s.tag_num );
	arc.ArchiveBoolean( &edict->s.attach_use_angles );
	arc.ArchiveVec3( edict->s.attach_offset );

	arc.ArchiveInteger( &edict->s.modelindex );
	arc.ArchiveInteger( &edict->s.skinNum );
	arc.ArchiveInteger( &edict->s.anim );
	arc.ArchiveInteger( &edict->s.frame );

	arc.ArchiveInteger( &edict->s.crossblend_time );

	arc.ArchiveInteger( &edict->s.torso_anim );
	arc.ArchiveInteger( &edict->s.torso_frame );
	arc.ArchiveInteger( &edict->s.torso_crossblend_time );

	for ( i = 0; i < NUM_BONE_CONTROLLERS; i++ ) {
		arc.ArchiveInteger( &edict->s.bonemod[i].tag );
		arc.ArchiveVec3( edict->s.bonemod[i].angles );
		arc.ArchiveVec4( edict->s.bonemod[i].quat );
		arc.ArchiveFloat( &edict->s.bonemod[i].scale );
	}

	arc.ArchiveRaw( &edict->s.surfaces, sizeof( edict->s.surfaces ) );

	arc.ArchiveInteger( &edict->s.clientNum );
	arc.ArchiveInteger( &edict->s.groundEntityNum );
	arc.ArchiveInteger( &edict->s.solid );

	arc.ArchiveFloat( &edict->s.scale );
	arc.ArchiveFloat( &edict->s.alpha );
	arc.ArchiveInteger( &edict->s.renderfx );
	arc.ArchiveInteger( &edict->s.renderfx2 );
	arc.ArchiveInteger( &edict->s.bindparent );
	if ( arc.Loading() && ( ( (unsigned)edict->s.parent >= MAX_GENTITIES ) || ( (unsigned)edict->s.bindparent >= MAX_GENTITIES ) ) ) {
		arc.FileError( "Invalid entity parent." );
	}
	arc.ArchiveVec4( edict->s.quat );
	arc.ArchiveRaw( &edict->s.mat, sizeof( edict->s.mat ) );

	arc.ArchiveInteger( &edict->svflags );

	arc.ArchiveVec3( edict->mins );
	arc.ArchiveVec3( edict->maxs );
	arc.ArchiveInteger( &edict->contents );
	arc.ArchiveVec3( edict->absmin );
	arc.ArchiveVec3( edict->absmax );
	arc.ArchiveFloat( &edict->radius );
	if ( !arc.Saving() ) {
		edict->radius2 = edict->radius * edict->radius;
	}

	arc.ArchiveVec3( edict->centroid );

	arc.ArchiveVec3( edict->currentOrigin );
	arc.ArchiveVec3( edict->currentAngles );

	arc.ArchiveInteger( &edict->ownerNum );
	ArchiveEnum( edict->solid, solid_t );
	arc.ArchiveFloat( &edict->freetime );
	arc.ArchiveFloat( &edict->spawntime );

	tempStr = str( edict->entname );
	arc.ArchiveString( &tempStr );
	strncpy( edict->entname, tempStr.c_str(), sizeof( edict->entname ) - 1 );

	arc.ArchiveInteger( &edict->clipmask );

	if ( arc.Loading() ) {
		gi.linkentity( edict );
	}
}

/*
=========================================================================

model / sound configstring indexes

=========================================================================
*/

/*
=======================
G_FindConfigstringIndex
=======================
*/
int G_FindConfigstringIndex( char *name, int start, int max, qboolean create ) {
	int   i;
	char *s;

	if ( !name || !name[0] ) {
		return 0;
	}

	for ( i = 1; i < max; i++ ) {
		s = gi.getConfigstring( start + i );
		if ( !s || !s[0] ) {
			break;
		}
		if ( !strcmp( s, name ) ) {
			return i;
		}
	}

	if ( !create ) {
		return 0;
	}

	if ( i == max ) {
		gi.Error( ERR_DROP, "G_FindConfigstringIndex: overflow" );
	}

	gi.setConfigstring( start + i, name );
	return i;
}

int G_ModelIndex( char *name ) {
	return G_FindConfigstringIndex( name, CS_MODELS, MAX_MODELS, qtrue );
}

int G_SoundIndex( char *name ) {
	return G_FindConfigstringIndex( name, CS_SOUNDS, MAX_SOUNDS, qtrue );
}

/*
===============
G_SetTrajectory

Sets the pos trajectory for a fixed position
===============
*/
void G_SetTrajectory( gentity_t *ent, vec3_t org ) {
	VectorCopy( org, ent->s.pos.trBase );
	ent->s.pos.trType = TR_STATIONARY;
	ent->s.pos.trTime = 0;
	ent->s.pos.trDuration = 0;
	VectorClear( ent->s.pos.trDelta );

	VectorCopy( org, ent->currentOrigin );
	VectorCopy( org, ent->s.origin );
}

/*
===============
G_SetConstantLight

Sets the encoded constant light parameter for entities
===============
*/
void G_SetConstantLight( int *constantlight, float *red, float *green, float *blue, float *radius, int *lightStyle ) {
	int ir, ig, ib, iradius;

	if ( !constantlight )
		return;

	ir = ( *constantlight ) & 255;
	ig = ( ( *constantlight ) >> 8 ) & 255;
	ib = ( ( *constantlight ) >> 16 ) & 255;
	iradius = ( ( *constantlight ) >> 24 ) & 255;

	if ( red ) {
		ir = *red * 255;
		if ( ir > 255 )
			ir = 255;
	}

	if ( green ) {
		ig = *green * 255;
		if ( ig > 255 )
			ig = 255;
	}

	if ( blue ) {
		ib = *blue * 255;
		if ( ib > 255 )
			ib = 255;
	}

	if ( radius ) {
		iradius = *radius / CONSTANTLIGHT_RADIUS_SCALE;
		if ( iradius > 255 )
			iradius = 255;
	}

	if ( lightStyle ) {
		ir = *lightStyle;
		if ( ir > 255 )
			ir = 255;
	}
	*constantlight = ( ir ) + ( ig << 8 ) + ( ib << 16 ) + ( iradius << 24 );
}

//
// caching commands
//
int modelIndex( const char *mdl ) {
	str name;

	assert( mdl );

	if ( !mdl ) {
		return 0;
	}

	// Prepend 'models/' to make things easier
	if ( !strchr( mdl, '*' ) && !strchr( mdl, '\\' ) && !strchr( mdl, '/' ) ) {
		name = "models/";
	}

	name += mdl;

	return gi.modelindex( name.c_str() );
}

#ifdef ALICE_VITA
// A Spawn may be activated much later. Prepare only data already named by
// this actor, without creating an entity, running its init commands or
// publishing any extra model configstrings.
static void CacheSpawnActor( int index ) {
	tiki_cmd_t cmds;
	if ( !gi.InitCommands( index, &cmds ) )
		return;

	bool actor = false;
	const char *file = NULL;
	for ( int i = 0; i < cmds.num_cmds; ++i ) {
		const tiki_singlecmd_t &c = cmds.cmds[i];
		if ( c.num_args < 2 )
			continue;
		if ( !Q_stricmp( c.args[0], "classname" ) )
			actor = !Q_stricmp( c.args[1], "actor" );
		else if ( !Q_stricmp( c.args[0], "statemap" ) )
			file = c.args[1];
	}
	if ( actor && file && !strncmp( file, "ai/", 3 ) &&
	     strlen( file ) > 6 && !Q_stricmp( file + strlen( file ) - 3, ".st" ) ) {
		// Prime the same cache as Actor::LoadStateMap. Evaluating conditions
		// and installing the actor's private copy still happen at spawn.
		CacheStatemap( file, (Condition<Class> *)Actor::Conditions );
	}
}

// Warm a spawner's AI statemap after loading a savegame without registering
// any model configstrings, touching TIKI handles, or spawning entities.
void Vita_CacheSpawnStatemapByModel( const char *modelname ) {
	if ( !modelname || !modelname[0] )
		return;
	str path;
	if ( !strchr( modelname, '/' ) && !strchr( modelname, '\\' ) )
		path = "models/";
	path += modelname;
	if ( path.length() < 5 || Q_stricmp( path.c_str() + path.length() - 4, ".tik" ) )
		return;

	void *buf = NULL;
	int len = gi.FS_ReadFile( path.c_str(), &buf, qtrue );
	if ( len <= 0 || !buf )
		return;

	const char *text = (const char *)buf;
	const char *end = text + len;
	bool isActor = false;
	char stFile[MAX_QPATH];
	stFile[0] = '\0';

	while ( text < end ) {
		while ( text < end && ( *text == ' ' || *text == '\t' || *text == '\r' || *text == '\n' ) )
			++text;
		if ( text >= end )
			break;
		if ( text + 1 < end && text[0] == '/' && text[1] == '/' ) {
			while ( text < end && *text != '\n' ) ++text;
			continue;
		}
		if ( text + 1 < end && text[0] == '/' && text[1] == '*' ) {
			text += 2;
			while ( text + 1 < end && !( text[0] == '*' && text[1] == '/' ) ) ++text;
			if ( text + 1 < end ) text += 2;
			continue;
		}
		const char *tokStart = text;
		while ( text < end && *text != ' ' && *text != '\t' && *text != '\r' && *text != '\n' &&
		        *text != '{' && *text != '}' )
			++text;
		size_t tokLen = (size_t)( text - tokStart );
		if ( tokLen == 0 ) {
			++text;
			continue;
		}
		if ( ( tokLen == 9 && !Q_stricmpn( tokStart, "classname", 9 ) ) ||
		     ( tokLen == 8 && !Q_stricmpn( tokStart, "statemap", 8 ) ) ) {
			bool wantClass = ( tokLen == 9 );
			while ( text < end && ( *text == ' ' || *text == '\t' ) ) ++text;
			if ( text < end && *text == '"' ) ++text;
			const char *argStart = text;
			while ( text < end && *text != ' ' && *text != '\t' && *text != '\r' && *text != '\n' && *text != '"' )
				++text;
			size_t argLen = (size_t)( text - argStart );
			if ( wantClass ) {
				if ( argLen == 5 && !Q_stricmpn( argStart, "actor", 5 ) )
					isActor = true;
			} else if ( argLen > 6 && argLen < sizeof( stFile ) &&
			            !Q_stricmpn( argStart, "ai/", 3 ) &&
			            !Q_stricmpn( argStart + argLen - 3, ".st", 3 ) ) {
				memcpy( stFile, argStart, argLen );
				stFile[argLen] = '\0';
			}
		}
	}

	gi.FS_FreeFile( buf );
	if ( isActor && stFile[0] ) {
		CacheStatemap( stFile, (Condition<Class> *)Actor::Conditions );
	}
}
#endif

void CacheResource( const char *stuff, Entity *ent ) {
	str real_stuff;

	if ( !stuff )
		return;

	if ( !strchr( stuff, '.' ) ) {
		// must be a global alias
		stuff = gi.GlobalAlias_FindRandom( stuff );
		if ( !stuff ) {
			return;
		}
	}

	real_stuff = stuff;
	real_stuff.tolower();

	if ( strstr( real_stuff.c_str(), ".wav" ) ) {
		gi.soundindex( real_stuff.c_str() );
	} else if ( strstr( real_stuff.c_str(), ".mp3" ) ) {
		gi.soundindex( real_stuff.c_str() );
	} else if ( strstr( real_stuff.c_str(), ".tik" ) ) {
		int index;

		index = modelIndex( real_stuff.c_str() );

		if ( index > 0 && ent ) {
			ent->ProcessInitCommands( index, qtrue );
#ifdef ALICE_VITA
			if ( !level.framenum && !LoadingSavegame && ent->isSubclassOf( Spawn ) )
				CacheSpawnActor( index );
#endif
		}
	} else if ( strstr( real_stuff.c_str(), ".spr" ) ) {
		gi.modelindex( real_stuff.c_str() );
	} else if ( strstr( real_stuff.c_str(), ".st" ) ) {
		if ( strncmp( real_stuff.c_str(), "ai/", 3 ) == 0 ) {
			Actor *actor = new Actor;
			CacheStatemap( stuff, (Condition<Class> *)actor->Conditions );
			delete actor;
		}
	}
}

void ChangeMusic( const char *current, const char *fallback, qboolean force ) {
	int        j;
	gentity_t *other;

	if ( current || fallback ) {
		for ( j = 0; j < game.maxclients; j++ ) {
			other = &g_entities[j];
			if ( other->inuse && other->client ) {
				Player *client;

				client = (Player *)other->entity;
				client->ChangeMusic( current, fallback, force );
			}
		}
		if ( current && fallback ) {
			gi.DPrintf( "music set to %s with fallback %s\n", current, fallback );
		}
	}
}

void ChangeMusicVolume( float volume, float fade_time ) {
	int        j;
	gentity_t *other;

	for ( j = 0; j < game.maxclients; j++ ) {
		other = &g_entities[j];
		if ( other->inuse && other->client ) {
			Player *client;

			client = (Player *)other->entity;
			client->ChangeMusicVolume( volume, fade_time );
		}
	}
	gi.DPrintf( "music volume set to %.2f, fade time %.2f\n", volume, fade_time );
}

void RestoreMusicVolume( float fade_time ) {
	int        j;
	gentity_t *other;

	for ( j = 0; j < game.maxclients; j++ ) {
		other = &g_entities[j];
		if ( other->inuse && other->client ) {
			Player *client;

			client = (Player *)other->entity;
			client->RestoreMusicVolume( fade_time );
		}
	}
}

void ChangeSoundtrack( const char *soundtrack ) {
	level.saved_soundtrack = level.current_soundtrack;
	level.current_soundtrack = soundtrack;

	gi.setConfigstring( CS_SOUNDTRACK, soundtrack );
	gi.DPrintf( "soundtrack switched to %s.\n", soundtrack );
}

void RestoreSoundtrack( void ) {
	if ( level.saved_soundtrack.length() ) {
		level.current_soundtrack = level.saved_soundtrack;
		level.saved_soundtrack = "";
		gi.setConfigstring( CS_SOUNDTRACK, level.current_soundtrack.c_str() );
		gi.DPrintf( "soundtrack restored %s.\n", level.current_soundtrack.c_str() );
	}
}

void G_BroadcastSound( Entity *soundent, Vector origin, float radius ) {
	Sentient *ent;
	Vector    delta;
	Event    *ev;
	str       name;
	float     r2;
	float     dist2;
	int       i;
	int       n;
#if 0
	int       count;

	count = 0;
#endif

	assert( soundent );
	if ( soundent && !( soundent->flags & FL_NOTARGET ) ) {
		r2 = radius * radius;
		n = SentientList.NumObjects();
		for ( i = 1; i <= n; i++ ) {
			ent = SentientList.ObjectAt( i );
			if ( ( ent == soundent ) || ent->deadflag ) {
				continue;
			}

			if ( ent->isSubclassOf( Actor ) ) {
				Actor *act = (Actor *)ent;

				if ( !act->IgnoreSounds() ) {
					delta = origin - ent->centroid;

					// dot product returns length squared
					dist2 = delta * delta;
					if (
						( dist2 <= r2 ) &&
						( ( soundent->edict->areanum == ent->edict->areanum ) || ( gi.AreasConnected( soundent->edict->areanum, ent->edict->areanum ) ) ) ) {
						ev = new Event( EV_HeardSound );
						ev->AddEntity( soundent );
						ev->AddVector( origin );
						ent->PostEvent( ev, 0 );
#if 0
						count++;
#endif
					}
				}
			}
		}

#if 0
		gi.DPrintf( "Broadcast event %s to %d entities\n", ev->getName(), count );
#endif
	}
}

void CloneEntity( Entity *dest, Entity *src ) {
	int i, num;

	dest->setModel( src->model );
	// don't process our init commands
	//dest->CancelEventsOfType( EV_ProcessInitCommands );
	dest->setOrigin( src->origin );
	dest->setAngles( src->angles );
	dest->setScale( src->edict->s.scale );
	dest->setAlpha( src->edict->s.alpha );
	dest->setSize( src->mins, src->maxs );
	dest->health = src->health;
	// copy the surfaces
	memcpy( dest->edict->s.surfaces, src->edict->s.surfaces, sizeof( src->edict->s.surfaces ) );
	dest->edict->s.constantLight = src->edict->s.constantLight;
	//dest->edict->s.eFlags = src->edict->s.eFlags;
	dest->edict->s.renderfx = src->edict->s.renderfx;
	dest->edict->s.renderfx2 = src->edict->s.renderfx2;
	dest->edict->s.anim = src->edict->s.anim;
	dest->edict->s.frame = src->edict->s.frame;

	num = src->numchildren;
	for ( i = 0; ( i < MAX_MODEL_CHILDREN ) && num; i++ ) {
		Entity *clone;
		Entity *child;

		// duplicate the children
		if ( src->children[i] == ENTITYNUM_NONE ) {
			continue;
		}
		child = G_GetEntity( src->children[i] );
		if ( child && child->EventPending( EV_Remove ) && child->ProcessPendingEvents() ) {
			child = G_GetEntity( src->children[i] );
		}
		if ( child ) {
			clone = new Animate;
			CloneEntity( clone, child );
			clone->attach( dest->entnum, child->edict->s.tag_num );
		}
		num--;
	}
	dest->ProcessPendingEvents();
}

weaponhand_t WeaponHandNameToNum( str side ) {
	return WEAPON_RIGHT;
}

const char *WeaponHandNumToName( weaponhand_t hand ) {
	return "righthand";
}

firemode_t WeaponModeNameToNum( str mode ) {
	if ( !mode.length() ) {
		gi.DPrintf( "WeaponModeNameToNum : Weapon mode not specified\n" );
		return FIRE_ERROR;
	}

	if ( !mode.icmp( "primary" ) ) {
		return FIRE_PRIMARY;
	}

	if ( !mode.icmp( "alternate" ) ) {
		return FIRE_ALTERNATE;
	} else {
		return (firemode_t)atoi( mode );
	}
}

void G_DebugTargets( Entity *e, str from ) {
	gi.DPrintf( "DEBUGTARGETS:%s ", from.c_str() );

	if ( e->TargetName() && strlen( e->TargetName() ) ) {
		gi.DPrintf( "Targetname=\"%s\"\n", e->TargetName() );
	} else {
		gi.DPrintf( "Targetname=\"None\"\n" );
	}

	if ( e->Target() && strlen( e->Target() ) ) {
		gi.DPrintf( "Target=\"%s\"\n", e->Target() );
	} else {
		gi.DPrintf( "Target=\"None\"\n" );
	}
}

void G_DebugDamage( float damage, Entity *victim, Entity *attacker, Entity *inflictor ) {
	gi.DPrintf( "Victim:%s Attacker:%s Inflictor:%s Damage:%f\n", victim->getClassname(), attacker->getClassname(), inflictor->getClassname(), damage );
}

void G_FadeOut( float delaytime ) {
	// Fade the screen out
	level.m_fade_color = Vector( 0, 0, 0 );
	level.m_fade_alpha = 1.0f;
	level.m_fade_time = delaytime;
	level.m_fade_time_start = delaytime;
	level.m_fade_type = fadeout;
	level.m_fade_style = alphablend;
}

void G_AutoFadeIn( void ) {
	level.m_fade_time_start = 1;
	level.m_fade_time = 1;
	level.m_fade_color[0] = 0;
	level.m_fade_color[1] = 0;
	level.m_fade_color[2] = 0;
	level.m_fade_alpha = 1;
	level.m_fade_type = fadein;
	level.m_fade_style = alphablend;
}

void G_ClearFade( void ) {
	level.m_fade_time = -1;
	level.m_fade_type = fadein;
}

void G_FadeSound( float delaytime ) {
	float time;

	// Fade the screen out
	time = delaytime * 1000;
	gi.SendServerCommand( NULL, va( "fadesound %0.2f", time ) );
}

//
// restarts the game after delaytime
//
void G_PlayerDied( float delaytime ) {
	int i;

	if ( level.died_already )
		return;

	level.died_already = qtrue;

	if ( !sv_staydead || !sv_staydead->integer ) {
		// Restart the level soon

		for ( i = 0; i < game.maxclients; i++ ) {
			if ( g_entities[i].inuse ) {
				if ( g_entities[i].entity ) {
					g_entities[i].entity->PostEvent( EV_Player_Respawn, delaytime );
				}
			}
		}

		G_FadeOut( delaytime );
		G_FadeSound( delaytime );
	}
}

void G_MissionFailed( void ) {
	// Make the music system play the failure music for this level
	ChangeMusic( "failure", "normal", qtrue );

	G_PlayerDied( 3 );

	// tell the player they f'd up
	gi.centerprintf( &g_entities[0], "@textures/menu/mission.tga" );

	level.mission_failed = qtrue;
}

void G_StartCinematic( void ) {
	level.cinematic = qtrue;
	gi.cvar_set( "sv_cinematic", "1" );
}

void G_StopCinematic( void ) {
	// clear out the skip thread
	world->skipthread = "";
	level.cinematic = qfalse;
	gi.cvar_set( "sv_cinematic", "0" );
}

qboolean M_CheckBottomAtPos( Entity *ent, vec3_t pos ) {
	vec3_t   save;
	qboolean result;

	VectorCopy( ent->origin, save );
	VectorCopy( pos, ent->origin );
	result = M_CheckBottom( ent );
	VectorCopy( save, ent->origin );

	return result;
}
