// SPDX-License-Identifier: GPL-2.0-only
#include "stream.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

// Model the data owned by the GPU independently from stream_take.
enum { BLOCKS = 257, STRIDE = 16, BYTES = BLOCKS * STRIDE };
static unsigned owner[BLOCKS], seed = 0xff134100u;
static unsigned sample(void) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

int main(void) {
    StreamSpan span = {0};
    unsigned turn = UINT_MAX - 100, overlap = 0, waits = 0, retried = 0, writes = 0;
    for (unsigned frame = 0; frame < 100000; ++frame) {
        unsigned lag = sample() % 3, completed = turn - lag;
        int can_share = sample() % 4 != 0;
        StreamAccess access = stream_access(&span, turn, completed, can_share);
        if (!lag) assert(access == SPAN_READY);
        else if (lag == 1 && can_share && span.used) {
            assert(access == SPAN_SHARE);
            ++overlap;
        } else {
            assert(access == SPAN_DRAIN);
            ++waits;
        }
        stream_begin(&span, access);
        for (int i = 0; i < BLOCKS; ++i)
            if (access != SPAN_SHARE || owner[i] != frame) owner[i] = 0;
        unsigned left = sample() % (BLOCKS + 1);
        while (left) {
            unsigned offset = UINT_MAX, count = 1 + sample() % 29;
            if (count > left) count = left;
            left -= count;
            if (sample() % 17 == 0) { // texture mutation or screen read
                span.protected_bytes = 0;
                for (int i = 0; i < BLOCKS; ++i)
                    if (owner[i] == frame) owner[i] = 0;
            }
            unsigned before = span.used;
            if (!stream_take(&span, BYTES, count * STRIDE, &offset)) {
                assert(offset == UINT_MAX && before == span.used && span.protected_bytes);
                span.protected_bytes = 0;
                for (int i = 0; i < BLOCKS; ++i)
                    if (owner[i] == frame) owner[i] = 0;
                assert(stream_take(&span, BYTES, count * STRIDE, &offset));
                ++retried;
            }
            assert(offset % STRIDE == 0 && offset <= BYTES - count * STRIDE);
            for (unsigned j = offset / STRIDE; j < offset / STRIDE + count; ++j) {
                assert(!owner[j]);
                owner[j] = frame + 1;
            }
            ++writes;
        }
        unsigned sentinel = UINT_MAX;
        assert(!stream_take(&span, BYTES, UINT_MAX, &sentinel));
        assert(sentinel == UINT_MAX);
        ++turn;
    }
    assert(overlap > 20000 && waits > 30000 && retried > 3000);
    printf("Stream lifetime OK: %u overlaps, %u full fences, %u retries, %u writes\n",
           overlap, waits, retried, writes);
    return 0;
}
