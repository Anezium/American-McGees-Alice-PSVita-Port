// SPDX-License-Identifier: GPL-2.0-only
#pragma once

// Shared single worker stub for the Vita queue tests.
typedef int SceUID;
typedef unsigned SceSize;
static sem_t sem[2];
static pthread_t worker;
static int (*thread_main)(SceSize, void *);
static unsigned allocated, fail_at;
static void *launch(void *arg) {
    assert(thread_main(0, arg) == 0);
    return NULL;
}
static int sceKernelCreateSema(const char *name, int attr, int n, int max, void *opt) {
    (void)name; (void)attr; (void)max; (void)opt;
    if (fail_at && fail_at == allocated + 1) return -1;
    assert(allocated < 2 && sem_init(&sem[allocated], 0, n) == 0);
    return (int)allocated++;
}
static int sceKernelWaitSema(int id, int n, void *timeout) {
    (void)timeout;
    assert(n == 1);
    return sem_wait(&sem[id]);
}
static int sceKernelSignalSema(int id, int n) {
    assert(n == 1);
    return sem_post(&sem[id]);
}
static void sceKernelDeleteSema(int id) {
    assert(allocated && sem_destroy(&sem[id]) == 0);
    --allocated;
}
static int sceKernelCreateThread(const char *name, int (*fn)(SceSize, void *),
                                 int prio, int stack, int flags, int cpu, void *opt) {
    (void)name; (void)prio; (void)stack; (void)flags; (void)cpu; (void)opt;
    thread_main = fn;
    return fail_at == 3 ? -1 : 7;
}
static int sceKernelStartThread(int id, int size, void *data) {
    assert(id == 7 && !size && !data);
    return fail_at == 4 ? -1 : -pthread_create(&worker, NULL, launch, NULL);
}
static void sceKernelWaitThreadEnd(int id, void *result, void *timeout) {
    assert(id == 7 && !result && !timeout);
    assert(!pthread_join(worker, NULL));
}
static void sceKernelDeleteThread(int id) { assert(id == 7); }
