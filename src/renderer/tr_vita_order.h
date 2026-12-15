// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// qsortFast compares only the 32-bit keys. The same ordered sequence of
// keys therefore produces the same permutation, including its non-stable
// treatment of ties. Retain the permutation, never the surface addresses.
// The large sky room can exceed two thousand surfaces while the
// foreground changes independently. Give long runs their own slot.
// Static budget on ARM is under 56 KiB including the shared scratch.
enum { VITA_ORDER_SMALL = 1024, VITA_ORDER_MAX = 2304, VITA_ORDER_SLOTS = 4,
       VITA_ORDER_KEYS = VITA_ORDER_SLOTS * VITA_ORDER_SMALL + VITA_ORDER_MAX };
typedef struct {
	int count;
	unsigned sample, ready;
} vitaOrder_t;

static int R_VitaOrder( drawSurf_t *draw, int n ) {
	// Only the front-end calls this. Finish copying the result before
	// entering the sky, a portal or any other recursive view.
	static vitaOrder_t slots[VITA_ORDER_SLOTS + 1];
	static unsigned allKeys[VITA_ORDER_KEYS];
	static unsigned short allOrders[VITA_ORDER_KEYS];
	static drawSurf_t temp[VITA_ORDER_MAX];
	if ( n < 80 || n > VITA_ORDER_MAX ) return 0;
	unsigned group = n <= VITA_ORDER_SMALL ? (unsigned)n % VITA_ORDER_SLOTS : VITA_ORDER_SLOTS;
	vitaOrder_t *slot = &slots[group];
	unsigned *keys = allKeys + VITA_ORDER_SMALL * group;
	unsigned short *order = allOrders + VITA_ORDER_SMALL * group;
	unsigned sample = draw[0].sort ^ draw[n/4].sort ^ draw[n/2].sort ^
	                  draw[3*n/4].sort ^ draw[n-1].sort;
	// Avoid building a plan for a list seen just once. The sample can
	// only reject a change early. It cannot authorize reuse.
	if ( slot->count != n || slot->sample != sample ) {
		slot->count = n;
		slot->sample = sample;
		slot->ready = 0;
		return 0;
	}

	if ( slot->ready ) {
		for ( int i = 0; i < n; ++i ) {
			const drawSurf_t *s = &draw[order[i]];
			if ( s->sort != keys[i] ) {
				// The input is intact for the caller's ordinary sort.
				slot->count = 0;
				return 0;
			}
			temp[i] = *s;
		}
	} else {
		// Sort indices by using their live record addresses as tags.
		for ( int i = 0; i < n; ++i ) {
			temp[i].sort = draw[i].sort;
			temp[i].surface = &draw[i];
		}
		qsortFast( temp, n, sizeof(drawSurf_t) );
		for ( int i = 0; i < n; ++i ) {
			const drawSurf_t *s = temp[i].surface;
			keys[i] = s->sort;
			order[i] = (unsigned short)(s - draw);
			temp[i] = *s;
		}
		slot->ready = 1;
	}
	memcpy( draw, temp, (unsigned)n * sizeof(*draw) );
	return 1;
}
