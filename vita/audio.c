#include <psp2/audioout.h>
#include <psp2/kernel/threadmgr.h>
#include "snd_local.h"
#include "snd_public.h"

enum { FRAMES = 512, SAMPLES = 32768 };
static short ring[SAMPLES];
static SceUID thread = -1, lock = -1;
static int port = -1, cursor, running;
static float gain = 1.0f;
static int fadeStart, fadeDuration;
int USE_MILES = 0;

static int output( SceSize size, void *arg ) {
	short block[FRAMES * 2];
	while ( __atomic_load_n( &running, __ATOMIC_ACQUIRE ) ) {
		sceKernelLockMutex( lock, 1, NULL );
		int pos = __atomic_load_n( &cursor, __ATOMIC_RELAXED );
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
		sceKernelDeleteThread( thread );
	}
	if ( port >= 0 )
		sceAudioOutReleasePort( port );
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
	dma = (dma_t){ 2, SAMPLES, 1, 16, 48000, (byte *)ring };
	cursor = fadeDuration = 0;
	gain = 1.0f;
	thread = sceKernelCreateThread( "AlicePCM", output, 0x10000100, 32768, 0, 0, NULL );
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
	S_real_StopAllSounds = S_QUAKE_StopAllSounds;
	S_real_Update = S_QUAKE_Update;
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

// The PCM mixer handles WAV effects. No compressed stream is registered yet.
void S_MILES_ReleaseMP3Memory( void ) {}
qboolean S_MILES_Preload_MP3File( const char *name ) { return qfalse; }
qboolean S_MILES_Play_LoadedMP3( int loop ) { return qfalse; }
int MUSIC_CurrentSongChannel( void ) { return -1; }
void MUSIC_StopChannel( int channel ) {}
qboolean MUSIC_PlaySong( const char *name ) { return qfalse; }
void MUSIC_UpdateMusicVolumes( void ) {}
void MUSIC_CheckForStoppedSongs( void ) {}
