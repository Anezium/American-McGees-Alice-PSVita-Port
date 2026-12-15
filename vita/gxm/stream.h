// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// A scene grows inward from one end. The previous scene, if it is still
// being consumed, owns a single span at the other end. This is only a
// placement policy. It does not own the texture pages or the display queue.
typedef struct {
    unsigned used, protected_bytes;
    int high;
} StreamSpan;

typedef enum { SPAN_READY, SPAN_SHARE, SPAN_DRAIN } StreamAccess;

static inline StreamAccess stream_access(const StreamSpan *s, unsigned turn,
                                        unsigned completed, int can_share) {
    // Completion is published by a serial callback. Only an immediately
    // preceding scene may still be reading from the opposite end.
    if (completed == turn) return SPAN_READY;
    if (can_share && turn - completed == 1 && s->used) return SPAN_SHARE;
    return SPAN_DRAIN;
}

static inline void stream_begin(StreamSpan *s, StreamAccess access) {
    s->protected_bytes = access == SPAN_SHARE ? s->used : 0;
    s->high = access == SPAN_SHARE ? !s->high : 0;
    s->used = 0;
}

// A false return never consumes space. The caller can fence and retry
// without moving any pointers already recorded for the current scene.
static inline int stream_take(StreamSpan *s, unsigned capacity, unsigned bytes, unsigned *offset) {
    if (s->used > capacity || s->protected_bytes > capacity - s->used ||
        bytes > capacity - s->used - s->protected_bytes) return 0;
    *offset = s->high ? capacity - s->used - bytes : s->used;
    s->used += bytes;
    return 1;
}
