// SPDX-License-Identifier: GPL-2.0-only
#include "../src/common/vita_event_owners.h"
#include <assert.h>
#include <stdio.h>

int main() {
	VitaEventOwners filter;
	filter.reset();
	int owners[5000] = {};
	unsigned total = 0;
	for ( unsigned i = 0; i < 5000; ++i ) {
		for ( unsigned j = 0; j <= i % 7; ++j ) {
			filter.attach( &owners[i] );
			++total;
		}
	}
	// More owners than buckets. Removing all but one must preserve it,
	// even when the owner shares a bucket with several others.
	for ( unsigned i = 0; i < 5000; ++i ) {
		for ( unsigned j = 0; j <= i % 7; ++j ) {
			assert( !filter.empty( &owners[i] ) );
			filter.detach( &owners[i] );
		}
		if ( i < 4999 ) assert( !filter.empty( &owners[4999] ) );
	}
	assert( !filter.rebuilding() );
	for ( int &o : owners ) assert( filter.empty( &o ) );
	// Place a single live listener among enough addresses to cause
	// collisions in each slice. All different addresses here must
	// still be rejected. The test only relies on 5000 consecutive ints.
	for ( unsigned i = 0; i < 5000; i += 67 ) {
		filter.attach( &owners[i] );
		for ( unsigned j = 0; j < 5000; ++j )
			assert( filter.empty( &owners[j] ) == ( i != j ) );
		filter.detach( &owners[i] );
	}
	filter.suspend();
	for ( int &o : owners ) assert( !filter.empty( &o ) );
	filter.reset();
	filter.detach( owners );
	assert( filter.rebuilding() && !filter.empty( owners + 1 ) );
	filter.reset();
	for ( unsigned i = 0; i < 66000; ++i ) filter.attach( owners );
	for ( unsigned i = 1; i < 66000; ++i ) filter.detach( owners );
	assert( !filter.empty( owners ) );
	filter.reset();
	assert( filter.empty( owners ) );
	printf("Pending events checked %u posts across 5000 listeners\n", total );
}
