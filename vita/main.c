#include <psp2/io/fcntl.h>
#include <psp2/kernel/threadmgr.h>
#ifdef ALICE_NATIVE_GXM
#include <psp2/power.h>
#include "gxm/device.h"
#include "save.h"
#endif
#ifdef ALICE_DEVICE_TEST
#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include "timing.h"
#endif
#include "q_shared.h"
#include "client.h"
#ifdef ALICE_DEVICE_TEST
#include "trial.h"
#endif

unsigned int _newlib_heap_size_user = 192 * 1024 * 1024;
extern void Vita_OpenLog( void );
extern unsigned Vita_PresentCount( void );
#ifdef ALICE_DEVICE_TEST
static int target = 30;
#endif

int Vita_FrameLimit( int fps, int fallback ) {
#ifdef ALICE_NATIVE_GXM
#ifdef ALICE_DEVICE_TEST
	fps = target;
#endif
	int period = fps == 30 ? 2 : (fps == 60 ? 1 : 0);
	if ( gxm_pace( cls.state == CA_ACTIVE && cl.snap.valid ? period : 0 ) )
		return 1;
#endif
	return fallback;
}

#ifdef ALICE_NATIVE_GXM
// Same process-level requests as Looking Glass. Report the effective values
// separately so a system override never passes for a measurement at this profile.
static void log_clocks( const char *phase ) {
	char line[192];
	snprintf( line, sizeof( line ), "CLOCKS: phase=%s arm=%d bus=%d gpu=%d xbar=%d battery=%d ac=%d charging=%d remaining=%d\n",
	          phase, scePowerGetArmClockFrequency(), scePowerGetBusClockFrequency(),
	          scePowerGetGpuClockFrequency(), scePowerGetGpuXbarClockFrequency(),
	          scePowerGetBatteryLifePercent(), scePowerIsPowerOnline(),
	          scePowerIsBatteryCharging(), scePowerGetBatteryRemainCapacity() );
	Sys_Print( line );
}

static void startup_clocks( void ) {
	char line[128];
	int arm = scePowerSetArmClockFrequency( 444 );
	int bus = scePowerSetBusClockFrequency( 222 );
	int gpu = scePowerSetGpuClockFrequency( 222 );
	int xbar = scePowerSetGpuXbarClockFrequency( 166 );
	snprintf( line, sizeof( line ), "CLOCKS: set_rc=%d,%d,%d,%d\n", arm, bus, gpu, xbar );
	Sys_Print( line );
	log_clocks( "startup" );
}
#endif

#ifdef ALICE_DEVICE_TEST
// Time completed engine frames, not GPU commands or the simulation clock.
enum { MAX_SAMPLES = 1280 };
static unsigned intervals[MAX_SAMPLES], sampleCount;
static GxmTiming timing[MAX_SAMPLES];
static VitaFrameCost costs[MAX_SAMPLES];
static uint64_t activeStart, previous;
static int exercise, trial;
static unsigned motionCount, lastPresent, segment;
static char *pending;
static struct { unsigned msec; vec3_t pos, view; } motion[26];

// One process can visit several real levels. Drain before each transition,
// measure each level independently, and take input through the real pad path.
static void next_segment( char map[MAX_QPATH] ) {
	char *name = pending;
	pending = strchr( name, ',' );
	if ( pending ) *pending++ = '\0';
	target = 30;
	if ( !strncmp( name, "60-", 3 ) ) {
		target = 60;
		name += 3;
	}
	int trace = !strncmp( name, "trace-", 6 );
	if ( trace ) name += 6;
	exercise = !strncmp( name, "walk-", 5 );
	if ( exercise ) name += 5;
	size_t n = strspn( name, "abcdefghijklmnopqrstuvwxyz0123456789_" );
	if ( !n || n >= MAX_QPATH - 9 || name[n] || segment >= 48 )
		Sys_Error( "Invalid benchmark segment" );
	Q_strncpyz( map, name, MAX_QPATH );
	Vita_TraceDetails( trace );
	lastPresent = motionCount = sampleCount = 0;
	activeStart = previous = 0;
	++segment;
}

static void read_scenario( char map[MAX_QPATH] ) {
	SceUID fd = sceIoOpen( VITA_DATA_DIR "/bench-map", SCE_O_RDONLY, 0 );
	if ( fd < 0 )
		return;
	static char request[1024];
	int bytes = sceIoRead( fd, request, sizeof( request ) );
	sceIoClose( fd );
	if ( bytes <= 0 || bytes >= (int)sizeof( request ) || memchr( request, 0, bytes ) )
		Sys_Error( "Invalid benchmark request size" );
	trial = Vita_TrialInit( request, map );
	if ( trial ) return;
	pending = request;
	if ( !strncmp( request, "tour-", 5 ) ) pending += 5;
	else if ( strchr( request, ',' ) ) Sys_Error( "Expected a single level" );
	next_segment( map );
}

// Feed the regular pad translation and local game commands. Never teleport
// the player or write the camera, simulation clock or player state.
void Vita_ExercisePad( SceCtrlData *pad ) {
	if ( trial ) {
		Vita_TrialPad( pad );
		return;
	}
	if ( !exercise || !activeStart )
		return;
	unsigned ms = (unsigned)((sceKernelGetProcessTimeWide() - activeStart) / 1000);
	if ( ms < 5000 )
		return;
	if ( ms < 10300 || (ms >= 13800 && ms < 17700) )
		pad->ly = 0;
	if ( (ms >= 6800 && ms < 7100) || (ms >= 14800 && ms < 15100) )
		pad->buttons |= SCE_CTRL_CROSS;
	if ( ms >= 10500 && ms < 11600 )
		pad->lx = 0;
	if ( ms >= 12000 && ms < 12400 )
		pad->rx = 204;
	if ( ms >= 18000 && ms < 18500 )
		pad->buttons |= SCE_CTRL_RTRIGGER;
	if ( ms >= 19000 && ms < 20500 )
		pad->ly = 255;
	if ( ms >= 21200 && ms < 21600 )
		pad->rx = 52;
}

static int measure_frame( void ) {
	unsigned presented = Vita_PresentCount();
	uint64_t now = sceKernelGetProcessTimeWide();
	if ( !activeStart ) {
		activeStart = now;
		log_clocks( "active" );
		Vita_TimeScene( 1 );
	}
	if ( exercise && motionCount < sizeof( motion ) / sizeof( motion[0] ) &&
	     now - activeStart >= motionCount * 1000000u ) {
		motion[motionCount].msec = (unsigned)((now - activeStart) / 1000);
		VectorCopy( cl.snap.ps.origin, motion[motionCount].pos );
		VectorCopy( cl.snap.ps.viewangles, motion[motionCount].view );
		++motionCount;
	}
	if ( now - activeStart >= 5000000 && presented != lastPresent ) {
		if ( previous ) {
			costs[sampleCount] = vita_cost;
			timing[sampleCount] = gxm_last_timing;
			intervals[sampleCount++] = (unsigned)( now - previous );
		}
		previous = now;
	}
	lastPresent = presented;
	if ( now - activeStart < 25000000 && sampleCount < sizeof( intervals ) / sizeof( intervals[0] ) )
		return 0;
	if ( !sampleCount )
		Sys_Error( "No active frame intervals" );
	if ( gxm_drain_display() < 0 )
		Sys_Error( "Display queue failed" );
	log_clocks( "end" );
	Vita_TimeScene( 0 );
	for ( unsigned i = 0; i < motionCount; ++i )
		Com_Printf( "MOTION: ms=%u pos=%.2f,%.2f,%.2f view=%.2f,%.2f\n", motion[i].msec,
		            motion[i].pos[0], motion[i].pos[1], motion[i].pos[2],
		            motion[i].view[0], motion[i].view[1] );
	for ( unsigned i = 0; i < sampleCount; ++i ) {
		VitaFrameCost *cost = &costs[i];
		Com_Printf( "DEVICE: interval_us=%u scene_us=%u finish_us=%u queue_us=%u vb=%u idle_us=%u scan_us=%u "
		            "sv=%u cl=%u scr=%u bk=%u snd=%u log=%u view=%u world=%u ref=%u read=%u slow=%u file=%s\n",
		            intervals[i], timing[i].scene_us, timing[i].finish_us, timing[i].queue_us,
		            gxm_display_interval( timing[i].submission ), timing[i].idle_us,
		            gxm_display_time( timing[i].submission ), cost->server, cost->client, cost->screen,
		            cost->backend, cost->audio, cost->log, cost->view, cost->world, cost->scene,
		            cost->reads, cost->longest, cost->file );
		if ( cost->count )
			Com_Printf( "DETAIL: i=%u brush=%u tiki=%u skel=%u mesh=%u batch=%u sky=%u draw=%u n=%u "
			            "snapshot=%u predict=%u entities=%u temp=%u marks=%u beams=%u "
			            "face=%u grid=%u tris=%u poly=%u sprite=%u pack=%u "
			            "begin=%u light=%u transform=%u orient=%u flares=%u shadow=%u swap=%u "
			            "added=%u addedsp=%u nsprite=%u nface=%u ngrid=%u\n",
			            i, cost->brush, cost->tiki, cost->skel, cost->mesh, cost->batch,
			            cost->sky, cost->draw, cost->count,
			            cost->snapshot, cost->predict, cost->entities, cost->temp, cost->marks, cost->beams,
			            cost->face, cost->grid, cost->triangles, cost->poly, cost->sprite, cost->pack,
			            cost->begin, cost->light, cost->transform, cost->orient, cost->flares, cost->shadow,
			            cost->swap, cost->add_entity, cost->add_sprite,
			            cost->count_sprite, cost->count_face, cost->count_grid );
	}
	return 1;
}
#endif

static int run_engine( SceSize length, void *arg ) {
	static char startup[1024] =
		"+set r_mode -1 +set r_primitives 2 +set r_smp 0 +set r_supersample 1 "
		"+set r_ignoreGLErrors 1 +set com_maxfps 30 +set com_introplayed 1";
#ifdef ALICE_DEVICE_TEST
	char map[MAX_QPATH] = "hatter1";
	const int test = 0;
	read_scenario( map );
	strcat( startup, " +set developer 1" );
#else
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
#endif
	Loc_Init();
	Sys_Print( "VITA: Com_Init\n" );
	Com_Init( startup );
	Sys_Print( "VITA: S_Init\n" );
	S_Init( qtrue );
#ifdef ALICE_DEVICE_TEST
start_segment:
	if ( segment )
		Com_Printf( "SEGMENT: id=%u target=%d walk=%d\n", segment, target, exercise );
#endif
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
#ifdef ALICE_DEVICE_TEST
			if ( frame > ( trial ? 24000 : 2400 ) )
#else
			if ( frame > 600 )
#endif
				Sys_Error( "Timed out waiting for active snapshots, state=%d", cls.state );
			if ( cls.state != CA_ACTIVE || !cl.snap.valid )
				continue;
#ifdef ALICE_DEVICE_TEST
			if ( trial ) {
				if ( !snapshots++ ) log_clocks( "active" );
				if ( !Vita_TrialFrame() ) continue;
				if ( gxm_drain_display() < 0 ) Sys_Error( "Trial display failed" );
				log_clocks( "end" );
				S_Shutdown( qtrue );
				Sys_Quit();
			}
			int done = measure_frame();
#endif
			if ( cl.snap.serverTime > lastTime ) {
				lastTime = cl.snap.serverTime;
				if ( !snapshots ) {
					firstPresent = Vita_PresentCount();
					firstTime = lastTime;
				}
				++snapshots;
#ifdef ALICE_DEVICE_TEST
				if ( snapshots == 1 )
#endif
					Com_Printf( "VITA: active snapshot %d time=%d entities=%d\n",
					            cl.snap.messageNum, lastTime, cl.snap.numEntities );
			}
#ifdef ALICE_DEVICE_TEST
			if ( !done )
				continue;
			if ( snapshots < 30 || lastTime - firstTime < 5000 )
				Sys_Error( "Simulation did not progress" );
#else
			// Some maps start with a multi-second fade from black.
			if ( snapshots < 30 || lastTime - firstTime < 5000 )
				continue;
#endif
		} else if ( frame < 12 ) {
			continue;
		}
		unsigned presented = Vita_PresentCount() - firstPresent;
		if ( !presented )
			Sys_Error( "No display submissions" );
		Com_Printf( "VITA: %u frames complete, %u presents, %d snapshots\n", frame, presented, snapshots );
#ifdef ALICE_DEVICE_TEST
		if ( pending ) {
			next_segment( map );
			goto start_segment;
		}
#endif
		S_Shutdown( qtrue );
		Sys_Quit();
	}
}

int main( void ) {
	Vita_OpenLog();
#ifdef ALICE_NATIVE_GXM
	startup_clocks();
	Vita_SaveInit( gxm_copy_display );
#endif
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
