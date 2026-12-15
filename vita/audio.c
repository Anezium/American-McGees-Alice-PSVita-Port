#include <psp2/audioout.h>
#include <psp2/kernel/threadmgr.h>
#include "snd_local.h"
#include "snd_public.h"
#include "music/player.h"

enum { FRAMES = 512, SAMPLES = 32768 };
static short ring[SAMPLES];
static SceUID thread = -1, lock = -1;
static int port = -1, cursor, running;
static float gain = 1.0f;
static int fadeStart, fadeDuration;
int USE_MILES = 0;

// These script literals bypass the normal CS_SOUNDS preload. The game's
// own registration path loads the matching lip data and expires both the
// sound and the handle normally on a map change. No sound is played here.
void Vita_PreloadCues( const char *map ) {
	static const struct { const char *map, *path; } cues[] = {
		// The first small essence drop runs all four cache commands
		// together, even though only one cue will play immediately.
		{ NULL, "sound/item/essence/small/mtespu.wav" },
		{ NULL, "sound/item/essence/small/mtemactive.wav" },
		{ NULL, "sound/item/essence/small/mtempu.wav" },
		{ NULL, "sound/item/essence/small/mtesactive.wav" },
		{ "maps/gvillage.bsp", "sound/character/shared/soft_land.wav" },
		{ "maps/gvillage.bsp", "sound/world/mover/roll_1.wav" },
		{ "maps/gvillage.bsp", "sound/world/mover/roll_2.wav" },
		{ "maps/gvillage.bsp", "sound/character/white_rabbit/vo/rbt000.wav" },
		{ "maps/gvillage.bsp", "sound/character/cheshire_cat/appear.wav" },
		{ "maps/gvillage.bsp", "sound/character/alice/vo/alcz1001.wav" },
		// Dialogue and first-use sounds on the route from the gnomes to
		// the mill. The pickup scene alone requests seven effects at once.
		{ "maps/gvillage.bsp", "sound/character/gnome/torch/vo/gt1001.wav" },
		{ "maps/gvillage.bsp", "sound/character/alice/float.wav" },
		{ "maps/gvillage.bsp", "sound/character/gnome/torch/vo/gt2001.wav" },
		{ "maps/gvillage.bsp", "sound/weapon/knife/knife_spin.wav" },
		{ "maps/gvillage.bsp", "sound/weapon/knife/knife_phit_flesh1.wav" },
		{ "maps/gvillage.bsp", "sound/weapon/knife/knife_phit_flesh2.wav" },
		{ "maps/gvillage.bsp", "sound/weapon/knife/knife_phit_flesh3.wav" },
		{ "maps/gvillage.bsp", "sound/weapon/knife/knife_phit_world1.wav" },
		{ "maps/gvillage.bsp", "sound/weapon/knife/knife_phit_world2.wav" },
		{ "maps/gvillage.bsp", "sound/weapon/knife/knife_phit_world3.wav" },
		{ "maps/gvillage.bsp", "sound/character/cheshire_cat/vo/cat010.wav" },
		{ "maps/gvillage.bsp", "sound/character/alice/idle_knife_rub.wav" },
		{ "maps/gvillage.bsp", "sound/character/cheshire_cat/disappear.wav" },
		{ "maps/gvillage.bsp", "sound/character/alice/vo/alcz1007.wav" },
		{ "maps/gvillage.bsp", "sound/character/cheshire_cat/vo/cat040.wav" },
		{ "maps/gvillage.bsp", "sound/character/gnome/torch/vo/gt4001.wav" },
		{ "maps/gvillage.bsp", "sound/character/cheshire_cat/vo/cat037.wav" },
		{ "maps/pandemonium.bsp", "sound/character/shared/burned.wav" },
		{ "maps/pandemonium.bsp", "sound/character/cheshire_cat/appear.wav" },
		{ "maps/pandemonium.bsp", "sound/character/cheshire_cat/vo/cat008.wav" },
		{ "maps/pandemonium.bsp", "sound/character/cheshire_cat/disappear.wav" },
		// The elder speaks just after the descent. The guards, pickup and
		// landing are reached later, even when starting from an autosave.
		{ "maps/pandemonium.bsp", "sound/character/gnome/elder/vo/go1001.wav" },
		{ "maps/pandemonium.bsp", "sound/weapon/shared/spurt.wav" },
		{ "maps/pandemonium.bsp", "sound/weapon/shared/gib1.wav" },
		{ "maps/pandemonium.bsp", "sound/item/pickup.wav" },
		{ "maps/pandemonium.bsp", "sound/character/shared/soft_land.wav" },
		{ "maps/fortress1.bsp", "sound/character/airship/airshiploop.wav" },
		{ "maps/fortress1.bsp", "sound/character/airship/propellerloop.wav" },
		{ "maps/fortress1.bsp", "sound/character/shared/soft_land.wav" },
		{ "maps/fortress1.bsp", "sound/ambience/special/roomsplit.wav" },
		// Returning from the music box loads the cat dialogue and a large essence.
		{ "maps/fortress1.bsp", "sound/character/cheshire_cat/appear.wav" },
		{ "maps/fortress1.bsp", "sound/character/cheshire_cat/disappear.wav" },
		{ "maps/fortress1.bsp", "sound/character/cheshire_cat/vo/catz120.wav" },
		{ "maps/fortress1.bsp", "sound/item/essence/large/mtemactive.wav" },
		{ "maps/fortress1.bsp", "sound/item/essence/large/mtempu.wav" },
		{ "maps/fortress1.bsp", "sound/item/essence/large/mtesactive.wav" },
		{ "maps/fortress1.bsp", "sound/item/essence/large/mtespu.wav" },
		{ "maps/fortress1.bsp", "sound/weapon/shared/weapon_reappear.wav" },
		// The rotating rooms and the lift at the exit play these directly.
		{ "maps/fortress2.bsp", "sound/ambience/special/flip1.wav" },
		{ "maps/fortress2.bsp", "sound/ambience/special/floor_flip.wav" },
		{ "maps/fortress2.bsp", "sound/ambience/special/room_raise.wav" },
		{ "maps/fortress2.bsp", "sound/character/shared/soft_land.wav" },
		{ "maps/fortress2.bsp", "sound/item/essence/large/mtemactive.wav" },
		{ "maps/fortress2.bsp", "sound/item/essence/large/mtempu.wav" },
		{ "maps/fortress2.bsp", "sound/item/essence/large/mtesactive.wav" },
		{ "maps/fortress2.bsp", "sound/item/essence/large/mtespu.wav" },
		{ "maps/fortress2.bsp", "sound/weapon/knife/knife_phit_flesh1.wav" },
		{ "maps/fortress2.bsp", "sound/weapon/knife/knife_phit_flesh2.wav" },
		{ "maps/fortress2.bsp", "sound/weapon/knife/knife_phit_flesh3.wav" },
		{ "maps/fortress2.bsp", "sound/weapon/shared/weapon_reappear.wav" },
		{ "maps/fortress2.bsp", "sound/world/door/door_flip.wav" },
		{ "maps/fortress2.bsp", "sound/world/mover/lift_rage_loop.wav" },
		{ "maps/fortress2.bsp", "sound/world/mover/raise_room_end.wav" },
		// The break-in at the Duchess' throne plays all four wall sounds
		// and spawns w_me_super.tik before the first line of dialogue.
		{ "maps/potears3.bsp", "sound/ambience/special/quake1.wav" },
		{ "maps/potears3.bsp", "sound/character/shared/soft_land.wav" },
		{ "maps/potears3.bsp", "sound/ambience/special/roomsplit.wav" },
		{ "maps/potears3.bsp", "sound/ambience/special/thronebreak3.wav" },
		{ "maps/potears3.bsp", "sound/ambience/special/thronebreak2.wav" },
		{ "maps/potears3.bsp", "sound/ambience/special/thronebreak1.wav" },
		{ "maps/potears3.bsp", "sound/item/essence/super/mtespu.wav" },
		{ "maps/potears3.bsp", "sound/item/essence/super/mtemactive.wav" },
		{ "maps/potears3.bsp", "sound/item/essence/super/mtempu.wav" },
		{ "maps/potears3.bsp", "sound/item/essence/super/mtesactive.wav" },
		{ "maps/potears3.bsp", "sound/character/duchess/vo/dch001.wav" },
		{ "maps/wforest.bsp", "sound/character/shared/burned.wav" },
		{ "maps/wforest.bsp", "sound/character/fireimp/step2.wav" },
		{ "maps/skool1.bsp", "sound/character/cardguard/club/idle1.wav" },
		{ "maps/skool1.bsp", "sound/character/cardguard/club/idle2.wav" },
		{ "maps/skool1.bsp", "sound/weapon/knife/knife_phit_flesh1.wav" },
		{ "maps/skool1.bsp", "sound/weapon/knife/knife_phit_flesh2.wav" },
		{ "maps/skool1.bsp", "sound/weapon/knife/knife_phit_flesh3.wav" },
		{ "maps/skool1.bsp", "sound/weapon/knife/knife_phit_world1.wav" },
		{ "maps/skool1.bsp", "sound/weapon/knife/knife_phit_world2.wav" },
		{ "maps/skool1.bsp", "sound/weapon/knife/knife_phit_world3.wav" },
		{ "maps/skool1.bsp", "sound/character/alice/vo/alcz1022.wav" },
		{ "maps/skool1.bsp", "sound/ambience/special/quake2.wav" },
		{ "maps/skool1.bsp", "sound/ambience/special/quake1.wav" },
		{ "maps/skool1.bsp", "sound/world/mover/lift_spiral.wav" },
		{ "maps/skool1.bsp", "sound/character/cheshire_cat/appear.wav" },
		{ "maps/skool1.bsp", "sound/world/mover/bookcase_fall_2.wav" },
		{ "maps/skool1.bsp", "sound/world/mover/bookcase_fall_1.wav" },
		{ "maps/skool1.bsp", "sound/weapon/shared/weapon_reappear.wav" },
		{ "maps/skool1.bsp", "sound/ambience/special/switch.wav" },
		{ "maps/skool1.bsp", "sound/character/shared/soft_land.wav" },
		{ "maps/garden2.bsp", "sound/character/white_rabbit/vo/rbt004.wav" },
		{ "maps/garden2.bsp", "sound/ambience/special/quake2.wav" },
		{ "maps/garden2.bsp", "sound/character/alice/vo/alcz2024.wav" },
		{ "maps/garden2.bsp", "sound/character/cheshire_cat/appear.wav" },
		{ "maps/garden2.bsp", "sound/character/cheshire_cat/vo/catz213.wav" },
		{ "maps/garden2.bsp", "sound/character/cheshire_cat/disappear.wav" },
		{ "maps/garden3.bsp", "sound/ambience/special/quake2.wav" },
		{ "maps/centipede1.bsp", "sound/character/antlion/anl_idleroar.wav" },
		{ "maps/centipede2.bsp", "sound/character/shared/soft_land.wav" },
		{ "maps/wchess1.bsp", "sound/ambience/special/slow scrape.wav" },
		{ "maps/funhouse.bsp", "sound/ambience/special/suck_1.wav" },
		{ "maps/funhouse.bsp", "sound/ambience/special/suck_2.wav" },
		{ "maps/keep.bsp", "sound/character/cheshire_cat/disappear.wav" },
		{ "maps/keep.bsp", "sound/character/shared/soft_land.wav" },
		{ "maps/hatter2.bsp", "sound/character/cheshire_cat/appear.wav" },
		{ "maps/hatter2.bsp", "sound/character/cheshire_cat/vo/catz315.wav" },
		{ "maps/hatter2.bsp", "sound/character/cheshire_cat/disappear.wav" },
		{ "maps/hatter2.bsp", "sound/ambience/special/clock_gong_2.wav" },
		{ "maps/jlair1.bsp", "sound/character/gryphon/vo/gry007.wav" },
		{ "maps/jlair1.bsp", "sound/character/alice/footstep2.wav" },
		{ "maps/tower1.bsp", "sound/character/shared/burned.wav" },
		{ "maps/tower1.bsp", "sound/character/alice/float.wav" },
		{ "maps/tower2.bsp", "sound/character/cheshire_cat/appear.wav" },
		{ "maps/tower2.bsp", "sound/character/cheshire_cat/vo/catz505.wav" },
		{ "maps/tower2.bsp", "sound/character/cheshire_cat/disappear.wav" },
		{ "maps/tower2.bsp", "sound/character/snark/water/jump_up.wav" },
		{ "maps/hedge3.bsp", "sound/character/shared/burned.wav" },
		{ "maps/hedge3.bsp", "sound/ambience/special/door_slam.wav" },
		{ "maps/tower3.bsp", "sound/character/cheshire_cat/appear.wav" },
		{ "maps/tower3.bsp", "sound/ambience/special/fork_hit.wav" },
		{ "maps/grounds1.bsp", "sound/ambience/special/wood_break.wav" },
		{ "maps/grounds1.bsp", "snd_onfire" },
		{ "maps/grounds1.bsp", "sound/character/shared/soft_land.wav" },
		{ "maps/jlair2.bsp", "snd_onfire" },
		{ "maps/grounds2.bsp", "sound/character/shared/burned.wav" },
		{ "maps/grounds2.bsp", "sound/character/shared/soft_land.wav" },
		{ "maps/grounds2.bsp", "sound/ambience/special/thronebreak3.wav" },
		{ "maps/facade.bsp", "sound/character/shared/burned.wav" },
		{ "maps/keep.bsp", "sound/character/shared/burned.wav" },
		{ "maps/qlair.bsp", "sound/ambience/special/quake1.wav" },
		// Resolve the same pain cue as grounds1 before entering combat.
		{ "maps/qlair.bsp", "snd_onfire" },
		{ "maps/qlair.bsp", "sound/ambience/special/quake2.wav" },
		{ "maps/qlair.bsp", "sound/ambience/special/thronebreak3.wav" },
		{ "maps/qlair.bsp", "sound/character/queen/vo/qnr001a.wav" },
		{ "maps/qlair.bsp", "sound/character/alice/vo/alcz5003.wav" },
		{ "maps/jlair2.bsp", "sound/character/jabberwock/fall.wav" },
		{ "maps/jlair2.bsp", "sound/character/shared/soft_land.wav" },
		{ "maps/jlair2.bsp", "sound/character/alice/vo/alcz4008.wav" },
		{ "maps/jlair2.bsp", "sound/character/jabberwock/vo/jbwk002.wav" },
		// Gym visits can start cold from a save, including the first large pickup.
		{ "maps/skool2.bsp", "sound/character/shared/soft_land.wav" },
		{ "maps/skool2.bsp", "sound/weapon/shared/weapon_reappear.wav" },
		{ "maps/skool2.bsp", "sound/item/essence/large/mtespu.wav" },
		{ "maps/skool2.bsp", "sound/item/essence/large/mtemactive.wav" },
		{ "maps/skool2.bsp", "sound/item/essence/large/mtempu.wav" },
		{ "maps/skool2.bsp", "sound/item/essence/large/mtesactive.wav" },
		{ "maps/skool2.bsp", "sound/ambience/special/quake2.wav" },
		{ "maps/skool2.bsp", "sound/character/gnome/elder/vo/go1012.wav" },
		{ "maps/skool2.bsp", "sound/weapon/shared/spurt.wav" },
		{ "maps/skool2.bsp", "sound/weapon/shared/gib1.wav" },
		{ "maps/skool2.bsp", "sound/weapon/shared/gib2.wav" },
		{ "maps/skool2.bsp", "sound/weapon/shared/gib3.wav" },
		{ "maps/skool2.bsp", "sound/weapon/shared/splat1.wav" },
		{ "maps/skool2.bsp", "sound/weapon/shared/splat2.wav" },
		{ "maps/skool2.bsp", "sound/weapon/shared/splat3.wav" },
		{ "maps/skool2.bsp", "sound/weapon/shared/splat4.wav" },
		{ "maps/skool2.bsp", "sound/character/alice/vo/alcz1024.wav" },
		{ "maps/skool2.bsp", "sound/item/pickup.wav" },
		{ "maps/skool2.bsp", "sound/character/gnome/elder/vo/go1016.wav" },
		{ "maps/skool2.bsp", "sound/ambience/special/door_flip.wav" },
		// The two observatory cues can play together after returning from the gym.
		{ "maps/skool1.bsp", "sound/character/gnome/elder/vanish.wav" },
		{ "maps/skool1.bsp", "sound/ambience/special/observatory_lift.wav" },
		// The turtle cut starts these cues on a cold reload of the lake.
		{ "maps/potears1.bsp", "sound/character/shared/soft_land.wav" },
		{ "maps/potears1.bsp", "sound/character/alice/vo/alcz2001.wav" },
		{ "maps/potears1.bsp", "sound/ambience/special/leaf_hit.wav" },
		// The first ant above the lily pads lifts a rock during its attack.
		{ "maps/potears1.bsp", "sound/character/army_ant/pickup.wav" },
		{ "maps/potears1.bsp", "sound/character/army_ant/raise.wav" },
	};
	unsigned start = Sys_Milliseconds(), loaded = 0, bytes = 0;
	for ( unsigned i = 0; i < sizeof( cues ) / sizeof( cues[0] ); ++i ) {
		if ( cues[i].map && Q_stricmp( map, cues[i].map ) ) continue;
		int handle = S_RegisterSound( cues[i].path );
		if ( handle ) {
			++loaded;
			bytes += s_knownSfx[handle].soundLength * s_knownSfx[handle].width;
		}
	}
	if ( loaded )
		Com_DPrintf( "VITA: preload map=%s cues=%u bytes=%u ms=%u\n", map, loaded, bytes,
		             (unsigned)Sys_Milliseconds() - start );
}

static int output( SceSize size, void *arg ) {
	short block[FRAMES * 2];
	while ( __atomic_load_n( &running, __ATOMIC_ACQUIRE ) ) {
		sceKernelLockMutex( lock, 1, NULL );
		int pos = __atomic_load_n( &cursor, __ATOMIC_RELAXED );
		VitaConsumeWindow( pos / 2, FRAMES );
		// Clear consumed samples so a late mixer produces silence, not a loop.
		memcpy( block, ring + pos, sizeof( block ) );
		memset( ring + pos, 0, sizeof( block ) );
		__atomic_store_n( &cursor, (pos + FRAMES * 2) % SAMPLES, __ATOMIC_RELEASE );
		if ( fadeDuration ) {
			gain = 1.0f - (float)(Sys_Milliseconds() - fadeStart) / fadeDuration;
			if ( gain <= 0 ) {
				gain = 0;
				fadeDuration = 0;
			}
		}
		float volume = gain;
		sceKernelUnlockMutex( lock, 1 );
		VitaMusic_Mix( block, FRAMES );
		if ( volume != 1.0f ) {
			for ( int i = 0; i < FRAMES * 2; ++i )
				block[i] = (short)(block[i] * volume);
		}
		if ( sceAudioOutOutput( port, block ) < 0 ) {
			Sys_Print( "VITA: audio output failed\n" );
			return 1;
		}
	}
	return 0;
}

void SNDDMA_Shutdown( void ) {
	if ( thread >= 0 ) {
		__atomic_store_n( &running, 0, __ATOMIC_RELEASE );
		sceKernelWaitThreadEnd( thread, NULL, NULL );
		VitaDiscardWindow();
		sceKernelDeleteThread( thread );
	}
	if ( port >= 0 )
		sceAudioOutReleasePort( port );
	VitaMusic_Shutdown();
	if ( lock >= 0 )
		sceKernelDeleteMutex( lock );
	thread = port = lock = -1;
	dma.buffer = NULL;
}

qboolean SNDDMA_Init( void ) {
	if ( thread >= 0 )
		return qtrue;
	port = sceAudioOutOpenPort( SCE_AUDIO_OUT_PORT_TYPE_MAIN, FRAMES, 48000, SCE_AUDIO_OUT_MODE_STEREO );
	if ( port < 0 )
		goto failed;
	lock = sceKernelCreateMutex( "AliceMixer", 0, 0, NULL );
	if ( lock < 0 )
		goto failed;
	memset( ring, 0, sizeof( ring ) );
	VitaDiscardWindow();
	dma = (dma_t){ 2, SAMPLES, 1, 16, 48000, (byte *)ring };
	cursor = fadeDuration = 0;
	gain = 1.0f;
	VitaMusic_Init();
	thread = sceKernelCreateThread( "AlicePCM", output, 0x10000100, 131072, 0, SCE_KERNEL_CPU_MASK_USER_2, NULL );
	if ( thread < 0 )
		goto failed;
	__atomic_store_n( &running, 1, __ATOMIC_RELEASE );
	if ( sceKernelStartThread( thread, 0, NULL ) < 0 ) {
		sceKernelDeleteThread( thread );
		thread = -1;
		goto failed;
	}
	S_real_StartSound = S_QUAKE_StartSound;
	S_real_ClearLoopingSounds = S_QUAKE_ClearLoopingSounds;
	S_real_AddLoopingSound = S_QUAKE_AddLoopingSound;
	S_real_Respatialize = S_QUAKE_Respatialize;
	S_real_StopAllSounds = VitaMusic_Stop;
	S_real_Update = VitaMusic_Update;
	S_real_StopSound = S_QUAKE_StopSound;
	return qtrue;

failed:
	SNDDMA_Shutdown();
	Sys_Print( "VITA: PCM unavailable\n" );
	return qfalse;
}

int SNDDMA_GetDMAPos( void ) { return __atomic_load_n( &cursor, __ATOMIC_ACQUIRE ); }
void SNDDMA_BeginPainting( void ) { sceKernelLockMutex( lock, 1, NULL ); }
void SNDDMA_Submit( void ) { sceKernelUnlockMutex( lock, 1 ); }

void S_PrintInfo( void ) {
	Com_Printf( "VITA: PCM %d Hz, %d channels, %d samples\n", dma.speed, dma.channels, dma.samples );
}

void S_DumpInfo( void ) { S_PrintInfo(); }
qboolean S_NeedFullRestart( void ) { return qfalse; }

void S_FadeSound( float milliseconds ) {
	if ( lock < 0 )
		return;
	SNDDMA_BeginPainting();
	fadeStart = Sys_Milliseconds();
	fadeDuration = milliseconds > 0 ? (int)milliseconds : 0;
	gain = 1.0f;
	SNDDMA_Submit();
}
