// SPDX-License-Identifier: GPL-2.0-only
#include "../src/fgame/vita_angle_pair.h"
#include <assert.h>
#include <stdio.h>

static void check(float a) {
    float s, c;
    float sine = (float)sin((double)a);
    float cosine = (float)cos((double)a);
    VitaAnglePair(a, &s, &c);
    assert(!memcmp(&s, &sine, sizeof(s)));
    assert(!memcmp(&c, &cosine, sizeof(c)));
}

int main(void) {
    uint32_t state = 0x1597352u;
    for (unsigned i = 0; i < 65536; ++i) {
        float rad = (float)(i * (360.0 / 65536) * (3.14159265358979323846 * 2 / 360));
        check(rad);
        check(rad);
        check(0.0f);
        check(-0.0f);
        state = state * 1664525u + 1013904223u;
        check((float)(int32_t)state / 32768.0f);
        check(-rad);
        check(rad);
    }
    puts("PASS: 458752 angle pairs including signed zero and cache replacement");
    return 0;
}
