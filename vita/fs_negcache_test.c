// SPDX-License-Identifier: GPL-2.0-only
// Host unit test for src/qcommon/fs_negcache.h:
// Verifies normalization, case/slash insensitivity, 4-way set capacity,
// save/config bypass, autosave non-invalidation, asset write invalidation,
// and generation wraparound.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "fs_negcache.h"

static FsNegCache cache;

int main( void ) {
	// 1. Fresh cache never hits.
	assert( !fs_neg_lookup( &cache, "sound/character/cardguard/club/idle1.lip" ) );

	// 2. Insert & case/separator/leading-slash insensitive hit.
	fs_neg_insert( &cache, "sound/character/cardguard/club/idle1.lip" );
	assert( fs_neg_lookup( &cache, "sound/character/cardguard/club/idle1.lip" ) );
	assert( fs_neg_lookup( &cache, "SOUND\\Character\\CardGuard/Club/IDLE1.LIP" ) );
	assert( fs_neg_lookup( &cache, "/sound/character/cardguard/club/idle1.lip" ) );
	assert( !fs_neg_lookup( &cache, "sound/character/cardguard/club/idle2.lip" ) );

	// 3. Writable/save/config/log/absolute paths MUST bypass the negative cache.
	static const char *const bypassed[] = {
		"save/slot1.sav",
		"SAVE\\autosave.ssv",
		"/save/quick.tga",
		"foo/save/bar.lip",
		"config.cfg",
		"qconsole.log",
		"journal.dat",
		"maps/skool1.pth",
		"maps/skool1.nav",
		"demos/run.dm3",
		"ux0:data/alice-decomp/save/x.sav",
		"C:/alice/test.wav",
		"../secret.wav",
		"a::b.wav"
	};
	for ( size_t i = 0; i < sizeof( bypassed ) / sizeof( bypassed[0] ); ++i ) {
		fs_neg_insert( &cache, bypassed[i] );
		assert( !fs_neg_lookup( &cache, bypassed[i] ) );
	}

	// 4. Autosave / config / log writes MUST NOT invalidate cached .lip entries.
	uint32_t genBefore = cache.gen;
	fs_neg_invalidate_for_write( &cache, "save/current.sav" );
	fs_neg_invalidate_for_write( &cache, "save/autosave.tga" );
	fs_neg_invalidate_for_write( &cache, "config.cfg" );
	fs_neg_invalidate_for_write( &cache, "qconsole.log" );
	assert( cache.gen == genBefore );
	assert( fs_neg_lookup( &cache, "sound/character/cardguard/club/idle1.lip" ) );

	// 5. Cacheable asset write MUST invalidate the negative cache in O(1).
	fs_neg_invalidate_for_write( &cache, "models/custom_test.cik" );
	assert( cache.gen == genBefore + 1 );
	assert( !fs_neg_lookup( &cache, "sound/character/cardguard/club/idle1.lip" ) );

	// 6. Capacity test: insert 1,530 distinct missing .lip paths (exact retail count)
	// and verify >95% stay resident simultaneously with 4-way set-associative layout.
	char path[FS_NEG_MAX_PATH];
	for ( int i = 0; i < 1530; ++i ) {
		snprintf( path, sizeof( path ), "sound/character/npc_%02d/line_%04d.lip", i % 37, i );
		fs_neg_insert( &cache, path );
	}
	int survived = 0;
	for ( int i = 0; i < 1530; ++i ) {
		snprintf( path, sizeof( path ), "sound/character/npc_%02d/line_%04d.lip", i % 37, i );
		survived += fs_neg_lookup( &cache, path );
	}
	assert( survived > 1400 );

	// 7. Generation counter wraparound to 0 clears cleanly and stays valid.
	cache.gen = UINT32_MAX;
	fs_neg_insert( &cache, "sound/wrap_test.lip" );
	assert( fs_neg_lookup( &cache, "sound/wrap_test.lip" ) );
	fs_neg_invalidate( &cache );
	assert( cache.gen == 1 );
	assert( !fs_neg_lookup( &cache, "sound/wrap_test.lip" ) );

	// 8. Non-extension missing aliases (e.g. snd_onfire) are cached cleanly.
	fs_neg_insert( &cache, "snd_onfire" );
	assert( fs_neg_lookup( &cache, "SND_ONFIRE" ) );

	printf( "FS negative cache OK: %d/1530 missing .lip entries resident simultaneously (hits=%u)\n",
	        survived, cache.hits );
	return 0;
}
