// SPDX-License-Identifier: GPL-2.0-only
#include "../src/fgame/vita_archive.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <random>
#include <algorithm>

struct Objects {
	std::vector<int *> entries;
	int NumObjects() { return (int)entries.size(); }
	int *ObjectAt( int i ) { return entries.at(i - 1); }
	int AddObject( int *p ) {
		entries.push_back( p );
		return NumObjects();
	}
};

int main() {
	Objects actual;
	std::vector<int *> expected;
	int values[16384] = {};
	std::mt19937 rnd( 777u );
	VitaArchiveIndex lookup;
	for ( int i = 0; i < 100000; ++i ) {
		int *key = values + rnd() % 16384;
		auto it = std::find( expected.begin(), expected.end(), key );
		int want = (int)(it - expected.begin()) + 1;
		if ( it == expected.end() ) expected.push_back( key );
		if ( i == 991 || i == 45000 ) lookup.Clear();
		assert( lookup.Add( actual, key ) == want );
	}
	assert( actual.entries == expected );
	for ( unsigned seq : { 0u, 1u, 9u, 10u, 99u, 100u, 10000u, 2147483647u } ) {
		for ( int named : { 0, 1 } ) {
			int id = named ? 2345 : -654321;
			char wire[32], reference[32];
			unsigned n = VitaArchivePointer( wire, named, seq, id );
			memcpy( reference, &named, 4 );
			unsigned cursor = 4;
			if ( named ) {
				int size = std::sprintf( reference + 8, "none%d", (int)seq );
				memcpy( reference + 4, &size, 4 );
				cursor += 4 + size;
			}
			memcpy( reference + cursor, &id, 4 );
			assert( n == cursor + 4 && !memcmp( wire, reference, n ) );
		}
	}
	std::puts( "PASS: 100000 pointer bindings, 16 version 1 records" );
}
