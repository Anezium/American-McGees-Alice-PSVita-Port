// SPDX-License-Identifier: GPL-2.0-only
// A tag is reusable only for the exact discrete pose and registration.
#include <cassert>
#include <climits>
#include <cstdio>
#include <cstring>
#include "../src/qcommon/q_shared.h"
#include "../src/qcommon/tiki_vita_tags.h"

int main() {
	const int m = 9, a = 34, f = 13, t = 8;
	auto p = TIKI_TagSlot( m, a, f, t );
	orientation_t local = {};
	local.origin[2] = 77.5f;
	local.axis[1][0] = -1.f;
	bonemod_t b[NUM_BONE_CONTROLLERS] = {};
	for ( int i = 0; i < NUM_BONE_CONTROLLERS; ++i ) {
		b[i].tag = 11 + i;
		b[i].quat[3] = 1.f;
		b[i].scale = 1.f;
	}

	assert( !TIKI_TagHit( p, m, a, f, t, 1.f, b ) );
	TIKI_StoreTag( p, m, a, f, t, 1.f, b, local );
	assert( TIKI_TagHit( p, m, a, f, t, 1.f, b ) );
	assert( !memcmp( &local, &p->local, sizeof(local) ) );
	assert( !TIKI_TagHit( p, m, a, f, t, 1.f, nullptr ) );
	assert( !TIKI_TagHit( p, m+1, a, f, t, 1.f, b ) );
	assert( !TIKI_TagHit( p, m, a+1, f, t, 1.f, b ) );
	assert( !TIKI_TagHit( p, m, a, f+1, t, 1.f, b ) );
	assert( !TIKI_TagHit( p, m, a, f, t+1, 1.f, b ) );
	assert( !TIKI_TagHit( p, m, a, f, t, 1.0001f, b ) );

	bonemod_t other[NUM_BONE_CONTROLLERS];
	memcpy( other, b, sizeof(b) );
	assert( TIKI_TagHit( p, m, a, f, t, 1.f, other ) );
	unsigned char *bytes = reinterpret_cast<unsigned char *>(other);
	for ( size_t i = 0; i < sizeof(other); ++i ) {
		bytes[i] ^= 1;
		assert( !TIKI_TagHit( p, m, a, f, t, 1.f, other ) );
		bytes[i] ^= 1;
	}

	TIKI_StoreTag( p, m, a, f, t, -0.f, nullptr, local );
	assert( TIKI_TagHit( p, m, a, f, t, -0.f, nullptr ) );
	assert( !TIKI_TagHit( p, m, a, f, t, +0.f, nullptr ) );
	assert( !TIKI_TagHit( p, m, a, f, t, -0.f, b ) );
	TIKI_ClearTagPoses();
	assert( !TIKI_TagHit( p, m, a, f, t, -0.f, nullptr ) );

	// One direct-map collision must not alias an unrelated pose.
	int n = f+1;
	while ( n <= 1024 && TIKI_TagSlot( m, a, n, t ) != p ) ++n;
	assert( n <= 1024 );
	TIKI_StoreTag( p, m, a, n, t, 1.f, b, local );
	assert( !TIKI_TagHit( p, m, a, f, t, 1.f, b ) );
	assert( TIKI_TagHit( p, m, a, n, t, 1.f, b ) );

	vitaTagEpoch = 1;
	TIKI_StoreTag( p, m, a, f, t, 1.f, b, local );
	vitaTagEpoch = UINT_MAX;
	TIKI_ClearTagPoses();
	assert( vitaTagEpoch == 1 && !TIKI_TagHit( p, m, a, f, t, 1.f, b ) );
	puts("Joint pose keys, controller bytes, collisions and registration wrap passed.");
}
