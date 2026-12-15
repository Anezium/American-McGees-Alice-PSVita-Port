// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <stdint.h>

// Only these two game rates are paced to the Vita display. Custom
// limits and menus continue through the engine's own frame limiter.
static inline int pace_game_rate(int configured, int half_refresh) {
    if (configured != 30 && configured != 60) return configured;
    return half_refresh ? 30 : 60;
}

// Two refreshes at 59.94 Hz. Each display callback publishes a fresh
// anchor, so this estimate is extrapolated by at most a couple of frames.
enum {
    PACE_PERIOD = 33367, PACE_MAX_LEAD = 13000,
    PACE_HEADROOM = 5600, PACE_DECAY = 65
};

// If the callback is ready just before the intermediate vblank, a wait
// issued after the vcount check could already target the *next* blank.
// Sleep to an absolute midpoint first, then recheck the hardware counter.
// The display timestamp is taken just after the previous flip.
static inline unsigned pace_midpoint(uint32_t displayed, uint32_t now) {
    const unsigned target = PACE_PERIOD / 2 + 300;
    unsigned elapsed = now - displayed;
    return elapsed < target ? target - elapsed : 0;
}

// Server and render spikes can add another 5 ms within two samples.
// Retain ~3 ms across a 39-frame gap, then return to ordinary sampling
// within seven seconds. No extra frame of input in the queue.
static inline unsigned pace_lead(unsigned old, unsigned ready) {
    unsigned goal = ready > PACE_PERIOD - PACE_HEADROOM ? ready - (PACE_PERIOD - PACE_HEADROOM) : 0;
    if (goal > PACE_MAX_LEAD) goal = PACE_MAX_LEAD;
    if (old > goal + PACE_DECAY) return old - PACE_DECAY;
    return goal;
}

// Collapse the display timestamp and the submission index into one word
// for atomic publication. All clock arithmetic wraps modulo 2^32. Keep
// zero as the unpaced sentinel, to within one microsecond.
static inline uint32_t pace_anchor(unsigned displayed, unsigned serial, unsigned lead) {
    return (displayed - serial * PACE_PERIOD - lead) | 1u;
}

// The next frame is due two refreshes after the last submission. Begin
// about one period before that deadline. Never sleep through a late start
// or wait for a stale timestamp after a menu, suspend or load transition.
static inline unsigned pace_delay(uint32_t anchor, unsigned submitted, unsigned now) {
    if (!anchor) return 0;
    unsigned wait = anchor + submitted * PACE_PERIOD - now;
    return wait <= PACE_PERIOD + 250 ? wait : 0;
}
