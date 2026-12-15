// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <stdint.h>
#include <string.h>

// Every pending event contributes to both counts. A zero in either
// proves the listener has no pending event. Split the mixed pointer
// into independent slices so one collision rarely costs a queue walk.
// No pointer is retained. Saturation is sticky until reset.
class VitaEventOwners {
	uint16_t counts[2][2048];
	bool suspended;

	static unsigned mix( const void *owner ) {
		return (uint32_t)( ( (uintptr_t)owner >> 2 ) * 2654435761u );
	}
	static void add( uint16_t &n ) {
		if ( n != UINT16_MAX ) ++n;
	}
	static void remove( uint16_t &n ) {
		if ( n != UINT16_MAX ) --n;
	}

public:
	void reset() {
		memset( counts, 0, sizeof( counts ) );
		suspended = false;
	}
	void suspend() { suspended = true; }
	bool rebuilding() const { return suspended; }
	// Every queued item for owner contributes to both buckets. Collisions
	// can only make this bound larger. A saturated bucket cannot bound a
	// queue but its unsaturated partner remains usable.
	unsigned upperBound( const void *owner ) const {
		if ( suspended ) return ~0u;
		unsigned h = mix( owner );
		unsigned a = counts[0][h >> 21], b = counts[1][(h >> 10) & 2047];
		unsigned n = a < b ? a : b;
		return n == UINT16_MAX ? ~0u : n;
	}
	bool empty( const void *owner ) const { return upperBound( owner ) == 0; }
	void attach( const void *owner ) {
		unsigned h = mix( owner );
		add( counts[0][h >> 21] );
		add( counts[1][(h >> 10) & 2047] );
	}
	void detach( const void *owner ) {
		unsigned h = mix( owner );
		uint16_t &a = counts[0][h >> 21];
		uint16_t &b = counts[1][(h >> 10) & 2047];
		// Fall back on any unexpected removal, including a reference
		// cleared while loading a save.
		if ( !owner || !a || !b ) {
			suspend();
			return;
		}
		remove( a );
		remove( b );
	}
};
