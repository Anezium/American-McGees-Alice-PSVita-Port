// server.h

#ifndef __SERVER_H__
#define __SERVER_H__

#include "q_shared.h"
#include "qcommon.h"
#include "g_public.h"
#include "bg_public.h"

#define	MAX_ENT_CLUSTERS	16

typedef struct svEntity_s {
	struct worldSector_s *worldSector;
	struct svEntity_s *nextEntityInWorldSector;

	entityState_t	baseline;		// for delta compression of initial sighting
	int			numClusters;		// if -1, use headnode instead
	int			clusternums[MAX_ENT_CLUSTERS];
	int			lastCluster;		// if all the clusters don't fit in clusternums
	int			areanum, areanum2;
	int			snapshotCounter;	// used to prevent double adding from portal views
} svEntity_t;

typedef enum {
	SS_DEAD,			// no map loaded
	SS_LOADING,			// spawning level entities
	SS_GAME				// actively running
} serverState_t;

typedef struct {
	serverState_t	state;
	qboolean		restarting;			// if true, send configstring changes during SS_LOADING
	int				serverId;			// changes each server start
	int				restartedServerId;	// serverId before a map_restart
	int				snapshotCounter;	// incremented for each snapshot built
	int				timeResidual;		// <= 1000 / sv_frame->value
	int				nextFrameTime;		// when time > nextFrameTime, process world
	struct cmodel_s	*models[MAX_MODELS];
	char			*configstrings[MAX_CONFIGSTRINGS];
	svEntity_t		svEntities[MAX_GENTITIES];
	int				farplane;
	qboolean		skyportal;
	int				autosaveTime;
	char			*entityParsePoint;	// used during game VM init

	// the game virtual machine will update these on init and changes
	gentity_t		*gentities;
	int				gentitySize;
	int				num_entities;		// current number, <= MAX_GENTITIES

	playerState_t	*gameClients;
	int				gameClientSize;		// will be > sizeof(playerState_t) due to game private data
} server_t;

typedef struct {
	int				areabytes;
	byte			areabits[MAX_MAP_AREA_BYTES];		// portalarea visibility bits
	playerState_t	ps;
	int				num_entities;
	int				first_entity;		// into the circular sv_packet_entities[]
										// the entities MUST be in increasing state number
										// order, otherwise the delta compression will fail
	int				messageSent;		// time the message was transmitted
	int				messageAcked;		// time the message was acked
	int				messageSize;		// used to rate drop packets
} clientSnapshot_t;

typedef enum {
	CS_FREE,		// can be reused for a new connection
	CS_ZOMBIE,		// client has been disconnected, but don't reuse
					// connection for a couple seconds
	CS_CONNECTED,	// has been assigned to a client_t, but no gamestate yet
	CS_PRIMED,		// gamestate has been sent, but client hasn't sent a usercmd
	CS_ACTIVE		// client is fully in game
} clientState_t;

typedef struct client_s {
	clientState_t	state;
	char			userinfo[MAX_INFO_STRING];		// name, etc

	char			reliableCommands[MAX_RELIABLE_COMMANDS][MAX_STRING_CHARS];
	int				reliableSequence;		// last added reliable message, not necesarily sent or acknowledged yet
	int				reliableAcknowledge;	// last acknowledged reliable message
	int				messageAcknowledge;

	int				gamestateMessageNum;	// netchan->outgoingSequence of gamestate

	usercmd_t		lastUsercmd;
	int				lastMessageNum;		// for delta compression
	int				lastClientCommand;	// reliable client message sequence
	gentity_t		*gentity;			// SV_GentityNum(clientnum)
	char			name[MAX_NAME_LENGTH];	// extracted from userinfo, high bits masked

	// downloading
	byte			*download;			// file being downloaded
	int				downloadSize;		// total bytes (can't use EOF because of paks)
	int				downloadCount;		// bytes sent

	int				deltaMessage;		// frame last client usercmd message
	int				nextReliableTime;	// svs.time when another reliable command will be allowed
	int				lastPacketTime;		// svs.time when packet was last received
	int				lastConnectTime;	// svs.time when connection started
	int				nextSnapshotTime;	// send another snapshot when svs.time >= nextSnapshotTime
	qboolean		rateDelayed;		// true if nextSnapshotTime was set based on rate instead of snapshotMsec
	int				timeoutCount;		// must timeout a few frames in a row so debugging doesn't break
	clientSnapshot_t	frames[PACKET_BACKUP];	// updates can be delta'd from here
	int				ping;
	int				rate;				// bytes / second
	int				snapshotMsec;		// requests a snapshot every snapshotMsec unless rate choked
	netchan_t		netchan;
	server_sound_t	sounds[ MAX_SERVER_SOUNDS ];
	int				number_of_sounds;
	qboolean		locationprint;
	int				locationprint_x;
	int				locationprint_y;
	char			centerprint[ 256 ];
} client_t;

//=============================================================================


// MAX_CHALLENGES is made large to prevent a denial
// of service attack that could cycle all of them
// out before legitimate users connected
#define	MAX_CHALLENGES	1024

#define	AUTHORIZE_TIMEOUT	5000

typedef struct {
	netadr_t	adr;
	int			challenge;
	int			time;				// time the last packet was sent to the autherize server
	int			firstTime;			// time the adr was first used, for authorize timeout checks
} challenge_t;

// this structure will be cleared only when the game dll changes
typedef struct {
	qboolean	initialized;				// sv_init has completed
	int			snapFlagServerBit;			// ^= SNAPFLAG_SERVERCOUNT every SV_SpawnServer()
	int			time;						// will be strictly increasing across level changes
	client_t	*clients;					// [sv_maxclients->integer];
	int			numSnapshotEntities;		// sv_maxclients->integer*PACKET_BACKUP*MAX_PACKET_ENTITIES
	int			nextSnapshotEntities;		// next snapshotEntities to use
	entityState_t	*snapshotEntities;		// [numSnapshotEntities]
	int			nextHeartbeatTime;
	challenge_t	challenges[MAX_CHALLENGES];	// to prevent invalid IPs from connecting
	netadr_t	redirectAddress;			// for rcon return messages
	netadr_t	authorizeAddress;			// for rcon return messages
	char		gameName[ MAX_QPATH ];
	char		mapName[ MAX_QPATH ];
	char		serverName[ MAX_QPATH ];
} serverStatic_t;

//=============================================================================

extern	serverStatic_t	svs;				// persistant server info across maps
extern	server_t		sv;					// cleared each map
extern	game_export_t	*ge;

#define	MAX_MASTER_SERVERS	5

extern	cvar_t	*sv_fps;
extern	cvar_t	*sv_timeout;
extern	cvar_t	*sv_zombietime;
extern	cvar_t	*sv_rconPassword;
extern	cvar_t	*sv_privatePassword;
extern	cvar_t	*sv_allowdownload;
extern	cvar_t	*sv_maxclients;

extern	cvar_t	*sv_privateClients;
extern	cvar_t	*sv_hostname;
extern	cvar_t	*sv_master[MAX_MASTER_SERVERS];
extern	cvar_t	*sv_reconnectlimit;
extern	cvar_t	*sv_padPackets;
extern	cvar_t	*sv_killserver;
extern	cvar_t	*sv_mapname;
extern	cvar_t	*sv_mapChecksum;
extern	cvar_t	*sv_serverid;
extern	cvar_t	*sv_maxRate;
extern	cvar_t	*sv_gametype;
extern	cvar_t	*sv_pure;
extern	cvar_t	*sv_floodProtect;

//===========================================================

void	SV_SendServerCommand( client_t *cl, const char *fmt, ... );


void	SV_AddOperatorCommands( void );
void	SV_RemoveOperatorCommands( void );


void	SV_MasterShutdown( void );




//
// sv_init.c
//
void	SV_SetConfigstring( int index, const char *val );
char	*SV_GetConfigstring( int index );

void	SV_SetUserinfo( int index, const char *val );
void	SV_GetUserinfo( int index, char *buffer, int bufferSize );

void	SV_SpawnServer( char *server, qboolean loadgame, qboolean restart );

int	SV_ModelIndex( const char *name );
int	SV_SoundIndex( const char *name );
int	SV_ImageIndex( const char *name );
int	SV_ItemIndex( const char *name );
void	SV_SetLightStyle( int i, const char *data );



//
// sv_client.c
//
void	SV_GetChallenge( netadr_t from );

void	SV_DirectConnect( netadr_t from );

void	SV_AuthorizeIpPacket( netadr_t from );

void	SV_ExecuteClientMessage( client_t *cl, msg_t *msg );

void	SV_ClientEnterWorld( client_t *client, usercmd_t *cmd );
void	SV_DropClient( client_t *drop, const char *reason );

//
// sv_ccmds.c
//
qboolean	SV_ArchivePersistantFile( qboolean loading );
qboolean	SV_ArchiveLevelFile( qboolean loading );
int	SV_SetSaveDisabled( int value );
void	SV_Heartbeat_f( void );

//
// sv_snapshot.c
//
void	SV_Sound( vec3_t *org, int entnum, int channel, const char *sound_name, float volume, float min_dist );
void	SV_ClearSounds( client_t *client );
void	SV_StopSound( int entnum, int channel );
void	SV_SendMessageToClient( msg_t *msg, client_t *client );
void	SV_SendClientMessages( void );
void	SV_SendClientSnapshot( client_t *client );

//
// sv_game.c
//
gentity_t	*SV_GentityNum( int num );
playerState_t	*SV_GameClientNum( int num );
svEntity_t	*SV_SvEntityForGentity( gentity_t *gEnt );
gentity_t	*SV_GEntityForSvEntity( svEntity_t *svEnt );
void	SV_InitGameProgs( void );
void	SV_ShutdownGameProgs( void );
void	SV_ClearGameInterface( void );

//============================================================
//
// high level object sorting to reduce interaction tests
//

void	SV_ClearWorld( void );
// called after the world model has been loaded, before linking any entities

void	SV_UnlinkEntity( gentity_t *gEnt );
// call before removing an entity, and before trying to move one,
// so it doesn't clip against itself

void	SV_LinkEntity( gentity_t *gEnt );
// Needs to be called any time an entity changes origin, mins, maxs,
// or solid.  Automatically unlinks if needed.
// sets ent->v.absmin and ent->v.absmax
// sets ent->leafnums[] for pvs determination even if the entity
// is not solid


clipHandle_t	SV_ClipHandleForEntity( const gentity_t *ent );


void	SV_SectorList_f( void );


int	SV_AreaEntities( const vec3_t mins, const vec3_t maxs, int *entityList, int maxcount );


int	SV_PointContents( const vec3_t p, int passEntityNum );
#ifdef ALICE_VITA
qboolean SV_SolidFoot( const vec3_t mins, const vec3_t maxs, float z );
qboolean SV_ClearLine( const vec3_t start, const vec3_t end, int pass, int mask );
int CM_VitaRayBlocked( const vec3_t start, const vec3_t end, int mask );
#endif
// returns the CONTENTS_* value from the world and all entities at the given point.


void	SV_Trace( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int contentmask, qboolean cylinder );
// mins and maxs are relative

// if the entire move stays in a solid volume, trace.allsolid will be set,
// trace.startsolid will be set, and trace.fraction will be 0

// if the starting point is in a solid, it will be allowed to move out
// to an open area

// passEntityNum is explicitly excluded from clipping checks (normally ENTITYNUM_NONE)


void	SV_ClipToEntity( trace_t *trace, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int entityNum, int contentmask );

#endif
