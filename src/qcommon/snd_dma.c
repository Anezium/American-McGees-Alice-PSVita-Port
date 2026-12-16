#include "snd_local.h"
#include "client.h"
#include "alias.h"

typedef struct {
	vec3_t origin;
	vec3_t velocity;
	sfx_t *sfx;
	int    mergeFrame;
} loopSound_t;

void S_Play( void );
void S_SoundList( void );

// =======================================================================
// Internal sound data & structures
// =======================================================================

// only begin attenuating sound volumes when outside the FULLVOLUME range
#define		SOUND_FULLVOLUME	80

#define		SOUND_ATTENUATE		0.0008f

channel_t s_channels[MAX_CHANNELS];
int       numLoopSounds;

int s_soundStarted;
int s_soundPaused;

dma_t dma;

int           listener_number;
static vec3_t listener_origin;
static vec3_t listener_axis[3];

int s_soundtime;   // sample PAIRS
int s_paintedtime; // sample PAIRS

sfx_t s_knownSfx[MAX_SFX];
int   s_numSfx;

#ifdef ALICE_VITA
#define S_VITA_SFX_HASH_BITS 11
#define S_VITA_SFX_HASH_SIZE ( 1 << S_VITA_SFX_HASH_BITS )
#define S_VITA_SFX_HASH_MASK ( S_VITA_SFX_HASH_SIZE - 1 )

// Open-addressing case-insensitive index into s_knownSfx (stores idx + 1, 0 = empty).
// Load factor stays <= 0.5 (MAX_SFX=1024, table=2048); rebuilt cleanly on sweep.
static unsigned short s_vitaSfxHash[S_VITA_SFX_HASH_SIZE];

static unsigned S_VitaSfxHashKey( const char *name ) {
	unsigned h = 2166136261u;
	for ( const unsigned char *p = (const unsigned char *)name; *p; ++p ) {
		unsigned c = *p;
		if ( c >= 'A' && c <= 'Z' ) c += 'a' - 'A';
		h ^= c;
		h *= 16777619u;
	}
	h ^= h >> 16;
	h *= 0x85ebca6bu;
	h ^= h >> 13;
	return h;
}

static void S_VitaSfxHashClear( void ) {
	memset( s_vitaSfxHash, 0, sizeof( s_vitaSfxHash ) );
}

static void S_VitaSfxHashInsert( int idx ) {
	if ( idx < 0 || idx >= MAX_SFX || !s_knownSfx[idx].soundName[0] ) return;
	unsigned slot = S_VitaSfxHashKey( s_knownSfx[idx].soundName ) & S_VITA_SFX_HASH_MASK;
	for ( unsigned probe = 0; probe < S_VITA_SFX_HASH_SIZE; ++probe ) {
		unsigned cur = s_vitaSfxHash[slot];
		if ( cur == 0 || cur == (unsigned)( idx + 1 ) ) {
			s_vitaSfxHash[slot] = (unsigned short)( idx + 1 );
			return;
		}
		slot = ( slot + 1u ) & S_VITA_SFX_HASH_MASK;
	}
}

static void S_VitaSfxHashRebuild( void ) {
	S_VitaSfxHashClear();
	for ( int i = 0; i < s_numSfx; ++i ) {
		if ( s_knownSfx[i].soundName[0] ) {
			S_VitaSfxHashInsert( i );
		}
	}
}

static int S_VitaSfxHashFind( const char *name ) {
	unsigned slot = S_VitaSfxHashKey( name ) & S_VITA_SFX_HASH_MASK;
	for ( unsigned probe = 0; probe < S_VITA_SFX_HASH_SIZE; ++probe ) {
		unsigned cur = s_vitaSfxHash[slot];
		if ( cur == 0 ) return -1;
		int idx = (int)cur - 1;
		if ( idx >= 0 && idx < s_numSfx && !Q_stricmp( s_knownSfx[idx].soundName, name ) ) {
			return idx;
		}
		slot = ( slot + 1u ) & S_VITA_SFX_HASH_MASK;
	}
	return -1;
}
#endif

int   s_registrationSequence;
int   s_nextWavChunk;
float s_ambient_volume_level = 1.0f;

cvar_t *s_volume;
cvar_t *s_testsound;
cvar_t *s_khz;
cvar_t *s_show;
cvar_t *s_mixahead;
cvar_t *s_mixPreStep;
cvar_t *s_musicVolume;
cvar_t *s_separation;
cvar_t *s_loadas8bit;
int     last_init_sound;

loopSound_t loopSounds[64];

int                   s_rawend;
portable_samplepair_t s_rawsamples[MAX_RAW_SAMPLES];

soundEntity_t s_entities[MAX_GENTITIES];

sfxinfo_t sfx_infos[MAX_SFX_INFOS];
int       number_of_sfx_infos;

void ( *S_real_StartSound )( vec3_t origin, int entnum, int entchannel, int sfxHandle, float volume, float min_dist );
void ( *S_real_ClearLoopingSounds )( void );
void ( *S_real_AddLoopingSound )( const vec3_t origin, const vec3_t velocity, int sfxHandle, float volume, float min_dist );
void ( *S_real_Respatialize )( int entityNum, vec3_t origin, vec3_t axis[3] );
void ( *S_real_StopAllSounds )( qboolean stopMusic );
void ( *S_real_Update )( void );
void ( *S_real_StopSound )( int entnum, int entchannel );
void ( *S_real_SetReverb )( int roomType, float level );

void S_PrintInfo( void );

void S_SoundInfo_f( void ) {
	S_PrintInfo();
}

void S_DumpInfo( void );

void S_SoundDump_f( void ) {
	S_DumpInfo();
}

void S_Shutdown( qboolean freeSounds ) {
	int    i;
	sfx_t *sfx;

	if ( !s_soundStarted ) {
		return;
	}

	SNDDMA_Shutdown();

	s_soundStarted = 0;

	Cmd_RemoveCommand( "play" );
	Cmd_RemoveCommand( "music" );
	Cmd_RemoveCommand( "stopsound" );
	Cmd_RemoveCommand( "soundlist" );
	Cmd_RemoveCommand( "soundinfo" );

	if ( freeSounds ) {
		for ( i = 0, sfx = s_knownSfx; i < s_numSfx; i++, sfx++ ) {
			if ( sfx->soundName[0] ) {
				if ( sfx->data ) {
					Z_Free( sfx->data );
				}
				memset( sfx, 0, sizeof( *sfx ) );
			}
		}
		s_numSfx = 0;
#ifdef ALICE_VITA
		S_VitaSfxHashClear();
#endif
	}
}

/*
==================
S_FindName

Will allocate a new sfx if it isn't found
==================
*/
sfx_t *S_FindName( const char *name, int sequence ) {
	int    i;
	sfx_t *sfx;

	if ( !name ) {
		Com_DPrintf( "S_FindName: NULL\n" );
		return NULL;
	}
	if ( !name[0] ) {
		Com_DPrintf( "S_FindName: empty name\n" );
		return NULL;
	}

	if ( strlen( name ) >= MAX_QPATH ) {
		Com_DPrintf( "Sound name too long: %s", name );
		return NULL;
	}

	// see if already loaded
#ifdef ALICE_VITA
	i = S_VitaSfxHashFind( name );
	if ( i >= 0 ) {
		if ( s_knownSfx[i].registration_sequence != -1 ) {
			s_knownSfx[i].registration_sequence = sequence;
		}
		return &s_knownSfx[i];
	}
#else
	for ( i = 0; i < s_numSfx; i++ ) {
		if ( !strcmp( s_knownSfx[i].soundName, name ) ) {
			if ( s_knownSfx[i].registration_sequence != -1 ) {
				s_knownSfx[i].registration_sequence = sequence;
			}
			return &s_knownSfx[i];
		}
	}
#endif

	// find a free sfx
	for ( i = 0; i < s_numSfx; i++ ) {
		if ( !s_knownSfx[i].soundName[0] ) {
			break;
		}
	}

	if ( i == s_numSfx ) {
		if ( s_numSfx == MAX_SFX ) {
			Com_DPrintf( "S_FindName: out of sfx_t\n" );
			return NULL;
		}
		s_numSfx++;
	}

	sfx = &s_knownSfx[i];
	memset( sfx, 0, sizeof( *sfx ) );
	strcpy( sfx->soundName, name );
	sfx->registration_sequence = sequence;
#ifdef ALICE_VITA
	S_VitaSfxHashInsert( i );
#endif

	return sfx;
}

/*
=====================
S_BeginRegistration

=====================
*/
void S_BeginRegistration( void ) {
#ifdef ALICE_VITA
	// A new registration may have different search paths. Retry misses
	// now, never while replaying the same cue in the middle of a fight.
	for ( int i = 0; i < s_numSfx; ++i )
		if ( !s_knownSfx[i].data ) s_knownSfx[i].defaultSound = qfalse;
#endif
	s_registrationSequence++;
	s_knownSfx[0].registration_sequence = s_registrationSequence;
}

void S_ClearSoundData( sfx_t *sfx ) {
	sfx->data = NULL;
}

qboolean S_LoadMP3( const char *name, sfx_t *sfx );
int      load_lip_info( const char *name );

int S_RegisterSound( const char *name ) {
	sfx_t *sfx;
	int    i;

	if ( !s_soundStarted ) {
		return 0;
	}

	if ( strlen( name ) >= MAX_QPATH ) {
		Com_Printf( "Sound name exceeds MAX_QPATH\n" );
		return 0;
	}

	sfx = S_FindName( name, s_registrationSequence );
	if ( !sfx ) {
		return 0;
	}

#ifdef ALICE_VITA
	// A failed file lookup has no PCM buffer. Keep the same silent
	// result instead of reopening it on every scripted pain event.
	if ( sfx->defaultSound && !sfx->data ) return 0;
#endif
	if ( sfx->data ) {
		if ( sfx->defaultSound ) {
			return 0;
		}
		return sfx - s_knownSfx;
	}

	CL_UpdateLoadingScreen();
	if ( !S_LoadSound( sfx->soundName, sfx ) ) {
		Com_DPrintf( "Couldn't load sound: %s\n", sfx->soundName );
		sfx->defaultSound = qtrue;
		return 0;
	}
	CL_UpdateLoadingScreen();

	sfx->info_index = 0;
	for ( i = 0; i < number_of_sfx_infos; i++ ) {
		if ( !Q_stricmp( sfx->soundName, sfx_infos[i].name ) ) {
			sfx->info_index = i;
			break;
		}
	}

	load_lip_info( name );
	CL_UpdateLoadingScreen();

	return sfx - s_knownSfx;
}

int S_RegisterSong( const char *name ) {
	sfx_t *sfx;

	if ( !s_soundStarted ) {
		return 0;
	}

	sfx = S_FindName( name, s_registrationSequence );
	if ( !sfx ) {
		return 0;
	}

	if ( !sfx->data ) {
		CL_UpdateLoadingScreen();
		if ( !S_LoadMP3( sfx->soundName, sfx ) ) {
			Com_Printf( "Couldn't load song: %s\n", sfx->soundName );
		}
	}

	return sfx - s_knownSfx;
}

void S_EndRegistration( void ) {
	int    i;
	sfx_t *sfx;
#ifdef ALICE_VITA
	// SFX storage is otherwise immutable until the device is shut down.
	if ( s_soundStarted ) {
		SNDDMA_BeginPainting();
		VitaFlushWindow();
		SNDDMA_Submit();
	}
#endif

	for ( i = 0, sfx = s_knownSfx; i < s_numSfx; i++, sfx++ ) {
		if ( !sfx->soundName[0] ) {
			continue;
		}
		if ( sfx->registration_sequence && sfx->registration_sequence != s_registrationSequence ) {
			if ( sfx->data ) {
				Z_Free( sfx->data );
			}
			memset( sfx, 0, sizeof( *sfx ) );
		}
	}
#ifdef ALICE_VITA
	S_VitaSfxHashRebuild();
#endif
}

void S_UpdateEntity( int entityNum, const vec3_t origin, const vec3_t velocity, qboolean use_listener ) {
	if ( entityNum < 0 || entityNum > MAX_GENTITIES ) {
		Com_Error( ERR_DROP, "S_UpdateEntityPosition: bad entitynum %i", entityNum );
	}
	VectorCopy( origin, s_entities[entityNum].origin );
	VectorCopy( velocity, s_entities[entityNum].velocity );
	s_entities[entityNum].use_listener = use_listener;
	s_entities[entityNum].update_time = cl.serverTime;
}

void S_SetGlobalAmbientVolumeLevel( float volume ) {
	s_ambient_volume_level = volume;
}

/*
====================
S_StartSound

Validates the parms and ques the sound up
if pos is NULL, the sound will be dynamically sourced from the entity
Entchannel 0 will never override a playing sound
====================
*/
void S_StartSound( vec3_t origin, int entnum, int entchannel, int sfxHandle, float volume, float min_dist ) {
	if ( !s_soundStarted ) {
		return;
	}

	if ( sfxHandle < 0 || sfxHandle >= s_numSfx ) {
		Com_Error( ERR_DROP, "S_MILES_StartSound: handle %i out of range", sfxHandle );
	}

	if ( !sfxHandle ) {
		return;
	}

	if ( S_real_StartSound ) {
		S_real_StartSound( origin, entnum, entchannel, sfxHandle, volume, min_dist );
	}
}

/*
==================
S_StartLocalSound
==================
*/
void S_StartLocalSound( const char *sound ) {
	const char *alias;
	int         sfxHandle;

	if ( !s_soundStarted || !sound ) {
		return;
	}

	alias = Alias_FindRandom( sound );
	if ( !alias ) {
		alias = sound;
	}

	sfxHandle = S_RegisterSound( alias );
	S_StartSound( NULL, listener_number, CHAN_MENU, sfxHandle, DEFAULT_VOL, DEFAULT_MIN_DIST );
}

/*
==================
S_StopAllSounds
==================
*/
void S_StopAllSounds( qboolean stopMusic ) {
	int i;

	if ( !s_soundStarted ) {
		return;
	}

	for ( i = 0; i < MAX_GENTITIES; i++ ) {
		s_entities[i].update_time = 0;
		s_entities[i].use_listener = qfalse;
	}

	if ( S_real_StopAllSounds ) {
		S_real_StopAllSounds( stopMusic );
	}
}

/*
==================
S_ClearLoopingSounds

==================
*/
void S_ClearLoopingSounds( void ) {
	if ( !s_soundStarted ) {
		return;
	}

	if ( S_real_ClearLoopingSounds ) {
		S_real_ClearLoopingSounds();
	}
}

void S_AddLoopingSound( const vec3_t origin, const vec3_t velocity, int sfxHandle, float volume, float min_dist ) {
	if ( !s_soundStarted ) {
		return;
	}

	if ( sfxHandle < 0 || sfxHandle >= s_numSfx ) {
		Com_Error( ERR_DROP, "S_AddLoopingSound: handle %i out of range", sfxHandle );
	}

	if ( !sfxHandle ) {
		return;
	}

	if ( S_real_AddLoopingSound ) {
		S_real_AddLoopingSound( origin, velocity, sfxHandle, volume, min_dist );
	}
}

/*
============
S_Respatialize

Change the volumes of all the playing sounds for changes in their positions
============
*/
void S_Respatialize( int entityNum, vec3_t origin, vec3_t axis[3] ) {
	if ( !s_soundStarted ) {
		return;
	}

	if ( S_real_Respatialize ) {
		S_real_Respatialize( entityNum, origin, axis );
	}
}

/*
============
S_Update

Called once each time through the main loop
============
*/
void S_Update( void ) {
	if ( !s_soundStarted ) {
		return;
	}

	if ( S_real_Update ) {
		S_real_Update();
	}
}

void S_StopSound( int entnum, int channel ) {
	if ( !s_soundStarted ) {
		return;
	}

	if ( S_real_StopSound ) {
		S_real_StopSound( entnum, channel );
	}
}

void S_SetReverb( int roomType, float level ) {
	if ( !s_soundStarted ) {
		return;
	}

	if ( S_real_SetReverb ) {
		S_real_SetReverb( roomType, level );
	}
}

void S_Play( void ) {
	int  i;
	char name[256];

	i = 1;
	while ( i < Cmd_Argc() ) {
		if ( !strrchr( Cmd_Argv( i ), '.' ) ) {
			Com_sprintf( name, sizeof( name ), "%s.wav", Cmd_Argv( 1 ) );
		} else {
			Q_strncpyz( name, Cmd_Argv( i ), sizeof( name ) );
		}
		S_StartLocalSound( name );
		i++;
	}
}

void S_SoundList( void ) {
	int    i;
	sfx_t *sfx;
	int    size, total;

	total = 0;
	for ( sfx = s_knownSfx, i = 0; i < s_numSfx; i++, sfx++ ) {
		if ( sfx->registration_sequence ) {
#ifdef ALICE_VITA
			size = (int)S_VitaSfxBytes( sfx );
#else
			size = sfx->soundLength * sfx->width;
#endif
			total += size;
			Com_Printf( "(%2db) %6i : %s\n", sfx->width * 8, size, sfx->soundName );
		}
	}
	Com_Printf( "Total resident: %i\n", total );
}

#ifdef ALICE_VITA
unsigned S_VitaSfxBytes( const sfx_t *sfx ) {
	if ( !sfx || !sfx->data ) return 0;
	int samples = sfx->nativeLength > 0 ? sfx->nativeLength : sfx->soundLength;
	return samples > 0 && sfx->width > 0 ? (unsigned)samples * (unsigned)sfx->width : 0u;
}

unsigned S_VitaResidentBytes( unsigned *residentCount ) {
	unsigned total = 0, count = 0;
	for ( int i = 0; i < s_numSfx; ++i ) {
		const sfx_t *sfx = &s_knownSfx[i];
		if ( !sfx->soundName[0] ) continue;
		if ( sfx->registration_sequence && sfx->registration_sequence != s_registrationSequence )
			continue;
		if ( sfx->data ) {
			total += S_VitaSfxBytes( sfx );
			++count;
		}
	}
	if ( residentCount ) *residentCount = count;
	return total;
}

qboolean S_VitaIsSoundResident( const char *name ) {
	if ( !name || !name[0] ) return qfalse;
	int i = S_VitaSfxHashFind( name );
	if ( i < 0 ) return qfalse;
	sfx_t *sfx = &s_knownSfx[i];
	if ( sfx->data && !sfx->defaultSound ) {
		if ( sfx->registration_sequence != -1 )
			sfx->registration_sequence = s_registrationSequence;
		return qtrue;
	}
	if ( sfx->defaultSound && !sfx->data ) {
		if ( sfx->registration_sequence != -1 )
			sfx->registration_sequence = s_registrationSequence;
		return qtrue;
	}
	return qfalse;
}
#endif

channel_t *S_QUAKE_PickChannel( int entnum, int entchannel ) {
	int        ch_idx;
	channel_t *ch, *firstToDie;

	if ( entchannel < 0 ) {
		Com_Error( ERR_DROP, "S_PickChannel: entchannel<0" );
	}

	firstToDie = &s_channels[0];
	for ( ch_idx = 0, ch = s_channels; ch_idx < MAX_CHANNELS; ch_idx++, ch++ ) {
		if ( entchannel != 0 && ch->entnum == entnum && ch->entchannel == entchannel ) {
			if ( s_show->integer == 1 && ch->sfx ) {
				Com_Printf( "overrides %s\n", ch->sfx->soundName );
			}
			firstToDie = ch;
			break;
		}

		if ( ch->entnum == listener_number && entnum != listener_number && ch->sfx ) {
			continue;
		}

		if ( ch->loopSound ) {
			continue;
		}

		if ( ch->startSample < firstToDie->startSample ) {
			firstToDie = ch;
		}
	}

	memset( firstToDie, 0, sizeof( *firstToDie ) );
	return firstToDie;
}

void S_QUAKE_StartSound( vec3_t origin, int entityNum, int entchannel, int sfxHandle, float volume, float min_dist ) {
	channel_t *ch;
	sfx_t     *sfx;

	if ( !origin && ( entityNum < 0 || entityNum > MAX_GENTITIES ) ) {
		Com_Error( ERR_DROP, "S_StartSound: bad entitynum %i", entityNum );
	}

	sfx = &s_knownSfx[sfxHandle];
	if ( !sfx->data ) {
		return;
	}

	if ( s_show->integer == 1 ) {
		Com_Printf( "%i : %s\n", s_paintedtime, sfx->soundName );
	}

	// pick a channel to play on
	ch = S_QUAKE_PickChannel( entityNum, entchannel );
	if ( !ch ) {
		return;
	}

	if ( origin ) {
		VectorCopy( origin, ch->origin );
		ch->fixed_origin = qtrue;
	} else {
		ch->fixed_origin = qfalse;
	}

	ch->master_vol = 255;
	ch->entnum = entityNum;
	ch->entchannel = entchannel;
	ch->sfx = sfx;
	ch->startSample = START_SAMPLE_IMMEDIATE;
	ch->leftvol = ch->master_vol;  // these will get calced at next spatialize
	ch->rightvol = ch->master_vol; // unless the game isn't running
}

void S_QUAKE_ClearLoopingSounds( void ) {
	numLoopSounds = 0;
}

void S_QUAKE_AddLoopingSound( const vec3_t origin, const vec3_t velocity, int sfxHandle, float volume, float min_dist ) {
	sfx_t *sfx;

	if ( numLoopSounds >= 64 ) {
		return;
	}

	sfx = &s_knownSfx[sfxHandle];
	if ( !sfx->soundLength ) {
		Com_Error( ERR_DROP, "%s has length 0", sfx->soundName );
	}

	VectorCopy( origin, loopSounds[numLoopSounds].origin );
	VectorCopy( velocity, loopSounds[numLoopSounds].velocity );
	loopSounds[numLoopSounds].sfx = sfx;
	numLoopSounds++;
}

void S_QUAKE_SpatializeOrigin( vec3_t origin, float master_vol, int *left_vol, int *right_vol ) {
	vec_t  dot;
	vec_t  dist;
	vec_t  lscale, rscale, scale;
	vec3_t source_vec;

	const float dist_mult = SOUND_ATTENUATE;

	// calculate stereo seperation and distance attenuation
	VectorSubtract( origin, listener_origin, source_vec );

	dist = VectorNormalize( source_vec );
	dist -= SOUND_FULLVOLUME;
	if ( dist < 0 )
		dist = 0;      // close enough to be at full volume
	dist *= dist_mult; // different attenuation levels

	dot = -DotProduct( listener_axis[1], source_vec );

	if ( dma.channels != 1 ) {
		rscale = s_separation->value + ( 1.0 - s_separation->value ) * dot;
		lscale = s_separation->value - ( 1.0 - s_separation->value ) * dot;
		if ( rscale < 0 ) {
			rscale = 0;
		}
		if ( lscale < 0 ) {
			lscale = 0;
		}
	} else { // no attenuation = no spatialization
		rscale = 1.0;
		lscale = 1.0;
	}

	// add in distance effect
	scale = ( 1.0 - dist ) * rscale;
	*right_vol = ( master_vol * scale );
	if ( *right_vol < 0 )
		*right_vol = 0;

	scale = ( 1.0 - dist ) * lscale;
	*left_vol = ( master_vol * scale );
	if ( *left_vol < 0 )
		*left_vol = 0;
}

void S_QUAKE_AddLoopSounds( void ) {
	int          i, j;
	int          left, right, left_total, right_total;
	channel_t   *ch;
	loopSound_t *loop, *loop2;
	static int   loopFrame;

	loopFrame++;
	for ( i = 0; i < numLoopSounds; i++ ) {
		loop = &loopSounds[i];
		if ( loop->mergeFrame == loopFrame ) {
			continue; // already merged into an earlier sound
		}

		right_total = 0;
		left_total = 0;
		for ( j = i; j < numLoopSounds; j++ ) {
			loop2 = &loopSounds[j];
			if ( loop2->sfx != loop->sfx ) {
				continue;
			}
			loop2->mergeFrame = loopFrame;

			S_QUAKE_SpatializeOrigin( loop2->origin, 255, &left, &right );
			left_total += left;
			right_total += right;
		}

		if ( left_total == 0 && right_total == 0 ) {
			continue; // not audible
		}

		// allocate a channel
		ch = S_QUAKE_PickChannel( 0, 0 );
		if ( !ch ) {
			return;
		}

		if ( left_total > 255 ) {
			left_total = 255;
		}
		if ( right_total > 255 ) {
			right_total = 255;
		}
		ch->leftvol = left_total;
		ch->rightvol = right_total;
		ch->loopSound = qtrue;
		ch->sfx = loop->sfx;
	}
}


void S_QUAKE_Respatialize( int entityNum, vec3_t head, vec3_t axis[3] ) {
	int        i;
	channel_t *ch;
	vec3_t     origin;

	listener_number = entityNum;
	VectorCopy( head, listener_origin );
	VectorCopy( axis[0], listener_axis[0] );
	VectorCopy( axis[1], listener_axis[1] );
	VectorCopy( axis[2], listener_axis[2] );

	// update spatialization for dynamic sounds
	ch = s_channels;
	for ( i = 0; i < MAX_CHANNELS; i++, ch++ ) {
		if ( !ch->sfx ) {
			continue;
		}

		if ( ch->loopSound ) {
			memset( ch, 0, sizeof( *ch ) );
			continue;
		}

		// anything coming from the view entity will always be full volume
		if ( ch->entnum == listener_number ) {
			ch->leftvol = ch->master_vol;
			ch->rightvol = ch->master_vol;
		} else {
			if ( ch->fixed_origin ) {
				VectorCopy( ch->origin, origin );
			} else {
				VectorCopy( s_entities[ch->entnum].origin, origin );
			}

			S_QUAKE_SpatializeOrigin( origin, ch->master_vol, &ch->leftvol, &ch->rightvol );
		}

		if ( !ch->leftvol && !ch->rightvol ) {
			memset( ch, 0, sizeof( *ch ) );
		}
	}

	// add loopsounds
	S_QUAKE_AddLoopSounds();
}

int FGetLittleLong( fileHandle_t f ) {
	int v;

	FS_Read( &v, sizeof( v ), f );

	return LittleLong( v );
}

int FGetLittleShort( fileHandle_t f ) {
	short v;

	FS_Read( &v, sizeof( v ), f );

	return LittleShort( v );
}

// returns the length of the data in the chunk, or 0 if not found
int S_FindWavChunk( fileHandle_t f, char *chunk ) {
	char name[5];
	int  len;

	name[4] = 0;
	while ( 1 ) {
		if ( FS_Seek( f, s_nextWavChunk, FS_SEEK_SET ) ) {
			Com_Error( ERR_DROP, "CM_LoadLump: Error seeking to lump." );
		}

		if ( FS_Read( name, 4, f ) != 4 ) {
			return 0;
		}

		len = FGetLittleLong( f );
		if ( len < 0 || len > 0xfffffff ) {
			len = 0;
			break;
		}

		len = ( len + 1 ) & ~1; // pad to word boundary
		s_nextWavChunk += len + 8;

		if ( !strcmp( name, chunk ) ) {
			break;
		}
	}

	return len;
}

void S_QUAKE_ClearBuffer( void ) {
	int clear;

	if ( !s_soundStarted )
		return;

	s_rawend = 0;

	if ( dma.samplebits == 8 )
		clear = 0x80;
	else
		clear = 0;

	SNDDMA_BeginPainting();
#ifdef ALICE_VITA
	VitaDiscardWindow();
#endif
	if ( dma.buffer )
		memset( dma.buffer, clear, dma.samples * dma.samplebits / 8 );
	SNDDMA_Submit();
}

void S_QUAKE_StopAllSounds( qboolean stopMusic ) {
	if ( !s_soundStarted ) {
		return;
	}

	S_ClearLoopingSounds();

	memset( s_channels, 0, sizeof( s_channels ) );

	S_QUAKE_ClearBuffer();
}

void S_GetSoundtime( void ) {
	int        samplepos;
	static int buffers;
	static int oldsamplepos;
	int        fullsamples;

	fullsamples = dma.samples / dma.channels;

	// it is possible to miscount buffers if it has wrapped twice between
	// calls to S_Update.  Oh well.
	samplepos = SNDDMA_GetDMAPos();
	if ( samplepos < oldsamplepos ) {
		buffers++; // buffer wrapped

		if ( s_paintedtime > 0x40000000 ) { // time to chop things off to avoid 32 bit limits
			buffers = 0;
			s_paintedtime = fullsamples;
			S_StopAllSounds( qtrue );
		}
	}
	oldsamplepos = samplepos;

	s_soundtime = buffers * fullsamples + samplepos / dma.channels;

#if 0
// check to make sure that we haven't overshot
	if (s_paintedtime < s_soundtime)
	{
		Com_DPrintf ("S_Update_ : overflow\n");
		s_paintedtime = s_soundtime;
	}
#endif

	if ( dma.submission_chunk < 256 ) {
		s_paintedtime = s_soundtime + s_mixPreStep->value * dma.speed;
	} else {
		s_paintedtime = s_soundtime + dma.submission_chunk;
	}
}

/*
========================
S_ScanChannelStarts

Returns qtrue if any new sounds were started since the last mix
========================
*/
qboolean S_ScanChannelStarts( void ) {
	channel_t *ch;
	int        i;
	qboolean   newSamples;

	newSamples = qfalse;
	ch = s_channels;

	for ( i = 0; i < MAX_CHANNELS; i++, ch++ ) {
		if ( !ch->sfx || ch->loopSound ) {
			continue;
		}
		// if this channel was just started this frame,
		// set the sample count to it begins mixing
		// into the very first sample
		if ( ch->startSample == START_SAMPLE_IMMEDIATE ) {
			ch->startSample = s_paintedtime;
			newSamples = qtrue;
			continue;
		}

		// if it is completely finished by now, clear it
		if ( ch->startSample + ( ch->sfx->soundLength ) <= s_paintedtime ) {
			ch->sfx = NULL;
		}
	}

	return newSamples;
}

void S_QUAKE_Update_( void ) {
	unsigned endtime;
	int      samps;

	if ( !s_soundStarted ) {
		return;
	}

	// Updates s_soundtime
	S_GetSoundtime();

	// clear any sound effects that end before the current time,
	// and start any new sounds
	S_ScanChannelStarts();

	// mix ahead of current position
	endtime = s_soundtime + s_mixahead->value * dma.speed;

	// mix to an even submission block size
	endtime = ( endtime + dma.submission_chunk - 1 ) & ~( dma.submission_chunk - 1 );

	// never mix more than the complete buffer
	samps = dma.samples >> ( dma.channels - 1 );
	if ( endtime - s_soundtime > samps )
		endtime = s_soundtime + samps;

	SNDDMA_BeginPainting();

	S_PaintChannels( endtime );

	SNDDMA_Submit();
}

void S_QUAKE_Update( void ) {
	int        i;
	int        total;
	channel_t *ch;

	if ( !s_soundStarted ) {
		return;
	}

	//
	// debugging output
	//
	if ( s_show->integer == 2 ) {
		total = 0;
		ch = s_channels;
		for ( i = 0; i < MAX_CHANNELS; i++, ch++ ) {
			if ( ch->sfx && ( ch->leftvol || ch->rightvol ) ) {
				Com_Printf( "%3i %3i %s\n", ch->leftvol, ch->rightvol, ch->sfx->soundName );
				total++;
			}
		}

		Com_Printf( "----(%i)---- painted: %i\n", total, s_paintedtime );
	}

	// mix some sound
	S_QUAKE_Update_();
}

void S_QUAKE_StopSound( int entnum, int entchannel ) {
}

/*
================
S_Init
================
*/
void S_Init( int full ) {
	cvar_t *cv;

	Com_Printf( "\n------- sound initialization -------\n" );

	s_volume = Cvar_Get( "s_volume", "0.800000", CVAR_ARCHIVE );
	s_musicVolume = Cvar_Get( "s_musicvolume", "0.800000", CVAR_ARCHIVE );
	s_separation = Cvar_Get( "s_separation", "0.3", CVAR_ARCHIVE );
	s_khz = Cvar_Get( "s_khz", "44", CVAR_ARCHIVE | CVAR_SOUND_LATCH );
	s_loadas8bit = Cvar_Get( "s_loadas8bit", "0", CVAR_ARCHIVE | CVAR_SOUND_LATCH );
	s_mixahead = Cvar_Get( "s_mixahead", "0.2", CVAR_ARCHIVE );
	s_mixPreStep = Cvar_Get( "s_mixPreStep", "0.05", CVAR_ARCHIVE );
	s_show = Cvar_Get( "s_show", "0", CVAR_CHEAT );
	s_testsound = Cvar_Get( "s_testsound", "0", CVAR_CHEAT );

	last_init_sound = 0;
	cv = Cvar_Get( "s_initsound", "1", 0 );
	if ( !cv->integer ) {
		Com_Printf( "not initializing.\n" );
		Com_Printf( "------------------------------------\n" );
		s_soundStarted = 0;
		return;
	}

	Cmd_AddCommand( "play", S_Play );
	Cmd_AddCommand( "soundlist", S_SoundList );
	Cmd_AddCommand( "soundinfo", S_SoundInfo_f );
	Cmd_AddCommand( "sounddump", S_SoundDump_f );

	if ( SNDDMA_Init() ) {
		last_init_sound = 1;
		s_soundStarted = 1;
		s_soundtime = 0;
		s_paintedtime = 0;
		if ( full ) {
			s_numSfx = 0;
			S_StopAllSounds( qtrue );
		}
#ifdef ALICE_VITA
		S_VitaSfxHashRebuild();
#endif
		S_FindName( "***DEFAULT***", -1 );
		S_SoundInfo_f();
	}

	Com_Printf( "------------------------------------\n" );
}
