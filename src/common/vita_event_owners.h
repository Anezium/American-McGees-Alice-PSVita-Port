// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <stdint.h>
#include <string.h>

// A zero count proves the listener has no pending event of any kind.
// Colliding pointers share a count and take the normal queue path. No
// pointer is retained and neither the save format nor object sizes change.
class VitaEventOwners {
	uint16_t counts[2048];
	bool suspended;

	static unsigned bucket( const void *owner ) {
		return (uint32_t)( ( (uintptr_t)owner >> 2 ) * 2654435761u ) >> 21;
	}

public:
	void reset() {
		memset( counts, 0, sizeof( counts ) );
		suspended = false;
	}
	void suspend() { suspended = true; }
	bool rebuilding() const { return suspended; }
	bool empty( const void *owner ) const {
		return !suspended && counts[bucket( owner )] == 0;
	}
	void attach( const void *owner ) {
		uint16_t &n = counts[bucket( owner )];
		if ( n != UINT16_MAX ) ++n;
	}
	void detach( const void *owner ) {
		uint16_t &n = counts[bucket( owner )];
		// Saturation is sticky until reset. Fall back on any unexpected
		// removal, including a reference cleared while loading a save.
		if ( !owner || !n ) suspend();
		else if ( n != UINT16_MAX ) --n;
	}
};
