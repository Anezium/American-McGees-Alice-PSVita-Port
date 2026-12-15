// SPDX-License-Identifier: GPL-2.0-only
// Compile both collision paths from the engine and compare every trace.
#define ALICE_VITA 1
#define ALICE_VITA_VERIFY_PATCHES 1
#include "../src/qcommon/cm_patch.c"
#include <assert.h>
#include <stdint.h>

static cvar_t enabled = { .integer = 1 };
cvar_t *cm_playerCurveClip = &enabled;

cvar_t *Cvar_Get(const char *name, const char *value, int flags) {
    (void)value;
    (void)flags;
    assert(strcmp(name, "r_debugSurfaceUpdate") == 0);
    return &enabled;
}

void Com_Error(int level, const char *message, ...) {
    (void)level;
    fprintf(stderr, "%s\n", message);
    abort();
}

static uint32_t seed = 0x7d71f312;
static unsigned bits(void) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

static float coord(void) {
    switch (bits() % 9) {
    case 0: return 0.f;
    case 1: return 0.125f;
    case 2: return -0.125f;
    case 3: return nextafterf(1, 0);
    case 4: return nextafterf(1, 2);
    default: return (int32_t)bits() * 0x1p-19f;
    }
}

int main(void) {
    patchPlane_t samples[32];
    facet_t pieces[16] = {0};
    patchCollide_t pc = {
        .planes = samples, .numPlanes = 32,
        .facets = pieces, .numFacets = 16
    };
    unsigned hits = 0, misses = 0;
    for (unsigned trial = 0; trial < 50000; ++trial) {
        for (int i = 0; i < pc.numPlanes; ++i) {
            float *p = samples[i].plane;
            if (i < 6) {
                VectorClear(p);
                p[i/2] = (i & 1) ? 1.f : -1.f;
            } else {
                p[0] = (int32_t)bits() * 0x1p-31f;
                p[1] = (int32_t)bits() * 0x1p-31f;
                p[2] = 1.f - fabsf(p[0]);
            }
            p[3] = i < 6 ? 1.f : coord();
            samples[i].signbits = CM_SignbitsForNormal(p);
        }
        for (int i = 0; i < pc.numFacets; ++i) {
            facet_t *f = &pieces[i];
            f->surfacePlane = i < 6 ? i : (int)(bits() % 32);
            f->numBorders = i == 0 ? 4 : bits() % 27;
            for (int j = 0; j < f->numBorders; ++j) {
                f->borderPlanes[j] = i == 0 ? 2 + j : (int)(bits() % 32);
                f->borderInward[j] = i == 0 ? 0 : bits() & 1;
            }
        }
        for (int k = 0; k < 5; ++k) {
            traceWork_t tw = {0};
            tw.isPoint = qtrue;
            tw.trace.fraction = k == 0 ? 0.f : k == 1 ? .5f : 1.f;
            for (int i = 0; i < 3; ++i) {
                tw.start[i] = coord();
                tw.end[i] = k == 3 ? tw.start[i] : coord();
            }
            if (k == 4) {
                VectorSet(tw.start, -2, 0, 0);
                VectorSet(tw.end, 0, 0, 0);
            }
            debugPatchCollide = NULL;
            debugFacet = NULL;
            CM_TraceThroughPatchCollide(&tw, &pc);
            if (debugFacet) ++hits;
            else ++misses;
        }
    }
    assert(hits >= 50000 && misses >= 50000);
    printf("Patch traces agree on %u hits and %u misses\n", hits, misses);
    return 0;
}
