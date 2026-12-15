// sv_game.c -- interface to the game dll

#include "server.h"
#include "tiki.h"
#include "alias.h"

extern qshared_t	qshared;

game_export_t	*ge;

static int		TIKI_handles[ MAX_MODELS ];

debugline_t		*DebugLines;
int				numDebugLines;

void SV_GameError( const char *string ) {
	Com_Error( ERR_DROP, "%s", string );
}

void SV_GamePrint( const char *string ) {
	Com_Printf( "%s", string );
}

// these functions must be used instead of pointer arithmetic, because
// the game allocates gentities with private information after the server shared part
int	SV_NumForGentity( gentity_t *ent ) {
	int		num;

	num = ( (byte *)ent - (byte *)sv.gentities ) / sv.gentitySize;

	return num;
}

gentity_t *SV_GentityNum( int num ) {
	gentity_t *ent;

	ent = (gentity_t *)((byte *)sv.gentities + sv.gentitySize*(num));

	return ent;
}

playerState_t *SV_GameClientNum( int num ) {
	playerState_t	*ps;

	ps = (playerState_t *)((byte *)sv.gameClients + sv.gameClientSize*(num));

	return ps;
}

svEntity_t	*SV_SvEntityForGentity( gentity_t *gEnt ) {
	if ( !gEnt || gEnt->s.number < 0 || gEnt->s.number >= MAX_GENTITIES ) {
		Com_Error( ERR_DROP, "SV_SvEntityForGentity: bad gEnt" );
	}
	return &sv.svEntities[ gEnt->s.number ];
}

gentity_t *SV_GEntityForSvEntity( svEntity_t *svEnt ) {
	int		num;

	num = svEnt - sv.svEntities;
	return SV_GentityNum( num );
}

/*
===============
SV_GameSendServerCommand

Sends a command string to a client
===============
*/
void SV_GameSendServerCommand( int clientNum, const char *fmt, ... ) {
	va_list		argptr;
	char		text[1024];

	va_start( argptr, fmt );
	_vsnprintf( text, sizeof( text ) - 1, fmt, argptr );
	va_end( argptr );
	text[sizeof( text ) - 1] = 0;

	if ( clientNum == -1 ) {
		SV_SendServerCommand( NULL, "%s", text );
	} else {
		if ( clientNum < 0 || clientNum >= sv_maxclients->integer ) {
			return;
		}
		SV_SendServerCommand( svs.clients + clientNum, "%s", text );
	}
}

/*
===============
SV_GameDropClient

Disconnects the client with a message
===============
*/
void SV_GameDropClient( int clientNum, const char *reason ) {
	if ( clientNum < 0 || clientNum >= sv_maxclients->integer ) {
		return;
	}
	SV_DropClient( svs.clients + clientNum, reason );
}

/*
=================
SV_SetBrushModel

sets mins and maxs for inline bmodels
=================
*/
void SV_SetBrushModel( gentity_t *ent, const char *name ) {
	clipHandle_t	h;
	vec3_t			mins, maxs;

	if (!name) {
		Com_Error( ERR_DROP, "SV_SetBrushModel: NULL" );
	}

	if (name[0] != '*') {
		Com_Error( ERR_DROP, "SV_SetBrushModel: %s isn't a brush model", name );
	}

	ent->s.modelindex = atoi( name + 1 );

	h = CM_InlineModel( ent->s.modelindex );
	CM_ModelBounds( h, mins, maxs );
	VectorCopy (mins, ent->mins);
	VectorCopy (maxs, ent->maxs);
	ent->bmodel = qtrue;

	if ( !ent->contents ) {
		ent->contents = -1;		// we don't know exactly what is in the brushes
	}

	SV_LinkEntity( ent );		// FIXME: remove
}

/*
=================
SV_inPVS

Also checks portalareas so that doors block sight
=================
*/
qboolean SV_inPVS (const vec3_t p1, const vec3_t p2)
{
	int		leafnum;
	int		cluster;
	int		area1, area2;
	byte	*mask;

	leafnum = CM_PointLeafnum (p1);
	cluster = CM_LeafCluster (leafnum);
	area1 = CM_LeafArea (leafnum);
	mask = CM_ClusterPVS (cluster);

	leafnum = CM_PointLeafnum (p2);
	cluster = CM_LeafCluster (leafnum);
	area2 = CM_LeafArea (leafnum);
	if ( mask && (!(mask[cluster>>3] & (1<<(cluster&7)) ) ) )
		return qfalse;
	if (!CM_AreasConnected (area1, area2))
		return qfalse;		// a door blocks sight
	return qtrue;
}

/*
=================
SV_inPVSIgnorePortals

Does NOT check portalareas
=================
*/
qboolean SV_inPVSIgnorePortals( const vec3_t p1, const vec3_t p2)
{
	int		leafnum;
	int		cluster;
	int		area1, area2;
	byte	*mask;

	leafnum = CM_PointLeafnum (p1);
	cluster = CM_LeafCluster (leafnum);
	area1 = CM_LeafArea (leafnum);
	mask = CM_ClusterPVS (cluster);

	leafnum = CM_PointLeafnum (p2);
	cluster = CM_LeafCluster (leafnum);
	area2 = CM_LeafArea (leafnum);

	if ( mask && (!(mask[cluster>>3] & (1<<(cluster&7)) ) ) )
		return qfalse;

	return qtrue;
}

/*
========================
SV_AdjustAreaPortalState
========================
*/
void SV_AdjustAreaPortalState( gentity_t *ent, qboolean open ) {
	svEntity_t	*svEnt;

	svEnt = SV_SvEntityForGentity( ent );
	if ( svEnt->areanum2 == -1 ) {
		return;
	}
	CM_AdjustAreaPortalState( svEnt->areanum, svEnt->areanum2, open );
}

/*
==================
SV_GameAreaEntities
==================
*/
qboolean	SV_EntityContact( const vec3_t mins, const vec3_t maxs, const gentity_t *gEnt ) {
	const float	*origin, *angles;
	clipHandle_t	ch;
	trace_t			trace;

	// check for exact collision
	origin = gEnt->currentOrigin;
	angles = gEnt->currentAngles;

	ch = SV_ClipHandleForEntity( gEnt );
	CM_TransformedBoxTrace ( &trace, vec3_origin, vec3_origin, mins, maxs,
		ch, -1, origin, angles, qfalse );

	return trace.startsolid;
}

/*
===============
SV_GetServerinfo

===============
*/
void SV_GetServerinfo( char *buffer, int bufferSize ) {
	if ( bufferSize < 1 ) {
		Com_Error( ERR_DROP, "SV_GetServerinfo: bufferSize == %i", bufferSize );
	}
	Q_strncpyz( buffer, Cvar_InfoString( CVAR_SERVERINFO ), bufferSize );
}

/*
===============
SV_LocateGameData

===============
*/
void SV_LocateGameData( gentity_t *gEnts, int numGEntities, int sizeofGEntity_t,
					   playerState_t *clients, int sizeofGameClient ) {
	sv.gentities = gEnts;
	sv.gentitySize = sizeofGEntity_t;
	sv.num_entities = numGEntities;

	sv.gameClients = clients;
	sv.gameClientSize = sizeofGameClient;
}

void SV_SetFarPlane( int farplane ) {
	if ( farplane ) {
		sv.farplane = farplane + 32;
	} else {
		sv.farplane = 0;
	}
}

void SV_SetSkyPortal( qboolean skyportal ) {
	sv.skyportal = skyportal;
}

/*
===============
SV_GetUsercmd

===============
*/
void SV_GetUsercmd( int clientNum, usercmd_t *cmd ) {
	if ( clientNum < 0 || clientNum >= sv_maxclients->integer ) {
		Com_Error( ERR_DROP, "SV_GetUsercmd: bad clientNum:%i", clientNum );
	}
	*cmd = svs.clients[clientNum].lastUsercmd;
}

#ifdef ALICE_VITA
extern qboolean TIKI_VitaUseModelToken( int handle, const char *raw );
#endif

int TIKI_Handle_For_ModelIndex( int modelindex ) {
	const char	*s;
	char		name[ MAX_OSPATH ];
	int			handle;

	if ( modelindex < 0 || modelindex >= MAX_MODELS ) {
		return -1;
	}

	s = sv.configstrings[ CS_MODELS + modelindex ];
#ifdef ALICE_VITA
	// Confirm the current slot contents on every hit, including after
	// model registration, reloads and save restoration.
	handle = TIKI_handles[ modelindex ];
	if ( handle > 0 && TIKI_VitaUseModelToken( handle - 1, s ) )
		return handle - 1;
#endif
	Q_strncpyz( name, COM_Parse( &s ), sizeof( name ) );
	handle = TIKI_handles[ modelindex ];
	if ( !handle ) {
		return -1;
	}
	handle--;
	if ( TIKI_TikiHandleValid( handle, name ) ) {
		return handle;
	}

	CL_UpdateLoadingScreen();
	handle = TIKI_RegisterTiki( name );
	TIKI_handles[ modelindex ] = handle + 1;
	return handle;
}

void SV_ClearGameInterface( void ) {
	memset( TIKI_handles, 0, sizeof( TIKI_handles ) );
}

qboolean PF_IsModel( int index ) {
	return TIKI_Handle_For_ModelIndex( index ) >= 0;
}

int PF_NumAnims( int modelindex ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_NumAnims( handle );
	}

	return 0;
}

int PF_NumSkins( int modelindex ) {
	return 0;
}

int PF_NumSurfaces( int modelindex ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_NumSurfaces( handle );
	}

	return 0;
}

int PF_NumTags( int modelindex ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_NumTags( handle );
	}

	return 0;
}

int PF_SurfaceFlags( int modelindex, int num ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Surface_Flags( handle, num );
	}

	return 0;
}

int PF_SurfaceNumSkins( int modelindex, int num ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Surface_NumSkins( handle, num );
	}

	return 0;
}

qboolean PF_InitCommands( int modelindex, tiki_cmd_t *tiki_cmd ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_InitCommands_Server( handle, tiki_cmd );
	}

	return qfalse;
}

void PF_CalculateBounds( int modelindex, float scale, vec3_t mins, vec3_t maxs ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle < 0 ) {
		return;
	}
	TIKI_CalculateBounds( handle, scale, mins, maxs );
}

const char *PF_Anim_NameForNum( int modelindex, int animnum ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Anim_NameForNum( handle, animnum );
	}

	return NULL;
}

int PF_Anim_NumForName( int modelindex, const char *name ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Anim_NumForName( handle, name );
	}

	return -1;
}

int PF_Anim_Random( int modelindex, const char *name ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Anim_Random( handle, name );
	}

	return -1;
}

int PF_Anim_NumFrames( int modelindex, int animnum ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Anim_NumFrames( handle, animnum );
	}

	return 0;
}

float PF_Anim_Time( int modelindex, int animnum ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Anim_Time( handle, animnum );
	}

	return 0;
}

void PF_Anim_Delta( int modelindex, int animnum, vec3_t delta ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		TIKI_Anim_Delta( handle, animnum, delta );
	} else {
		VectorClear( delta );
	}
}

void PF_Anim_AbsoluteDelta( int modelindex, int animnum, vec3_t delta ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		TIKI_Anim_AbsoluteDelta( handle, animnum, delta );
	} else {
		VectorClear( delta );
	}
}

int PF_Anim_Flags( int modelindex, int animnum ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Anim_Flags( handle, animnum );
	}

	return 0;
}

qboolean PF_Anim_HasCommands( int modelindex, int animnum ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Anim_HasServerCommands( handle, animnum );
	}

	return qfalse;
}

qboolean PF_Frame_Commands( int modelindex, int animnum, int framenum, tiki_cmd_t *tiki_cmd ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Frame_Commands_Server( handle, animnum, framenum, tiki_cmd );
	}

	return qfalse;
}

float PF_Frame_Time( int modelindex, int animnum, int framenum ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Frame_Time( handle, animnum, framenum );
	}

	return 0;
}

void PF_Frame_Delta( int modelindex, int animnum, int framenum, vec3_t delta ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle < 0 ) {
		return;
	}
	TIKI_Frame_Delta( handle, animnum, framenum, delta );
}

void PF_Frame_Bounds( int modelindex, int animnum, int framenum, float scale, vec3_t mins, vec3_t maxs ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle < 0 ) {
		return;
	}
	TIKI_Frame_Bounds( handle, animnum, framenum, scale, mins, maxs );
}

const char *PF_Surface_NameForNum( int modelindex, int num ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Surface_NumToName( handle, num );
	}

	return NULL;
}

int PF_Surface_NumForName( int modelindex, const char *name ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Surface_NameToNum( handle, name );
	}

	return -1;
}

float PF_Surface_DamageMultiplier( int modelindex, int num ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Surface_DamageMultiplier( handle, num );
	}

	return 1;
}

const char *PF_Tag_NameForNum( int modelindex, int num ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Tag_NumToName( handle, num );
	}

	return NULL;
}

int PF_Tag_NumForName( int modelindex, const char *name ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Tag_NameToNum( handle, name );
	}

	return -1;
}

orientation_t PF_Tag_Orientation( int modelindex, int anim, int frame, int num, float scale, bonemod_t *bone_controllers ) {
	int				handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Tag_Orientation( handle, anim, frame, num, scale, bone_controllers );
	} else {
		orientation_t	or;

		Com_DPrintf( "PF_Tag_Orientation: not a tiki model\n" );
		memset( &or, 0, sizeof( or ) );
		AnglesToAxis( vec3_origin, or.axis );
		return or;
	}
}

orientation_t PF_Tag_OrientationEx( int modelindex, int anim, int frame, int num, float scale, bonemod_t *bone_controllers,
	int crossblend_anim, int crossblend_frame, float crossblend_lerp, int uselegs, int usetorso,
	int torso_anim, int torso_frame, int torso_crossblend_anim, int torso_crossblend_frame,
	float torso_crossblend_lerp ) {
	int				handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Tag_OrientationEx( handle, anim, frame, num, scale, bone_controllers, crossblend_anim, crossblend_frame,
			crossblend_lerp, uselegs, usetorso, torso_anim, torso_frame, torso_crossblend_anim, torso_crossblend_frame,
			torso_crossblend_lerp );
	} else {
		orientation_t	or;

		Com_DPrintf( "PF_Tag_OrientationEx: not a tiki model\n" );
		memset( &or, 0, sizeof( or ) );
		AnglesToAxis( vec3_origin, or.axis );
		return or;
	}
}

qboolean PF_Alias_Add( int modelindex, const char *alias, const char *name, const char *parameters ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Alias_Add( handle, alias, name, parameters );
	}

	return qfalse;
}

const char *PF_Alias_FindRandom( int modelindex, const char *alias ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Alias_FindRandom( handle, alias );
	}

	return NULL;
}

const char *PF_Alias_FindDialog( int modelindex, const char *alias, int random, int entity_number ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Alias_FindDialog( handle, alias, random, entity_number );
	}

	return NULL;
}

void PF_Alias_UpdateDialog( int model_index, const char *alias, int number_of_times_played,
	byte been_played_this_loop, int last_time_played ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( model_index );
	if ( handle < 0 ) {
		return;
	}
	TIKI_Alias_UpdateDialog( handle, alias, number_of_times_played, been_played_this_loop, last_time_played );
}

void PF_Alias_AddActorDialog( int model_index, const char *alias, int actor_number, int number_of_times_played,
	byte been_played_this_loop, int last_time_played ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( model_index );
	if ( handle < 0 ) {
		return;
	}
	TIKI_Alias_AddActorDialog( handle, alias, actor_number, number_of_times_played, been_played_this_loop,
		last_time_played );
}

void *PF_Alias_GetList( int modelindex ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_Alias_GetList( handle );
	}

	return NULL;
}

void PF_Alias_Dump( int modelindex ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle < 0 ) {
		return;
	}
	TIKI_Alias_Dump( handle );
}

void PF_Alias_Clear( int modelindex ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle < 0 ) {
		return;
	}
	TIKI_Alias_Dump( handle );
}

const char *PF_NameForNum( int modelindex ) {
	int		handle;

	handle = TIKI_Handle_For_ModelIndex( modelindex );
	if ( handle >= 0 ) {
		return TIKI_NameForNum( handle );
	}

	return NULL;
}

int PF_ModelIndex( const char *name ) {
	int		index;

	if ( strlen( name ) >= MAX_QPATH ) {
		Com_DPrintf( "Model name exceeds MAX_QPATH\n" );
		return 0;
	}

	index = SV_ModelIndex( name );
	if ( strlen( name ) >= 3 && !Q_stricmp( name + strlen( name ) - 3, "tik" ) ) {
		if ( !TIKI_handles[ index ] ) {
			CL_UpdateLoadingScreen();
			TIKI_handles[ index ] = TIKI_RegisterTiki( name ) + 1;
			if ( !TIKI_handles[ index ] ) {
				return -1;
			}
		}
	} else {
		TIKI_handles[ index ] = 0;
	}
	return index;
}

void PF_setmodel( gentity_t *ent, const char *name ) {
	int		index;

	if ( !name ) {
		Com_Error( ERR_DROP, "PF_setmodel: NULL" );
	}

	if ( strlen( name ) >= MAX_QPATH ) {
		Com_DPrintf( "Model name exceeds MAX_QPATH\n" );
		return;
	}

	if ( name[0] == '*' ) {
		SV_SetBrushModel( ent, name );
		return;
	}

	index = SV_ModelIndex( name );
	ent->s.modelindex = index;
	ent->bmodel = qfalse;
	if ( strlen( name ) >= 3 && !Q_stricmp( name + strlen( name ) - 3, "tik" ) ) {
		if ( !TIKI_handles[ index ] ) {
			CL_UpdateLoadingScreen();
			TIKI_handles[ index ] = TIKI_RegisterTiki( name ) + 1;
		}
	} else {
		TIKI_handles[ index ] = 0;
	}
}

void PF_centerprintf( gentity_t *ent, const char *fmt, ... ) {
	char		msg[1024];
	va_list		argptr;

	if ( ent->s.number >= sv_maxclients->integer ) {
		return;
	}

	va_start( argptr, fmt );
	_vsnprintf( msg, sizeof( msg ) - 1, fmt, argptr );
	va_end( argptr );
	msg[sizeof( msg ) - 1] = 0;

	if ( strlen( msg ) > 256 ) {
		Com_DPrintf( "Centerprint text exceeds buffer size\n" );
	}

	Q_strncpyz( svs.clients[ ent->s.number ].centerprint, msg, sizeof( svs.clients[ ent->s.number ].centerprint ) );
}

void PF_locationprintf( gentity_t *ent, int x, int y, const char *fmt, ... ) {
	char		msg[1024];
	va_list		argptr;

	if ( ent->s.number >= sv_maxclients->integer ) {
		return;
	}

	va_start( argptr, fmt );
	_vsnprintf( msg, sizeof( msg ) - 1, fmt, argptr );
	va_end( argptr );
	msg[sizeof( msg ) - 1] = 0;

	if ( strlen( msg ) > 256 ) {
		Com_DPrintf( "Locationprint text exceeds buffer size\n" );
	}

	Q_strncpyz( svs.clients[ ent->s.number ].centerprint, msg, sizeof( svs.clients[ ent->s.number ].centerprint ) );
	svs.clients[ ent->s.number ].locationprint_x = x;
	svs.clients[ ent->s.number ].locationprint_y = y;
	svs.clients[ ent->s.number ].locationprint = qtrue;
}

void SV_AddGameCommand( const char *cmd_name ) {
	Cmd_AddCommand( cmd_name, NULL );
}

void *SV_Malloc( int size ) {
	return Z_TagMalloc( size, TAG_GAME );
}

/*
===============
SV_ShutdownGameProgs

Called every time a map changes
===============
*/
void SV_ShutdownGameProgs( void ) {
	char	error[ 4096 ];

	if ( !ge ) {
		return;
	}
	ge->Shutdown();

	if ( ge->error_message ) {
		strcpy( error, ge->error_message );
	} else {
		error[ 0 ] = 0;
	}

	Sys_UnloadGame();
	Z_FreeTags( TAG_GAME );
	ge = NULL;

	if ( error[ 0 ] ) {
		Com_Error( ERR_DROP, "%s", error );
	}
}

/*
===============
SV_InitGameProgs

Called on a normal map change, not on a map_restart
===============
*/
void SV_InitGameProgs( void ) {
	game_import_t	import;
	int				i;

	memset( &qshared, 0, sizeof( qshared ) );
	memset( &import, 0, sizeof( import ) );

	if ( ge ) {
		SV_ShutdownGameProgs();
	}

	import.Printf = Com_Printf;
	import.DPrintf = Com_DPrintf;
	import.DebugPrintf = Com_DebugPrintf;
	import.Error = Com_Error;
	import.GetArchiveFileName = Com_GetArchiveFileName;
	import.Milliseconds = Sys_Milliseconds;
	import.SendServerCommand = SV_GameSendServerCommand;
	import.linkentity = SV_LinkEntity;
	import.unlinkentity = SV_UnlinkEntity;
	import.AreaEntities = SV_AreaEntities;
	import.trace = SV_Trace;
	import.pointcontents = SV_PointContents;
#ifdef ALICE_VITA
	import.SolidFoot = SV_SolidFoot;
	import.ClearLine = SV_ClearLine;
#endif
	import.pointbrushnum = CM_PointBrushNum;
	import.SetBrushModel = SV_SetBrushModel;
	import.ClipToEntity = SV_ClipToEntity;
	import.inPVS = SV_inPVS;
	import.inPVSIgnorePortals = SV_inPVSIgnorePortals;
	import.setConfigstring = SV_SetConfigstring;
	import.getConfigstring = SV_GetConfigstring;
	import.getUserinfo = SV_GetUserinfo;
	import.setUserinfo = SV_SetUserinfo;
	import.Malloc = SV_Malloc;
	import.Free = Z_Free;
	import.cvar = Cvar_Get;
	import.cvar_set = Cvar_Set;
	import.argc = Cmd_Argc;
	import.argv = Cmd_Argv;
	import.args = ( const char *( * )( void ) )Cmd_Args;
	import.AddCommand = SV_AddGameCommand;
	import.SendConsoleCommand = Cbuf_AddText;
	import.FS_ReadFile = FS_ReadFileEx;
	import.FS_FreeFile = FS_FreeFile;
	import.FS_WriteFile = FS_WriteFile;
	import.FS_FOpenFileWrite = FS_FOpenFileWrite;
	import.FS_FOpenFileAppend = FS_FOpenFileAppend;
	import.FS_PrepFileWrite = FS_PrepFileWrite;
	import.FS_Write = FS_Write;
	import.FS_Read = FS_Read;
	import.FS_FCloseFile = FS_FCloseFile;
	import.FS_FTell = FS_FTell;
	import.FS_FSeek = FS_Seek;
	import.FS_Flush = FS_ForceFlush;
	import.DebugGraph = SCR_DebugGraph;
	import.AdjustAreaPortalState = SV_AdjustAreaPortalState;
	import.AreasConnected = CM_AreasConnected;
	import.GameDir = ( const char *( * )( void ) )FS_Gamedir;
	import.IsModel = PF_IsModel;
	import.setmodel = PF_setmodel;
	import.NumAnims = PF_NumAnims;
	import.NumSkins = PF_NumSkins;
	import.NumSurfaces = PF_NumSurfaces;
	import.NumTags = PF_NumTags;
	import.InitCommands = PF_InitCommands;
	import.CalculateBounds = PF_CalculateBounds;
	import.Anim_NameForNum = PF_Anim_NameForNum;
	import.Anim_NumForName = PF_Anim_NumForName;
	import.Anim_Random = PF_Anim_Random;
	import.Anim_NumFrames = PF_Anim_NumFrames;
	import.Anim_Time = PF_Anim_Time;
	import.Anim_Delta = PF_Anim_Delta;
	import.Anim_AbsoluteDelta = PF_Anim_AbsoluteDelta;
	import.Anim_Flags = PF_Anim_Flags;
	import.Anim_HasCommands = PF_Anim_HasCommands;
	import.Frame_Commands = PF_Frame_Commands;
	import.Frame_Delta = PF_Frame_Delta;
	import.Frame_Time = PF_Frame_Time;
	import.Frame_Bounds = PF_Frame_Bounds;
	import.Surface_NameToNum = PF_Surface_NumForName;
	import.Surface_NumToName = PF_Surface_NameForNum;
	import.Surface_Flags = PF_SurfaceFlags;
	import.Surface_NumSkins = PF_SurfaceNumSkins;
	import.Tag_NameForNum = PF_Tag_NameForNum;
	import.Tag_NumForName = PF_Tag_NumForName;
	import.Tag_Orientation = PF_Tag_Orientation;
	import.Tag_OrientationEx = PF_Tag_OrientationEx;
	import.Alias_Add = PF_Alias_Add;
	import.Alias_FindRandom = PF_Alias_FindRandom;
	import.Alias_Dump = PF_Alias_Dump;
	import.Alias_Clear = PF_Alias_Clear;
	import.Alias_FindDialog = PF_Alias_FindDialog;
	import.Alias_UpdateDialog = PF_Alias_UpdateDialog;
	import.Alias_AddActorDialog = PF_Alias_AddActorDialog;
	import.Alias_GetList = PF_Alias_GetList;
	import.GlobalAlias_Add = Alias_Add;
	import.GlobalAlias_FindRandom = Alias_FindRandom;
	import.GlobalAlias_Dump = Alias_Dump;
	import.GlobalAlias_Clear = Alias_Clear;
	import.NameForNum = PF_NameForNum;
	import.modelindex = PF_ModelIndex;
	import.soundindex = SV_SoundIndex;
	import.imageindex = SV_ImageIndex;
	import.itemindex = SV_ItemIndex;
	import.SetLightStyle = SV_SetLightStyle;
	import.SoundLength = get_lip_length;
	import.SoundAmplitudes = get_lip_amplitudes;
	import.DebugLines = &DebugLines;
	import.numDebugLines = &numDebugLines;
	import.CalcCRC = ( unsigned short ( * )( const unsigned char *, int ) )CRC_Block;
	import.Sound = SV_Sound;
	import.StopSound = SV_StopSound;
	import.centerprintf = PF_centerprintf;
	import.locationprintf = PF_locationprintf;
	import.LocateGameData = SV_LocateGameData;
	import.SetFarPlane = SV_SetFarPlane;
	import.SetSkyPortal = SV_SetSkyPortal;
	import.WidgetPrintf = Com_WidgetPrintf;
	import.GetSharedHandle = CL_GetSharedHandle;
	import.UpdateLoadingScreen = CL_UpdateLoadingScreen;
	import.SetLoadingStage = UI_SetLoadingStage;
	import.SetSaveDisabled = SV_SetSaveDisabled;
	import.ExecuteConsoleCommand = Cbuf_ExecuteText;

	CL_UpdateLoadingScreen();
	ge = ( game_export_t * )Sys_GetGameAPI( &import );

	if ( !ge ) {
		Com_Error( ERR_DROP, "failed to load game DLL" );
	}
	if ( ge->apiversion != GAME_API_VERSION ) {
		Com_Error( ERR_DROP, "game is version %i, not %i", ge->apiversion, GAME_API_VERSION );
	}

	CL_UpdateLoadingScreen();
	ge->Init( svs.time, Com_Milliseconds() );

	if ( ge->error_message ) {
		const char *msg;

		msg = ge->error_message;
		ge->error_message = NULL;
		Com_Error( ERR_DROP, "%s", msg );
	}

	// clear all gentity pointers that might still be set from
	// a previous level
	if ( svs.clients ) {
		for ( i = 0 ; i < sv_maxclients->integer ; i++ ) {
			svs.clients[i].gentity = NULL;
		}
	}
}


/*
====================
SV_GameCommand

See if the current console command is claimed by the game
====================
*/
qboolean SV_GameCommand( void ) {
	qboolean	result;

	if ( sv.state != SS_GAME ) {
		return qfalse;
	}

	result = ge->ConsoleCommand();

	if ( ge->error_message ) {
		const char *msg;

		msg = ge->error_message;
		ge->error_message = NULL;
		Com_Error( ERR_DROP, "%s", msg );
	}

	return result;
}
