#include <psp2/ctrl.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <stdatomic.h>
#include "q_shared.h"
#include "qcommon.h"
#include "keycodes.h"
#include "client.h"
#include "bg_public.h"
#include "pad.h"
#include "save.h"

static SceUID logFile = -1;
static SceUID logLock = -1;
#include "log_queue.h"
static char clipboard[1024];
static sysEvent_t pending[32];
static unsigned head, tail;
int g_bIsBigSuspended;

void Vita_OpenLog( void ) {
	Sys_Mkdir( "ux0:data" );
	Sys_Mkdir( VITA_DATA_DIR );
	Sys_Mkdir( VITA_DATA_DIR "/save" );
	logFile = sceIoOpen( VITA_DATA_DIR "/engine.log", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666 );
	if ( logFile >= 0 ) {
		logLock = sceKernelCreateMutex( "AliceLogLock", 0, 0, NULL );
		if ( logLock >= 0 ) log_start();
	}
}

void Sys_Print( const char *msg ) {
	if ( logLock >= 0 ) sceKernelLockMutex( logLock, 1, NULL );
	if ( logFile >= 0 ) log_append( msg, strlen(msg) );
	if ( logLock >= 0 ) sceKernelUnlockMutex( logLock, 1 );
}

void Vita_LogTick( void ) {
	static unsigned previous;
	unsigned now = sceKernelGetProcessTimeLow();
	if ( now - previous < 250000u || logLock < 0 ) return;
	previous = now;
	sceKernelLockMutex( logLock, 1, NULL );
	if ( writer.used ) log_submit();
	sceKernelUnlockMutex( logLock, 1 );
}

void Sys_DebugPrint( const char *msg ) {
	Sys_Print( msg );
}

static void exit_process( int result ) {
	if ( logLock >= 0 ) sceKernelLockMutex( logLock, 1, NULL );
	if ( logFile >= 0 ) {
		log_close();
		sceIoClose( logFile );
		logFile = -1;
	}
	if ( logLock >= 0 ) sceKernelUnlockMutex( logLock, 1 );
	sceKernelExitProcess( result );
}

void Sys_Error( const char *format, ... ) {
	char text[2048];
	va_list args;
	va_start( args, format );
	vsnprintf( text, sizeof( text ), format, args );
	va_end( args );
	Sys_Print( "\nVITA FATAL: " );
	Sys_Print( text );
	Sys_Print( "\n" );
	exit_process( 1 );
}

void Sys_Quit( void ) {
	Vita_SaveBarrier( NULL );
	Sys_Print( "VITA EXIT\n" );
	exit_process( 0 );
}

void Sys_Init( void ) {
	sceCtrlSetSamplingMode( SCE_CTRL_MODE_ANALOG );
}

static void queue( sysEventType_t type, int a, int b ) {
	if ( head - tail == 32 )
		return;
	pending[head++ % 32] = (sysEvent_t){ Sys_Milliseconds(), type, a, b, 0, NULL };
}

sysEvent_t Sys_GetEvent( void ) {
	Vita_SavePoll();
	if ( head != tail )
		return pending[tail++ % 32];
	return (sysEvent_t){ .evTime = Sys_Milliseconds(), .evType = SE_NONE };
}

void IN_Frame( void ) {
	static const struct { unsigned bit; int game, menu; } buttons[] = {
		{ SCE_CTRL_START, K_ESCAPE, K_ESCAPE }, { SCE_CTRL_SELECT, K_TAB, K_TAB },
		{ SCE_CTRL_UP, 'c', K_UPARROW }, { SCE_CTRL_DOWN, 0, K_DOWNARROW },
		{ SCE_CTRL_LEFT, K_MWHEELUP, K_LEFTARROW }, { SCE_CTRL_RIGHT, K_MWHEELDOWN, K_RIGHTARROW },
		{ SCE_CTRL_CROSS, K_SPACE, K_ENTER }, { SCE_CTRL_CIRCLE, 'f', K_ESCAPE },
		{ SCE_CTRL_SQUARE, K_ENTER, K_JOY16 }, { SCE_CTRL_TRIANGLE, 0, K_ESCAPE },
		{ SCE_CTRL_LTRIGGER, K_MOUSE2, K_JOY9 }, { SCE_CTRL_RTRIGGER, K_MOUSE1, K_JOY10 },
		{ 1u << 24, K_SHIFT, 0 }
	};
	// Release the key that was pressed, even if a menu opened in between.
	static int held[sizeof( buttons ) / sizeof( buttons[0] )];
	static unsigned previous;
	static int wasGame;
	SceCtrlData pad = {0};
	if ( sceCtrlPeekBufferPositive( 0, &pad, 1 ) < 1 ) {
		pad.buttons = 0;
		pad.lx = pad.ly = pad.rx = pad.ry = 128;
	}
#ifdef ALICE_DEVICE_TEST
	extern void Vita_ExercisePad( SceCtrlData *pad );
	Vita_ExercisePad( &pad );
#endif
	int cut = cls.state == CA_CINEMATIC || (cls.state == CA_ACTIVE && (cl.snap.ps.stats[STAT_CINEMATIC] & 1));
	int game = cls.state == CA_ACTIVE && !cls.keyCatchers && !cut && !UI_MenuUp();
	int move[2] = {0}, look[2] = {0};
	unsigned down = pad.buttons & 0x00ffffffu;
	if ( game ) {
		float radius = vita_stick( pad.lx, pad.ly, 127 * 128, move );
		vita_stick( pad.rx, pad.ry, 32767, look );
		if ( radius > 0 && cl_run && (radius >= .65f) != !!cl_run->integer )
			down |= 1u << 24;
	}
	if ( game || wasGame ) {
		queue( SE_JOYSTICK_AXIS, AXIS_SIDE, move[0] );
		queue( SE_JOYSTICK_AXIS, AXIS_FORWARD, move[1] );
		queue( SE_JOYSTICK_AXIS, AXIS_UP, look[0] );
		queue( SE_JOYSTICK_AXIS, AXIS_ROLL, look[1] );
	}
	for ( unsigned i = 0; i < sizeof( buttons ) / sizeof( buttons[0] ); ++i ) {
		unsigned bit = buttons[i].bit;
		if ( held[i] && ( !(down & bit) || wasGame != game ) ) {
			queue( SE_KEY, held[i], 0 );
			held[i] = 0;
		}
		if ( !(down & bit) || (previous & bit) ) continue;
		int key = game ? buttons[i].game : buttons[i].menu;
		if ( cut && bit == SCE_CTRL_CROSS ) key = K_ESCAPE;
		if ( game && bit == SCE_CTRL_TRIANGLE && cl.snap.ps.pm_type == PM_DEAD ) key = K_ENTER;
		if ( game && bit == SCE_CTRL_DOWN ) Cbuf_AddText( "inventory\n" );
		if ( key ) {
			held[i] = key;
			queue( SE_KEY, key, 1 );
		}
	}
	previous = down;
	wasGame = game;
}

char *Sys_GetWholeClipboard( void ) {
	return clipboard[0] ? CopyString( clipboard ) : NULL;
}

void Sys_SetClipboard( const char *text ) {
	Q_strncpyz( clipboard, text ? text : "", sizeof( clipboard ) );
}

static qboolean write_data( const char *name, const void *bytes, int size ) {
	char path[MAX_OSPATH];
	if ( !name || !*name || size < 0 || *name == '/' || strstr( name, ".." ) || strpbrk( name, ":\\" ) )
		return qfalse;
	if ( snprintf( path, sizeof( path ), VITA_DATA_DIR "/%s", name ) >= sizeof( path ) )
		return qfalse;
	SceUID fd = sceIoOpen( path, SCE_O_CREAT | SCE_O_TRUNC | SCE_O_WRONLY, 0666 );
	if ( fd < 0 )
		return qfalse;
	int written = sceIoWrite( fd, bytes, size );
	int result = sceIoClose( fd );
	return written == size && result >= 0;
}

void Sys_SaveMemoryFile( const char *name, const void *data, int length ) {
	if ( !write_data( name, data, length ) )
		Sys_Print( "VITA: memory file write failed\n" );
}

void Sys_SaveConfigFile( const void *data, int length ) {
	Sys_SaveMemoryFile( "config.cfg", data, length );
}

qboolean SaveRegistryInfo( qboolean user, const char *key, void *data, unsigned long size ) {
	if ( strcmp( key, "config" ) || !memchr( data, 0, size ) )
		return qfalse;
	return write_data( "config.name", data, strlen( data ) + 1 );
}

qboolean LoadRegistryInfo( qboolean user, const char *key, void *data, unsigned long *size ) {
	char name[MAX_OSPATH];
	if ( strcmp( key, "config" ) )
		return qfalse;
	SceUID fd = sceIoOpen( VITA_DATA_DIR "/config.name", SCE_O_RDONLY, 0 );
	if ( fd < 0 )
		return qfalse;
	int n = sceIoRead( fd, name, sizeof( name ) );
	sceIoClose( fd );
	if ( n <= 1 || (unsigned)n > *size || name[n-1] != 0 || strpbrk( name, ":/\\" ) )
		return qfalse;
	memcpy( data, name, n );
	*size = n;
	return qtrue;
}

// The engine routes local single-player traffic through NET_SendLoopPacket.
qboolean Sys_StringToAdr( const char *s, netadr_t *addr ) {
	memset( addr, 0, sizeof( *addr ) );
	if ( strcasecmp( s, "localhost" ) && strcmp( s, "127.0.0.1" ) )
		return qfalse;
	addr->type = NA_LOOPBACK;
	return qtrue;
}

qboolean Sys_IsLANAddress( netadr_t addr ) { return addr.type == NA_LOOPBACK; }
void NET_Sleep( int ms ) { Sys_Sleep( ms ); }
void Sys_SendPacket( int length, const void *data, netadr_t addr ) {
	Sys_Print( "VITA: external networking unavailable\n" );
}

// Desktop-only services. The Vita build uses engine.log instead of a window.
void Sys_ShowConsole( int level, qboolean quitOnClose ) {}
void Sys_BeginProfiling( void ) {}
void Sys_UnlockAchievement( int achievement ) {}
void Sys_ShellOpen( const char *file, const char *parameters ) {
	Sys_Print( "VITA: desktop launcher unavailable\n" );
}
