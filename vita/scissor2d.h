// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stdint.h>

typedef struct {
    int vx, vy, vw, vh;
    float left, right, bottom, top;
    int active, empty;
    float minX, maxX, minY, maxY;
} VitaScissor2D;

static inline void vita_scissor2d_reset(VitaScissor2D *s) {
    s->active = s->empty = 0;
}

static inline void vita_scissor2d_bounds(VitaScissor2D *s, float l, float r, float b, float t) {
    s->minX = l < r ? l : r;
    s->maxX = l < r ? r : l;
    s->minY = b < t ? b : t;
    s->maxY = b < t ? t : b;
}

static inline void vita_scissor2d_set_window(VitaScissor2D *s, int vx, int vy, int vw, int vh,
                                              float left, float right, float bottom, float top) {
    s->vx = vx;
    s->vy = vy;
    s->vw = vw;
    s->vh = vh;
    s->left = left;
    s->right = right;
    s->bottom = bottom;
    s->top = top;
    s->active = 1;
    s->empty = vw <= 0 || vh <= 0;
    vita_scissor2d_bounds(s, left, right, bottom, top);
}

static inline void vita_scissor2d_set_rect(VitaScissor2D *s, int sx, int sy, int sw, int sh) {
    if (!s->active) return;
    // Intersect in viewport-relative GL pixels before applying the ortho axis directions.
    int64_t x0 = (int64_t)sx - s->vx, y0 = (int64_t)sy - s->vy;
    int64_t x1 = x0 + sw, y1 = y0 + sh;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > s->vw) x1 = s->vw;
    if (y1 > s->vh) y1 = s->vh;
    s->active = 1;
    s->empty = x1 <= x0 || y1 <= y0;
    if (s->empty) return;
    vita_scissor2d_bounds(s,
        s->left + (float)x0 / s->vw * (s->right - s->left),
        s->left + (float)x1 / s->vw * (s->right - s->left),
        s->bottom + (float)y0 / s->vh * (s->top - s->bottom),
        s->bottom + (float)y1 / s->vh * (s->top - s->bottom));
}

static inline int vita_scissor2d_axis(float lo, float hi, float *a, float *b, float *u, float *v) {
    if (*a > *b) {
        float *p = a; a = b; b = p;
        p = u; u = v; v = p;
    }
    if (*a == *b || *b <= lo || *a >= hi || hi <= lo) return 0;
    if (*a >= lo && *b <= hi) return 1;
    const float start = *a, span = *b - start, uv = *u, delta = *v - uv;
    if (*a < lo) {
        *u = uv + (lo - start) / span * delta;
        *a = lo;
    }
    if (*b > hi) {
        *v = uv + (hi - start) / span * delta;
        *b = hi;
    }
    return 1;
}

static inline int vita_scissor2d_clip_quad(const VitaScissor2D *s, float *x0, float *y0,
                                          float *x1, float *y1, float *u0, float *v0,
                                          float *u1, float *v1) {
    if (s->empty) return 0;
    if (!s->active) return 1;
    return vita_scissor2d_axis(s->minX, s->maxX, x0, x1, u0, u1) &&
           vita_scissor2d_axis(s->minY, s->maxY, y0, y1, v0, v1);
}
