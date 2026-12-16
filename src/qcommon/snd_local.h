// snd_local.h -- private sound definations

#ifndef __SND_LOCAL_H__
#define __SND_LOCAL_H__

#include "q_shared.h"
#include "qcommon.h"
#ifdef ALICE_VITA
typedef struct vita_sample_s *HSAMPLE;
#else
#include "mss.h"
#endif

typedef struct {
	int			left;	// the final values will be clamped to +/- 0x00ffff00 and shifted down
	int			right;
} portable_samplepair_t;

typedef struct sfx_s {
	qboolean		defaultSound;
	int 			soundLength;
	int				width;
	void			*data;
	char 			soundName[ MAX_QPATH ];
	int				registration_sequence;
	int				info_index;
	float			duration;
#ifdef ALICE_VITA
	int				nativeRate;
	int				nativeLength;
#endif
} sfx_t;

typedef struct {
	int			channels;
	int			samples;				// mono samples in buffer
	int			submission_chunk;		// don't mix less than this #
	int			samplebits;
	int			speed;
	byte		*buffer;
} dma_t;

#define	MAX_SFX_INFOS	1000

typedef struct {
	char		name[ MAX_QPATH ];
	float		mindist;
	float		volume;
	int			loopstart;
	int			loopend;
	int			maxnumber;
	float		maxfactor;
	int			localsound;
} sfxinfo_t;

#define START_SAMPLE_IMMEDIATE	0x7fffffff

typedef struct
{
	sfx_t		*sfx;
	int			leftvol;		// 0-255 volume after spatialization
	int			rightvol;		// 0-255 volume after spatialization
	int			startSample;	// START_SAMPLE_IMMEDIATE = set immediately on next mix
	int			entnum;			// to allow overriding a specific sound
	int			entchannel;		// to allow overriding a specific sound
	vec3_t		origin;			// only use if fixed_origin is set
	int			master_vol;		// 0-255 volume before spatialization
	qboolean	fixed_origin;	// use origin instead of fetching entnum's origin
	int			loopSound;
} channel_t;

typedef struct {
	vec3_t		origin;
	vec3_t		velocity;
	float		update_time;
	int			use_listener;
} soundEntity_t;

typedef struct {
	HSAMPLE		handle;
	int			song;
	int			fading;
	int			fade_start;
	int			fade_time;
	int			active;
	int			looping;
} music_channel_t;

#define	SONG_LOOP			1
#define	SONG_RESTART		2
#define	SONG_INTERRUPT		4

typedef struct {
	char		name[ 32 ];
	char		path[ MAX_QPATH ];
	int			mood;
	int			flags;
	float		volume;
	float		fadetime;
	int			position;
	int			reserved;
	sfx_t		*sfx;
} music_song_t;

/*
====================================================================

  SYSTEM SPECIFIC FUNCTIONS

====================================================================
*/

qboolean	SNDDMA_Init( void );

// gets the current DMA position
int	SNDDMA_GetDMAPos( void );

void	SNDDMA_Shutdown( void );

void	SNDDMA_BeginPainting( void );

void	SNDDMA_Submit( void );
#ifdef ALICE_VITA
void VitaConsumeWindow( int pos, int frames );
void VitaDiscardWindow( void );
void VitaFlushWindow( void );
#endif

//====================================================================

#define	MAX_CHANNELS			32

extern	channel_t   s_channels[MAX_CHANNELS];

extern	int	s_paintedtime;
extern	int		s_rawend;
extern	dma_t	dma;

#define	MAX_RAW_SAMPLES	8192
extern	portable_samplepair_t	s_rawsamples[MAX_RAW_SAMPLES];

extern	cvar_t	*s_volume;
extern	cvar_t	*s_khz;
extern	cvar_t	*s_show;
extern	cvar_t	*s_mixahead;
extern	cvar_t	*s_testsound;
extern	cvar_t	*s_separation;
extern	cvar_t	*s_mixPreStep;
extern	cvar_t	*s_musicVolume;
extern	cvar_t	*s_loadas8bit;

extern	sfxinfo_t	sfx_infos[MAX_SFX_INFOS];
extern	int			number_of_sfx_infos;
extern	soundEntity_t	s_entities[MAX_GENTITIES];
extern	music_channel_t	s_musicChannels[2];
#define	MAX_MUSIC_SONGS	16
extern	music_song_t	music_songs[ MAX_MUSIC_SONGS ];

extern	void	( *S_real_StartSound )( vec3_t origin, int entnum, int entchannel, int sfxHandle, float volume, float min_dist );
extern	void	( *S_real_ClearLoopingSounds )( void );
extern	void	( *S_real_AddLoopingSound )( const vec3_t origin, const vec3_t velocity, int sfxHandle, float volume, float min_dist );
extern	void	( *S_real_Respatialize )( int entityNum, vec3_t origin, vec3_t axis[3] );
extern	void	( *S_real_StopAllSounds )( qboolean stopMusic );
extern	void	( *S_real_Update )( void );
extern	void	( *S_real_StopSound )( int entnum, int entchannel );
extern	void	( *S_real_SetReverb )( int roomType, float level );

#ifdef ALICE_VITA
#define		MAX_SFX			1024
#else
#define		MAX_SFX			700
#endif
extern	sfx_t	s_knownSfx[ MAX_SFX ];
extern	int	s_numSfx;
#ifdef ALICE_VITA
unsigned	S_VitaSfxBytes( const sfx_t *sfx );
unsigned	S_VitaResidentBytes( unsigned *residentCount );
qboolean	S_VitaIsSoundResident( const char *name );
#endif

extern	int	s_soundStarted;
extern	int	s_soundPaused;
extern	int	s_registrationSequence;
extern	int	s_soundtime;
extern	int	listener_number;
extern	int	last_init_sound;
extern	float	s_ambient_volume_level;
extern	int	s_nextWavChunk;
extern	int	USE_MILES;

extern	int	music_loaded;
extern	int	music_active;
extern	int	music_currentsong;
extern	int	music_nextmood;
extern	int	music_fallback_mood;
extern	int	music_numsongs;
extern	char	current_soundtrack[128];
extern	float	old_music_volume;
extern	float	music_volume;
extern	float	new_music_volume;
extern	float	music_volume_fade_time;
extern	int	music_fadestarttime;
extern	int	music_fadedirection;
extern	int	music_volume_changed;

#ifndef ALICE_VITA
extern int ( AILCALL *AIL_sample_status )( HSAMPLE handle );
#endif

qboolean	S_LoadSound( const char *name, sfx_t *sfx );
void	S_PaintChannels( int endtime );

void	S_QUAKE_StartSound( vec3_t origin, int entityNum, int entchannel, int sfxHandle, float volume, float min_dist );
void	S_QUAKE_ClearLoopingSounds( void );
void	S_QUAKE_AddLoopingSound( const vec3_t origin, const vec3_t velocity, int sfxHandle, float volume, float min_dist );
void	S_QUAKE_Respatialize( int entityNum, vec3_t head, vec3_t axis[3] );
void	S_QUAKE_StopAllSounds( qboolean stopMusic );
void	S_QUAKE_Update( void );
void	S_QUAKE_StopSound( int entnum, int entchannel );

#endif
