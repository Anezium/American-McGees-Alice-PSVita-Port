// client.h -- primary header for client

#ifndef __CLIENT_H__
#define __CLIENT_H__

#include "qcommon.h"
#include "tr_public.h"
#include "cg_public.h"
#include "snd_public.h"

#define	RETRANSMIT_TIMEOUT	3000	// time between connection packet retransmits

#define	MAX_GLOBAL_SERVERS				2048
#define	MAX_OTHER_SERVERS					128

// snapshots are a view of the server at a given time
typedef struct {
	qboolean		valid;			// cleared if delta parsing was invalid
	int				snapFlags;		// rate delayed and dropped commands

	int				serverTime;		// server time the message is valid for (in msec)
	int				serverTimeResidual;

	int				messageNum;		// copied from netchan->incoming_sequence
	int				deltaNum;		// messageNum the delta is from
	int				ping;			// time from when cmdNum-1 was sent to time packet was reeceived
	byte			areamask[MAX_MAP_AREA_BYTES];		// portalarea visibility bits

	int				cmdNum;			// the next cmdNum the server is expecting
	playerState_t	ps;						// complete information about the current player at this time

	int				numEntities;			// all of the entities that need to be presented
	int				parseEntitiesNum;		// at the time of this snapshot

	int				serverCommandNum;		// execute all commands up to this before
											// making the snapshot current
	int				number_of_sounds;
	server_sound_t	sounds[ MAX_SERVER_SOUNDS ];
} clSnapshot_t;

/*
=============================================================================

the clientActive_t structure is wiped completely at every
new gamestate_t, potentially several times during an established connection

=============================================================================
*/

typedef struct {
	int		p_cmdNumber;		// cl.cmdNumber when packet was sent
	int		p_serverTime;		// usercmd->serverTime when packet was sent
	int		p_realtime;			// cls.realtime when packet was sent
} outPacket_t;

// the parseEntities array must be large enough to hold PACKET_BACKUP frames of
// entities, so that when a delta compressed message arives from the server
// it can be un-deltad from the original
#define	MAX_PARSE_ENTITIES	2048

typedef struct {
	int			timeoutcount;
	clSnapshot_t	snap;			// latest received from server

	int			serverTime;			// may be paused during play
	int			oldServerTime;		// to prevent time from flowing bakcwards
	int			oldFrameServerTime;	// to check tournament restarts
	int			serverTimeDelta;	// cl.serverTime = cls.realtime + cl.serverTimeDelta
									// this value changes as net lag varies
	qboolean	extrapolatedSnapshot;	// set if any cgame frame has been forced to extrapolate
									// cleared when CL_AdjustTimeDelta looks at it
	qboolean	newSnapshots;		// set on parse of any valid packet

	gameState_t	gameState;			// configstrings
	char		mapname[MAX_QPATH];	// extracted from CS_SERVERINFO

	int			parseEntitiesNum;	// index (not anded off) into cl_parse_entities[]

	int			mouseDx[2], mouseDy[2];	// added to by mouse events
	int			mouseIndex;
	int			guiMouseX;
	int			guiMouseY;
	int			guiMouseButtons;
	int			joystickAxis[MAX_JOYSTICK_AXIS];	// set by joystick events

	// cmds[cmdNumber] is the predicted command, [cmdNumber-1] is the last
	// properly generated command
	usercmd_t	cmds[CMD_BACKUP];	// each mesage will send several old cmds
	int			cmdNumber;			// incremented each frame, because multiple
									// frames may need to be packed into a single packet

	outPacket_t	outPackets[PACKET_BACKUP];	// information about each packet we have sent out

	// the client maintains its own idea of view angles, which are
	// sent to the server each frame.  It is cleared to 0 upon entering each level.
	// the server sends a delta each frame which is added to the locally
	// tracked view angles to account for standing on rotating objects,
	// and teleport direction changes
	vec3_t		viewangles;

	int			serverId;			// included in each client message so the server
									// can tell if it is for a prior map_restart
	int			reserved;
	// big stuff at end of structure so most offsets are 15 bits or less
	clSnapshot_t	snapshots[PACKET_BACKUP];

	entityState_t	entityBaselines[MAX_GENTITIES];	// for delta compression when not in previous frame

	entityState_t	parseEntities[MAX_PARSE_ENTITIES];
} clientActive_t;

extern	clientActive_t		cl;

/*
=============================================================================

the clientConnection_t structure is wiped when disconnecting from a server,
either to go to a full screen console, play a demo, or connect to a different server

A connection can be to either a server through the network layer or a
demo through a file.

=============================================================================
*/

typedef struct {
	int			lastPacketSentTime;			// for retransmits during connection
	int			lastPacketTime;				// for timeouts

	netadr_t	serverAddress;
	int			connectTime;				// for connection retransmits
	int			connectPacketCount;			// for display on connection dialog
	char		serverMessage[MAX_STRING_TOKENS];	// for display on connection dialog

	int			challenge;					// from the server to use for connecting

	// these are our reliable messages that go to the server
	int			reliableSequence;
	int			reliableAcknowledge;		// the last one the server has executed
	char		reliableCommands[MAX_RELIABLE_COMMANDS][MAX_STRING_CHARS];

	// server message (unreliable) and command (reliable) sequence
	// numbers are NOT cleared at level changes, but continue to
	// increase as long as the connection is valid

	// message sequence is used by both the network layer and the
	// delta compression layer
	int			serverMessageSequence;

	// reliable messages received from server
	int			serverCommandSequence;
	char		serverCommands[MAX_RELIABLE_COMMANDS][MAX_STRING_CHARS];

	// file transfer from server
	fileHandle_t download;
	char		downloadTempName[MAX_OSPATH];
	char		downloadName[MAX_OSPATH];
	int			downloadNumber;
	int			downloadBlock;	// block we are waiting for

	// demo information
	char		demoName[MAX_QPATH];
	qboolean	demorecording;
	qboolean	demoplaying;
	qboolean	demowaiting;	// don't record until a non-delta message is received
	qboolean	firstDemoFrameSkipped;
	fileHandle_t	demofile;

	int			timeDemoFrames;		// counter of rendered frames
	int			timeDemoStart;		// cls.realtime before first frame
	int			timeDemoBaseTime;	// each frame will be at this time + frameNum * 50

	// big stuff at end of structure so most offsets are 15 bits or less
	netchan_t	netchan;
} clientConnection_t;

extern	clientConnection_t clc;

/*
==================================================================

the clientStatic_t structure is never wiped, and is used even when
no client connection is active at all

==================================================================
*/

typedef struct {
	netadr_t	adr;
	int			start;
	int			time;
	char		info[MAX_INFO_STRING];
} ping_t;

typedef struct {
	connstate_t	state;				// connection status
	int			keyCatchers;		// bit flags

	qboolean	cddialog;			// bring up the cd needed dialog next frame

	qboolean	takingScreenshot;
	qboolean	restartPaused;

	char		servername[MAX_OSPATH];		// name of server from original connect (used by reconnect)

	// when the server clears the hunk, all of these must be restarted
	qboolean	rendererStarted;
	qboolean	cgameStarted;
	qboolean	uiStarted;
	qboolean	timescaled;

	int			framecount;
	int			frametime;			// msec since last frame

	int			realtime;			// ignores pause
	int			realFrametime;		// ignoring pause, so console always works

	int			numlocalservers;
	netadr_t	localServers[MAX_OTHER_SERVERS];

	int			numglobalservers;
	netadr_t	globalServers[MAX_GLOBAL_SERVERS];

	// update server info
	netadr_t	updateServer;
	char		updateChallenge[MAX_TOKEN_CHARS];
	char		updateInfoString[MAX_INFO_STRING];

	netadr_t	authorizeServer;

	// rendering info
	glconfig_t	glconfig;
} clientStatic_t;

extern	clientStatic_t		cls;
extern vec3_t			camera_offset;
extern qboolean		camera_reset;

extern	refexport_t		re;		// interface to refresh .dll
extern	clientGameExport_t	*cge;

//
// cvars
//
extern	cvar_t	*cl_timeout;
extern	cvar_t	*cl_debuggraph;
extern	cvar_t	*cl_timegraph;

extern	cvar_t	*cl_nodelta;
extern	cvar_t	*cl_debugMove;
extern	cvar_t	*cl_maxpackets;
extern	cvar_t	*cl_packetdup;
extern	cvar_t	*cl_showSend;
extern	cvar_t	*cl_shownet;
extern	cvar_t	*cl_timeNudge;
extern	cvar_t	*cl_showTimeDelta;
extern	cvar_t	*cl_freezeDemo;

extern	cvar_t	*cl_yawspeed;
extern	cvar_t	*cl_pitchspeed;
extern	cvar_t	*cl_run;
extern	cvar_t	*cl_anglespeedkey;

extern	cvar_t	*cl_sensitivity;
extern	cvar_t	*cl_freelook;

extern	cvar_t	*cl_mouseAccel;
extern	cvar_t	*cl_showMouseRate;

extern	cvar_t	*m_pitch;
extern	cvar_t	*m_invert_pitch;
extern	cvar_t	*m_yaw;
extern	cvar_t	*m_forward;
extern	cvar_t	*m_side;
extern	cvar_t	*m_up;
extern	cvar_t	*m_filter;

extern	cvar_t	*cl_timedemo;
extern	cvar_t	*cl_activeAction;

extern	qboolean	in_guimouse;
extern	int		msgBoxActive;

extern	int		cl_perfTris;
extern	int		cl_perfVerts;
extern	int		cl_perfTextureBytes;
extern	int		cl_perfWorldTris;
extern	int		cl_perfWorldVerts;
extern	int		cl_perfSphereLights;

//=================================================

void	CL_AddReliableCommand( const char *cmd );

void	CL_ReadDemoMessage( void );

void	CL_ClearState( void );
char	*CL_ConfigString( int index );
qshared_t	*CL_GetSharedHandle( void );
void	CL_ServerRestarted( void );
float	*get_camera_offset( qboolean *lookactive, qboolean *resetview );


//
// cl_input
//
typedef struct {
	int			down[2];		// key nums holding it down
	unsigned	downtime;		// msec timestamp
	unsigned	msec;			// msec down this frame if both a down and up happened
	qboolean	active;			// current state
	qboolean	wasPressed;		// set when down, not cleared when up
} kbutton_t;

void CL_InitInput( void );
void CL_SendCmd( void );

void CL_WritePacket( void );
void IN_CenterView (void);
void IN_MouseOn( void );
void IN_MouseOff( void );
void CL_GetMouseState( int *x, int *y, int *buttons );
void CL_SetMousePos( int x, int y );

float CL_KeyState( kbutton_t *key );
void CL_Key_ForceCommand( int key, unsigned time );

//
// cl_parse.c
//
void	CL_SystemInfoChanged( void );
void	CL_ParseServerMessage( msg_t *msg );

//====================================================================

void	CL_InitConsoleCommands( void );


//
// cl_scrn.c
//
void	SCR_Init( void );
void	SCR_UpdateScreen( void );
qboolean SCR_InUpdateScreen( void );
void	SCR_DrawScreenField( void );
void	UpdateStereoSide( stereoFrame_t stereoFrame );
void	SCR_DrawDebugGraph( void );


//
// cl_cin.c
//

void	CL_PlayCinematic_f( void );
void	CL_PlayCinematic( const char *arg, const char *s );
void	SCR_DrawCinematic( void );
void	SCR_RunCinematic( void );
void	SCR_StopCinematic( void );
void	SCR_AdjustFrom640( float *x, float *y, float *w, float *h );

//
// cl_cgame.c
//
void	CL_InitCGame( void );
void	CL_ShutdownCGame( void );
void	CL_InitCGameDLL( clientGameImport_t *import, clientGameExport_t **exports );
qboolean	CL_GetUserCmd( int cmdNumber, usercmd_t *ucmd );
qboolean	CL_GetParseEntityState( int parseEntityNumber, entityState_t *state );
void	CL_AddCgameCommand( const char *cmdName );
qboolean	CL_GetServerCommand( int serverCommandNumber );
void	CL_CM_LoadMap( const char *mapname );
void	*CL_CG_Malloc( int size );
void	CL_CG_Free( void *ptr );
qboolean	CL_GetSnapshot( int snapshotNumber, snapshot_t *snapshot );
void	CL_CGameRendering( stereoFrame_t stereo );
void	CL_SetCGameTime( void );

//
// cl_ui.c
//
void	CL_InitializeUI( void );
void	CL_ShutdownUI( void );
void	CL_BeginRegistration( void );
void	CL_EndRegistration( void );
void	UI_SetLoadingStage( int stage );
void	UI_ServerLoading( void );
void	UI_ServerLoaded( void );
void	UI_DrawConnect( void );
void	UI_UpdateMenus( void );
qboolean	UI_MenuActive( void );
qboolean	UI_ConsoleActive( void );
void	UI_OpenConsole( void );
void	UI_CloseConsole( void );
void	UI_ToggleConsole( void );
void	UI_KeyEvent( int key, unsigned int time );
void	UI_CharEvent( int ch );
void	UI_ActivateView3D( void );
qboolean	UI_MenuUp( void );
qboolean	UI_MenuPaused( void );
qboolean	UI_BindActive( void );
void		UI_MouseEvent( int dx, int dy );
qboolean	UI_TitleMenuActive( void );
void	UI_UpdateCenterPrint( const char *s, float alpha );
void	UI_UpdateLocationPrint( int x, int y, const char *s, float alpha, int width, int height );
void	UI_ClearState( void );
void	UI_Update( void );
void	UI_PushMenu( const char *name );
void	UI_ForceMenu( const char *name );
void	UI_MenuEscape( const char *name );
void	UI_ForceMenuOff( qboolean restore_cvars );
void	UI_CreateDialog( const char *title, const char *cvarname, const char *command, int width, int height, const char *labelshader, const char *okshader, const char *cancelshader );
void	UI_ResolutionChange( void );
void	UI_WidgetPrint( const char *name, const char *text );

float	UI_GetWidthScale( void );
float	UI_GetHeightScale( void );
float	UI_GetWidthOffset( void );

#endif
