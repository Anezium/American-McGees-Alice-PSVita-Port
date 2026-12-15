// SPDX-License-Identifier: GPL-2.0-only
#include "mip.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    unsigned chains = 0;
    for (unsigned w = 1; w <= 4096; w *= 2) {
        for (unsigned h = 1; h <= 4096; h *= 2) {
            unsigned levels = mip_levels(w, h);
            unsigned offset = 0, x = w, y = h;
            for (unsigned i = 0; i < levels; ++i) {
                assert(mip_bytes(w, h, i) == offset);
                assert(offset % 32 == 0 && x && y);
                assert(mip_pitch(x) == (x < 8 ? 8 : x));
                offset += (x < 8 ? 8 : x) * y * 4;
                x /= 2;
                y /= 2;
            }
            assert((!x || !y) && mip_bytes(w, h, levels) == offset);
            ++chains;
        }
    }
    assert(mip_levels(960,544) == 1 && mip_levels(257,128) == 1);
    assert(mip_size(257,23) == 264 * 23 * 4);
    printf("PASS: %u power-of-two mip chains and arbitrary-size base textures\n", chains);
    return 0;
}
