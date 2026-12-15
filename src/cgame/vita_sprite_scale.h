// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

// Emitters create groups with identical ages, update periods and rates.
// Memoize the unscaled factors by the exact input bits on the cgame thread.
// Keep expf in single precision and the sine and following multiply in double.
static inline float VitaScaleRate( float step ) {
	typedef struct { uint32_t key; float value; } Entry;
	static Entry cache[64];
	uint32_t key;
	memcpy( &key, &step, sizeof(key) );
	if ( !key ) return 1.0f;
	Entry *entry = &cache[(key * 2654435761u) >> 26];
	if ( entry->key != key ) {
		entry->key = key;
		entry->value = expf( step );
	}
	return entry->value;
}

static inline double VitaScaleWave( float fade ) {
	typedef struct { uint32_t key; double value; } Entry;
	static Entry cache[256];
	uint32_t key;
	memcpy( &key, &fade, sizeof(key) );
	if ( !key ) return 0.0;
	Entry *entry = &cache[(key * 2654435761u) >> 24];
	if ( entry->key != key ) {
		entry->key = key;
		entry->value = sin( fade * M_PI );
	}
	return entry->value;
}
