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

#include "g_local.h"
#include "worldspawn.h"
#include "level.h"
#include "bg_public.h"
#include "g_phys.h"
#include "scriptmaster.h"
#include "soundman.h"

int ( str::*worldspawn_str_icmp )( const str & ) const = &str::icmp;

WorldPtr world;

/*****************************************************************************/
/*QUAKED worldspawn (0 0 0) ? CINEMATIC

Only used for the world.

"soundtrack" the soundtrack to use on the map
"gravity"	 800 is default gravity
"skipthread" thread that is activated to skip this level (if cinematic)
"nextmap"    map to goto when player exits
"message"	 text to print at user logon
"script"	    script to run on start of map
"watercolor" view color when underwater
"wateralpha" view alpha when underwater
"lavacolor"  view alpha when in lava
"lavaalpha"  view alpha when in lava
"farplane_color" color to fade to when the far clip plane is on
"farplane_cull" whether or not the far plane should cull, default is yes
"farplane"   distance from the viewer that the far clip plane is
"ambientlight" ambient lighting to be applied to all entities
"ambient"    ambient lighting to be applied to all entities, use _color to specify color
"suncolor"   color of the sun in the level
"sunlight"   intensity of the sun in the level
"sundirection" direction of the sun in the level
"sunflare"   worldspace position of the sun flare
"sunflare_inportalsky" whether or not the flare is in the portal sky
"lightmapdensity" default lightmap density to be used for all surfaces
"skyalpha"   initial value of the sky's alpha, defaults to 1

******************************************************************************/

#define CINEMATIC 1

Event EV_World_SetSoundtrack
	(
	"soundtrack",
	EV_DEFAULT,
	"s",
	"MusicFile",
	"Set music soundtrack for this level."
	);

Event EV_World_SetGravity
	(
	"gravity",
	EV_DEFAULT,
	"f",
	"worldGravity",
	"Set the gravity for the whole world."
	);

Event EV_World_SetSkipThread
	(
	"skipthread",
	EV_DEFAULT,
	"s",
	"skipThread",
	"Set the thread for skipping cinematics"
	);

Event EV_World_SetNextMap
	(
	"nextmap",
	EV_DEFAULT,
	"s",
	"nextMap",
	"Set the next map to change to"
	);

Event EV_World_SetMessage
	(
	"message",
	EV_DEFAULT,
	"s",
	"worldMessage",
	"Set a message for the world"
	);

Event EV_World_SetScript
	(
	"script",
	EV_DEFAULT,
	"s",
	"worldScript",
	"Set the script for this map"
	);

Event EV_World_SetWaterColor
	(
	"watercolor",
	EV_DEFAULT,
	"v",
	"waterColor",
	"Set the watercolor screen blend"
	);

Event EV_World_SetWaterAlpha
	(
	"wateralpha",
	EV_DEFAULT,
	"f",
	"waterAlpha",
	"Set the alpha of the water screen blend"
	);

Event EV_World_SetLavaColor
	(
	"lavacolor",
	EV_DEFAULT,
	"v",
	"lavaColor",
	"Set the color of lava screen blend"
	);

Event EV_World_SetLavaAlpha
	(
	"lavaalpha",
	EV_DEFAULT,
	"f",
	"lavaAlpha",
	"Set the alpha of lava screen blend"
	);

Event EV_World_SetFarPlane_Color
	(
	"farplane_color",
	EV_DEFAULT,
	"v",
	"farplaneColor",
	"Set the color of the far clipping plane fog"
	);

Event EV_World_SetFarPlane_Cull
	(
	"farplane_cull",
	EV_DEFAULT,
	"b",
	"farplaneCull",
	"Whether or not the far clipping plane should cull things out of the world"
	);

Event EV_World_SetFarPlane
	(
	"farplane",
	EV_DEFAULT,
	"f",
	"farplaneDistance",
	"Set the distance of the far clipping plane"
	);

Event EV_World_SetFarPlanePulseDepth
	(
	"farplane_pulse",
	EV_DEFAULT,
	"f",
	"farplanePulse",
	"Set how much to pulse the farplane distance"
	);

Event EV_World_SetFarPlanePulseFrequency
	(
	"farplane_pulseFrequency",
	EV_DEFAULT,
	"f",
	"farplane_pulseFrequency",
	"Set the rate at which to pulse the farplane distance"
	);

Event EV_World_SetAmbientLight
	(
	"ambientlight",
	EV_DEFAULT,
	"b",
	"ambientLight",
	"Set whether or not ambient light should be used"
	);

Event EV_World_SetAmbientIntensity
	(
	"ambient",
	EV_DEFAULT,
	"f",
	"ambientIntensity",
	"Set the intensity of the ambient light"
	);

Event EV_World_SetSunColor
	(
	"suncolor",
	EV_DEFAULT,
	"v",
	"sunColor",
	"Set the color of the sun"
	);

Event EV_World_SetSunLight
	(
	"sunlight",
	EV_DEFAULT,
	"b",
	"sunlight",
	"Set whether or not there should be sunlight"
	);

Event EV_World_SetSunDirection
	(
	"sundirection",
	EV_DEFAULT,
	"v",
	"sunlightDirection",
	"Set the direction of the sunlight"
	);

Event EV_World_LightmapDensity
	(
	"lightmapdensity",
	EV_DEFAULT,
	"f",
	"density",
	"Set the default lightmap density for all world surfaces"
	);

Event EV_World_SunFlare
	(
	"sunflare",
	EV_DEFAULT,
	"v",
	"position_of_sun",
	"Set the position of the sun for the purposes of the sunflare"
	);

Event EV_World_SunFlareInPortalSky
	(
	"sunflare_inportalsky",
	EV_DEFAULT,
	NULL,
	NULL,
	"Let the renderer know that the sun is in the portal sky"
	);

Event EV_World_SetSkyAlpha
	(
	"skyalpha",
	EV_DEFAULT,
	"f",
	"newAlphaForPortalSky",
	"Set the alpha on the sky"
	);

Event EV_World_SetSkyPortal
	(
	"skyportal",
	EV_DEFAULT,
	"b",
	"newSkyPortalState",
	"Whether or not to use the sky portal at all"
	);

World::World() {
	const char *text;
	str         mapname;
	int         i;

	assert( this->entnum == ENTITYNUM_WORLD );

	world = this;
	world_dying = qfalse;

	setMoveType( MOVETYPE_NONE );
	setSolidType( SOLID_BSP );

	// world model is always index 1
	edict->s.modelindex = 1;
	model = "*1";

	UpdateConfigStrings();

	// Anything that modifies configstrings, or spawns things is ignored when loading savegames
	if ( LoadingSavegame ) {
		return;
	}

	// clear out the soundtrack from the last level
	ChangeSoundtrack( "" );

	// set the default gravity
	gi.cvar_set( "sv_gravity", "800" );

	// set the default farplane parameters
	farplane_distance = 0;
	farplane_color = "0 0 0";
	farplane_cull = qtrue;
	farplane_pulse_depth = 0;
	farplane_pulse_frequency = 0;
	UpdateFog();

	sky_alpha = 1.0f;
	sky_portal = qtrue;
	UpdateSky();

	//
	// see if this is a cinematic level
	//
	level.cinematic = (qboolean)( (unsigned char)spawnflags & CINEMATIC );

	if ( level.cinematic )
		gi.cvar_set( "sv_cinematic", "1" );
	else
		gi.cvar_set( "sv_cinematic", "0" );

	level.nextmap = "";
	level.level_name = level.mapname;

	// Set up the mapname as the default script
	mapname = "maps/";
	mapname += level.mapname;
	for ( i = mapname.length() - 1; i >= 0; i-- ) {
		if ( mapname[i] == '.' ) {
			mapname[i] = 0;
			break;
		}
	}

	mapname += ".scr";
	text = &mapname[5];

	// If there isn't a script with the same name as the map, then don't try to load script
	if ( gi.FS_ReadFile( mapname.c_str(), NULL, qtrue ) != -1 ) {
		gi.DPrintf( "Adding script: '%s'\n", text );

		// just set the script, we will start it in G_Spawn
		level.SetGameScript( mapname.c_str() );
	}

	level.consoleThread = Director.CreateThread();

	SoundMan.Load();

	// Set the color for the blends.
	level.water_color = Vector( 0, 0, 1 );
	level.water_alpha = 0.1;
	level.lava_color = Vector( 1.0, 0.3, 0 );
	level.lava_alpha = 0.6;

	//
	// reset the earthquake
	//
	level.earthquake = 0;

	//
	// set the targetname of the world
	//
	SetTargetName( "world" );
}

CLASS_DECLARATION( Entity, World, "worldspawn" ) {
	{ &EV_World_SetSoundtrack, &World::SetSoundtrack },
	{ &EV_World_SetGravity, &World::SetGravity },
	{ &EV_World_SetSkipThread, &World::SetSkipThread },
	{ &EV_World_SetNextMap, &World::SetNextMap },
	{ &EV_World_SetMessage, &World::SetMessage },
	{ &EV_World_SetScript, &World::SetScript },
	{ &EV_World_SetWaterColor, &World::SetWaterColor },
	{ &EV_World_SetWaterAlpha, &World::SetWaterAlpha },
	{ &EV_World_SetLavaColor, &World::SetLavaColor },
	{ &EV_World_SetLavaAlpha, &World::SetLavaAlpha },
	{ &EV_World_SetFarPlane_Color, &World::SetFarPlane_Color },
	{ &EV_World_SetFarPlane_Cull, &World::SetFarPlane_Cull },
	{ &EV_World_SetFarPlane, &World::SetFarPlane },
	{ &EV_World_SetFarPlanePulseDepth, &World::SetFarPlanePulseDepth },
	{ &EV_World_SetFarPlanePulseFrequency, &World::SetFarPlanePulseFrequency },
	{ &EV_World_SetSkyAlpha, &World::SetSkyAlpha },
	{ &EV_World_SetSkyPortal, &World::SetSkyPortal },
	{ &EV_World_SetAmbientLight, NULL },
	{ &EV_World_SetAmbientIntensity, NULL },
	{ &EV_World_SetSunColor, NULL },
	{ &EV_World_SetSunLight, NULL },
	{ &EV_World_SetSunDirection, NULL },
	{ &EV_World_LightmapDensity, NULL },
	{ &EV_World_SunFlare, NULL },
	{ &EV_World_SunFlareInPortalSky, NULL },
	{ NULL, NULL }
};
void World::UpdateConfigStrings( void ) {
	//
	// make some data visible to connecting client
	//
	gi.setConfigstring( CS_GAME_VERSION, GAME_VERSION );
	gi.setConfigstring( CS_LEVEL_START_TIME, va( "%i", level.startTime ) );

	// make some data visible to the server
	gi.setConfigstring( CS_NAME, level.level_name.c_str() );
};

void World::UpdateFog( void ) {
	gi.SetFarPlane( farplane_distance );
	gi.setConfigstring( CS_FOGINFO, va( "%d %.0f %.4f %.4f %.4f %.0f %.4f", farplane_cull, farplane_distance, farplane_color.x, farplane_color.y, farplane_color.z, farplane_pulse_depth, farplane_pulse_frequency ) );
}

void World::UpdateSky( void ) {
	gi.SetSkyPortal( sky_portal );
	gi.setConfigstring( CS_SKYINFO, va( "%.4f %d", sky_alpha, sky_portal ) );
}

void World::SetSoundtrack( Event *ev ) {
	const char *text;

	text = ev->GetString( 1 );
	ChangeSoundtrack( text );
}

void World::SetGravity( Event *ev ) {
	gi.cvar_set( "sv_gravity", ev->GetString( 1 ) );
}

void World::SetFarPlane( Event *ev ) {
	farplane_distance = ev->GetFloat( 1 );
	UpdateFog();
}

void World::SetFarPlane_Color( Event *ev ) {
	farplane_color = ev->GetVector( 1 );
	UpdateFog();
}

void World::SetFarPlane_Cull( Event *ev ) {
	farplane_cull = (qboolean)ev->GetBoolean( 1 );
	UpdateFog();
}

void World::SetFarPlanePulseDepth( Event *ev ) {
	farplane_pulse_depth = ev->GetFloat( 1 );
	UpdateFog();
}

void World::SetFarPlanePulseFrequency( Event *ev ) {
	farplane_pulse_frequency = ev->GetFloat( 1 );
	UpdateFog();
}

void World::SetSkyAlpha( Event *ev ) {
	sky_alpha = ev->GetFloat( 1 );
	UpdateSky();
}

void World::SetSkyPortal( Event *ev ) {
	sky_portal = (qboolean)ev->GetBoolean( 1 );
	UpdateSky();
}

void World::SetSkipThread( Event *ev ) {
	str label;

	label = ev->GetString( 1 );
	if ( label.length() && label.icmp( "null" ) ) {
		skipthread = label;
	} else {
		skipthread = "";
	}
}

void World::SetNextMap( Event *ev ) {
	level.nextmap = ev->GetString( 1 );
}

void World::SetMessage( Event *ev ) {
	const char *text;

	text = ev->GetString( 1 );
	level.level_name = text;
	gi.setConfigstring( CS_NAME, text );
}

void World::SetScript( Event *ev ) {
	str text;
	str scriptname;

	text = ev->GetString( 1 );

	gi.DPrintf( "Adding script: '%s'\n", text.c_str() );
	scriptname = "maps/" + text;

	// just set the script, we will start it in G_Spawn
	level.SetGameScript( scriptname.c_str() );
}

void World::SetWaterColor( Event *ev ) {
	level.water_color = ev->GetVector( 1 );
}

void World::SetWaterAlpha( Event *ev ) {
	level.water_alpha = ev->GetFloat( 1 );
}

void World::SetLavaColor( Event *ev ) {
	level.lava_color = ev->GetVector( 1 );
}

void World::SetLavaAlpha( Event *ev ) {
	level.lava_alpha = ev->GetFloat( 1 );
}

#ifdef ALICE_VITA
// The target list is append-only until FreeTargetList (also called by
// archive restore). Cache slots from a successful first-match scan only.
// A collision or a different world always goes through the original scan.
static const World *vitaTargetOwner;
static int vitaTargetSlot[64];
#endif

TargetList *World::GetTargetList( const str &targetname, qboolean createnew ) {
	TargetList *targetlist;
	int         i;

#ifdef ALICE_VITA
	if ( vitaTargetOwner != this ) {
		memset( vitaTargetSlot, 0, sizeof( vitaTargetSlot ) );
		vitaTargetOwner = this;
	}
	unsigned hash = 0;
	for ( const unsigned char *p = (const unsigned char *)targetname.c_str(); *p; ++p )
		hash = hash * 33u + *p;
	int &slot = vitaTargetSlot[hash & 63u];
	if ( slot > 0 && slot <= targetList.NumObjects() ) {
		targetlist = targetList.ObjectAt( slot );
		if ( targetname == targetlist->targetname )
			return targetlist;
	}
#endif
	for ( i = 1; i <= targetList.NumObjects(); i++ ) {
		targetlist = targetList.ObjectAt( i );
		if ( targetname == targetlist->targetname ) {
#ifdef ALICE_VITA
			slot = i;
#endif
			return targetlist;
		}
	}
	if ( !createnew )
		return NULL;
	targetlist = new TargetList( targetname );
	targetlist->listindex = targetList.AddObject( targetlist );
	return targetlist;
}

void World::AddTargetEntity( str &targetname, Entity *ent ) {
	TargetList *targetlist;

	targetlist = GetTargetList( targetname );
	targetlist->AddEntity( ent );
}

void World::RemoveTargetEntity( str &targetname, Entity *ent ) {
	TargetList *targetlist;

	if ( world_dying )
		return;

	targetlist = GetTargetList( targetname );
	targetlist->RemoveEntity( ent );
}

Entity *World::GetNextEntity( const str &targetname, Entity *ent ) {
	TargetList *targetlist;

	targetlist = GetTargetList( targetname );
	return targetlist->GetNextEntity( ent );
}

World::~World() {
	world_dying = qtrue;
	FreeTargetList();
}

void World::FreeTargetList( void ) {
	int i;
	int num;

	num = targetList.NumObjects();
	for ( i = 1; i <= num; i++ ) {
		delete targetList.ObjectAt( i );
	}

	targetList.FreeObjectList();
#ifdef ALICE_VITA
	if ( vitaTargetOwner == this )
		vitaTargetOwner = NULL;
#endif
}

TargetList::TargetList() {
}

TargetList::TargetList( const str &tname ) {
	targetname = tname;
}

TargetList::~TargetList() {
}

void TargetList::AddEntity( Entity *ent ) {
	if ( !list.ObjectInList( ent ) ) {
		list.AddObject( ent );
	}
}

void TargetList::RemoveEntity( Entity *ent ) {
	if ( list.ObjectInList( ent ) ) {
		list.RemoveObject( ent );
	}
}

Entity *TargetList::GetNextEntity( Entity *ent ) {
	int index;

	index = 0;
	if ( ent )
		index = list.IndexOfObject( ent );
	index++;
	if ( index > list.NumObjects() )
		return NULL;
	else
		return list.ObjectAt( index );
}


//
// List stuff for targets
//

CLASS_DECLARATION( Class, TargetList, NULL ) {
	{ NULL, NULL }
};
