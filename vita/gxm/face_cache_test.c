// SPDX-License-Identifier: GPL-2.0-only
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include "face_cache.h"

static FaceCache cache;
static const unsigned pool_size = FACE_PAGES * FACE_UNIT;
static uintptr_t ids[] = {7, 11, 13, 17, 19};

static FaceKey base(unsigned serial) {
    return (FaceKey){1, serial, 25, 45, 5, 1, {0x3f800000u, 0x40000000u}, ids};
}

static void exact_match(void) {
    FaceKey k = base(17);
    int hit;
    assert(face_take(&cache, &k, 0, &hit) < 0);
    assert(face_take(&cache, &k, pool_size + 1, &hit) < 0);
    k.count = 0;
    assert(face_take(&cache, &k, 1, &hit) < 0);
    k.count = FACE_KEYS + 1;
    assert(face_take(&cache, &k, FACE_UNIT, &hit) < 0);
    k.count = 5;
    unsigned bytes = FACE_UNIT + 1;
    int a = face_take(&cache, &k, bytes, &hit);
    assert(a == 0 && !hit && cache.slots[a].pages == 2);
    ++k.last;
    assert(face_take(&cache, &k, bytes, &hit) == a && hit);
    assert(cache.slots[a].last == k.last);
    unsigned bucket = face_bucket(&k);
    // The hash cannot distinguish two permutations of the interior faces.
    ids[1] = 17;
    ids[3] = 11;
    assert(face_bucket(&k) == bucket && !face_matches(&cache, a, &k));
    int b = face_take(&cache, &k, bytes, &hit);
    assert(b == 2 && !hit && face_matches(&cache, b, &k));
    ids[1] = 11;
    ids[3] = 17;
    assert(!face_matches(&cache, b, &k) && face_matches(&cache, a, &k));
    // Models may live at recycled addresses after loading a level.
    k.generation++;
    assert(!face_matches(&cache, a, &k));
    k = base(18);
    ++k.scale[0];
    assert(!face_matches(&cache, a, &k));
    k = base(18);
    --k.ni;
    assert(!face_matches(&cache, a, &k));
    k = base(18);
    --k.nv;
    assert(!face_matches(&cache, a, &k));
    k = base(18);
    k.detail = 0;
    assert(!face_matches(&cache, a, &k));
    b = face_take(&cache, &k, bytes, &hit);
    assert(b >= 0 && !hit);
    ++k.scale[0];
    assert(face_matches(&cache, b, &k));
}

static void gpu_lifetime(unsigned serial) {
    memset(&cache, 0, sizeof(cache));
    FaceKey k = base(serial);
    int hit;
    assert(face_take(&cache, &k, pool_size, &hit) == 0 && !hit);
    cache.slots[0].ready = 1;
    k.generation = 2;
    assert(face_take(&cache, &k, FACE_UNIT, &hit) < 0);
    k.last++;
    assert(face_take(&cache, &k, FACE_UNIT, &hit) < 0);
    k.generation = 1;
    assert(face_take(&cache, &k, pool_size, &hit) == 0 && hit);
    // Renewing the same draw extends protection by another frame.
    k.generation = 2;
    k.last++;
    assert(face_take(&cache, &k, FACE_UNIT, &hit) < 0);
    ++k.last;
    assert(face_take(&cache, &k, FACE_UNIT, &hit) == 0 && !hit);
    assert(cache.slots[0].pages == 1 && !cache.slots[0].ready);
    assert(cache.owner[0] == 1);
    for (unsigned i = 1; i < FACE_PAGES; ++i) assert(!cache.owner[i]);
}

int main(void) {
    exact_match();
    gpu_lifetime(0);
    gpu_lifetime(UINT_MAX - 1);
    gpu_lifetime(UINT_MAX);
    puts("PASS: GXM geometry cache keys, collisions, fence lifetime and wrap");
    return 0;
}
