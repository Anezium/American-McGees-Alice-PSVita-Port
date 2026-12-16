//-----------------------------------------------------------------------------
//
// Copyright (C) 1998 by Ritual Entertainment, Inc.
// All rights reserved.
//
// DESCRIPTION:
// Various spawning entities

#ifndef __SPAWNERS_H__
#define __SPAWNERS_H__

#include "g_local.h"
#include "scriptslave.h"

class SpawnArgs;

class Spawn : public ScriptSlave {
private:
	str   modelname;
	str   spawntargetname;
	str   spawntarget;
	str   pickup_thread;
	str   spawnitem;
	float spawnchance;
	int   attackmode;

	void SetAngleEvent( Event *ev );
	void SetPickupThread( Event *ev );
	void ModelName( Event *ev );
	void SpawnTargetName( Event *ev );
	void SpawnTarget( Event *ev );
	void AttackMode( Event *ev );
	void SetSpawnItem( Event *ev );
	void SetSpawnChance( Event *ev );

protected:
	void         SetArgs( SpawnArgs &args );
	virtual void DoSpawn( Event *ev );

public:
	CLASS_PROTOTYPE( Spawn );

	Spawn();
	virtual void Archive( Archiver &arc );
#ifdef ALICE_VITA
	const char *GetModelName( void ) const { return modelname.c_str(); }
#endif

	friend class SafeSpawn;
};

inline void Spawn::Archive( Archiver &arc ) {
	ScriptSlave::Archive( arc );

	arc.ArchiveString( &modelname );
	arc.ArchiveString( &spawntargetname );
	arc.ArchiveString( &spawntarget );
	arc.ArchiveString( &pickup_thread );
	arc.ArchiveString( &spawnitem );
	arc.ArchiveFloat( &spawnchance );
	arc.ArchiveInteger( &attackmode );
}

class RandomSpawn : public Spawn {
private:
	float min_time;
	float max_time;

	void MinTime( Event *ev );
	void MaxTime( Event *ev );
	void ToggleSpawn( Event *ev );
	void Think( Event *ev );

public:
	CLASS_PROTOTYPE( RandomSpawn );

	RandomSpawn();
	virtual void Archive( Archiver &arc );
};

inline void RandomSpawn::Archive( Archiver &arc ) {
	Spawn::Archive( arc );

	arc.ArchiveFloat( &min_time );
	arc.ArchiveFloat( &max_time );
}

class ReSpawn : public Spawn {
protected:
	virtual void DoSpawn( Event *ev );

public:
	CLASS_PROTOTYPE( ReSpawn );
};

class SpawnOutOfSight : public Spawn {
protected:
	virtual void DoSpawn( Event *ev );

public:
	CLASS_PROTOTYPE( SpawnOutOfSight );
};

class SpawnChain : public Spawn {
protected:
	virtual void DoSpawn( Event *ev );

public:
	CLASS_PROTOTYPE( SpawnChain );
};

class SafeSpawn : public Spawn {
public:
	vec3_t spawn_mins;
	vec3_t spawn_maxs;
	int    altitude_check;

	CLASS_PROTOTYPE( SafeSpawn );

	SafeSpawn();
	void         ModelName( const char *name );
	void         ModelName( str name );
	void         SpawnTargetName( const char *name );
	void         SetSpawnAngles( Vector ang );
	void         SetSpawnPoint( Vector pos );
	qboolean     CheckSpawnPoint( void );
	virtual void DoSpawn( Event *ev );
	Entity      *ReturnSpawn( Event *ev );
	void         SetAltitudeCheck( int value );
	virtual void Archive( Archiver &arc );
};

#endif
