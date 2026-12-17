#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/clib.h>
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

extern void UI_SetVitaCursor( qboolean show );
extern int UI_VitaSelect( void );
extern int UI_VitaLoadSave( void );
extern float UI_GetWidthOffset( void );
extern void CL_ResetInputTiming( void );
extern void Vita_InstallFatalHandlers( void );

static SceUID logFile = -1;
static SceUID logLock = -1;
#include "log_queue.h"
static char clipboard[1024];
enum { PENDING_EVENTS = 64 };
static sysEvent_t pending[PENDING_EVENTS];
static unsigned head, tail;
int g_bIsBigSuspended;
static VitaTouchPanel touchPanel = { 0, VITA_TOUCH_DEFAULT_MAX_X, 0, VITA_TOUCH_DEFAULT_MAX_Y };

void Vita_OpenLog( void ) {
	Sys_Mkdir( "ux0:data" );
	Sys_Mkdir( VITA_DATA_DIR );
	Sys_Mkdir( VITA_DATA_DIR "/save" );
	logFile = sceIoOpen( VITA_DATA_DIR "/engine.log", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666 );
	if ( logFile >= 0 ) {
		logLock = sceKernelCreateMutex( "AliceLogLock", 0, 0, NULL );
		if ( logLock >= 0 ) log_start();
	}
	Vita_InstallFatalHandlers();
}

void Sys_Print( const char *msg ) {
	if ( logLock >= 0 ) sceKernelLockMutex( logLock, 1, NULL );
	if ( logFile >= 0 ) log_append( msg, strlen(msg) );
	if ( logLock >= 0 ) sceKernelUnlockMutex( logLock, 1 );
}

void Vita_LogTick( void ) {
	static unsigned previous;
	unsigned now = sceKernelGetProcessTimeLow();
	if ( now - previous < 250000u || writer.thread < 0 ) return;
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
	// The failing thread may own the heap or log lock, or be the writer.
	// Don't depend on newlib allocation or a successful queue drain here.
	char text[2048] = "\nVITA FATAL: ";
	va_list args;
	unsigned start = sizeof( "\nVITA FATAL: " ) - 1;
	va_start( args, format );
	sceClibVsnprintf( text + start, sizeof(text) - start - 1, format, args );
	va_end( args );
	text[sizeof(text) - 2] = 0;
	unsigned len = strlen( text );
	text[len++] = '\n';
	if ( logFile >= 0 ) {
		// Preserve queued context when safe, but never wait indefinitely
		// for a producer or the background writer during a fatal exit.
		if ( writer.thread >= 0 && sceKernelTryLockMutex( logLock, 1 ) == 0 ) {
			unsigned timeout = 100000;
			if ( sceKernelWaitSema( writer.idle, 1, &timeout ) == 0 )
				log_write( writer.page[writer.slot], writer.used );
		}
		log_write( text, len );
		sceIoSyncByFd( logFile, 0 );
	}
	sceKernelExitProcess( 1 );
	__builtin_unreachable();
}

void Sys_Quit( void ) {
	Vita_SaveBarrier( NULL );
	Sys_Print( "VITA EXIT\n" );
	exit_process( 0 );
}

void Sys_Init( void ) {
	sceCtrlSetSamplingMode( SCE_CTRL_MODE_ANALOG );
	sceTouchSetSamplingState( SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START );
	SceTouchPanelInfo info;
	if ( sceTouchGetPanelInfo( SCE_TOUCH_PORT_FRONT, &info ) >= 0 &&
	     info.maxDispX > info.minDispX && info.maxDispY > info.minDispY ) {
		touchPanel.min_x = info.minDispX;
		touchPanel.max_x = info.maxDispX;
		touchPanel.min_y = info.minDispY;
		touchPanel.max_y = info.maxDispY;
	}
}

static void queue( sysEventType_t type, int a, int b ) {
	if ( head - tail == PENDING_EVENTS )
		return;
	pending[head++ % PENDING_EVENTS] = (sysEvent_t){ Sys_Milliseconds(), type, a, b, 0, NULL };
}

sysEvent_t Sys_GetEvent( void ) {
	Vita_SavePoll();
	if ( head != tail )
		return pending[tail++ % PENDING_EVENTS];
	return (sysEvent_t){ .evTime = Sys_Milliseconds(), .evType = SE_NONE };
}

static const struct { unsigned bit; int game, menu; } pad_buttons[] = {
	{ SCE_CTRL_START, K_ESCAPE, K_ESCAPE }, { SCE_CTRL_SELECT, K_TAB, K_TAB },
	{ SCE_CTRL_UP, 'c', K_UPARROW }, { SCE_CTRL_DOWN, 0, K_DOWNARROW },
	{ SCE_CTRL_LEFT, K_MWHEELUP, K_LEFTARROW }, { SCE_CTRL_RIGHT, K_MWHEELDOWN, K_RIGHTARROW },
	{ SCE_CTRL_CROSS, K_SPACE, K_ENTER }, { SCE_CTRL_CIRCLE, 'f', K_ESCAPE },
	{ SCE_CTRL_SQUARE, K_ENTER, K_JOY16 }, { SCE_CTRL_TRIANGLE, 0, K_ESCAPE },
	{ SCE_CTRL_LTRIGGER, K_MOUSE2, K_JOY9 }, { SCE_CTRL_RTRIGGER, K_MOUSE1, K_JOY10 },
	{ 1u << 24, K_SHIFT, 0 }
};
// Release the key that was pressed, even if a menu opened or suspend occurred in between.
static int held[sizeof( pad_buttons ) / sizeof( pad_buttons[0] )];
static unsigned previous;
static int wasGame;
#ifndef ALICE_DEVICE_TEST
static const int navKeys[4] = { K_UPARROW, K_DOWNARROW, K_LEFTARROW, K_RIGHTARROW };
static int navHeld[4];
static unsigned navStickMask;
static VitaNavRepeat navRepeat;
static VitaMenuCursor menuCursor;
static int lastCursorMs;
static int menuCursorVisible;
static int touchDown;
static int touchCursor;
static int touchId = -1;
static int crossMouse1;
static int mouse1Held;

static void clear_menu_cursor_state( void ) {
	if ( mouse1Held ) {
		queue( SE_KEY, K_MOUSE1, 0 );
		mouse1Held = 0;
	}
	touchDown = touchCursor = 0;
	touchId = -1;
	crossMouse1 = 0;
	lastCursorMs = 0;
	if ( menuCursorVisible ) {
		menuCursorVisible = 0;
		UI_SetVitaCursor( qfalse );
	}
}
#endif

void Vita_InputReset( void ) {
	for ( unsigned i = 0; i < sizeof( pad_buttons ) / sizeof( pad_buttons[0] ); ++i ) {
		if ( held[i] ) {
			queue( SE_KEY, held[i], 0 );
			held[i] = 0;
		}
	}
	if ( wasGame ) {
		queue( SE_JOYSTICK_AXIS, AXIS_SIDE, 0 );
		queue( SE_JOYSTICK_AXIS, AXIS_FORWARD, 0 );
		queue( SE_JOYSTICK_AXIS, AXIS_UP, 0 );
		queue( SE_JOYSTICK_AXIS, AXIS_ROLL, 0 );
	}
	previous = 0;
#ifndef ALICE_DEVICE_TEST
	for ( int d = 0; d < 4; ++d ) {
		if ( navHeld[d] ) {
			queue( SE_KEY, navHeld[d], 0 );
			navHeld[d] = 0;
		}
	}
	navStickMask = 0;
	vita_nav_repeat_reset( &navRepeat );
	clear_menu_cursor_state();
#endif
	CL_ResetInputTiming();
}

#ifndef ALICE_DEVICE_TEST
static int dialogInput;

void Vita_DialogInput( int active ) {
	Vita_InputReset();
	dialogInput = active ? 1 : 2;
}
#endif

void IN_Frame( void ) {
#ifndef ALICE_DEVICE_TEST
	// Eat a held answer, including a finger still on a native button.
	if ( dialogInput ) {
		SceCtrlData buttons;
		SceTouchData touch;
		if ( dialogInput == 1 ||
		     ( sceCtrlPeekBufferPositive( 0, &buttons, 1 ) > 0 && buttons.buttons ) ||
		     ( sceTouchPeek( SCE_TOUCH_PORT_FRONT, &touch, 1 ) > 0 && touch.reportNum ) ) return;
		dialogInput = 0;
	}
#endif
	if ( __atomic_load_n( &g_bIsBigSuspended, __ATOMIC_ACQUIRE ) )
		return;
	SceCtrlData pad = {0};
	if ( sceCtrlPeekBufferPositive( 0, &pad, 1 ) < 1 ) {
		pad.buttons = 0;
		pad.lx = pad.ly = pad.rx = pad.ry = 128;
	}
#ifdef ALICE_DEVICE_TEST
	extern void Vita_ExercisePad( SceCtrlData *pad );
	Vita_ExercisePad( &pad );
#endif
	int roqCut = cls.state == CA_CINEMATIC;
	int engineCut = cls.state == CA_ACTIVE && (cl.snap.ps.stats[STAT_CINEMATIC] & 1) && !cls.keyCatchers && !UI_MenuUp();
	int cut = roqCut || engineCut;
	int game = cls.state == CA_ACTIVE && !cls.keyCatchers && !cut && !UI_MenuUp();
	int menu = !game && !cut;
	int move[2] = {0}, look[2] = {0};
	unsigned down = pad.buttons & 0x00ffffffu;
	if ( game ) {
		float radius = vita_stick( pad.lx, pad.ly, 127 * 128, move );
#ifdef ALICE_DEVICE_TEST
		vita_stick( pad.rx, pad.ry, 32767, look );
#else
		vita_stick_look( pad.rx, pad.ry, 32767, look );
#endif
		if ( radius > 0 && cl_run && (radius >= .65f) != !!cl_run->integer )
			down |= 1u << 24;
	}
	if ( game || wasGame ) {
		queue( SE_JOYSTICK_AXIS, AXIS_SIDE, move[0] );
		queue( SE_JOYSTICK_AXIS, AXIS_FORWARD, move[1] );
		queue( SE_JOYSTICK_AXIS, AXIS_UP, look[0] );
		queue( SE_JOYSTICK_AXIS, AXIS_ROLL, look[1] );
	}
#ifndef ALICE_DEVICE_TEST
	if ( menu ) {
		int nowMs = Sys_Milliseconds();
		navStickMask = vita_stick_nav( pad.lx, pad.ly, navStickMask );
		unsigned navMask = navStickMask;
		if ( down & SCE_CTRL_UP )    navMask |= VITA_NAV_UP;
		if ( down & SCE_CTRL_DOWN )  navMask |= VITA_NAV_DOWN;
		if ( down & SCE_CTRL_LEFT )  navMask |= VITA_NAV_LEFT;
		if ( down & SCE_CTRL_RIGHT ) navMask |= VITA_NAV_RIGHT;

		unsigned navFire = vita_nav_repeat_update( &navRepeat, navMask, nowMs );
		for ( int d = 0; d < 4; ++d ) {
			unsigned bit = 1u << d;
			if ( navHeld[d] && !(navMask & bit) ) {
				queue( SE_KEY, navHeld[d], 0 );
				navHeld[d] = 0;
			}
			if ( navFire & bit ) {
				navHeld[d] = navKeys[d];
				queue( SE_KEY, navKeys[d], 1 );
			}
		}
		// Let ServiceEvents see the release at the original touch position.
		// On the following frame Cross should load, not click the tap again.
		int savePad = UI_VitaLoadSave() && !mouse1Held &&
		              ( touchCursor || ( down & ( SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_TRIANGLE ) ) );
		if ( ( navMask || savePad ) && menuCursorVisible ) {
			menuCursorVisible = 0;
			UI_SetVitaCursor( qfalse );
		}

		if ( in_guimouse && cls.glconfig.vidWidth > 0 && cls.glconfig.vidHeight > 0 ) {
			int vidW = cls.glconfig.vidWidth;
			int vidH = cls.glconfig.vidHeight;
			int border = ( UI_MenuActive() && !UI_ConsoleActive() ) ? (int)UI_GetWidthOffset() : 0;
			int minX = border;
			int maxX = vidW - border;
			if ( maxX < minX ) {
				minX = 0;
				maxX = vidW - 1;
			}
			if ( maxX >= vidW ) maxX = vidW - 1;

			SceTouchData touch;
			int hasTouch = 0;
			int rawX = 0, rawY = 0;
			if ( sceTouchPeek( SCE_TOUCH_PORT_FRONT, &touch, 1 ) > 0 && touch.reportNum > 0 ) {
				unsigned chosen = 0;
				if ( touchId >= 0 ) {
					for ( unsigned r = 0; r < touch.reportNum; ++r ) {
						if ( (int)touch.report[r].id == touchId ) {
							chosen = r;
							hasTouch = 1;
							break;
						}
					}
				}
				if ( !hasTouch ) {
					chosen = 0;
					touchId = (int)touch.report[0].id;
					hasTouch = 1;
				}
				rawX = touch.report[chosen].x;
				rawY = touch.report[chosen].y;
			} else {
				touchId = -1;
			}

			int dtMs = vita_cursor_dt_ms( nowMs, &lastCursorMs );
			if ( hasTouch ) {
				int tx = 0, ty = 0;
				vita_touch_to_ui( rawX, rawY, &touchPanel, vidW, vidH, &tx, &ty );
				vita_cursor_set( &menuCursor, tx, ty, minX, maxX, 0, vidH - 1 );
				CL_SetMousePos( (int)roundf( menuCursor.x ), (int)roundf( menuCursor.y ) );
				if ( !menuCursorVisible ) {
					menuCursorVisible = 1;
					UI_SetVitaCursor( qtrue );
				}
				touchDown = touchCursor = 1;
			} else {
				touchDown = 0;
				if ( !menuCursor.initialized ) {
					vita_cursor_set( &menuCursor, vidW / 2, vidH / 2, minX, maxX, 0, vidH - 1 );
					CL_SetMousePos( (int)roundf( menuCursor.x ), (int)roundf( menuCursor.y ) );
				}
				int dx = 0, dy = 0;
				if ( vita_cursor_step_stick( &menuCursor, pad.rx, pad.ry, dtMs,
				                             vidW, vidH, minX, maxX, &dx, &dy ) ) {
					touchCursor = 0;
					if ( !menuCursorVisible ) {
						CL_SetMousePos( (int)roundf( menuCursor.x ) - dx, (int)roundf( menuCursor.y ) - dy );
						menuCursorVisible = 1;
						UI_SetVitaCursor( qtrue );
					}
					if ( dx || dy ) {
						queue( SE_MOUSE, dx, dy );
					}
				}
			}

			if ( (down & SCE_CTRL_CROSS) && !(previous & SCE_CTRL_CROSS) && menuCursorVisible ) {
				crossMouse1 = 1;
			}
			if ( !(down & SCE_CTRL_CROSS) ) {
				crossMouse1 = 0;
			}
			int wantMouse1 = touchDown || crossMouse1;
			if ( wantMouse1 && !mouse1Held ) {
				queue( SE_KEY, K_MOUSE1, 1 );
				mouse1Held = 1;
			} else if ( !wantMouse1 && mouse1Held ) {
				queue( SE_KEY, K_MOUSE1, 0 );
				mouse1Held = 0;
			}
		} else {
			clear_menu_cursor_state();
		}
	} else {
		for ( int d = 0; d < 4; ++d ) {
			if ( navHeld[d] ) {
				queue( SE_KEY, navHeld[d], 0 );
				navHeld[d] = 0;
			}
		}
		navStickMask = 0;
		vita_nav_repeat_reset( &navRepeat );
		clear_menu_cursor_state();
	}
#else
	(void)menu;
#endif
	for ( unsigned i = 0; i < sizeof( pad_buttons ) / sizeof( pad_buttons[0] ); ++i ) {
		unsigned bit = pad_buttons[i].bit;
		if ( held[i] && ( !(down & bit) || wasGame != game ) ) {
			queue( SE_KEY, held[i], 0 );
			held[i] = 0;
		}
		if ( !(down & bit) || (previous & bit) ) continue;
#ifndef ALICE_DEVICE_TEST
		if ( menu && ( bit == SCE_CTRL_UP || bit == SCE_CTRL_DOWN ||
		               bit == SCE_CTRL_LEFT || bit == SCE_CTRL_RIGHT ) ) {
			continue;
		}
		if ( menu && bit == SCE_CTRL_CROSS && crossMouse1 ) {
			continue;
		}
#endif
		int key = game ? pad_buttons[i].game : pad_buttons[i].menu;
		if ( menu && bit == SCE_CTRL_SELECT && UI_VitaSelect() ) continue;
#ifndef ALICE_DEVICE_TEST
		if ( menu && bit == SCE_CTRL_TRIANGLE ) key = K_JOY13;
#endif
		VitaPadButton button = bit == SCE_CTRL_CROSS ? VITA_CROSS :
		                       bit == SCE_CTRL_TRIANGLE ? VITA_TRIANGLE :
		                       bit == SCE_CTRL_START ? VITA_START : VITA_OTHER;
		VitaPadAction action = vita_pad_action( button, roqCut, engineCut, game );
		if ( action == VITA_SKIP ) {
			Cbuf_AddText( "skipcinematic\n" );
			key = 0;
		} else if ( action == VITA_ESCAPE ) {
			key = K_ESCAPE;
		} else if ( action == VITA_CENTER ) {
			if ( cl.snap.ps.pm_type == PM_DEAD ) {
				key = K_ENTER;
			} else {
				Cbuf_AddText( "centerview\n" );
			}
		}
		if ( game && bit == SCE_CTRL_DOWN ) Cbuf_AddText( "use knife\n" );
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
