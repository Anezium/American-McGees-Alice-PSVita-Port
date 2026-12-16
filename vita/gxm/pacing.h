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
    PACE_HEADROOM = 5600, PACE_DECAY = 65,
    PACE_REFRESH = 16683,
    PACE_VBLANK_GUARD = 1200,
    PACE_VBLANK_MARGIN = 200,
    PACE_VBLANK_PAST_MAX = 4000,
    PACE_VBLANK_STALE = 16,
    PACE60_MAX_LEAD = 12000,
    PACE60_HEADROOM = 3600,
    PACE60_DECAY = 40
};

// Decide whether calling sceDisplayWaitVblankStartMulti() is safe from
// the TOCTOU window between sceDisplayGetVcount() and entering the kernel
// wait. Given a fresh hardware vblank edge (ref_vcount, ref_us) and the
// current sample (now_vcount, now_us), predict the edge of (now_vcount + 1).
// Returns 0 when the next vblank is strictly more than PACE_VBLANK_GUARD us
// away (or the reference is absent/stale), so the hardware wait is safe.
// Returns a positive microsecond delay for sceKernelDelayThread() when
// approaching (or slightly past) the predicted edge, stepping cleanly past
// that single vblank instead of overshooting by a full 16.68 ms refresh.
static inline unsigned pace_vblank_guard_delay(
    int has_ref, uint32_t ref_vcount, uint32_t ref_us,
    uint32_t now_vcount, uint32_t now_us) {
    if (!has_ref) return 0;
    uint32_t age = now_vcount - ref_vcount;
    if (age > PACE_VBLANK_STALE) return 0;
    uint32_t next_vblank = ref_us + (age + 1u) * PACE_REFRESH;
    uint32_t rem = next_vblank - now_us;
    if (rem <= PACE_VBLANK_GUARD) return rem + PACE_VBLANK_MARGIN;
    uint32_t past = now_us - next_vblank;
    if (past <= PACE_VBLANK_PAST_MAX) return PACE_VBLANK_MARGIN;
    return 0;
}

// Adaptive 60 Hz wake-up lead. Keep zero lead on light scenes where the
// frame finishes with at least PACE60_HEADROOM us before its scanout
// vblank. When slack shrinks below PACE60_HEADROOM, advance Core 0's start
// time relative to the hardware vblank so 1->2 and 2->3 refresh ramps
// cross smoothly with vb=1. Because goal is anchored to the frame's own
// actual start lead, multiple in-flight frames never double-integrate.
static inline unsigned pace60_lead(unsigned old_lead, unsigned frame_lead,
                                   unsigned slack_us, unsigned vb) {
    unsigned goal = 0;
    if (vb == 1 && slack_us < PACE60_HEADROOM) {
        goal = frame_lead + (PACE60_HEADROOM - slack_us);
        if (goal > PACE60_MAX_LEAD) goal = PACE60_MAX_LEAD;
    }
    if (old_lead > goal + PACE60_DECAY) return old_lead - PACE60_DECAY;
    return goal;
}

// Schedule a 60 Hz frame wake-up at (predicted edge of target_vcount) - lead.
// Returns >= 0 microseconds to sleep via sceKernelDelayThread() and writes the
// logical vblank slot into *slot_out. Returns -1 if the hardware vblank
// reference is stale or inconsistent, signaling fallback to hardware vblank wait.
static inline int pace60_schedule(
    int has_ref, uint32_t ref_vcount, uint32_t ref_us,
    uint32_t target_vcount, unsigned lead, uint32_t now_us,
    uint32_t *slot_out) {
    if (!has_ref || !lead || lead > PACE60_MAX_LEAD) return -1;
    int32_t dv = (int32_t)(target_vcount - ref_vcount);
    if (dv < -(int32_t)PACE_VBLANK_STALE || dv > (int32_t)PACE_VBLANK_STALE) return -1;
    uint32_t target_edge = ref_us + (uint32_t)dv * PACE_REFRESH;
    uint32_t wake_us = target_edge - lead;
    int32_t wait = (int32_t)(wake_us - now_us);
    if (wait > 0) {
        if (wait > (int32_t)(PACE_REFRESH + 500)) return -1;
        *slot_out = target_vcount;
        return wait;
    }
    uint32_t late = now_us - wake_us;
    if (late > (uint32_t)PACE_VBLANK_STALE * PACE_REFRESH) return -1;
    *slot_out = target_vcount + late / PACE_REFRESH;
    return 0;
}

// Measure the actual early start (us before predicted slot vblank edge)
// achieved after waking, so feedback accounts for scheduler jitter or
// late front-end starts.
static inline unsigned pace60_actual_lead(
    int has_ref, uint32_t ref_vcount, uint32_t ref_us,
    uint32_t slot_vcount, uint32_t wake_us) {
    if (!has_ref) return 0;
    int32_t dv = (int32_t)(slot_vcount - ref_vcount);
    if (dv < -(int32_t)PACE_VBLANK_STALE || dv > (int32_t)PACE_VBLANK_STALE) return 0;
    uint32_t edge = ref_us + (uint32_t)dv * PACE_REFRESH;
    int32_t early = (int32_t)(edge - wake_us);
    if (early <= 0) return 0;
    return (unsigned)early > PACE60_MAX_LEAD ? PACE60_MAX_LEAD : (unsigned)early;
}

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
