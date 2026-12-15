#include "g_local.h"
#include "globalcmd.h"
#include "level.h"
#include "navigate.h"
#include "player.h"
#include "actor.h"
#include "worldspawn.h"
#include "game.h"
#include "g_spawn.h"

Event EV_ProcessCommands
	(
	"processCommands",
	EV_DEFAULT,
	NULL,
	NULL,
	"Not used."
	);

Event EV_Script_NewOrders
	(
	"newOrders",
	EV_DEFAULT,
	NULL,
	NULL,
	"Inform script that it is about to get new orders."
	);

Event EV_ScriptThread_Execute
	(
	"execute",
	EV_DEFAULT,
	NULL,
	NULL,
	"Execute the thread."
	);

Event EV_ScriptThread_Callback
	(
	"script_callback",
	EV_DEFAULT,
	"ese",
	"slave name other",
	"Script callback."
	);

Event EV_ScriptThread_ThreadCallback
	(
	"thread_callback",
	EV_DEFAULT,
	NULL,
	NULL,
	"Thread callback."
	);

Event EV_ScriptThread_DeathCallback
	(
	"death_callback",
	EV_DEFAULT,
	NULL,
	NULL,
	"Death callback."
	);

Event EV_ScriptThread_CreateThread
	(
	"thread",
	EV_DEFAULT,
	"@is",
	"threadnumber label",
	"Creates a thread starting at label."
	);

Event EV_ScriptThread_TerminateThread
	(
	"terminate",
	EV_DEFAULT,
	"i",
	"thread_number",
	"Terminates the specified thread or the current one if none specified."
	);

Event EV_ScriptThread_ControlObject
	(
	"control",
	EV_DEFAULT,
	"e",
	"object",
	"Not used."
	);

Event EV_ScriptThread_Goto
	(
	"goto",
	EV_DEFAULT,
	"s",
	"label",
	"Goes to the specified label."
	);

Event EV_ScriptThread_Pause
	(
	"pause",
	EV_DEFAULT,
	NULL,
	NULL,
	"Pauses the thread."
	);

Event EV_ScriptThread_Wait
	(
	"wait",
	EV_DEFAULT,
	"f",
	"wait_time",
	"Wait for the specified amount of time."
	);

Event EV_ScriptThread_WaitFor
	(
	"waitfor",
	EV_DEFAULT,
	"e",
	"ent",
	"Wait for the specified entity."
	);

Event EV_ScriptThread_WaitForThread
	(
	"waitForThread",
	EV_DEFAULT,
	"i",
	"thread_number",
	"Wait for the specified thread."
	);

Event EV_ScriptThread_WaitForDeath
	(
	"waitForDeath",
	EV_DEFAULT,
	"s",
	"name",
	"Wait for death."
	);

Event EV_ScriptThread_WaitForSound
	(
	"waitForSound",
	EV_DEFAULT,
	"sf",
	"sound_name delay",
	"Wait for end of the named sound plus an optional delay."
	);

Event EV_ScriptThread_WaitForDialog
	(
	"waitForDialog",
	EV_DEFAULT,
	"eF",
	"actor additional_delay",
	"Wait for end of the dialog for the specified actor.\nIf additional_delay is specified, than the actor will\nwait the dialog length plus the delay."
	);

Event EV_ScriptThread_WaitForPlayer
	(
	"waitForPlayer",
	EV_DEFAULT,
	NULL,
	NULL,
	"Wait for player to be ready."
	);

Event EV_ScriptThread_CPrint
	(
	"cprint",
	EV_DEFAULT,
	"s",
	"string",
	"Prints a string."
	);

Event EV_ScriptThread_Print
	(
	"print",
	EV_DEFAULT,
	"sSSSSSSSSSSSSSSS",
	"string string string string string string string string string string string string string string string string",
	"Prints a string."
	);

Event EV_ScriptThread_PrintInt
	(
	"printint",
	EV_DEFAULT,
	"i",
	"integer",
	"Print integer."
	);

Event EV_ScriptThread_PrintFloat
	(
	"printfloat",
	EV_DEFAULT,
	"f",
	"float",
	"Prints a float."
	);

Event EV_ScriptThread_PrintVector
	(
	"printvector",
	EV_DEFAULT,
	"v",
	"vector",
	"Prints a vector."
	);

Event EV_ScriptThread_NewLine
	(
	"newline",
	EV_DEFAULT,
	NULL,
	NULL,
	"Prints a newline."
	);

Event EV_ScriptThread_Assert
	(
	"assert",
	EV_DEFAULT,
	"f",
	"value",
	"Assert if value is 0."
	);

Event EV_ScriptThread_Break
	(
	"break",
	EV_DEFAULT,
	NULL,
	NULL,
	"Asserts so that we can break back into the debugger from script."
	);

Event EV_ScriptThread_Clear
	(
	"clear",
	EV_DEFAULT,
	"s",
	"var_group",
	"Clears the specified var group."
	);

Event EV_ScriptThread_Trigger
	(
	"trigger",
	EV_DEFAULT,
	"s",
	"entname",
	"Trigger the specified target."
	);

Event EV_ScriptThread_Spawn
	(
	"spawn",
	EV_CHEAT,
	"@esSSSSSSSS",
	"entity entityname keyname1 value1 keyname2 value2 keyname3 value3 keyname4 value4",
	"Spawn the specified entity."
	);

Event EV_ScriptThread_Map
	(
	"map",
	EV_DEFAULT,
	"s",
	"map_name",
	"Starts the specified map."
	);

Event EV_ScriptThread_SetCvar
	(
	"setcvar",
	EV_DEFAULT,
	"ss",
	"cvar_name value",
	"Sets the value of the specified cvar."
	);

Event EV_ScriptThread_CueCamera
	(
	"cuecamera",
	EV_DEFAULT,
	"eF",
	"entity switchTime",
	"Cue the camera. If switchTime is specified, then the camera\nwill switch over that length of time."
	);

Event EV_ScriptThread_CuePlayer
	(
	"cueplayer",
	EV_DEFAULT,
	"F",
	"switchTime",
	"Go back to the normal camera. If switchTime is specified,\nthen the camera will switch over that length of time."
	);

Event EV_ScriptThread_FreezePlayer
	(
	"freezeplayer",
	EV_DEFAULT,
	NULL,
	NULL,
	"Freeze the player."
	);

Event EV_ScriptThread_ReleasePlayer
	(
	"releaseplayer",
	EV_DEFAULT,
	NULL,
	NULL,
	"Release the player."
	);

Event EV_ScriptThread_FakePlayer
	(
	"fakeplayer",
	EV_DEFAULT,
	NULL,
	NULL,
	"Will create a fake version of the player, hide the real one and\ncall the fake one 'fakeplayer'."
	);

Event EV_ScriptThread_RemoveFakePlayer
	(
	"removefakeplayer",
	EV_DEFAULT,
	NULL,
	NULL,
	"Will delete the fake version of the player, un-hide the real one and\nreturn to the normal game"
	);

Event EV_ScriptThread_KillEnt
	(
	"killent",
	EV_CHEAT,
	"i",
	"ent_num",
	"Kill the specified entity."
	);

Event EV_ScriptThread_KillClass
	(
	"killclass",
	EV_CHEAT,
	"sI",
	"class_name except",
	"Kills everything in the specified class except for the specified entity (optional)."
	);

Event EV_ScriptThread_RemoveEnt
	(
	"removeent",
	EV_CHEAT,
	"i",
	"ent_num",
	"Removes the specified entity."
	);

Event EV_ScriptThread_RemoveClass
	(
	"removeclass",
	EV_CHEAT,
	"sI",
	"class_name except",
	"Removes everything in the specified class except for the specified entity (optional)."
	);

Event EV_ScriptThread_StuffCommand
	(
	"stuffcmd",
	EV_DEFAULT,
	"SSSSSS",
	"arg1 arg2 arg3 arg4 arg5 arg6",
	"Server only command."
	);

//
// world stuff
//
Event EV_ScriptThread_RegisterAlias
	(
	"alias",
	EV_DEFAULT,
	"ssSSSS",
	"alias_name real_name arg1 arg2 arg3 arg4",
	"Sets up an alias."
	);

Event EV_ScriptThread_RegisterAliasAndCache
	(
	"aliascache",
	EV_DEFAULT,
	"ssSSSS",
	"alias_name real_name arg1 arg2 arg3 arg4",
	"Sets up an alias and caches the resourse."
	);

Event EV_ScriptThread_SetCinematic
	(
	"cinematic",
	EV_DEFAULT,
	NULL,
	NULL,
	"Turns on cinematic."
	);

Event EV_ScriptThread_SetNonCinematic
	(
	"noncinematic",
	EV_DEFAULT,
	NULL,
	NULL,
	"Turns off cinematic."
	);

Event EV_ScriptThread_SetLevelAI
	(
	"level_ai",
	EV_DEFAULT,
	"b",
	"on_or_off",
	"Turns on or off Level-wide AI for monsters."
	);

Event EV_ScriptThread_SetSkipThread
	(
	"skipthread",
	EV_DEFAULT,
	"s",
	"thread_name",
	"Set the thread to skip."
	);

// Precache specific
Event EV_ScriptThread_Precache_Cache
	(
	"cache",
	EV_DEFAULT,
	"s",
	"resource_name",
	"Cache the specified resource."
	);

Event EV_ScriptThread_DrugView
	(
	"drugview",
	EV_DEFAULT,
	"b",
	"on_or_off",
	"1 to turn FOV warping on, 0 to turn off."
	);

// fades for movies
Event EV_ScriptThread_FadeIn
	(
	"cam_fadein",
	EV_DEFAULT,
	"fffffI",
	"time red green blue alpha mode",
	"Sets up fadein in values."
	);

Event EV_ScriptThread_FadeOut
	(
	"cam_fadeout",
	EV_DEFAULT,
	"fffffI",
	"time red green blue alpha mode",
	"Sets up fadeout values."
	);

Event EV_ScriptThread_FadeIsActive
	(
	"fadeisactive",
	EV_DEFAULT,
	"@i",
	"Result",
	"Returns 1 if a fade is in progress."
	);

Event EV_ScriptThread_GetEntity
	(
	"getentity",
	EV_DEFAULT,
	"@es",
	"entity entityname",
	"Returns the entity with the specified targetname."
	);

// music command
Event EV_ScriptThread_MusicEvent
	(
	"music",
	EV_DEFAULT,
	"sS",
	"current fallback",
	"Sets the current and fallback (optional) music moods."
	);

Event EV_ScriptThread_ForceMusicEvent
	(
	"forcemusic",
	EV_DEFAULT,
	"sS",
	"current fallback",
	"Forces the current and fallback (optional) music moods."
	);

Event EV_ScriptThread_MusicVolumeEvent
	(
	"musicvolume",
	EV_DEFAULT,
	"ff",
	"volume fade_time",
	"Sets the volume and fade time of the music."
	);

Event EV_ScriptThread_RestoreMusicVolumeEvent
	(
	"restoremusicvolume",
	EV_DEFAULT,
	"f",
	"fade_time",
	"Restores the music volume to its previous value."
	);

Event EV_ScriptThread_SoundtrackEvent
	(
	"soundtrack",
	EV_DEFAULT,
	"s",
	"soundtrack_name",
	"Changes the soundtrack."
	);

Event EV_ScriptThread_RestoreSoundtrackEvent
	(
	"restoresoundtrack",
	EV_DEFAULT,
	NULL,
	NULL,
	"Restores the soundtrack to the previous one."
	);

Event EV_ScriptThread_ClearFade
	(
	"clearfade",
	EV_DEFAULT,
	NULL,
	NULL,
	"Clear the fade from the screen"
	);

Event EV_ScriptThread_Letterbox
	(
	"letterbox",
	EV_DEFAULT,
	"f",
	"time",
	"Puts the game in letterbox mode."
	);

Event EV_ScriptThread_ClearLetterbox
	(
	"clearletterbox",
	EV_DEFAULT,
	"f",
	"time",
	"Clears letterbox mode."
	);

Event EV_ScriptThread_SetDialogScript
	(
	"setdialogscript",
	EV_DEFAULT,
	"s",
	"dialog_script",
	"Set the script to be used when dialog:: is used"
	);

Event EV_ScriptThread_RandomFloat
	(
	"randomfloat",
	EV_DEFAULT,
	"@ff",
	"returnval max_float",
	"Sets the float to a random number."
	);

Event EV_ScriptThread_RandomInteger
	(
	"randomint",
	EV_DEFAULT,
	"@ii",
	"returnval max_int",
	"Sets the integer to a random number."
	);

Event EV_ScriptThread_CameraCommand
	(
	"cam",
	EV_DEFAULT,
	"sSSSSSS",
	"command arg1 arg2 arg3 arg4 arg5 arg6",
	"Processes a camera command."
	);

Event EV_ScriptThread_SetLightStyle
	(
	"setlightstyle",
	EV_DEFAULT,
	"is",
	"lightstyleindex lightstyledata",
	"Set up the lightstyle with lightstyleindex to the specified data"
	);

Event EV_ScriptThread_KillThreadEvent
	(
	"killthread",
	EV_DEFAULT,
	"s",
	"threadName",
	"kills all threads starting with the specified name"
	);

Event EV_ScriptThread_SetThreadNameEvent
	(
	"threadname",
	EV_DEFAULT,
	"s",
	"threadName",
	"sets the name of the thread"
	);

void CThread::CreateThread( Event *ev ) {
	CThread *pThread;

	pThread = Director.CreateThread( ev->GetToken( 1 ) );
	if ( pThread ) {
		// start right away
		pThread->Start();
		ev->ReturnInteger( pThread->ThreadNum() );
	}
}

void CThread::TerminateThread( Event *ev ) {
	int num;

	num = ev->GetInteger( 1 );
	Director.GetThread( num );
	Director.KillThread( num );
}

void CThread::EventWait( Event *ev ) {
	DoMove();

	ClearWaitFor();
	waitUntil = ev->GetFloat( 1 ) + level.time;

	DelayedStart( ev->GetFloat( 1 ) );
	doneProcessing = true;
}

void CThread::EventWaitForThread( Event *ev ) {
	doneProcessing = true;

	ClearWaitFor();
	waitingForThread = Director.GetThread( ev->GetInteger( 1 ) );
	if ( !waitingForThread ) {
		ev->Error( "Thread %d not running", ev->GetInteger( 1 ) );
		return;
	}

	DoMove();
}

void CThread::EventWaitForDeath( Event *ev ) {
	doneProcessing = true;

	ClearWaitFor();
	waitingForDeath = ev->GetString( 1 );
	if ( !waitingForDeath.length() ) {
		ev->Error( "Null name" );
		return;
	}

	DoMove();
}

void CThread::EventWaitForSound( Event *ev ) {
	str   sound;
	float delay;

	ClearWaitFor();
	DoMove();

	sound = ev->GetString( 1 );

	delay = gi.SoundLength( sound.c_str() );
	if ( delay < 0 ) {
		gi.DPrintf( "Lip file not found for dialog %s\n", sound.c_str() );
	}

	if ( ev->NumArgs() > 1 ) {
		delay += ev->GetFloat( 2 );
	}

	DelayedStart( delay );
	doneProcessing = true;
}

void CThread::EventWaitForDialog( Event *ev ) {
	Actor *act;
	float  delay;

	act = (Actor *)ev->GetEntity( 1 );
	if ( !act ) {
		gi.DPrintf( "WaitForDialog: Can't find entity\n" );
		return;
	}

	if ( act->isSubclassOf( Actor ) ) {
		delay = act->GetDialogRemainingTime();

		if ( ev->NumArgs() > 1 ) {
			delay += ev->GetFloat( 2 );
		}

		DelayedStart( delay );
		doneProcessing = true;
	}
}

void CThread::CPrint( Event *ev ) {
	gi.centerprintf( &g_entities[0], "%s", ev->GetString( 1 ) );
}

void CThread::Print( Event *ev ) {
	int i;
	int n;

	n = ev->NumArgs();
	for ( i = 1; i <= n; i++ ) {
		gi.DPrintf( "%s", ev->GetString( i ) );
	}
}

void CThread::PrintInt( Event *ev ) {
	gi.DPrintf( "%d", ev->GetInteger( 1 ) );
}

void CThread::PrintFloat( Event *ev ) {
	gi.DPrintf( "%.2f", ev->GetFloat( 1 ) );
}

void CThread::PrintVector( Event *ev ) {
	Vector vec;

	vec = ev->GetVector( 1 );
	gi.DPrintf( "(%.2f %.2f %.2f)", vec.x, vec.y, vec.z );
}

void CThread::ScriptCallback( Event *ev ) {
	const char *label;

	if ( threadDying ) {
		return;
	}

	label = ev->GetString( 2 );

	if ( !Goto( label ) ) {
		ev->Error( "Label '%s' not found", label );
	} else {
		// kill any execute events (in case our last command was "wait")
		ClearWaitFor();
		// start right away
		Start();
	}
}

void CThread::DoMove( void ) {
	int     entnum;
	Entity *ent;
	Event  *event;
	int     count;
	int     i;

	count = updateList.NumObjects();

	for ( i = 1; i <= count; i++ ) {
		entnum = updateList.ObjectAt( i );
		ent = G_GetEntity( entnum );
		if ( ent && ent->ValidEvent( EV_ProcessCommands ) ) {
			event = new Event( EV_ProcessCommands );
			event->SetThread( this );
			ent->PostEvent( event, 0 );
		} else {
			// try to remove this from the update list
			if ( waitingNumObjects > 0 ) {
				waitingNumObjects--;
			}
		}
	}

#ifdef ALICE_VITA
	// This list holds only integers. Pop from the tail so every element
	// is retired before the next command, keeping the same capacity.
	while ( updateList.NumObjects() )
		updateList.RemoveObjectAt( updateList.NumObjects() );
#else
	updateList.ClearObjectList();
#endif
}

void CThread::CacheResourceEvent( Event *ev ) {
	if ( precache->integer ) {
		CacheResource( ev->GetString( 1 ), world );
	}
}

void CThread::RegisterAlias( Event *ev ) {
	str parameters;
	int i;

	// Get the parameters for this alias command
	for ( i = 3; i <= ev->NumArgs(); i++ ) {
		parameters += ev->GetString( i );
		parameters += " ";
	}

	gi.GlobalAlias_Add( ev->GetString( 1 ), ev->GetString( 2 ), parameters.c_str() );
}

void CThread::RegisterAliasAndCache( Event *ev ) {
	RegisterAlias( ev );

	if ( precache->integer ) {
		CacheResource( ev->GetString( 2 ) );
	}
}

void CThread::MapEvent( Event *ev ) {
	G_BeginIntermission( ev->GetString( 1 ) );
	doneProcessing = true;
}

void CThread::SetCvarEvent( Event *ev ) {
	str name;

	name = ev->GetString( 1 );
	if ( name != "" ) {
		gi.cvar_set( name.c_str(), ev->GetString( 2 ) );
	}
}

void CThread::CueCamera( Event *ev ) {
	float   switchTime;
	Entity *ent;

	if ( ev->NumArgs() > 1 ) {
		switchTime = ev->GetFloat( 2 );
	} else {
		switchTime = 0;
	}

	ent = ev->GetEntity( 1 );
	if ( ent ) {
		SetCamera( ent, switchTime );
	} else {
		ev->Error( "Camera named %s not found", ev->GetString( 1 ) );
	}
}

void CThread::CuePlayer( Event *ev ) {
	float switchTime;

	if ( ev->NumArgs() > 0 ) {
		switchTime = ev->GetFloat( 1 );
	} else {
		switchTime = 0;
	}

	SetCamera( NULL, switchTime );
}

//FIXME
//Move this to someplace Level class.
static float last_fraction = 1.0f / 8.0f;

void CThread::Letterbox( Event *ev ) {
	float time;

	if ( ev->NumArgs() < 1 ) {
		warning( "CThread::Letterbox", "time parameter required!\n" );
		return;
	}

	last_fraction = 1.0f / 8.0f;
	time = ev->GetFloat( 1 );
	if ( ev->NumArgs() > 1 ) {
		last_fraction = ev->GetFloat( 2 );
	}

	level.m_letterbox_time_start = time;
	level.m_letterbox_time = time;
	level.m_letterbox_dir = letterbox_in;
	level.m_letterbox_fraction = last_fraction;
}

void CThread::ClearLetterbox( Event *ev ) {
	float time;

	time = ev->GetFloat( 1 );
	level.m_letterbox_time_start = time;
	level.m_letterbox_dir = letterbox_out;
	level.m_letterbox_time = time;
	level.m_letterbox_fraction = last_fraction;
}

void CThread::FadeIn( Event *ev ) {
	float time;
	float r;
	float g;
	float b;
	float alpha;
	int   style;

	if ( level.died_already ) {
		return;
	}

	time = ev->GetFloat( 1 );
	r = ev->GetFloat( 2 );
	g = ev->GetFloat( 3 );
	b = ev->GetFloat( 4 );
	alpha = ev->GetFloat( 5 );
	style = 0;
	if ( ev->NumArgs() > 5 ) {
		style = ev->GetInteger( 6 );
	}

	level.m_fade_type = fadein;
	level.m_fade_time_start = time;
	level.m_fade_time = time;
	level.m_fade_color[0] = r;
	level.m_fade_color[1] = g;
	level.m_fade_color[2] = b;
	level.m_fade_alpha = alpha;

	if ( style == 0 ) {
		level.m_fade_style = alphablend;
	} else if ( style == 1 ) {
		level.m_fade_style = additive;
	} else if ( style == 2 ) {
		level.m_fade_style = drug;
	} else if ( style == 3 ) {
		level.m_fade_style = ice;
	}
}

void CThread::FadeOut( Event *ev ) {
	float time;
	float r;
	float g;
	float b;
	float alpha;
	int   style;

	time = ev->GetFloat( 1 );
	r = ev->GetFloat( 2 );
	g = ev->GetFloat( 3 );
	b = ev->GetFloat( 4 );
	alpha = ev->GetFloat( 5 );
	style = 0;
	if ( ev->NumArgs() > 5 ) {
		style = ev->GetInteger( 6 );
	}

	level.m_fade_type = fadeout;
	level.m_fade_time_start = time;
	level.m_fade_time = time;
	level.m_fade_color[0] = r;
	level.m_fade_color[1] = g;
	level.m_fade_color[2] = b;
	level.m_fade_alpha = alpha;

	if ( style == 0 ) {
		level.m_fade_style = alphablend;
	} else if ( style == 1 ) {
		level.m_fade_style = additive;
	} else if ( style == 2 ) {
		level.m_fade_style = drug;
	} else if ( style == 3 ) {
		level.m_fade_style = ice;
	}
}

void CThread::DrugView( Event *ev ) {
	int     on;
	Entity *player;

	on = ev->GetInteger( 1 );
	player = g_entities[0].entity;
	if ( player ) {
		if ( on ) {
			player->client->ps.pm_flags |= PMF_DRUGVIEW;
		} else {
			player->client->ps.pm_flags &= ~PMF_DRUGVIEW;
		}
	}
}

void CThread::MusicEvent( Event *ev ) {
	const char *current;
	const char *fallback;

	current = ev->GetString( 1 );
	fallback = NULL;
	if ( ev->NumArgs() > 1 ) {
		fallback = ev->GetString( 2 );
	}

	ChangeMusic( current, fallback, qfalse );
}

void CThread::MusicVolumeEvent( Event *ev ) {
	float volume;
	float fade_time;

	volume = ev->GetFloat( 1 );
	fade_time = ev->GetFloat( 2 );

	ChangeMusicVolume( volume, fade_time );
}

void CThread::RestoreMusicVolumeEvent( Event *ev ) {
	RestoreMusicVolume( ev->GetFloat( 1 ) );
}

void CThread::ForceMusicEvent( Event *ev ) {
	const char *current;
	const char *fallback;

	current = ev->GetString( 1 );
	fallback = NULL;
	if ( ev->NumArgs() > 1 ) {
		fallback = ev->GetString( 2 );
	}

	ChangeMusic( current, fallback, qtrue );
}

void CThread::SoundtrackEvent( Event *ev ) {
	ChangeSoundtrack( ev->GetString( 1 ) );
}

void CThread::SetCinematic( Event *ev ) {
	Player *player;

	player = (Player *)G_GetEntity( 0 );
	player->ForceState( "STAND", "STAND" );
	if ( Director.KillThread( "DrugFade" ) ) {
		if ( ( level.m_fade_style == drug ) ||
			( !( player->client->ps.pm_flags & PMF_DRUGVIEW ) && ( level.m_fade_type == fadeout ) && ( level.m_fade_color == vec_zero ) ) ) {
			G_ClearFade();
		}
		player->client->ps.pm_flags &= ~PMF_DRUGVIEW;
	}
	level.dead_time_end = 0;
	level.cinematic = qtrue;
}

void CThread::SetLevelAI( Event *ev ) {
	qboolean on;

	on = qfalse;
	if ( ev->NumArgs() > 0 ) {
		on = (qboolean)ev->GetBoolean( 1 );
	}

	if ( on ) {
		level.ai_on = qtrue;
	} else {
		level.ai_on = qfalse;
	}
}

void CThread::SetSkipThread( Event *ev ) {
	world->SetSkipThread( ev );
}

void CThread::StuffCommand( Event *ev ) {
	str command;
	int i;

	for ( i = 1; i <= ev->NumArgs(); i++ ) {
		command += ev->GetString( i );
		command += " ";
	}

	if ( command.length() ) {
		command += "\n";
		gi.SendConsoleCommand( command.c_str() );
	}
}

void CThread::KillEnt( Event *ev ) {
	int     num;
	Entity *ent;

	if ( ev->NumArgs() != 1 ) {
		ev->Error( "No args passed in" );
		return;
	}

	num = ev->GetInteger( 1 );
	if ( ( num < 0 ) || ( num >= globals.max_entities ) ) {
		ev->Error( "Value out of range.  Possible values range from 0 to %d.\n", globals.max_entities );
		return;
	}

	ent = G_GetEntity( num );
	if ( !ent ) {
		return;
	}
	ent->Damage( world, world, ent->max_health + 25, vec_zero, vec_zero, vec_zero, 0, 0, 0 );
}

void CThread::RemoveEnt( Event *ev ) {
	int     num;
	Entity *ent;

	if ( ev->NumArgs() != 1 ) {
		ev->Error( "No args passed in" );
		return;
	}

	num = ev->GetInteger( 1 );
	if ( ( num < 0 ) || ( num >= globals.max_entities ) ) {
		ev->Error( "Value out of range.  Possible values range from 0 to %d.\n", globals.max_entities );
		return;
	}

	ent = G_GetEntity( num );
	if ( !ent ) {
		return;
	}
	ent->PostEvent( Event( EV_Remove ), 0 );
}

void CThread::KillClass( Event *ev ) {
	int        except;
	str        classname;
	gentity_t *from;
	Entity    *ent;

	if ( ev->NumArgs() < 1 ) {
		ev->Error( "No args passed in" );
		return;
	}

	classname = ev->GetString( 1 );

	except = 0;
	if ( ev->NumArgs() == 2 ) {
		except = ev->GetInteger( 1 );
	}

	for ( from = &g_entities[game.maxclients]; from < &g_entities[globals.num_entities]; from++ ) {
		if ( !from->inuse ) {
			continue;
		}

		assert( from->entity );

		ent = from->entity;

		if ( ent->entnum == except ) {
			continue;
		}

		if ( ent->inheritsFrom( classname.c_str() ) ) {
			ent->Damage( world, world, ent->max_health + 25, vec_zero, vec_zero, vec_zero, 0, 0, 0 );
		}
	}
}

void CThread::RemoveClass( Event *ev ) {
	int        except;
	str        classname;
	gentity_t *from;
	Entity    *ent;

	if ( ev->NumArgs() < 1 ) {
		ev->Error( "No args passed in" );
		return;
	}

	classname = ev->GetString( 1 );

	except = 0;
	if ( ev->NumArgs() == 2 ) {
		except = ev->GetInteger( 1 );
	}

	for ( from = &g_entities[game.maxclients]; from < &g_entities[globals.num_entities]; from++ ) {
		if ( !from->inuse ) {
			continue;
		}

		assert( from->entity );

		ent = from->entity;

		if ( ent->entnum == except )
			continue;

		if ( ent->inheritsFrom( classname.c_str() ) ) {
			ent->PostEvent( Event( EV_Remove ), 0 );
		}
	}
}

void CThread::GetEntityEvent( Event *ev ) {
	str         name = ev->GetString( 1 );
	TargetList *tlist;

	if ( name[0] == '*' ) {
		ev->ReturnEntity( G_GetEntity( atoi( &name[1] ) ) );
	} else {
		tlist = world->GetTargetList( name, qfalse );
		if ( tlist ) {
			ev->ReturnEntity( tlist->GetNextEntity( NULL ) );
		} else {
			ev->ReturnEntity( NULL );
		}
	}
}

void CThread::RandomFloat( Event *ev ) {
	ev->ReturnFloat( G_Random( ev->GetFloat( 1 ) ) );
}

void CThread::RandomInteger( Event *ev ) {
	ev->ReturnFloat( (int)G_Random( ev->GetInteger( 1 ) ) );
}

void CThread::SetLightStyle( Event *ev ) {
	gi.SetLightStyle( ev->GetInteger( 1 ), ev->GetString( 2 ) );
}

void CThread::KillThreadEvent( Event *ev ) {
	Director.KillThread( ev->GetString( 1 ) );
}

void CThread::SetThreadName( Event *ev ) {
	threadName = ev->GetString( 1 );
}

CLASS_DECLARATION( Interpreter, CThread, NULL ) {
	{ &EV_ScriptThread_Execute, &CThread::ExecuteFunc },
	{ &EV_MoveDone, &CThread::ObjectMoveDone },
	{ &EV_ScriptThread_Callback, &CThread::ScriptCallback },
	{ &EV_ScriptThread_ThreadCallback, &CThread::ThreadCallback },
	{ &EV_ScriptThread_DeathCallback, &CThread::DeathCallback },
	{ &EV_ScriptThread_CreateThread, &CThread::CreateThread },
	{ &EV_ScriptThread_TerminateThread, &CThread::TerminateThread },
	{ &EV_ScriptThread_Pause, &CThread::EventPause },
	{ &EV_ScriptThread_Wait, &CThread::EventWait },
	{ &EV_ScriptThread_WaitFor, &CThread::EventWaitFor },
	{ &EV_ScriptThread_WaitForThread, &CThread::EventWaitForThread },
	{ &EV_ScriptThread_WaitForDeath, &CThread::EventWaitForDeath },
	{ &EV_ScriptThread_WaitForSound, &CThread::EventWaitForSound },
	{ &EV_ScriptThread_WaitForDialog, &CThread::EventWaitForDialog },
	{ &EV_ScriptThread_WaitForPlayer, &CThread::EventWaitForPlayer },
	{ &EV_ScriptThread_CPrint, &CThread::CPrint },
	{ &EV_ScriptThread_Print, &CThread::Print },
	{ &EV_ScriptThread_PrintInt, &CThread::PrintInt },
	{ &EV_ScriptThread_PrintFloat, &CThread::PrintFloat },
	{ &EV_ScriptThread_PrintVector, &CThread::PrintVector },
	{ &EV_ScriptThread_NewLine, &CThread::NewLine },
	{ &EV_ScriptThread_Assert, &CThread::Assert },
	{ &EV_ScriptThread_Break, &CThread::Break },
	{ &EV_ScriptThread_Trigger, &CThread::TriggerEvent },
	{ &EV_ScriptThread_StuffCommand, &CThread::StuffCommand },
	{ &EV_ScriptThread_Spawn, &CThread::Spawn },
	{ &EV_ScriptThread_Precache_Cache, &CThread::CacheResourceEvent },
	{ &EV_ScriptThread_RegisterAlias, &CThread::RegisterAlias },
	{ &EV_ScriptThread_RegisterAliasAndCache, &CThread::RegisterAliasAndCache },
	{ &EV_ScriptThread_Map, &CThread::MapEvent },
	{ &EV_ScriptThread_SetCvar, &CThread::SetCvarEvent },
	{ &EV_ScriptThread_CueCamera, &CThread::CueCamera },
	{ &EV_ScriptThread_CuePlayer, &CThread::CuePlayer },
	{ &EV_ScriptThread_FreezePlayer, &CThread::FreezePlayer },
	{ &EV_ScriptThread_ReleasePlayer, &CThread::ReleasePlayer },
	{ &EV_ScriptThread_FadeIn, &CThread::FadeIn },
	{ &EV_ScriptThread_FadeOut, &CThread::FadeOut },
	{ &EV_ScriptThread_FadeIsActive, &CThread::FadeIsActive },
	{ &EV_ScriptThread_ClearFade, &CThread::ClearFade },
	{ &EV_ScriptThread_Letterbox, &CThread::Letterbox },
	{ &EV_ScriptThread_ClearLetterbox, &CThread::ClearLetterbox },
	{ &EV_ScriptThread_DrugView, &CThread::DrugView },
	{ &EV_ScriptThread_MusicEvent, &CThread::MusicEvent },
	{ &EV_ScriptThread_ForceMusicEvent, &CThread::ForceMusicEvent },
	{ &EV_ScriptThread_MusicVolumeEvent, &CThread::MusicVolumeEvent },
	{ &EV_ScriptThread_RestoreMusicVolumeEvent, &CThread::RestoreMusicVolumeEvent },
	{ &EV_ScriptThread_SoundtrackEvent, &CThread::SoundtrackEvent },
	{ &EV_ScriptThread_RestoreSoundtrackEvent, &CThread::RestoreSoundtrackEvent },
	{ &EV_ScriptThread_SetCinematic, &CThread::SetCinematic },
	{ &EV_ScriptThread_SetNonCinematic, &CThread::SetNonCinematic },
	{ &EV_ScriptThread_SetLevelAI, &CThread::SetLevelAI },
	{ &EV_ScriptThread_SetSkipThread, &CThread::SetSkipThread },
	{ &EV_ScriptThread_KillEnt, &CThread::KillEnt },
	{ &EV_ScriptThread_RemoveEnt, &CThread::RemoveEnt },
	{ &EV_ScriptThread_KillClass, &CThread::KillClass },
	{ &EV_ScriptThread_RemoveClass, &CThread::RemoveClass },
	{ &EV_ScriptThread_FakePlayer, &CThread::FakePlayer },
	{ &EV_ScriptThread_RemoveFakePlayer, &CThread::RemoveFakePlayer },
	{ &EV_AI_RecalcPaths, &CThread::PassToPathmanager },
	{ &EV_AI_CalcPath, &CThread::PassToPathmanager },
	{ &EV_AI_DisconnectPath, &CThread::PassToPathmanager },
	{ &EV_ScriptThread_GetEntity, &CThread::GetEntityEvent },
	{ &EV_ScriptThread_RandomFloat, &CThread::RandomFloat },
	{ &EV_ScriptThread_RandomInteger, &CThread::RandomInteger },
	{ &EV_ScriptThread_CameraCommand, &CThread::CameraCommand },
	{ &EV_ScriptThread_SetLightStyle, &CThread::SetLightStyle },
	{ &EV_ScriptThread_KillThreadEvent, &CThread::KillThreadEvent },
	{ &EV_ScriptThread_SetThreadNameEvent, &CThread::SetThreadName },
	{ NULL, NULL }
};
void CThread::ClearWaitFor( void ) {
	waitUntil = 0;
	waitingForList = NULL;
	waitingNumObjects = 0;
	waitingForThread = NULL;
#ifdef ALICE_VITA
	// An empty wait is common on both the start and end of a move.
	if ( waitingForDeath.length() )
		waitingForDeath = "";
#else
	waitingForDeath = "";
#endif
	waitingForPlayer = qfalse;
}

void CThread::EventPause( Event *ev ) {
	DoMove();
	ClearWaitFor();
	doneProcessing = true;
}

void CThread::EventWaitForPlayer( Event *ev ) {
	if ( !Director.PlayerReady() ) {
		doneProcessing = true;
		ClearWaitFor();
		waitingForPlayer = qtrue;
		DoMove();
	}
}

void CThread::NewLine( Event *ev ) {
	gi.DPrintf( "\n" );
}

void CThread::Assert( Event *ev ) {
	assert( ev->GetFloat( 1 ) );
}

void CThread::Break( Event *ev ) {
	// Break into the debugger
	__debugbreak();
}

void CThread::ThreadCallback( Event *ev ) {
	CThread *thread;

	if ( threadDying ) {
		return;
	}

	thread = ev->GetThread();

	if ( thread && ( thread == waitingForThread ) ) {
		ClearWaitFor();
		Start();
	}
}

void CThread::DeathCallback( Event *ev ) {
	if ( threadDying ) {
		return;
	}

	ClearWaitFor();
	// start right away
	DelayedStart( 0 );
}

void CThread::FreezePlayer( Event *ev ) {
	level.playerfrozen = qtrue;
}

void CThread::ReleasePlayer( Event *ev ) {
	level.playerfrozen = qfalse;
}

void CThread::FakePlayer( Event *ev ) {
	Player *player;

	player = (Player *)g_entities[0].entity;

	if ( player && player->edict->inuse && player->edict->client ) {
		player->FakePlayer( qfalse );
	}
}

void CThread::RemoveFakePlayer( Event *ev ) {
	Player *player;

	player = (Player *)g_entities[0].entity;

	if ( player && player->edict->inuse && player->edict->client ) {
		player->RemoveFakePlayer();
	}
}

void CThread::ClearFade( Event *ev ) {
	if ( level.died_already ) {
		return;
	}

	level.m_fade_time = -1;
	level.m_fade_type = fadein;
}

void CThread::FadeIsActive( Event *ev ) {
	if ( level.m_fade_time > 0 ) {
		ev->ReturnInteger( 1 );
	} else {
		ev->ReturnInteger( 0 );
	}
}

void CThread::RestoreSoundtrackEvent( Event *ev ) {
	RestoreSoundtrack();
}

void CThread::SetNonCinematic( Event *ev ) {
	level.cinematic = qfalse;
	world->skipthread = "";
}

void CThread::PassToPathmanager( Event *ev ) {
	PathManager.ProcessEvent( ev );
}

CThread::CThread() {
	ClearWaitFor();
}

void CThread::Archive( Archiver &arc ) {
	int ptr;

	Interpreter::Archive( arc );

	arc.ArchiveFloat( &waitUntil );
	ptr = ( waitingForThread != NULL );
	arc.ArchiveInteger( &ptr );
	if ( ptr ) {
		arc.ArchiveObjectPointer( (Class **)&waitingForThread );
	}

	arc.ArchiveString( &waitingForDeath );
	arc.ArchiveBoolean( &waitingForPlayer );
	ptr = ( waitingForList != NULL );
	arc.ArchiveInteger( &ptr );
	if ( ptr ) {
		arc.ArchiveObjectPointer( (Class **)&waitingForList );
	}

	arc.ArchiveInteger( &waitingNumObjects );
}

void CThread::ExecuteFunc( Event *ev ) {
	ClearWaitFor();
	Execute( ev );
}


qboolean CThread::WaitingFor( Entity *obj ) {
	if ( waitingForList && waitingForList->list.ObjectInList( obj ) ) {
		return qtrue;
	}

	return qfalse;
}

void CThread::ObjectMoveDone( Event *ev ) {
	Entity *obj;

	obj = ev->GetEntity( 1 );
	if ( WaitingFor( obj ) ) {
		waitingNumObjects--;
		if ( waitingNumObjects <= 0 ) {
			ClearWaitFor();
			// start right away
			DelayedStart( 0 );
		}
	}
}

void CThread::EventWaitFor( Event *ev ) {
	Entity     *ent;
	Entity     *tent;
	TargetList *tlist;
	const char *tname;
	int         i;

	ClearWaitFor();
	doneProcessing = true;

	ent = ev->GetEntity( 1 );
	if ( ent ) {
		tname = ent->TargetName();
#ifdef ALICE_VITA
		// TargetName() returns targetname.c_str(). Preserve the original
		// owned copy if the name is about to be inserted into the world.
		tlist = world->GetTargetList( ent->targetname, qfalse );
		if ( !tlist )
			tlist = world->GetTargetList( str( tname ), qtrue );
#else
		tlist = world->GetTargetList( str( tname ), qtrue );
#endif
		waitingForList = tlist;

		//
		// set the number of objects that belong to this targetname
		//
		waitingNumObjects = tlist->list.NumObjects();

		//
		// make sure all these objects are in the update list
		//
		for ( i = 1; i <= waitingNumObjects; i++ ) {
			tent = tlist->list.ObjectAt( i );
			// add the object to the update list to make sure we tell it to do a move
			if ( !updateList.ObjectInList( tent->entnum ) ) {
				updateList.AddObject( tent->entnum );
			}
		}

		if ( waitingNumObjects <= 0 ) {
			waitingNumObjects = 1;
			ev->Error( "no objects of targetname %s found.\n", tname );
		}
	}

	DoMove();
}

void CThread::SendCommandToSlaves( const char *name, Event *ev ) {
	Event      *sendevent;
	Entity     *ent;
	TargetList *tlist;
	int         i;
	int         num;

	if ( name && name[0] ) {
		updateList.ClearObjectList();
		tlist = world->GetTargetList( str( name + 1 ), qtrue );
		num = tlist->list.NumObjects();
		for ( i = 1; i <= num; i++ ) {
			ent = tlist->list.ObjectAt( i );

			assert( ent );

			sendevent = new Event( *ev );

			if ( !updateList.ObjectInList( ent->entnum ) ) {
				updateList.AddObject( ent->entnum );

				// Tell the object that we're about to send it some orders
				ent->ProcessEvent( EV_Script_NewOrders );
			}

			// Send the command
			ent->ProcessEvent( sendevent );
		}

		if ( !num ) {
			warning( "SendCommandToSlaves", "Could not find target %s in world.\n", name );
		}
	}

	//
	// free up the event
	//
	delete ev;
}

void CThread::TriggerEvent( Event *ev ) {
	const char *name;
	Event      *event;
	Entity     *ent;
	TargetList *tlist;
	int         i;
	int         num;

	name = ev->GetString( 1 );

	// Check for object commands
	if ( name && name[0] == '$' ) {
		tlist = world->GetTargetList( str( name + 1 ), qtrue );
		num = tlist->list.NumObjects();
		for ( i = 1; i <= num; i++ ) {
			ent = tlist->list.ObjectAt( i );

			assert( ent );

			event = new Event( EV_Activate );
			event->SetSource( EV_FROM_SCRIPT );
			event->SetThread( this );
			event->SetLineNumber( ev->GetLineNumber() );
			event->AddEntity( world );
			ent->ProcessEvent( event );
		}
	} else if ( name[0] == '*' ) { // Check for entnum commands
		if ( !IsNumeric( &name[1] ) ) {
			RunError( "Expecting numeric value for * command, but found '%s'\n", &name[1] );
		} else {
			ent = G_GetEntity( atoi( &name[1] ) );
			if ( ent ) {
				event = new Event( EV_Activate );
				event->SetSource( EV_FROM_SCRIPT );
				event->SetThread( this );
				event->SetLineNumber( ev->GetLineNumber() );
				event->AddEntity( world );
				ent->ProcessEvent( event );
			} else {
				RunError( "Entity not found for * command\n" );
			}
		}
		return;
	} else {
		RunError( "Invalid entity reference '%s'.\n", name );
	}
}

void CThread::CameraCommand( Event *ev ) {
	Event      *e;
	const char *cmd;
	int         i;
	int         n;

	if ( !ev->NumArgs() ) {
		ev->Error( "Usage: cam [command] [arg 1]...[arg n]" );
		return;
	}

	cmd = ev->GetString( 1 );
	if ( Event::Exists( cmd ) ) {
		e = new Event( cmd );
		e->SetSource( EV_FROM_SCRIPT );
		e->SetThread( this );
		e->SetLineNumber( ev->GetLineNumber() );

		n = ev->NumArgs();
		for ( i = 2; i <= n; i++ ) {
			e->AddToken( ev->GetToken( i ) );
		}

		CameraMan.ProcessEvent( e );
	} else {
		ev->Error( "Unknown camera command '%s'.\n", cmd );
	}
}

void CThread::Parse( const char *filename ) {
	str    token;
	Script script;
	int    eventnum;
	Event *event;

	script.LoadFile( filename );
	while ( script.TokenAvailable( qtrue ) ) {
		token = script.GetToken( qtrue );
		if ( token == "end" ) {
			break;
		}

		eventnum = Event::FindEvent( token );
		if ( !eventnum ) {
			gi.DPrintf( "Unknown command '%s' in %s\n", token.c_str(), filename );
			script.SkipToEOL();
		} else {
			event = new Event( eventnum );
			while ( script.TokenAvailable( qfalse ) ) {
				event->AddToken( script.GetToken( qfalse ) );
			}

			ProcessEvent( event );
		}
	}
}

void CThread::ProcessCommand( int argc, const char **argv ) {
	str     command;
	str     name;
	Event  *event;
	Entity *ent;

	if ( argc < 1 ) {
		return;
	}

	name = argv[0];
	if ( argc > 1 ) {
		command = argv[1];
	}

	// Check for object commands
	if ( name[0] == '$' ) {
		if ( Event::FindEvent( command.c_str() ) ) {
			event = new Event( command );
			event->SetSource( EV_FROM_SCRIPT );
			event->SetThread( this );
			event->SetLineNumber( 0 );
			event->AddTokens( argc - 2, &argv[2] );
			SendCommandToSlaves( name.c_str(), event );
		}
		return;
	}

	// Check for entnum commands
	if ( name[0] == '*' ) {
		if ( !IsNumeric( &name[1] ) ) {
			gi.Printf( "Expecting numeric value for * command, but found '%s'\n", &name[1] );
		} else if ( Event::FindEvent( command.c_str() ) ) {
			ent = G_GetEntity( atoi( &name[1] ) );
			if ( ent ) {
				event = new Event( command );
				event->SetSource( EV_FROM_SCRIPT );
				event->SetThread( this );
				event->SetLineNumber( 0 );
				event->AddTokens( argc - 2, &argv[2] );
				ent->ProcessEvent( event );
			} else {
				gi.Printf( "Entity not found for * command\n" );
			}
		}
		return;
	}

	// Handle global commands
	if ( Event::FindEvent( name.c_str() ) ) {
		event = new Event( name );
		event->SetSource( EV_FROM_SCRIPT );
		event->SetThread( this );
		event->SetLineNumber( 0 );
		event->AddTokens( argc - 1, &argv[1] );
		if ( !ProcessEvent( event ) ) {
			gi.Printf( "Invalid global command '%s'\n", name.c_str() );
		}
	}
}

void CThread::Spawn( Event *ev ) {
	Entity     *tent;
	const char *name;
	ClassDef   *cls;
	int         n;
	int         i;
	const char *targetname;
	const char *value;

	if ( ev->NumArgs() < 1 ) {
		ev->Error( "Usage: spawn entityname [keyname] [value]..." );
		return;
	}

	// create a new entity
	SpawnArgs args;

	name = ev->GetString( 1 );

	if ( name ) {
		cls = getClassForID( name );
		if ( !cls ) {
			cls = getClass( name );
		}

		if ( !cls ) {
			str n;

			n = name;
			if ( !strstr( n.c_str(), ".tik" ) ) {
				n += ".tik";
			}
			args.setArg( "model", n.c_str() );
		} else {
			args.setArg( "classname", name );
		}
	}

	if ( ev->NumArgs() > 2 ) {
		n = ev->NumArgs();
		for ( i = 2; i <= n; i += 2 ) {
			args.setArg( ev->GetString( i ), ev->GetString( i + 1 ) );
		}
	}

	cls = args.getClassDef();
	if ( !cls ) {
		ev->Error( "'%s' is not a valid entity name", name );
		return;
	}

	// If there is a spawntarget set, then use that entity's origin and angles
	targetname = args.getArg( "spawntarget" );

	if ( targetname ) {
		tent = G_FindTarget( NULL, targetname );
		if ( tent ) {
			args.setArg( "origin", va( "%f %f %f", tent->origin[0], tent->origin[1], tent->origin[2] ) );
			args.setArg( "angle", va( "%f", tent->angles[1] ) );
		} else {
			ev->Error( "Can't find targetname %s", targetname );
		}
	}

	//
	// make sure to setup spawnflags properly
	//
	level.spawnflags = 0;
	value = args.getArg( "spawnflags" );
	if ( value ) {
		level.spawnflags = atoi( value );
	}

	ev->ReturnEntity( args.Spawn() );
}
