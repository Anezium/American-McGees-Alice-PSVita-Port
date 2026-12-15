// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// A sky portal alternates PVS origins with the main view. Keep the node
// marks for each exact (cluster, area mask, no-vis) key. The cache is part
// of the world, so no key can survive a reload, even at the same address.
// This replaces the per-node serial with a bit set of the same size.
// Frustum, dynamic lighting, models and surface order are still live.
static int R_VitaReusePVS( world_t *world, int cluster, const byte *areas, int noVis ) {
	vitaPvs_t *cache = &world->pvs;
	unsigned i;
	for ( i = 0; i < cache->used; ++i ) {
		const vitaPvsKey_t *key = &cache->keys[i];
		if ( key->cluster == cluster && key->noVis == noVis &&
		     !memcmp( key->areas, areas, sizeof( key->areas ) ) ) {
			cache->current = 1u << i;
			return 1;
		}
	}

	// Start a new group on saturation. Clear every node before reusing
	// any bit, including leaves outside the new view.
	if ( cache->used == VITA_PVS_SLOTS ) {
		for ( int n = 0; n < world->numnodes; ++n ) world->nodes[n].visframe = 0;
		cache->used = 0;
	}
	i = cache->used++;
	cache->current = 1u << i;
	cache->keys[i].cluster = cluster;
	cache->keys[i].noVis = noVis;
	memcpy( cache->keys[i].areas, areas, sizeof( cache->keys[i].areas ) );
	return 0;
}
