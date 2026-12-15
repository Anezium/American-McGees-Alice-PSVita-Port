// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// The cache owns a separate, optional GPU allocation. No geometry stream
// space is consumed. The producer may replace old entries only after the
// current and previous scenes can no longer reference them.
enum { FACE_PAGES = 512, FACE_UNIT = 1024, FACE_KEYS = 16, FACE_BUCKETS = 1024 };

typedef struct {
    unsigned generation, last, nv, ni, count;
    unsigned detail, scale[2];
    const uintptr_t *faces;
} FaceKey;
typedef struct {
    unsigned generation, last, nv, ni, count;
    unsigned detail, scale[2];
    unsigned pages, ready;
} FaceSlot;
typedef struct {
    FaceSlot slots[FACE_PAGES];
    uint16_t owner[FACE_PAGES], bucket[FACE_BUCKETS];
    uintptr_t faces[FACE_PAGES * FACE_KEYS];
    unsigned next;
} FaceCache;

static inline unsigned face_bucket(const FaceKey *k) {
    uint32_t hash = (uint32_t)k->faces[0] ^ ((uint32_t)k->faces[k->count - 1] << 7);
    hash ^= (uint32_t)k->faces[k->count / 2] >> 3;
    hash ^= k->nv * 16777619u;
    return (hash * 2654435761u) >> 22;
}

// The hash only selects a candidate. All fields and every face in the
// original order must match before the graphics processor sees old data.
static inline int face_matches(const FaceCache *cache, unsigned at, const FaceKey *k) {
    const FaceSlot *s = &cache->slots[at];
    return s->pages && s->generation == k->generation && s->count == k->count &&
           s->nv == k->nv && s->ni == k->ni && s->detail == k->detail &&
           (!k->detail || !memcmp(s->scale, k->scale, sizeof(s->scale))) &&
           !memcmp(cache->faces + at * FACE_KEYS, k->faces, k->count * sizeof(uintptr_t));
}

static inline int face_take(FaceCache *cache, const FaceKey *k, unsigned bytes, int *hit) {
    if (!bytes || bytes > FACE_PAGES * FACE_UNIT) return -1;
    unsigned pages = (bytes + FACE_UNIT - 1) / FACE_UNIT;
    if (!k->count || k->count > pages * FACE_KEYS) return -1;
    unsigned hash = face_bucket(k);
    unsigned old = cache->bucket[hash];
    if (old && face_matches(cache, old - 1, k)) {
        cache->slots[old - 1].last = k->last;
        *hit = 1;
        return (int)(old - 1);
    }
    // A bounded search avoids stalling a frame when the cache is full.
    unsigned at = cache->next;
    for (unsigned attempt = 0; attempt < 8; ++attempt) {
        if (at + pages > FACE_PAGES) at = 0;
        unsigned p = 0;
        while (p < pages) {
            unsigned id = cache->owner[at + p];
            if (!id) { ++p; continue; }
            unsigned start = id - 1;
            FaceSlot *s = &cache->slots[start];
            if (k->last - s->last <= 1) {
                at = start + s->pages;
                break;
            }
            memset(cache->owner + start, 0, s->pages * sizeof(cache->owner[0]));
            s->pages = 0;
        }
        cache->next = at;
        if (p != pages) continue;
        for (p = 0; p < pages; ++p) cache->owner[at + p] = at + 1;
        cache->slots[at] = (FaceSlot){k->generation, k->last, k->nv, k->ni, k->count,
                                      k->detail, {k->scale[0], k->scale[1]}, pages, 0};
        memcpy(cache->faces + at * FACE_KEYS, k->faces, k->count * sizeof(uintptr_t));
        cache->bucket[hash] = at + 1;
        cache->next = at + pages;
        *hit = 0;
        return (int)at;
    }
    return -1;
}
