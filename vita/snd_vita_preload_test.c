// SPDX-License-Identifier: GPL-2.0-only
// Host unit test for src/qcommon/snd_vita_preload.h:
// Verifies comment stripping, #include cycle safety, quoted paths with spaces,
// TIKI $define/$include expansion, priority-tier ordering, strict RAM ceiling
// enforcement, SFX slot reserve, missing-file skipping, and sprite/shader caps.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snd_vita_preload.h"

typedef struct {
	const char *path;
	const char *content;
} MockFile;

typedef struct {
	const char *path;
	unsigned    bytes;
	int         loaded;
	int         load_order;
} MockWav;

typedef struct {
	MockFile *files;
	int       num_files;
	MockWav  *wavs;
	int       num_wavs;
	unsigned  base_resident_bytes;
	unsigned  base_resident_slots;
	int       next_order;
	int       sprite_count;
	int       shader_count;
	char      sprites[128][VITA_PL_MAX_PATH];
	char      shaders[64][VITA_PL_MAX_PATH];
} MockCtx;

static int mock_read( void *vctx, const char *path, void **out ) {
	MockCtx *c = (MockCtx *)vctx;
	for ( int i = 0; i < c->num_files; ++i ) {
		if ( vita_pl_stricmp( c->files[i].path, path ) == 0 ) {
			size_t n = strlen( c->files[i].content );
			char *copy = (char *)malloc( n + 1 );
			memcpy( copy, c->files[i].content, n + 1 );
			*out = copy;
			return (int)n;
		}
	}
	*out = NULL;
	return -1;
}

static void mock_free( void *vctx, void *buf ) {
	(void)vctx;
	free( buf );
}

static int mock_est( void *vctx, const char *path ) {
	MockCtx *c = (MockCtx *)vctx;
	for ( int i = 0; i < c->num_wavs; ++i ) {
		if ( vita_pl_stricmp( c->wavs[i].path, path ) == 0 )
			return (int)c->wavs[i].bytes;
	}
	return -1;
}

static unsigned mock_resident_bytes( void *vctx, unsigned *cnt ) {
	MockCtx *c = (MockCtx *)vctx;
	unsigned total = c->base_resident_bytes;
	unsigned slots = c->base_resident_slots;
	for ( int i = 0; i < c->num_wavs; ++i ) {
		if ( c->wavs[i].loaded ) {
			total += c->wavs[i].bytes;
			++slots;
		}
	}
	if ( cnt ) *cnt = slots;
	return total;
}

static int mock_is_resident( void *vctx, const char *path ) {
	MockCtx *c = (MockCtx *)vctx;
	for ( int i = 0; i < c->num_wavs; ++i ) {
		if ( vita_pl_stricmp( c->wavs[i].path, path ) == 0 )
			return c->wavs[i].loaded;
	}
	return 0;
}

static unsigned mock_reg_sound( void *vctx, const char *path ) {
	MockCtx *c = (MockCtx *)vctx;
	for ( int i = 0; i < c->num_wavs; ++i ) {
		if ( vita_pl_stricmp( c->wavs[i].path, path ) == 0 ) {
			if ( c->wavs[i].loaded ) return 0;
			c->wavs[i].loaded = 1;
			c->wavs[i].load_order = ++c->next_order;
			return c->wavs[i].bytes;
		}
	}
	return 0;
}

static void mock_reg_sprite( void *vctx, const char *path ) {
	MockCtx *c = (MockCtx *)vctx;
	if ( c->sprite_count < 128 ) strcpy( c->sprites[c->sprite_count++], path );
}

static void mock_reg_shader( void *vctx, const char *path ) {
	MockCtx *c = (MockCtx *)vctx;
	if ( c->shader_count < 64 ) strcpy( c->shaders[c->shader_count++], path );
}

static void mock_resolve_alias( void *vctx, VitaPreloadState *st, const char *alias, VitaPreloadTier tier ) {
	(void)vctx;
	if ( vita_pl_stricmp( alias, "snd_boom" ) == 0 ) {
		vita_pl_add_wav( st, "sound/world/boom1.wav", tier );
		vita_pl_add_wav( st, "sound/world/boom2.wav", tier );
	}
}

static MockWav *find_wav( MockCtx *c, const char *p ) {
	for ( int i = 0; i < c->num_wavs; ++i )
		if ( vita_pl_stricmp( c->wavs[i].path, p ) == 0 ) return &c->wavs[i];
	return NULL;
}

static void test_discovery_and_priority( void ) {
	MockFile files[] = {
		{ "scripts/sound.scr",
		  "// comment sound/ignored/line_comment.wav\n"
		  "/* block sound/ignored/block_comment.wav */\n"
		  "alias( \"impact_softland\", \"sound/character/shared/soft_land.wav\" );\n" },
		{ "maps/testmap.scr",
		  "#include \"maps/cinematics/test_cine.scr\"\n"
		  "#include \"maps/testmap.scr\" // self cycle!\n"
		  "$gate.loopsound( \"sound/ambience/special/slow scrape.wav\" );\n"
		  "$bomb.playsound( \"snd_boom\" );\n"
		  "spawn \"w_me_super.tik\";\n"
		  "// $fake.playsound( \"sound/ignored/commented_out.wav\" );\n" },
		{ "maps/cinematics/test_cine.scr",
		  "#include \"maps/testmap.scr\" // mutual cycle!\n"
		  "$alice.playdialog( \"sound/character/alice/vo/line1.wav\" );\n" },
		{ "dialog/testmap.tlk",
		  "TALK\n\"sound/character/alice/vo/line1.wav\"\nLine 1\n\"sound/character/cat/vo/tlk_extra.wav\"\nExtra\n" },
		{ "models/w_me_super.tik",
		  "$define metadir sound/item/essence/super\n"
		  "$include \"sub_inc.tik\"\n"
		  "init { client { cache $metadir$/mtespu.wav\n model spark_super.spr\n swipeon textures/special/swipe_super } }\n" },
		{ "models/sub_inc.tik",
		  "animations { idle x.tan { client { 0 sound $metadir$/mtesactive.wav } } }\n" }
	};
	MockWav wavs[] = {
		{ "sound/character/shared/soft_land.wav", 10000, 0, 0 },
		{ "sound/ambience/special/slow scrape.wav", 20000, 0, 0 },
		{ "sound/world/boom1.wav", 5000, 0, 0 },
		{ "sound/world/boom2.wav", 5000, 0, 0 },
		{ "sound/item/essence/super/mtespu.wav", 8000, 0, 0 },
		{ "sound/item/essence/super/mtesactive.wav", 8000, 0, 0 },
		{ "sound/character/alice/vo/line1.wav", 50000, 0, 0 },
		{ "sound/character/cat/vo/tlk_extra.wav", 60000, 0, 0 },
		{ "sound/character/cheshire_cat/vo/cat037.wav", 70000, 0, 0 },
		{ "sound/ignored/line_comment.wav", 1000, 0, 0 },
		{ "sound/ignored/block_comment.wav", 1000, 0, 0 },
		{ "sound/ignored/commented_out.wav", 1000, 0, 0 },
	};
	MockCtx ctx = { files, (int)( sizeof( files ) / sizeof( files[0] ) ),
	                wavs,  (int)( sizeof( wavs ) / sizeof( wavs[0] ) ),
	                0, 0, 0, 0, 0, { { 0 } }, { { 0 } } };
	VitaPreloadOps ops = {
		&ctx, mock_read, mock_free, mock_est, mock_resident_bytes,
		mock_is_resident, mock_reg_sound, mock_reg_sprite, mock_reg_shader,
		mock_resolve_alias
	};
	VitaPreloadState *st = (VitaPreloadState *)calloc( 1, sizeof( *st ) );
	vita_pl_init( st );
	vita_pl_add_script( st, "scripts/sound.scr", VITA_PL_TIER_1_CORE, 0 );
	vita_pl_add_script( st, "maps/testmap.scr", VITA_PL_TIER_3_SCRIPT_SFX, 0 );
	vita_pl_add_script( st, "dialog/testmap.tlk", VITA_PL_TIER_4B_TLK_VO, 1 );
	vita_pl_add_wav( st, "sound/character/cheshire_cat/vo/cat037.wav", VITA_PL_TIER_4C_IDLE_VO );
	vita_pl_add_wav( st, "sound/does_not_exist.wav", VITA_PL_TIER_1_CORE );

	VitaPreloadStats stats = { 0 };
	vita_pl_execute( st, &ops, 1024 * 1024, 960, &stats );

	// Comments were ignored.
	assert( !find_wav( &ctx, "sound/ignored/line_comment.wav" )->loaded );
	assert( !find_wav( &ctx, "sound/ignored/block_comment.wav" )->loaded );
	assert( !find_wav( &ctx, "sound/ignored/commented_out.wav" )->loaded );

	// Real cues loaded including space-containing path, alias expansion, $define+$include, and VO.
	assert( find_wav( &ctx, "sound/character/shared/soft_land.wav" )->loaded );
	assert( find_wav( &ctx, "sound/ambience/special/slow scrape.wav" )->loaded );
	assert( find_wav( &ctx, "sound/world/boom1.wav" )->loaded );
	assert( find_wav( &ctx, "sound/world/boom2.wav" )->loaded );
	assert( find_wav( &ctx, "sound/item/essence/super/mtespu.wav" )->loaded );
	assert( find_wav( &ctx, "sound/item/essence/super/mtesactive.wav" )->loaded );
	assert( find_wav( &ctx, "sound/character/alice/vo/line1.wav" )->loaded );
	assert( find_wav( &ctx, "sound/character/cat/vo/tlk_extra.wav" )->loaded );
	assert( find_wav( &ctx, "sound/character/cheshire_cat/vo/cat037.wav" )->loaded );

	// Priority ordering: Tier 1 < Tier 2 < Tier 3 < Tier 4A < Tier 4B < Tier 4C.
	assert( find_wav( &ctx, "sound/character/shared/soft_land.wav" )->load_order <
	        find_wav( &ctx, "sound/item/essence/super/mtespu.wav" )->load_order );
	assert( find_wav( &ctx, "sound/item/essence/super/mtespu.wav" )->load_order <
	        find_wav( &ctx, "sound/ambience/special/slow scrape.wav" )->load_order );
	assert( find_wav( &ctx, "sound/ambience/special/slow scrape.wav" )->load_order <
	        find_wav( &ctx, "sound/character/alice/vo/line1.wav" )->load_order );
	assert( find_wav( &ctx, "sound/character/alice/vo/line1.wav" )->load_order <
	        find_wav( &ctx, "sound/character/cat/vo/tlk_extra.wav" )->load_order );
	assert( find_wav( &ctx, "sound/character/cat/vo/tlk_extra.wav" )->load_order <
	        find_wav( &ctx, "sound/character/cheshire_cat/vo/cat037.wav" )->load_order );

	// Missing WAV counted and skipped cleanly.
	assert( stats.skipped_missing == 1 );
	assert( stats.skipped_budget == 0 );
	assert( ctx.sprite_count == 1 && strcmp( ctx.sprites[0], "spark_super.spr" ) == 0 );
	assert( ctx.shader_count == 1 && strcmp( ctx.shaders[0], "textures/special/swipe_super" ) == 0 );

	free( st );
}

static void test_strict_ram_and_slot_ceilings( void ) {
	MockWav wavs[] = {
		{ "sound/t1_a.wav", 20000, 0, 0 },
		{ "sound/t1_b.wav", 20000, 0, 0 },
		{ "sound/t2_a.wav", 30000, 0, 0 },
		{ "sound/t3_big.wav", 90000, 0, 0 },
		{ "sound/t3_small.wav", 10000, 0, 0 },
		{ "sound/vo/t4_huge.wav", 50000, 0, 0 },
	};
	// Pre-existing resident audio uses 10000 bytes; budget is strictly 90000 bytes!
	MockCtx ctx = { NULL, 0, wavs, (int)( sizeof( wavs ) / sizeof( wavs[0] ) ),
	                10000, 5, 0, 0, 0, { { 0 } }, { { 0 } } };
	VitaPreloadOps ops = {
		&ctx, mock_read, mock_free, mock_est, mock_resident_bytes,
		mock_is_resident, mock_reg_sound, NULL, NULL, NULL
	};
	VitaPreloadState *st = (VitaPreloadState *)calloc( 1, sizeof( *st ) );
	vita_pl_init( st );
	vita_pl_add_wav( st, "sound/t1_a.wav", VITA_PL_TIER_1_CORE );
	vita_pl_add_wav( st, "sound/t1_b.wav", VITA_PL_TIER_1_CORE );
	vita_pl_add_wav( st, "sound/t2_a.wav", VITA_PL_TIER_2_TIKI );
	vita_pl_add_wav( st, "sound/t3_big.wav", VITA_PL_TIER_3_SCRIPT_SFX );
	vita_pl_add_wav( st, "sound/t3_small.wav", VITA_PL_TIER_3_SCRIPT_SFX );
	vita_pl_add_wav( st, "sound/vo/t4_huge.wav", VITA_PL_TIER_4A_SCRIPT_VO );

	VitaPreloadStats stats = { 0 };
	vita_pl_execute( st, &ops, 90000, 960, &stats );

	// 10000 base + 20000 (t1_a) + 20000 (t1_b) + 30000 (t2_a) + 10000 (t3_small) = 90000 EXACT!
	// t3_big (90000) and t4_huge (50000) MUST be skipped without exceeding budget!
	assert( stats.resident_bytes == 90000 );
	assert( stats.resident_bytes <= 90000 );
	assert( find_wav( &ctx, "sound/t1_a.wav" )->loaded );
	assert( find_wav( &ctx, "sound/t1_b.wav" )->loaded );
	assert( find_wav( &ctx, "sound/t2_a.wav" )->loaded );
	assert( find_wav( &ctx, "sound/t3_small.wav" )->loaded );
	assert( !find_wav( &ctx, "sound/t3_big.wav" )->loaded );
	assert( !find_wav( &ctx, "sound/vo/t4_huge.wav" )->loaded );
	assert( stats.skipped_budget == 2 );

	// Now test strict SFX slot ceiling: base_resident_slots=5, slotLimit=7 -> at most 2 new sounds!
	for ( int i = 0; i < ctx.num_wavs; ++i ) wavs[i].loaded = 0;
	memset( &stats, 0, sizeof( stats ) );
	vita_pl_execute( st, &ops, 1024 * 1024, 7, &stats );
	assert( stats.loaded_sounds == 2 );
	assert( stats.resident_sounds == 7 );
	assert( stats.skipped_budget == 4 );

	free( st );
}

int main( void ) {
	test_discovery_and_priority();
	test_strict_ram_and_slot_ceilings();
	puts( "Vita map preloader OK: script/TIKI scanning, $define/$include, priority tiers, RAM & slot ceilings verified" );
	return 0;
}
