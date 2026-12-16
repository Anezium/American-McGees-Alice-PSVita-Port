// SPDX-License-Identifier: GPL-2.0-only
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "scissor2d.h"

typedef struct { float x0, y0, x1, y1, u0, v0, u1, v1; } Quad;

static int clip(const VitaScissor2D *s, Quad *q) {
    return vita_scissor2d_clip_quad(s, &q->x0, &q->y0, &q->x1, &q->y1,
                                    &q->u0, &q->v0, &q->u1, &q->v1);
}

int main(void) {
    VitaScissor2D s;
    vita_scissor2d_set_window(&s, 10, 20, 200, 100, 0, 100, 50, 0);
    assert(s.active && !s.empty && s.minY == 0 && s.maxY == 50);
    vita_scissor2d_set_rect(&s, 0, 40, 170, 100);
    assert(s.minX == 0 && s.maxX == 80 && s.minY == 0 && s.maxY == 40);
    Quad q = { 0,-16,16,0, 0,0,1,1 };
    assert(!clip(&s, &q));
    q = (Quad){ 0,-8,16,8, 0,.25f,1,.5f };
    assert(clip(&s, &q) && q.y0 == 0 && q.v0 == .375f && q.v1 == .5f);
    q = (Quad){ 4,4,20,20, 0,0,1,1 };
    assert(clip(&s, &q) && q.x0 == 4 && q.y0 == 4 && q.x1 == 20 && q.y1 == 20);
    assert(q.u0 == 0 && q.v0 == 0 && q.u1 == 1 && q.v1 == 1);
    q = (Quad){ -8,32,8,48, 0,0,1,1 };
    assert(clip(&s, &q) && q.x0 == 0 && q.u0 == .5f && q.y1 == 40 && q.v1 == .5f);
    q = (Quad){ 72,0,88,16, 0,0,1,1 };
    assert(clip(&s, &q) && q.x1 == 80 && q.u1 == .5f);
    vita_scissor2d_set_window(&s, 10, 20, 200, 100, 100, 0, 0, 50);
    vita_scissor2d_set_rect(&s, 50, 40, 160, 80);
    assert(s.minX == 0 && s.maxX == 80 && s.minY == 10 && s.maxY == 50);
    q = (Quad){ 90,70,-10,-10, 0,0,1,1 };
    assert(clip(&s, &q) && q.x0 == 80 && q.x1 == 0 && q.y0 == 50 && q.y1 == 10);
    assert(fabsf(q.u0 - .1f) < 1e-6f && fabsf(q.u1 - .9f) < 1e-6f);
    assert(q.v0 == .25f && q.v1 == .75f);
    q.x1 = q.x0;
    assert(!clip(&s, &q));
    q = (Quad){ 0,10,16,26, 0,0,1,1 };
    vita_scissor2d_set_rect(&s, 10, 20, 0, 80);
    assert(s.empty && !clip(&s, &q));
    vita_scissor2d_set_rect(&s, 210, 20, 20, 80);
    assert(s.empty && !clip(&s, &q));
    vita_scissor2d_set_rect(&s, 10, 20, 200, 100);
    assert(!s.empty && clip(&s, &q));
    vita_scissor2d_set_window(&s, 0, 0, 0, 1, 0, 1, 0, 1);
    assert(s.empty && !clip(&s, &q));
    vita_scissor2d_reset(&s);
    assert(!s.active && !s.empty && clip(&s, &q));
    puts("[PASS] scissor2d");
    return 0;
}
