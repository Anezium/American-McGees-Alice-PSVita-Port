// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// A freshly inserted event certifies a prefix: every event through
// that one compared <= its deadline. This does not depend on the
// remainder of the queue being sorted. A later insertion within the
// prefix must compare smaller than an item in it, so it preserves the
// certificate. Removals can only shorten the prefix. Clear all hints
// on reschedules, wholesale replacement or an unordered deadline.
template<class Item> class VitaQueueHints {
	struct Hint {
		Item *item;
		float when;
	};
	enum { Count = 128 };
	Hint hints[Count];

	static bool usable( float when ) {
		return when > -33554432.f && when < 33554432.f;
	}
	static unsigned slot( float when ) {
		return (unsigned)(int)(when * 32.f) & ( Count - 1 );
	}

public:
	void reset() {
		for ( unsigned i = 0; i < Count; ++i ) hints[i].item = nullptr;
	}
	void remember( Item *item, float when ) {
		if ( !usable( when ) ) {
			reset();
			return;
		}
		hints[slot( when )] = { item, when };
	}
	void forget( Item *item, float when ) {
		if ( usable( when ) ) {
			Hint &h = hints[slot( when )];
			if ( h.item == item ) h.item = nullptr;
		}
	}
	Item *prior( float when ) const {
		if ( !usable( when ) ) return nullptr;
		unsigned k = slot( when );
		// Prefer this 1/32 s bucket, then up to three earlier buckets.
		// The full comparison handles wraps, ties and hash collisions.
		for ( unsigned i = 0; i < 4; ++i ) {
			const Hint &h = hints[( k - i ) & ( Count - 1 )];
			if ( h.item && h.when <= when ) return h.item;
		}
		return nullptr;
	}
};
