//-----------------------------------------------------------------------------
//
// Copyright (C) 1998 by Ritual Entertainment, Inc.
// All rights reserved.
//
// DESCRIPTION:
//

#ifndef __G_UTILS_H__
#define __G_UTILS_H__

#include "q_shared.h"
#include "vector.h"
#include "str.h"
#include "g_main.h"

class Archiver;

void G_ArchiveEdict( Archiver &arc, gentity_t *edict );

void G_AllocDebugLines( void );
void G_DeAllocDebugLines( void );

void G_TouchTriggers( Entity *ent );
void G_TouchSolids( Entity *ent );

Entity *G_FindClass( Entity *ent, const char *classname );
Entity *G_NextEntity( Entity *ent );

void G_CalcBoundsOfMove( Vector &start, Vector &end, Vector &mins, Vector &maxs, Vector *minbounds, Vector *maxbounds );

void G_ShowTrace( trace_t *trace, gentity_t *passent, const char *reason );
trace_t G_Trace( const Vector &start, const Vector &mins, const Vector &maxs, const Vector &end, Entity *passent, int contentmask, qboolean cylindrical, const char *reason );
trace_t G_Trace( vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end, gentity_t *passent, int contentmask, qboolean cylindrical, const char *reason );
trace_t G_Trace( vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end, int contentmask, qboolean cylindrical, const char *reason );
template <class Type> class Container;
void G_TraceEntities( Vector &start, Vector &mins, Vector &maxs, Vector &end, Container<Entity *> *victimlist, int contentmask );

void SelectSpawnPoint( Vector &org, Vector &angles, str &thread );

Entity *G_FindTarget( Entity *ent, const char *name );

qboolean M_CheckBottom( Entity *ent );
qboolean M_CheckBottomAtPos( Entity *ent, vec3_t pos );

Vector   G_GetMovedir( float angle );
void     G_GetMovedir( float angle, vec3_t movedir );
qboolean KillBox( Entity *ent );
qboolean IsNumeric( const char *str );

Entity *findradius( Entity *startent, Vector org, float rad );
Entity *findclientsinradius( Entity *startent, Vector org, float rad );

Vector G_CalculateImpulse( Vector start, Vector end, float speed, float gravity );
Vector G_PredictPosition( Vector start, Vector target, Vector targetvelocity, float speed );

qboolean G_LoadAndExecScript( const char *filename, const char *label = NULL, qboolean quiet = qfalse );
class CThread;
CThread *ExecuteThread( str thread_name, qboolean start = qtrue );

int      MOD_string_to_int( str immune_string );
qboolean MOD_matches( int incoming_damage, int damage_type );

void G_MissionFailed( void );
void G_FadeOut( float delaytime );
void G_FadeSound( float delaytime );
void G_PlayerDied( float delaytime );
void G_AutoFadeIn( void );
void G_ClearFade( void );
void G_StartCinematic( void );
void G_StopCinematic( void );

// copy the entity exactly including all its children
void CloneEntity( Entity *dest, Entity *src );

qboolean OnSameTeam( Entity *ent1, Entity *ent2 );

//
// caching commands
//
void CacheResource( const char *stuff, Entity *ent = NULL );
int  modelIndex( const char *mdl );
#ifdef ALICE_VITA
void Vita_CacheSpawnStatemapByModel( const char *modelname );
#endif

void G_SetTrajectory( gentity_t *ent, vec3_t org );
void G_SetConstantLight(
	int   *constantlight,
	float *red,
	float *green,
	float *blue,
	float *radius,
	int   *lightstyle = NULL );

void ChangeMusic( const char *current, const char *fallback, qboolean force );
void ChangeMusicVolume( float volume, float fade_time );
void RestoreMusicVolume( float fade_time );
void ChangeSoundtrack( const char *soundtrack );
void RestoreSoundtrack( void );

void G_BroadcastSound( Entity *ent, Vector origin, float radius );

//==================================================================
//
// Inline functions
//
//==================================================================

/*
=================
G_GetEntity

Takes an index to an entity and returns pointer to it.
=================
*/

inline Entity *G_GetEntity( int entnum ) {
	if ( ( entnum < 0 ) || ( entnum >= globals.max_entities ) ) {
		gi.Error( ERR_DROP, "G_GetEntity: %d out of valid range.", entnum );
	}

	return g_entities[entnum].entity;
}

/*
=================
G_Random

Returns a number from 0<= num < 1

random()
=================
*/

inline float G_Random( void ) {
	return ( (float)( rand() & 0x7fff ) ) / ( (float)0x8000 );
}

/*
=================
G_Random

Returns a number from 0 <= num < n

random()
=================
*/

inline float G_Random( float n ) {
	return G_Random() * n;
}

/*
=================
G_CRandom

Returns a number from -1 <= num < 1

crandom()
=================
*/

inline float G_CRandom( void ) {
	return G_Random( 2 ) - 1;
}

/*
=================
G_CRandom

Returns a number from -n <= num < n

crandom()
=================
*/

inline float G_CRandom( float n ) {
	return G_CRandom() * n;
}

/*
=================
G_FixSlashes

Converts all backslashes in a string to forward slashes.
Used to make filenames consistant.
=================
*/

inline str G_FixSlashes( const char *filename ) {
	int i;
	int len;
	str text;

	if ( filename ) {
		// Convert all forward slashes to back slashes
		text = filename;
		len = text.length();
		for ( i = 0; i < len; i++ ) {
			if ( text[i] == '\\' ) {
				text[i] = '/';
			}
		}
	}

	return text;
}

typedef enum {
	WEAPON_RIGHT,
	WEAPON_ANY,
	WEAPON_ERROR
} weaponhand_t;

#define NUM_ACTIVE_WEAPONS WEAPON_ANY

typedef enum {
	FIRE_PRIMARY,
	FIRE_ALTERNATE,
	MAX_FIREMODES,
	FIRE_ERROR
} firemode_t;

firemode_t   WeaponModeNameToNum( str mode );
const char  *WeaponHandNumToName( weaponhand_t hand );
weaponhand_t WeaponHandNameToNum( str side );
void         G_DebugTargets( Entity *e, str from );
void         G_DebugDamage( float damage, Entity *victim, Entity *attacker, Entity *inflictor );

#endif /* g_utils.h */
