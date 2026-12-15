// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <string.h>

// The clipping loop emits an ordered triangle list, often referencing
// only a fraction of the original batch. Mark every group of four SIMD
// lanes that has a consumer. Keep the original indices and addresses.
typedef struct {
	const unsigned *indices;
	unsigned count;
	unsigned char used[(SHADER_MAX_VERTEXES + 3) / 4];
} vitaLightRuns_t;
extern vitaLightRuns_t rbVitaLightRuns;

static inline const unsigned char *R_VitaMarkLightRuns( const unsigned *indices,
                                                          unsigned count, unsigned nv ) {
	rbVitaLightRuns.indices = NULL;
	if ( nv < 48 || nv > SHADER_MAX_VERTEXES || !count || count > 2 * nv ) return NULL;
	unsigned char *used = rbVitaLightRuns.used;
	memset( used, 0, (nv + 3) / 4 );
	for ( unsigned i = 0; i < count; ++i ) {
		if ( indices[i] >= nv ) return NULL;
		used[indices[i] >> 2] = 1;
	}
	rbVitaLightRuns.count = count;
	rbVitaLightRuns.indices = indices;
	return used;
}
