//-----------------------------------------------------------------------------
//
// Copyright (C) 1997 by Ritual Entertainment, Inc.
// All rights reserved.
//
// DESCRIPTION:
// Base class for worldspawn objects.  This should be subclassed whenever
// a DLL has new game behaviour that needs to be initialized before any other
// entities are created, or before any entity thinks each frame.  Also controls
// spawning of clients.
//

#ifndef __WORLDSPAWN_H__
#define __WORLDSPAWN_H__

#include "entity.h"

class TargetList : public Class {
public:
	CLASS_PROTOTYPE( TargetList );

	Container<Entity *> list;
	str                 targetname;
	int                 listindex;

	TargetList();
	TargetList( const str &tname );
	~TargetList();
	void         AddEntity( Entity *ent );
	void         RemoveEntity( Entity *ent );
	Entity      *GetNextEntity( Entity *ent );
	virtual void Archive( Archiver &arc );
};

class World : public Entity {
private:
	Container<TargetList *> targetList;
	qboolean                world_dying;

public:
	str      skipthread;
	float    farplane_distance;
	Vector   farplane_color;
	qboolean farplane_cull;
	float    farplane_pulse_depth;
	float    farplane_pulse_frequency;
	float    sky_alpha;
	qboolean sky_portal;

	CLASS_PROTOTYPE( World );

	World();
	~World();

	void        FreeTargetList( void );
	TargetList *GetTargetList( const str &targetname, qboolean createnew = qtrue );
	TargetList *GetTargetList( int index );
	void        AddTargetEntity( str &targetname, Entity *ent );
	void        RemoveTargetEntity( str &targetname, Entity *ent );
	Entity     *GetNextEntity( const str &targetname, Entity *ent );
	void        SetSoundtrack( Event *ev );
	void        SetGravity( Event *ev );
	void        SetSkipThread( Event *ev );
	void        SetNextMap( Event *ev );
	void        SetMessage( Event *ev );
	void        SetScript( Event *ev );
	void        SetWaterColor( Event *ev );
	void        SetWaterAlpha( Event *ev );
	void        SetLavaColor( Event *ev );
	void        SetLavaAlpha( Event *ev );
	void        SetFarPlane_Color( Event *ev );
	void        SetFarPlane_Cull( Event *ev );
	void        SetFarPlane( Event *ev );
	void        SetFarPlanePulseDepth( Event *ev );
	void        SetFarPlanePulseFrequency( Event *ev );
	void        SetSkyAlpha( Event *ev );
	void        SetSkyPortal( Event *ev );
	void        UpdateConfigStrings( void );
	void        UpdateFog( void );
	void        UpdateSky( void );

	virtual void Archive( Archiver &arc );
};

inline void TargetList::Archive( Archiver &arc ) {
	int i;
	int num;

	Class::Archive( arc );

	if ( arc.Saving() ) {
		num = list.NumObjects();
	}
	arc.ArchiveInteger( &num );
	if ( arc.Loading() ) {
		list.ClearObjectList();
		list.Resize( num );
	}
	for ( i = 1; i <= num; i++ ) {
		arc.ArchiveObjectPointer( (Class **)list.AddressOfObjectAt( i ) );
	}
	arc.ArchiveString( &targetname );
	arc.ArchiveInteger( &listindex );
}

inline void World::Archive( Archiver &arc ) {
	TargetList *targetlist;
	int         i;
	int         num;

	if ( arc.Loading() ) {
		FreeTargetList();
	}

	Entity::Archive( arc );

	arc.ArchiveBoolean( &world_dying );
	arc.ArchiveString( &skipthread );
	arc.ArchiveFloat( &farplane_distance );
	arc.ArchiveVector( &farplane_color );
	arc.ArchiveBoolean( &farplane_cull );
	arc.ArchiveFloat( &farplane_pulse_depth );
	arc.ArchiveFloat( &farplane_pulse_frequency );
	arc.ArchiveFloat( &sky_alpha );
	arc.ArchiveBoolean( &sky_portal );

	if ( arc.Saving() ) {
		num = targetList.NumObjects();
	}
	arc.ArchiveInteger( &num );
	for ( i = 1; i <= num; i++ ) {
		if ( arc.Saving() ) {
			targetlist = targetList.ObjectAt( i );
		} else {
			targetlist = new TargetList;
			targetList.AddObject( targetlist );
		}
		arc.ArchiveObject( targetlist );
	}

	if ( arc.Loading() ) {
		UpdateConfigStrings();
		UpdateFog();
		UpdateSky();
	}
}

inline TargetList *World::GetTargetList( int index ) {
	return targetList.ObjectAt( index );
}

typedef SafePtr<World> WorldPtr;
extern WorldPtr world;

#endif /* worldspawn.h */
