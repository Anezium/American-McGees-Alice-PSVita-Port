#include "server.h"
#ifdef ALICE_VITA
#include "../../vita/save.h"
#endif

extern	cvar_t	*fs_mapdir;

int				server_loading;
int				savegame_result;

/*
===============================================================================

OPERATOR CONSOLE ONLY COMMANDS

These commands can only be entered from stdin or by a remote operator datagram
===============================================================================
*/

client_t *SV_SetPlayer( void ) {
	client_t	*cl;
	int			i;
	int			idnum;
	char		*s;
	char		cleanName[64];

	// make sure server is running
	if ( !com_sv_running->integer ) {
		return NULL;
	}

	if ( Cmd_Argc() < 2 ) {
		Com_Printf( "No player specified.\n" );
		return NULL;
	}

	s = Cmd_Argv(1);

	if ( s[0] >= '0' && s[0] <= '9' ) {
		idnum = atoi( s );
		if ( idnum < 0 || idnum >= sv_maxclients->integer ) {
			Com_Printf( "Bad client slot: %i\n", idnum );
			return NULL;
		}

		cl = &svs.clients[idnum];
		if ( !cl->state ) {
			Com_Printf( "Client %i is not active\n", idnum );
			return NULL;
		}
		return cl;
	}

	// check for a name match
	for ( i=0, cl=svs.clients ; i < sv_maxclients->integer ; i++,cl++ ) {
		if ( !cl->state ) {
			continue;
		}
		if ( !Q_stricmp( cl->name, s ) ) {
			return cl;
		}

		Q_strncpyz( cleanName, cl->name, sizeof(cleanName) );
		Q_CleanStr( cleanName );
		if ( !Q_stricmp( cleanName, s ) ) {
			return cl;
		}
	}

	Com_Printf( "User %s is not on the server\n", s );

	return NULL;
}

//=========================================================


/*
==================
SV_Map_f

Restart the server on a different map
==================
*/
static void SV_Map_f( void ) {
	char		*cmd;
	char		*spawnpos;
	char		server[MAX_QPATH];
	char		mapname[MAX_QPATH];
	char		expanded[MAX_QPATH];

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "USAGE: map <map>\n" );
		return;
	}

	if ( developer->integer && fs_mapdir->string[0] ) {
		Com_sprintf( server, sizeof( server ), "%s/%s", fs_mapdir->string, Cmd_Argv(1) );
	} else {
		Com_sprintf( server, sizeof( server ), "%s", Cmd_Argv(1) );
	}
	Com_BackslashToSlash( server );

	spawnpos = strchr( server, '$' );
	if ( spawnpos ) {
		Q_strncpyz( mapname, server, spawnpos - server + 1 );
	} else {
		strcpy( mapname, server );
	}

	// make sure the level exists before trying to change, so that
	// a typo at the server console won't end the game
	Com_sprintf (expanded, sizeof(expanded), "maps/%s.bsp", mapname);
	if ( FS_ReadFile (expanded, NULL) == -1 ) {
		Com_Printf ("Can't find map %s\n", expanded);
		return;
	}

	// force latched values to get set
	Cvar_Get ("g_gametype", "0", CVAR_SERVERINFO | CVAR_LATCH );

	cmd = Cmd_Argv(0);
	if( Q_stricmpn( cmd, "sp", 2 ) == 0 ) {
		Cvar_SetValue( "g_gametype", 2 );
		Cvar_SetValue( "sv_maxclients", 1 );
		cmd += 2;
	}
	else {
		if( sv_gametype->integer == 2 ) {
			Cvar_SetValue( "g_gametype", 0 );
		}
	}

	if ( !developer->integer ) {
		if ( !strcmp( cmd, "devmap" ) ) {
			Cvar_Set( "cheats", "1" );
		} else {
			Cvar_Set( "cheats", "0" );
		}
	}

	Com_WipeSavegame( "current" );
	strcpy( svs.gameName, "current" );
	Cvar_Set( "nextmap", "" );
	SCR_StopCinematic();

	// start up the map
	SV_SpawnServer( server, qfalse, qfalse );
}

/*
================
SV_MapRestart_f

Completely restarts a level, but doesn't send a new gamestate to the clients.
This allows fair starts with variable load times.
================
*/
static void SV_MapRestart_f( void ) {
	// make sure we aren't restarting twice in the same frame
	if ( com_frameTime == sv.serverId ) {
		return;
	}

	// make sure server is running
	if ( !com_sv_running->integer ) {
		Com_Printf( "Server is not running.\n" );
		return;
	}

	SV_SpawnServer( svs.serverName, qfalse, qtrue );
}

//===============================================================

/*
==================
SV_Kick_f

Kick a user off of the server  FIXME: move to game
==================
*/
static void SV_Kick_f( void ) {
	client_t	*cl;

	// make sure server is running
	if ( !com_sv_running->integer ) {
		Com_Printf( "Server is not running.\n" );
		return;
	}

	if ( Cmd_Argc() != 2 ) {
		Com_Printf ("Usage: kick <user>\n");
		return;
	}

	cl = SV_SetPlayer();
	if ( !cl ) {
		return;
	}
	if( cl->netchan.remoteAddress.type == NA_LOOPBACK ) {
		Com_Printf("Can not kick host player\n");
		return;
	}

	SV_DropClient( cl, "was kicked" );
	cl->lastPacketTime = svs.time;	// in case there is a funny zombie
}

/*
================
SV_Status_f
================
*/
static void SV_Status_f( void ) {
	int			i, j, l;
	client_t	*cl;
	playerState_t	*ps;
	const char		*s;
	int			ping;

	// make sure server is running
	if ( !com_sv_running->integer ) {
		Com_Printf( "Server is not running.\n" );
		return;
	}

	Com_Printf ("map: %s\n", sv_mapname->string );

	Com_Printf ("num score ping name            lastmsg address               qport rate\n");
	Com_Printf ("--- ----- ---- --------------- ------- --------------------- ----- -----\n");
	for (i=0,cl=svs.clients ; i < sv_maxclients->integer ; i++,cl++)
	{
		if (!cl->state)
			continue;
		Com_Printf ("%3i ", i);
		ps = SV_GameClientNum( i );

		if (cl->state == CS_CONNECTED)
			Com_Printf ("CNCT ");
		else if (cl->state == CS_ZOMBIE)
			Com_Printf ("ZMBI ");
		else
		{
			ping = cl->ping < 9999 ? cl->ping : 9999;
			Com_Printf ("%4i ", ping);
		}

		Com_Printf ("%s", cl->name);
		l = 16 - strlen(cl->name);
		for (j=0 ; j<l ; j++)
			Com_Printf (" ");

		Com_Printf ("%7i ", svs.time - cl->lastPacketTime );

		s = NET_AdrToString( cl->netchan.remoteAddress );
		Com_Printf ("%s", s);
		l = 22 - strlen(s);
		for (j=0 ; j<l ; j++)
			Com_Printf (" ");

		Com_Printf ("%5i", cl->netchan.qport);

		Com_Printf (" %5i", cl->rate);

		Com_Printf ("\n");
	}
	Com_Printf ("\n");
}

/*
==================
SV_ConSay_f
==================
*/
static void SV_ConSay_f(void) {
	char	*p;
	char	text[1024];

	// make sure server is running
	if ( !com_sv_running->integer ) {
		Com_Printf( "Server is not running.\n" );
		return;
	}

	if ( Cmd_Argc () < 2 ) {
		return;
	}

	strcpy (text, "console: ");
	p = Cmd_Args();

	if ( *p == '"' ) {
		p++;
		p[strlen(p)-1] = 0;
	}

	Q_strcat(text, sizeof(text), p);

	SV_SendServerCommand(NULL, "chat \"%s\n\"", text);
}

/*
==================
SV_Heartbeat_f

Also called by SV_DropClient, SV_DirectConnect, and SV_SpawnServer
==================
*/
void SV_Heartbeat_f( void ) {
	svs.nextHeartbeatTime = -9999999;
}

/*
===========
SV_Serverinfo_f

Examine the serverinfo string
===========
*/
static void SV_Serverinfo_f( void ) {
	Com_Printf ("Server info settings:\n");
	Info_Print ( Cvar_InfoString( CVAR_SERVERINFO ) );
}


/*
===========
SV_Systeminfo_f

Examine or change the serverinfo string
===========
*/
static void SV_Systeminfo_f( void ) {
	Com_Printf ("System info settings:\n");
	Info_Print ( Cvar_InfoString( CVAR_SYSTEMINFO ) );
}


/*
===========
SV_DumpUser_f

Examine all a users info strings FIXME: move to game
===========
*/
static void SV_DumpUser_f( void ) {
	client_t	*cl;

	// make sure server is running
	if ( !com_sv_running->integer ) {
		Com_Printf( "Server is not running.\n" );
		return;
	}

	if ( Cmd_Argc() != 2 ) {
		Com_Printf ("Usage: info <userid>\n");
		return;
	}

	cl = SV_SetPlayer();
	if ( !cl ) {
		return;
	}

	Com_Printf( "userinfo\n" );
	Com_Printf( "--------\n" );
	Info_Print( cl->userinfo );
}


/*
=================
SV_KillServer
=================
*/
static void SV_KillServer_f( void ) {
	SV_Shutdown( "killserver" );
}

/*
==================
SV_RemoveOperatorCommands
==================
*/
void SV_RemoveOperatorCommands( void ) {
#if 0
	// removing these won't let the server start again
	Cmd_RemoveCommand ("heartbeat");
	Cmd_RemoveCommand ("kick");
	Cmd_RemoveCommand ("banUser");
	Cmd_RemoveCommand ("banClient");
	Cmd_RemoveCommand ("status");
	Cmd_RemoveCommand ("serverinfo");
	Cmd_RemoveCommand ("systeminfo");
	Cmd_RemoveCommand ("dumpuser");
	Cmd_RemoveCommand ("map_restart");
	Cmd_RemoveCommand ("sectorlist");
	Cmd_RemoveCommand ("say");
#endif
}

void SV_CopyPersistantFile( qboolean loading ) {
	char	current[MAX_OSPATH];
	char	saved[MAX_OSPATH];

	strcpy( current, Com_GetArchiveFileName( "current", SAVEGAME_PERSISTANT_EXTENSION ) );
	strcpy( saved, Com_GetArchiveFileName( svs.gameName, SAVEGAME_PERSISTANT_EXTENSION ) );
	if ( loading ) {
		FS_CopyGameFile( saved, current );
	} else {
		FS_CopyGameFile( current, saved );
	}
}

qboolean SV_ArchivePersistantFile( qboolean loading ) {
	const char	*filename;

	Com_DPrintf( "SV_ArchivePersistantFile()\n" );

	filename = Com_GetArchiveFileName( svs.gameName, SAVEGAME_PERSISTANT_EXTENSION );
	if ( loading ) {
		return ge->ReadPersistant( filename );
	}

	ge->WritePersistant( filename );
	return qtrue;
}

qboolean SV_ArchiveLevelFile( qboolean loading ) {
	const char			*filename;
	qboolean			success;
	fileHandle_t		f;
	savegamestruct_t	save;
	int					i;
	int					len;
	char				style[MAX_STRING_CHARS];

	Com_DPrintf( "SV_ArchiveLevelFile()\n" );

	filename = Com_GetArchiveFileName( svs.gameName, SAVEGAME_GAME_EXTENSION );
	if ( loading ) {
		success = ge->ReadLevel( filename );
		if ( success ) {
			filename = Com_GetArchiveFileName( svs.gameName, SAVEGAME_SERVER_EXTENSION );
			FS_FOpenFileRead( filename, &f, qfalse, qtrue );
			if ( f ) {
				FS_Read( &save, sizeof( save ), f );
				CM_ReadPortalState( f );
				for ( i = 0 ; i < MAX_LIGHTSTYLES ; i++ ) {
					if ( FS_Read( &len, sizeof( len ), f ) != (int)sizeof( len ) || len < 0 || len >= MAX_STRING_CHARS ) {
						break;
					}
					FS_Read( style, len, f );
					style[len] = 0;
					SV_SetLightStyle( i, style );
				}
				FS_FCloseFile( f );
			}
		}
		return success;
	}

	ge->WriteLevel( filename, qfalse );
	return qtrue;
}

qboolean SV_ArchiveServerFile( qboolean loading, qboolean autosave ) {
	fileHandle_t		f;
	time_t				aclock;
	savegamestruct_t	save;
	const char			*filename;
	char				cmdString[MAX_OSPATH];
	int					i;
	int					len;

	Com_DPrintf( "SV_ArchiveServerFile(%s)\n", autosave ? "true" : "false" );

	memset( &save, 0, sizeof( save ) );
	filename = Com_GetArchiveFileName( svs.gameName, SAVEGAME_SERVER_EXTENSION );
	if ( !loading ) {
		f = FS_FOpenFileWrite( filename );
		if ( !f ) {
			Com_Printf( "Couldn't write %s\n", filename );
			return qfalse;
		}

		time( &aclock );

		if ( !autosave ) {
			Com_sprintf( save.comment, sizeof( save.comment ), "%s", sv.configstrings[ CS_NAME ] );
		} else {
			Com_sprintf( save.comment, sizeof( save.comment ), "Starting %s", sv.configstrings[ CS_NAME ] );
		}
		save.time = aclock;
		strncpy( save.mapName, svs.mapName, sizeof( save.mapName ) );
		strncpy( save.saveName, svs.gameName, sizeof( save.saveName ) );
		save.serverTime = svs.time;

		FS_Write( &save, sizeof( save ), f );
		CM_WritePortalState( f );
		for ( i = 0 ; i < MAX_LIGHTSTYLES ; i++ ) {
			len = strlen( sv.configstrings[ CS_LIGHTSTYLES + i ] );
			FS_Write( &len, sizeof( len ), f );
			FS_Write( sv.configstrings[ CS_LIGHTSTYLES + i ], len, f );
		}
		FS_FCloseFile( f );

		Com_sprintf( cmdString, sizeof( cmdString ), "saveshot %s 256 256\n", Com_GetArchiveFileName( svs.gameName, SAVEGAME_IMAGE_EXTENSION ) );
		Cbuf_ExecuteText( EXEC_NOW, cmdString );
	} else {
		FS_FOpenFileRead( filename, &f, qfalse, qtrue );
		if ( !f ) {
			Com_Printf( "Couldn't read %s\n", filename );
			return qfalse;
		}

		if ( FS_Read( &save, sizeof( save ), f ) != (int)sizeof( save ) ) {
			FS_FCloseFile( f );
			Com_Printf( "Couldn't read %s\n", filename );
			return qfalse;
		}
		FS_FCloseFile( f );
		save.mapName[sizeof( save.mapName ) - 1] = 0;
		if ( !save.mapName[0] || strpbrk( save.mapName, "\";\r\n" ) ) {
			Com_Printf( "Couldn't read %s\n", filename );
			return qfalse;
		}
		Q_strncpyz( svs.mapName, save.mapName, sizeof( svs.mapName ) );
		svs.time = save.serverTime;
	}

	return qtrue;
}

void SV_Loadbrokengame_f( void ) {
	char	*name;

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "USAGE: loadbrokengame <name>\n" );
		return;
	}

	name = Cmd_Argv( 1 );
	Com_Printf( "Loading broken game...%s\n", name );

	if ( strstr( name, ".." ) || strpbrk( name, "/\\;\"" ) ) {
		Com_Printf( "Bad savedir.\n" );
		return;
	}
	Q_strncpyz( svs.gameName, name, sizeof( svs.gameName ) );

	if ( !SV_ArchiveServerFile( qtrue, qfalse ) ) {
		return;
	}

	SV_CopyPersistantFile( qtrue );
	Cvar_Set( "nextmap", "" );
	SCR_StopCinematic();
	SV_SpawnServer( svs.mapName, qtrue, qfalse );
}

void SV_Loadgame_f( void ) {
	char		*name;
	const char	*filename;
	char		text[1024];

	if ( !developer->integer && GetIntroStage() != -1 ) {
		return;
	}
	if ( sv_maxclients->integer > 1 ) {
		return;
	}
	if ( svs.clients && svs.clients[0].state == CS_PRIMED ) {
		return;
	}
	if ( server_loading ) {
		return;
	}

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "USAGE: loadgame <name>\n" );
		return;
	}

	name = Cmd_Argv( 1 );
	Com_Printf( "Loading game...%s\n", name );

	if ( strstr( name, ".." ) || strpbrk( name, "/\\;\"" ) ) {
		Com_Printf( "Bad savedir.\n" );
		return;
	}
	Q_strncpyz( svs.gameName, name, sizeof( svs.gameName ) );

	filename = Com_GetArchiveFileName( name, SAVEGAME_GAME_EXTENSION );
	if ( FS_ReadFileEx( filename, NULL, qtrue ) == -1 ) {
		Com_Printf( "Savegame not found.\n" );
		return;
	}

	Cvar_Set( "nextmap", "" );
	SCR_StopCinematic();

	if ( !ge ) {
		SV_InitGameProgs();
	}

	if ( !ge->LevelArchiveValid( filename ) ) {
		Com_sprintf( text, sizeof( text ), "dialog \"\" \"\" \"loadbrokengame %s\" 260 150\n", name );
		Cbuf_ExecuteText( EXEC_NOW, text );
		return;
	}

	if ( SV_ArchiveServerFile( qtrue, qfalse ) ) {
		SV_CopyPersistantFile( qtrue );
		SV_SpawnServer( svs.mapName, qtrue, qfalse );
	}
}

void SV_SavegameFilename( const char *filename, char *fileout, int fileoutsize ) {
	int			i;
	int			lastNumber;
	int			a,b,c,d;
	const char	*name;

	for ( i = 0 ; i <= 9999 ; i++ ) {
		lastNumber = i;
		a = lastNumber / 1000;
		lastNumber -= a*1000;
		b = lastNumber / 100;
		lastNumber -= b*100;
		c = lastNumber / 10;
		lastNumber -= c*10;
		d = lastNumber;

		Com_sprintf( fileout, fileoutsize, "%s%i%i%i%i", filename, a, b, c, d );
		name = Com_GetArchiveFileName( fileout, SAVEGAME_SERVER_EXTENSION );
		if ( FS_ReadFileEx( name, NULL, qtrue ) <= 0 ) {
			break;
		}
	}
}

int sv_saveDisabled;

int SV_SetSaveDisabled( int value ) {
	sv_saveDisabled = value;
	return value;
}

void SV_SaveGame( const char *gamename, qboolean autosave ) {
#ifdef ALICE_VITA
	Vita_SaveBarrier( NULL );
#endif
	char	name[ MAX_QPATH ];
	char	mname[ MAX_QPATH ];
	char	*ptr;

	if ( sv.state != SS_GAME || sv_saveDisabled ) {
		Com_Printf( "You must be in a game to save.\n" );
		savegame_result = SAVE_NOTINGAME;
		return;
	}

	if ( Cvar_VariableValue( "deathmatch" ) ) {
		Com_Printf( "Can't savegame in a deathmatch\n" );
		savegame_result = SAVE_DEATHMATCH;
		return;
	}

	if ( !svs.clients || !svs.clients[0].gentity || !svs.clients[0].gentity->client ||
		svs.clients[0].gentity->client->ps.stats[ STAT_HEALTH ] <= 0 ) {
		Com_Printf( "Can't savegame when dead\n" );
		savegame_result = SAVE_DEAD;
		return;
	}

	if ( FS_FreeDiskSpaceKB() < 4096 ) {
		Com_Printf( "Not enough free space to save\n" );
		savegame_result = SAVE_NOSPACE;
		return;
	}

	if ( gamename ) {
		Q_strncpyz( name, gamename, sizeof( name ) );
	} else {
		strcpy( mname, svs.mapName );
		for ( ptr = strchr( mname, '/' ) ; ptr ; ptr = strchr( mname, '/' ) ) {
			*ptr = '_';
		}
		SV_SavegameFilename( mname, name, sizeof( name ) );
	}

	if ( strstr( name, ".." ) || strpbrk( name, "/\\;\"" ) ) {
		Com_DPrintf( "Bad savedir.\n" );
		savegame_result = SAVE_BADNAME;
		return;
	}

	Com_DPrintf( "Saving game...%s\n", name );
	strcpy( svs.gameName, name );
	savegame_result = SAVE_OK;
#ifdef ALICE_VITA
	Vita_SaveBegin( name );
#endif
	SV_CopyPersistantFile( qfalse );
#ifdef ALICE_VITA
	int result = Vita_SaveEnd( SV_ArchiveLevelFile( qfalse ) && SV_ArchiveServerFile( qfalse, autosave ) );
	if ( !result ) {
		savegame_result = SAVE_NOSPACE;
		Com_Printf( "Unable to complete save.\n" );
	} else if ( result == 1 ) {
		Com_Printf( "Done.\n" );
	}
#else
	SV_ArchiveLevelFile( qfalse );
	SV_ArchiveServerFile( qfalse, autosave );
	Com_Printf( "Done.\n" );
#endif
	strcpy( svs.gameName, "current" );
}

void SV_Savegame_f( void ) {
	if ( !developer->integer && GetIntroStage() != -1 ) {
		return;
	}
	if ( server_loading ) {
		return;
	}

	if ( Cmd_Argc() == 2 ) {
		SV_SaveGame( Cmd_Argv( 1 ), qfalse );
	} else {
		SV_SaveGame( NULL, qfalse );
	}

	if ( savegame_result != SAVE_OK ) {
		UI_PushMenu( "loadsave" );
	}
}

void SV_Autosavegame_f( void ) {
	SV_SaveGame( NULL, qtrue );
}

void SV_GameMap_f( void ) {
	char	*spawnpos;
	char	map[MAX_QPATH];
	char	mapname[MAX_QPATH];
	char	expanded[MAX_QPATH];

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "USAGE: gamemap <map>\n" );
		return;
	}

	Com_DPrintf( "SV_GameMap(%s)\n", Cmd_Argv( 1 ) );

	Com_sprintf( map, sizeof( map ), "%s", Cmd_Argv( 1 ) );

	spawnpos = strchr( map, '$' );
	if ( spawnpos ) {
		Q_strncpyz( mapname, map, spawnpos - map + 1 );
	} else {
		strcpy( mapname, map );
	}

	Com_sprintf( expanded, sizeof( expanded ), "maps/%s.bsp", mapname );
	if ( FS_ReadFile( expanded, NULL ) == -1 ) {
		Com_Printf( "Can't find map %s\n", expanded );
		return;
	}

	strcpy( svs.gameName, "current" );

	if ( !strcmp( map, "fortress1$fortress1_start1" ) ) {
		Sys_UnlockAchievement( 45 );
	} else if ( strstr( map, "potears1" ) ) {
		Sys_UnlockAchievement( 46 );
	} else if ( strstr( map, "wchess1" ) ) {
		Sys_UnlockAchievement( 47 );
	} else if ( strstr( map, "jlair1" ) ) {
		Sys_UnlockAchievement( 48 );
	} else if ( strstr( map, "grounds1" ) ) {
		Sys_UnlockAchievement( 49 );
	}

	if ( map[0] == '*' ) {
		Com_WipeSavegame( "current" );
	} else if ( sv.state == SS_GAME ) {
		SV_ArchivePersistantFile( qfalse );
	}

	SV_SpawnServer( map, qfalse, qfalse );

	if ( !com_dedicated->integer ) {
		sv.autosaveTime = svs.time + 1500;
	}
}

//===========================================================

/*
==================
SV_AddOperatorCommands
==================
*/
void SV_AddOperatorCommands( void ) {
	static qboolean	initialized;

	if ( initialized ) {
		return;
	}
	initialized = qtrue;

	Cmd_AddCommand ("heartbeat", SV_Heartbeat_f);
	Cmd_AddCommand ("kick", SV_Kick_f);
	Cmd_AddCommand ("status", SV_Status_f);
	Cmd_AddCommand ("serverinfo", SV_Serverinfo_f);
	Cmd_AddCommand ("systeminfo", SV_Systeminfo_f);
	Cmd_AddCommand ("dumpuser", SV_DumpUser_f);
	Cmd_AddCommand ("restart", SV_MapRestart_f);
	Cmd_AddCommand ("sectorlist", SV_SectorList_f);
	Cmd_AddCommand ("map", SV_Map_f);
#ifdef ALICE_VITA
	Cmd_AddCommand ("spmap", SV_Map_f);
#endif
	Cmd_AddCommand ("devmap", SV_Map_f);
	Cmd_AddCommand ("gamemap", SV_GameMap_f);
	Cmd_AddCommand ("killserver", SV_KillServer_f);
	Cmd_AddCommand ("savegame", SV_Savegame_f);
	Cmd_AddCommand ("autosavegame", SV_Autosavegame_f);
	Cmd_AddCommand ("loadgame", SV_Loadgame_f);
	Cmd_AddCommand ("loadbrokengame", SV_Loadbrokengame_f);
	if( com_dedicated->integer ) {
		Cmd_AddCommand ("say", SV_ConSay_f);
	}
}
