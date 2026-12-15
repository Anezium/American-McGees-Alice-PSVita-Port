// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "device.h"
#include <string.h>

// The existing Cg programs consume floating-point colour. Use a float
// input layout for cut geometry so the intersections keep their
// interpolated colour and alpha until rasterization.
typedef struct {
    float xyz[3], rgba[4], uv[2][2];
} PortalVertex;

// The only user clip plane in this renderer is installed by
// RB_BeginDrawingView with the orthogonal s_flipMatrix loaded. Its
// inverse transpose maps (forward,left,up) to (-left,up,-forward).
static inline void portal_eye(double eye[4], const double eq[4]) {
    eye[0] = -eq[1];
    eye[1] = eq[2];
    eye[2] = -eq[0];
    eye[3] = eq[3];
}

// Express the fixed eye-space plane in the space of the active surface.
// Recompute after a matrix change, including moving bmodels and actors.
static inline void portal_local(double p[4], const double eye[4], const float m[16]) {
    for (unsigned j = 0; j < 4; ++j, m += 4)
        p[j] = m[0]*eye[0] + m[1]*eye[1] + m[2]*eye[2] + m[3]*eye[3];
}

static inline double portal_side(const double p[4], const uint8_t *position) {
    float x[3];
    memcpy(x, position, sizeof(x));
    return x[0]*p[0] + x[1]*p[1] + x[2]*p[2] + p[3];
}

static inline float portal_lerp(float a, float b, double t) {
    return (float)((double)a + ((double)b - a) * t);
}

// Always start at the inside endpoint. Adjacent triangles then generate
// identical cut positions even if their edge order is reversed.
static inline void portal_cross(PortalVertex *out,
        const PortalVertex *a, const PortalVertex *b, double da, double db) {
    double t = da / (da - db);
    for (unsigned j = 0; j < 3; ++j)
        out->xyz[j] = portal_lerp(a->xyz[j], b->xyz[j], t);
    for (unsigned j = 0; j < 4; ++j)
        out->rgba[j] = portal_lerp(a->rgba[j], b->rgba[j], t);
    for (unsigned i = 0; i < 2; ++i)
        for (unsigned j = 0; j < 2; ++j)
            out->uv[i][j] = portal_lerp(a->uv[i][j], b->uv[i][j], t);
}

// One half-space clips a triangle to zero, three or four vertices. An
// endpoint on the plane belongs to the inside and must be emitted once.
static inline unsigned portal_polygon(PortalVertex out[4],
        const PortalVertex in[3], const double side[3]) {
    unsigned n = 0;
    for (unsigned i = 0, j = 2; i < 3; j = i++) {
        if (side[i] > 0 && side[j] < 0)
            portal_cross(out+n++, in+i, in+j, side[i], side[j]);
        if (side[i] < 0 && side[j] > 0)
            portal_cross(out+n++, in+j, in+i, side[j], side[i]);
        if (side[i] >= 0) out[n++] = in[i];
    }
    return n >= 3 ? n : 0;
}
