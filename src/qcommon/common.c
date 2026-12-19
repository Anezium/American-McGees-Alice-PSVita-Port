// common.c -- misc functions used in client and server

#ifndef ALICE_VITA
#include <windows.h>
#include <shlobj.h>
#endif

#include "q_shared.h"
#include "qcommon.h"
#include <setjmp.h>

#ifdef ALICE_VITA
extern int Vita_FrameLimit( int fps, int fallback );
#endif

jmp_buf abortframe;		// an ERR_DROP occured, exit the entire frame

static fileHandle_t logfile;
fileHandle_t	com_journalFile;			// events are written here
fileHandle_t	com_journalDataFile;		// config files are written here

cvar_t	*com_viewlog;
cvar_t	*com_speeds;
cvar_t	*developer;
cvar_t	*com_dedicated;
cvar_t	*com_timescale;
cvar_t	*com_fixedtime;
cvar_t	*com_dropsim;		// 0.0 to 1.0, simulated packet drops
cvar_t	*com_journal;
cvar_t	*com_maxfps;
cvar_t	*com_timedemo;
cvar_t	*com_sv_running;
cvar_t	*com_cl_running;
cvar_t	*com_logfile;		// 1 = buffer log, 2 = flush after each print
cvar_t	*com_showtrace;
cvar_t	*com_version;
cvar_t	*com_shortversion;
cvar_t	*com_buildScript;	// for automated data building scripts
cvar_t	*com_introPlayed;
cvar_t	*paused;
cvar_t	*deathmatch;
cvar_t	*config;
cvar_t	*language;
cvar_t	*fps;
cvar_t	*s_Alice2URL;

double	fpstimes[16] = { 0.01 };
int		com_launchAlice2 = 0;
int		fpsindex;
double	fpstotal;
double	fpslasttime;
float	currentfps;

// com_speeds times
int		time_game;
int		time_frontend;		// renderer frontend time
int		time_backend;		// renderer backend time

int			com_frameTime;
int			com_frameMsec;
int			com_frameNumber;

qboolean	com_errorEntered;
qboolean	com_fullyInitialized;

char	com_errorMessage[MAXPRINTMSG];

extern cvar_t	*cl_avidemo;

//============================================================================

static char	*rd_buffer;
static int	rd_buffersize;
static void	(*rd_flush)( char *buffer );

void Com_BeginRedirect (char *buffer, int buffersize, void (*flush)( char *) )
{
	if (!buffer || !buffersize || !flush)
		return;
	rd_buffer = buffer;
	rd_buffersize = buffersize;
	rd_flush = flush;

	*rd_buffer = 0;
}

void Com_EndRedirect (void)
{
	if ( rd_flush ) {
		rd_flush(rd_buffer);
	}

	rd_buffer = NULL;
	rd_buffersize = 0;
	rd_flush = NULL;
}

/*
=============
Com_Printf

Both client and server can use this, and it will output
to the apropriate place.

A raw string should NEVER be passed as fmt, because of "%f" type crashers.
=============
*/
void Com_Printf( const char *fmt, ... ) {
	va_list		argptr;
	char		msg[MAXPRINTMSG];
	char		*s;
	static qboolean	opening_qconsole = qfalse;

	va_start (argptr,fmt);
	_vsnprintf (msg,sizeof(msg)-1,fmt,argptr);
	va_end (argptr);
	msg[sizeof(msg)-1] = 0;

	if ( rd_buffer ) {
		if ((strlen (msg) + strlen(rd_buffer)) > (rd_buffersize - 1)) {
			rd_flush(rd_buffer);
			*rd_buffer = 0;
		}
		strcat (rd_buffer, msg);
		return;
	}

	// echo to console if we're not a dedicated server
	if ( com_dedicated && !com_dedicated->integer ) {
		UI_PrintConsole( msg );
	}

	s = ( msg[0] == 7 ) ? msg + 1 : msg;

	// echo to dedicated console and early console
	Sys_Print( s );

	// logfile
	if ( com_logfile && com_logfile->integer ) {
		if ( !logfile && !opening_qconsole ) {
			struct tm *newtime;
			time_t aclock;

			opening_qconsole = qtrue;

			time( &aclock );
			newtime = localtime( &aclock );

			logfile = FS_FOpenTextFileWrite( "qconsole.log" );
			if ( logfile ) {
				Com_Printf( "logfile opened on %s\n", asctime( newtime ) );
				if ( com_logfile->integer > 1 ) {
					// force it to not buffer so we get valid
					// data even if we are crashing
					FS_ForceFlush(logfile);
				}
			} else {
				Cvar_Set( "logfile", "0" );
			}

			opening_qconsole = qfalse;
		}
		if ( logfile && FS_Initialized()) {
			FS_Write(s, strlen(s), logfile);
		}
	}
}

void Com_WidgetPrintf( const char *widgetName, const char *fmt, ... ) {
	va_list		argptr;
	char		msg[MAXPRINTMSG];

	va_start (argptr,fmt);
	_vsnprintf (msg,sizeof(msg)-1,fmt,argptr);
	va_end (argptr);
	msg[sizeof(msg)-1] = 0;

	if ( com_dedicated && !com_dedicated->integer ) {
		UI_WidgetPrint( widgetName, msg );
	}
}

/*
================
Com_DPrintf

A Com_Printf that only shows up if the "developer" cvar is set
================
*/
void Com_DPrintf( const char *fmt, ...) {
	va_list		argptr;
	char		msg[MAXPRINTMSG];

	if ( !developer || !developer->integer ) {
		return;			// don't confuse non-developers with techie stuff...
	}

	va_start (argptr,fmt);
	_vsnprintf (msg,sizeof(msg)-1,fmt,argptr);
	va_end (argptr);
	msg[sizeof(msg)-1] = 0;

	Com_Printf ("%s", msg);
}

void Com_DebugPrintf( const char *fmt, ...) {
	va_list		argptr;
	char		msg[MAXPRINTMSG];

	if ( !developer || !developer->integer ) {
		return;			// don't confuse non-developers with techie stuff...
	}

	va_start (argptr,fmt);
	_vsnprintf (msg,sizeof(msg)-1,fmt,argptr);
	va_end (argptr);
	msg[sizeof(msg)-1] = 0;

	Sys_DebugPrint( msg );
}

void Com_OpenAlice2URL( void ) {
	FILE	*f;
	int		len;

	len = strlen( s_Alice2URL->string );
	if ( len < 4 || Q_stricmp( s_Alice2URL->string + len - 4, ".exe" ) || s_Alice2URL->string[0] == '\\' || s_Alice2URL->string[0] == '/' ) {
		return;
	}

	f = fopen( s_Alice2URL->string, "rb" );
	if ( !f ) {
		return;
	}

	fclose( f );
	Sys_ShellOpen( s_Alice2URL->string, NULL );
}

void Com_LaunchAlice2_f( void ) {
	com_launchAlice2 = !com_launchAlice2;
	if ( com_launchAlice2 ) {
		Com_Printf( "Launch Alice2 On \n" );
	} else {
		Com_Printf( "Launch Alice2 Off \n" );
	}
}

/*
============================================================================

COMMAND LINE FUNCTIONS

+ characters seperate the commandLine string into multiple console
command lines.

All of these are valid:

quake3 +set test blah +map test
quake3 set test blah+map test
quake3 set test blah + map test

============================================================================
*/

#define	MAX_CONSOLE_LINES	32
int		com_numConsoleLines;
char	*com_consoleLines[MAX_CONSOLE_LINES];

/*
==================
Com_ParseCommandLine

Break it up into multiple console lines
==================
*/
void Com_ParseCommandLine( char *commandLine ) {
    com_consoleLines[0] = commandLine;
    com_numConsoleLines = 1;

    while ( *commandLine ) {
        // look for a + seperating character
        // if commandLine came from a file, we might have real line seperators
        if ( *commandLine == '+' || *commandLine == '\n' ) {
            if ( com_numConsoleLines == MAX_CONSOLE_LINES ) {
                return;
            }
            com_consoleLines[com_numConsoleLines] = commandLine + 1;
            com_numConsoleLines++;
            *commandLine = 0;
        }
        commandLine++;
    }
}

/*
===================
Com_SafeMode

Check for "safe" on the command line, which will
skip loading of q3config.cfg
===================
*/
qboolean Com_SafeMode( void ) {
	int		i;

	for ( i = 0 ; i < com_numConsoleLines ; i++ ) {
		Cmd_TokenizeString( com_consoleLines[i] );
		if ( !Q_stricmp( Cmd_Argv(0), "safe" )
			|| !Q_stricmp( Cmd_Argv(0), "cvar_restart" ) ) {
			com_consoleLines[i][0] = 0;
			return qtrue;
		}
	}
	return qfalse;
}


/*
===============
Com_StartupVariable

Searches for command line parameters that are set commands.
If match is not NULL, only that cvar will be looked for.
That is necessary because cddir and basedir need to be set
before the filesystem is started, but all other sets shouls
be after execing the config and default.
===============
*/
void Com_StartupVariable( const char *match ) {
	int		i;
	char	*s;
	cvar_t	*cv;

	for (i=0 ; i < com_numConsoleLines ; i++) {
		Cmd_TokenizeString( com_consoleLines[i] );
		if ( strcmp( Cmd_Argv(0), "set" ) ) {
			continue;
		}

		s = Cmd_Argv(1);
		if ( !match || !strcmp( s, match ) ) {
			Cvar_Set( s, Cmd_Argv(2) );
			cv = Cvar_Get( s, "", 0 );
			cv->flags |= CVAR_USER_CREATED;
//			com_consoleLines[i] = 0;
		}
	}
}


/*
=================
Com_AddStartupCommands

Adds command line parameters as script statements
Commands are seperated by + signs

Returns qtrue if any late commands were added, which
will keep the demoloop from immediately starting
=================
*/
qboolean Com_AddStartupCommands( void ) {
	int		i;
	qboolean	added;

	added = qfalse;
	// quote every token, so args with semicolons can work
	for (i=0 ; i < com_numConsoleLines ; i++) {
		if ( !com_consoleLines[i] || !com_consoleLines[i][0] ) {
			continue;
		}

		// set commands won't override menu startup
		if ( Q_stricmpn( com_consoleLines[i], "set", 3 ) ) {
			added = qtrue;
		}
		Cbuf_AddText( com_consoleLines[i] );
		Cbuf_AddText( "\n" );
	}

	return added;
}


//============================================================================

char *CopyString( const char *in ) {
	char	*out;

	out = Z_TagMalloc (strlen(in)+1, TAG_STRINGS_AND_COMMANDS);
	strcpy (out, in);
	return out;
}

void Info_Print( const char *s ) {
	char	key[MAX_INFO_STRING];
	char	value[MAX_INFO_STRING];
	char	*o;
	int		l;

	if (*s == '\\')
		s++;
	while (*s)
	{
		o = key;
		while (*s && *s != '\\')
			*o++ = *s++;

		l = o - key;
		if (l < 20)
		{
			Com_Memset (o, ' ', 20-l);
			key[20] = 0;
		}
		else
			*o = 0;
		Com_Printf ("%s", key);

		if (!*s)
		{
			Com_Printf ("MISSING VALUE\n");
			return;
		}

		o = value;
		s++;
		while (*s && *s != '\\')
			*o++ = *s++;
		*o = 0;

		if (*s)
			s++;
		Com_Printf ("%s\n", value);
	}
}

/*
============
Com_StringContains
============
*/
char *Com_StringContains(char *str1, char *str2, int casesensitive) {
	int len, i, j;

	len = strlen(str1) - strlen(str2);
	for (i = 0; i <= len; i++, str1++) {
		for (j = 0; str2[j]; j++) {
			if (casesensitive) {
				if (str1[j] != str2[j]) {
					break;
				}
			}
			else {
				if (toupper(str1[j]) != toupper(str2[j])) {
					break;
				}
			}
		}
		if (!str2[j]) {
			return str1;
		}
	}
	return NULL;
}

/*
============
Com_Filter
============
*/
int Com_Filter(char *filter, char *name, int casesensitive)
{
	char buf[MAX_TOKEN_CHARS];
	char *ptr;
	int i;

	while(*filter) {
		if (*filter == '*') {
			filter++;
			for (i = 0; *filter; i++) {
				if (*filter == '*' || *filter == '?') break;
				buf[i] = *filter;
				filter++;
			}
			buf[i] = '\0';
			if (strlen(buf)) {
				ptr = Com_StringContains(name, buf, casesensitive);
				if (!ptr) return qfalse;
				name = ptr + strlen(buf);
			}
		}
		else if (*filter == '?') {
			filter++;
			name++;
		}
		else {
			if (casesensitive) {
				if (*filter != *name) return qfalse;
			}
			else {
				if (toupper(*filter) != toupper(*name)) return qfalse;
			}
			filter++;
			name++;
		}
	}
	return qtrue;
}

/*
=================
Com_InitJournaling
=================
*/
void Com_InitJournaling( void ) {
	Com_StartupVariable( "journal" );
	com_journal = Cvar_Get ("journal", "0", CVAR_INIT);
	if ( !com_journal->integer ) {
		return;
	}

	if ( com_journal->integer == 1 ) {
		Com_Printf( "Journaling events\n");
		com_journalFile = FS_FOpenFileWrite( "journal.dat" );
		com_journalDataFile = FS_FOpenFileWrite( "journaldata.dat" );
	} else if ( com_journal->integer == 2 ) {
		Com_Printf( "Replaying journaled events\n");
		FS_FOpenFileRead( "journal.dat", &com_journalFile, qtrue, qfalse );
		FS_FOpenFileRead( "journaldata.dat", &com_journalDataFile, qtrue, qfalse );
	}

	if ( !com_journalFile || !com_journalDataFile ) {
		Cvar_Set( "com_journal", "0" );
		com_journalFile = 0;
		com_journalDataFile = 0;
		Com_Printf( "Couldn't open journal files\n" );
	}
}

#define	MAX_PUSHED_EVENTS	            64
int com_pushedEventsHead = 0;
int com_pushedEventsTail = 0;
sysEvent_t	com_pushedEvents[MAX_PUSHED_EVENTS];

/*
=================
Com_PushEvent
=================
*/
void Com_PushEvent( sysEvent_t *event ) {
	sysEvent_t		*ev;
	static int printedWarning = 0;

	ev = &com_pushedEvents[ com_pushedEventsHead & (MAX_PUSHED_EVENTS-1) ];

	if ( com_pushedEventsHead - com_pushedEventsTail >= MAX_PUSHED_EVENTS ) {

		// don't print the warning constantly, or it can give time for more...
		if ( !printedWarning ) {
			printedWarning = qtrue;
			Com_Printf( "WARNING: Com_PushEvent overflow\n" );
		}

		if ( ev->evPtr ) {
			Z_Free( ev->evPtr );
		}
		com_pushedEventsTail++;
	} else {
		printedWarning = qfalse;
	}

	*ev = *event;
	com_pushedEventsHead++;
}

/*
=================
Com_RunAndTimeServerPacket
=================
*/
void Com_RunAndTimeServerPacket( netadr_t *evFrom, msg_t *buf ) {
	int		t1, t2, msec;

	t1 = 0;

	if ( com_speeds->integer ) {
		t1 = Sys_Milliseconds ();
	}

	SV_PacketEvent( *evFrom, buf );

	if ( com_speeds->integer ) {
		t2 = Sys_Milliseconds ();
		msec = t2 - t1;
		if ( com_speeds->integer == 3 ) {
			Com_Printf( "SV_PacketEvent time: %i\n", msec );
		}
	}
}

/*
=================
Com_Crash_f

A way to force a bus error for development reasons
=================
*/
static void Com_Crash_f( void ) {
	* ( int * ) 0 = 0x12345678;
}

void Com_Pause_f( void ) {
	if ( paused->integer ) {
		Cvar_Set( "paused", "0" );
	} else if ( !deathmatch->integer && com_sv_running->integer && !server_loading ) {
		Cvar_Set( "paused", "1" );
	}
}

void Com_ExecuteConfig( void ) {
	char	configname[ 128 ];

	strncpy( configname, config->string, sizeof( configname ) );
	if ( !Com_SafeMode() ) {
		Cbuf_AddText( va( "exec %s\n", configname ) );
	}
	Com_Printf( "Config: %s \n", configname );
	Cbuf_Execute( 0 );
	cvar_modifiedFlags &= ~CVAR_ARCHIVE;
}

//==================================================================

static qboolean Com_WriteConfigToFileChecked( const char *filename ) {
	fileHandle_t	f;

	f = FS_FOpenFileWrite( filename );
	if ( !f ) {
		Com_Printf ("Couldn't write %s.\n", filename );
		return qfalse;
	}

	FS_Printf (f, "// generated by quake, do not modify\n");
	FS_Printf (f, "//\n");
	FS_Printf (f, "// Key Bindings\n");
	FS_Printf (f, "//\n");
	Key_WriteBindings (f);
	FS_Printf (f, "//\n");
	FS_Printf (f, "// Cvars\n");
	FS_Printf (f, "//\n");
	Cvar_WriteVariables (f);
	FS_Printf (f, "//\n");
	FS_Printf (f, "// Aliases\n");
	FS_Printf (f, "//\n");
	Cmd_WriteAliases (f);
	FS_FCloseFile( f );
	return qtrue;
}

void Com_WriteConfigToFile( const char *filename ) {
	Com_WriteConfigToFileChecked( filename );
}


/*
===============
Com_WriteConfiguration

Writes key bindings and archived cvars to config file if modified
===============
*/
void Com_WriteConfiguration( void ) {
	// if we are quiting without fully initializing, make sure
	// we don't write out anything
	if ( !com_fullyInitialized ) {
		return;
	}

	if ( !(cvar_modifiedFlags & CVAR_ARCHIVE ) ) {
		return;
	}

	if ( config->string[0] ) {
		if ( !Com_WriteConfigToFileChecked( config->string ) ) {
			return;
		}
	}
	cvar_modifiedFlags &= ~CVAR_ARCHIVE;
}


/*
===============
Com_WriteConfig_f

Write the config file to a specific name
===============
*/
void Com_WriteConfig_f( void ) {
	char	filename[MAX_QPATH];

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "Usage: writeconfig <filename>\n" );
		return;
	}

	Q_strncpyz( filename, Cmd_Argv(1), sizeof( filename ) );
	COM_DefaultExtension( filename, sizeof( filename ), ".cfg" );
	if ( strlen( filename ) < 4 || Q_stricmp( filename + strlen( filename ) - 4, ".cfg" ) ) {
		Com_Printf( "writeconfig: only .cfg files can be written\n" );
		return;
	}
	Com_Printf( "Writing %s.\n", filename );
	Com_WriteConfigToFile( filename );
}

/*
================
Com_ModifyMsec
================
*/
int Com_ModifyMsec( int msec ) {
	int		clampTime;
	static float	timescaleResidual;

	//
	// modify time for debugging values
	//
	if ( com_fixedtime->integer ) {
		msec = com_fixedtime->integer;
	} else if ( com_timescale->value ) {
		timescaleResidual += msec * com_timescale->value;
		msec = timescaleResidual;
		timescaleResidual -= msec;
	}

	// don't let it scale below 1 msec
	if ( msec < 1 ) {
		msec = 1;
	}

	if ( com_dedicated->integer ) {
		// dedicated servers don't want to clamp for a much longer
		// period, because it would mess up all the client's views
		// of time.
		if ( msec > 500 ) {
			Com_Printf( "Hitch warning: %i msec frame time\n", msec );
		}
		clampTime = 5000;
	} else
	if ( !com_sv_running->integer ) {
		// clients of remote servers do not want to clamp time, because
		// it would skew their view of the server's time temporarily
		clampTime = 5000;
	} else {
		// for local single player gaming
		// we may want to clamp the time to prevent players from
		// flying off edges when something hitches.
		clampTime = 200;
	}

	if ( msec > clampTime ) {
		msec = clampTime;
	}

	return msec;
}

/*
=================
Com_Shutdown
=================
*/
void Com_Shutdown (void) {
	if (logfile) {
		FS_FCloseFile (logfile);
		logfile = 0;
	}

	if ( com_journalFile ) {
		FS_FCloseFile( com_journalFile );
		com_journalFile = 0;
	}

}

const char *Com_GetMyGamesPath( void ) {
#ifdef ALICE_VITA
	return VITA_DATA_DIR "/";
#else
	static char	shortPath[MAX_PATH];
	wchar_t		path[MAX_PATH];
	wchar_t		wpath[MAX_PATH];

	if ( !shortPath[0] ) {
		SHGetFolderPathW( NULL, CSIDL_PERSONAL | CSIDL_FLAG_CREATE, NULL, 0, path );
		wcscat( path, L"\\My Games\\American McGee's Alice\\" );
		swprintf( wpath, MAX_PATH, L"%s%S", path, SAVEGAME_DIRECTORY );
		SHCreateDirectory( NULL, wpath );
		GetShortPathNameW( path, path, MAX_PATH );
		WideCharToMultiByte( CP_ACP, 0, path, -1, shortPath, MAX_PATH, NULL, NULL );
	}
	return shortPath;
#endif
}

const char *Com_GetArchiveFileName( const char *filename, const char *extension ) {
	static char name[ MAX_OSPATH ];

	Com_sprintf( name, sizeof( name ), "%s/%s.%s", SAVEGAME_DIRECTORY, filename, extension );
	return name;
}

void Com_WipeSavegame( const char *savename ) {
	Com_DPrintf( "Com_WipeSaveGame(%s)\n", savename );
	FS_DeleteFile( Com_GetArchiveFileName( savename, SAVEGAME_GAME_EXTENSION ) );
	FS_DeleteFile( Com_GetArchiveFileName( savename, SAVEGAME_SERVER_EXTENSION ) );
	FS_DeleteFile( Com_GetArchiveFileName( savename, SAVEGAME_PERSISTANT_EXTENSION ) );
	FS_DeleteFile( Com_GetArchiveFileName( savename, SAVEGAME_IMAGE_EXTENSION ) );
}

void Com_InitGameCvars( void ) {
	Cvar_Get( "developer", "0", 0 );
	Cvar_Get( "sv_precache", "1", 0 );
	Cvar_Get( "dedicated", "0", CVAR_INIT );
	Cvar_Get( "deathmatch", "0", CVAR_SERVERINFO | CVAR_LATCH );
	Cvar_Get( "skill", "1", CVAR_SERVERINFO | CVAR_LATCH );
	Cvar_Get( "sv_maxclients", "1", 0 );
	Cvar_Get( "maxentities", "1024", CVAR_LATCH );
	Cvar_Get( "password", "", CVAR_USERINFO );
	Cvar_Get( "filterban", "1", 0 );
	Cvar_Get( "dmflags", "0", CVAR_SERVERINFO );
	Cvar_Get( "fraglimit", "0", CVAR_SERVERINFO );
	Cvar_Get( "timelimit", "0", CVAR_SERVERINFO );
	Cvar_Get( "nomonsters", "0", CVAR_SERVERINFO );
	Cvar_Get( "flood_msgs", "4", 0 );
	Cvar_Get( "flood_persecond", "4", 0 );
	Cvar_Get( "flood_waitdelay", "10", 0 );
	Cvar_Get( "detail", "1", CVAR_ARCHIVE );
	Cvar_Get( "com_blood", "1", CVAR_ARCHIVE | CVAR_USERINFO | CVAR_SERVERINFO );
	Cvar_Get( "whereami", "0", 0 );
	Cvar_Get( "bosshealth", "0", 0 );
	Cvar_Get( "sv_rollspeed", "200", 0 );
	Cvar_Get( "sv_rollangle", "2", 0 );
	Cvar_Get( "sv_maxvelocity", "2000", 0 );
	Cvar_Get( "sv_gravity", "800", 0 );
	Cvar_Get( "sv_traceinfo", "0", 0 );
	Cvar_Get( "sv_drawtrace", "0", 0 );
	Cvar_Get( "sv_showbboxes", "0", 0 );
	Cvar_Get( "sv_reticlename", "fx_emitter_target.tik", 0 );
	Cvar_Get( "sv_staydead", "0", 0 );
	Cvar_Get( "sv_showcameras", "0", 0 );
	Cvar_Get( "sv_showentnums", "0", 0 );
	Cvar_Get( "sv_friction", "4", CVAR_SERVERINFO );
	Cvar_Get( "sv_stopspeed", "100", CVAR_SERVERINFO );
	Cvar_Get( "sv_waterfriction", "1", CVAR_SERVERINFO );
	Cvar_Get( "sv_waterspeed", "400", CVAR_SERVERINFO );
	Cvar_Get( "cheats", "0", CVAR_SERVERINFO | CVAR_LATCH );
	Cvar_Get( "sv_fps", "20", CVAR_SERVERINFO );
	Cvar_Get( "sv_cinematic", "0", CVAR_SERVERINFO | CVAR_ROM );
	Cvar_Get( "g_showmem", "0", 0 );
	Cvar_Get( "g_timeents", "0", 0 );
	Cvar_Get( "g_showaxis", "0", 0 );
	Cvar_Get( "g_drawgravpath", "0", 0 );
	Cvar_Get( "g_showplayerstate", "0", 0 );
	Cvar_Get( "g_showplayeranim", "0", 0 );
	Cvar_Get( "g_showaistate", "0", 0 );
	Cvar_Get( "g_showbullettrace", "0", 0 );
	Cvar_Get( "g_legswingspeed", "200", 0 );
	Cvar_Get( "g_legclampangle", "65", 0 );
	Cvar_Get( "g_legclamptolerance", "65", 0 );
	Cvar_Get( "g_legtolerance", "40", 0 );
	Cvar_Get( "g_numdebuglines", "4096", CVAR_LATCH );
	Cvar_Get( "g_playermodel", "alice", 0 );
	Cvar_Get( "g_statefile", "global/alice", 0 );
	Cvar_Get( "g_showautoaim", "0", 0 );
	Cvar_Get( "ui_jumpreticle", "1", CVAR_ARCHIVE );
	Cvar_Get( "ui_crosshair", "1", CVAR_ARCHIVE );
	Cvar_Get( "g_crosshair_maxscale", "8", CVAR_ARCHIVE );
	Cvar_Get( "g_debugtargets", "0", 0 );
	Cvar_Get( "g_debugdamage", "0", 0 );
	Cvar_Get( "g_logstats", "0", 0 );
	Cvar_Get( "csys_posx", "0", 0 );
	Cvar_Get( "csys_posy", "0", 0 );
	Cvar_Get( "csys_posz", "0", 0 );
	Cvar_Get( "csys_x", "0", 0 );
	Cvar_Get( "csys_y", "0", 0 );
	Cvar_Get( "csys_z", "0", 0 );
	Cvar_Get( "csys_draw", "0", 0 );
	Cvar_Get( "s_debugmusic", "0", 0 );
	Cvar_Get( "g_vspawndropHeight", "256", 0 );
	Cvar_Get( "g_vspawnNewAngles", "0", 0 );
	Cvar_Get( "cg_freezetype", "2", CVAR_ARCHIVE );
	Cvar_Get( "cg_particledensity", "1", CVAR_ARCHIVE );
	Cvar_Get( "cg_particledistanceratio", "0", CVAR_ARCHIVE );
	Cvar_Get( "viewsize", "100", CVAR_ARCHIVE );
	Cvar_Get( "cg_marks", "1", CVAR_ARCHIVE );
	Cvar_Get( "cg_animspeed", "1", CVAR_CHEAT );
	Cvar_Get( "cg_debuganim", "0", CVAR_CHEAT );
	Cvar_Get( "cg_debuganimwatch", "0", CVAR_CHEAT );
	Cvar_Get( "cg_errordecay", "100", 0 );
	Cvar_Get( "cg_nopredict", "0", 0 );
	Cvar_Get( "cg_showmiss", "0", 0 );
	Cvar_Get( "cg_stats", "0", 0 );
	Cvar_Get( "cg_hidetempmodels", "0", 0 );
	Cvar_Get( "g_syncronousClients", "0", 0 );
	Cvar_Get( "cg_stereosep", "0.4", CVAR_ARCHIVE );
	Cvar_Get( "paused", "0", 0 );
	Cvar_Get( "r_lerpmodels", "1", 0 );
	Cvar_Get( "cg_3rd_person", "1", 0 );
	Cvar_Get( "cg_cameraheight", "16", CVAR_ARCHIVE );
	Cvar_Get( "cg_cameradist", "128", CVAR_ARCHIVE );
	Cvar_Get( "cg_cameraverticaldisplacement", "16", CVAR_ARCHIVE );
	Cvar_Get( "cg_camerascale", "0.315", CVAR_ARCHIVE );
	Cvar_Get( "cg_cameranosolid", "0", CVAR_ARCHIVE );
	Cvar_Get( "cg_traceinfo", "0", CVAR_ARCHIVE );
	Cvar_Get( "cg_debugfootsteps", "0", CVAR_CHEAT );
	Cvar_Get( "cg_shadows", "1", 0 );
	Cvar_Get( "developer", "0", 0 );
	Cvar_Get( "sv_running", "0", 0 );
}

/*
=============
Com_Error

Both client and server can use this, and it will
do the apropriate things.
=============
*/
void Com_Error( int code, const char *fmt, ... ) {
	va_list		argptr;
	static int	lastErrorTime;
	static int	errorCount;
	int			currentTime;

	// when we are running automated scripts, make sure we
	// know if anything failed
	if ( com_buildScript && com_buildScript->integer ) {
		code = ERR_FATAL;
	}

	// make sure we can get at our local stuff
	FS_SetPureServerString( "" );

	// if we are getting a solid stream of ERR_DROP, do an ERR_FATAL
	currentTime = Sys_Milliseconds();
	if ( currentTime - lastErrorTime < 100 ) {
		if ( ++errorCount > 3 ) {
			code = ERR_FATAL;
		}
	} else {
		errorCount = 0;
	}
	lastErrorTime = currentTime;

	if ( com_errorEntered ) {
		Sys_Error( "recursive error after: %s", com_errorMessage );
	}
	com_errorEntered = qtrue;
#ifdef ALICE_VITA
	// A drop may jump over the normal end-of-view barrier. Finish
	// reading the skeleton before disconnect can clear the hunk.
	extern void RB_VitaJoinSkin( void );
	RB_VitaJoinSkin();
#endif

	va_start (argptr,fmt);
	_vsnprintf (com_errorMessage,sizeof(com_errorMessage)-1,fmt,argptr);
	va_end (argptr);
	com_errorMessage[sizeof(com_errorMessage)-1] = 0;

	if ( code == ERR_DISCONNECT ) {
		CL_AbnormalDisconnect();
		CL_FlushMemory( );
		CL_StartHunkUsers();
		com_errorEntered = qfalse;
		longjmp (abortframe, -1);
	} else if ( code == ERR_DROP ) {
		Com_Printf ("********************\nERROR: %s\n********************\n", com_errorMessage);
		SV_Shutdown (va("Server crashed: %s\n",  com_errorMessage));
		CL_AbnormalDisconnect();
		CL_FlushMemory( );
		CL_StartHunkUsers();
		com_errorEntered = qfalse;
		longjmp (abortframe, -1);
	} else if ( code == ERR_NEED_CD ) {
		SV_Shutdown( "Server didn't have CD\n" );
		if ( com_cl_running && com_cl_running->integer ) {
			CL_Disconnect();
			CL_FlushMemory( );
			CL_StartHunkUsers();
			com_errorEntered = qfalse;
			CL_CDDialog();
		} else {
			Com_Printf("Server didn't have CD\n" );
		}
		longjmp (abortframe, -1);
	} else {
		CL_Shutdown ();
		SV_Shutdown (va("Server fatal crashed: %s\n", com_errorMessage));
	}

	Com_Shutdown ();

	Sys_Error ("%s", com_errorMessage);
}


/*
=============
Com_Quit_f

Both client and server can use this, and it will
do the apropriate things.
=============
*/
void Com_Quit_f( void ) {
	// don't try to shutdown if we are in a recursive error
	if ( !com_errorEntered ) {
		SV_Shutdown ("Server quit\n");
		CL_Shutdown ();
		Com_Shutdown ();
	}
	Sys_Quit ();
}

/*
=================
Com_GetRealEvent
=================
*/
sysEvent_t	Com_GetRealEvent( void ) {
	int			r;
	sysEvent_t	ev;

	// either get an event from the system or the journal file
	if ( com_journal->integer == 2 ) {
		r = FS_Read( &ev, sizeof(ev), com_journalFile );
		if ( r != sizeof(ev) ) {
			Com_Error( ERR_FATAL, "Error reading from journal file" );
		}
		if ( ev.evPtrLength ) {
			ev.evPtr = Z_Malloc( ev.evPtrLength );
			r = FS_Read( ev.evPtr, ev.evPtrLength, com_journalFile );
			if ( r != ev.evPtrLength ) {
				Com_Error( ERR_FATAL, "Error reading from journal file" );
			}
		}
	} else {
		ev = Sys_GetEvent();

		// write the journal value out if needed
		if ( com_journal->integer == 1 ) {
			r = FS_Write( &ev, sizeof(ev), com_journalFile );
			if ( r != sizeof(ev) ) {
				Com_Error( ERR_FATAL, "Error writing to journal file" );
			}
			if ( ev.evPtrLength ) {
				r = FS_Write( ev.evPtr, ev.evPtrLength, com_journalFile );
				if ( r != ev.evPtrLength ) {
					Com_Error( ERR_FATAL, "Error writing to journal file" );
				}
			}
		}
	}

	return ev;
}

/*
=================
Com_GetEvent
=================
*/
sysEvent_t	Com_GetEvent( void ) {
	if ( com_pushedEventsHead > com_pushedEventsTail ) {
		com_pushedEventsTail++;
		return com_pushedEvents[ (com_pushedEventsTail-1) & (MAX_PUSHED_EVENTS-1) ];
	}
	return Com_GetRealEvent();
}

/*
=================
Com_EventLoop

Returns last event time
=================
*/
int Com_EventLoop( void ) {
	sysEvent_t	ev;
	netadr_t	evFrom;
	byte		bufData[MAX_MSGLEN];
	msg_t		buf;

	MSG_Init( &buf, bufData, sizeof( bufData ) );

	while ( 1 ) {
		ev = Com_GetEvent();

		// if no more events are available
		if ( ev.evType == SE_NONE ) {
			// manually send packet events for the loopback channel
			while ( NET_GetLoopPacket( NS_CLIENT, &evFrom, &buf ) ) {
				CL_PacketEvent( evFrom, &buf );
			}

			while ( NET_GetLoopPacket( NS_SERVER, &evFrom, &buf ) ) {
				// if the server just shut down, flush the events
				if ( com_sv_running->integer ) {
					Com_RunAndTimeServerPacket( &evFrom, &buf );
				}
			}

			return ev.evTime;
		}


		switch ( ev.evType ) {
		default:
			Com_Error( ERR_FATAL, "Com_EventLoop: bad event type %i", ev.evTime );
			break;
        case SE_NONE:
            break;
		case SE_KEY:
			CL_KeyEvent( ev.evValue, ev.evValue2, ev.evTime );
			break;
		case SE_CHAR:
			CL_CharEvent( ev.evValue );
			break;
		case SE_MOUSE:
			CL_MouseEvent( ev.evValue, ev.evValue2, ev.evTime );
			break;
		case SE_JOYSTICK_AXIS:
			CL_JoystickEvent( ev.evValue, ev.evValue2, ev.evTime );
			break;
		case SE_CONSOLE:
			Cbuf_AddText( (char *)ev.evPtr );
			Cbuf_AddText( "\n" );
			break;
		case SE_PACKET:
			// this cvar allows simulation of connections that
			// drop a lot of packets.  Note that loopback connections
			// don't go through here at all.
			if ( com_dropsim->value > 0 ) {
				static int seed;

				if ( Q_random( &seed ) < com_dropsim->value ) {
					break;		// drop this packet
				}
			}

			evFrom = *(netadr_t *)ev.evPtr;
			buf.cursize = ev.evPtrLength - sizeof( evFrom );

			// we must copy the contents of the message out, because
			// the event buffers are only large enough to hold the
			// exact payload, but channel messages need to be large
			// enough to hold fragment reassembly
			if ( (unsigned)buf.cursize > buf.maxsize ) {
				Com_Printf("Com_EventLoop: oversize packet\n");
				continue;
			}
			Com_Memcpy( buf.data, (byte *)((netadr_t *)ev.evPtr + 1), buf.cursize );
			if ( com_sv_running->integer ) {
				Com_RunAndTimeServerPacket( &evFrom, &buf );
			} else {
				CL_PacketEvent( evFrom, &buf );
			}
			break;
		}

		// free any block data
		if ( ev.evPtr ) {
			Z_Free( ev.evPtr );
		}
	}

	return 0;	// never reached
}

/*
================
Com_Milliseconds

Can be used for profiling, but will be journaled accurately
================
*/
int Com_Milliseconds (void) {
	sysEvent_t	ev;

	// get events and push them until we get a null event with the current time
	do {

		ev = Com_GetRealEvent();
		if ( ev.evType != SE_NONE ) {
			Com_PushEvent( &ev );
		}
	} while ( ev.evType != SE_NONE );

	return ev.evTime;
}

//============================================================================

/*
=============
Com_Error_f

Just throw a fatal error to
test error shutdown procedures
=============
*/
static void Com_Error_f (void) {
	if ( Cmd_Argc() > 1 ) {
		Com_Error( ERR_DROP, "Testing drop error" );
	} else {
		Com_Error( ERR_FATAL, "Testing fatal error" );
	}
}


/*
=============
Com_Freeze_f

Just freeze in place for a given number of seconds to test
error recovery
=============
*/
static void Com_Freeze_f (void) {
	float	s;
	int		start, now;

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "freeze <seconds>\n" );
		return;
	}
	s = atof( Cmd_Argv(1) );

	start = Com_Milliseconds();

	while ( 1 ) {
		now = Com_Milliseconds();
		if ( ( now - start ) * 0.001 > s ) {
			break;
		}
	}
}

/*
=================
Com_Init
=================
*/
void Com_Init( char *commandLine ) {
	char	*s;
	char	configName[128];
	unsigned long	size;

	Com_Printf( "%s %s %s\n", Q3_VERSION, CPUSTRING, "May  5 2011" );

	if ( setjmp (abortframe) ) {
		Sys_Error ("Error during initialization");
	}

	// prepare enough of the subsystems to handle
	// cvar and command buffer management
	Com_ParseCommandLine( commandLine );

	Swap_Init ();
	Cbuf_Init ();

	Z_InitMemory();
	Cmd_Init ();
	Cvar_Init ();

	// override anything from the config files with command line args
	Com_StartupVariable( NULL );

	// get the developer cvar set as early as possible
	Com_StartupVariable( "developer" );
	developer = Cvar_Get ("developer", "0", CVAR_ARCHIVE );

	// done early so bind command exists
	CL_InitKeyCommands();

	FS_InitFilesystem ();

	Com_InitJournaling();

#ifdef ALICE_VITA
	// Use one unified config on PS Vita regardless of language so switching
	// languages never splits settings or drops vita_lang / vita_fps.
	Cbuf_AddText ("exec default_pc.cfg\n");
	Cbuf_AddText ("exec menu.cfg\n");
	strncpy( configName, "config.cfg", sizeof( configName ) );
#else
	if ( g_eLanguage == LANGUAGE_FRENCH ) {
		Cbuf_AddText ("exec default_pc_fra.cfg\n");
	} else {
		Cbuf_AddText ("exec default_pc.cfg\n");
	}
	Cbuf_AddText ("exec menu.cfg\n");

	if ( g_eLanguage == LANGUAGE_FRENCH ) {
		strncpy( configName, "config_pc_fra.cfg", sizeof( configName ) );
	} else {
		strncpy( configName, "config.cfg", sizeof( configName ) );
	}
#endif

	Com_StartupVariable( "config" );
	config = Cvar_Get ("config", "", 0 );
	if ( strlen( config->string ) > 1 ) {
		strncpy( configName, config->string, sizeof( configName ) );
		Com_Printf( "Saving Config in Registry.\n" );
		SaveRegistryInfo( qtrue, "config", configName, sizeof( configName ) );
	} else {
		size = sizeof( configName );
		LoadRegistryInfo( qtrue, "config", configName, &size );
		COM_DefaultExtension( configName, sizeof( configName ), ".cfg" );
	}
	Cvar_Set( "config", configName );

	if ( FS_ReadFile( configName, NULL ) <= 0 ) {
		Cbuf_AddText( "seta r_fullscreen 1\n" );
		Cbuf_AddText( "seta r_mode -1\n" );
	}

	// skip the q3config.cfg if "safe" is on the command line
	if ( !Com_SafeMode() ) {
		Cbuf_AddText( va( "exec %s\n", configName ) );
	}
	Com_Printf( "Config: %s \n", configName );

	Cbuf_AddText ("exec localized.cfg\n");
	Cbuf_AddText ("exec autoexec.cfg\n");

	Cbuf_Execute ( 0 );

	// override anything from the config files with command line args
	Com_StartupVariable( NULL );

#ifdef ALICE_VITA
	Loc_ScanPacks( Cvar_VariableString( "fs_basepath" ) );
	if ( Loc_InstallBundledPacks( Cvar_VariableString( "fs_basepath" ) ) ) {
		Loc_ScanPacks( Cvar_VariableString( "fs_basepath" ) );
	}
	{
		cvar_t *vita_lang = Cvar_Get( "vita_lang", "auto", CVAR_ARCHIVE );
		int sysLang = Vita_GetSystemLanguage();
		qboolean langChanged = Loc_ApplyVitaLanguage( vita_lang->string, sysLang );
		if ( Q_stricmp( vita_lang->string, "auto" ) && Q_stricmp( vita_lang->string, "english" ) &&
		     Loc_GetActivePackFilename()[0] && strcmp( vita_lang->string, Loc_GetActivePackFilename() ) ) {
			Cvar_Set( "vita_lang", Loc_GetActivePackFilename() );
		}
		if ( langChanged || !Cvar_VariableIntegerValue( "fs_remasteredmodels" ) ) {
			FS_Restart();
		}
		language = Cvar_Get( "language", Loc_GetLanguageName(), CVAR_ARCHIVE );
		Cvar_Set( "language", Loc_GetLanguageName() );
		{
			int enc = Loc_GetTextEncoding();
			const char *encStr = "1252";
			if ( enc == 1 ) {
				encStr = "1250";
			} else if ( enc == 2 ) {
				qboolean hasFont = FS_FileInLanguagePak( "fonts/asrafel.RitualFont" ) ||
				                   FS_FileInLanguagePak( "gfx/fonts/asrafel.tga" ) ||
				                   FS_FileInLanguagePak( "gfx/fonts/asrafel.ftx" ) ||
				                   FS_FileInLanguagePak( "gfx/2d/fonts/asrafel.tga" ) ||
				                   FS_FileInLanguagePak( "gfx/2d/fonts/asrafel.ftx" );
				encStr = hasFont ? "1251" : "1251_nofont";
			} else if ( FS_FileInLanguagePak( "fonts/j00font.RitualFont" ) &&
			            FS_FileInLanguagePak( "gfx/fonts/j00font.tga" ) ) {
				encStr = "jp_ritual";
			}
			Cvar_Get( "vita_loc_enc", encStr, 0 );
			Cvar_Set( "vita_loc_enc", encStr );
			Com_Printf( "VITA: lang choice=%s sys=%d active=%s ui=%s enc=%s packs=%d\n",
			            vita_lang->string, sysLang,
			            Loc_GetActivePackFilename()[0] ? Loc_GetActivePackFilename() : "english",
			            Loc_GetLanguageName(), encStr, Loc_GetPackCount() );
		}
	}
#else
	language = Cvar_Get( "language", Loc_GetLanguageName(), CVAR_ARCHIVE );
	if ( Loc_SetLanguage( language->string ) || !Cvar_VariableIntegerValue( "fs_remasteredmodels" ) ) {
		FS_Restart();
	}
	Cvar_Set( "language", Loc_GetLanguageName() );
#endif

	// if any archived cvars are modified after this, we will trigger a writing
	// of the config file
	cvar_modifiedFlags &= ~CVAR_ARCHIVE;

	//
	// init commands and vars
	//
	if ( !developer || !developer->integer ) {
		Cmd_AddCommand ("error", Com_Error_f);
		Cmd_AddCommand ("crash", Com_Crash_f );
		Cmd_AddCommand ("freeze", Com_Freeze_f);
	}
	Cmd_AddCommand ("quit", Com_Quit_f);
	Cmd_AddCommand ("launchalice2", Com_LaunchAlice2_f);
	Cmd_AddCommand ("changeVectors", MSG_ReportChangeVectors_f );
	Cmd_AddCommand ("writeconfig", Com_WriteConfig_f );
	Cmd_AddCommand ("pause", Com_Pause_f );

	com_maxfps = Cvar_Get ("com_maxfps", "85", CVAR_ARCHIVE);
	deathmatch = Cvar_Get ("deathmatch", "0", 0);
	paused = Cvar_Get ("paused", "0", CVAR_ROM);
	fps = Cvar_Get ("fps", "0", CVAR_TEMP);
	com_logfile = Cvar_Get ("logfile", "0", CVAR_TEMP );

	com_timescale = Cvar_Get ("timescale", "1", CVAR_CHEAT | CVAR_SYSTEMINFO );
	com_fixedtime = Cvar_Get ("fixedtime", "0", CVAR_CHEAT);
	com_showtrace = Cvar_Get ("com_showtrace", "0", CVAR_CHEAT);
	com_dropsim = Cvar_Get ("com_dropsim", "0", CVAR_CHEAT);
	com_viewlog = Cvar_Get( "viewlog", "0", CVAR_CHEAT );
	com_speeds = Cvar_Get ("com_speeds", "0", 0);
	com_timedemo = Cvar_Get ("timedemo", "0", CVAR_CHEAT);
	com_dedicated = Cvar_Get ("dedicated", "0", CVAR_LATCH);

	com_sv_running = Cvar_Get ("sv_running", "0", CVAR_ROM);
	com_cl_running = Cvar_Get ("cl_running", "0", CVAR_ROM);
	com_buildScript = Cvar_Get( "com_buildScript", "0", 0 );

	com_introPlayed = Cvar_Get( "com_introplayed", "0", CVAR_ARCHIVE);

	if ( com_dedicated->integer ) {
		if ( !com_viewlog->integer ) {
			Cvar_Set( "viewlog", "1" );
		}
	}

	s = va("%s %s %s", Q3_VERSION, CPUSTRING, "May  5 2011" );
	com_version = Cvar_Get ("version", s, CVAR_ROM | CVAR_SERVERINFO );
	com_shortversion = Cvar_Get ("shortversion", "1.00", CVAR_ROM );

	Sys_Init();
	Netchan_Init( Com_Milliseconds() & 0xffff );	// pick a port value that should be nice and random
	SV_Init();

	com_dedicated->modified = qfalse;
	if ( !com_dedicated->integer ) {
		CL_Init();
		Sys_ShowConsole( com_viewlog->integer, qfalse );
	} else {
		Sys_ShowConsole( 1, qtrue );
	}

	// set com_frameTime so that if a map is started on the
	// command line it will still be able to count on com_frameTime
	// being random enough for a serverid
	com_frameTime = Com_Milliseconds();

	// add + commands from command line
	Com_AddStartupCommands();

	Com_InitGameCvars();

	com_fullyInitialized = qtrue;
	Com_Printf ("--- Common Initialization Complete ---\n");
}

/*
=================
Com_Frame
=================
*/
void Com_Frame( void ) {

	int		msec, minMsec;
	static int	lastTime = 0x7fffffff;
	static int	frameRemainder;
	static int	timeBeforeFirstEvents;
	static int	timeBeforeServer;
	static int	timeBeforeEvents;
	static int	timeBeforeClient;
	static int	timeAfter;

	if ( setjmp (abortframe) ) {
		return;			// an ERR_DROP was thrown
	}

	// write config file if anything changed
	Com_WriteConfiguration();

	// if "viewlog" has been modified, show or hide the log console
	if ( com_viewlog->modified ) {
		if ( !com_dedicated->value ) {
			Sys_ShowConsole( com_viewlog->integer, qfalse );
		}
		com_viewlog->modified = qfalse;
	}

	//
	// main event loop
	//
	if ( com_speeds->integer ) {
		timeBeforeFirstEvents = Sys_Milliseconds ();
	}

	// we may want to spin here if things are going too fast
	if ( !com_dedicated->integer && com_maxfps->integer > 0 && !com_timedemo->integer ) {
		minMsec = 1000 / com_maxfps->integer;
		frameRemainder += 1000 % com_maxfps->integer;
		if ( frameRemainder >= com_maxfps->integer ) {
			frameRemainder -= com_maxfps->integer;
			minMsec++;
		}
#ifdef ALICE_VITA
		minMsec = Vita_FrameLimit( com_maxfps->integer, minMsec );
#endif
	} else {
		minMsec = 1;
	}
	do {
		com_frameTime = Com_EventLoop();
		if ( lastTime > com_frameTime ) {
			lastTime = com_frameTime;		// possible on first frame
		}
		msec = com_frameTime - lastTime;
		if ( minMsec - msec > 1 ) {
			Sys_Sleep( 1 );
		}
	} while ( msec < minMsec );
	IN_Frame();
	Cbuf_Execute ( 0 );

	lastTime = com_frameTime;

	// mess with msec if needed
	com_frameMsec = msec;
	msec = Com_ModifyMsec( msec );

	if ( cl_avidemo->integer ) {
		msec = 1000 / cl_avidemo->integer;
	}

	//
	// server side
	//
	if ( com_speeds->integer ) {
		timeBeforeServer = Sys_Milliseconds ();
	}

	SV_Frame( msec );

	// if "dedicated" has been modified, start up
	// or shut down the client system.
	// Do this after the server may have started,
	// but before the client tries to auto-connect
	if ( com_dedicated->modified ) {
		// get the latched value
		Cvar_Get( "dedicated", "0", 0 );
		com_dedicated->modified = qfalse;
		if ( !com_dedicated->integer ) {
			CL_Init();
			Sys_ShowConsole( com_viewlog->integer, qfalse );
		} else {
			CL_Shutdown();
			Sys_ShowConsole( 1, qtrue );
		}
	}

	//
	// client system
	//
	if ( !com_dedicated->integer ) {
		//
		// run event loop a second time to get server to client packets
		// without a frame of latency
		//
		if ( com_speeds->integer ) {
			timeBeforeEvents = Sys_Milliseconds ();
		}
		Com_EventLoop();
		Cbuf_Execute ( msec );


		//
		// client side
		//
		if ( com_speeds->integer ) {
			timeBeforeClient = Sys_Milliseconds ();
		}

		CL_Frame( msec );

		if ( com_speeds->integer ) {
			timeAfter = Sys_Milliseconds ();
		}
	}

	//
	// report timing information
	//
	if ( com_speeds->integer ) {
		int			all, sv, ev, cl;

		all = timeAfter - timeBeforeServer;
		sv = timeBeforeEvents - timeBeforeServer;
		ev = timeBeforeServer - timeBeforeFirstEvents + timeBeforeClient - timeBeforeEvents;
		cl = timeAfter - timeBeforeClient;
		sv -= time_game;
		cl -= time_frontend + time_backend;

		Com_Printf ("frame:%i all:%3i sv:%3i ev:%3i cl:%3i gm:%3i rf:%3i bk:%3i\n",
					 com_frameNumber, all, sv, ev, cl, time_game, time_frontend, time_backend );
	}

	if ( fps->integer ) {
		double	t;

		t = Sys_Milliseconds() / 1000.0;
		fpstotal -= fpstimes[ fpsindex ];
		fpstimes[ fpsindex ] = t - fpslasttime;
		fpstotal += fpstimes[ fpsindex ];
		fpsindex = ( fpsindex + 1 ) & 15;
		fpslasttime = t;
		if ( fpstotal > 0 ) {
			currentfps = 16.0 / fpstotal;
		} else {
			currentfps = 0;
		}
	}

	//
	// trace optimization tracking
	//
	if ( com_showtrace->integer ) {

		extern	int c_traces, c_brush_traces, c_patch_traces;
		extern	int	c_pointcontents;

		Com_Printf ("%4i traces  (%ib %ip) %4i points\n", c_traces,
			c_brush_traces, c_patch_traces, c_pointcontents);
		c_traces = 0;
		c_brush_traces = 0;
		c_patch_traces = 0;
		c_pointcontents = 0;
	}

	com_frameNumber++;
}
