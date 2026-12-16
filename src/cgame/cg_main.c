//-----------------------------------------------------------------------------
//
// Copyright (C) 1998 by Ritual Entertainment, Inc.
// All rights reserved.
//
// DESCRIPTION:
// Init functions for the cgame

#include "cg_local.h"

clientGameImport_t cgi;

cg_t      cg;
cgs_t     cgs;
centity_t cg_entities[MAX_GENTITIES];

cvar_t *cg_animSpeed;
cvar_t *cg_debugFootsteps;
cvar_t *cg_debugAnim;
cvar_t *cg_debugAnimWatch;
cvar_t *cg_errorDecay;
cvar_t *cg_nopredict;
cvar_t *cg_showmiss;
cvar_t *cg_addMarks;
cvar_t *cg_viewsize;
cvar_t *cg_3rd_person;
cvar_t *cg_syncronousClients;
cvar_t *cg_stats;
cvar_t *cg_hidetempmodels;
cvar_t *paused;
cvar_t *r_lerpmodels;
cvar_t *cg_stereoSeparation;
cvar_t *cg_cameraheight;
cvar_t *cg_cameradist;
cvar_t *cg_camerascale;
cvar_t *cg_cameraverticaldisplacement;
cvar_t *cg_cameranosolid;
cvar_t *cg_traceinfo;
cvar_t *cg_shadows;
cvar_t *developer;
cvar_t *cg_freezetype;
cvar_t *cg_particledensity;
cvar_t *cg_particledistanceratio;
cvar_t *cg_letterbox;

/*
=================
CG_RegisterCvars
=================
*/
void CG_RegisterCvars( void ) {
	cvar_t *temp;

	cg_freezetype = cgi.Cvar_Get( "cg_freezetype", "2", CVAR_ARCHIVE );
	cg_particledensity = cgi.Cvar_Get( "cg_particledensity", "1", CVAR_ARCHIVE );
	cg_particledistanceratio = cgi.Cvar_Get( "cg_particledistanceratio", "0", CVAR_ARCHIVE );
	cg_viewsize = cgi.Cvar_Get( "viewsize", "100", CVAR_ARCHIVE );
	cg_addMarks = cgi.Cvar_Get( "cg_marks", "1", CVAR_ARCHIVE );
	cg_animSpeed = cgi.Cvar_Get( "cg_animspeed", "1", CVAR_CHEAT );
	cg_debugAnim = cgi.Cvar_Get( "cg_debuganim", "0", CVAR_CHEAT );
	cg_debugAnimWatch = cgi.Cvar_Get( "cg_debuganimwatch", "0", CVAR_CHEAT );
	cg_errorDecay = cgi.Cvar_Get( "cg_errordecay", "100", 0 );
	cg_nopredict = cgi.Cvar_Get( "cg_nopredict", "0", 0 );
	cg_showmiss = cgi.Cvar_Get( "cg_showmiss", "0", 0 );
	cg_stats = cgi.Cvar_Get( "cg_stats", "0", 0 );
	cg_hidetempmodels = cgi.Cvar_Get( "cg_hidetempmodels", "0", 0 );
	cg_syncronousClients = cgi.Cvar_Get( "g_syncronousClients", "0", 0 );
	cg_stereoSeparation = cgi.Cvar_Get( "cg_stereosep", "0.4", CVAR_ARCHIVE );
	paused = cgi.Cvar_Get( "paused", "0", 0 );
	r_lerpmodels = cgi.Cvar_Get( "r_lerpmodels", "1", 0 );
	cg_3rd_person = cgi.Cvar_Get( "cg_3rd_person", "1", 0 );
	cg_cameraheight = cgi.Cvar_Get( "cg_cameraheight", "16", CVAR_ARCHIVE );
	cg_cameradist = cgi.Cvar_Get( "cg_cameradist", "128", CVAR_ARCHIVE );
	cg_cameraverticaldisplacement = cgi.Cvar_Get( "cg_cameraverticaldisplacement", "16", CVAR_ARCHIVE );
	cg_camerascale = cgi.Cvar_Get( "cg_camerascale", "0.315", CVAR_ARCHIVE );
	cg_cameranosolid = cgi.Cvar_Get( "cg_cameranosolid", "0", CVAR_ARCHIVE );
	cg_traceinfo = cgi.Cvar_Get( "cg_traceinfo", "0", CVAR_ARCHIVE );
	cg_debugFootsteps = cgi.Cvar_Get( "cg_debugfootsteps", "0", CVAR_CHEAT );
	cg_letterbox = cgi.Cvar_Get( "ui_letterbox", "1", CVAR_ARCHIVE );

	cg_shadows = cgi.Cvar_Get( "cg_shadows", "1", 0 );
	developer = cgi.Cvar_Get( "developer", "0", 0 );

	// see if we are also running the server on this machine
	temp = cgi.Cvar_Get( "sv_running", "0", 0 );
	cgs.localServer = temp->integer;
}

/*
=================
CG_RegisterSounds

called during a precache command
=================
*/
void CG_RegisterSounds( void ) {
	int i;

	// process the global defs
	for ( i = 0; i < 10; i++ ) {
		char filename[MAX_QPATH];

		Com_sprintf( filename, sizeof( filename ), "global/global%i.scr", i );
		if ( !CG_Command_ProcessFile( filename, qtrue ) ) {
			break;
		}
	}
}

/*
=================
CG_ConfigString
=================
*/
const char *CG_ConfigString( int index ) {
	if ( index < 0 || index >= MAX_CONFIGSTRINGS ) {
		cgi.Error( ERR_DROP, "CG_ConfigString: bad index: %i", index );
	}
	return cgs.gameState.stringData + cgs.gameState.stringOffsets[index];
}

//==================================================================


void CG_GetRendererConfig( void ) {
	// get the rendering configuration from the client system
	cgi.GetGlconfig( &cgs.glconfig );
	cgs.screenXScale = cgs.glconfig.vidWidth / 640.0;
	cgs.screenYScale = cgs.glconfig.vidHeight / 480.0;
}

/*
======================
CG_ServerRestarted

The server has beeen restarted, adjust our cgame data accordingly
======================
*/
void CG_ServerRestarted( void ) {
	int         timedelta;
	const char *s;

	s = CG_ConfigString( CS_LEVEL_START_TIME );
	cgs.levelStartTime = atoi( s );

	CG_ParseServerinfo();

	cg.thisFrameTeleport = qtrue;
	cg.lastCameraTime = -1;
	cg.numSmoothOrigins = 0;
	timedelta = cg.oldTime - cg.time;
	// free up any temp models currently spawned
	CG_RestartCommandManager( timedelta );
	// restart beams
	CG_RestartBeams( timedelta );
	// get rid of left over decals from the last game
	CG_InitMarkPolys();
	// clear all the swipes
	CG_ClearSwipes();
	// Reset tempmodels
	CG_ResetTempModels();
}

/*
=================
CG_Shutdown

Called before every level change or subsystem restart
=================
*/
void CG_Shutdown( void ) {
#ifdef ALICE_VITA
	CG_ReleaseLevelCommands();
	CG_ReleaseLevelBeams();
	CG_ClearSwipes();
#endif
	L_ShutdownEvents();
	// some mods may need to do cleanup work here,
	// like closing files or archiving session data
}

void CG_GetInterpState( int entnum, vec3_t origin, vec3_t angles ) {
	VectorCopy( cg_entities[entnum].lerpOrigin, origin );
	VectorCopy( cg_entities[entnum].lerpAngles, angles );
}

/*
=====================
CG_DrawActive

Perform all drawing needed to completely fill the screen
=====================
*/
void CG_DrawActive( stereoFrame_t stereoView ) {
	float  separation;
	vec3_t baseOrg;

	switch ( stereoView ) {
	case STEREO_CENTER:
		separation = 0;
		break;
	case STEREO_LEFT:
		separation = -cg_stereoSeparation->value / 2;
		break;
	case STEREO_RIGHT:
		separation = cg_stereoSeparation->value / 2;
		break;
	default:
		separation = 0;
		cgi.Error( ERR_DROP, "CG_DrawActive: Undefined stereoView" );
	}

	// clear around the rendered view if sized down
	CG_TileClear();

	// offset vieworg appropriately if we're doing stereo separation
	VectorCopy( cg.refdef.vieworg, baseOrg );
	if ( separation != 0 ) {
		VectorMA( cg.refdef.vieworg, -separation, cg.refdef.viewaxis[1], cg.refdef.vieworg );
	}

	// draw 3D view
	cgi.R_RenderScene( &cg.refdef );

	// restore original viewpoint if running stereo
	if ( separation != 0 ) {
		VectorCopy( baseOrg, cg.refdef.vieworg );
	}
}

#ifndef CGAME_HARD_LINKED
// this is only here so the functions in q_shared.c and bg_*.c can link (FIXME)

void Com_Error( int level, const char *error, ... ) {
	va_list argptr;
	char    text[1024];

	va_start( argptr, error );
	_vsnprintf( text, sizeof( text ) - 1, error, argptr );
	va_end( argptr );
	text[sizeof( text ) - 1] = 0;

	cgi.Error( level, "%s", text );
}

void Com_Printf( const char *msg, ... ) {
	va_list argptr;
	char    text[1024];

	va_start( argptr, msg );
	_vsnprintf( text, sizeof( text ) - 1, msg, argptr );
	va_end( argptr );
	text[sizeof( text ) - 1] = 0;

	cgi.Printf( "%s", text );
}

#endif

/*
================
CG_ProcessConfigString
================
*/
void CG_ProcessConfigString( int num ) {
	const char *str;

	cgi.UpdateLoadingScreen();

	if ( num == CS_SOUNDTRACK ) {
		cgi.UpdateLoadingScreen();
		str = CG_ConfigString( num );
		cgi.UpdateLoadingScreen();
		cgi.MUSIC_NewSoundtrack( str );
		cgi.UpdateLoadingScreen();
	}
	if ( num == CS_FOGINFO ) {
		str = CG_ConfigString( num );
		sscanf(
			str,
			"%d %f %f %f %f %f %f",
			&cg.farplane_cull,
			&cg.farplane_distance,
			&cg.farplane_color[0],
			&cg.farplane_color[1],
			&cg.farplane_color[2],
			&cg.farplane_pulse,
			&cg.farplane_pulseFrequency );
		cgi.UpdateLoadingScreen();
	} else if ( num == CS_SKYINFO ) {
		str = CG_ConfigString( num );
		sscanf(
			str,
			"%f %d",
			&cg.sky_alpha,
			&cg.sky_portal );
	} else if ( num == CS_SERVERINFO ) {
		CG_ParseServerinfo();
		cgi.UpdateLoadingScreen();
	} else if ( num == CS_LEVEL_START_TIME ) {
		str = CG_ConfigString( num );
		cgs.levelStartTime = atoi( str );
		cgi.UpdateLoadingScreen();
	} else if ( num >= CS_MODELS && num < CS_MODELS + MAX_MODELS ) {
		str = CG_ConfigString( num );
		if ( str && str[0] ) {
			cgs.model_draw[num - CS_MODELS] = cgi.R_RegisterModel( str );
			cgi.UpdateLoadingScreen();
			if ( strstr( str, ".tik" ) ) {
				cgs.model_tiki[num - CS_MODELS] = cgi.TIKI_GetHandle( cgs.model_draw[num - CS_MODELS] );
				if ( cgs.model_tiki[num - CS_MODELS] >= 0 )
					CG_ProcessInitCommands( cgs.model_tiki[num - CS_MODELS] );
			}
			cgi.UpdateLoadingScreen();
		}
		cgi.UpdateLoadingScreen();
	} else if ( num >= CS_SOUNDS && num < CS_SOUNDS + MAX_SOUNDS ) {
		str = CG_ConfigString( num );
		if ( str && str[0] && ( str[0] != '*' ) ) {
			cgs.sound_precache[num - CS_SOUNDS] = cgi.S_RegisterSound( str );
			cgi.UpdateLoadingScreen();
		}
		cgi.UpdateLoadingScreen();
	} else if ( num >= CS_LIGHTSTYLES && num < CS_LIGHTSTYLES + MAX_LIGHTSTYLES ) {
		str = CG_ConfigString( num );
		CG_SetLightStyle( num - CS_LIGHTSTYLES, str );
		cgi.UpdateLoadingScreen();
	}
	cgi.UpdateLoadingScreen();
}

//===================================================================================

/*
=================
CG_PrepRefresh

Call before entering a new level, or after changing renderers
This function may execute for a couple of minutes with a slow disk.
=================
*/
void CG_PrepRefresh( void ) {
	int i;

	memset( &cg.refdef, 0, sizeof( cg.refdef ) );

	cgi.R_ClearScene();

	// clear any tiki handles to bad values
	memset( &cgs.model_tiki, -1, sizeof( cgs.model_tiki ) );

	cgi.R_LoadWorldMap( cgs.mapname );

	// register the inline models
	cgs.numInlineModels = cgi.CM_NumInlineModels();

	for ( i = 1; i < cgs.numInlineModels; i++ ) {
		char   name[10];
		vec3_t mins, maxs;
		int    j;

		Com_sprintf( name, sizeof( name ), "*%i", i );
		cgs.inlineDrawModel[i] = cgi.R_RegisterModel( name );
		cgi.R_ModelBounds( cgs.inlineDrawModel[i], mins, maxs );
#ifdef ALICE_VITA
		cgs.inlineClips[i].valid = cgi.CM_InlineTraceBounds( i, cgs.inlineClips[i].mins,
			cgs.inlineClips[i].maxs, &cgs.inlineClips[i].contents );
#endif

		for ( j = 0; j < 3; j++ ) {
			cgs.inlineModelMidpoints[i][j] = mins[j] + 0.5 * ( maxs[j] - mins[j] );
		}
		cgi.UpdateLoadingScreen();
	}
	// register media shaders
	cgs.media.backTileShader = cgi.R_RegisterShader( "gfx/2d/backtile" );
	cgi.UpdateLoadingScreen();
	cgs.media.shadowMarkShader = cgi.R_RegisterShader( "markShadow" );
	cgi.UpdateLoadingScreen();
	cgs.media.wakeMarkShader = cgi.R_RegisterShader( "ripple.spr" );
	cgi.UpdateLoadingScreen();
	cgs.media.targetedShader = cgi.R_RegisterShader( "targeted" );
	cgi.UpdateLoadingScreen();
	cgs.media.targetedOutOfRangeModel = cgi.R_RegisterModel( "targeted_outofrange.spr" );
	cgi.UpdateLoadingScreen();
	cgs.media.targetedOutOfRangeModel2 = cgi.R_RegisterModel( "targeted_outofrange.spr" );
	cgi.UpdateLoadingScreen();
	cgs.media.pentagramDecalShader = cgi.R_RegisterShader( "pentagram_decal" );
	cgi.UpdateLoadingScreen();
	cgs.media.pausedShader = cgi.R_RegisterShaderNoMip( "ui/pausewatch/watch" );
	cgi.UpdateLoadingScreen();

	// go through all the configstrings and process them
	for ( i = CS_SYSTEMINFO + 1; i < MAX_CONFIGSTRINGS; i++ ) {
		CG_ProcessConfigString( i );
	}
#ifdef ALICE_VITA
	// Server-side bloodmodel and impactmarkshader assets are sent via
	// configstrings only on the first combat hit. Precache these tiny shared
	// sprites and decals after map configstrings so first-hit combat never
	// stalls on a mid-frame R_SyncRenderThread / texture upload.
	{
		static const char *const impactDecals[] = {
			"card_impact_decal",
			"acid_splat_decal",
			"boojum_impact_decal"
		};
		static const char *const sharedSprites[] = {
			"ripple_moving.spr",
			"ripple_still.spr"
		};
		static const char *const bloodModels[] = {
			"models/blood_spray.tik",
			"models/blood_spray_green.tik",
			"models/blood_spray_sparks.tik",
			"models/fx_dirtstep.tik"
		};
		for ( i = 0; i < (int)( sizeof( impactDecals ) / sizeof( impactDecals[0] ) ); i++ ) {
			char sprName[64];
			Com_sprintf( sprName, sizeof( sprName ), "%s.spr", impactDecals[i] );
			cgi.R_RegisterModel( sprName );
			cgi.R_RegisterShader( impactDecals[i] );
		}
		for ( i = 0; i < (int)( sizeof( sharedSprites ) / sizeof( sharedSprites[0] ) ); i++ ) {
			cgi.R_RegisterModel( sharedSprites[i] );
			cgi.R_RegisterShader( sharedSprites[i] );
		}
		for ( i = 0; i < (int)( sizeof( bloodModels ) / sizeof( bloodModels[0] ) ); i++ ) {
			CG_PrecacheModelRenderAssets( bloodModels[i] );
		}
	}
#endif
}

/*
======================
CG_GameStateReceived

Displays the info screen while loading media
======================
*/
void CG_GameStateReceived( void ) {
	const char *s;

	// clear everything
	memset( &cg, 0, sizeof( cg ) );
	memset( cg_entities, 0, sizeof( cg_entities ) );

	// clear the light styles
	CG_ClearLightStyles();

	// get the rendering configuration from the client system
	CG_GetRendererConfig();

	// get the gamestate from the client system
	cgi.GetGameState( &cgs.gameState );

	// check version
	s = CG_ConfigString( CS_GAME_VERSION );
	if ( strcmp( s, GAME_VERSION ) ) {
		cgi.Error( ERR_DROP, "Client/Server game mismatch: %s/%s", GAME_VERSION, s );
	}

	s = CG_ConfigString( CS_LEVEL_START_TIME );
	cgs.levelStartTime = atoi( s );

	CG_ParseServerinfo();

	// load the new map
	cgi.CM_LoadMap( cgs.mapname );

	CG_InitMarkPolys();

	CG_RegisterSounds();

	CG_PrepRefresh();

	// remove the last loading update
	cg.infoScreenText[0] = 0;
}

/*
=================
CG_Init

Called after every level change or subsystem restart
=================
*/
void CG_Init( clientGameImport_t *imported, int serverMessageNum, int serverCommandSequence ) {
	cgi = *imported;

	memset( &cg, 0, sizeof( cg ) );
	memset( &cgs, 0, sizeof( cgs ) );

	imported->GetSharedHandle()->clientTrace = CG_Trace;

	cgs.processedSnapshotNum = serverMessageNum;
	cgs.serverCommandSequence = serverCommandSequence;

	CG_RegisterCvars();

	cgi.UpdateLoadingScreen();

	L_InitEvents();

	// init swapping for endian conversion
	Swap_Init();

	cgi.UpdateLoadingScreen();

	CG_InitializeCommandManager();

	CG_GameStateReceived();

	cgi.UpdateLoadingScreen();

	CG_InitConsoleCommands();

	cgi.UpdateLoadingScreen();
}

/*
================
GetCGameAPI

The only exported function from this module
================
*/
clientGameExport_t *GetCGameAPI( void ) {
	static clientGameExport_t cge;

	cge.CG_Init = CG_Init;
	cge.CG_DrawActiveFrame = CG_DrawActiveFrame;
	cge.CG_Shutdown = CG_Shutdown;
	cge.CG_ConsoleCommand = CG_ConsoleCommand;
	cge.CG_GetRendererConfig = CG_GetRendererConfig;
	cge.CG_Draw2D = CG_Draw2D;
	cge.CG_GetInterpState = CG_GetInterpState;

	return &cge;
}
