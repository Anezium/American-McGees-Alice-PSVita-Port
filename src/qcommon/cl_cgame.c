// cl_cgame.c  -- client system interaction with client game

#include "q_shared.h"
#include "client.h"
#include "tiki.h"
#include "alias.h"

clientGameExport_t		*cge;

/*
====================
CL_GetGameState
====================
*/
void CL_GetGameState( gameState_t *gs ) {
	*gs = cl.gameState;
}

/*
====================
CL_GetGlconfig
====================
*/
void CL_GetGlconfig( glconfig_t *glconfig ) {
	*glconfig = cls.glconfig;
}

/*
====================
CL_GetUserCmd
====================
*/
qboolean CL_GetUserCmd( int cmdNumber, usercmd_t *ucmd ) {
	// cmds[cmdNumber] is the last properly generated command

	// can't return anything that we haven't created yet
	if ( cmdNumber > cl.cmdNumber ) {
		Com_Error( ERR_DROP, "CL_GetUserCmd: %i >= %i", cmdNumber, cl.cmdNumber );
	}

	// the usercmd has been overwritten in the wrapping
	// buffer because it is too far out of date
	if ( cmdNumber <= cl.cmdNumber - CMD_BACKUP ) {
		return qfalse;
	}

	*ucmd = cl.cmds[ cmdNumber & CMD_MASK ];

	return qtrue;
}

int CL_GetCurrentCmdNumber( void ) {
	return cl.cmdNumber;
}

/*
====================
CL_GetParseEntityState
====================
*/
qboolean	CL_GetParseEntityState( int parseEntityNumber, entityState_t *state ) {
	// can't return anything that hasn't been parsed yet
	if ( parseEntityNumber >= cl.parseEntitiesNum ) {
		Com_Error( ERR_DROP, "CL_GetParseEntityState: %i >= %i",
			parseEntityNumber, cl.parseEntitiesNum );
	}

	// can't return anything that has been overwritten in the circular buffer
	if ( parseEntityNumber <= cl.parseEntitiesNum - MAX_PARSE_ENTITIES ) {
		return qfalse;
	}

	*state = cl.parseEntities[ parseEntityNumber & ( MAX_PARSE_ENTITIES - 1 ) ];
	return qtrue;
}

/*
====================
CL_GetCurrentSnapshotNumber
====================
*/
void	CL_GetCurrentSnapshotNumber( int *snapshotNumber, int *serverTime ) {
	*snapshotNumber = cl.snap.messageNum;
	*serverTime = cl.snap.serverTime;
}

/*
====================
CL_GetSnapshot
====================
*/
qboolean CL_GetSnapshot( int snapshotNumber, snapshot_t *snapshot ) {
	clSnapshot_t	*clSnap;
	int				i, j, k, count;
	int				attempt;
	int				parents[ MAX_GENTITIES ];
	entityState_t	*es;

	if ( snapshotNumber > cl.snap.messageNum ) {
		Com_Error( ERR_DROP, "CL_GetSnapshot: snapshotNumber > cl.snap.messageNum" );
	}

	// if the frame has fallen out of the circular buffer, we can't return it
	if ( cl.snap.messageNum - snapshotNumber >= PACKET_BACKUP ) {
		return qfalse;
	}

	// if the frame is not valid, we can't return it
	clSnap = &cl.snapshots[ snapshotNumber & PACKET_MASK ];
	if ( !clSnap->valid ) {
		return qfalse;
	}

	if ( ( cl.snap.snapFlags ^ clSnap->snapFlags ) & SNAPFLAG_SERVERCOUNT ) {
		return qfalse;
	}

	// if the entities in the frame have fallen out of their
	// circular buffer, we can't return it
	if ( cl.parseEntitiesNum - clSnap->parseEntitiesNum >= MAX_PARSE_ENTITIES ) {
		return qfalse;
	}

	// write the snapshot
	snapshot->snapFlags = clSnap->snapFlags;
	snapshot->serverCommandSequence = clSnap->serverCommandNum;
	snapshot->ping = clSnap->ping;
	snapshot->serverTime = clSnap->serverTime;
	Com_Memcpy( snapshot->areamask, clSnap->areamask, sizeof( snapshot->areamask ) );
	snapshot->ps = clSnap->ps;
	snapshot->number_of_sounds = clSnap->number_of_sounds;
	memcpy( snapshot->sounds, clSnap->sounds, sizeof( snapshot->sounds ) );
	count = clSnap->numEntities;
	if ( count > MAX_ENTITIES_IN_SNAPSHOT ) {
		Com_DPrintf( "CL_GetSnapshot: truncated %i entities to %i\n", count, MAX_ENTITIES_IN_SNAPSHOT );
		count = MAX_ENTITIES_IN_SNAPSHOT;
	}

	snapshot->numEntities = 0;
	memset( parents, -1, sizeof( parents ) );
	for ( i = 0 ; i < count ; i++ ) {
		es = &cl.parseEntities[ ( clSnap->parseEntitiesNum + i ) & ( MAX_PARSE_ENTITIES - 1 ) ];
		if ( es->parent != ENTITYNUM_NONE ) {
			if ( parents[ es->parent ] == -2 ) {
				parents[ es->number ] = -2;
				snapshot->entities[ snapshot->numEntities ] = *es;
				snapshot->numEntities++;
			} else {
				parents[ es->number ] = es->parent;
			}
		} else {
			parents[ es->number ] = -2;
			snapshot->entities[ snapshot->numEntities ] = *es;
			snapshot->numEntities++;
		}
	}

	if ( snapshot->numEntities != count ) {
		for ( attempt = 0 ; attempt < 8 ; attempt++ ) {
			for ( j = 0 ; j < count ; j++ ) {
				es = &cl.parseEntities[ ( clSnap->parseEntitiesNum + j ) & ( MAX_PARSE_ENTITIES - 1 ) ];
				if ( parents[ es->number ] >= 0 && parents[ parents[ es->number ] ] == -2 ) {
					parents[ es->number ] = -2;
					snapshot->entities[ snapshot->numEntities ] = *es;
					snapshot->numEntities++;
				}
			}

			if ( snapshot->numEntities == count ) {
				return qtrue;
			}
		}

		Com_DPrintf( "CL_GetSnapshot: Not all children could find their parents.\n" );
		for ( k = snapshot->numEntities ; k < count ; k++ ) {
			for ( j = 0 ; j < count ; j++ ) {
				es = &cl.parseEntities[ ( clSnap->parseEntitiesNum + j ) & ( MAX_PARSE_ENTITIES - 1 ) ];
				if ( parents[ es->number ] >= 0 ) {
					Com_DPrintf( "CL_GetSnapshot: entity %d with parent %d and model '%s' at %.2f %.2f %.2f, could not find parent.\n",
						es->number, es->parent, CL_ConfigString( es->modelindex + CS_MODELS ), es->origin[ 0 ], es->origin[ 1 ], es->origin[ 2 ] );
					parents[ es->number ] = -2;
				}
			}
		}
	}

	// FIXME: configstring changes and server commands!!!

	return qtrue;
}

/*
=====================
CL_AddCgameCommand
=====================
*/
void CL_AddCgameCommand( const char *cmdName ) {
	Cmd_AddCommand( cmdName, NULL );
}

/*
=====================
CL_CgameError
=====================
*/
void CL_CgameError( const char *string ) {
	Com_Error( ERR_DROP, "%s", string );
}

/*
=====================
CL_ConfigstringModified
=====================
*/
void CL_ConfigstringModified( void ) {
	char		*old, *s;
	int			i, index;
	char		*dup;
	gameState_t	oldGs;
	int			len;

	index = atoi( Cmd_Argv( 1 ) );
	if ( index < 0 || index >= MAX_CONFIGSTRINGS ) {
		Com_Error( ERR_DROP, "configstring > MAX_CONFIGSTRINGS" );
	}
	// get everything after "cs <num>"
	s = Cmd_Argv( 2 );

	old = cl.gameState.stringData + cl.gameState.stringOffsets[ index ];
	if ( !strcmp( old, s ) ) {
		return;		// unchanged
	}

	// build the new gameState_t
	oldGs = cl.gameState;

	Com_Memset( &cl.gameState, 0, sizeof( cl.gameState ) );

	// leave the first 0 for uninitialized strings
	cl.gameState.dataCount = 1;

	for ( i = 0 ; i < MAX_CONFIGSTRINGS ; i++ ) {
		if ( i == index ) {
			dup = s;
		} else {
			dup = oldGs.stringData + oldGs.stringOffsets[ i ];
		}
		if ( !dup[0] ) {
			continue;		// leave with the default empty string
		}

		len = strlen( dup );

		if ( len + 1 + cl.gameState.dataCount > MAX_GAMESTATE_CHARS ) {
			Com_Error( ERR_DROP, "MAX_GAMESTATE_CHARS exceeded" );
		}

		// append it to the gameState string buffer
		cl.gameState.stringOffsets[ i ] = cl.gameState.dataCount;
		Com_Memcpy( cl.gameState.stringData + cl.gameState.dataCount, dup, len + 1 );
		cl.gameState.dataCount += len + 1;
	}

	if ( index == CS_SYSTEMINFO ) {
		// parse serverId and other cvars
		CL_SystemInfoChanged();
	}
}

qboolean CL_ProcessServerCommand( const char *s, const char *cmd ) {
	if ( !strcmp( cmd, "disconnect" ) ) {
		Com_Error( ERR_DISCONNECT, "Server disconnected\n" );
		return qtrue;
	}

	if ( !strcmp( cmd, "cs" ) ) {
		CL_ConfigstringModified();
		// reparse the string, because CL_ConfigstringModified may have done another Cmd_TokenizeString()
		Cmd_TokenizeString( s );
		return qtrue;
	}

	if ( !strcmp( cmd, "fadesound" ) ) {
		S_FadeSound( atof( Cmd_Argv( 1 ) ) );
		return qfalse;
	}

	if ( !strcmp( cmd, "updatemenus" ) ) {
		UI_UpdateMenus();
		return qfalse;
	}

	if ( !strcmp( cmd, "restart" ) ) {
		Com_Memset( cl.cmds, 0, sizeof( cl.cmds ) );
		return qtrue;
	}

	if ( !strcmp( cmd, "clientLevelShot" ) ) {
		// don't do it if we aren't running the server locally,
		// otherwise malicious remote servers could overwrite
		// the existing thumbnails
		if ( !com_sv_running->integer ) {
			return qfalse;
		}

		// take a special screenshot next frame
		Cbuf_AddText( "wait ; wait ; wait ; wait ; screenshot levelshot\n" );
		return qtrue;
	}

	// we may want to put a "connect to other server" command here

	// cgame can now act on the command
	return qtrue;
}

/*
===================
CL_GetServerCommand

Set up argc/argv for the given command
===================
*/
qboolean CL_GetServerCommand( int serverCommandNumber ) {
	char	*s;

	// if we have irretrievably lost a reliable command, drop the connection
	if ( serverCommandNumber <= clc.serverCommandSequence - MAX_RELIABLE_COMMANDS ) {
		Com_Error( ERR_DROP, "CL_GetServerCommand: a reliable command was cycled out" );
		return qfalse;
	}

	if ( serverCommandNumber > clc.serverCommandSequence ) {
		Com_Error( ERR_DROP, "CL_GetServerCommand: requested a command not received" );
		return qfalse;
	}

	s = clc.serverCommands[ serverCommandNumber & ( MAX_RELIABLE_COMMANDS - 1 ) ];
	if ( developer->integer == 2 ) {
		Com_DPrintf( "serverCommand: %i : %s\n", serverCommandNumber, s );
	}

	Cmd_TokenizeString( s );
	return CL_ProcessServerCommand( s, Cmd_Argv( 0 ) );
}

/*
====================
CL_CM_LoadMap

Just adds default parameters that cgame doesn't need to know about
====================
*/
void CL_CM_LoadMap( const char *mapname ) {
	int		checksum;

	CM_LoadMap( mapname, qtrue, &checksum );
	re.SetWorldVisData( CM_VisibilityPointer() );
}

void *CL_CG_Malloc( int size ) {
	return Z_TagMalloc( size, TAG_CGAME );
}

void CL_CG_Free( void *ptr ) {
	Z_Free( ptr );
}

/*
====================
CL_ShutdonwCGame

====================
*/
void CL_ShutdownCGame( void ) {
#ifdef ALICE_VITA
	FS_VitaLateData( NULL );
#endif
	cls.cgameStarted = qfalse;
	if ( cge ) {
		cge->CG_Shutdown();
	}
	Sys_UnloadCGame();
	cge = NULL;
	Z_FreeTags( TAG_CGAME );
}

void CL_InitCGameDLL( clientGameImport_t *import, clientGameExport_t **exports ) {
	*exports = ( clientGameExport_t * )Sys_GetCGameAPI();
	if ( !*exports ) {
		Com_Error( ERR_FATAL, "CL_InitCGameImport failed" );
	}

	memset( import, 0, sizeof( *import ) );
	import->Printf = Com_Printf;
	import->DPrintf = Com_DPrintf;
	import->DebugPrintf = Com_DebugPrintf;
	import->Malloc = CL_CG_Malloc;
	import->Free = CL_CG_Free;
	import->Error = Com_Error;
	import->Milliseconds = Com_Milliseconds;
	import->Cvar_Get = Cvar_Get;
	import->Cvar_Set = Cvar_Set;
	import->Argc = Cmd_Argc;
	import->Argv = Cmd_Argv;
	import->Args = Cmd_Args;
	import->AddCommand = CL_AddCgameCommand;
	import->FS_ReadFile = FS_ReadFileEx;
	import->FS_FreeFile = FS_FreeFile;
	import->FS_WriteFile = FS_WriteFile;
	import->FS_WriteTextFile = FS_WriteTextFile;
	import->SendConsoleCommand = Cbuf_AddText;
	import->SendClientCommand = CL_AddReliableCommand;
	import->UpdateLoadingScreen = CL_UpdateLoadingScreen;
	import->CM_LoadMap = CL_CM_LoadMap;
	import->CM_InlineModel = CM_InlineModel;
#ifdef ALICE_VITA
	extern unsigned R_VitaSpriteAxes( qhandle_t model );
	import->CM_InlineTraceBounds = CM_InlineTraceBounds;
	import->R_SpriteAxes = R_VitaSpriteAxes;
#endif
	import->CM_NumInlineModels = CM_NumInlineModels;
	import->CM_PointContents = CM_PointContents;
	import->CM_TransformedPointContents = CM_TransformedPointContents;
	import->CM_BoxTrace = CM_BoxTrace;
	import->CM_TransformedBoxTrace = CM_TransformedBoxTrace;
	import->CM_TempBoxModel = CM_TempBoxModel;
	import->CM_MarkFragments = CM_MarkFragments;
	import->S_StartSound = S_StartSound;
	import->S_StartLocalSound = S_StartLocalSound;
	import->S_StopSound = S_StopSound;
	import->S_AddLoopingSound = S_AddLoopingSound;
	import->S_ClearLoopingSounds = S_ClearLoopingSounds;
	import->S_Respatialize = S_Respatialize;
	import->S_BeginRegistration = S_BeginRegistration;
	import->S_RegisterSound = S_RegisterSound;
	import->S_EndRegistration = S_EndRegistration;
	import->S_UpdateEntity = S_UpdateEntity;
	import->S_SetReverb = S_SetReverb;
	import->S_SetGlobalAmbientVolumeLevel = S_SetGlobalAmbientVolumeLevel;
	import->MUSIC_NewSoundtrack = MUSIC_NewSoundtrack;
	import->MUSIC_UpdateMood = MUSIC_UpdateMood;
	import->MUSIC_UpdateVolume = MUSIC_UpdateVolume;
	import->get_lip_length = get_lip_length;
	import->get_lip_amplitudes = get_lip_amplitudes;
	import->get_camera_offset = get_camera_offset;
	import->R_ClearScene = re.ClearScene;
	import->R_RenderScene = re.RenderScene;
	import->R_LoadWorldMap = re.LoadWorld;
	import->R_RegisterModel = re.RegisterModel;
	import->R_RegisterSkin = re.RegisterSkin;
	import->R_RegisterShader = re.RegisterShader;
	import->R_RegisterShaderNoMip = re.RegisterShaderNoMip;
	import->R_AddRefEntityToScene = re.AddRefEntityToScene;
	import->R_AddRefSpriteToScene = re.AddRefSpriteToScene;
	import->R_AddLightToScene = re.AddLightToScene;
	import->R_AddPolyToScene = re.AddPolyToScene;
	import->R_SetColor = re.SetColor;
	import->R_DrawStretchPic = re.DrawStretchPic;
	import->R_ModelBounds = re.ModelBounds;
	import->R_ModelRadius = re.ModelRadius;
	import->R_GetRenderEntity = re.GetRenderEntity;
	import->BeginRegistration = CL_BeginRegistration;
	import->EndRegistration = re.EndRegistration;
	import->R_Noise = re.Noise;
	import->R_DebugLine = re.DebugLine;
	import->R_GetShaderWidth = re.GetShaderWidth;
	import->R_GetShaderHeight = re.GetShaderHeight;
	import->R_DrawBox = re.DrawBox;
	import->R_SwipeBegin = re.SwipeBegin;
	import->R_SwipePoint = re.SwipePoint;
	import->R_SwipeEnd = re.SwipeEnd;
	import->GetGameState = CL_GetGameState;
	import->GetSnapshot = CL_GetSnapshot;
	import->GetCurrentSnapshotNumber = CL_GetCurrentSnapshotNumber;
	import->GetGlconfig = CL_GetGlconfig;
	import->GetParseEntityState = CL_GetParseEntityState;
	import->GetCurrentCmdNumber = CL_GetCurrentCmdNumber;
	import->GetUserCmd = CL_GetUserCmd;
	import->GetServerCommand = CL_GetServerCommand;
	import->Alias_Add = Alias_Add;
	import->Alias_FindRandom = Alias_FindRandom;
	import->Alias_Dump = Alias_Dump;
	import->Alias_Clear = Alias_Clear;
	import->TIKI_GetHandle = re.GetHandle;
	import->NumAnims = TIKI_NumAnims;
	import->NumSurfaces = TIKI_NumSurfaces;
	import->NumTags = TIKI_NumTags;
	import->InitCommands = TIKI_InitCommands_Client;
	import->CalculateBounds = TIKI_CalculateBounds;
	import->FlushAll = re.FlushAll;
	import->Anim_NameForNum = TIKI_Anim_NameForNum;
	import->Anim_NumForName = TIKI_Anim_NumForName;
	import->Anim_Random = TIKI_Anim_Random;
	import->Anim_NumFrames = TIKI_Anim_NumFrames;
	import->Anim_Time = TIKI_Anim_Time;
	import->Anim_Delta = TIKI_Anim_Delta;
	import->Anim_Flags = TIKI_Anim_Flags;
	import->Anim_CrossblendTime = TIKI_Anim_CrossblendTime;
	import->Anim_HasCommands = TIKI_Anim_HasClientCommands;
	import->Frame_Commands = TIKI_Frame_Commands_Client;
	import->Frame_Delta = TIKI_Frame_Delta;
	import->Frame_Time = TIKI_Frame_Time;
	import->Frame_Bounds = TIKI_Frame_Bounds;
	import->Frame_Radius = TIKI_Frame_Radius;
	import->Surface_NameToNum = TIKI_Surface_NameToNum;
	import->Surface_NumToName = TIKI_Surface_NumToName;
	import->Surface_Flags = TIKI_Surface_Flags;
	import->Surface_NumSkins = TIKI_Surface_NumSkins;
	import->Tag_NumForName = TIKI_Tag_NameToNum;
	import->Tag_NameForNum = TIKI_Tag_NumToName;
	import->Tag_Orientation = TIKI_Tag_Orientation;
	import->Tag_NamedOrientation = TIKI_Tag_NamedOrientation;
	import->Tag_LerpedOrientation = TIKI_Tag_LerpOrientation;
	import->TIKI_Alias_Add = TIKI_Alias_Add;
	import->TIKI_Alias_FindRandom = TIKI_Alias_FindRandom;
	import->TIKI_Alias_Dump = TIKI_Alias_Dump;
	import->TIKI_Alias_Clear = TIKI_Alias_Clear;
	import->TIKI_Alias_FindDialog = TIKI_Alias_FindDialog;
	import->TIKI_NameForNum = TIKI_NameForNum;
	import->GetSharedHandle = CL_GetSharedHandle;
	cls.cgameStarted = qtrue;
}

/*
====================
CL_InitCGame

Should only be called by CL_StartHunkUsers
====================
*/
void CL_InitCGame( void ) {
	clientGameImport_t	cgi;
	const char		*info;
	const char		*mapname;
	int				t1, t2;

	t1 = Sys_Milliseconds();

	// find the current mapname
	info = cl.gameState.stringData + cl.gameState.stringOffsets[ CS_SERVERINFO ];
	mapname = Info_ValueForKey( info, "mapname" );
#ifdef ALICE_VITA
	// Match CG_ParseServerinfo. Keep the server's $spawn selector for
	// player placement, but register cues and effects by BSP filename.
	Com_sprintf( cl.mapname, sizeof( cl.mapname ), "maps/%.*s.bsp", (int)strcspn( mapname, "$" ), mapname );
#else
	Com_sprintf( cl.mapname, sizeof( cl.mapname ), "maps/%s.bsp", mapname );
#endif

	S_BeginRegistration();
	CL_ShutdownCGame();
	CL_InitCGameDLL( &cgi, &cge );
	CL_UpdateLoadingScreen();
	cls.state = CA_LOADING;
	cge->CG_Init( &cgi, clc.serverMessageSequence, clc.serverCommandSequence );
#ifdef ALICE_VITA
	// Register late, scripted cues in the current level's sound cache while
	// the loading screen is still active, before its first snapshot.
	extern void Vita_PreloadCues( const char *map );
	Vita_PreloadCues( cl.mapname );
	// The HUD and the first hit create these renderer handles lazily.
	// Use ordinary registration, without spawning any server entities,
	// executing emitter commands or changing the player's inventory.
	re.RegisterModel( "models/hud_foldout_knife.tik" );
	re.RegisterModel( "blood1_decal.spr" );
	// A restored level can skip the original level cache list. Warm the
	// first impact here, without touching the server's model indices or
	// running the emitter. The actual hit still spawns the normal effects.
	if ( !Q_stricmp( cl.mapname, "maps/fortress2.bsp" ) ||
	     !Q_stricmp( cl.mapname, "maps/skool1.bsp" ) ) {
		re.RegisterModel( "models/blood_spray.tik" );
		re.RegisterModel( "blood_drip.spr" );
		re.RegisterModel( "blood_drip2.spr" );
		re.RegisterModel( "blood_spray.spr" );
		re.RegisterModel( "blood_spray2.spr" );
		re.RegisterModel( "meta_ring.spr" );
		re.RegisterModel( "blood2_decal.spr" );
		re.RegisterModel( "blood3_decal.spr" );
		re.RegisterModel( "blood4_decal.spr" );
		re.RegisterModel( "blood5_decal.spr" );
		re.RegisterModel( "blood6_decal.spr" );
	}
	// An enemy drop can introduce a model after the configstrings were
	// registered. Reuse its resources without running its pickup commands.
	re.RegisterModel( "models/w_me_small.tik" );
	re.RegisterModel( "meta.spr" );
	if ( !Q_stricmp( cl.mapname, "maps/hatter2.bsp" ) ) {
		re.RegisterModel( "models/w_eyestaff_blade.tik" );
		re.RegisterModel( "models/altar_flash.tik" );
		re.RegisterModel( "steam.spr" );
		re.RegisterModel( "bam.spr" );
		re.RegisterShaderNoMip( "textures/special/drugfade" );
	}
	// Registering a .tik warms its mesh, not the sprite names stored
	// inside its emitter commands. The first plunge can request all of
	// these in the same frame. Use the actual contents of this BSP.
	int brushContents = CM_MapBrushContents();
	if ( brushContents & (CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA) ) {
		re.RegisterModel( "models/fx_alicebreath.tik" );
		re.RegisterModel( "bubble.spr" );
		re.RegisterModel( "supra.spr" );
	}
	if ( brushContents & (CONTENTS_WATER | CONTENTS_SLIME) ) {
		re.RegisterModel( "models/fx_splashsmall.tik" );
		re.RegisterModel( "splashdrop.spr" );
		re.RegisterModel( "splashmist.spr" );
		re.RegisterModel( "splashripple.spr" );
		re.RegisterModel( "ripple_still.spr" );
	}
	if ( !Q_stricmp( cl.mapname, "maps/garden1.bsp" ) ) {
		re.RegisterModel( "models/w_turtleshell.tik" );
		re.RegisterShader( "ropeshader" );
	}
	if ( !Q_stricmp( cl.mapname, "maps/garden2.bsp" ) )
		re.RegisterModel( "models/blood_spray_sparks.tik" );
	if ( !Q_stricmp( cl.mapname, "maps/funhouse.bsp" ) ) {
		re.RegisterModel( "models/obj_debris_gears1.tik" );
		re.RegisterModel( "models/obj_debris_gears2.tik" );
		re.RegisterModel( "models/obj_debris_gears3.tik" );
	}
	if ( !Q_stricmp( cl.mapname, "maps/qlair.bsp" ) ) {
		re.RegisterModel( "dustball.spr" );
		re.RegisterModel( "models/fx_particle_bits.tik" );
		re.RegisterModel( "shockwave-desat.spr" );
		re.RegisterModel( "bluespark.spr" );
		re.RegisterModel( "queenbeam2.spr" );
		re.RegisterModel( "queenbeam4.spr" );
		re.RegisterShader( "textures/special/swipe_queen" );
		// The first volley spawns four debris models during one tick.
		// Let their shared skin enter the cache with the arena.
		re.RegisterModel( "models/rock_01.tik" );
		re.RegisterModel( "models/rock_02.tik" );
		re.RegisterModel( "models/rock_03.tik" );
		re.RegisterModel( "models/rock_04.tik" );
		re.RegisterModel( "beamshader.spr" );
	}
	if ( !Q_stricmp( cl.mapname, "maps/centipede2.bsp" ) )
		re.RegisterModel( "models/prj_centipede_fragment.tik" );
	if ( !Q_stricmp( cl.mapname, "maps/centipede2.bsp" ) ||
	     !Q_stricmp( cl.mapname, "maps/tower2.bsp" ) )
		re.RegisterModel( "acid_splat_decal.spr" );
	if ( (brushContents & CONTENTS_LAVA) ||
	     !Q_stricmp( cl.mapname, "maps/jlair2.bsp" ) ||
	     !Q_stricmp( cl.mapname, "maps/grounds1.bsp" ) ) {
		// fx_catchfire precaches the first two sprites explicitly and
		// uses numbered fire/smoke frames from its two emitter lists.
		re.RegisterModel( "models/fx_catchfire.tik" );
		re.RegisterModel( "bam.spr" );
		re.RegisterModel( "fthrow.spr" );
		re.RegisterModel( "firesmoke.spr" );
		for ( int i = 1; i <= 8; ++i ) {
			char sprite[MAX_QPATH];
			Com_sprintf( sprite, sizeof(sprite), "rfire%d.spr", i );
			re.RegisterModel( sprite );
			Com_sprintf( sprite, sizeof(sprite), "gsmoke%d.spr", i );
			re.RegisterModel( sprite );
		}
	}
	// Match the UI's no-mipmap registration. The first autosave used to
	// read these from the card while trying to present its notification.
	re.RegisterShaderNoMip( "notification_dialog.tga" );
	re.RegisterShaderNoMip( "ui/quicksavecam/quicksavecam" );
	re.RegisterShaderNoMip( "ui/load/bigDefault.tga" );
	// The retry screen switches six static UI slots to these immutable
	// tiles at once. Keep their images resident via normal 2D handles.
	// The slot bindings and user thumbnails remain under UI control.
	for ( int i = 0; i < 6; ++i ) {
		char tile[] = "ui/load/loadA";
		tile[sizeof(tile) - 2] += i;
		re.RegisterShaderNoMip( tile );
	}
	if ( !Q_stricmp( cl.mapname, "maps/fortress2.bsp" ) ) {
		// Warm the skins, not the scripted model or its TIKI handle.
		re.RegisterShader( "models/null/green.tga" );
		re.RegisterShader( "models/null/blue.tga" );
		// Rage Box: upload the images before play, but leave model registration
		// and lightstyle allocation to the pickup and its delayed effects.
		re.RegisterShader( "ui/foldout/rage" );
		re.RegisterShader( "models/alice/backhorns" );
		re.RegisterShader( "models/alice/ragehair.tga" );
		re.RegisterShader( "models/alice/rage_claw.tga" );
	}
	FS_VitaLateData( cl.mapname );
#endif
	CL_UpdateLoadingScreen();
	// we will send a usercmd this frame, which
	// will cause the server to send us the first snapshot
	cls.state = CA_PRIMED;
	t2 = Sys_Milliseconds();
	Com_Printf( "CL_InitCGame: %5.2f seconds\n", ( t2 - t1 ) / 1000.0 );
}

/*
====================
CL_GameCommand

See if the current console command is claimed by the cgame
====================
*/
qboolean CL_GameCommand( void ) {
	if ( !cge ) {
		return qfalse;
	}

	return cge->CG_ConsoleCommand();
}

/*
=====================
CL_CGameRendering
=====================
*/
void CL_CGameRendering( stereoFrame_t stereo ) {
	cge->CG_DrawActiveFrame( cl.serverTime, stereo, clc.demoplaying );
}

/*
=================
CL_ServerTimeDelta
=================
*/
static int CL_ServerTimeDelta( void ) {
	int		fps;

	fps = atoi( Info_ValueForKey( cl.gameState.stringData + cl.gameState.stringOffsets[ CS_SERVERINFO ], "sv_fps" ) );
	if ( fps > 0 ) {
		return cl.snap.serverTime - cls.realtime - 1000 / fps;
	}
	return cl.snap.serverTime - cls.realtime;
}

/*
=================
CL_AdjustTimeDelta

Adjust the clients view of server time.

We attempt to have cl.serverTime exactly equal the server's view
of time plus the timeNudge, but with variable latencies over
the internet it will often need to drift a bit to match conditions.

Our ideal time would be to have the adjusted time approach, but not pass,
the very latest snapshot.

Adjustments are only made when a new snapshot arrives with a rational
latency, which keeps the adjustment process framerate independent and
prevents massive overadjustment during times of significant packet loss
or bursted delayed packets.
=================
*/

#define	RESET_TIME	500

void CL_AdjustTimeDelta( void ) {
	int		newDelta;
	int		deltaDelta;

	cl.newSnapshots = qfalse;

	// the delta never drifts when replaying a demo
	if ( clc.demoplaying ) {
		return;
	}

	newDelta = CL_ServerTimeDelta();
	deltaDelta = abs( newDelta - cl.serverTimeDelta );

	if ( deltaDelta > RESET_TIME ) {
		cl.serverTimeDelta = newDelta;
		cl.oldServerTime = cl.snap.serverTime;	// FIXME: is this a problem for cgame?
		cl.serverTime = cl.snap.serverTime;
		if ( cl_showTimeDelta->integer ) {
			Com_Printf( "<RESET> " );
		}
	} else if ( deltaDelta > 100 ) {
		// fast adjust, cut the difference in half
		if ( cl_showTimeDelta->integer ) {
			Com_Printf( "<FAST> " );
		}
		cl.serverTimeDelta = ( cl.serverTimeDelta + newDelta ) >> 1;
	} else {
		// slow drift adjust, only move 1 or 2 msec

		// if any of the frames between this and the previous snapshot
		// had to be extrapolated, nudge our sense of time back a little
		if ( cl.extrapolatedSnapshot ) {
			cl.extrapolatedSnapshot = qfalse;
			cl.serverTimeDelta -= 2;
		} else if ( !com_sv_running->integer || newDelta - cl.serverTimeDelta > 5 ) {
			// otherwise, move our sense of time forward to minimize total latency
			cl.serverTimeDelta++;
		}
	}

	if ( cl_showTimeDelta->integer ) {
		Com_Printf( "%i ", cl.serverTimeDelta );
	}
}

/*
==================
CL_FirstSnapshot
==================
*/
void CL_FirstSnapshot( void ) {
	// ignore snapshots that don't have entities
	if ( cl.snap.snapFlags & SNAPFLAG_NOT_ACTIVE ) {
		return;
	}
	cls.state = CA_ACTIVE;
	UI_ServerLoaded();
	if ( cls.restartPaused ) {
		cls.restartPaused = qfalse;
		Com_Pause_f();
	}

	// set the timedelta so we are exactly on this first frame
	cl.serverTimeDelta = CL_ServerTimeDelta();
	cl.oldServerTime = cl.snap.serverTime;

	clc.timeDemoBaseTime = cl.snap.serverTime;

	// if this is the first frame of active play,
	// execute the contents of activeAction now
	// this is to allow scripting a timedemo to start right
	// after loading
	if ( cl_activeAction->string[0] ) {
		Cbuf_AddText( cl_activeAction->string );
		Cvar_Set( "activeAction", "" );
	}

	Sys_BeginProfiling();
	UI_ActivateView3D();
}

/*
==================
CL_SetCGameTime
==================
*/
void CL_SetCGameTime( void ) {
	static int	lastSnapFlags;

	// getting a valid frame message ends the connection process
	if ( cls.state != CA_ACTIVE ) {
		if ( cls.state != CA_PRIMED ) {
			return;
		}
		if ( clc.demoplaying ) {
			// we shouldn't get the first snapshot on the same frame
			// as the gamestate, because it causes a bad time skip
			if ( !clc.firstDemoFrameSkipped ) {
				clc.firstDemoFrameSkipped = qtrue;
				return;
			}
			CL_ReadDemoMessage();
		}
		if ( cl.newSnapshots ) {
			cl.newSnapshots = qfalse;
			CL_FirstSnapshot();
		}

		if ( cls.state != CA_ACTIVE ) {
			return;
		}
	}

	// if we have gotten to this point, cl.snap is guaranteed to be valid
	if ( !cl.snap.valid ) {
		Com_Error( ERR_DROP, "CL_SetCGameTime: !cl.snap.valid" );
	}

	// allow pause in single player
	if ( paused->integer && com_sv_running->integer ) {
		cl.serverTimeDelta = cl.serverTime - cls.realtime + cl_timeNudge->integer;
		return;
	}

	if ( ( lastSnapFlags ^ cl.snap.snapFlags ) & SNAPFLAG_SERVERCOUNT ) {
		CL_ServerRestarted();
		cl.serverTimeDelta = CL_ServerTimeDelta();
		cl.oldServerTime = cl.snap.serverTime;
	} else if ( cl.snap.serverTime < cl.oldFrameServerTime ) {
		Com_Error( ERR_DROP, "cl.snap.serverTime < cl.oldFrameServerTime" );
	}
	lastSnapFlags = cl.snap.snapFlags;
	cl.oldFrameServerTime = cl.snap.serverTime;

	// get our current view of time

	if ( clc.demoplaying && cl_freezeDemo->integer ) {
		// cl_freezeDemo is used to lock a demo in place for single frame advances

	} else {
		// cl_timeNudge is a user adjustable cvar that allows more
		// or less latency to be added in the interest of better
		// smoothness or better responsiveness.
		cl.serverTime = cls.realtime + cl.serverTimeDelta - cl_timeNudge->integer;

		// guarantee that time will never flow backwards, even if
		// serverTimeDelta made an adjustment or cl_timeNudge was changed
		if ( cl.serverTime < cl.oldServerTime ) {
			cl.serverTime = cl.oldServerTime;
		}
		cl.oldServerTime = cl.serverTime;

		// note if we are almost past the latest frame (without timeNudge),
		// so we will try and adjust back a bit when the next snapshot arrives
		if ( cls.realtime + cl.serverTimeDelta >= cl.snap.serverTime - 5 ) {
			cl.extrapolatedSnapshot = qtrue;
		}
	}

	// if we have gotten new snapshots, drift serverTimeDelta
	// don't do this every frame, or a period of packet loss would
	// make a huge adjustment
	if ( cl.newSnapshots ) {
		CL_AdjustTimeDelta();
	}

	if ( !clc.demoplaying ) {
		return;
	}

	// if we are playing a demo back, we can just keep reading
	// messages from the demo file until the cgame definately
	// has valid snapshots to interpolate between

	// a timedemo will always use a deterministic set of time samples
	// no matter what speed machine it is run on,
	// while a normal demo may have different time samples
	// each time it is played back
	if ( cl_timedemo->integer ) {
		if ( !clc.timeDemoStart ) {
			clc.timeDemoStart = Sys_Milliseconds();
		}
		clc.timeDemoFrames++;
		cl.serverTime = clc.timeDemoBaseTime + clc.timeDemoFrames * 50;
	}

	while ( cl.serverTime >= cl.snap.serverTime ) {
		// feed another messag, which should change
		// the contents of cl.snap
		CL_ReadDemoMessage();
		if ( cls.state != CA_ACTIVE ) {
			return;		// end of demo
		}
	}
}
