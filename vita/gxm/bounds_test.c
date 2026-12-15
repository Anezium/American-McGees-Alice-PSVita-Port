// SPDX-License-Identifier: GPL-2.0-only
// Host regression for the extreme corners used by Vita frustum rejection.
#include "../../src/renderer/tr_vita_bounds.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static uint32_t state = 0x57675032;

static float value(void) {
    state = state * 1664525u + 1013904223u;
    return (int32_t)state / 131072.0f;
}

int main(void) {
    for (unsigned n = 0; n < 200000; ++n) {
        float b[2][3], f[3], origin[3], offset[3], p[2][3];
        for (int j = 0; j < 3; ++j) {
            origin[j] = value();
            offset[j] = value();
            b[0][j] = value();
            b[1][j] = b[0][j] + ((n & (1 << j)) ? value() * value() / 65536.f : 0);
            if (b[0][j] > b[1][j]) {
                float t = b[0][j];
                b[0][j] = b[1][j];
                b[1][j] = t;
            }
            f[j] = n % 7 == (unsigned)j ? 0 : value() / 16384.0f;
            for (int k = 0; k < 2; ++k)
                p[k][j] = (origin[j] + offset[j]) + b[k][j];
        }
        float lo = 0, hi = 0;
        for (int i = 0; i < 8; ++i) {
            float t[3];
            for (int j = 0; j < 3; ++j) {
                t[j] = origin[j] + offset[j];
                for (int k = 0; k < 3; ++k)
                    t[j] += (float)(k == j) * b[(i >> k) & 1][k];
            }
            float d = t[0]*f[0] + t[1]*f[1] + t[2]*f[2];
            if (!i || d < lo) lo = d;
            if (!i || d > hi) hi = d;
        }
        assert(R_BoxDot(p, f, 0) == lo);
        assert(R_BoxDot(p, f, 1) == hi);
    }
    puts("PASS: 200000 boxes vs eight translated corners");
    return 0;
}
