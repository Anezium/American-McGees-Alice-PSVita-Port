// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// One producer builds immutable draws. A single consumer calls issue()
// in that exact order. It never consults the mutable texture table or
// engine globals. Both parties meet before EndScene, even on draw error.
// The display queue and the number of frames in flight are unchanged.
// Amortize the semaphore hand-off without adding frames in flight.
// The consumer still drains at 768 packets or the end of the scene.
enum { DRAW_CHUNK = 48, DRAW_CHUNKS = 16, DRAW_END = 256, DRAW_STOP = 512 };
_Static_assert(DRAW_CHUNK < DRAW_END, "Chunk count must fit below the fence bit");
typedef struct {
    atomic_uint flags;
    Packet packets[DRAW_CHUNK];
} DrawChunk;

static struct {
    DrawChunk chunks[DRAW_CHUNKS];
    unsigned producing, count;
    SceUID work, done, thread;
    atomic_int result;
#ifdef ALICE_DEVICE_TEST
    unsigned join_us, submitted;
#endif
} queue = { .thread = -1, .work = -1, .done = -1 };

static int draw_loop(SceSize size, void *arg) {
    (void)size;
    (void)arg;
    unsigned next = 0;
    int result = 0;
    for (;;) {
        if (sceKernelWaitSema(queue.work, 1, NULL) < 0) return -1;
        DrawChunk *chunk = &queue.chunks[next++];
        unsigned flags = atomic_load_explicit(&chunk->flags, memory_order_acquire);
        if (flags & DRAW_STOP) return 0;
        for (unsigned i = 0; i < (flags & 255) && !result; ++i)
            result = issue(&chunk->packets[i], i ? &chunk->packets[i-1] : NULL);
        if (flags & DRAW_END) {
            next = 0;
            atomic_store_explicit(&queue.result, result, memory_order_release);
            result = 0;
            if (sceKernelSignalSema(queue.done, 1) < 0) return -1;
        }
    }
}

static void draw_free(void) {
    if (queue.thread >= 0) sceKernelDeleteThread(queue.thread);
    if (queue.work >= 0) sceKernelDeleteSema(queue.work);
    if (queue.done >= 0) sceKernelDeleteSema(queue.done);
    queue.work = queue.done = queue.thread = -1;
}

static void draw_start(void) {
    // Lack of a thread or semaphores is recoverable. Keep using the exact
    // same packets and immediate issuer on the engine thread in that case.
#ifndef ALICE_GXM_SERIAL
    queue.work = sceKernelCreateSema("AliceSubmit", 0, 0, DRAW_CHUNKS, NULL);
    queue.done = sceKernelCreateSema("AliceDrained", 0, 0, 1, NULL);
    if (queue.work >= 0 && queue.done >= 0) {
#ifdef SCE_KERNEL_CPU_MASK_USER_2
        int affinity = SCE_KERNEL_CPU_MASK_USER_2;
#else
        int affinity = 0;
#endif
        queue.thread = sceKernelCreateThread("AliceGxm", draw_loop, 0x10000104, 131072, 0, affinity, NULL);
    }
    if (queue.thread < 0 || sceKernelStartThread(queue.thread, 0, NULL) < 0) draw_free();
#endif
}

static int draw_flush(int fence) {
    if (!queue.count) return 0;
    // Small lists are cheaper to submit locally. No worker task has been
    // published for this list and no context call can overlap.
    DrawChunk *chunk = &queue.chunks[queue.producing];
    if (fence && !queue.producing) {
        unsigned n = queue.count;
        queue.count = 0;
        for (unsigned i = 0; i < n; ++i)
            TRY(issue(&chunk->packets[i], i ? &chunk->packets[i-1] : NULL));
        return 0;
    }
    if (queue.producing + 1 == DRAW_CHUNKS) fence = 1;
    atomic_store_explicit(&chunk->flags, queue.count | (fence ? DRAW_END : 0), memory_order_release);
    TRY(sceKernelSignalSema(queue.work, 1));
#ifdef ALICE_DEVICE_TEST
    queue.submitted += queue.count;
#endif
    ++queue.producing;
    queue.count = 0;
    if (fence) {
#ifdef ALICE_DEVICE_TEST
        unsigned before = sceKernelGetProcessTimeLow();
#endif
        unsigned timeout = 5000000;
        TRY(sceKernelWaitSema(queue.done, 1, &timeout));
        queue.producing = 0;
#ifdef ALICE_DEVICE_TEST
        queue.join_us += sceKernelGetProcessTimeLow() - before;
#endif
        return atomic_load_explicit(&queue.result, memory_order_acquire);
    }
    return 0;
}

static void draw_stop(void) {
    if (queue.thread < 0) return;
    draw_flush(1);
    atomic_store_explicit(&queue.chunks[0].flags, DRAW_STOP, memory_order_release);
    sceKernelSignalSema(queue.work, 1);
    sceKernelWaitThreadEnd(queue.thread, NULL, NULL);
    draw_free();
}
