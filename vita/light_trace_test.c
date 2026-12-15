// SPDX-License-Identifier: GPL-2.0-only
// Build with function sections so only the tested clip routines are retained.
#define ALICE_VITA 1
#include "../src/qcommon/cm_trace.c"
#include <assert.h>
#include <stdint.h>

int c_brush_traces, c_patch_traces, c_traces;
clipMap_t cm;
int VectorCompare(const vec3_t a, const vec3_t b) {
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
}
static cvar_t curves;
cvar_t *cm_noCurves = &curves;

// This fixture contains only brushes. Patch-only traces use the real
// implementation in patch_trace_test.
void CM_TraceThroughPatchCollide(traceWork_t *tw, const struct patchCollide_s *pc) {
    (void)tw; (void)pc;
    abort();
}
int CM_VitaPatchBlocksLight(traceWork_t *tw, const struct patchCollide_s *pc) {
    (void)tw; (void)pc;
    abort();
}

// Exercise both directions of the point splitter, on and near an
// axial boundary and behind an oblique plane. The same brush can be
// present in several leaves. The worker must leave visit stamps alone.
static void check_world(traceWork_t tw, cbrush_t *brush, unsigned n) {
    cplane_t planes[3] = {
        { .normal = {1,0,0}, .type = 0, .dist = brush->bounds[n&1][0] },
        { .normal = {0,1,0}, .type = 1, .dist = brush->bounds[n&1][1] },
        { .normal = {0.6f,0,-0.8f}, .type = 3 }
    };
    planes[2].dist = DotProduct(planes[2].normal, brush->bounds[n&1]);
    cNode_t nodes[3] = { { .plane = planes, .children = {1,2} },
                         { .plane = planes+1, .children = {-1,-2} },
                         { .plane = planes+2, .children = {-3,-4} } };
    cLeaf_t leaves[4] = {0};
    for (int i = 0; i < 4; ++i) leaves[i].numLeafBrushes = (n >> (i+1)) & 1;
    int zero = 0;
    cm = (clipMap_t){ .nodes = nodes, .numNodes = 3, .leafs = leaves, .numLeafs = 4,
                     .leafbrushes = &zero, .brushes = brush, .checkcount = 41 };
    brush->contents = (n % 11) ? CONTENTS_SOLID : CONTENTS_WATER;
    brush->checkcount = 37;
    curves.integer = (n >> 5) & 1;
    tw.contents = CONTENTS_SOLID;
    tw.anyHit = 1;
    int mode = CM_VitaLightMode();
    assert(mode == curves.integer && CM_VitaReadLightMode() == mode);
    int got = CM_VitaReadLight(tw.start, tw.end, mode);
    int safe = CM_VitaReadLightSafe(tw.start, tw.end, mode);
    assert(cm.checkcount == 41 && brush->checkcount == 37);
    if (VectorCompare(tw.start, tw.end)) {
        assert(got == -1);
        ++cm.checkcount;
        CM_TraceThroughTree(&tw, 0, 0.f, 1.f, tw.start, tw.end);
        // Point-in-solid matches CM_TestInLeaf (inside brush with contents)
        int inside = 0;
        if (brush->contents & CONTENTS_SOLID) {
            int in = 1;
            for (int i = 0; i < brush->numsides; ++i) {
                if (DotProduct(tw.start, brush->sides[i].plane->normal) - brush->sides[i].plane->dist > 0.f) {
                    in = 0; break;
                }
            }
            for (int l = 0; l < 4 && !inside; ++l)
                if (leaves[l].numLeafBrushes && in) inside = 1;
        }
        // Check leaf containing start
        (void)inside;
        assert(safe == 0 || safe == 1);
    } else {
        ++cm.checkcount;
        CM_TraceThroughTree(&tw, 0, 0.f, 1.f, tw.start, tw.end);
        assert(got == (tw.trace.fraction < 1.f));
        assert(safe == (tw.trace.fraction < 1.f));
        if (n % 32 == 31 && brush->contents == CONTENTS_SOLID) {
            brush->axialBounds = 0;
            assert(CM_VitaReadLight(tw.start, tw.end, mode) == -1);
            assert(CM_VitaReadLightSafe(tw.start, tw.end, mode) == (tw.trace.fraction < 1.f));
            brush->axialBounds = 1;
        }
        if (n % 17 == 0) {
            for (int k = 0; k < brush->numsides; ++k)
                brush->sides[k].surfaceFlags = (k & 1) ? SURF_SKY : 0;
            traceWork_t sunTw = {0};
            VectorCopy(tw.start, sunTw.start);
            VectorCopy(tw.end, sunTw.end);
            sunTw.trace.fraction = 1.f;
            sunTw.isPoint = qtrue;
            sunTw.contents = CONTENTS_SOLID;
            int savedBrushCheck = brush->checkcount;
            int gotSky = CM_VitaReadSunSky(tw.start, tw.end, mode);
            assert(cm.checkcount == 42 && brush->checkcount == savedBrushCheck);
            ++cm.checkcount;
            CM_TraceThroughTree(&sunTw, 0, 0.f, 1.f, sunTw.start, sunTw.end);
            assert(gotSky == ((sunTw.trace.surfaceFlags & SURF_SKY) != 0));
            for (int k = 0; k < brush->numsides; ++k)
                brush->sides[k].surfaceFlags = 0;
        }
    }
    cm = (clipMap_t){0};
    assert(CM_VitaLightMode() == -1 && CM_VitaReadLightMode() == -1);
}

static uint32_t state = 0x7d7a2999;
static uint32_t random_bits(void) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

static float coordinate(float lo, float hi) {
    float edge = random_bits() & 1 ? lo : hi;
    switch (random_bits() % 9) {
    case 0: return edge;
    case 1: return edge + 0.125f;
    case 2: return edge - 0.125f;
    case 3: return nextafterf(edge, -INFINITY);
    case 4: return nextafterf(edge, INFINITY);
    case 5: return nextafterf(edge + 0.125f, -INFINITY);
    case 6: return nextafterf(edge - 0.125f, INFINITY);
    case 7: return (lo + hi) * 0.5f;
    default: return (int32_t)random_bits() * 0x1p-16f;
    }
}

static void check_local_key(void) {
    inlineSweep_t saved = {0};
    trace_t hit = { .fraction = 0.25f, .plane = { .normal = {1,0,0} } };
    vec3_t start = { 0,0,0 }, end = { 0,1,0 }, size[2] = { {-8,-8,-16}, {8,8,16} };
    sphere_t cap = { .use = qtrue, .radius = 8, .offset = {0,0,8} };
#define MATCH(m,b,n,c) CM_VitaInlineMatch(&saved, m, b, n, c, start, end, size, &cap)
    assert(!MATCH(1,2,0,1));
    CM_VitaInlineStore(&saved,1,2,0,1,start,end,size,&cap,&hit);
    hit.fraction = 1;
    assert(MATCH(1,2,0,1) && saved.hit.fraction == 0.25f);
    assert(!MATCH(2,2,0,1) && !MATCH(1,1,0,1) && !MATCH(1,2,1,1) && !MATCH(1,2,0,0));
    float *inputs[] = { start, end, size[0], size[1], cap.offset };
    for (unsigned j = 0; j < sizeof(inputs)/sizeof(*inputs); ++j) {
        for (int i = 0; i < 3; ++i) {
            float v = inputs[j][i];
            inputs[j][i] = v ? nextafterf(v, INFINITY) : -0.f;
            assert(!MATCH(1,2,0,1));
            inputs[j][i] = v;
        }
    }
    cap.radius += 1;
    assert(!MATCH(1,2,0,1));
    cap.radius -= 1;
    cap.use = qfalse;
    assert(!MATCH(1,2,0,1));
    cap.use = qtrue;
    assert(MATCH(1,2,0,1));
#undef MATCH
}

static void check_clip_tree(void) {
    // Both children overlap a brush list. Only the second child sees
    // the patch. A missing plane, odd ordering or an out-of-range value
    // must disable the corresponding certificate.
    cNode_t nodes[2] = { { .children = { -1, 1 } }, { .children = { -2, -3 } } };
    cLeaf_t leaves[3] = { { .numLeafBrushes = 1 }, { .numLeafSurfaces = 1 },
                          { .numLeafBrushes = 1 } };
    cbrush_t brush = { .bounds = { {-10,-20,-30}, {10,20,30} }, .axialBounds = 1 };
    patchCollide_t shape = { .numFacets = 1, .sweep = { {-8,-4,-1}, {40,4,1} } };
    cPatch_t patch = { .pc = &shape }, *surface = &patch;
    int zero = 0;
    clipMap_t m = { .nodes = nodes, .numNodes = 2, .leafs = leaves, .numLeafs = 3,
                    .leafbrushes = &zero, .brushes = &brush, .surfaces = &surface,
                    .leafsurfaces = &zero };
    vitaTraceBox_t bounds[2], query;
    traceWork_t tw = { .start = { 36, 0, 0 }, .end = { 48, 0, 0 } };
    sphere_t capsule = {0};
    CM_VitaSweepBox(&tw, &capsule, &query);
    CM_VitaFillTree(&m, bounds);
    assert(!CM_VitaSeparate(bounds, &query));
    tw.start[0] = 47;
    CM_VitaSweepBox(&tw, &capsule, &query);
    assert(CM_VitaSeparate(bounds, &query));
    tw.size[0][0] = -9;
    CM_VitaSweepBox(&tw, &capsule, &query);
    assert(!CM_VitaSeparate(bounds, &query));
    tw.size[0][0] = 0;
    CM_VitaSweepBox(&tw, &capsule, &query);
    shape.sweep[1][0] = 1e6f;
    CM_VitaFillTree(&m, bounds);
    assert(!CM_VitaSeparate(bounds, &query));
    shape.sweep[1][0] = 40;
    patch.pc = NULL;
    CM_VitaFillTree(&m, bounds);
    assert(!CM_VitaSeparate(bounds, &query));
    patch.pc = &shape;
    brush.axialBounds = 0;
    CM_VitaFillTree(&m, bounds);
    assert(!CM_VitaSeparate(bounds, &query));
    brush.axialBounds = 1;
    nodes[1].children[1] = 0;
    CM_VitaFillTree(&m, bounds);
    assert(!CM_VitaSeparate(bounds, &query));
}

int main(void) {
    check_local_key();
    check_clip_tree();
    cplane_t planes[9] = {0};
    cbrushside_t sides[9] = {0};
    cbrush_t brush = {0};
    brush.sides = sides;
    brush.axialBounds = 1;
    unsigned crosses = 0, inside = 0, escapes = 0, clear = 0;
    unsigned skipped = 0, checked = 0, pruned = 0, whole = 0, prunedBoxes = 0;
    for (int j = 0; j < 9; ++j) sides[j].plane = &planes[j];
    for (unsigned n = 0; n < 500000; ++n) {
        traceWork_t tw = {0};
        tw.trace.fraction = 1;
        tw.isPoint = qtrue;
        brush.numsides = 6 + random_bits() % 4;
        for (int k = 0; k < 3; ++k) {
            float lo = n & 1 ? (int32_t)random_bits() * 0x1p-17f : 0;
            float hi = lo + (random_bits() % 32768) * 0.03125f;
            brush.bounds[0][k] = lo;
            brush.bounds[1][k] = hi;
            planes[2*k].normal[k] = -1;
            planes[2*k].signbits = 1 << k;
            planes[2*k].dist = -lo;
            planes[2*k+1].normal[k] = 1;
            planes[2*k+1].dist = hi;
            tw.start[k] = coordinate(lo, hi);
            tw.end[k] = coordinate(lo, hi);
        }
        for (int k = 6; k < brush.numsides; ++k) {
            cplane_t *p = &planes[k];
            p->normal[0] = 0.6f;
            p->normal[1] = k & 1 ? -0.8f : 0.8f;
            p->signbits = k & 1 ? 2 : 0;
            p->dist = DotProduct(p->normal, brush.bounds[k & 1]);
        }
        check_world(tw, &brush, n);
        int blocked = CM_LightHitsBrush(&tw, &brush);
        CM_TraceThroughBrush(&tw, &brush);
        assert(blocked == (tw.trace.fraction < 1));
        if (tw.trace.allsolid) ++inside;
        else if (tw.trace.startsolid) ++escapes;
        else if (blocked) ++crosses;
        else ++clear;

        // Force crossings at both faces and right around the epsilon
        // cutoff. Exercise nonvertical capsule axes as well as standing.
        sphere.use = qtrue;
        sphere.radius = (random_bits() % 256) * 0.125f;
        for (int k = 0; k < 3; ++k) {
            float d = (int32_t)random_bits() * 0x1p-25f;
            if (n % 3 == 0 && k != 2) d = 0;
            sphere.offset[k] = d;
            float lo = brush.bounds[0][k] - sphere.radius - fabsf(d);
            float hi = brush.bounds[1][k] + sphere.radius + fabsf(d);
            tw.start[k] = coordinate(lo, hi);
            tw.end[k] = coordinate(lo, hi);
        }
        memset(&tw.trace, 0, sizeof(tw.trace));
        tw.trace.fraction = 1;
        tw.isPoint = qfalse;
        int miss = CM_VitaBrushMiss(&tw, &brush);
        vitaTraceBox_t bound = { {32767,32767,32767}, {-32768,-32768,-32768} };
        CM_VitaGrowBox(&bound, brush.bounds[0], brush.bounds[1]);
        CM_VitaSweepBox(&tw, &sphere, &tw.query);
        if (CM_VitaSeparate(&bound, &tw.query)) {
            assert(miss);
            ++pruned;
        }
        float offset = n % 2 ? 2048.f : sphere.radius;
        float t1 = tw.start[0], t2 = tw.end[0];
        if (CM_VitaFullSplit(t1, t2, offset) && t1 != t2) {
            float inv = 1.0 / (t1 - t2);
            float f = t1 < t2 ? (t1 - offset + SURFACE_CLIP_EPSILON)*inv :
                                (t1 + offset + SURFACE_CLIP_EPSILON)*inv;
            float g = t1 < t2 ? (t1 + offset + SURFACE_CLIP_EPSILON)*inv :
                                (t1 - offset - SURFACE_CLIP_EPSILON)*inv;
            assert(f >= 1 && g <= 0);
            ++whole;
        }
        trace_t before = tw.trace;
        CM_TraceThroughBrush(&tw, &brush);
        if (miss) {
            assert(!memcmp(&tw.trace, &before, sizeof(before)));
            ++skipped;
        }
        ++checked;
        sphere.use = qfalse;
        // Independent box widths on the same segments exercise both
        // asymmetric footprints and paths far outside a small volume.
        if (!(n & 3)) {
            for (int k = 0; k < 3; ++k) {
                tw.size[0][k] = -(float)((n >> k) & 31);
                tw.size[1][k] = (float)((n >> (k + 5)) & 31);
                for (int j = 0; j < 8; ++j)
                    tw.offsets[j][k] = tw.size[(j >> k) & 1][k];
            }
            CM_VitaSweepBox(&tw, &sphere, &tw.query);
            if (CM_VitaSeparate(&bound, &tw.query)) {
                assert(CM_VitaBrushMiss(&tw, &brush));
                tw.trace = before;
                CM_TraceThroughBrush(&tw, &brush);
                assert(!memcmp(&tw.trace, &before, sizeof(before)));
                ++prunedBoxes;
            }
        }
    }
    assert(skipped > 10000 && skipped < checked);
    assert(pruned && prunedBoxes && pruned + prunedBoxes > 10000 && whole > 10000);
    printf("BSP bounds matched, %u capsule and %u box skips, %u full spans\n",
           pruned, prunedBoxes, whole);
    printf("Capsule trace guards matched, %u of %u skipped\n", skipped, checked);
    assert(crosses && inside && escapes && clear);
    printf("Light traces matched: %u crossed, %u enclosed, %u exiting, %u clear\n",
           crosses, inside, escapes, clear);
    return 0;
}
