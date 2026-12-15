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

// A pair of adjacent facets, mixed normal directions and a shared
// plane. Include inverted borders, unsorted volumes and missing axes.
static void check_sweep(void) {
    patchPlane_t planes[12] = {0};
    facet_t faces[2] = {0};
    vitaTraceBox_t boxes[2];
    unsigned culled = 0;
    patchCollide_t pc = {
        .planes = planes, .numPlanes = 12, .facets = faces, .numFacets = 2,
        .facetSweep = boxes
    };
    unsigned skipped[2] = {0}, reached[2] = {0};
    for (unsigned trial = 0; trial < 25000; ++trial) {
        float base = (trial & 1) ? 128000.f : -12.f;
        int axis = trial % 3;
        for (int i = 0; i < 2; ++i) {
            facet_t *f = &faces[i];
            f->numBorders = 5;
            f->surfacePlane = i * 6;
            for (int j = 0; j < 6; ++j) {
                int k = (axis + j/2) % 3;
                int sign = (j & 1) ? -1 : 1;
                int reverse = j > 0 && (bits() & 1);
                int index = i * 6 + j;
                patchPlane_t *pp = &planes[index];
                VectorClear(pp->plane);
                pp->plane[k] = reverse ? -sign : sign;
                float origin = (k == axis ? base : 0.f) + (i && j >= 2 ? 10.f : 0.f);
                pp->plane[3] = (origin + (j < 2 ? 0.f : sign*5.f)) * pp->plane[k];
                if (j > 0) {
                    if (trial % 8 == 3 && j == 2 && i == 1)
                        pp->plane[(k+1)%3] = 0.000001f;
                    f->borderPlanes[j-1] = index;
                    f->borderInward[j-1] = reverse;
                }
                pp->signbits = CM_SignbitsForNormal(pp->plane);
            }
        }
        CM_VitaPatchBounds(&pc);
        assert(pc.sweep[0][axis] == base && pc.sweep[1][axis] == base);
        assert(pc.sweep[0][(axis+1)%3] == -5);
        assert(pc.sweep[1][(axis+1)%3] == (trial % 8 == 3 ? FLT_MAX : 15.f));
        for (int k = 0; k < 10; ++k) {
            traceWork_t tw = {0};
            tw.isPoint = k & 1;
            tw.trace.fraction = k < 4 ? .5f : 1.f;
            for (int j = 0; j < 3; ++j) {
                float m = j == axis ? base : 0.f;
                tw.start[j] = m + coord() * 48.f;
                tw.end[j] = m + coord() * 48.f;
                if (k >= 6) {
                    tw.start[j] = m + (j == axis ? 30.f : 0.f);
                    tw.end[j] = m + (j == axis ? -10.f : 0.f);
                }
                // k == 6 always starts clear of the face and crosses it.
                // The other boxes include starts inside oversized volumes.
                float extent = tw.isPoint ? 0.f : k == 6 ? 16.f : fabsf(coord()) * 4.f;
                tw.size[0][j] = -extent;
                tw.size[1][j] = nextafterf(extent, 0.f);
                for (int q = 0; q < 8; ++q)
                    tw.offsets[q][j] = tw.size[(q >> j) & 1][j];
            }
            if (k == 8 || k == 9) {
                float stop = base + tw.size[1][axis] + 1.f;
                tw.end[axis] = nextafterf(stop, bits() & 1 ? -FLT_MAX : FLT_MAX);
            }
            const int miss = CM_VitaMissesPatch(&tw, &pc);
            if (miss) skipped[tw.isPoint]++;
            if (!tw.isPoint) {
                sphere_t cap = {0};
                tw.useNodeBounds = 1;
                CM_VitaSweepBox(&tw, &cap, &tw.query);
                if (!miss)
                    for (int i = 0; i < 2; ++i)
                        culled += CM_VitaSeparate(&tw.query, boxes+i);
            }
            debugPatchCollide = NULL;
            debugFacet = NULL;
            CM_TraceThroughPatchCollide(&tw, &pc);
            if (debugFacet) ++reached[tw.isPoint];
        }
    }
    assert(culled > 0);
    printf("Facet bounds excluded %u candidates inside aggregate bounds\n", culled);
    assert(skipped[0] > 10000 && skipped[1] > 10000);
    assert(reached[0] >= 25000 && reached[1] >= 25000);
    printf("Swept bounds agree over 250000 tests, %u boxes and %u rays skipped\n",
           skipped[0], skipped[1]);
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
        CM_VitaPatchBounds(&pc);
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
            traceWork_t job = tw;
            int blocked = CM_VitaPatchBlocksLight(&job, &pc);
            assert(!debugFacet && !debugPatchCollide);
            CM_TraceThroughPatchCollide(&tw, &pc);
            if (k >= 2) assert(blocked == (tw.trace.fraction < 1));
            if (debugFacet) ++hits;
            else ++misses;
        }
    }
    assert(hits >= 50000 && misses >= 50000);
    printf("Patch traces agree on %u hits and %u misses\n", hits, misses);
    check_sweep();
    return 0;
}
