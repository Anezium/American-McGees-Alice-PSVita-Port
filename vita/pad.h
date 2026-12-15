// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <math.h>

// CL_JoystickMove multiplies the movement axes by 256/32768. Its two look
// axes use the full signed range. Keep a circular gate in both cases.
static inline float vita_stick(unsigned char x, unsigned char y, int full, int out[2]) {
    float dx = (int)x - 128, dy = (int)y - 128;
    float radius = sqrtf(dx * dx + dy * dy);
    if (radius <= 24) {
        out[0] = out[1] = 0;
        return 0;
    }
    float amount = radius >= 127 ? 1 : (radius - 24) / 103;
    float scale = amount * full / radius;
    out[0] = (int)roundf(dx * scale);
    out[1] = (int)roundf(dy * scale);
    return amount;
}
