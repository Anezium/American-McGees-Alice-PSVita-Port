// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include <stdint.h>

// Two refreshes at 59.94 Hz. Each display callback publishes a fresh
// anchor, so this estimate is extrapolated by at most a couple of frames.
enum {
    PACE_PERIOD = 33367, PACE_MAX_LEAD = 11000,
    PACE_HEADROOM = 3450, PACE_DECAY = 55
};

// The recurring server burst in the schools is about 39 frames apart.
// Retain ~1.3 ms of headroom across that gap, then return to the ordinary
// sampling time within seven seconds. No extra frame of input in the queue.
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
