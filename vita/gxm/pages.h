// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stdint.h>
#include <string.h>

enum { PAGE_FREE, PAGE_LIVE, PAGE_RETIRED };
enum { PAGE_BYTES = 4096, LARGE_PAGES = (512 * 1024) / PAGE_BYTES };

// Keep large map atlases at the other end from small, long-lived textures.
// Neither live nor GPU-retired pages may be moved by an allocation.
static inline int take_pages(uint8_t *pages, unsigned width, unsigned count) {
    if (!count || count > width) return -1;
    unsigned run = 0;
    const int reverse = count >= LARGE_PAGES;
    for (unsigned i = 0; i < width; ++i) {
        unsigned pos = reverse ? width - 1 - i : i;
        run = pages[pos] == PAGE_FREE ? run + 1 : 0;
        if (run != count) continue;
        unsigned first = reverse ? pos : pos + 1 - count;
        memset(pages + first, PAGE_LIVE, count);
        return (int)first;
    }
    return -1;
}

static inline int take_banked_pages(uint8_t *pages, unsigned width, unsigned overflow, unsigned count) {
    int start = take_pages(pages, width, count);
    if (start >= 0 || !overflow) return start;
    start = take_pages(pages + width, overflow, count);
    return start < 0 ? -1 : (int)width + start;
}

// Brand-new texture uploads allocate only PAGE_FREE pages that cannot be
// referenced by an in-flight GPU scene, so they do not need a finish fence
// unless retired pages are waiting to be reclaimed or an existing slot is
// being replaced. Likewise, uploading mip levels for an undrawn texture
// (last_use == 0) never collides with the GPU.
static inline int texture_upload_needs_drain(unsigned capacity, unsigned retired) {
    return capacity != 0 || retired != 0;
}

static inline int texture_mip_needs_drain(unsigned last_use) {
    return last_use != 0;
}
