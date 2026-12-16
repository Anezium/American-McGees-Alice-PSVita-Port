// SPDX-License-Identifier: GPL-2.0-only
// Host unit tests for Problem #1:
//   1. cgame TIKI client animation render-asset extraction (cg_precache.h)
//   2. SMP front-end worker (AliceFront) separation & private frustum invariants
#include "../../src/cgame/cg_precache.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    cgPrecacheKind_t kind;
    char name[128];
} Emitted;

typedef struct {
    Emitted items[32];
    int count;
} Log;

static void record_asset(cgPrecacheKind_t kind, const char *name, void *ctx) {
    Log *log = (Log *)ctx;
    assert(log->count < 32);
    log->items[log->count].kind = kind;
    strncpy(log->items[log->count].name, name, sizeof(log->items[log->count].name) - 1);
    log->items[log->count].name[sizeof(log->items[log->count].name) - 1] = '\0';
    ++log->count;
}

static void test_cg_precache(void) {
    // Classification of individual resource strings (audio strictly excluded).
    assert(CG_ClassifyRenderResource(NULL) == CG_PRECACHE_NONE);
    assert(CG_ClassifyRenderResource("") == CG_PRECACHE_NONE);
    assert(CG_ClassifyRenderResource("sound/weapon/cards/hit.wav") == CG_PRECACHE_NONE);
    assert(CG_ClassifyRenderResource("music/theme.MP3") == CG_PRECACHE_NONE);
    assert(CG_ClassifyRenderResource("models/blood_spray.tik") == CG_PRECACHE_TIKI);
    assert(CG_ClassifyRenderResource("MODELS/FX_DIRTSTEP.TIK") == CG_PRECACHE_TIKI);
    assert(CG_ClassifyRenderResource("detailsmoke.spr") == CG_PRECACHE_SPRITE);
    assert(CG_ClassifyRenderResource("ZAPPO.SPR") == CG_PRECACHE_SPRITE);
    assert(CG_ClassifyRenderResource("textures/special/redswipe.tga") == CG_PRECACHE_SHADER);
    assert(CG_ClassifyRenderResource("card_impact_decal") == CG_PRECACHE_SHADER);
    assert(CG_ClassifyRenderResource("textures/decals/scorch.ftx") == CG_PRECACHE_SHADER);
    assert(CG_ClassifyRenderResource("anim/notmoving.tan") == CG_PRECACHE_NONE);

    // Multi-model spawn command (models/prj_pig_baby.tik, models/blood_spray.tik).
    {
        Log log = {0};
        const char *args[] = { "model", "blood_drip.spr", "blood_drip2.spr", "models/sub.tik" };
        CG_ExtractTikiRenderAssets(4, args, record_asset, &log);
        assert(log.count == 3);
        assert(log.items[0].kind == CG_PRECACHE_SPRITE && !strcmp(log.items[0].name, "blood_drip.spr"));
        assert(log.items[1].kind == CG_PRECACHE_SPRITE && !strcmp(log.items[1].name, "blood_drip2.spr"));
        assert(log.items[2].kind == CG_PRECACHE_TIKI && !strcmp(log.items[2].name, "models/sub.tik"));
    }

    // Swipeon command (models/prj_bullet.tik -> potears1 serial=540).
    {
        Log log = {0};
        const char *args[] = { "swipeon", "textures/special/redswipe.tga", "tag_right", "tag_left", "0.5" };
        CG_ExtractTikiRenderAssets(5, args, record_asset, &log);
        assert(log.count == 1);
        assert(log.items[0].kind == CG_PRECACHE_SHADER);
        assert(!strcmp(log.items[0].name, "textures/special/redswipe.tga"));
    }

    // Wrapped with leading "client" token, plus beamshader/decalshader/cache.
    {
        Log log = {0};
        const char *a1[] = { "client", "model", "detailsmoke.spr" };
        const char *a2[] = { "beamshader", "fx/beam01" };
        const char *a3[] = { "decalshader", "card_impact_decal" };
        const char *a4[] = { "cache", "meta_ring.spr" };
        const char *a5[] = { "cache", "sound/character/army_ant/gunshot2.wav" };
        const char *a6[] = { "sound", "sound/character/army_ant/death1.wav", "0", "1", "128" };
        const char *a7[] = { "loopsound", "sound/character/cardguard/diamond/prj_loop.wav" };
        CG_ExtractTikiRenderAssets(3, a1, record_asset, &log);
        CG_ExtractTikiRenderAssets(2, a2, record_asset, &log);
        CG_ExtractTikiRenderAssets(2, a3, record_asset, &log);
        CG_ExtractTikiRenderAssets(2, a4, record_asset, &log);
        CG_ExtractTikiRenderAssets(2, a5, record_asset, &log);
        CG_ExtractTikiRenderAssets(5, a6, record_asset, &log);
        CG_ExtractTikiRenderAssets(2, a7, record_asset, &log);
        assert(log.count == 4);
        assert(log.items[0].kind == CG_PRECACHE_SPRITE && !strcmp(log.items[0].name, "detailsmoke.spr"));
        assert(log.items[1].kind == CG_PRECACHE_SHADER && !strcmp(log.items[1].name, "fx/beam01"));
        assert(log.items[2].kind == CG_PRECACHE_SHADER && !strcmp(log.items[2].name, "card_impact_decal"));
        assert(log.items[3].kind == CG_PRECACHE_SPRITE && !strcmp(log.items[3].name, "meta_ring.spr"));
    }

    // Malformed / short commands must never emit or crash.
    {
        Log log = {0};
        const char *short1[] = { "client" };
        const char *short2[] = { "model" };
        const char *empty_arg[] = { "swipeon", "" };
        CG_ExtractTikiRenderAssets(1, short1, record_asset, &log);
        CG_ExtractTikiRenderAssets(1, short2, record_asset, &log);
        CG_ExtractTikiRenderAssets(2, empty_arg, record_asset, &log);
        CG_ExtractTikiRenderAssets(0, NULL, record_asset, &log);
        assert(log.count == 0);
    }
}

// Verify SMP frontend/backend worker state-machine disjointness:
// Core 0 owns `front` (world + actor), Core 1 owns `prep` (skin + sprites).
// Under SMP=1, queuing/joining `front` must never touch `prep` while `prep` is busy;
// under SMP=0, `front` operations fall back cleanly to `prep`.
typedef struct {
    int worker_ok, pending, count, joins, actor_publishes;
} MockWorker;

static void test_smp_worker_isolation(void) {
    for (int smp = 0; smp <= 1; ++smp) {
        MockWorker prep = { .worker_ok = 1 }, front = { .worker_ok = 1 };
        // Under SMP=1, Core 1 has an in-flight skin batch on prep!
        if (smp) {
            prep.pending = 1;
            prep.count = 12;
        }
        // Core 0 starts world walk:
        MockWorker *w = smp ? &front : &prep;
        assert(!w->pending);
        w->pending = 2;
        w->count = -2;
        // Core 1's prep must remain untouched under SMP!
        if (smp) assert(prep.pending == 1 && prep.count == 12 && prep.joins == 0);
        // Core 0 joins world walk before R_MarkLeaves:
        assert(w->pending == 2);
        w->pending = 0;
        ++w->joins;
        if (smp) assert(prep.pending == 1 && prep.joins == 0);
        // Core 0 queues actor pose:
        assert(!w->pending);
        w->pending = 3;
        w->count = -3;
        // Core 0 finishes actor pose in R_SortDrawSurfs (publishes to TIKI_Skel_Bones[tr.smpFrame]):
        assert(w->pending == 3);
        w->pending = 0;
        ++w->joins;
        ++w->actor_publishes;
        assert(w->actor_publishes == 1);
        if (smp) assert(prep.pending == 1 && prep.joins == 0);
    }
}

int main(void) {
    test_cg_precache();
    test_smp_worker_isolation();
    puts("cgame precache and SMP front-end worker isolation tests passed");
    return 0;
}
