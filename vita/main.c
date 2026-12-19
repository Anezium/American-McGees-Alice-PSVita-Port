#include <psp2/io/fcntl.h>
#include <psp2/kernel/threadmgr.h>
#ifdef ALICE_NATIVE_GXM
#include <psp2/ctrl.h>
#include <psp2/power.h>
#include "gxm/device.h"
#ifndef ALICE_DEVICE_TEST
#include "updater/native.h"
extern int UI_VitaUpdateMenu( void );
extern int UI_VitaGameOptions( void );
#endif
#include "gxm/pacing.h"
#include "save.h"
#endif
#ifdef ALICE_DEVICE_TEST
#include <psp2/kernel/processmgr.h>
#include "timing.h"
#endif
#include "q_shared.h"
#include "client.h"
#include "keycodes.h"
#include "pad.h"
#ifdef ALICE_DEVICE_TEST
#include "trial.h"
#include "bg_public.h"
#endif

unsigned int _newlib_heap_size_user = 192 * 1024 * 1024;
extern void Vita_OpenLog( void );
extern void Vita_LogTick( void );
extern void Vita_InputReset( void );
extern int UI_VitaSelect( void );
extern unsigned Vita_PresentCount( void );
extern int g_bIsBigSuspended;
#ifdef ALICE_DEVICE_TEST
static int target = 30;
#elif defined(ALICE_NATIVE_GXM)
static int halfRefresh;
static cvar_t *vita_fps;
#endif

int Vita_FrameLimit( int fps, int fallback ) {
#ifdef ALICE_NATIVE_GXM
#ifdef ALICE_DEVICE_TEST
	fps = target;
#else
	// Override only gameplay pacing. Leave the user's saved frame limit,
	// movie clock, and the menu frame limiter untouched.
	int requested = vita_resolve_fps( vita_fps ? vita_fps->integer : 60, halfRefresh );
	fps = pace_game_rate( fps, requested == 30 );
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
#ifdef ALICE_DEVICE_TEST
	unsigned pages, chains, trimmed, overflow;
	gxm_texture_stats( &pages, &chains, &trimmed, &overflow );
	snprintf( line, sizeof(line), "GXM TEXTURES: peak_pages=%u chains=%u trimmed=%u overflow_pages=%u\n",
	          pages, chains, trimmed, overflow );
	Sys_Print( line );
#endif
	snprintf( line, sizeof( line ), "CLOCKS: phase=%s arm=%d bus=%d gpu=%d xbar=%d battery=%d ac=%d charging=%d remaining=%d\n",
	          phase, scePowerGetArmClockFrequency(), scePowerGetBusClockFrequency(),
	          scePowerGetGpuClockFrequency(), scePowerGetGpuXbarClockFrequency(),
	          scePowerGetBatteryLifePercent(), scePowerIsPowerOnline(),
	          scePowerIsBatteryCharging(), scePowerGetBatteryRemainCapacity() );
	Sys_Print( line );
}

static void apply_clocks( const char *phase ) {
	char line[128];
	int arm = scePowerSetArmClockFrequency( 444 );
	int bus = scePowerSetBusClockFrequency( 222 );
	int gpu = scePowerSetGpuClockFrequency( 222 );
	int xbar = scePowerSetGpuXbarClockFrequency( 166 );
	snprintf( line, sizeof( line ), "CLOCKS: set_rc=%d,%d,%d,%d\n", arm, bus, gpu, xbar );
	Sys_Print( line );
	log_clocks( phase );
}

static void startup_clocks( void ) {
	apply_clocks( "startup" );
}

static SceUID powerCb = -1;

static int power_callback( int notifyId, int notifyCount, int powerInfo, void *userData ) {
	(void)notifyId;
	(void)notifyCount;
	(void)userData;
	if ( powerInfo & ( SCE_POWER_CB_SYSTEM_SUSPEND | SCE_POWER_CB_APP_SUSPEND |
	                   SCE_POWER_CB_THERMAL_SUSPEND | SCE_POWER_CB_LOW_BATTERY_SUSPEND ) ) {
		__atomic_store_n( &g_bIsBigSuspended, 1, __ATOMIC_RELEASE );
		Vita_InputReset();
		gxm_on_suspend();
		Sys_Print( "VITA: power suspend\n" );
	}
	if ( powerInfo & ( SCE_POWER_CB_SYSTEM_RESUMING | SCE_POWER_CB_APP_RESUMING ) ) {
		__atomic_store_n( &g_bIsBigSuspended, 1, __ATOMIC_RELEASE );
	}
	if ( powerInfo & ( SCE_POWER_CB_SYSTEM_RESUME | SCE_POWER_CB_APP_RESUME |
	                   SCE_POWER_CB_AFTER_SYSTEM_RESUME ) ) {
		__atomic_store_n( &g_bIsBigSuspended, 0, __ATOMIC_RELEASE );
		gxm_on_resume();
		apply_clocks( "resume" );
		Vita_InputReset();
		Sys_Print( "VITA: power resume complete\n" );
	}
	return 0;
}

static void register_power_callback( void ) {
	if ( powerCb >= 0 )
		return;
	powerCb = sceKernelCreateCallback( "AlicePowerCb", 0, power_callback, NULL );
	if ( powerCb < 0 ) {
		Sys_Print( "VITA: sceKernelCreateCallback failed\n" );
		return;
	}
	if ( scePowerRegisterCallback( powerCb ) < 0 ) {
		sceKernelDeleteCallback( powerCb );
		powerCb = -1;
		Sys_Print( "VITA: scePowerRegisterCallback failed\n" );
	}
}

static void unregister_power_callback( void ) {
	if ( powerCb < 0 )
		return;
	scePowerUnregisterCallback( powerCb );
	sceKernelDeleteCallback( powerCb );
	powerCb = -1;
}
#endif

#ifdef ALICE_DEVICE_TEST
// Time completed engine frames, not GPU commands or the simulation clock.
enum { MAX_SAMPLES = 1280 };
static unsigned intervals[MAX_SAMPLES], sampleCount;
static enum { NO_ROUTE, SWEEP, APPROACH, QUICK_TURNS } cameraRoute;
static GxmTiming timing[MAX_SAMPLES];
static VitaFrameCost costs[MAX_SAMPLES];
static uint64_t activeStart, previous, windowStart;
static unsigned cutSamples, deadSamples, switchedSamples;
static char expectedMap[MAX_QPATH];
// Preserve the entry hitch separately from the control window. No logging
// in the hot path and no extra fence while the opening is running.
static struct {
	unsigned tick, submission, work, server, screen, read, log, cut;
} opening[7300];
static unsigned openingCount;
static int exercise, fight, trial, firstServerTime, bridge, reachedClock, forest;
static int descent, queen, queenScene, burrow;
static unsigned bend;
// Straight-line test input walks off the first ledge in some levels.
// Follow a section of the entry route in both directions. The server
// still owns movement, collision, damage and camera control.
static const struct routeLeg {
	const char *map;
	unsigned axis;
	int begin, end, strafe, swim, jumpUntil, lane;
} legs[] = {
	{ "fortress1", 0, -4480, -3980 },
	{ "skool1",    1,  3535,  3330 },
	{ "potears1",  0, -3610, -2960 },
	{ "rchess1",   1,   965,   801 },
	{ "jlair1",    0, -4470, -3540 },
	{ "tower1",    1,  1270,  1420, 1 },
	{ "tower2",    1,  2380,  2290, 0, 1 },
	{ "hedge3",    1, -7120, -6840 },
	{ "grounds1",  0,  -905,  -425, 0, 0, -850, -145 },
	{ "grounds2",  1,  -230,   380 },
	{ "facade",    1,  1410,   710 },
	{ "keep",      1,   540,   830 }
};
static const struct routeLeg *leg;
static int returning;
static unsigned motionCount, lastPresent, segment;
static char *pending;
static struct { unsigned msec; vec3_t pos, view, actor; int health, boss, cut, actorNum, anim; } motion[145];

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
	fight = !strncmp( name, "fight-", 6 );
	cameraRoute = NO_ROUTE;
	if ( !strncmp( name, "approach-", 9 ) ) cameraRoute = APPROACH;
	else if ( !strncmp( name, "turn-", 5 ) ) cameraRoute = QUICK_TURNS;
	else if ( !strncmp( name, "sweep-", 6 ) ) cameraRoute = SWEEP;
	exercise = fight || cameraRoute || !strncmp( name, "walk-", 5 );
	if ( exercise ) name = strchr( name, '-' ) + 1;
	size_t n = strspn( name, "abcdefghijklmnopqrstuvwxyz0123456789_" );
	if ( !n || n >= MAX_QPATH - 9 || name[n] || segment >= 48 )
		Sys_Error( "Invalid benchmark segment" );
	Q_strncpyz( map, name, MAX_QPATH );
	if ( cameraRoute && strcmp( map, "fortress1" ) )
		Sys_Error( "No camera sweep for that map" );
	Com_sprintf( expectedMap, sizeof(expectedMap), "maps/%s.bsp", map );
	// A bare map command starts at the return from Beyond the Wall.
	if ( cameraRoute ) Q_strncpyz( map, "fortress1$fortress1_start1", MAX_QPATH );
	if ( fight && strcmp(map, "hatter2") && strcmp(map, "jlair2") )
		Sys_Error( "No arena route for that map" );
	bridge = fight && !strcmp(map, "hatter2");
	forest = exercise && !strcmp(map, "wforest");
	descent = exercise && !strcmp(map, "garden3");
	queen = exercise && !strcmp(map, "qlair");
	burrow = exercise && !strcmp(map, "centipede2");
	queenScene = 0;
	bend = 0;
	leg = NULL;
	returning = 0;
	if ( exercise )
		for ( unsigned i = 0; i < sizeof(legs) / sizeof(*legs); ++i )
			if ( !strcmp(legs[i].map, map) ) leg = &legs[i];
	reachedClock = 0;
	Vita_TraceDetails( trace );
	lastPresent = motionCount = sampleCount = 0;
	activeStart = previous = windowStart = 0;
	cutSamples = deadSamples = switchedSamples = openingCount = 0;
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

static const entityState_t *arena_actor( void ) {
	for ( int i = 0; i < cl.snap.numEntities; ++i ) {
		const entityState_t *actor = &cl.parseEntities[(cl.snap.parseEntitiesNum + i) & (MAX_PARSE_ENTITIES - 1)];
		if ( actor->modelindex <= 0 || actor->modelindex >= MAX_MODELS ) continue;
		const char *model = cl.gameState.stringData + cl.gameState.stringOffsets[CS_MODELS + actor->modelindex];
		if ( strstr(model, burrow ? "c_centipede" : bridge ? "c_madhatter" : "c_jabberwock") ) return actor;
	}
	return NULL;
}

static int stick_byte( float delta ) {
	return delta <= -128 ? 0 : delta >= 127 ? 255 : (int)(128.5f + delta);
}

static int turn_stick( float degrees ) {
	// Use a soft dead zone to avoid chasing the last usercmd in flight.
	if ( fabsf(degrees) < 3 ) return 128;
	return stick_byte( copysignf(24, degrees) + 4 * degrees );
}

static void face_opponent( SceCtrlData *pad ) {
	// The path above the void is defined in the starting camera's axes.
	// Convert the left stick into the current view before steering the
	// right stick. The normal client still chooses turn speed and aim.
	float yaw = cl.snap.ps.viewangles[YAW];
	float angle = DEG2RAD(yaw - (bridge ? 90 : 0));
	float cs = cosf(angle), sn = sinf(angle);
	float side = pad->lx - 128, forward = 128 - pad->ly;
	pad->lx = stick_byte( cs * side + sn * forward );
	pad->ly = stick_byte( sn * side - cs * forward );
	const entityState_t *actor = arena_actor();
	if ( !actor || (bridge && actor->netorigin[2] > 315) ) return;
	vec3_t to;
	VectorSubtract( actor->netorigin, cl.snap.ps.origin, to );
	float range = sqrtf(to[0]*to[0] + to[1]*to[1]);
	if ( range < 20 ) return;
	float desired = RAD2DEG(atan2f(to[1], to[0]));
	pad->rx = turn_stick( AngleSubtract(yaw, desired) );
	// Track the airborne target without swinging the camera on each jump.
	float height = burrow ? cl.snap.ps.origin[2] + 30 : bridge ? 0 : 64;
	float pitch = -RAD2DEG(atan2f(actor->netorigin[2] - height, range));
	pad->ry = turn_stick( AngleSubtract(pitch, cl.snap.ps.viewangles[PITCH]) );
}

// Steer around the downhill turns in the marble chase. These are XY
// steering goals only. The client handles all turning, sliding and impacts.
static void run_descent( SceCtrlData *pad ) {
	static const short path[][2] = {
		{ -1730, 2070 }, { -1420, 2150 }, { -1110, 2100 }, { -875, 1850 },
		{ -810, 1570 }, { -890, 1260 }, { -1090, 1040 }, { -1380, 985 },
		{ -1660, 1010 }, { -1940, 1130 }, { -2140, 1330 }, { -2230, 1590 },
		{ -2240, 1880 }, { -2110, 2160 }, { -1880, 2340 }, { -1580, 2500 },
		{ -1220, 2610 }, { -900, 2820 }, { -640, 3060 }, { -380, 3010 },
		{ -130, 2900 }, { 80, 2710 }, { 490, 2540 }
	};
	while ( bend < sizeof(path)/sizeof(path[0]) ) {
		float x = path[bend][0] - cl.snap.ps.origin[0];
		float y = path[bend][1] - cl.snap.ps.origin[1];
		if ( x*x + y*y < 88*88 ) { ++bend; continue; }
		float turn = AngleSubtract( cl.snap.ps.viewangles[YAW], RAD2DEG(atan2f(y, x)) );
		pad->lx = stick_byte( 127*sinf(DEG2RAD(turn)) );
		pad->ly = stick_byte( -127*cosf(DEG2RAD(turn)) );
		pad->rx = turn_stick( turn );
		return;
	}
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
	// Own both axes during scripted walks. A small resting offset on the
	// unused axis passes the radial dead zone when the other is held full
	// scale, enough to push Alice off the tower over twenty seconds.
	pad->lx = pad->ly = pad->rx = pad->ry = 128;
	pad->buttons = 0;
	if ( fight ) {
		int elapsed = cl.snap.serverTime - firstServerTime;
		if ( elapsed < 0 || cl.snap.ps.pm_type == PM_DEAD ) return;
		if ( cl.snap.ps.stats[STAT_CINEMATIC] & 1 ) {
			// A second Escape within a second opens the pause menu.
			if ( elapsed >= 1500 && elapsed < 1700 ) pad->buttons = SCE_CTRL_TRIANGLE;
			return;
		}
		// Traverse the bridge, then strafe in the arena. Only use the
		// normal controls. Snapshot health records whether combat began.
		if ( bridge ) {
			// The Cheshire Cat trigger is on the centre of the dial.
			if ( !reachedClock ) {
				if ( cl.snap.ps.origin[1] < 155 ) pad->ly = 0;
				else reachedClock = elapsed;
				return;
			}
			if ( elapsed - reachedClock < 2200 ) return;
			// Circle the dial under fire. A radial correction keeps the
			// path clear of the edge after knockback. face_opponent then
			// rotates this world-space movement into the camera's axes.
			float x = cl.snap.ps.origin[0] - 5664.f;
			float y = cl.snap.ps.origin[1] - 160.f;
			float radius = sqrtf(x*x + y*y);
			if ( radius < 80 ) {
				pad->ly = 255;
				pad->lx = 0;
			} else {
				// Turn inward as the boss approaches. A blow at the
				// outer rim can throw Alice clear of the clock.
				float target = 305.f;
				const entityState_t *enemy = arena_actor();
				if ( enemy ) {
					float dx = enemy->netorigin[0] - cl.snap.ps.origin[0];
					float dy = enemy->netorigin[1] - cl.snap.ps.origin[1];
					float distance = sqrtf(dx*dx + dy*dy);
					if ( distance < 250.f ) target -= (250.f - distance) * .55f;
				}
				float correction = (target - radius) / 80.f;
				float dx = y + x * correction;
				float dy = -x + y * correction;
				float scale = 127.f / sqrtf(dx*dx + dy*dy);
				pad->lx = stick_byte( dx * scale );
				pad->ly = stick_byte( -dy * scale );
			}
		} else {
			// Circle the spawn point instead of waiting at the corners.
			// A timed reversal into the boss can pin Alice to the ledge.
			float x = cl.snap.ps.origin[0] + 848.f;
			float y = cl.snap.ps.origin[1] - 416.f;
			float radius = sqrtf(x*x + y*y);
			if ( radius < 85.f ) {
				pad->ly = pad->lx = 255;
			} else {
				float correction = (381.f - radius) / 95.f;
				float dx = y + x * correction;
				float dy = -x + y * correction;
				float scale = 127.f / sqrtf(dx*dx + dy*dy);
				pad->lx = stick_byte( -dy * scale );
				pad->ly = stick_byte( -dx * scale );
			}
		}
		face_opponent( pad );
		if ( elapsed % 1000 < 700 ) pad->buttons = SCE_CTRL_RTRIGGER;
		if ( bridge && elapsed % 3700 < 160 && cl.snap.ps.origin[2] < 30 )
			pad->buttons |= SCE_CTRL_CROSS;
		return;
	}
	if ( !windowStart ) {
		// One regular skip request. On unskippable sequences keep
		// waiting for player control, without opening the pause menu.
		int elapsed = cl.snap.serverTime - firstServerTime;
		// The Queen's opening is triggered by walking up to the throne.
		// Cross the trigger and let the scene finish before sampling.
		if ( queen && elapsed >= 3500 ) {
			if ( cl.snap.ps.stats[STAT_CINEMATIC] & 1 ) queenScene = 1;
			else if ( !queenScene ) pad->ly = 0;
			return;
		}
		if ( (cl.snap.ps.stats[STAT_CINEMATIC] & 1) && elapsed >= 1500 && elapsed < 1700 )
			pad->buttons = SCE_CTRL_TRIANGLE;
		return;
	}
	if ( cameraRoute ) {
		// Record actual angles since the stick lags the requested yaw.
		unsigned elapsed = (unsigned)((sceKernelGetProcessTimeWide() - windowStart) / 1000);
		if ( cameraRoute == QUICK_TURNS ) {
			// Cross the angle where the remote portal view becomes active.
			unsigned phase = elapsed % 2600;
			float yaw = phase >= 700 && phase < 1700 ? 105.f : 180.f;
			pad->rx = turn_stick( AngleSubtract( cl.snap.ps.viewangles[YAW], yaw ) );
			pad->ry = turn_stick( AngleSubtract( 0.f, cl.snap.ps.viewangles[PITCH] ) );
			return;
		}
		if ( elapsed < 4000 ) {
			// After the airship drops Alice she faces west. Line up
			// with the narrow doorway, then strafe north through it.
			if ( cameraRoute == APPROACH ) {
				float dx = cl.snap.ps.origin[0] + 3524.f;
				if ( fabsf(dx) > 4.f )
					pad->ly = stick_byte( -copysignf( 28.f + 1.6f * fabsf(dx), dx ) );
				if ( fabsf(dx) < 22.f && cl.snap.ps.origin[1] < 2420.f ) pad->lx = 255;
			}
			return;
		}
		elapsed -= 4000;
		float yaw = 180.f + (elapsed % 8000) * (360.f / 8000);
		float pitch = elapsed < 8000 ? 0.f : -25.f;
		pad->rx = turn_stick( AngleSubtract( cl.snap.ps.viewangles[YAW], yaw ) );
		pad->ry = turn_stick( AngleSubtract( pitch, cl.snap.ps.viewangles[PITCH] ) );
		return;
	}
	if ( descent ) {
		run_descent( pad );
		return;
	}
	unsigned ms = 5000 + (unsigned)((sceKernelGetProcessTimeWide() - windowStart) / 1000);
	if ( queen ) {
		if ( cl.snap.ps.stats[STAT_CINEMATIC] & 1 || cl.snap.ps.pm_type == PM_DEAD ) return;
		// Keep the camera towards the throne while dodging across the floor.
		// The near pillars block lateral motion at |x| ~= 273. Leave
		// enough space to reverse even during a jump or knockback.
		if ( cl.snap.ps.origin[0] > 198 ) returning = 1;
		if ( cl.snap.ps.origin[0] < -198 ) returning = 0;
		pad->lx = returning ? 0 : 255;
		// The centre floor breaks away. Stay on the near side and
		// steer back onto the platform when the Queen throws Alice.
		if ( cl.snap.ps.origin[1] < -744 ) pad->ly = 0;
		if ( cl.snap.ps.origin[1] > -620 ) pad->ly = 255;
		if ( ms % 1260 < 145 ) pad->buttons = SCE_CTRL_CROSS;
		if ( ms % 950 < 600 ) pad->buttons |= SCE_CTRL_RTRIGGER;
		return;
	}
	if ( burrow ) {
		if ( cl.snap.ps.stats[STAT_CINEMATIC] & 1 || cl.snap.ps.pm_type == PM_DEAD ) return;
		// Follow the slide to the crystals. Reverse into the open room
		// instead of running against the wall during the boss encounter.
		float x = cl.snap.ps.origin[0] + 2896.f;
		float y = cl.snap.ps.origin[1] - 3904.f;
		float r = sqrtf(x*x + y*y);
		if ( !returning && x < 445.f && ms < 11200 ) {
			pad->ly = 0;
			return;
		}
		returning = 1;
		if ( r < 10.f ) {
			pad->ly = 255;
		} else {
			float correction = (427.f - r) / 105.f;
			float dx = y + x * correction;
			float dy = -x + y * correction;
			float pace = 127.f / sqrtf(dx*dx + dy*dy);
			pad->lx = stick_byte( -dy * pace );
			pad->ly = stick_byte( -dx * pace );
		}
		face_opponent( pad );
		if ( ms % 2300 < 150 ) pad->buttons = SCE_CTRL_CROSS;
		if ( ms % 1050 < 620 ) pad->buttons |= SCE_CTRL_RTRIGGER;
		return;
	}
	if ( leg ) {
		if ( cl.snap.ps.stats[STAT_CINEMATIC] & 1 || cl.snap.ps.pm_type == PM_DEAD ) return;
		float pos = cl.snap.ps.origin[leg->axis];
		int sign = leg->end > leg->begin ? 1 : -1;
		if ( (pos - leg->end) * sign >= 0 ) returning = 1;
		if ( (pos - leg->begin) * sign <= 0 ) returning = 0;
		if ( leg->strafe ) {
			// Tower one overlooks the void. Strafe along the landing.
			pad->lx = returning ? 255 : 0;
		} else {
			pad->ly = returning ? 255 : 0;
		}
		// In the first courtyard the dying Gryphon blocks the entry line.
		// Move sideways to the open lane before jumping, then correct drift
		// from contact while following the same forward/backward route.
		if ( leg->lane ) {
			// Strafe across the open space on each turn. Repeating the
			// same line under fire sometimes ends in the load menu.
			int lane = !returning && pos > -865 ? -310 : leg->lane;
			float offset = cl.snap.ps.origin[1] - lane;
			if ( offset < -21 ) pad->lx = 0;
			if ( offset > 21 ) pad->lx = 255;
			if ( pos < -1000 && fabsf(offset) > 40 ) pad->ly = 128;
			if ( returning && pos > -565 ) pad->buttons |= SCE_CTRL_CROSS;
			if ( ms % 1200 < 145 ) pad->buttons |= SCE_CTRL_CROSS;
		}
		// Avoid backing down the narrow spine after a hit in the Keep.
		if ( !strcmp(leg->map, "keep") ) {
			if ( ms % 1360 < 135 ) pad->buttons |= SCE_CTRL_CROSS;
			if ( cl.snap.ps.origin[0] < 495 ) pad->lx = 255;
			if ( cl.snap.ps.origin[0] > 529 ) pad->lx = 0;
		}
		if ( leg->swim && cl.snap.ps.origin[2] < 590 ) pad->buttons |= SCE_CTRL_CROSS;
		if ( leg->jumpUntil && pos < leg->jumpUntil && !returning && pad->ly != 128 )
			pad->buttons |= SCE_CTRL_CROSS;
		if ( ms % 1900 < 480 ) pad->buttons |= SCE_CTRL_RTRIGGER;
		return;
	}
	// The first forest path ends in a lethal drop straight ahead.
	if ( forest ) {
		unsigned leg = (ms - 5000) % 3900;
		// A hit near the lip can knock Alice over it. Leave room both
		// for knockback and for the last forward command in flight.
		if ( leg < 1900 && cl.snap.ps.origin[1] < 370 ) pad->ly = 0;
		if ( (leg >= 1900 || cl.snap.ps.origin[1] > 415) && cl.snap.ps.origin[1] > 225 )
			pad->ly = 255;
		if ( cl.snap.ps.origin[0] < 5255 ) pad->lx = 255;
		if ( cl.snap.ps.origin[0] > 5300 ) pad->lx = 0;
		if ( leg > 1300 && leg < 1800 ) pad->buttons |= SCE_CTRL_RTRIGGER;
		return;
	}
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

static void report_opening( void ) {
	unsigned valid = 0, total = 0, delayed = 0, cut = 0, longest = 0;
	const unsigned period = target == 60 ? 1 : 2;
	for ( unsigned i = 1; i < openingCount; ++i ) {
		unsigned vb = gxm_display_interval( opening[i].submission );
		if ( !vb ) continue;
		++valid;
		total += vb;
		cut += opening[i].cut;
		if ( vb > longest ) longest = vb;
		if ( vb > period ) {
			++delayed;
			Com_Printf( "ENTRY: at_us=%u vb=%u work_us=%u sv=%u scr=%u read=%u log=%u cut=%u\n",
			            opening[i].tick, vb, opening[i].work, opening[i].server, opening[i].screen,
			            opening[i].read, opening[i].log, opening[i].cut );
		}
	}
	Com_Printf( "OPENING: frames=%u intervals=%u vblanks=%u late=%u longest=%u cut=%u\n",
	            openingCount, valid, total, delayed, longest, cut );
}

static int measure_frame( void ) {
	unsigned presented = Vita_PresentCount();
	uint64_t now = sceKernelGetProcessTimeWide();
	unsigned warmup = bridge ? 20000000u : 5000000u;
	if ( !activeStart ) {
		activeStart = now;
		firstServerTime = cl.snap.serverTime;
		log_clocks( "active" );
		Vita_TimeScene( 1 );
	}
	if ( exercise && motionCount < sizeof( motion ) / sizeof( motion[0] ) &&
	     now - activeStart >= motionCount * 1000000u ) {
		motion[motionCount].msec = (unsigned)((now - activeStart) / 1000);
		VectorCopy( cl.snap.ps.origin, motion[motionCount].pos );
		VectorCopy( cl.snap.ps.viewangles, motion[motionCount].view );
		motion[motionCount].health = cl.snap.ps.stats[STAT_HEALTH];
		motion[motionCount].boss = cl.snap.ps.stats[STAT_BOSSHEALTH];
		motion[motionCount].cut = cl.snap.ps.stats[STAT_CINEMATIC] & 1;
		motion[motionCount].actorNum = -1;
		if ( fight || burrow ) {
			const entityState_t *actor = arena_actor();
			if ( actor ) {
				motion[motionCount].actorNum = actor->number;
				motion[motionCount].anim = actor->anim;
				VectorCopy( actor->netorigin, motion[motionCount].actor );
			}
		}
		++motionCount;
	}
	// Some opening sequences last longer than the entire sampling window.
	// Wait for normal controls before starting the walk or its stopwatch.
	// A movie or a death that occurs afterwards remains in the results.
	if ( !windowStart && now - activeStart >= warmup ) {
		if ( exercise && !fight && ((cl.snap.ps.stats[STAT_CINEMATIC] & 1) ||
		                           (queen && !queenScene && now - activeStart < 15000000u)) ) {
			if ( now - activeStart > 120000000u )
				Sys_Error( "No player control after the opening cinematic" );
		} else {
			windowStart = now;
		}
	}
	if ( presented != lastPresent && !previous && openingCount < sizeof(opening)/sizeof(opening[0]) ) {
		unsigned n = openingCount++;
		unsigned tick = now - activeStart;
		unsigned interval = n ? tick - opening[n-1].tick : 0;
		unsigned wait = gxm_last_timing.idle_us + gxm_last_timing.queue_us;
		opening[n].tick = tick;
		opening[n].submission = gxm_last_timing.submission;
		opening[n].work = interval > wait ? interval - wait : 0;
		opening[n].server = vita_cost.server;
		opening[n].screen = vita_cost.screen;
		opening[n].read = vita_cost.reads;
		opening[n].log = vita_cost.log;
		opening[n].cut = cl.snap.ps.stats[STAT_CINEMATIC] & 1;
	}
	if ( windowStart && presented != lastPresent ) {
		if ( previous ) {
			if ( expectedMap[0] && Q_stricmp( expectedMap, cl.mapname ) ) ++switchedSamples;
			if ( cl.snap.ps.stats[STAT_CINEMATIC] & 1 ) ++cutSamples;
			if ( cl.snap.ps.pm_type == PM_DEAD || cl.snap.ps.stats[STAT_HEALTH] <= 0 ) ++deadSamples;
			costs[sampleCount] = vita_cost;
			timing[sampleCount] = gxm_last_timing;
			intervals[sampleCount++] = (unsigned)( now - previous );
		}
		previous = now;
	}
	lastPresent = presented;
	if ( (!windowStart || now - windowStart < 20000000u) && sampleCount < MAX_SAMPLES )
		return 0;
	if ( !sampleCount )
		Sys_Error( "No active frame intervals" );
	if ( gxm_drain_display() < 0 )
		Sys_Error( "Display queue failed" );
	log_clocks( "end" );
	Vita_TimeScene( 0 );
	report_opening();
	Com_Printf( "WINDOW: start_ms=%u samples=%u cut=%u dead=%u switched=%u\n",
	            (unsigned)((windowStart - activeStart) / 1000), sampleCount,
	            cutSamples, deadSamples, switchedSamples );
	for ( unsigned i = 0; i < motionCount; ++i ) {
		Com_Printf( "MOTION: ms=%u pos=%.2f,%.2f,%.2f view=%.2f,%.2f health=%d boss=%d cut=%d\n", motion[i].msec,
		            motion[i].pos[0], motion[i].pos[1], motion[i].pos[2],
		            motion[i].view[0], motion[i].view[1], motion[i].health, motion[i].boss, motion[i].cut );
		if ( motion[i].actorNum >= 0 )
			Com_Printf( "ARENA: ms=%u id=%d pos=%.1f,%.1f,%.1f anim=%d\n", motion[i].msec,
			            motion[i].actorNum, motion[i].actor[0], motion[i].actor[1], motion[i].actor[2], motion[i].anim );
	}
	for ( unsigned i = 0; i < sampleCount; ++i ) {
		VitaFrameCost *cost = &costs[i];
		if ( cameraRoute ) {
			vec3_t angles;
			vectoangles( cost->forward, angles );
			Com_Printf( "LOOK: i=%u yaw=%.2f pitch=%.2f\n", i, angles[YAW], AngleNormalize180( angles[PITCH] ) );
		}
		Com_Printf( "DEVICE: interval_us=%u scene_us=%u finish_us=%u queue_us=%u vb=%u idle_us=%u scan_us=%u "
		            "sv=%u cl=%u scr=%u bk=%u snd=%u log=%u view=%u world=%u ref=%u join_us=%u issued=%u "
		            "submit_us=%u ready_us=%u read=%u slow=%u file=%s\n",
		            intervals[i], timing[i].scene_us, timing[i].finish_us, timing[i].queue_us,
		            gxm_display_interval( timing[i].submission ), timing[i].idle_us,
		            gxm_display_time( timing[i].submission ), cost->server, cost->client, cost->screen,
		            cost->backend, cost->audio, cost->log, cost->view, cost->world, cost->scene,
		            timing[i].join_us, timing[i].issued, timing[i].submit_us, gxm_display_ready( timing[i].submission ),
		            cost->reads, cost->longest, cost->file );
		if ( cost->count )
			Com_Printf( "DETAIL: i=%u brush=%u tiki=%u skel=%u mesh=%u batch=%u sky=%u draw=%u n=%u "
			            "snapshot=%u predict=%u entities=%u temp=%u marks=%u beams=%u "
			            "face=%u grid=%u tris=%u poly=%u sprite=%u pack=%u "
			            "begin=%u light=%u transform=%u orient=%u flares=%u shadow=%u swap=%u "
			            "added=%u addedsp=%u nsprite=%u nface=%u ngrid=%u "
			            "cgtrace=%u ntrace=%u cgcontents=%u npoints=%u "
			            "anim=%u emitter=%u splash=%u update=%u rope=%u frag=%u nfrag=%u\n",
			            i, cost->brush, cost->tiki, cost->skel, cost->mesh, cost->batch,
			            cost->sky, cost->draw, cost->count,
			            cost->snapshot, cost->predict, cost->entities, cost->temp, cost->marks, cost->beams,
			            cost->face, cost->grid, cost->triangles, cost->poly, cost->sprite, cost->pack,
			            cost->begin, cost->light, cost->transform, cost->orient, cost->flares, cost->shadow,
			            cost->swap, cost->add_entity, cost->add_sprite,
			            cost->count_sprite, cost->count_face, cost->count_grid,
			            cost->cg_trace, cost->cg_traces, cost->cg_contents, cost->cg_points,
			            cost->modelanim, cost->emitter, cost->splash, cost->update,
			            cost->rope, cost->fragments, cost->mark_calls );
	}
	return 1;
}
#endif

static int run_engine( SceSize length, void *arg ) {
	static char startup[1024] =
		"+set r_mode -1 +set r_primitives 2 +set r_smp 1 +set r_supersample 1 "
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
#ifdef ALICE_NATIVE_GXM
#ifndef ALICE_DEVICE_TEST
	cvar_t *updateCheck = Cvar_Get( "vita_update_check", "1", CVAR_ARCHIVE );
	int checking = !map[0] && updateCheck->integer && Vita_UpdateStart();
	if ( test >= 0 && !map[0] && updateCheck->integer && !checking )
		Sys_Error( "Update worker failed to start" );
	vita_fps = Cvar_Get( "vita_fps", "60", CVAR_ARCHIVE );
	Com_Printf( "VITA: vita_fps=%s (effective=%d Hz%s)\n",
	            vita_fps->string,
	            vita_resolve_fps( vita_fps->integer, halfRefresh ),
	            halfRefresh ? ", R boot override" : "" );
#endif
	register_power_callback();
#endif
	Sys_Print( "VITA: S_Init\n" );
	S_Init( qtrue );
#ifdef ALICE_DEVICE_TEST
start_segment:
	if ( segment )
		Com_Printf( "SEGMENT: id=%u target=%d walk=%d\n", segment, target, exercise );
	if ( fight ) Com_Printf( "INPUT: fight\n" );
#endif
#ifndef ALICE_DEVICE_TEST
	// Private boot-test marker from smoke.sh, never present in a packaged game.
	int selectorTest = !strcmp( map, "leveltest_skool1" ) || !strcmp( map, "leveltest_gvillage" ) ||
	                   !strcmp( map, "leveltest_qlair" );
	if ( selectorTest ) {
		UI_CloseConsole();
		Cvar_Set( "skill", "1" );
		UI_PushMenu( "main" );
	} else
#endif
	if ( map[0] ) {
		Com_Printf( "VITA: starting map %s\n", map );
		Cbuf_AddText( va( "map %s\n", map ) );
	}
	int snapshots = 0, firstTime = 0, lastTime = -1;
	unsigned firstPresent = Vita_PresentCount();
	for ( unsigned frame = 1; ; ++frame ) {
#ifdef ALICE_NATIVE_GXM
		sceKernelCheckCallback();
#endif
		Com_Frame();
#if defined(ALICE_NATIVE_GXM) && !defined(ALICE_DEVICE_TEST)
		if ( checking && !__atomic_load_n( &g_bIsBigSuspended, __ATOMIC_ACQUIRE ) )
			checking = Vita_UpdatePoll( updateCheck->integer, Loc_GetLanguageName() );
#endif
		Vita_LogTick();
		if ( test < 0 )
			continue;
		if ( frame == 1 )
			Sys_Print( "VITA: first Com_Frame returned\n" );
#ifndef ALICE_DEVICE_TEST
#ifdef ALICE_NATIVE_GXM
		if ( !map[0] ) {
			// The empty boot-test marker exercises the normal check and menus.
			// Allow the asynchronous menu transitions to finish before input.
			static unsigned phase, since;
			if ( frame > 600 ) Sys_Error( "Menu check timed out at phase %u", phase );
			if ( frame == 4 ) {
				UI_CloseConsole();
				UI_ForceMenu( "title" );
			}
			if ( frame < 12 ) continue;
			if ( phase == 0 ) {
				if ( !UI_TitleMenuActive() || !UI_VitaUpdateMenu() ) continue;
				Sys_Print( "VITA: Title ready\n" );
				UI_MenuEscape( "main" );
				phase++;
				continue;
			}
			if ( phase == 1 ) {
				if ( UI_TitleMenuActive() || !UI_VitaUpdateMenu() ) continue;
				Sys_Print( "VITA: Main Menu ready\n" );
				UI_PushMenu( "controls" );
				since = frame;
				phase++;
				continue;
			}
			if ( phase == 2 ) {
				if ( frame - since < 24 ) continue;
				Cbuf_AddText( "widgetcommand TitleBar activategroup group_game\n" );
				since = frame;
				phase++;
				continue;
			}
			if ( frame - since < 24 || checking || !UI_VitaGameOptions() ) continue;
			if ( UI_VitaUpdateMenu() ) Sys_Error( "Updater allowed in Game Options" );
			Com_Printf( "VITA: Game Options ready, vita_update_check=%d\n", updateCheck->integer );
		}
#endif
		if ( selectorTest ) {
			if ( ( frame == 24 || frame == 28 || frame == 32 ) && !UI_VitaSelect() )
				Sys_Error( "Expected Main Menu or Level Select" );
			if ( frame == 38 ) {
				UI_KeyEvent( K_RIGHTARROW, 0 );
				if ( !strcmp( map, "leveltest_skool1" ) ) {
					UI_KeyEvent( K_JOY10, 0 );
					UI_KeyEvent( K_DOWNARROW, 0 );
					UI_KeyEvent( K_DOWNARROW, 0 );
				} else if ( !strcmp( map, "leveltest_qlair" ) ) {
					UI_KeyEvent( K_UPARROW, 0 );
				}
				Com_Printf( "VITA: selector ready %s\n", map );
			}
			if ( frame == 80 ) UI_KeyEvent( K_ENTER, 0 );
		}
#endif
		if ( map[0] ) {
#ifdef ALICE_DEVICE_TEST
			if ( frame > ( trial ? 24000 : 9600 ) )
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
				unregister_power_callback();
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
#ifdef ALICE_NATIVE_GXM
		unregister_power_callback();
#endif
		Sys_Quit();
	}
}

int main( void ) {
	Vita_OpenLog();
#ifdef ALICE_NATIVE_GXM
	startup_clocks();
#ifndef ALICE_DEVICE_TEST
	SceCtrlData launchPad;
	halfRefresh = sceCtrlPeekBufferPositive( 0, &launchPad, 1 ) > 0 &&
	              ( launchPad.buttons & SCE_CTRL_RTRIGGER );
	Sys_Print( halfRefresh ? "VITA: R held, 30 Hz gameplay target\n" :
	                        "VITA: 60 Hz gameplay target\n" );
#endif
	Vita_SaveInit( gxm_copy_display );
#endif
	Sys_Print( "VITA: entered main\n" );
	// Map loading nests large stack frames (patch subdivision alone uses 187 KB).
	SceUID engine = sceKernelCreateThread( "AliceEngine", run_engine, 0x10000100,
	                                       2 * 1024 * 1024, 0, SCE_KERNEL_CPU_MASK_USER_0, NULL );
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
