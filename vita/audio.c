#include <psp2/audioout.h>
#include <psp2/kernel/threadmgr.h>
#include "snd_local.h"
#include "snd_public.h"
#include "client.h"
#include "bg_public.h"
#include "alias.h"
#include "tiki.h"
#include "snd_vita_preload.h"
#include "audio_mix.h"
#include "music/player.h"

extern void load_sfx_info( void );

enum { FRAMES = 512, SAMPLES = 32768, OUT_BUFFERS = 3, MAX_VITA_LOOPS = 64 };
typedef struct {
	float min_dist;
	float origin_time;
	int   at_listener;
} vitaChannelMeta_t;

typedef struct {
	vec3_t origin;
	sfx_t *sfx;
	float  volume;
	float  min_dist;
	int    at_listener;
	int    mergeFrame;
} vitaLoopSound_t;

static short ring[SAMPLES];
// sceAudioOutOutput returns as soon as the buffer is accepted by DMA while the
// hardware mixer is still reading it; triple-buffering prevents overwriting a
// live DMA buffer (which caused periodic 512-frame / 93.75 Hz crackling).
static short out_blocks[OUT_BUFFERS][FRAMES * 2] __attribute__((aligned(64)));
static SceUID thread = -1, lock = -1;
static int port = -1, cursor, running;
static float gain = 1.0f;
static int fadeStart, fadeDuration;
static vitaChannelMeta_t vita_channels[MAX_CHANNELS];
static vitaLoopSound_t vita_loops[MAX_VITA_LOOPS];
static int vita_numLoops;
static vec3_t vita_listener_origin;
static vec3_t vita_listener_axis[3];
static int vita_listener_valid;
int USE_MILES = 0;

typedef struct {
	dtiki_t *tikis[MAX_MODELS];
	unsigned tiki_count;
} VitaPreloadCtx;

static int vita_pl_read_file( void *ctx, const char *path, void **out ) {
	(void)ctx;
	*out = NULL;
	return FS_ReadFileEx( path, out, qtrue );
}

static void vita_pl_free_file( void *ctx, void *buf ) {
	(void)ctx;
	if ( buf ) FS_FreeFile( buf );
}

static int vita_pl_estimate_wav( void *ctx, const char *path ) {
	(void)ctx;
	int len = FS_VitaPackedFileSize( path );
	if ( len > 44 ) return len - 44;
	if ( len > 0 ) return len;
	return -1;
}

static unsigned vita_pl_resident_bytes( void *ctx, unsigned *resident_count ) {
	(void)ctx;
	return S_VitaResidentBytes( resident_count );
}

static int vita_pl_is_resident( void *ctx, const char *path ) {
	(void)ctx;
	return S_VitaIsSoundResident( path ) ? 1 : 0;
}

static unsigned vita_pl_register_sound( void *ctx, const char *path ) {
	(void)ctx;
	int handle = S_RegisterSound( path );
	if ( handle <= 0 ) return 0;
	return S_VitaSfxBytes( &s_knownSfx[handle] );
}

static void vita_pl_register_sprite( void *ctx, const char *path ) {
	(void)ctx;
	re.RegisterModel( path );
}

static void vita_pl_register_shader( void *ctx, const char *path ) {
	(void)ctx;
	re.RegisterShader( path );
}

static void vita_pl_collect_alias_matches( VitaPreloadState *st, const AliasList_t *list,
                                           const char *alias, VitaPreloadTier tier ) {
	if ( !list || !alias || !alias[0] ) return;
	size_t alen = strlen( alias );
	for ( const AliasListNode_t *n = list->data_list; n; n = n->next ) {
		if ( !n->alias_name[0] || !n->real_name[0] ) continue;
		if ( vita_pl_strnicmp( n->alias_name, alias, alen ) == 0 &&
		     n->alias_name[alen] != '_' &&
		     vita_pl_ends_with( n->real_name, ".wav" ) ) {
			VitaPreloadTier t = vita_pl_strnicmp( n->alias_name, "cat_snide", 9 ) == 0
				? VITA_PL_TIER_4C_IDLE_VO
				: ( vita_pl_is_vo_path( n->real_name ) ? VITA_PL_TIER_4A_SCRIPT_VO : tier );
			vita_pl_add_wav( st, n->real_name, t );
		}
	}
}

static void vita_pl_resolve_alias( void *ctx, VitaPreloadState *st, const char *alias,
                                   VitaPreloadTier tier ) {
	VitaPreloadCtx *pctx = (VitaPreloadCtx *)ctx;
	const AliasList_t *global = Alias_GetGlobalList();
	if ( global ) {
		vita_pl_collect_alias_matches( st, global, alias, tier );
	}
	for ( unsigned i = 0; i < pctx->tiki_count; ++i ) {
		const dtiki_t *tiki = pctx->tikis[i];
		if ( tiki && tiki->alias_list ) {
			vita_pl_collect_alias_matches( st, (const AliasList_t *)tiki->alias_list, alias, tier );
		}
	}
}

static void vita_pl_scan_tiki_cmd( VitaPreloadState *st, const dtiki_t *tiki,
                                   const dtikicmd_t *cmd ) {
	if ( !cmd || cmd->num_args <= 0 || cmd->num_args > MAX_ARGS_PER_CMD ) return;
	const char *c0 = (const char *)cmd + cmd->ofs_args[0];

	if ( ( !Q_stricmp( c0, "alias" ) || !Q_stricmp( c0, "aliascache" ) ) && cmd->num_args >= 3 ) {
		const char *al = (const char *)cmd + cmd->ofs_args[1];
		const char *val = (const char *)cmd + cmd->ofs_args[2];
		if ( vita_pl_ends_with( val, ".wav" ) ) {
			VitaPreloadTier t = !Q_stricmpn( al, "cat_snide", 9 )
				? VITA_PL_TIER_4C_IDLE_VO
				: ( vita_pl_is_vo_path( val ) ? VITA_PL_TIER_4A_SCRIPT_VO : VITA_PL_TIER_2_TIKI );
			vita_pl_add_wav( st, val, t );
		} else if ( vita_pl_ends_with( val, ".tik" ) ) {
			vita_pl_add_tiki( st, val, 0 );
		} else if ( vita_pl_ends_with( val, ".spr" ) ) {
			vita_pl_add_sprite( st, val );
		}
		return;
	}

	if ( ( !Q_stricmp( c0, "cache" ) || !Q_stricmp( c0, "projectile" ) ) && cmd->num_args >= 2 ) {
		const char *val = (const char *)cmd + cmd->ofs_args[1];
		if ( vita_pl_ends_with( val, ".wav" ) ) {
			vita_pl_add_wav( st, val, vita_pl_is_vo_path( val ) ? VITA_PL_TIER_4A_SCRIPT_VO : VITA_PL_TIER_2_TIKI );
		} else if ( vita_pl_ends_with( val, ".tik" ) ) {
			vita_pl_add_tiki( st, val, 0 );
		} else if ( vita_pl_ends_with( val, ".spr" ) ) {
			vita_pl_add_sprite( st, val );
		}
		return;
	}

	if ( vita_pl_is_sound_cmd( c0 ) && cmd->num_args >= 2 ) {
		const char *val = (const char *)cmd + cmd->ofs_args[1];
		if ( vita_pl_ends_with( val, ".wav" ) ) {
			vita_pl_add_wav( st, val, vita_pl_is_vo_path( val ) ? VITA_PL_TIER_4A_SCRIPT_VO : VITA_PL_TIER_2_TIKI );
		} else {
			if ( tiki && tiki->alias_list ) {
				vita_pl_collect_alias_matches( st, (const AliasList_t *)tiki->alias_list, val, VITA_PL_TIER_2_TIKI );
			}
			vita_pl_add_alias( st, val, VITA_PL_TIER_2_TIKI );
		}
		return;
	}

	if ( ( !Q_stricmp( c0, "swipeon" ) || !Q_stricmp( c0, "beamshader" ) || !Q_stricmp( c0, "shader" ) ) &&
	     cmd->num_args >= 2 ) {
		const char *val = (const char *)cmd + cmd->ofs_args[1];
		if ( vita_pl_ends_with( val, ".spr" ) ) vita_pl_add_sprite( st, val );
		else vita_pl_add_shader( st, val );
		return;
	}

	// Scan emitter/spawn/model argument lists for sprites, shaders, and inline cues.
	for ( int j = 1; j < cmd->num_args; ++j ) {
		const char *arg = (const char *)cmd + cmd->ofs_args[j];
		if ( vita_pl_ends_with( arg, ".spr" ) ) {
			vita_pl_add_sprite( st, arg );
		} else if ( vita_pl_ends_with( arg, ".wav" ) ) {
			vita_pl_add_wav( st, arg, vita_pl_is_vo_path( arg ) ? VITA_PL_TIER_4A_SCRIPT_VO : VITA_PL_TIER_2_TIKI );
		} else if ( ( !Q_stricmp( arg, "beamshader" ) || !Q_stricmp( arg, "shader" ) ) && j + 1 < cmd->num_args ) {
			const char *next = (const char *)cmd + cmd->ofs_args[++j];
			if ( vita_pl_ends_with( next, ".spr" ) ) vita_pl_add_sprite( st, next );
			else vita_pl_add_shader( st, next );
		}
	}
}

static void vita_pl_scan_loaded_tiki( VitaPreloadState *st, VitaPreloadCtx *pctx, dtiki_t *tiki ) {
	if ( !tiki ) return;
	for ( unsigned k = 0; k < pctx->tiki_count; ++k ) {
		if ( pctx->tikis[k] == tiki ) return;
	}
	if ( pctx->tiki_count < MAX_MODELS ) {
		pctx->tikis[pctx->tiki_count++] = tiki;
	}

	if ( tiki->ofs_server_initcmds > 0 && tiki->num_server_initcmds > 0 ) {
		const dtikicmd_t *cmds = (const dtikicmd_t *)( (const byte *)tiki + tiki->ofs_server_initcmds );
		for ( int i = 0; i < tiki->num_server_initcmds; ++i ) {
			vita_pl_scan_tiki_cmd( st, tiki, &cmds[i] );
		}
	}
	if ( tiki->ofs_client_initcmds > 0 && tiki->num_client_initcmds > 0 ) {
		const dtikicmd_t *cmds = (const dtikicmd_t *)( (const byte *)tiki + tiki->ofs_client_initcmds );
		for ( int i = 0; i < tiki->num_client_initcmds; ++i ) {
			vita_pl_scan_tiki_cmd( st, tiki, &cmds[i] );
		}
	}
	if ( tiki->alias_list ) {
		const AliasList_t *al = (const AliasList_t *)tiki->alias_list;
		for ( const AliasListNode_t *n = al->data_list; n; n = n->next ) {
			if ( vita_pl_ends_with( n->real_name, ".wav" ) ) {
				VitaPreloadTier t = !Q_stricmpn( n->alias_name, "cat_snide", 9 )
					? VITA_PL_TIER_4C_IDLE_VO
					: ( vita_pl_is_vo_path( n->real_name ) ? VITA_PL_TIER_4A_SCRIPT_VO : VITA_PL_TIER_2_TIKI );
				vita_pl_add_wav( st, n->real_name, t );
			}
		}
	}
	for ( int a = 0; a < tiki->num_anims; ++a ) {
		if ( tiki->ofs_animdefs[a] <= 0 ) continue;
		const dtikianimdef_t *animdef = (const dtikianimdef_t *)( (const byte *)tiki + tiki->ofs_animdefs[a] );
		if ( animdef->ofs_client_cmds > 0 && animdef->num_client_cmds > 0 ) {
			const dtikicmd_t *cmds = (const dtikicmd_t *)( (const byte *)animdef + animdef->ofs_client_cmds );
			for ( int i = 0; i < animdef->num_client_cmds; ++i ) {
				vita_pl_scan_tiki_cmd( st, tiki, &cmds[i] );
			}
		}
		if ( animdef->ofs_server_cmds > 0 && animdef->num_server_cmds > 0 ) {
			const dtikicmd_t *cmds = (const dtikicmd_t *)( (const byte *)animdef + animdef->ofs_server_cmds );
			for ( int i = 0; i < animdef->num_server_cmds; ++i ) {
				vita_pl_scan_tiki_cmd( st, tiki, &cmds[i] );
			}
		}
	}
}

// Automatically discover and preload level audio, lip sidecars, impact sprites,
// and shaders from loaded TIKIs, map scripts, sound-manager scripts, and dialog
// tables under a strict resident RAM ceiling. No sound is played here.
void Vita_PreloadCues( const char *map ) {
	unsigned start = Sys_Milliseconds();
	VitaPreloadState *st = (VitaPreloadState *)calloc( 1, sizeof( *st ) );
	VitaPreloadCtx *pctx = (VitaPreloadCtx *)calloc( 1, sizeof( *pctx ) );
	if ( !st || !pctx ) {
		free( st );
		free( pctx );
		return;
	}
	vita_pl_init( st );

	if ( map && !Q_stricmp( map, "maps/fortress2.bsp" ) ) {
		// The first snapshot requests this absent cue. Seed the normal
		// failed-sound cache; real replacements still go through P2 limits.
		const char *fire = "sound/environment/fire/fk_fire4.wav";
		if ( FS_ReadFileEx( fire, NULL, qtrue ) < 0 )
			S_RegisterSound( fire );
		else
			vita_pl_add_wav( st, fire, VITA_PL_TIER_2_TIKI );
	}

	// Tier 1: Shared scripts (Func_Sound_Init global aliases) and universal combat/drop cues.
	vita_pl_add_script( st, "scripts/sound.scr", VITA_PL_TIER_1_CORE, 0 );
	vita_pl_add_script( st, "scripts/utils.scr", VITA_PL_TIER_1_CORE, 0 );
	vita_pl_add_script( st, "scripts/csb.scr",   VITA_PL_TIER_1_CORE, 0 );

	static const char *const sharedCues[] = {
		"sound/item/essence/small/mtespu.wav",
		"sound/item/essence/small/mtemactive.wav",
		"sound/item/essence/small/mtempu.wav",
		"sound/item/essence/small/mtesactive.wav",
		"sound/item/essence/large/mtespu.wav",
		"sound/item/essence/large/mtemactive.wav",
		"sound/item/essence/large/mtempu.wav",
		"sound/item/essence/large/mtesactive.wav",
		"sound/item/essence/super/mtespu.wav",
		"sound/item/essence/super/mtemactive.wav",
		"sound/item/essence/super/mtempu.wav",
		"sound/item/essence/super/mtesactive.wav",
		"sound/weapon/shared/weapon_reappear.wav",
		"sound/weapon/shared/spurt.wav",
		"sound/weapon/knife/knife_spin.wav",
		"sound/weapon/knife/knife_phit_flesh1.wav",
		"sound/weapon/knife/knife_phit_flesh2.wav",
		"sound/weapon/knife/knife_phit_flesh3.wav",
		"sound/weapon/knife/knife_phit_world1.wav",
		"sound/weapon/knife/knife_phit_world2.wav",
		"sound/weapon/knife/knife_phit_world3.wav",
		"sound/character/cheshire_cat/appear.wav",
		"sound/character/cheshire_cat/disappear.wav",
		"snd_onfire"
	};
	for ( unsigned i = 0; i < sizeof( sharedCues ) / sizeof( sharedCues[0] ); ++i ) {
		vita_pl_add_wav( st, sharedCues[i], VITA_PL_TIER_1_CORE );
	}

	// Universal Level::SpawnEntities cachelist & impact sprites/shaders (recovered on savegame restore).
	static const char *const sharedSprites[] = {
		"meta_ring.spr", "meta.spr", "sparkcenter1.spr", "spark1.spr",
		"blood1_decal.spr", "blood2_decal.spr", "blood3_decal.spr",
		"blood4_decal.spr", "blood5_decal.spr", "blood6_decal.spr",
		"blood_drip.spr", "blood_drip2.spr", "blood_spray.spr", "blood_spray2.spr"
	};
	for ( unsigned i = 0; i < sizeof( sharedSprites ) / sizeof( sharedSprites[0] ); ++i ) {
		vita_pl_add_sprite( st, sharedSprites[i] );
	}
	static const char *const sharedShaders[] = {
		"beamshader", "antisuckshader",
		"powerups/iceblock1", "powerups/iceblock2", "powerups/stealth",
		"powerups/shock1", "powerups/rage", "powerups/queen2", "powerups/gryphon"
	};
	for ( unsigned i = 0; i < sizeof( sharedShaders ) / sizeof( sharedShaders[0] ); ++i ) {
		vita_pl_add_shader( st, sharedShaders[i] );
	}

	// Warm universal combat/restore TIKI models already expected on every fresh map.
	static const char *const sharedTikis[] = {
		"models/fx_thrownweapon.tik",
		"models/fx_bspurt2.tik",
		"models/fx_blood2.tik",
		"models/blood_spray.tik",
		"models/w_me_large.tik"
	};
	for ( unsigned i = 0; i < sizeof( sharedTikis ) / sizeof( sharedTikis[0] ); ++i ) {
		qhandle_t h = re.RegisterModel( sharedTikis[i] );
		if ( h ) {
			int th = re.GetHandle( h );
			if ( th >= 0 ) vita_pl_scan_loaded_tiki( st, pctx, TIKI_GetTiki( th ) );
		}
	}

	// Tier 2: Scan every loaded TIKI from CS_MODELS and every shader from CS_IMAGES.
	for ( int i = 1; i < MAX_MODELS; ++i ) {
		int ofs = cl.gameState.stringOffsets[CS_MODELS + i];
		if ( !ofs ) continue;
		const char *name = cl.gameState.stringData + ofs;
		if ( !name[0] ) continue;
		if ( vita_pl_ends_with( name, ".tik" ) ) {
			qhandle_t h = re.RegisterModel( name );
			if ( h ) {
				int th = re.GetHandle( h );
				if ( th >= 0 ) vita_pl_scan_loaded_tiki( st, pctx, TIKI_GetTiki( th ) );
			}
		} else if ( vita_pl_ends_with( name, ".spr" ) ) {
			vita_pl_add_sprite( st, name );
		}
	}
	for ( int i = 1; i < MAX_IMAGES; ++i ) {
		int ofs = cl.gameState.stringOffsets[CS_IMAGES + i];
		if ( !ofs ) continue;
		const char *name = cl.gameState.stringData + ofs;
		if ( name[0] ) vita_pl_add_shader( st, name );
	}

	// Tiers 3 & 4: Queue current map's .scr (and #include tree), .snd, and .tlk.
	if ( map && map[0] ) {
		const char *base = map;
		if ( !Q_stricmpn( base, "maps/", 5 ) || !Q_stricmpn( base, "maps\\", 5 ) ) base += 5;
		char stem[MAX_QPATH];
		size_t slen = 0;
		while ( base[slen] && base[slen] != '.' && base[slen] != '$' && slen + 1 < sizeof( stem ) ) {
			stem[slen] = (char)tolower( (unsigned char)base[slen] );
			++slen;
		}
		stem[slen] = '\0';
		if ( slen > 0 ) {
			char path[MAX_QPATH];
			Com_sprintf( path, sizeof( path ), "maps/%s.scr", stem );
			vita_pl_add_script( st, path, VITA_PL_TIER_3_SCRIPT_SFX, 0 );
			Com_sprintf( path, sizeof( path ), "maps/%s.snd", stem );
			vita_pl_add_script( st, path, VITA_PL_TIER_3_SCRIPT_SFX, 0 );
			Com_sprintf( path, sizeof( path ), "dialog/%s.tlk", stem );
			vita_pl_add_script( st, path, VITA_PL_TIER_4B_TLK_VO, 1 );
		}
	}

	VitaPreloadOps ops = {
		pctx,
		vita_pl_read_file,
		vita_pl_free_file,
		vita_pl_estimate_wav,
		vita_pl_resident_bytes,
		vita_pl_is_resident,
		vita_pl_register_sound,
		vita_pl_register_sprite,
		vita_pl_register_shader,
		vita_pl_resolve_alias
	};
	VitaPreloadStats stats = { 0 };
	vita_pl_execute( st, &ops, VITA_PL_DEFAULT_BUDGET_BYTES, MAX_SFX - 64, &stats );

	Com_DPrintf( "VITA: preload map=%s cues=%u bytes=%u resident=%u/%u budget=%u skip=%u spr=%u sh=%u scr=%u tik=%u ms=%u\n",
	             map ? map : "", stats.loaded_sounds, stats.loaded_bytes,
	             stats.resident_sounds, stats.resident_bytes, VITA_PL_DEFAULT_BUDGET_BYTES,
	             stats.skipped_budget, stats.sprites_warmed, stats.shaders_warmed,
	             stats.scripts_scanned, stats.tikis_scanned,
	             (unsigned)Sys_Milliseconds() - start );

	free( pctx );
	free( st );
}

static void vita_update_ambient_duck( void ) {
	S_SetGlobalAmbientVolumeLevel( cls.state == CA_ACTIVE && cl.snap.ps.stats[STAT_CINEMATIC] ? 0.5f : 1.0f );
}

static int vita_channel_is_voice( int entchannel ) {
	return entchannel == CHAN_DIALOG || entchannel == CHAN_DIALOG_SECONDARY || entchannel == CHAN_MENU;
}

static int vita_channel_at_listener( const channel_t *ch, const vitaChannelMeta_t *meta ) {
	return meta->at_listener
	    || ( !ch->fixed_origin && ( ch->entnum == listener_number || s_entities[ch->entnum].use_listener ) );
}

static int vita_under_instance_limit( const sfx_t *sfx, const sfxinfo_t *info ) {
	if ( info->maxnumber <= 0 ) return 1;
	int count = 0;
	for ( int i = 0; i < MAX_CHANNELS; ++i ) {
		if ( !s_channels[i].loopSound && s_channels[i].sfx == sfx ) {
			if ( ++count >= info->maxnumber ) return 0;
		}
	}
	return 1;
}

static channel_t *vita_pick_channel( int entnum, int entchannel, int allow_steal_protected ) {
	if ( entchannel < 0 ) {
		Com_Error( ERR_DROP, "S_PickChannel: entchannel<0" );
	}

	if ( entchannel != 0 ) {
		for ( int i = 0; i < MAX_CHANNELS; ++i ) {
			channel_t *ch = &s_channels[i];
			if ( ch->sfx && !ch->loopSound && ch->entnum == entnum && ch->entchannel == entchannel ) {
				if ( s_show->integer == 1 ) {
					Com_Printf( "overrides %s\n", ch->sfx->soundName );
				}
				memset( ch, 0, sizeof( *ch ) );
				memset( &vita_channels[i], 0, sizeof( vita_channels[i] ) );
				return ch;
			}
		}
	}

	for ( int i = 0; i < MAX_CHANNELS; ++i ) {
		if ( !s_channels[i].sfx ) {
			memset( &s_channels[i], 0, sizeof( s_channels[i] ) );
			memset( &vita_channels[i], 0, sizeof( vita_channels[i] ) );
			return &s_channels[i];
		}
	}

	int best = -1;
	int best_silent = 0;
	for ( int i = 0; i < MAX_CHANNELS; ++i ) {
		const channel_t *ch = &s_channels[i];
		if ( ch->loopSound ) continue;
		if ( !allow_steal_protected ) {
			if ( vita_channel_is_voice( ch->entchannel ) || vita_channels[i].at_listener ) continue;
			if ( !ch->fixed_origin && ch->entnum == listener_number && entnum != listener_number ) continue;
		}
		int silent = !ch->leftvol && !ch->rightvol;
		if ( best < 0 || ( silent && !best_silent )
		     || ( silent == best_silent && ch->startSample < s_channels[best].startSample ) ) {
			best = i;
			best_silent = silent;
		}
	}

	if ( best < 0 ) return NULL;
	memset( &s_channels[best], 0, sizeof( s_channels[best] ) );
	memset( &vita_channels[best], 0, sizeof( vita_channels[best] ) );
	return &s_channels[best];
}

static void VitaSound_StartSound( vec3_t origin, int entityNum, int entchannel, int sfxHandle, float volume, float min_dist ) {
	if ( !origin && ( entityNum < 0 || entityNum > MAX_GENTITIES ) ) {
		Com_Error( ERR_DROP, "S_StartSound: bad entitynum %i", entityNum );
	}

	sfx_t *sfx = &s_knownSfx[sfxHandle];
	if ( !sfx->data ) return;

	const sfxinfo_t *info = &sfx_infos[sfx->info_index];
	int is_voice = vita_channel_is_voice( entchannel );
	if ( !is_voice && !vita_under_instance_limit( sfx, info ) ) return;

	int master_vol = vita_audio_master_vol( volume, info->volume );
	if ( master_vol <= 0 ) return;

	if ( s_show->integer == 1 ) {
		Com_Printf( "%i : %s\n", s_paintedtime, sfx->soundName );
	}

	channel_t *ch = vita_pick_channel( entityNum, entchannel, is_voice );
	if ( !ch ) return;

	int idx = (int)( ch - s_channels );
	vitaChannelMeta_t *meta = &vita_channels[idx];
	meta->min_dist = vita_audio_min_dist( min_dist, info->mindist );
	meta->at_listener = vita_audio_is_local( info->localsound, entchannel, min_dist,
	                                         CHAN_MENU, CHAN_DIALOG, CHAN_DIALOG_SECONDARY,
	                                         (float)LEVEL_WIDE_MIN_DIST );

	if ( entityNum >= 0 && entityNum < MAX_GENTITIES && entityNum != ENTITYNUM_NONE && entityNum != ENTITYNUM_WORLD ) {
		ch->entnum = entityNum;
		ch->fixed_origin = qfalse;
		if ( origin ) {
			VectorCopy( origin, ch->origin );
			meta->origin_time = cl.serverTime > 0 ? (float)( cl.serverTime - 1 ) : 0.0f;
		} else if ( s_entities[entityNum].update_time > 0.0f ) {
			VectorCopy( s_entities[entityNum].origin, ch->origin );
			meta->origin_time = s_entities[entityNum].update_time;
		} else {
			VectorClear( ch->origin );
			meta->origin_time = 0.0f;
		}
	} else {
		ch->entnum = 0;
		ch->fixed_origin = qtrue;
		if ( origin ) {
			VectorCopy( origin, ch->origin );
		} else {
			VectorClear( ch->origin );
			meta->at_listener = 1;
		}
		meta->origin_time = 0.0f;
	}

	ch->master_vol = master_vol;
	ch->entchannel = entchannel;
	ch->sfx = sfx;
	ch->startSample = START_SAMPLE_IMMEDIATE;

	if ( vita_channel_at_listener( ch, meta ) || !vita_listener_valid ) {
		ch->leftvol = ch->master_vol;
		ch->rightvol = ch->master_vol;
	} else {
		vec3_t pos;
		if ( !ch->fixed_origin && s_entities[ch->entnum].update_time > meta->origin_time ) {
			VectorCopy( s_entities[ch->entnum].origin, pos );
		} else {
			VectorCopy( ch->origin, pos );
		}
		vita_audio_spatialize( pos, vita_listener_origin, vita_listener_axis[1],
		                       (float)ch->master_vol, meta->min_dist, s_separation->value,
		                       dma.channels != 1, &ch->leftvol, &ch->rightvol, NULL );
	}
}

static void VitaSound_ClearLoopingSounds( void ) {
	vita_numLoops = 0;
}

static void VitaSound_AddLoopingSound( const vec3_t origin, const vec3_t velocity, int sfxHandle, float volume, float min_dist ) {
	(void)velocity;
	if ( vita_numLoops >= MAX_VITA_LOOPS ) return;

	sfx_t *sfx = &s_knownSfx[sfxHandle];
	if ( !sfx->soundLength ) return;

	const sfxinfo_t *info = &sfx_infos[sfx->info_index];
	vitaLoopSound_t *loop = &vita_loops[vita_numLoops++];
	VectorCopy( origin, loop->origin );
	loop->sfx = sfx;
	loop->volume = vita_audio_clamp( volume < 0.0f ? info->volume : volume, 0.0f, 1.0f );
	loop->min_dist = vita_audio_min_dist( min_dist, info->mindist );
	loop->at_listener = info->localsound != 0 || min_dist >= (float)LEVEL_WIDE_MIN_DIST;
	loop->mergeFrame = 0;
}

static void VitaSound_AddLoopSounds( void ) {
	static int loopFrame;
	++loopFrame;

	float amb = vita_audio_clamp( s_ambient_volume_level, 0.0f, 1.0f );
	if ( amb <= 0.0f ) return;
	float amb_cap = amb * 255.0f;

	for ( int i = 0; i < vita_numLoops; ++i ) {
		vitaLoopSound_t *loop = &vita_loops[i];
		if ( loop->mergeFrame == loopFrame ) continue;

		float left_total = 0.0f, right_total = 0.0f;
		float left_max = 0.0f, right_max = 0.0f;
		for ( int j = i; j < vita_numLoops; ++j ) {
			vitaLoopSound_t *loop2 = &vita_loops[j];
			if ( loop2->sfx != loop->sfx ) continue;
			loop2->mergeFrame = loopFrame;

			float base = loop2->volume * amb * 255.0f;
			float l = 0.0f, r = 0.0f;
			if ( loop2->at_listener ) {
				l = r = base;
			} else {
				vita_audio_spatialize_f( loop2->origin, vita_listener_origin, vita_listener_axis[1],
				                         base, loop2->min_dist, s_separation->value,
				                         dma.channels != 1, &l, &r, NULL );
			}
			left_total += l;
			right_total += r;
			if ( l > left_max ) left_max = l;
			if ( r > right_max ) right_max = r;
		}

		float limit = sfx_infos[loop->sfx->info_index].maxfactor;
		if ( limit >= 1.0f ) {
			if ( left_total > left_max * limit ) left_total = left_max * limit;
			if ( right_total > right_max * limit ) right_total = right_max * limit;
		}
		if ( left_total > amb_cap ) left_total = amb_cap;
		if ( right_total > amb_cap ) right_total = amb_cap;

		int left_vol = vita_audio_round_vol( left_total );
		int right_vol = vita_audio_round_vol( right_total );
		if ( !left_vol && !right_vol ) continue;

		channel_t *ch = vita_pick_channel( 0, 0, 0 );
		if ( !ch ) return;

		ch->leftvol = left_vol;
		ch->rightvol = right_vol;
		ch->loopSound = qtrue;
		ch->sfx = loop->sfx;
	}
}

static void VitaSound_Respatialize( int entityNum, vec3_t head, vec3_t axis[3] ) {
	listener_number = entityNum;
	VectorCopy( head, vita_listener_origin );
	VectorCopy( axis[0], vita_listener_axis[0] );
	VectorCopy( axis[1], vita_listener_axis[1] );
	VectorCopy( axis[2], vita_listener_axis[2] );
	vita_listener_valid = 1;
	vita_update_ambient_duck();

	for ( int i = 0; i < MAX_CHANNELS; ++i ) {
		channel_t *ch = &s_channels[i];
		vitaChannelMeta_t *meta = &vita_channels[i];
		if ( !ch->sfx ) continue;

		if ( ch->loopSound ) {
			memset( ch, 0, sizeof( *ch ) );
			memset( meta, 0, sizeof( *meta ) );
			continue;
		}

		if ( vita_channel_at_listener( ch, meta ) ) {
			ch->leftvol = ch->master_vol;
			ch->rightvol = ch->master_vol;
		} else {
			vec3_t origin;
			if ( ch->fixed_origin ) {
				VectorCopy( ch->origin, origin );
			} else if ( s_entities[ch->entnum].update_time > meta->origin_time ) {
				VectorCopy( s_entities[ch->entnum].origin, origin );
				VectorCopy( origin, ch->origin );
				meta->origin_time = s_entities[ch->entnum].update_time;
			} else {
				VectorCopy( ch->origin, origin );
			}

			float dist = 0.0f;
			vita_audio_spatialize( origin, vita_listener_origin, vita_listener_axis[1],
			                       (float)ch->master_vol, meta->min_dist, s_separation->value,
			                       dma.channels != 1, &ch->leftvol, &ch->rightvol, &dist );
			if ( ch->startSample == START_SAMPLE_IMMEDIATE && !vita_audio_within_start_range( dist, meta->min_dist ) ) {
				memset( ch, 0, sizeof( *ch ) );
				memset( meta, 0, sizeof( *meta ) );
			}
		}
	}

	VitaSound_AddLoopSounds();
}

static void VitaSound_StopSound( int entnum, int entchannel ) {
	for ( int i = 0; i < MAX_CHANNELS; ++i ) {
		channel_t *ch = &s_channels[i];
		if ( ch->sfx && !ch->loopSound && ch->entnum == entnum && ch->entchannel == entchannel ) {
			memset( ch, 0, sizeof( *ch ) );
			memset( &vita_channels[i], 0, sizeof( vita_channels[i] ) );
		}
	}
}

static void VitaSound_StopAllSounds( qboolean stopMusic ) {
	memset( vita_channels, 0, sizeof( vita_channels ) );
	vita_numLoops = 0;
	VitaMusic_Stop( stopMusic );
}

static void VitaSound_Update( void ) {
	vita_update_ambient_duck();
	VitaMusic_Update();
}

extern int g_bIsBigSuspended;

static int output( SceSize size, void *arg ) {
	int slot = 0;
	int wasSuspended = 0;
	memset( out_blocks, 0, sizeof( out_blocks ) );
	while ( __atomic_load_n( &running, __ATOMIC_ACQUIRE ) ) {
		if ( __atomic_load_n( &g_bIsBigSuspended, __ATOMIC_ACQUIRE ) ) {
			if ( !wasSuspended ) {
				sceAudioOutOutput( port, NULL );
				sceKernelLockMutex( lock, 1, NULL );
				memset( ring, 0, sizeof( ring ) );
				VitaDiscardWindow();
				sceKernelUnlockMutex( lock, 1 );
				wasSuspended = 1;
			}
			sceKernelDelayThread( 10000 );
			continue;
		}
		if ( wasSuspended ) {
			sceKernelLockMutex( lock, 1, NULL );
			memset( ring, 0, sizeof( ring ) );
			VitaDiscardWindow();
			sceKernelUnlockMutex( lock, 1 );
			wasSuspended = 0;
		}
		short *block = out_blocks[slot];
		sceKernelLockMutex( lock, 1, NULL );
		int pos = __atomic_load_n( &cursor, __ATOMIC_RELAXED );
		VitaConsumeWindow( pos / 2, FRAMES );
		// Clear consumed samples so a late mixer produces silence, not a loop.
		memcpy( block, ring + pos, sizeof( out_blocks[0] ) );
		memset( ring + pos, 0, sizeof( out_blocks[0] ) );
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
			if ( !__atomic_load_n( &running, __ATOMIC_ACQUIRE ) )
				break;
			sceKernelDelayThread( 10000 );
		} else {
			slot = (slot + 1) % OUT_BUFFERS;
		}
	}
	sceAudioOutOutput( port, NULL );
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
	memset( vita_channels, 0, sizeof( vita_channels ) );
	memset( vita_loops, 0, sizeof( vita_loops ) );
	vita_numLoops = 0;
	vita_listener_valid = 0;
	VitaDiscardWindow();
	dma = (dma_t){ 2, SAMPLES, 1, 16, 48000, (byte *)ring };
	cursor = fadeDuration = 0;
	gain = 1.0f;
	load_sfx_info();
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
	S_real_StartSound = VitaSound_StartSound;
	S_real_ClearLoopingSounds = VitaSound_ClearLoopingSounds;
	S_real_AddLoopingSound = VitaSound_AddLoopingSound;
	S_real_Respatialize = VitaSound_Respatialize;
	S_real_StopAllSounds = VitaSound_StopAllSounds;
	S_real_Update = VitaSound_Update;
	S_real_StopSound = VitaSound_StopSound;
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
