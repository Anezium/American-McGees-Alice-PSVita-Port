// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// Each level in a linear GXM texture has an eight-texel row alignment.
// The PC renderer generates the colors. Keep the original base for movies,
// menus, arbitrary extents, and whenever a full chain cannot be reserved.
static inline unsigned mip_pitch(unsigned w) { return (w + 7u) & ~7u; }
static inline unsigned mip_size(unsigned w, unsigned h) { return mip_pitch(w) * h * 4; }

static inline unsigned mip_levels(unsigned w, unsigned h) {
    if (!w || !h || ((w & (w-1)) | (h & (h-1)))) return 1;
    unsigned n = 1;
    while (w > 1 && h > 1) {
        w >>= 1;
        h >>= 1;
        ++n;
    }
    return n;
}

static inline unsigned mip_bytes(unsigned w, unsigned h, unsigned levels) {
    unsigned total = 0;
    for (unsigned i = 0; i < levels; ++i)
        total += mip_size(w >> i, h >> i);
    return total;
}
