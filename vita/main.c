#include <psp2/io/fcntl.h>
#include <psp2/kernel/threadmgr.h>
#include "q_shared.h"
#include "client.h"

unsigned int _newlib_heap_size_user = 192 * 1024 * 1024;
extern void Vita_OpenLog( void );
extern unsigned Vita_PresentCount( void );

static int run_engine( SceSize length, void *arg ) {
	static char startup[1024] =
		"+set r_mode -1 +set r_primitives 2 +set r_smp 0 +set r_supersample 1 "
		"+set r_ignoreGLErrors 1 +set com_maxfps 30 +set com_introplayed 1";
	// Only the isolated runner adds this marker after unpacking the VPK.
	char map[MAX_QPATH] = { 0 };
	SceUID test = sceIoOpen( "app0:boot-test", SCE_O_RDONLY, 0 );
	if ( test >= 0 ) {
		int n = sceIoRead( test, map, sizeof( map ) - 1 );
		sceIoClose( test );
		if ( n < 0 || strspn( map, "abcdefghijklmnopqrstuvwxyz0123456789_" ) != n )
			Sys_Error( "Invalid boot test level" );
		if ( n )
			strcat( startup, " +set developer 1" );
	}
	Loc_Init();
	Sys_Print( "VITA: Com_Init\n" );
	Com_Init( startup );
	Sys_Print( "VITA: S_Init\n" );
	S_Init( qtrue );
	if ( map[0] ) {
		Com_Printf( "VITA: starting map %s\n", map );
		Cbuf_AddText( va( "map %s\n", map ) );
	}
	int snapshots = 0, firstTime = 0, lastTime = -1;
	unsigned firstPresent = Vita_PresentCount();
	for ( unsigned frame = 1; ; ++frame ) {
		Com_Frame();
		if ( test < 0 )
			continue;
		if ( frame == 1 )
			Sys_Print( "VITA: first Com_Frame returned\n" );
		if ( map[0] ) {
			if ( frame > 600 )
				Sys_Error( "Timed out waiting for active snapshots, state=%d", cls.state );
			if ( cls.state != CA_ACTIVE || !cl.snap.valid || cl.snap.serverTime <= lastTime )
				continue;
			lastTime = cl.snap.serverTime;
			if ( !snapshots ) {
				firstPresent = Vita_PresentCount();
				firstTime = lastTime;
			}
			Com_Printf( "VITA: active snapshot %d time=%d entities=%d\n",
			            cl.snap.messageNum, lastTime, cl.snap.numEntities );
			// Some maps start with a multi-second fade from black.
			if ( ++snapshots < 30 || lastTime - firstTime < 5000 )
				continue;
		} else if ( frame < 12 ) {
			continue;
		}
		unsigned presented = Vita_PresentCount() - firstPresent;
		if ( !presented )
			Sys_Error( "No display submissions" );
		Com_Printf( "VITA: %u frames complete, %u presents, %d snapshots\n", frame, presented, snapshots );
		S_Shutdown( qtrue );
		Sys_Quit();
	}
}

int main( void ) {
	Vita_OpenLog();
	Sys_Print( "VITA: entered main\n" );
	// Map loading nests large stack frames (patch subdivision alone uses 187 KB).
	SceUID engine = sceKernelCreateThread( "AliceEngine", run_engine, 0x10000100,
	                                       2 * 1024 * 1024, 0, 0, NULL );
	if ( engine < 0 )
		Sys_Error( "Could not create engine thread: %x", engine );
	int result = sceKernelStartThread( engine, 0, NULL );
	if ( result < 0 )
		Sys_Error( "Could not start engine thread: %x", result );
	if ( sceKernelWaitThreadEnd( engine, &result, NULL ) < 0 )
		Sys_Error( "Could not wait for engine thread" );
	sceKernelDeleteThread( engine );
	return result;
}
