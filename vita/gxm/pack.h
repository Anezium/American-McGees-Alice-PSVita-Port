// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "device.h"
#include <arm_neon.h>
#include <stddef.h>
#include <string.h>

_Static_assert(sizeof(Vertex) == 32 && offsetof(Vertex, rgba) == 12 &&
               offsetof(Vertex, uv) == 16, "GXM packed vertex layout");

// DrawElements validates the maximum before reserving any GPU memory.
static inline uint32_t highest_index(const uint32_t *p, unsigned n) {
    uint32x4_t largest = vdupq_n_u32(0);
    for (; n >= 4; n -= 4, p += 4) largest = vmaxq_u32(largest, vld1q_u32(p));
    uint32x2_t pair = vmax_u32(vget_low_u32(largest), vget_high_u32(largest));
    uint32_t hi = vget_lane_u32(vpmax_u32(pair, pair), 0);
    for (; n; --n, ++p) if (*p > hi) hi = *p;
    return hi;
}

static inline void stream_indices(uint16_t *out, const uint32_t *p, unsigned n) {
    for (; n >= 8; n -= 8, p += 8, out += 8) {
        uint16x4_t lo = vmovn_u32(vld1q_u32(p));
        uint16x4_t hi = vmovn_u32(vld1q_u32(p + 4));
        vst1q_u16(out, vcombine_u16(lo, hi));
    }
    for (; n; --n) *out++ = *p++;
}

// Each attribute can be a constant (stride zero). Copy bits, including the
// unused fourth word only for positions in the engine's padded tess array.
// The two consecutive stores are important for uncached GPU memory.
static inline void stream_vertices(Vertex *out, unsigned n, const uint8_t *pos,
                                   unsigned pitch, int padded, const uint8_t *color,
                                   unsigned cs, const uint8_t *uv, unsigned us,
                                   const uint8_t *light, unsigned ls) {
    for (unsigned i = 0; i < n; ++i) {
        uint8x16_t xyz;
        if (padded) {
            xyz = vld1q_u8(pos + i * pitch);
        } else {
            uint32_t z;
            memcpy(&z, pos + i * pitch + 8, sizeof(z));
            xyz = vcombine_u8(vld1_u8(pos + i * pitch), vreinterpret_u8_u32(vdup_n_u32(z)));
        }
        uint32_t rgba;
        memcpy(&rgba, color + i * cs, sizeof(rgba));
        uint32x4_t head = vsetq_lane_u32(rgba, vreinterpretq_u32_u8(xyz), 3);
        uint8x16_t tail = vcombine_u8(vld1_u8(uv + i * us), vld1_u8(light + i * ls));
        vst1q_u8((uint8_t *)&out[i], vreinterpretq_u8_u32(head));
        vst1q_u8((uint8_t *)&out[i] + 16, tail);
    }
}
