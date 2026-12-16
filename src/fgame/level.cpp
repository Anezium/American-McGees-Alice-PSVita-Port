//-----------------------------------------------------------------------------
//
// Copyright (C) 1999 by Ritual Entertainment, Inc.
// All rights reserved.
//
// DESCRIPTION:
//

#include "level.h"
#include "entity.h"
#include "g_spawn.h"
#include "game.h"
#include "animate.h"
#include "characterstate.h"
#include "navigate.h"
#include "gravpath.h"
#include "scriptmaster.h"
#include "globalcmd.h"
#include "dialog.h"
#include "player.h"
#ifdef ALICE_VITA
#include "spawners.h"
#endif

Level::Level() {
	Init();
}

void Level::Init( void ) {
	time = 0;
	frametime = 0;
	dead_time_end = 0;
	last_blood_spurt_time = 0;

	spawn_entnum = -1;

	restart = qfalse;

	framenum = 0;
	boss_level = qfalse;

	level_name = "";
	mapname = "";
	spawnpoint = "";
	nextmap = "";

	playerfrozen = qfalse;
	intermissiontime = 0;
	exitintermission = 0;

	next_edict = NULL;

	total_secrets = 0;
	found_secrets = 0;

	memset( &impact_trace, 0, sizeof( impact_trace ) );

	earthquake = 0;

	cinematic = qfalse;
	ai_on = qtrue;

	mission_failed = qfalse;
	died_already = qfalse;
	near_exit = qfalse;

	water_color = vec_zero;
	lava_color = vec_zero;
	water_alpha = lava_alpha = 0;

	saved_soundtrack = "";
	current_soundtrack = "";

	consoleThread = NULL;

	// clear out automatic cameras
	automatic_cameras.ClearObjectList();

	m_fade_time_start = 0;
	m_fade_time = -1;
	m_fade_color = vec_zero;
	m_fade_alpha = 0;
	m_fade_style = additive;
	m_fade_type = fadein;
	m_letterbox_fraction = 0;
	m_letterbox_time = -1;
	m_letterbox_time_start = 0;
	m_letterbox_dir = letterbox_out;
}

int g_inLevelCleanUp;

void Level::CleanUp( void ) {
	ClearCachedStatemaps();

	PathManager.SavePaths();

	assert( active_edicts.next );
	assert( active_edicts.next->prev == &active_edicts );
	assert( active_edicts.prev );
	assert( active_edicts.prev->next == &active_edicts );
	assert( free_edicts.next );
	assert( free_edicts.next->prev == &free_edicts );
	assert( free_edicts.prev );
	assert( free_edicts.prev->next == &free_edicts );

	g_inLevelCleanUp = 1;
	while ( active_edicts.next != &active_edicts ) {
		assert( active_edicts.next != &free_edicts );
		assert( active_edicts.prev != &free_edicts );

		assert( active_edicts.next );
		assert( active_edicts.next->prev == &active_edicts );
		assert( active_edicts.prev );
		assert( active_edicts.prev->next == &active_edicts );
		assert( free_edicts.next );
		assert( free_edicts.next->prev == &free_edicts );
		assert( free_edicts.prev );
		assert( free_edicts.prev->next == &free_edicts );

		if ( active_edicts.next->entity ) {
			delete active_edicts.next->entity;
		} else {
			FreeEdict( active_edicts.next );
		}
	}
	g_inLevelCleanUp = 0;

	earthquake = 0;

	cinematic = qfalse;
	ai_on = qtrue;

	mission_failed = qfalse;
	died_already = qfalse;
	near_exit = qfalse;

	globals.num_entities = game.maxclients + 1;

	// clear up all AI node information
	AI_ResetNodes();

	// Reset the gravity paths
	gravPathManager.Reset();

	if ( consoleThread ) {
		Director.KillThread( consoleThread->ThreadNum() );
		consoleThread = NULL;
	}

	// close all the scripts
	Director.CloseScript();

	// invalidate player readiness
	Director.PlayerNotReady();

	// clear out automatic cameras
	automatic_cameras.ClearObjectList();

	// clearout any waiting events
	L_ClearEventList();

	ResetEdicts();

	gi.cvar_set( "timescale", "1" );

	// Reset the boss health cvar
	gi.cvar_set( "bosshealth", "0" );
}

Level level;

CLASS_DECLARATION( Class, Level, NULL ) {
	{ NULL, NULL }
};
/*
==============
ResetEdicts
==============
*/
void Level::ResetEdicts( void ) {
	int i;

	memset( g_entities, 0, game.maxentities * sizeof( g_entities[0] ) );

	// Add all the edicts to the free list
	LL_Reset( &free_edicts, next, prev );
	LL_Reset( &active_edicts, next, prev );
	for ( i = 0; i < game.maxentities; i++ ) {
		LL_Add( &free_edicts, &g_entities[i], next, prev );
	}

	for ( i = 0; i < game.maxclients; i++ ) {
		// set client fields on player ents
		g_entities[i].client = game.clients + i;

		G_InitClientPersistant( &game.clients[i] );
	}

	globals.num_entities = game.maxclients;
}

/*
==============
Start

Does all post-spawning setup.  This is NOT called for savegames.
==============
*/
void Level::Start( void ) {
	CThread *thread;

	FindTeams();
	gi.UpdateLoadingScreen();
	gi.SetSaveDisabled( (int)intermissiontime );
	if ( game_script.length() ) {
		program.Load( game_script.c_str() );
		gi.UpdateLoadingScreen();
		thread = Director.CreateThread( "main" );
		if ( thread ) {
			thread->DelayedStart( 0 );
		}
	}
}

qboolean Level::inhibitEntity( int spawnflags ) {
	if ( !developer->integer && ( spawnflags & SPAWNFLAG_DEVELOPMENT ) ) {
		return qtrue;
	}

	if ( !detail->integer && ( spawnflags & SPAWNFLAG_DETAIL ) ) {
		return qtrue;
	}

	if ( deathmatch->integer ) {
		if ( spawnflags & SPAWNFLAG_NOT_DEATHMATCH ) {
			return qtrue;
		}

		return qfalse;
	}

	switch ( skill->integer ) {
	case 0:
		return (qboolean)( ( spawnflags & SPAWNFLAG_NOT_EASY ) != 0 );
		break;

	case 1:
		return (qboolean)( ( spawnflags & SPAWNFLAG_NOT_MEDIUM ) != 0 );
		break;

	case 2:
	case 3:
		return (qboolean)( spawnflags & SPAWNFLAG_NOT_HARD );
		break;
	}

	return qfalse;
}

void Level::setSkill( int value ) {
	int skill_level;

	skill_level = bound( value, 0, 3 );

	gi.cvar_set( "skill", va( "%d", skill_level ) );
}

void Level::setTime( int levelTime, int frameTime ) {
	inttime = levelTime;
	fixedframetime = 1.0f / sv_fps->value;
	time = ( (float)levelTime / 1000.0 );
	frametime = ( (float)frameTime / 1000.0 );
}


/*
==============
SpawnEntities

Creates a server's entity / program execution context by
parsing textual entity definitions out of an ent file.
==============
*/
void Level::SpawnEntities( const char *themapname, const char *entities, int levelTime ) {
	int          inhibit, count = 0;
	int          total;
	int          i;
	double       progress;
	const char  *value;
	const char  *cachelist[13];
	SpawnArgs    args;
	const char  *spawnpos;
	unsigned int j;

	gi.UpdateLoadingScreen();
	// Init the level variables
	Init();
	gi.UpdateLoadingScreen();

	spawnpos = strchr( themapname, '$' );
	if ( spawnpos ) {
		mapname = str( themapname, 0, spawnpos - themapname );
		spawnpoint = spawnpos + 1;
	} else {
		mapname = themapname;
		spawnpoint = "";
	}

	// set up time so functions still have valid times
	setTime( levelTime, 1000 / 20 );
	gi.UpdateLoadingScreen();

	if ( !LoadingServer ) {
		// Get rid of anything left over from the last level
		CleanUp();
		gi.UpdateLoadingScreen();
		// Set up for a new map
		PathManager.Init( mapname );
	}

	gi.UpdateLoadingScreen();
	setSkill( skill->integer );

	// reset out count of the number of game traces
	sv_numtraces = 0;

	// parse world
	entities = args.Parse( entities );
	gi.UpdateLoadingScreen();
	spawn_entnum = ENTITYNUM_WORLD;
	args.Spawn();
	gi.UpdateLoadingScreen();

	total = strlen( entities );
	// parse ents
	inhibit = 0;
	for ( entities = args.Parse( entities ); entities != NULL; entities = args.Parse( entities ) ) {
		gi.UpdateLoadingScreen();

		// remove things (except the world) from different skill levels or deathmatch
		spawnflags = 0;
		value = args.getArg( "spawnflags" );
		if ( value ) {
			spawnflags = atoi( value );
			if ( inhibitEntity( spawnflags ) ) {
				inhibit++;
				continue;
			}
		}

		i = strlen( entities );
		if ( total > 0 ) {
			progress = ( 1.0 - (double)i / total ) * 6.0;
			if ( progress < 0.0 ) {
				progress = 0.0;
			}

			gi.SetLoadingStage( (int)( progress + 1.0 ) );
			gi.UpdateLoadingScreen();
		}

		gi.UpdateLoadingScreen();
		args.Spawn();
		count++;
	}

	gi.DPrintf( "%i entities spawned\n", count );
	gi.DPrintf( "%i entities inhibited\n", inhibit );

	// Process the spawn events
	L_ProcessPendingEvents();
	gi.UpdateLoadingScreen();

	cachelist[0] = "meta_ring.spr";
	cachelist[1] = "fx_thrownweapon.tik";
	cachelist[2] = "fx_bspurt2.tik";
	cachelist[3] = "sound/weapon/shared/weapon_reappear.wav";
	cachelist[4] = "sound/weapon/shared/spurt.wav";
	cachelist[5] = "models/fx_blood2.tik";
	cachelist[6] = "sparkcenter1.spr";
	cachelist[7] = "spark1.spr";
	cachelist[8] = "blood2_decal.spr";
	cachelist[9] = "blood3_decal.spr";
	cachelist[10] = "blood4_decal.spr";
	cachelist[11] = "blood5_decal.spr";
	cachelist[12] = "blood6_decal.spr";
	for ( j = 0; j < 13; j++ ) {
		CacheResource( cachelist[j], NULL );
	}

	if ( !LoadingServer || game.autosaved ) {
		Start();
	}

	gi.UpdateLoadingScreen();

	//
	// if this is a single player game, spawn the single player in now
	// this allows us to read persistant data into the player before the client
	// is completely ready
	//
	if ( game.maxclients == 1 ) {
		spawn_entnum = 0;
		new Player;
	}

	gi.UpdateLoadingScreen();

	if ( 0 ) {
		count = ( mapname == str( "" ) );
	}
}

void Level::NewMap( const char *mapname, const char *entities, int levelTime ) {
	current_map = mapname;
	current_entities = entities;

	dialogText.ClearEntries();
	dialogText.LoadEntries( "standard" );
	dialogText.LoadEntries( mapname );

	SpawnEntities( current_map, current_entities, levelTime );
}

void Level::Restart( void ) {
	SpawnEntities( current_map, current_entities, inttime );

	L_ProcessPendingEvents();

	G_ClientConnect( 0, qtrue );
	G_ClientBegin( &g_entities[0], NULL );
}

void Level::PlayerRestart( void ) {
	// we need to restart through the server code
	gi.SendConsoleCommand( "restart\n" );
	dead_time_end = 0;
	level.mission_failed = qfalse;
}

void Level::Archive( Archiver &arc ) {
	Class::Archive( arc );

	arc.ArchiveInteger( &framenum );
	arc.ArchiveInteger( &inttime );
	arc.ArchiveFloat( &time );
	arc.ArchiveFloat( &frametime );
	arc.ArchiveFloat( &fixedframetime );
	arc.ArchiveInteger( &startTime );
	arc.ArchiveFloat( &dead_time_end );

	arc.ArchiveString( &level_name );
	arc.ArchiveString( &mapname );
	arc.ArchiveString( &spawnpoint );
	arc.ArchiveString( &nextmap );

	arc.ArchiveBoolean( &restart );

	arc.ArchiveBoolean( &playerfrozen );
	arc.ArchiveFloat( &intermissiontime );
	arc.ArchiveInteger( &exitintermission );
	gi.SetSaveDisabled( (int)intermissiontime );

	arc.ArchiveInteger( &total_secrets );
	arc.ArchiveInteger( &found_secrets );
	arc.ArchiveString( &game_script );
	arc.ArchiveRaw( &impact_trace, sizeof( impact_trace ) );

	arc.ArchiveFloat( &earthquake );
	arc.ArchiveFloat( &earthquake_magnitude );

	arc.ArchiveBoolean( &cinematic );
	arc.ArchiveBoolean( &ai_on );

	arc.ArchiveBoolean( &mission_failed );
	arc.ArchiveBoolean( &died_already );
	arc.ArchiveBoolean( &near_exit );

	arc.ArchiveVector( &water_color );
	arc.ArchiveVector( &lava_color );
	arc.ArchiveFloat( &water_alpha );
	arc.ArchiveFloat( &lava_alpha );

	arc.ArchiveObjectPointer( (Class **)&consoleThread );
	arc.ArchiveString( &saved_soundtrack );
	arc.ArchiveString( &current_soundtrack );

	arc.ArchiveVector( &m_fade_color );
	arc.ArchiveFloat( &m_fade_alpha );
	arc.ArchiveFloat( &m_fade_time );
	arc.ArchiveFloat( &m_fade_time_start );
	arc.ArchiveInteger( (int *)&m_fade_style );
	arc.ArchiveInteger( (int *)&m_fade_type );

	arc.ArchiveFloat( &m_letterbox_fraction );
	arc.ArchiveFloat( &m_letterbox_time );
	arc.ArchiveFloat( &m_letterbox_time_start );
	arc.ArchiveInteger( (int *)&m_letterbox_dir );

	arc.ArchiveFloat( &last_blood_spurt_time );
	arc.ArchiveBoolean( &boss_level );

	if ( arc.Loading() ) {
		str temp_soundtrack;

		// Change the sound track to the one just loaded

		temp_soundtrack = saved_soundtrack;
		ChangeSoundtrack( current_soundtrack.c_str() );
		saved_soundtrack = temp_soundtrack;

		// not archived since we can't save mid-frame
		next_edict = NULL;
		memset( &impact_trace, 0, sizeof( impact_trace ) );
	}
}

void Level::Precache( void ) {
	ExecuteThread( "Func_Sound_Init" );
#ifdef ALICE_VITA
	for ( gentity_t *e = active_edicts.next; e != &active_edicts; e = e->next ) {
		if ( e->inuse && e->entity && e->entity->isSubclassOf( Spawn ) ) {
			Spawn *sp = (Spawn *)e->entity;
			Vita_CacheSpawnStatemapByModel( sp->GetModelName() );
		}
	}
#endif
}

/*
================
FindTeams

Chain together all entities with a matching team field.

All but the first will have the FL_TEAMSLAVE flag set.
All but the last will have the teamchain field set to the next one
================
*/
void Level::FindTeams( void ) {
	gentity_t *e;
	gentity_t *e2;
	gentity_t *next;
	gentity_t *next2;
	Entity    *chain;
	Entity    *ent;
	Entity    *ent2;
	int        c;
	int        c2;

	c = 0;
	c2 = 0;

	for ( e = active_edicts.next; e != &active_edicts; e = next ) {
		assert( e );
		assert( e->inuse );
		assert( e->entity );

		next = e->next;

		ent = e->entity;
		if ( !ent->moveteam.length() ) {
			continue;
		}

		if ( ent->flags & FL_TEAMSLAVE ) {
			continue;
		}

		chain = ent;
		ent->teammaster = ent;
		c++;
		c2++;
		for ( e2 = next; e2 != &active_edicts; e2 = next2 ) {
			assert( e2 );
			assert( e2->inuse );
			assert( e2->entity );

			next2 = e2->next;

			ent2 = e2->entity;
			if ( !ent2->moveteam.length() ) {
				continue;
			}

			if ( ent2->flags & FL_TEAMSLAVE ) {
				continue;
			}

			if ( ent->moveteam == ent2->moveteam ) {
				c2++;
				chain->teamchain = ent2;
				ent2->teammaster = ent;
				chain = ent2;
				ent2->flags |= FL_TEAMSLAVE;
			}
		}
	}

	gi.DPrintf( "%i teams with %i entities\n", c, c2 );
}

/*
=================
AllocEdict

Either finds a free edict, or allocates a new one.
Try to avoid reusing an entity that was recently freed, because it
can cause the client to think the entity morphed into something else
instead of being removed and recreated, which can cause interpolated
angles and bad trails.
=================
*/
gentity_t *Level::AllocEdict( Entity *ent ) {
	int        i;
	gentity_t *edict;

	if ( spawn_entnum >= 0 ) {
		if ( spawn_entnum >= globals.max_entities ) {
			gi.Error( ERR_DROP, "Level::AllocEdict: bad entity number %d", spawn_entnum );
		}
		edict = &g_entities[spawn_entnum];
		spawn_entnum = -1;

		assert( !edict->inuse && !edict->entity );

		// free up the entity pointer in case we took one that still exists
		if ( edict->inuse && edict->entity ) {
			delete edict->entity;
		}
	} else {
		edict = &g_entities[maxclients->integer];
		for ( i = maxclients->integer; i < globals.num_entities; i++, edict++ ) {
			// the first couple seconds of server time can involve a lot of
			// freeing and allocating, so relax the replacement policy
			if ( !edict->inuse && ( ( edict->freetime < ( 2 + startTime ) ) || ( time - edict->freetime > 0.5 ) ) ) {
				break;
			}
		}

		// allow two spots for none and world
		if ( i == game.maxentities - 2 ) {
			gi.Error( ERR_DROP, "Level::AllocEdict: no free edicts" );
		}
	}

	assert( edict->next );
	assert( edict->prev );
	LL_Remove( edict, next, prev );
	InitEdict( edict );
	assert( active_edicts.next );
	assert( active_edicts.prev );
	LL_Add( &active_edicts, edict, next, prev );
	assert( edict->next );
	assert( edict->prev );

	assert( edict->next != &free_edicts );
	assert( edict->prev != &free_edicts );

	// Tell the server about our data since we just spawned something
	if ( ( edict->s.number < ENTITYNUM_WORLD ) && ( globals.num_entities <= edict->s.number ) ) {
		globals.num_entities = edict->s.number + 1;
		gi.LocateGameData( g_entities, globals.num_entities, sizeof( gentity_t ), &game.clients[0].ps, sizeof( game.clients[0] ) );
	}

	edict->entity = ent;

	return edict;
}

void Level::DeadTime( float time ) {
	Event     *event;
	Event     *node;
	Event     *next;
	gentity_t *edict;
	Animate   *animate;
	float      delay;

	delay = time;
	if ( level.dead_time_end > level.time ) {
		delay = level.time + time - level.dead_time_end;
	}

	level.dead_time_end = level.time + time;

#ifdef ALICE_VITA
	L_ForgetQueuePositions();
#endif
	for ( event = EventQueue->prev; event != EventQueue; event = next ) {
		next = event->prev;
		if ( event->GetSourceObject()->allowDeadTime() ) {
			event->time += delay;

			node = event->next;
			while ( ( node != EventQueue ) && ( event->time >= node->time ) ) {
				node = node->next;
			}

			LL_Remove( event, next, prev );
			LL_Add( node, event, next, prev );
		}
	}

	for ( edict = active_edicts.next; edict != &active_edicts; edict = edict->next ) {
		if ( edict->entity->allowDeadTime() && edict->entity->isSubclassOf( Animate ) ) {
			animate = (Animate *)edict->entity;
			if ( ( edict->s.anim >= 0 ) && !( edict->s.frame & FRAME_EXPLICIT ) ) {
				edict->s.frame = animate->CurrentFrame( legs ) | FRAME_EXPLICIT;
				animate->PostEvent( EV_EndDeadTime_Legs, 0 );
			}

			if ( ( edict->s.torso_anim >= 0 ) && !( edict->s.torso_frame & FRAME_EXPLICIT ) ) {
				edict->s.torso_frame = animate->CurrentFrame( torso ) | FRAME_EXPLICIT;
				animate->PostEvent( EV_EndDeadTime_Torso, 0 );
			}
		}
	}
}

/*
=================
FreeEdict

Marks the edict as free
=================
*/
void Level::FreeEdict( gentity_t *ed ) {
	gclient_t *client;

	assert( ed != &free_edicts );

	// unlink from world
	gi.unlinkentity( ed );

	assert( ed->next );
	assert( ed->prev );

	if ( next_edict == ed ) {
		next_edict = ed->next;
	}

	LL_Remove( ed, next, prev );

	assert( ed->next == ed );
	assert( ed->prev == ed );
	assert( free_edicts.next );
	assert( free_edicts.prev );

	client = ed->client;
	memset( ed, 0, sizeof( *ed ) );
	ed->client = client;
	ed->freetime = time;
	ed->inuse = qfalse;
	ed->s.number = ed - g_entities;

	assert( free_edicts.next );
	assert( free_edicts.prev );

	LL_Add( &free_edicts, ed, next, prev );

	assert( ed->next );
	assert( ed->prev );
}

void Level::InitEdict( gentity_t *e ) {
	int i;

	e->inuse = qtrue;
	e->s.number = e - g_entities;

	// make sure a default scale gets set
	e->s.scale = 1.0f;
	// make sure the default constantlight gets set, initalize to r 1.0, g 1.0, b 1.0, r 0
	e->s.constantLight = 0xffffff;
	e->s.renderfx |= RF_FRAMELERP;
	e->spawntime = time;
	e->s.frame = 0;

	for ( i = 0; i < NUM_BONE_CONTROLLERS; i++ ) {
		e->s.bonemod[i].tag = -1;
		e->s.bonemod[i].scale = 1.0f;
		VectorClear( e->s.bonemod[i].angles );
		EulerToQuat( e->s.bonemod[i].angles, e->s.bonemod[i].quat );
	}
}

void Level::SetGameScript( const char *name ) {
	game_script = name;
}

void Level::AddAutomaticCamera( Camera *cam ) {
	automatic_cameras.AddUniqueObject( cam );
}
