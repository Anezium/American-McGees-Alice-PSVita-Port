//-----------------------------------------------------------------------------
//
// Copyright (C) 1999 by Ritual Entertainment, Inc.
// All rights reserved.
//
// DESCRIPTION:
// qcommon.h -- definitions common between client and server, but not game.or ref modules
//

#ifndef _QCOMMON_H_
#define _QCOMMON_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "cm_public.h"

//============================================================================

//
// msg.c
//
typedef struct {
	qboolean allowoverflow; // if false, do a Com_Error
	qboolean overflowed;    // set to true if the buffer size failed (with allowoverflow set)
	byte    *data;
	int      maxsize;
	int      cursize;
	int      readcount;
	int      bit; // for bitwise reads and writes
} msg_t;

void MSG_Init( msg_t *buf, byte *data, int length );
void MSG_Clear( msg_t *buf );
void MSG_WriteData( msg_t *buf, const void *data, int length );

void MSG_WriteBits( msg_t *msg, int value, int bits );

void MSG_WriteByte( msg_t *sb, int c );
void MSG_WriteShort( msg_t *sb, int c );
void MSG_WriteLong( msg_t *sb, int c );
void MSG_WriteString( msg_t *sb, const char *s );

void MSG_BeginReading( msg_t *sb );

int MSG_ReadBits( msg_t *msg, int bits );

int   MSG_ReadByte( msg_t *sb );
int   MSG_ReadShort( msg_t *sb );
int   MSG_ReadLong( msg_t *sb );
char *MSG_ReadString( msg_t *sb );
char *MSG_ReadStringLine( msg_t *sb );
void  MSG_ReadData( msg_t *sb, void *buffer, int size );

void MSG_WriteDeltaUsercmd( msg_t *msg, struct usercmd_s *from, struct usercmd_s *to );
void MSG_ReadDeltaUsercmd( msg_t *msg, struct usercmd_s *from, struct usercmd_s *to );

void MSG_WriteDeltaEntity( msg_t *msg, struct entityState_s *from, struct entityState_s *to, qboolean force );
void MSG_ReadDeltaEntity( msg_t *msg, entityState_t *from, entityState_t *to, int number );
void MSG_GetNullEntityState( entityState_t *nullState );

void MSG_WriteDeltaPlayerstate( msg_t *msg, struct playerState_s *from, struct playerState_s *to );
void MSG_ReadDeltaPlayerstate( msg_t *msg, struct playerState_s *from, struct playerState_s *to );

void MSG_WriteSounds( msg_t *msg, server_sound_t *sounds, int number_of_sounds );
void MSG_ReadSounds( msg_t *msg, server_sound_t *sounds, int *number_of_sounds );

void MSG_ReportChangeVectors_f( void );

//============================================================================

short BigShort( short l );
short LittleShort( short l );
int   LittleLong( int l );

/*
==============================================================

NET

==============================================================
*/

#define	PACKET_BACKUP	32	// number of old messages that must be kept on client and
							// server for delta comrpession and ping estimation
#define	PACKET_MASK		(PACKET_BACKUP-1)

#define	MAX_PACKET_USERCMDS		32		// max number of usercmd_t in a packet

#define	PORT_ANY			-1

#define	MAX_RELIABLE_COMMANDS	128			// max string commands buffered for restransmit

typedef enum {
	NA_BOT,
	NA_BAD, // an address lookup failed
	NA_LOOPBACK,
	NA_BROADCAST,
	NA_IP,
	NA_IPX,
	NA_BROADCAST_IPX
} netadrtype_t;

typedef enum {
	NS_CLIENT,
	NS_SERVER
} netsrc_t;

typedef struct {
	netadrtype_t type;

	byte ip[4];
	byte ipx[10];

	unsigned short port;
} netadr_t;

void NET_Init( void );
void NET_Restart( void );

void NET_SendPacket( netsrc_t sock, int length, const void *data, netadr_t to );
void NET_OutOfBandPrint( netsrc_t net_socket, netadr_t adr, const char *format, ... );

qboolean    NET_CompareAdr( netadr_t a, netadr_t b );
qboolean    NET_CompareBaseAdr( netadr_t a, netadr_t b );
qboolean    NET_IsLocalAddress( netadr_t adr );
const char *NET_AdrToString( netadr_t a );
qboolean    NET_StringToAdr( const char *s, netadr_t *a );
qboolean    NET_GetLoopPacket( netsrc_t sock, netadr_t *net_from, msg_t *net_message );
void        NET_Sleep( int msec );

// If MAX_MSGLEN is changed please change MAX_LOOPBACK also
#define	MAX_MSGLEN				49152		// max length of a message, which may
											// be fragmented into multiple packets

/*
Netchan handles packet fragmentation and out of order / duplicate suppression
*/

typedef struct {
	netsrc_t sock;

	int dropped; // between last packet and previous

	netadr_t remoteAddress;
	int      qport; // qport value to write when transmitting

	// sequencing variables
	int incomingSequence;
	int outgoingSequence;

	// incoming fragment assembly buffer
	int  fragmentSequence;
	int  fragmentLength;
	byte fragmentBuffer[MAX_MSGLEN];
} netchan_t;

void Netchan_Init( int qport );
void Netchan_Setup( netsrc_t sock, netchan_t *chan, netadr_t adr, int qport );

void     Netchan_Transmit( netchan_t *chan, int length, const byte *data );
qboolean Netchan_Process( netchan_t *chan, msg_t *msg );

/*
==============================================================

PROTOCOL

==============================================================
*/

#define	PROTOCOL_VERSION	1

#define	UPDATE_SERVER_NAME	   "updatefakk2.ritual.com"
#define MASTER_SERVER_NAME	"fakkmaster.ritual.com"
#define	AUTHORIZE_SERVER_NAME	"authorizefakk2.ritual.com"

#define	PORT_MASTER			27950
#define	PORT_UPDATE			27951
#define	PORT_AUTHORIZE		27952
#define	PORT_SERVER			27960
#define	NUM_SERVER_PORTS	4		// broadcast scan this many ports after
									// PORT_SERVER so a single machine can
									// run multiple servers


// the svc_strings[] array in cl_parse.c should mirror this
//
// server to client
//
enum svc_ops_e {
	svc_bad,
	svc_nop,
	svc_gamestate,
	svc_configstring,  // [short] [string] only in gamestate messages
	svc_baseline,      // only in gamestate messages
	svc_serverCommand, // [string] to be executed by client game module
	svc_download,      // [short] size [size bytes]
	svc_snapshot,
	svc_centerprint, // Centered on the screen
	svc_locprint     // Centered in X - Y position specified
};

//
// client to server
//
enum clc_ops_e {
	clc_bad,
	clc_nop,
	clc_move,          // [[usercmd_t]
	clc_moveNoDelta,   // [[usercmd_t]
	clc_clientCommand  // [string] message
};

/*
==============================================================

CMD

Command text buffering and command execution

==============================================================
*/

/*

Any number of commands can be added in a frame, from several different sources.
Most commands come from either keybindings or console line input, but entire text
files can be execed.

*/

void Cbuf_Init( void );

void Cbuf_AddText( const char *text );
// Adds command text at the end of the buffer, does NOT add a final \n

void Cbuf_ExecuteText( int exec_when, const char *text );
// this can be used in place of either Cbuf_AddText or Cbuf_InsertText

void Cbuf_Execute( int msec );
// Pulls off \n terminated lines of text from the command buffer and sends
// them through Cmd_ExecuteString.  Stops when the buffer is empty.
// Normally called once per frame, but may be explicitly invoked.
// Do not call inside a command function, or current args will be destroyed.

//===========================================================================

/*

Command execution takes a null terminated string, breaks it into tokens,
then searches for a command or variable that matches the first token.

*/

typedef void ( *xcommand_t )( void );

void Cmd_Init( void );

void Cmd_AddCommand( const char *cmd_name, xcommand_t function );

void Cmd_RemoveCommand( const char *cmd_name );

char *Cmd_CompleteCommandByNumber( const char *partial, int number );
// attempts to match a partial command for automatic command line completion
// returns NULL if nothing fits

int   Cmd_Argc( void );
char *Cmd_Argv( int arg );
char *Cmd_Args( void );
// The functions that execute commands get their parameters with these
// functions. Cmd_Argv () will return an empty string, not a NULL
// if arg > argc, so string operations are allways safe.

void Cmd_TokenizeString( const char *text );
// Takes a null terminated string.  Does not need to be /n terminated.
// breaks the string up into arg tokens.

void Cmd_ExecuteString( const char *text );
// Parses a single line of text into arguments and tries to execute it
// as if it was typed at the console

// write out the aliases
void Cmd_WriteAliases( fileHandle_t f );

void Cmd_Alias( const char *s, const char *cmd );

/*
==============================================================

CVAR

==============================================================
*/

/*

cvar_t variables are used to hold scalar or string variables that can be changed
or displayed at the console or prog code as well as accessed directly
in C code.

The user can access cvars from the console in three ways:
r_draworder			prints the current value
r_draworder 0		sets the current value to 0
set r_draworder 0	as above, but creates the cvar if not present

Cvars are restricted from having the same names as commands to keep this
interface from being ambiguous.

The are also occasionally used to communicated information between different
modules of the program.

*/
cvar_t *Cvar_FindVar( const char *var_name );
// tries to find the variable, doesn't create it if it doesn't exist
// used for the user interface.  Returns NULL for no error

cvar_t *Cvar_Get( const char *var_name, const char *value, int flags );
// creates the variable if it doesn't exist, or returns the existing one
// if it exists, the value will not be changed, but flags will be ORed in
// that allows variables to be unarchived without needing bitflags
// if value is "", the value will not override a previously set value.

cvar_t *Cvar_Set2( const char *var_name, const char *value, qboolean force );
// will create the variable with no flags if it doesn't exist, will not force set the value if latched

void Cvar_Set( const char *var_name, const char *value );
// will create the variable with no flags if it doesn't exist

void Cvar_SetValue( const char *var_name, float value );
// expands value to a string and calls Cvar_Set

float Cvar_VariableValue( const char *var_name );
int   Cvar_VariableIntegerValue( const char *var_name );
// returns 0 if not defined or non numeric

char *Cvar_VariableString( const char *var_name );

char *Cvar_CompleteVariableByNumber( const char *partial, int number );
// attempts to match a partial variable name for command line completion
// returns NULL if nothing fits

void Cvar_Reset( const char *var_name );

void Cvar_SetCheatState( void );
// reset all testing vars to a safe value

qboolean Cvar_Command( void );
// called by Cmd_ExecuteString when Cmd_Argv(0) doesn't match a known
// command.  Returns true if the command was a variable reference that
// was handled. (print or change)

void Cvar_WriteVariables( fileHandle_t f );

void Cvar_Init( void );

char *Cvar_InfoString( int bit );
// returns an info string containing all the cvars that have the given bit set
// in their flags ( CVAR_USERINFO, CVAR_SERVERINFO, CVAR_SYSTEMINFO, etc )

extern int cvar_modifiedFlags;
// whenever a cvar is modifed, its flags will be OR'd into this, so
// a single check can determine if any CVAR_USERINFO, CVAR_SERVERINFO,
// etc, variables have been modified since the last check.  The bit
// can then be cleared to allow another change detection.

/*
==============================================================

FILESYSTEM

No stdio calls should be used by any part of the game, because
we need to deal with all sorts of directory and seperator char
issues.
==============================================================
*/

void FS_InitFilesystem( void );
void FS_Shutdown( void );
void FS_Restart( void );

qboolean FS_Initialized( void );
char    *FS_Gamedir( void );
void     FS_CreatePath( const char *OSPath );

char **FS_ListFiles( const char *directory, const char *extension, int *numfiles );
// directory should not have either a leading or trailing /
// if extension is "/", only subdirectories will be returned
// the returned files will not include any directories or /

void FS_FreeFileList( char **list );

fileHandle_t FS_FOpenFileWrite( const char *qpath );
// will properly create any needed paths and deal with seperater character issues
fileHandle_t FS_FOpenFileAppend( const char *qpath );

fileHandle_t FS_FOpenTextFileWrite( const char *qpath );

int FS_FOpenFileRead( const char *qpath, fileHandle_t *file, qboolean uniqueFILE, qboolean quiet );
// if uniqueFILE is true, then a new FILE will be fopened even if the file
// is found in an already open pak file.  If uniqueFILE is false, you must call
// FS_FCloseFile instead of fclose, otherwise the pak FILE would be improperly closed
// It is generally safe to always set uniqueFILE to true, because the majority of
// file IO goes through FS_ReadFile, which Does The Right Thing already.

int FS_FileIsInPAK( const char *filename );
// returns 1 if a file is in the PAK file, otherwise -1
#ifdef ALICE_VITA
int FS_VitaPackedFileSize( const char *filename );
qboolean FS_VitaPacked( fileHandle_t file );
void FS_VitaLateData( const char *map );
byte *FS_VitaTakeLateData( const char *path, int *length );
#endif

int FS_Write( const void *buffer, int len, fileHandle_t f );

int FS_Read( void *buffer, int len, fileHandle_t f );
// properly handles partial reads and reads from other dlls

void FS_FCloseFile( fileHandle_t f );
// note: you can't just fclose from another DLL, due to MS libc issues

char *FS_PrepFileWrite( const char *filename );
int   FS_ReadFile( const char *qpath, void **buffer );
int   FS_ReadFileEx( const char *qpath, void **buffer, qboolean quiet );

void FS_ForceFlush( fileHandle_t f );
// forces flush on files we're writing to.

void FS_FreeFile( void *buffer );
// frees the memory returned by FS_ReadFile

void FS_WriteFile( const char *qpath, const void *buffer, int size );
// writes a complete file, creating any subdirectories needed

void FS_WriteTextFile( const char *qpath, const void *buffer, int size );
// writes a complete file, creating any subdirectories needed

int FS_FTell( fileHandle_t f );
// where are we?

void FS_Printf( fileHandle_t f, const char *fmt, ... );
// like fprintf

int FS_Seek( fileHandle_t f, long offset, int origin );
// seek on a file (doesn't seek backwards on zip files!!!!!!!!)

const char *FS_PureServerString( void );
// Returns a space separated string containing the checksums of all loaded pk3 files.
// Servers with sv_pure set will get this string and pass it to clients.

void FS_SetPureServerString( const char *paks );
void FS_FileTime( const char *filename, char *date, char *size );
// returns positive if src is newer than dest
// returns 0 if they are the same
// returns negative if dest is newer than src
int  FS_FileNewer( const char *src, const char *dest );
void FS_DeleteFile( const char *filename );
void FS_CopyGameFile( const char *fromPath, const char *toPath );

int FS_FreeDiskSpaceKB( void );

/*
==============================================================

MISC

==============================================================
*/

// returnbed by Sys_GetProcessorId
#define CPUID_GENERIC			0			// any unrecognized processor

#define CPUID_AXP				0x10

#define CPUID_INTEL_UNSUPPORTED	0x20			// Intel 386/486
#define CPUID_INTEL_PENTIUM		0x21			// Intel Pentium or PPro
#define CPUID_INTEL_MMX			0x22			// Intel Pentium/MMX or P2/MMX
#define CPUID_INTEL_KATMAI		0x23			// Intel Katmai

#define CPUID_AMD_3DNOW			0x30			// AMD K6 3DNOW!

#define	MAXPRINTMSG	4096

char *CopyString( const char *in );
void  Info_Print( const char *s );

void     Com_BeginRedirect( char *buffer, int buffersize, void ( *flush )( char * ) );
void     Com_EndRedirect( void );
void     Com_Printf( const char *fmt, ... );
void     Com_DPrintf( const char *fmt, ... );
void     Com_DebugPrintf( const char *fmt, ... );
void     Com_Quit_f( void );
int      Com_Milliseconds( void ); // will be journaled properly
unsigned Com_BlockChecksum( void *buffer, int length );
int      Com_Filter( char *filter, char *name, int casesensitive );

void Com_StartupVariable( const char *match );

const char *Com_GetMyGamesPath( void );
void        Com_OpenAlice2URL( void );
void        Com_WidgetPrintf( const char *widgetName, const char *fmt, ... );

extern cvar_t *paused;
extern cvar_t *fps;
#define TARGET_FRAMERATE 18

// current frame rate
extern float   currentfps;

extern cvar_t *developer;

extern cvar_t *com_dedicated;
extern cvar_t *com_speeds;
extern cvar_t *com_timescale;
extern cvar_t *com_sv_running;
extern cvar_t *com_cl_running;
extern cvar_t *com_viewlog; // 0 = hidden, 1 = visible, 2 = minimized
extern cvar_t *com_version;
extern cvar_t *com_journal;

// com_speeds times
extern int time_game;
extern int time_frontend;
extern int time_backend; // renderer backend time

extern int com_frameTime;

extern qboolean com_errorEntered;

extern fileHandle_t com_journalDataFile;

extern int com_launchAlice2;
extern int server_loading;
extern int savegame_result;

typedef enum {
	TAG_FREE,
	TAG_GENERAL,
	TAG_BOTLIB,
	TAG_RENDERER,
	TAG_GAME,
	TAG_CGAME,
	TAG_CLIENT,
	TAG_TIKI,
	TAG_STRINGS_AND_COMMANDS,
	TAG_SOUND,
	TAG_STATIC,
	TAG_STATIC_RENDERER,
	TAG_TEMP,
	TAG_NUM_TOTAL_TAGS // Don't use this tag, it's to get the size of all of them
} memtag_t;

void  Z_Free( void *ptr );
void *Z_Malloc( int size );             // returns 0 filled memory
void *Z_TagMalloc( int size, int tag ); // NOT 0 filled memory
void  Z_FreeTags( int tag );
void  Z_InitMemory( void );
void  Z_Shutdown( void );

void  Hunk_Clear( void );
void  Hunk_SetMark( void );
void *Hunk_Alloc( int size );
void  Hunk_ClearTempMemory( void );
void *Hunk_AllocateTempMemory( int size );
void  Hunk_FreeTempMemory( void *buf );

void Com_TouchMemory( void );

// commandLine should not include the executable name (argv[0])
void        Com_Init( char *commandLine );
void        Com_Frame( void );
const char *Com_GetArchiveFileName( const char *filename, const char *extension );
void        Com_WipeSavegame( const char *savename );
void        Com_Pause_f( void );

#define SAVEGAME_DIRECTORY "save"
#define SAVEGAME_SERVER_EXTENSION "ssv"
#define SAVEGAME_GAME_EXTENSION "sav"
#define SAVEGAME_PERSISTANT_EXTENSION "spv"
#define SAVEGAME_IMAGE_EXTENSION "tga"

/*
==============================================================

CLIENT / SERVER SYSTEMS

==============================================================
*/

//
// client interface
//
void CL_InitKeyCommands( void );
// the keyboard binding interface must be setup before execing
// config files, but the rest of client startup will happen later

void     CL_Init( void );
void     CL_Disconnect( void );
void     CL_Shutdown( void );
void     CL_Frame( int msec );
qboolean CL_GameCommand( void );
void     CL_KeyEvent( int key, qboolean down, unsigned time );

void CL_CharEvent( int key );
// char events are for field typing, not game control

void CL_MouseEvent( int dx, int dy, int time );

void CL_JoystickEvent( int axis, int value, int time );

void CL_PacketEvent( netadr_t from, msg_t *msg );
void CL_UpdateLoadingScreen( void );
#ifdef ALICE_VITA
void CL_SyncRenderer( void );
#endif

void UI_PrintConsole( const char *text );

void CL_MapLoading( qboolean flush );
// do a screen update before starting to load a map
// when the server is going to load a new map, the entire hunk
// will be cleared, so the client must shutdown cgame, ui, and
// the renderer

void CL_ForwardCommandToServer( void );
// adds the current command line as a clc_clientCommand to the client message.
// things like godmode, noclip, etc, are commands directed to the server,
// so when they are typed in at the console, they will need to be forwarded.

void CL_CDDialog( void );
// bring up the "need a cd to play" dialog

void CL_FlushMemory( void );

void CL_StartHunkUsers( void );

void        Key_ClearStates( void );
void        SCR_StopCinematic( void );
qshared_t  *CL_GetSharedHandle( void );
void        UI_SetLoadingStage( int stage );
qboolean    UI_MenuUp( void );
qboolean    UI_BindActive( void );
void        UI_SetControllerMenus( qboolean controller );
void        UI_PushMenu( const char *name );
void        UI_WidgetPrint( const char *name, const char *text );

// used when the server disconnects abnormally
void CL_AbnormalDisconnect( void );

void Key_WriteBindings( fileHandle_t f );
// for writing the config files

//void S_ClearSoundBuffer( void );
// call before filesystem access

void SCR_DebugGraph( float value, int color ); // FIXME: move logging to common?


//
// server interface
//
void     SV_Init( void );
void     SV_Shutdown( char *finalmsg );
void     SV_Frame( int msec );
void     SV_PacketEvent( netadr_t from, msg_t *msg );
qboolean SV_GameCommand( void );


/*
==============================================================

NON-PORTABLE SYSTEM SERVICES

==============================================================
*/

typedef enum {
	AXIS_SIDE,
	AXIS_FORWARD,
	AXIS_UP,
	AXIS_ROLL,
	AXIS_YAW,
	AXIS_PITCH,
	MAX_JOYSTICK_AXIS
} joystickAxis_t;

typedef enum {
	SE_NONE = 0,      // evTime is still valid
	SE_KEY,           // evValue is a key code, evValue2 is the down flag
	SE_CHAR,          // evValue is an ascii char
	SE_MOUSE,         // evValue and evValue2 are reletive signed x / y moves
	SE_JOYSTICK_AXIS, // evValue is an axis number and evValue2 is the current state (-127 to 127)
	SE_CONSOLE,       // evPtr is a char*
	SE_PACKET         // evPtr is a netadr_t followed by data bytes to evPtrLength
} sysEventType_t;

typedef struct {
	int            evTime;
	sysEventType_t evType;
	int            evValue, evValue2;
	int            evPtrLength; // bytes of data pointed to by evPtr, for journaling
	void          *evPtr;       // this must be manually freed if not NULL
} sysEvent_t;

sysEvent_t Sys_GetEvent( void );

void Sys_Init( void );

void  Sys_UnloadGame( void );
void *Sys_GetGameAPI( void *parms );

void  Sys_UnloadCGame( void );
void *Sys_GetCGameAPI( void );

char *Sys_GetCurrentUser( void );

void Sys_Error( const char *error, ... );
void Sys_Quit( void );

char *Sys_GetWholeClipboard( void );
void  Sys_SetClipboard( const char *text );

void Sys_Print( const char *msg );
void Sys_DebugPrint( const char *msg );

// Sys_Milliseconds should only be used for profiling purposes,
// any game related timing information should come from event timestamps
int Sys_Milliseconds( void );

void Sys_Sleep( int msec );
void IN_Frame( void );

int Sys_GetProcessorId( void );

void Sys_BeginStreamedFile( fileHandle_t f, int readahead );
void Sys_EndStreamedFile( fileHandle_t f );
int  Sys_StreamedRead( void *buffer, int size, int count, fileHandle_t f );

void Sys_ShowConsole( int level, qboolean quitOnClose );
void Sys_SetErrorText( const char *text );

void Sys_SaveMemoryFile( const char *name, const void *buffer, int length );
void Sys_SaveConfigFile( const void *buffer, int length );
void Sys_UnlockAchievement( int achievement );
void Sys_ShellOpen( const char *file, const char *parameters );

void Sys_SendPacket( int length, const void *data, netadr_t to );

qboolean Sys_StringToAdr( const char *s, netadr_t *a );
//Does NOT parse port numbers, only base addresses.

qboolean Sys_IsLANAddress( netadr_t adr );

void  Sys_Mkdir( const char *path );
char *Sys_Cwd( void );
char *Sys_DefaultCDPath( void );
char *Sys_DefaultBasePath( void );

char **Sys_ListFiles( const char *directory, const char *extension, int *numfiles );
void   Sys_FreeFileList( char **list );

void Sys_BeginProfiling( void );

qboolean SaveRegistryInfo( qboolean user, const char *pszName, void *pvBuf, unsigned long lSize );
qboolean LoadRegistryInfo( qboolean user, const char *pszName, void *pvBuf, unsigned long *plSize );

#define	MAX_VALID_RESOLUTIONS	1024
#define	MAX_VALID_FREQUENCIES	64

typedef struct {
	int width;
	int height;
} resolution_t;

extern resolution_t g_ValidResolutions[MAX_VALID_RESOLUTIONS];
extern int          g_NumValidRes;
extern int          g_ValidFrequencies[MAX_VALID_FREQUENCIES];
extern int          g_NumValidFreq;

extern int  g_eLanguage;
const char *Loc_GetLanguagePak( void );
const char *Loc_GetLanguageDir( void );
const char *Loc_GetLanguageName( void );
qboolean    Loc_SetLanguage( const char *name );
void        Loc_Init( void );
#ifdef ALICE_VITA
int         Vita_GetSystemLanguage( void );
qboolean    FS_FileInLanguagePak( const char *filename );
void        Com_WriteConfiguration( void );
void        Loc_ScanPacks( const char *basepath );
qboolean    Loc_InstallBundledPacks( const char *basepath );
int         Loc_GetPackCount( void );
const char *Loc_GetPackFilename( int index );
const char *Loc_GetPackLabel( int index );
qboolean    Loc_ApplyVitaLanguage( const char *choice, int sysLang );
int         Loc_GetTextEncoding( void );
const char *Loc_GetActivePackFilename( void );
const char *Loc_GetAutoLabel( void );
const char *Loc_GetRestartNotice( void );
qboolean    Loc_PreviewChoiceChanged( const char *choice, int sysLang );
#endif

unsigned short CRC_Block( byte *start, int count );

float get_lip_length( const char *name );
byte *get_lip_amplitudes( const char *name, int *number_of_amplitudes );

int  GetIntroStage( void );
void SetIntroStage( int stage );

#ifdef __cplusplus
}
#endif

#endif // _QCOMMON_H_
