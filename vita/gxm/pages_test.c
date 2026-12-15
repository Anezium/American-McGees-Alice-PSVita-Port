// SPDX-License-Identifier: GPL-2.0-only
#include "pages.h"
#include <assert.h>
#include <stdio.h>

enum { MAIN = 713, SPARE = 241, TOTAL = MAIN + SPARE };
static uint8_t reference[TOTAL], actual[TOTAL];
static unsigned seed = 41;
static unsigned next(void) {
    seed = seed * 1664525u + 1013904223u;
    return seed >> 8;
}

static int expected(unsigned start, unsigned width, unsigned count) {
    if (!count || count > width) return -1;
    for (unsigned i = 0; i <= width - count; ++i) {
        unsigned begin = start + (count < LARGE_PAGES ? i : width - count - i);
        unsigned j = 0;
        while (j < count && !reference[begin + j]) ++j;
        if (j == count) return (int)begin;
    }
    return -1;
}

int main(void) {
    unsigned spill = 0, failed = 0;
    // The free tail of one block is not adjacent to the next block.
    actual[MAIN - 12] = PAGE_RETIRED;
    actual[MAIN + 11] = PAGE_LIVE;
    assert(take_banked_pages(actual + MAIN - 12, 12, 12, 12) == -1);
    for (unsigned trial = 0; trial < 40000; ++trial) {
        unsigned extra = trial % 3 ? SPARE : 0;
        unsigned count = trial % 241;
        memset(actual, 0, sizeof(actual));
        for (unsigned j = 0; j < trial % 10; ++j) {
            unsigned start = next() % TOTAL;
            unsigned kind = 1 + next() % 2;
            memset(actual + start, kind, next() % (TOTAL - start));
        }
        memcpy(reference, actual, sizeof(actual));
        int want = expected(0, MAIN, count);
        if (want < 0) want = expected(MAIN, extra, count);
        int got = take_banked_pages(actual, MAIN, extra, count);
        assert(want == got);
        if (want >= 0) memset(reference + want, PAGE_LIVE, count);
        assert(!memcmp(reference, actual, TOTAL));
        spill += got >= MAIN;
        failed += got < 0;
    }
    assert(spill && failed);
    printf("Texture allocation: 40000 layouts, %u overflow, %u refused\n", spill, failed);
}
