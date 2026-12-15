// SPDX-License-Identifier: GPL-2.0-only
// Static point-to-light visibility for immutable world data. This path
// runs during draw submission. Do not visit dynamic models, mark brushes,
// update debug state or consult mutable cvars from the geometry worker.
#pragma once

static int CM_LightHitsGeneralBrush(const traceWork_t *tw, const cbrush_t *b) {
    float enter = -1.f, leave = 1.f;
    int outside = 0, exits = 0;
    for (int i = 0; i < b->numsides; ++i) {
        const cplane_t *p = b->sides[i].plane;
        float d1 = DotProduct(tw->start, p->normal) - p->dist;
        float d2 = DotProduct(tw->end, p->normal) - p->dist;
        if (d1 > 0.f) {
            if (d2 >= SURFACE_CLIP_EPSILON || d2 >= d1) return 0;
            outside = 1;
        } else if (d2 <= 0.f) continue;
        if (d2 > 0.f) exits = 1;
        if (d1 > d2) {
            float f = (d1 - SURFACE_CLIP_EPSILON) / (d1 - d2);
            if (f < 0.f) f = 0.f;
            if (f > enter) enter = f;
        } else {
            float f = (d1 + SURFACE_CLIP_EPSILON) / (d1 - d2);
            if (f < leave) leave = f;
        }
        if (outside && enter >= leave) return 0;
    }
    return outside ? enter > -1.f && enter < leave : !exits;
}

// Return -1 if this path cannot make a decision. A brush can occur
// more than once. Repeating a pure yes/no test is safe and avoids
// touching checkcount while the main thread performs its own traces.
static inline int CM_LightLeaf(traceWork_t *tw, const cLeaf_t *l, int noCurves, int allowGeneral) {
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
        } else if (allowGeneral) {
            if (CM_LightHitsGeneralBrush(tw, b)) return 1;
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

static int CM_LightTree(traceWork_t *tw, int node, float f1, float f2, const vec3_t a, const vec3_t b, int noCurves, int allowGeneral) {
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
        int hit = CM_LightTree(tw, n->children[side], f1, mid, a, nearEnd, noCurves, allowGeneral);
        if (hit) return hit;
        f1 += (f2 - f1) * enter;
        if (1.f <= f1) return 0;
        for (int i = 0; i < 3; ++i) farStart[i] = a[i] + enter * (b[i] - a[i]);
        a = farStart;
        node = n->children[side ^ 1];
    }
    return CM_LightLeaf(tw, cm.leafs + (-1-node), noCurves, allowGeneral);
}

// Called on the submitting thread while the world is live.
int CM_VitaLightMode(void) {
    if (!cm.numNodes || sphere.use) return -1;
    return !!cm_noCurves->integer;
}

// Frontend-safe snapshot for SMP backend; never reads mutable sphere state.
int CM_VitaReadLightMode(void) {
    if (!cm.numNodes) return -1;
    return !!cm_noCurves->integer;
}

int CM_VitaReadLight(const vec3_t a, const vec3_t b, int noCurves) {
    if (VectorCompare(a, b)) return -1;
    traceWork_t tw = {0};
    tw.trace.fraction = 1.f;
    tw.isPoint = qtrue;
    VectorCopy(a, tw.start);
    VectorCopy(b, tw.end);
    return CM_LightTree(&tw, 0, 0.f, 1.f, a, b, noCurves, 0);
}

static int CM_VitaPointInSolid(const vec3_t p) {
    if (!cm.numNodes) return 0;
    int node = 0;
    while (node >= 0) {
        const cNode_t *n = cm.nodes + node;
        const cplane_t *pl = n->plane;
        float d = pl->type < 3 ? p[pl->type] - pl->dist : DotProduct(pl->normal, p) - pl->dist;
        node = n->children[d < 0.f ? 1 : 0];
    }
    const cLeaf_t *l = cm.leafs + (-1 - node);
    for (int k = 0; k < l->numLeafBrushes; ++k) {
        const cbrush_t *b = cm.brushes + cm.leafbrushes[l->firstLeafBrush + k];
        if (!(b->contents & CONTENTS_SOLID)) continue;
        int inside = 1;
        for (int i = 0; i < b->numsides; ++i) {
            const cplane_t *pl = b->sides[i].plane;
            if (DotProduct(p, pl->normal) - pl->dist > 0.f) { inside = 0; break; }
        }
        if (inside) return 1;
    }
    return 0;
}

// Always-succeeding read-only visibility test for SMP backend.
int CM_VitaReadLightSafe(const vec3_t a, const vec3_t b, int noCurves) {
    if (!cm.numNodes) return 0;
    if (VectorCompare(a, b)) return CM_VitaPointInSolid(a);
    traceWork_t tw = {0};
    tw.trace.fraction = 1.f;
    tw.isPoint = qtrue;
    VectorCopy(a, tw.start);
    VectorCopy(b, tw.end);
    return CM_LightTree(&tw, 0, 0.f, 1.f, a, b, noCurves, 1) > 0;
}

static void CM_SunBrush(traceWork_t *tw, const cbrush_t *b) {
    float enterFrac = -1.f, leaveFrac = 1.f;
    int startout = 0, getout = 0;
    const cbrushside_t *leadside = NULL;
    for (int i = 0; i < b->numsides; ++i) {
        const cbrushside_t *side = b->sides + i;
        const cplane_t *plane = side->plane;
        float d1 = DotProduct(tw->start, plane->normal) - plane->dist;
        float d2 = DotProduct(tw->end, plane->normal) - plane->dist;
        if (d2 > 0.f) getout = 1;
        if (d1 > 0.f) startout = 1;
        if (d1 > 0.f && (d2 >= SURFACE_CLIP_EPSILON || d2 >= d1)) return;
        if (d1 <= 0.f && d2 <= 0.f) continue;
        if (d1 > d2) {
            float f = (d1 - SURFACE_CLIP_EPSILON) / (d1 - d2);
            if (f < 0.f) f = 0.f;
            if (f > enterFrac) {
                enterFrac = f;
                leadside = side;
            }
        } else {
            float f = (d1 + SURFACE_CLIP_EPSILON) / (d1 - d2);
            if (f > 1.f) f = 1.f;
            if (f < leaveFrac) leaveFrac = f;
        }
    }
    if (!startout) {
        tw->trace.startsolid = qtrue;
        if (!getout) {
            tw->trace.allsolid = qtrue;
            tw->trace.fraction = 0.f;
            tw->trace.surfaceFlags = 0;
        }
        return;
    }
    if (enterFrac < leaveFrac && enterFrac > -1.f && enterFrac < tw->trace.fraction) {
        if (enterFrac < 0.f) enterFrac = 0.f;
        tw->trace.fraction = enterFrac;
        tw->trace.surfaceFlags = leadside->surfaceFlags;
    }
}

static void CM_SunLeaf(traceWork_t *tw, const cLeaf_t *l, int noCurves) {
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
            if (miss) continue;
        }
        CM_SunBrush(tw, b);
        if (!tw->trace.fraction) return;
    }
    if (!noCurves) {
        for (int k = 0; k < l->numLeafSurfaces; ++k) {
            const cPatch_t *p = cm.surfaces[cm.leafsurfaces[l->firstLeafSurface + k]];
            if (!p || !(p->contents & CONTENTS_SOLID)) continue;
            float oldFrac = tw->trace.fraction;
            CM_VitaPatchBlocksLight(tw, p->pc);
            if (tw->trace.fraction < oldFrac) {
                tw->trace.surfaceFlags = p->surfaceFlags;
            }
        }
    }
}

static void CM_SunTree(traceWork_t *tw, int node, float f1, float f2, const vec3_t a, const vec3_t b, int noCurves) {
    vec3_t nearEnd, farStart;
    while (node >= 0) {
        if (tw->trace.fraction <= f1) return;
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
        CM_SunTree(tw, n->children[side], f1, mid, a, nearEnd, noCurves);
        f1 += (f2 - f1) * enter;
        if (tw->trace.fraction <= f1) return;
        for (int i = 0; i < 3; ++i) farStart[i] = a[i] + enter * (b[i] - a[i]);
        a = farStart;
        node = n->children[side ^ 1];
    }
    CM_SunLeaf(tw, cm.leafs + (-1 - node), noCurves);
}

// Read-only sun sky visibility for SMP backend; returns (surfaceFlags & SURF_SKY) != 0.
int CM_VitaReadSunSky(const vec3_t a, const vec3_t b, int noCurves) {
    if (!cm.numNodes || VectorCompare(a, b)) return 0;
    traceWork_t tw = {0};
    tw.trace.fraction = 1.f;
    tw.contents = CONTENTS_SOLID;
    tw.isPoint = qtrue;
    for (int i = 0; i < 3; ++i) {
        tw.start[i] = a[i];
        tw.end[i] = b[i];
        tw.bounds[0][i] = a[i] < b[i] ? a[i] : b[i];
        tw.bounds[1][i] = a[i] < b[i] ? b[i] : a[i];
    }
    CM_SunTree(&tw, 0, 0.f, 1.f, a, b, noCurves);
    return (tw.trace.surfaceFlags & SURF_SKY) != 0;
}
