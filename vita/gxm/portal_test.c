// SPDX-License-Identifier: GPL-2.0-only
#include "portal.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdint.h>

static uint32_t seed = 0x9cad411b;
static uint32_t sample(void) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

static double area(const PortalVertex *p, const PortalVertex *q, const PortalVertex *r) {
    return ((double)q->xyz[0]-p->xyz[0])*((double)r->xyz[1]-p->xyz[1]) -
           ((double)q->xyz[1]-p->xyz[1])*((double)r->xyz[0]-p->xyz[0]);
}

static void test_flip(void) {
    double plane[4] = {0.5,-1,2,-300}, eye[4], local[4];
    // T(140,90,600) followed by the engine's flip matrix.
    float model[16] = {0,0,-1,0, -1,0,0,0, 0,1,0,0, -90,600,-140,1};
    portal_eye(eye, plane);
    portal_local(local, eye, model);
    float pos[3] = {400,200,-100};
    assert(portal_side(local, (const uint8_t *)pos) == .5*(400+140)-(200+90)+2.*(-100+600)-300.);
    model[13] = -600;
    portal_local(local,eye,model);
    assert(portal_side(local, (const uint8_t *)pos) < 0);
}

static void test_cases(void) {
    const PortalVertex in[3] = {
        {{0,0,0},{1,0,0,1},{{0,1},{0,1}}},
        {{1,0,0},{0,1,0,0},{{1,0},{4,5}}},
        {{0,1,0},{0,0,1,1},{{0,1},{2,3}}}
    };
    PortalVertex out[4];
    for (int a=-1; a<=1; ++a) for (int b=-1; b<=1; ++b) for (int c=-1; c<=1; ++c) {
        double d[3] = {a,b,c};
        int positive=(a>0)+(b>0)+(c>0), negative=(a<0)+(b<0)+(c<0);
        unsigned expected = !negative ? 3 : !positive ? 0 : positive==2 ? 4 : 3;
        assert(portal_polygon(out,in,d)==expected);
        if (!negative) assert(!memcmp(out,in,sizeof(in)));
    }
    const double cut[3] = {-1,3,3};
    assert(portal_polygon(out, in, cut)==4);
    // The visible part of a crossing triangle is a quad, never a hole.
    assert(area(out,out+1,out+2)+area(out,out+2,out+3)==.9375);
    assert(out[1].rgba[3]==.75f && out[1].uv[1][0]==1.f && out[1].uv[1][1]==2.f);
    assert(out[1].rgba[3]*255 != roundf(out[1].rgba[3]*255));
}

int main(void) {
    test_flip();
    test_cases();
    unsigned tri=0,quad=0,empty=0;
    for (unsigned i=0;i<100000;++i) {
        // Barycentric coordinates in the unit reference triangle. A
        // linear attribute must interpolate to the same value after clipping.
        PortalVertex p[3]={0},q[4],r[4];
        p[1].xyz[0]=1; p[2].xyz[1]=1;
        double d[3], reversed[3];
        int positive=0;
        for (unsigned j=0;j<3;++j) {
            double sign = sample()&1 ? 1 : -1;
            d[j]=sign*(1+(sample()&0xffff));
            positive+=sign>0;
            p[j].rgba[3]=.25f*p[j].xyz[0]+.5f*p[j].xyz[1];
            p[j].uv[1][0]=4*p[j].xyz[0]+8*p[j].xyz[1];
        }
        PortalVertex reverse[3]={p[2],p[1],p[0]};
        for (unsigned j=0;j<3;++j) reversed[j]=d[2-j];
        unsigned n=portal_polygon(q,p,d);
        assert(n==portal_polygon(r,reverse,reversed));
        assert(n==(positive==2 ? 4 : positive ? 3 : 0));
        if (!n) {++empty; continue;}
        if (n==3) ++tri; else ++quad;
        double a=0;
        for (unsigned j=0;j<n;++j) {
            unsigned k=0;
            while (k<n && memcmp(r+k,q+j,sizeof(*r)))++k;
            assert(k<n);
            double x=q[j].xyz[0], y=q[j].xyz[1], z=1-x-y;
            assert(fabs(q[j].rgba[3]-.25*x-.5*y)<1e-7);
            assert(fabs(q[j].uv[1][0]-4*x-8*y)<1e-6);
            assert(d[0]*z+d[1]*x+d[2]*y>-0.01);
            if (j>=2) {
                double piece=area(q,q+j-1,q+j);
                assert(piece>0);
                a+=piece;
            }
        }
        // Independent area by similarity at the unique unlike corner.
        double expected=1.;
        if (positive!=3) {
            unsigned odd=0;
            while (odd<3 && (d[odd]>0)!=(positive==1)) ++odd;
            assert(odd<3);
            double fraction=1;
            for (unsigned j=0;j<3;++j) if (j!=odd) fraction *= d[odd]/(d[odd]-d[j]);
            expected=positive==1 ? fraction : 1.-fraction;
        }
        assert(fabs(a-expected)<1e-7);
    }
    printf("portal polygons OK cases=27 random=100000 triangles=%u quads=%u empty=%u\n",tri,quad,empty);
    return 0;
}
