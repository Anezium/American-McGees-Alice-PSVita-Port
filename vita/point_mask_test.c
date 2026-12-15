// SPDX-License-Identifier: GPL-2.0-only
// Build from vita/ with the native compiler. No level data is required.
#define ALICE_VITA 1
#include "../src/qcommon/cm_local.h"
#include "../src/qcommon/cm_vita_point.h"
#include <assert.h>
#include <stdint.h>

clipMap_t cm;
enum { COUNT = 7 };
static cLeaf_t leaf;
static int ids[COUNT + 2];
static cbrush_t brushes[COUNT];
static cplane_t faces[COUNT][7];
static cbrushside_t sides[COUNT][7];

static int scalar(const vec3_t p) {
    int result = 0;
    for (int k = 0; k < leaf.numLeafBrushes; ++k) {
        const cbrush_t *b = &cm.brushes[cm.leafbrushes[leaf.firstLeafBrush + k]];
        int i = 0;
        for (; i < b->numsides; ++i) {
            const cplane_t *plane = b->sides[i].plane;
            if (DotProduct(p, plane->normal) > plane->dist) break;
        }
        if (i == b->numsides) result |= b->contents;
    }
    return result;
}

static int check(float x, float y, float z) {
    vec3_t p = {x, y, z};
    int got = CM_VitaPointMask(p, &leaf);
    assert(got == scalar(p));
    return got;
}

static uint32_t bits = 1;
static int sample(int n) {
    bits ^= bits << 13;
    bits ^= bits >> 17;
    bits ^= bits << 5;
    return bits % n;
}

int main(void) {
    cm.brushes = brushes;
    cm.leafbrushes = ids;
    leaf.firstLeafBrush = 1;
    for (int k = 0; k < COUNT; ++k) {
        cbrush_t *b = &brushes[k];
        ids[k + 1] = k;
        b->sides = sides[k];
        b->numsides = k & 1 ? 7 : 6;
        b->axialBounds = k != COUNT - 1;
        b->contents = k ? 1 << (k + 2) : CONTENTS_SOLID;
        for (int i = 0; i < 7; ++i) {
            cplane_t *p = &faces[k][i];
            sides[k][i].plane = p;
            if (i == 6) {
                VectorSet(p->normal, 0.6f, -0.8f, 0);
                p->dist = 0;
            } else {
                p->normal[i / 2] = i & 1 ? 1 : -1;
                p->dist = k + 1;
                b->bounds[i & 1][i / 2] = p->normal[i / 2] * p->dist;
            }
        }
    }
    assert(check(0, 0, 0) == 0);
    leaf.numLeafBrushes = 1;
    assert(check(1, -1, 0) == CONTENTS_SOLID);
    assert(check(nextafterf(-1, -2), 0, 0) == 0);
    assert(check(0, 0, nextafterf(1, 2)) == 0);
    leaf.numLeafBrushes = 2;
    assert(check(0, 0, -0.0f) == (CONTENTS_SOLID | 8));
    assert(check(1, 0, 0) == CONTENTS_SOLID);
    // Duplicate brush, duplicate contents, and an untagged brush whose
    // display bounds do not describe the collision planes.
    ids[COUNT + 1] = 0;
    brushes[4].contents = brushes[2].contents;
    leaf.numLeafBrushes = COUNT + 1;
    brushes[COUNT - 1].bounds[0][0] = 100;
    assert(check(-6.5f, 1, 2) == brushes[COUNT - 1].contents);
    check(NAN, 9, 0);
    check(-INFINITY, 0, -1);
    check(2, 0, INFINITY);
    for (int n = 0; n < 250000; ++n) {
        int i = sample(COUNT);
        float z = (float)(i + 1);
        if (sample(2)) z = -z;
        if (sample(2)) z = nextafterf(z, sample(2) ? INFINITY : -INFINITY);
        float x = (sample(16385) - 8192) / 1024.f;
        float y = (sample(16385) - 8192) / 1024.f;
        check(x, y, z);
    }
    puts("Point contents agree at brush boundaries, on bevels and under overlapping masks");
    return 0;
}
