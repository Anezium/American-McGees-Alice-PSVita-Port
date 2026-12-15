// SPDX-License-Identifier: GPL-2.0-only
#include "../src/fgame/vita_angle_pair.h"
#include <assert.h>
#include <stdio.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include "../src/cgame/vita_sprite_scale.h"

static void check(float a) {
    float s, c;
    float sine = (float)sin((double)a);
    float cosine = (float)cos((double)a);
    VitaAnglePair(a, &s, &c);
    assert(!memcmp(&s, &sine, sizeof(s)));
    assert(!memcmp(&c, &cosine, sizeof(c)));
}

static void check_scale(float step, float fade) {
    float rate = expf(step);
    double wave = sin(fade * M_PI);
    for (unsigned repeat = 0; repeat < 2; ++repeat) {
        float factor = VitaScaleRate(step);
        double value = VitaScaleWave(fade);
        assert(!memcmp(&rate, &factor, sizeof(rate)));
        assert(!memcmp(&wave, &value, sizeof(wave)));
    }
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
        check_scale((float)(int32_t)state / 268435456.0f, (float)i / 65535.0f);
        check_scale(0.0f, -0.0f);
        check_scale(-0.0f, 0.0f);
    }
    puts("PASS: 458752 angle pairs including signed zero and cache replacement");
    puts("PASS: 393216 sprite scale pairs including cache hits and collisions");
    return 0;
}
