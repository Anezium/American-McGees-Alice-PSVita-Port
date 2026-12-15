// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <math.h>
#include <stdint.h>
#include <string.h>

// Keep the original calls to double libm and the subsequent conversion to
// float. Reuse only identical radian inputs. Each module runs these routines
// on the engine thread and has its own table, like its own q_mathsys.c.
static inline void VitaAnglePair( float radians, float *s, float *c ) {
	typedef struct { uint32_t bits; float sine, cosine; } Entry;
	static Entry cache[128];
	uint32_t bits;
	memcpy( &bits, &radians, sizeof(bits) );
	if ( (bits << 1) == 0 ) {
		*s = radians;
		*c = 1.0f;
		return;
	}
	Entry *entry = &cache[(bits * 2654435761u) >> 25];
	if ( entry->bits != bits ) {
		entry->bits = bits;
		entry->sine = (float)sin( (double)radians );
		entry->cosine = (float)cos( (double)radians );
	}
	*s = entry->sine;
	*c = entry->cosine;
}
