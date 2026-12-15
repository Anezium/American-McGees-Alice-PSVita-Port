// SPDX-License-Identifier: GPL-2.0-only
// Linux host exercise of the same hand-off as the device. Only the SDK
// semaphore and thread entry points and actual draw call are replaced.
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "../thread_test.h"

typedef struct { unsigned seq, payload[55]; } Packet;
static unsigned seen, fault;
static int issue(const Packet *p, const Packet *previous) {
    if (previous) assert(previous + 1 == p && previous->seq + 1 == p->seq);
    assert(p->seq == ++seen);
    for (unsigned i = 0; i < 55; ++i) assert(p->payload[i] == (seen ^ (i * 193u)));
    if (!(seen % 101)) sched_yield();
    return seen == fault ? -9 : 0;
}
#define TRY(call) do { int rc = (call); if (rc < 0) return rc; } while (0)
#include "submit.h"

static int scene(unsigned draws) {
    seen = 0;
    for (unsigned i = 1; i <= draws; ++i) {
        if (queue.count == DRAW_CHUNK) TRY(draw_flush(0));
        Packet *p = &queue.chunks[queue.producing].packets[queue.count++];
        p->seq = i;
        for (unsigned j = 0; j < 55; ++j) p->payload[j] = i ^ (j * 193u);
        if (!(i % 313)) sched_yield();
    }
    return draw_flush(1);
}
int main(void) {
    for (fail_at = 1; fail_at <= 4; ++fail_at) {
        draw_start();
        assert(queue.thread < 0 && !allocated);
    }
    fail_at = 0;
    unsigned long total = 0;
    for (int cycle = 0; cycle < 3; ++cycle) {
        draw_start();
        assert(queue.thread >= 0);
        for (unsigned n = 0; n <= 2 * DRAW_CHUNK * DRAW_CHUNKS + 1; ++n) {
            assert(scene(n) == 0 && seen == n);
            assert(!queue.producing && !queue.count);
            total += n;
        }
        for (fault = 1; fault <= DRAW_CHUNK * DRAW_CHUNKS; ++fault)
            assert(scene(DRAW_CHUNK * DRAW_CHUNKS + 3) == -9 && seen == fault);
        fault = 0;
        assert(scene(56) == 0 && seen == 56);
        draw_stop();
        assert(!allocated && queue.thread < 0);
    }
    printf("Dispatch ordered for %lu packets. Startup, faults, wrap and restart passed.\n", total);
}
