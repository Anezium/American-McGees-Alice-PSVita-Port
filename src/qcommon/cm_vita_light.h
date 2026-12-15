// SPDX-License-Identifier: GPL-2.0-only
// Static point-to-light visibility for immutable world data. This path
// runs during draw submission. Do not visit dynamic models, mark brushes,
// update debug state or consult mutable cvars from the geometry worker.
#pragma once

// Return -1 if this path cannot make a decision. A brush can occur
// more than once. Repeating a pure yes/no test is safe and avoids
// touching checkcount while the main thread performs its own traces.
static inline int CM_LightLeaf(traceWork_t *tw, const cLeaf_t *l, int noCurves) {
    for (int k = 0; k < l->numLeafBrushes; ++k) {
        const cbrush_t *b = cm.brushes + cm.leafbrushes[l->firstLeafBrush + k];
        if (!(b->contents & CONTENTS_SOLID)) continue;
        if (b->axialBounds) {
            int miss = 0;
            for (int i = 0; i < 3; ++i) {
                float a = tw->start[i], end = tw->end[i];
                float lo = b->bounds[0][i], hi = b->bounds[1][i];
                if ((lo > a && lo - end >= SURFACE_CLIP_EPSILON) || (hi < a && end - hi >= SURFACE_CLIP_EPSILON)) {
                    miss = 1;
                    break;
                }
            }
            if (!miss && CM_LightHitsBrush(tw, b)) return 1;
        } else {
            return -1;
        }
    }
    if (!noCurves) {
        for (int k = 0; k < l->numLeafSurfaces; ++k) {
            const cPatch_t *p = cm.surfaces[cm.leafsurfaces[l->firstLeafSurface + k]];
            if (!p || !(p->contents & CONTENTS_SOLID)) continue;
            if (CM_VitaPatchBlocksLight(tw, p->pc)) return 1;
        }
    }
    return 0;
}

static inline float CM_LightFraction(float f) {
    if (f < 0.f) return 0.f;
    if (f > 1.f) return 1.f;
    return f;
}

static int CM_LightTree(traceWork_t *tw, int node, float f1, float f2, const vec3_t a, const vec3_t b, int noCurves) {
    // Derive the same two split positions as CM_TraceThroughTree for a
    // point, including its asymmetric epsilon and its t1 == t2 case.
    vec3_t nearEnd, farStart;
    while (node >= 0) {
        const cNode_t *n = cm.nodes + node;
        const cplane_t *p = n->plane;
        float t1, t2;
        if (p->type < 3) {
            t1 = a[p->type] - p->dist;
            t2 = b[p->type] - p->dist;
        } else {
            t1 = DotProduct(p->normal, a) - p->dist;
            t2 = DotProduct(p->normal, b) - p->dist;
        }
        if (t1 >= 1.f && t2 >= 1.f) { node = n->children[0]; continue; }
        if (t1 < -1.f && t2 < -1.f) { node = n->children[1]; continue; }
        int side = t1 < t2;
        float leave = 1.f, enter = 0.f;
        if (side || t1 > t2) {
            const float inv = 1.0 / (t1 - t2);
            leave = CM_LightFraction((t1 + SURFACE_CLIP_EPSILON) * inv);
            enter = side ? leave : CM_LightFraction((t1 - SURFACE_CLIP_EPSILON) * inv);
        }
        for (int i = 0; i < 3; ++i) nearEnd[i] = a[i] + leave * (b[i] - a[i]);
        float mid = f1 + (f2 - f1) * leave;
        int hit = CM_LightTree(tw, n->children[side], f1, mid, a, nearEnd, noCurves);
        if (hit) return hit;
        f1 += (f2 - f1) * enter;
        if (1.f <= f1) return 0;
        for (int i = 0; i < 3; ++i) farStart[i] = a[i] + enter * (b[i] - a[i]);
        a = farStart;
        node = n->children[side ^ 1];
    }
    return CM_LightLeaf(tw, cm.leafs + (-1-node), noCurves);
}

// Called on the submitting thread while the world is live.
int CM_VitaLightMode(void) {
    if (!cm.numNodes || sphere.use) return -1;
    return !!cm_noCurves->integer;
}

int CM_VitaReadLight(const vec3_t a, const vec3_t b, int noCurves) {
    if (VectorCompare(a, b)) return -1;
    traceWork_t tw = {0};
    tw.trace.fraction = 1.f;
    tw.isPoint = qtrue;
    VectorCopy(a, tw.start);
    VectorCopy(b, tw.end);
    return CM_LightTree(&tw, 0, 0.f, 1.f, a, b, noCurves);
}
