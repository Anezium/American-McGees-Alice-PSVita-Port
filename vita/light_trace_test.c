// SPDX-License-Identifier: GPL-2.0-only
// Build with function sections so only the tested clip routines are retained.
#define ALICE_VITA 1
#include "../src/qcommon/cm_trace.c"
#include <assert.h>
#include <stdint.h>

int c_brush_traces;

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

int main(void) {
    cplane_t planes[9] = {0};
    cbrushside_t sides[9] = {0};
    cbrush_t brush = {0};
    brush.sides = sides;
    brush.axialBounds = 1;
    unsigned crosses = 0, inside = 0, escapes = 0, clear = 0;
    unsigned skipped = 0, checked = 0;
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
        trace_t before = tw.trace;
        CM_TraceThroughBrush(&tw, &brush);
        if (miss) {
            assert(!memcmp(&tw.trace, &before, sizeof(before)));
            ++skipped;
        }
        ++checked;
        sphere.use = qfalse;
    }
    assert(skipped > 10000 && skipped < checked);
    printf("Capsule trace guards matched, %u of %u skipped\n", skipped, checked);
    assert(crosses && inside && escapes && clear);
    printf("Light traces matched: %u crossed, %u enclosed, %u exiting, %u clear\n",
           crosses, inside, escapes, clear);
    return 0;
}
