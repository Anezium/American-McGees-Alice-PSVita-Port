// SPDX-License-Identifier: GPL-2.0-only
// Context and display queue adapted from wemino-gxm b5579bb.
#include "device.h"
#include "gamma.h"
#include "portal.h"
#include "mip.h"
#include "pages.h"
#include "pacing.h"
#include "stream.h"
#include <psp2/kernel/processmgr.h>
#include <psp2/display.h>
#include <psp2/common_dialog.h>
#include <psp2/gxm.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/dmac.h>
#include <stddef.h>
#include <psp2/kernel/clib.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <arm_neon.h>

enum { SWAP_COUNT = 3, PATCH_BYTES = 128 * 1024, MAX_BLOCKS = 24 };
enum Usage { GPU, VRAM, VERT_USSE, FRAG_USSE };
typedef struct {
    SceUID id;
    enum Usage kind;
    void *base;
    unsigned offset;
} Block;
typedef struct {
    SceGxmSyncObject *sync;
    SceGxmColorSurface color;
    void *pixels;
} Frame;
typedef struct {
    void *base;
    int paced;
    unsigned start_us, turn;
#ifdef ALICE_DEVICE_TEST
    unsigned submission;
    uint64_t frame_start;
#endif
} Flip;
enum {
    PAINT, WORLD,
    FLAT, CLIP, LIGHT, CUT, FOG_FLAT, FOG_CLIP, FOG_LIGHT, FOG_CUT,
    G_FLAT, G_CLIP, G_LIGHT, G_CUT, G_FOG_FLAT, G_FOG_CLIP, G_FOG_LIGHT, G_FOG_CUT,
    PROGRAMS
};
enum { MAX_PIPELINES = 192, STREAM_BYTES = 12 << 20, TEX_BYTES = 88 << 20 };
enum { PAGES = TEX_BYTES / PAGE_BYTES, EXTRA_BYTES = 16 << 20, EXTRA_PAGES = EXTRA_BYTES / PAGE_BYTES };
extern const unsigned char paint_v_gxp_start[], world_v_gxp_start[];
extern const unsigned char paint_f_gxp_start[], clip_f_gxp_start[];
extern const unsigned char world_f_gxp_start[], cut_f_gxp_start[];
extern const unsigned char fog_paint_f_gxp_start[], fog_clip_f_gxp_start[];
extern const unsigned char fog_world_f_gxp_start[], fog_cut_f_gxp_start[];
extern const unsigned char paint_gamma_f_gxp_start[], clip_gamma_f_gxp_start[];
extern const unsigned char world_gamma_f_gxp_start[], cut_gamma_f_gxp_start[];
extern const unsigned char fog_paint_gamma_f_gxp_start[], fog_clip_gamma_f_gxp_start[];
extern const unsigned char fog_world_gamma_f_gxp_start[], fog_cut_gamma_f_gxp_start[];
static const unsigned char *const code[] = {
    paint_v_gxp_start, world_v_gxp_start,
    paint_f_gxp_start, clip_f_gxp_start, world_f_gxp_start, cut_f_gxp_start,
    fog_paint_f_gxp_start, fog_clip_f_gxp_start, fog_world_f_gxp_start, fog_cut_f_gxp_start,
    paint_gamma_f_gxp_start, clip_gamma_f_gxp_start, world_gamma_f_gxp_start, cut_gamma_f_gxp_start,
    fog_paint_gamma_f_gxp_start, fog_clip_gamma_f_gxp_start, fog_world_gamma_f_gxp_start, fog_cut_gamma_f_gxp_start
};
typedef struct {
    unsigned key;
    SceGxmFragmentProgram *fp;
} Pipeline;
typedef struct {
    SceGxmTexture descriptor;
    unsigned offset, capacity, last_use;
    unsigned short w, h;
    unsigned char levels, uploaded;
} Texture;

typedef struct {
    Draw state;
    SceGxmTexture texture[2];
    const uint8_t *vertices;
    const uint16_t *indices;
    unsigned count, portal;
} Packet;

static struct {
    int initialized, in_scene, pending;
    int pacing;
    unsigned frame_vcount, start_us, turn;
    // Owned by the serial display callback until DisplayQueueFinish.
    unsigned display_vcount, display_us, lead, lead60;
    int display_paced;
    SceGxmContext *ctx;
    SceGxmRenderTarget *target;
    SceGxmDepthStencilSurface depth;
    Frame frames[SWAP_COUNT];
    unsigned front, back;
    void *host;
    Block blocks[MAX_BLOCKS];
    unsigned nblocks;
    SceGxmShaderPatcher *patcher;
    SceGxmShaderPatcherId id[PROGRAMS];
    SceGxmVertexProgram *vp[4];
    const SceGxmProgramParameter *matrix[2], *compare[PROGRAMS], *fog[PROGRAMS], *gamma[PROGRAMS];
    Pipeline pipelines[MAX_PIPELINES];
    unsigned registered, count, bound_f;
    Texture textures[AG_TEXTURES];
    uint8_t *pixels, *overflow, *stream;
    uint8_t pages[PAGES + EXTRA_PAGES];
    unsigned overflow_pages, live_pages;
    unsigned retired, serial, index_count, index_serial;
    StreamSpan span;
    FaceCache faces;
    uint8_t *face_pool;
    unsigned face_id;
#ifdef ALICE_DEVICE_TEST
    unsigned peak_pages, chains, trimmed;
#endif
    uint8_t *vertices;
    unsigned stride;
    uint16_t *indices;
} g;
static atomic_int display_error;
static atomic_uint display_anchor;
static atomic_uint display_lead60;
static atomic_uint completed_turn;
static atomic_uint submitted_turn;
static struct {
    atomic_uint seq;
    unsigned vcount, us;
} vblank_clock;
enum { LEAD_RING = 16 };
static struct {
    atomic_uint start_key;
    unsigned lead;
} lead_ring[LEAD_RING];
static struct {
    int pacing, vblank_valid;
    unsigned frame_vcount, vblank_vcount, vblank_us;
    unsigned start_us, idle_us, lead_write;
    uint64_t frame_start;
} pace;

static void publish_vblank_clock(unsigned vcount, unsigned us) {
    unsigned seq = atomic_load_explicit(&vblank_clock.seq, memory_order_relaxed);
    atomic_store_explicit(&vblank_clock.seq, seq + 1u, memory_order_relaxed);
    atomic_thread_fence(memory_order_release);
    vblank_clock.vcount = vcount;
    vblank_clock.us = us;
    atomic_store_explicit(&vblank_clock.seq, seq + 2u, memory_order_release);
}

static int read_vblank_clock(unsigned *vcount, unsigned *us) {
    for (int tries = 0; tries < 4; ++tries) {
        unsigned s1 = atomic_load_explicit(&vblank_clock.seq, memory_order_acquire);
        if (!s1 || (s1 & 1u)) continue;
        unsigned v = vblank_clock.vcount;
        unsigned t = vblank_clock.us;
        atomic_thread_fence(memory_order_acquire);
        if (atomic_load_explicit(&vblank_clock.seq, memory_order_relaxed) == s1) {
            *vcount = v;
            *us = t;
            return 1;
        }
    }
    return 0;
}

static int freshest_vblank_ref(unsigned now_vcount, unsigned *ref_vcount, unsigned *ref_us) {
    int have = 0;
    unsigned best_age = PACE_VBLANK_STALE + 1u;
    unsigned dv = 0, dt = 0;
    if (read_vblank_clock(&dv, &dt)) {
        unsigned age = now_vcount - dv;
        if (age <= PACE_VBLANK_STALE) {
            *ref_vcount = dv;
            *ref_us = dt;
            best_age = age;
            have = 1;
        }
    }
    if (pace.vblank_valid) {
        unsigned age = now_vcount - pace.vblank_vcount;
        if (age <= PACE_VBLANK_STALE && age < best_age) {
            *ref_vcount = pace.vblank_vcount;
            *ref_us = pace.vblank_us;
            have = 1;
        }
    }
    return have;
}

static void record_frame_lead(unsigned start_us, unsigned lead) {
    unsigned idx = pace.lead_write++ & (LEAD_RING - 1u);
    unsigned key = start_us ? start_us : 1u;
    atomic_store_explicit(&lead_ring[idx].start_key, 0, memory_order_relaxed);
    atomic_thread_fence(memory_order_release);
    lead_ring[idx].lead = lead;
    atomic_store_explicit(&lead_ring[idx].start_key, key, memory_order_release);
}

static unsigned lookup_frame_lead(unsigned start_us) {
    unsigned key = start_us ? start_us : 1u;
    for (unsigned i = 0; i < LEAD_RING; ++i) {
        if (atomic_load_explicit(&lead_ring[i].start_key, memory_order_acquire) == key)
            return lead_ring[i].lead;
    }
    return 0;
}
static int smp_active;
static void (*smp_drain)(void);
static struct {
    atomic_uint seq;
    float k[3];
} gamma_state = { .seq = 0, .k = { 1.0f, 0.0f, 0.0f } };

void gxm_set_gamma(float k1, float k2, float k3) {
    unsigned seq = atomic_load_explicit(&gamma_state.seq, memory_order_relaxed);
    atomic_store_explicit(&gamma_state.seq, seq + 1u, memory_order_relaxed);
    atomic_thread_fence(memory_order_release);
    gamma_state.k[0] = k1;
    gamma_state.k[1] = k2;
    gamma_state.k[2] = k3;
    atomic_store_explicit(&gamma_state.seq, seq + 2u, memory_order_release);
}

static inline void read_gamma(float out[3]) {
    for (int tries = 0; tries < 8; ++tries) {
        unsigned s1 = atomic_load_explicit(&gamma_state.seq, memory_order_acquire);
        if (s1 & 1u) continue;
        float k0 = gamma_state.k[0];
        float k1 = gamma_state.k[1];
        float k2 = gamma_state.k[2];
        atomic_thread_fence(memory_order_acquire);
        if (atomic_load_explicit(&gamma_state.seq, memory_order_relaxed) == s1) {
            out[0] = k0;
            out[1] = k1;
            out[2] = k2;
            return;
        }
    }
    out[0] = 1.0f;
    out[1] = 0.0f;
    out[2] = 0.0f;
}

void gxm_on_suspend(void) {
    if (!g.initialized) return;
    if (smp_drain) smp_drain();
    sceGxmDisplayQueueFinish();
    if (g.ctx) sceGxmFinish(g.ctx);
}

void gxm_on_resume(void) {
    if (!g.initialized) return;
    atomic_store_explicit(&display_anchor, 0, memory_order_release);
    atomic_store_explicit(&display_lead60, 0, memory_order_release);
    atomic_store_explicit(&vblank_clock.seq, 0, memory_order_release);
    for (unsigned i = 0; i < LEAD_RING; ++i) {
        atomic_store_explicit(&lead_ring[i].start_key, 0, memory_order_relaxed);
        lead_ring[i].lead = 0;
    }
    pace.pacing = 0;
    pace.vblank_valid = 0;
    pace.frame_start = 0;
}
#ifdef ALICE_DEVICE_TEST
// Keep the full two-minute opening and the 20 s walk at 60 Hz. The
// benchmark reads these only after the last callback in each segment.
enum { DISPLAY_HISTORY = 9216 };
static struct { unsigned submission, vcount, elapsed, ready; } displayed[DISPLAY_HISTORY];
static uint64_t scene_start, frame_start;
static unsigned wait_us, idle_us;
static GxmTiming gxm_render_timing;
GxmTiming gxm_last_timing;

int gxm_drain_display(void) {
    if (smp_drain) smp_drain();
    sceGxmDisplayQueueFinish();
    return atomic_load(&display_error);
}

// Only called after draining the display queue, outside the measured window.
unsigned gxm_display_interval(unsigned submission) {
    unsigned i = submission % DISPLAY_HISTORY;
    unsigned prev = (submission - 1) % DISPLAY_HISTORY;
    if (displayed[i].submission != submission || displayed[prev].submission != submission - 1)
        return 0;
    return displayed[i].vcount - displayed[prev].vcount;
}

unsigned gxm_display_time(unsigned submission) {
    unsigned i = submission % DISPLAY_HISTORY;
    return displayed[i].submission == submission ? displayed[i].elapsed : 0;
}

// From the start of this tick to the callback, before the display waits.
// Includes any queue backlog or scheduling delay. This is not a GPU timer.
unsigned gxm_display_ready(unsigned submission) {
    unsigned i = submission % DISPLAY_HISTORY;
    return displayed[i].submission == submission ? displayed[i].ready : 0;
}
#endif

void gxm_set_smp(int active, void (*drain)(void)) {
    smp_active = active;
    smp_drain = active ? drain : NULL;
}

void gxm_take_pace(int *paced, unsigned *start_us_out, unsigned *idle_us_out, uint64_t *frame_start_out) {
    *paced = pace.pacing;
    *start_us_out = pace.start_us;
    *idle_us_out = pace.idle_us;
    *frame_start_out = pace.frame_start;
}

void gxm_apply_pace(int paced, unsigned start_us_in, unsigned idle_us_in, uint64_t frame_start_in) {
    g.pacing = paced;
    g.start_us = start_us_in;
#ifdef ALICE_DEVICE_TEST
    idle_us = idle_us_in;
    frame_start = frame_start_in;
#else
    (void)idle_us_in;
    (void)frame_start_in;
#endif
}

void gxm_publish_timing(void) {
#ifdef ALICE_DEVICE_TEST
    gxm_last_timing = gxm_render_timing;
#endif
}

// Start the simulation on the display clock. Sample controls *after* waiting.
// If the last frame already consumed two refreshes, carry on immediately.
// Loading screens, timedemos and the GL reference keep the engine limiter.
int gxm_pace(unsigned refreshes) {
    if (!refreshes || !g.initialized) {
        pace.pacing = 0;
#ifdef ALICE_DEVICE_TEST
        pace.frame_start = g.initialized ? sceKernelGetProcessTimeWide() : 0;
        pace.start_us = (unsigned)pace.frame_start;
        pace.idle_us = 0;
        if (!smp_active) {
            g.pacing = 0;
            g.start_us = pace.start_us;
            frame_start = pace.frame_start;
            idle_us = 0;
        }
#else
        if (!smp_active) g.pacing = 0;
#endif
        return 0;
    }
#ifdef ALICE_DEVICE_TEST
    uint64_t before = sceKernelGetProcessTimeWide();
#endif
    unsigned now = sceDisplayGetVcount();
    unsigned ref_vcount = 0, ref_us = 0;
    int has_ref = freshest_vblank_ref(now, &ref_vcount, &ref_us);
    unsigned anchor = refreshes == 2 && pace.pacing == 2 && !smp_active ? atomic_load(&display_anchor) : 0;
    unsigned lead60 = refreshes == 1 && pace.pacing == 1 ?
        atomic_load_explicit(&display_lead60, memory_order_acquire) : 0;
    int used_lead60 = 0;
    if (anchor) {
        unsigned delay = pace_delay(anchor, atomic_load_explicit(&submitted_turn, memory_order_acquire),
                                    sceKernelGetProcessTimeLow());
        if (delay && sceKernelDelayThread(delay) < 0) {
            pace.pacing = 0;
            if (!smp_active) g.pacing = 0;
            return 0;
        }
        pace.frame_vcount = sceDisplayGetVcount();
    } else {
        int scheduled = 0;
        if (lead60) {
            uint32_t slot = 0;
            int sched = pace60_schedule(has_ref, ref_vcount, ref_us, pace.frame_vcount + 1u,
                                        lead60, sceKernelGetProcessTimeLow(), &slot);
            if (sched >= 0) {
                if (sched > 0 && sceKernelDelayThread((unsigned)sched) < 0) {
                    pace.pacing = 0;
                    if (!smp_active) g.pacing = 0;
                    return 0;
                }
                pace.frame_vcount = slot;
                used_lead60 = 1;
                scheduled = 1;
            }
        }
        if (!scheduled) {
            unsigned target = pace.pacing ? pace.frame_vcount + refreshes : now + 1u;
            int retries = 0;
            while ((int32_t)(target - now) > 0) {
                unsigned rem = target - now;
                unsigned guard = retries < 8 ? pace_vblank_guard_delay(
                    has_ref, ref_vcount, ref_us, now, sceKernelGetProcessTimeLow()) : 0;
                if (guard) {
                    if (sceKernelDelayThread(guard) < 0) {
                        pace.pacing = 0;
                        if (!smp_active) g.pacing = 0;
                        return 0;
                    }
                    now = sceDisplayGetVcount();
                    ++retries;
                } else {
                    if (sceDisplayWaitVblankStartMulti(rem) < 0) {
                        pace.pacing = 0;
                        if (!smp_active) g.pacing = 0;
                        return 0;
                    }
                    now = sceDisplayGetVcount();
                    pace.vblank_valid = 1;
                    pace.vblank_vcount = now;
                    pace.vblank_us = sceKernelGetProcessTimeLow();
                    break;
                }
            }
            pace.frame_vcount = now;
        }
    }
    pace.pacing = refreshes;
#ifdef ALICE_DEVICE_TEST
    pace.frame_start = sceKernelGetProcessTimeWide();
    pace.start_us = (unsigned)pace.frame_start;
    pace.idle_us = (unsigned)(pace.frame_start - before);
    if (!smp_active) {
        g.pacing = pace.pacing;
        g.start_us = pace.start_us;
        frame_start = pace.frame_start;
        idle_us = pace.idle_us;
    }
#else
    pace.frame_start = 0;
    pace.start_us = sceKernelGetProcessTimeLow();
    pace.idle_us = 0;
    if (!smp_active) {
        g.pacing = pace.pacing;
        g.start_us = pace.start_us;
    }
#endif
    if (refreshes == 1) {
        unsigned actual = used_lead60 ?
            pace60_actual_lead(has_ref, ref_vcount, ref_us, pace.frame_vcount, pace.start_us) : 0;
        record_frame_lead(pace.start_us, actual);
    }
    return 1;
}

extern void Sys_Print(const char *msg);

static int rejected(const char *where, int code, int line) {
    char msg[192];
    sceClibSnprintf(msg, sizeof(msg), "[agxm] error line=%d result=%08x call=%s\n", line, (unsigned)code, where);
    sceClibPrintf("%s", msg);
    Sys_Print(msg);
    return -1;
}
#define TRY(call) do { int rc_ = (call); if (rc_ < 0) return rejected(#call, rc_, __LINE__); } while (0)
#define VALID(test) do { if (!(test)) return rejected(#test, -1, __LINE__); } while (0)

static int issue(const Packet *packet, const Packet *previous);
#include "submit.h"

static Block *reserve(enum Usage kind, unsigned bytes) {
    if (g.nblocks == MAX_BLOCKS) return NULL;
    unsigned page = kind == VRAM ? 256u * 1024u : 4096u;
    unsigned size = (bytes + page - 1) & ~(page - 1);
    SceKernelMemBlockType type = kind == VRAM ? SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW :
                                              SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE;
    Block b = { .kind = kind };
    b.id = sceKernelAllocMemBlock("AGXM", type, size, NULL);
    if (b.id < 0) { rejected("allocate", b.id, __LINE__); return NULL; }
    int rc = sceKernelGetMemBlockBase(b.id, &b.base);
    if (rc >= 0) {
        if (kind == VERT_USSE) rc = sceGxmMapVertexUsseMemory(b.base, size, &b.offset);
        else if (kind == FRAG_USSE) rc = sceGxmMapFragmentUsseMemory(b.base, size, &b.offset);
        else rc = sceGxmMapMemory(b.base, size, SCE_GXM_MEMORY_ATTRIB_RW);
    }
    if (rc < 0) {
        rejected("map", rc, __LINE__);
        sceKernelFreeMemBlock(b.id);
        return NULL;
    }
    g.blocks[g.nblocks] = b;
    return &g.blocks[g.nblocks++];
}

static void display(const void *payload) {
    const Flip *flip = payload;
    // The callback runs after the new buffer's fragment work completes.
    // Publish before waiting for scanout. Commands in that scene cannot
    // reference any more vertices or textures.
    atomic_store_explicit(&completed_turn, flip->turn, memory_order_release);
    SceDisplayFrameBuf fb = {0};
    fb.size = sizeof(fb);
    fb.base = flip->base;
    fb.pitch = AG_WIDTH;
    fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
    fb.width = AG_WIDTH;
    fb.height = AG_HEIGHT;
    // NEXTFRAME accounts for one refresh. Never compensate a miss at
    // 30 Hz by showing a frame for only one refresh. Move the start of
    // the next simulation tick relative to the actual flip instead.
    int rc = 0;
    unsigned now = sceDisplayGetVcount();
    unsigned prev_vcount = g.display_vcount;
    unsigned ready = 0;
    unsigned before_flip = 0;
    if (flip->paced == 2 && g.display_paced == 2) {
        ready = sceKernelGetProcessTimeLow() - flip->start_us;
        g.lead = pace_lead(g.lead, ready);
        if (now == g.display_vcount) {
            unsigned delay = pace_midpoint(g.display_us, sceKernelGetProcessTimeLow());
            if (delay) rc = sceKernelDelayThread(delay);
            if (rc >= 0 && sceDisplayGetVcount() == g.display_vcount)
                rc = sceDisplayWaitVblankStart();
        }
        before_flip = sceKernelGetProcessTimeLow();
    } else {
        g.lead = 0;
        before_flip = sceKernelGetProcessTimeLow();
#ifdef ALICE_DEVICE_TEST
        if (flip->frame_start) ready = before_flip - flip->start_us;
#endif
    }
    if (rc >= 0) rc = sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
    if (rc >= 0) rc = sceDisplayWaitVblankStart();
    if (rc < 0) atomic_store(&display_error, rc);
    int prev_paced = g.display_paced;
    g.display_paced = flip->paced;
    g.display_vcount = sceDisplayGetVcount();
    g.display_us = sceKernelGetProcessTimeLow();
    if (rc >= 0) publish_vblank_clock(g.display_vcount, g.display_us);
    if (flip->paced == 1 && prev_paced == 1 && rc >= 0) {
        unsigned vb = g.display_vcount - prev_vcount;
        unsigned slack = g.display_us - before_flip;
        unsigned frame_lead = lookup_frame_lead(flip->start_us);
        g.lead60 = pace60_lead(g.lead60, frame_lead, slack, vb);
        atomic_store_explicit(&display_lead60, g.lead60, memory_order_release);
    } else {
        g.lead60 = 0;
        atomic_store_explicit(&display_lead60, 0, memory_order_release);
    }
    unsigned anchor = flip->paced == 2 && rc >= 0 ?
        pace_anchor(g.display_us, flip->turn, g.lead) : 0;
    atomic_store(&display_anchor, anchor);
#ifdef ALICE_DEVICE_TEST
    unsigned slot = flip->submission % DISPLAY_HISTORY;
    displayed[slot].submission = flip->submission;
    displayed[slot].ready = ready;
    displayed[slot].vcount = g.display_vcount;
    displayed[slot].elapsed = flip->frame_start ? sceKernelGetProcessTimeWide() - flip->frame_start : 0;
#endif
}

static int init_context(void) {
    const SceGxmInitializeParams params = {
        .displayQueueMaxPendingCount = 1,
        .displayQueueCallback = display,
        .displayQueueCallbackDataSize = sizeof(Flip),
        .parameterBufferSize = SCE_GXM_DEFAULT_PARAMETER_BUFFER_SIZE
    };
    TRY(sceGxmInitialize(&params));
    g.initialized = 1;
    Block *vdm = reserve(GPU, SCE_GXM_DEFAULT_VDM_RING_BUFFER_SIZE);
    Block *vert = reserve(GPU, SCE_GXM_DEFAULT_VERTEX_RING_BUFFER_SIZE);
    Block *frag = reserve(GPU, SCE_GXM_DEFAULT_FRAGMENT_RING_BUFFER_SIZE);
    Block *usse = reserve(FRAG_USSE, SCE_GXM_DEFAULT_FRAGMENT_USSE_RING_BUFFER_SIZE);
    g.host = malloc(SCE_GXM_MINIMUM_CONTEXT_HOST_MEM_SIZE);
    VALID(vdm && vert && frag && usse && g.host);
    SceGxmContextParams cp = {
        .hostMem = g.host, .hostMemSize = SCE_GXM_MINIMUM_CONTEXT_HOST_MEM_SIZE,
        .vdmRingBufferMem = vdm->base, .vdmRingBufferMemSize = SCE_GXM_DEFAULT_VDM_RING_BUFFER_SIZE,
        .vertexRingBufferMem = vert->base, .vertexRingBufferMemSize = SCE_GXM_DEFAULT_VERTEX_RING_BUFFER_SIZE,
        .fragmentRingBufferMem = frag->base, .fragmentRingBufferMemSize = SCE_GXM_DEFAULT_FRAGMENT_RING_BUFFER_SIZE,
        .fragmentUsseRingBufferMem = usse->base,
        .fragmentUsseRingBufferMemSize = SCE_GXM_DEFAULT_FRAGMENT_USSE_RING_BUFFER_SIZE,
        .fragmentUsseRingBufferOffset = usse->offset
    };
    TRY(sceGxmCreateContext(&cp, &g.ctx));
    SceGxmRenderTargetParams rt = {
        .width = AG_WIDTH, .height = AG_HEIGHT, .scenesPerFrame = 1,
        .multisampleMode = SCE_GXM_MULTISAMPLE_NONE, .driverMemBlock = -1
    };
    TRY(sceGxmCreateRenderTarget(&rt, &g.target));
    return 0;
}

static int init_frames(void) {
    enum { SAMPLES = AG_WIDTH * AG_HEIGHT };
    _Static_assert(!(AG_WIDTH % 32 || AG_HEIGHT % 32), "depth tile alignment");
    for (unsigned i = 0; i < SWAP_COUNT; ++i) {
        Frame *f = &g.frames[i];
        Block *b = reserve(VRAM, SAMPLES * 4);
        VALID(b);
        f->pixels = b->base;
        memset(f->pixels, 0, SAMPLES * 4);
        TRY(sceGxmColorSurfaceInit(&f->color, SCE_GXM_COLOR_FORMAT_A8B8G8R8,
            SCE_GXM_COLOR_SURFACE_LINEAR, SCE_GXM_COLOR_SURFACE_SCALE_NONE,
            SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT, AG_WIDTH, AG_HEIGHT, AG_WIDTH, f->pixels));
        TRY(sceGxmSyncObjectCreate(&f->sync));
    }
    g.back = 1;
    Block *depth = reserve(GPU, SAMPLES * 4);
    Block *stencil = reserve(GPU, SAMPLES);
    VALID(depth && stencil);
    TRY(sceGxmDepthStencilSurfaceInit(&g.depth, SCE_GXM_DEPTH_STENCIL_FORMAT_DF32M_S8,
        SCE_GXM_DEPTH_STENCIL_SURFACE_TILED, AG_WIDTH, depth->base, stencil->base));
    sceGxmDepthStencilSurfaceSetBackgroundDepth(&g.depth, 1.0f);
    sceGxmDepthStencilSurfaceSetBackgroundStencil(&g.depth, 0);
    Block *stream = reserve(GPU, STREAM_BYTES);
    Block *pixels = reserve(VRAM, TEX_BYTES);
    VALID(stream && pixels);
    g.stream = stream->base;
    g.pixels = pixels->base;
    g.serial = 1;
    return 0;
}

static void *patch_alloc(void *unused, SceSize size) { (void)unused; return malloc(size); }
static void patch_free(void *unused, void *p) { (void)unused; free(p); }

static int init_programs(void) {
    Block *data = reserve(GPU, PATCH_BYTES);
    Block *vs = reserve(VERT_USSE, PATCH_BYTES);
    Block *fs = reserve(FRAG_USSE, PATCH_BYTES);
    VALID(data && vs && fs);
    SceGxmShaderPatcherParams pp = {
        .hostAllocCallback = patch_alloc, .hostFreeCallback = patch_free,
        .bufferMem = data->base, .bufferMemSize = PATCH_BYTES,
        .vertexUsseMem = vs->base, .vertexUsseMemSize = PATCH_BYTES, .vertexUsseOffset = vs->offset,
        .fragmentUsseMem = fs->base, .fragmentUsseMemSize = PATCH_BYTES, .fragmentUsseOffset = fs->offset
    };
    TRY(sceGxmShaderPatcherCreate(&pp, &g.patcher));
    for (unsigned i = 0; i < PROGRAMS; ++i) {
        const SceGxmProgram *p = (const SceGxmProgram *)code[i];
        TRY(sceGxmProgramCheck(p));
        TRY(sceGxmShaderPatcherRegisterProgram(g.patcher, p, &g.id[i]));
        ++g.registered;
    }
    const char *names[] = {"position", "uv", "color", "lm"};
    SceGxmVertexAttribute attr[] = {
        {0, offsetof(Vertex, xyz), SCE_GXM_ATTRIBUTE_FORMAT_F32, 3, 0},
        {0, offsetof(Vertex, uv[0]), SCE_GXM_ATTRIBUTE_FORMAT_F32, 2, 0},
        {0, offsetof(Vertex, rgba), SCE_GXM_ATTRIBUTE_FORMAT_U8N, 4, 0},
        {0, offsetof(Vertex, uv[1]), SCE_GXM_ATTRIBUTE_FORMAT_F32, 2, 0}
    };
    for (unsigned i = PAINT; i <= WORLD; ++i) {
        const SceGxmVertexStream stream = {
            .stride = vertex_stride(i == WORLD), .indexSource = SCE_GXM_INDEX_SOURCE_INDEX_16BIT
        };
        const SceGxmProgram *p = (const SceGxmProgram *)code[i];
        unsigned n = i == PAINT ? 3 : 4;
        g.matrix[i] = sceGxmProgramFindParameterByName(p, "wvp");
        VALID(g.matrix[i]);
        for (unsigned j = 0; j < n; ++j) {
            const SceGxmProgramParameter *a = sceGxmProgramFindParameterByName(p, names[j]);
            VALID(a);
            attr[j].regIndex = sceGxmProgramParameterGetResourceIndex(a);
        }
        TRY(sceGxmShaderPatcherCreateVertexProgram(g.patcher, g.id[i], attr, n, &stream, 1, &g.vp[i]));
        // Same programs and fragment linkage, with unquantized colours
        // for the new vertices introduced by clipping through a portal.
        SceGxmVertexAttribute clipped[4];
        memcpy(clipped, attr, sizeof(clipped));
        clipped[1].offset = offsetof(PortalVertex, uv[0]);
        clipped[2].offset = offsetof(PortalVertex, rgba);
        clipped[2].format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
        clipped[3].offset = offsetof(PortalVertex, uv[1]);
        SceGxmVertexStream wide = stream;
        wide.stride = sizeof(PortalVertex);
        TRY(sceGxmShaderPatcherCreateVertexProgram(g.patcher, g.id[i], clipped, n, &wide, 1, &g.vp[i+2]));
    }
    for (unsigned i = FLAT; i < PROGRAMS; ++i) {
        const SceGxmProgram *p = (const SceGxmProgram *)code[i];
        unsigned base = i >= G_FLAT ? i - (G_FLAT - FLAT) : i;
        if (base & 1) {
            g.compare[i] = sceGxmProgramFindParameterByName(p, "compare");
            VALID(g.compare[i]);
        }
        if (base >= FOG_FLAT) {
            g.fog[i] = sceGxmProgramFindParameterByName(p, "fog");
            VALID(g.fog[i]);
        }
        if (i >= G_FLAT) {
            g.gamma[i] = sceGxmProgramFindParameterByName(p, "gamma");
            VALID(g.gamma[i]);
        }
    }
    return 0;
}

static int bind_pipeline(const Draw *d, unsigned v, unsigned f, unsigned portal) {
    static const SceGxmBlendFactor factors[] = {
        SCE_GXM_BLEND_FACTOR_ZERO, SCE_GXM_BLEND_FACTOR_ONE,
        SCE_GXM_BLEND_FACTOR_SRC_COLOR, SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_COLOR,
        SCE_GXM_BLEND_FACTOR_DST_COLOR, SCE_GXM_BLEND_FACTOR_ONE_MINUS_DST_COLOR,
        SCE_GXM_BLEND_FACTOR_SRC_ALPHA, SCE_GXM_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        SCE_GXM_BLEND_FACTOR_DST_ALPHA, SCE_GXM_BLEND_FACTOR_ONE_MINUS_DST_ALPHA,
        SCE_GXM_BLEND_FACTOR_SRC_ALPHA_SATURATE
    };
    unsigned key = f | d->src << 5 | d->dst << 9 | d->mask << 13;
    unsigned i = 0;
    while (i < g.count && g.pipelines[i].key != key) ++i;
    VALID(i < MAX_PIPELINES);
    Pipeline *p = &g.pipelines[i];
    if (i == g.count) {
        const SceGxmBlendInfo *blendPtr = NULL;
        SceGxmBlendInfo blend;
        if (d->src != BF_ONE || d->dst != BF_ZERO || d->mask != 15) {
            int opaque = d->src == BF_ONE && d->dst == BF_ZERO;
            blend = (SceGxmBlendInfo){
                .colorMask = d->mask,
                .colorFunc = opaque ? SCE_GXM_BLEND_FUNC_NONE : SCE_GXM_BLEND_FUNC_ADD,
                .alphaFunc = opaque ? SCE_GXM_BLEND_FUNC_NONE : SCE_GXM_BLEND_FUNC_ADD,
                .colorSrc = factors[d->src], .colorDst = factors[d->dst],
                .alphaSrc = SCE_GXM_BLEND_FACTOR_ONE, .alphaDst = SCE_GXM_BLEND_FACTOR_ZERO
            };
            blendPtr = &blend;
        }
        TRY(sceGxmShaderPatcherCreateFragmentProgram(g.patcher, g.id[f],
            SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4, SCE_GXM_MULTISAMPLE_NONE,
            blendPtr, (const SceGxmProgram *)code[v], &p->fp));
        p->key = key;
        ++g.count;
    }
    sceGxmSetVertexProgram(g.ctx, g.vp[v + 2*portal]);
    sceGxmSetFragmentProgram(g.ctx, p->fp);
    return 0;
}

// Guard the previous scene before mutating a texture, reading its image,
// or reusing its part of the stream. An open scene cannot itself be
// finished here. Its display entry hasn't been submitted yet, so draining
// the queue in that case only waits for earlier scenes.
static int wait_previous(void) {
#ifdef ALICE_DEVICE_TEST
    uint64_t start = sceKernelGetProcessTimeWide();
#endif
    if (g.in_scene) TRY(sceGxmDisplayQueueFinish());
    else sceGxmFinish(g.ctx);
#ifdef ALICE_DEVICE_TEST
    wait_us += sceKernelGetProcessTimeWide() - start;
#endif
    return 0;
}

static int acquire_resources(int geometry) {
    if (!g.pending) {
        if (!geometry && g.span.protected_bytes) {
            if (atomic_load_explicit(&completed_turn, memory_order_acquire) != g.turn)
                TRY(wait_previous());
            g.span.protected_bytes = 0;
        }
        return 0;
    }
    // At 30 Hz the previous frame normally finished during the idle
    // interval. Keep the existing stream order for it and for loading.
    StreamAccess access = stream_access(&g.span, g.turn,
        atomic_load_explicit(&completed_turn, memory_order_acquire),
        geometry && g.pacing == 1 && !g.retired);
    if (access == SPAN_DRAIN) TRY(wait_previous());
    if (g.retired) {
        for (unsigned i = 0; i < PAGES + g.overflow_pages; ++i)
            if (g.pages[i] == PAGE_RETIRED) g.pages[i] = PAGE_FREE;
        g.live_pages -= g.retired;
        g.retired = 0;
    }
    stream_begin(&g.span, access);
    ++g.serial;
    g.pending = 0;
    return 0;
}

static void release_pixels(Texture *t) {
    if (!t->capacity) return;
    // An image can be replaced between draws in a single scene.
    int pending = t->last_use == g.serial;
    memset(g.pages + t->offset / PAGE_BYTES, pending ? PAGE_RETIRED : PAGE_FREE, t->capacity / PAGE_BYTES);
    if (pending) g.retired += t->capacity / PAGE_BYTES;
    else g.live_pages -= t->capacity / PAGE_BYTES;
    memset(t, 0, sizeof(*t));
}

static int allocate_pixels(Texture *t, unsigned bytes) {
    unsigned count = (bytes + PAGE_BYTES - 1) / PAGE_BYTES;
    int first = take_banked_pages(g.pages, PAGES, g.overflow_pages, count);
    if (first < 0 && !g.overflow && count <= EXTRA_PAGES) {
        // Two levels coexist until EndRegistration. Keep existing texture
        // descriptors and queued packets valid, even across a map reload.
        // Most transitions need only the primary CDRAM allocation.
        Block *block = reserve(VRAM, EXTRA_BYTES);
        if (!block) block = reserve(GPU, EXTRA_BYTES);
        if (block) {
            g.overflow = block->base;
            g.overflow_pages = EXTRA_PAGES;
            first = take_banked_pages(g.pages, PAGES, g.overflow_pages, count);
        }
    }
    if (first < 0) return -1;
    t->offset = (unsigned)first * PAGE_BYTES;
    t->capacity = count * PAGE_BYTES;
    g.live_pages += count;
#ifdef ALICE_DEVICE_TEST
    if (g.live_pages > g.peak_pages) g.peak_pages = g.live_pages;
#endif
    return 0;
}

static uint8_t *texture_base(const Texture *t) {
    return t->offset < TEX_BYTES ? g.pixels + t->offset : g.overflow + (t->offset - TEX_BYTES);
}

static void copy_level(uint8_t *dst, const void *rgba, unsigned w, unsigned h) {
    unsigned pitch = mip_pitch(w);
    if (pitch == w) memcpy(dst, rgba, w*h*4);
    else for (unsigned y = 0; y < h; ++y)
        memcpy(dst + y*pitch*4, (const uint8_t *)rgba + y*w*4, w*4);
}

int gxm_upload(unsigned id, unsigned w, unsigned h, const void *rgba, int rgb_only, int mipmap) {
    VALID(id < AG_TEXTURES && w && h && w <= 4096 && h <= 4096 && rgba);
    Texture *t = &g.textures[id];
    if (texture_upload_needs_drain(t->capacity, g.retired))
        TRY(acquire_resources(0));
    unsigned levels = mipmap ? mip_levels(w, h) : 1;
    unsigned bytes = mip_bytes(w, h, levels);
    if (t->capacity < bytes || t->last_use == g.serial) {
        release_pixels(t);
        if (allocate_pixels(t, bytes)) {
            if (levels == 1 || allocate_pixels(t, mip_size(w, h)))
                return rejected("texture pool exhausted", -1, __LINE__);
            levels = 1;
#ifdef ALICE_DEVICE_TEST
            ++g.trimmed;
#endif
        }
    }
    t->w = w;
    t->h = h;
    t->levels = levels;
    t->uploaded = 1;
    uint8_t *dst = texture_base(t);
    copy_level(dst, rgba, w, h);
    SceGxmTextureFormat format = rgb_only ? SCE_GXM_TEXTURE_FORMAT_X8U8U8U8_1BGR
                                         : SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR;
    TRY(sceGxmTextureInitLinear(&t->descriptor, dst, format, w, h, 1));
    TRY(sceGxmTextureSetMinFilter(&t->descriptor, SCE_GXM_TEXTURE_FILTER_LINEAR));
    TRY(sceGxmTextureSetMagFilter(&t->descriptor, SCE_GXM_TEXTURE_FILTER_LINEAR));
    return 0;
}

int gxm_mip(unsigned id, unsigned level, unsigned w, unsigned h, const void *rgba) {
    VALID(id < AG_TEXTURES && rgba && level);
    Texture *t = &g.textures[id];
    if (level >= t->levels) return 0;
    if (texture_mip_needs_drain(t->last_use))
        TRY(acquire_resources(0));
    VALID(level == t->uploaded && t->last_use != g.serial &&
          w == (unsigned)t->w >> level && h == (unsigned)t->h >> level);
    unsigned off = mip_bytes(t->w, t->h, level);
    VALID(off + mip_size(w,h) <= t->capacity);
    copy_level(texture_base(t) + off, rgba, w, h);
    ++t->uploaded;
#ifdef ALICE_DEVICE_TEST
    if (level == 1) ++g.chains;
#endif
    return 0;
}

int gxm_filter(unsigned id, int magnify, int linear, int mips, int trilinear) {
    VALID(id < AG_TEXTURES);
    Texture *t = &g.textures[id];
    if (!t->capacity) return 0;
    SceGxmTextureFilter filter = linear ? SCE_GXM_TEXTURE_FILTER_LINEAR : SCE_GXM_TEXTURE_FILTER_POINT;
    if (magnify) {
        TRY(sceGxmTextureSetMagFilter(&t->descriptor, filter));
    } else {
        unsigned count = mips ? t->uploaded : 1;
        TRY(sceGxmTextureSetMinFilter(&t->descriptor, filter));
        TRY(sceGxmTextureSetMipmapCount(&t->descriptor, count));
        TRY(sceGxmTextureSetMipFilter(&t->descriptor, count > 1 && trilinear ?
            SCE_GXM_TEXTURE_MIP_FILTER_ENABLED : SCE_GXM_TEXTURE_MIP_FILTER_DISABLED));
    }
    return 0;
}

#ifdef ALICE_DEVICE_TEST
void gxm_texture_stats(unsigned *pages, unsigned *chains, unsigned *trimmed, unsigned *overflow) {
    *pages = g.peak_pages;
    *chains = g.chains;
    *trimmed = g.trimmed;
    *overflow = g.overflow_pages;
}
#endif

void gxm_delete(unsigned id) {
    if (acquire_resources(0) < 0) {
        atomic_store(&display_error, -1);
        return;
    }
    if (id && id < AG_TEXTURES) release_pixels(&g.textures[id]);
}

int gxm_open(void) {
    atomic_store(&display_error, 0);
    atomic_store(&display_anchor, 0);
    atomic_store(&display_lead60, 0);
    atomic_store(&completed_turn, 0);
    atomic_store(&submitted_turn, 0);
    atomic_store(&vblank_clock.seq, 0);
    vblank_clock.vcount = vblank_clock.us = 0;
    for (unsigned i = 0; i < LEAD_RING; ++i) {
        atomic_store(&lead_ring[i].start_key, 0);
        lead_ring[i].lead = 0;
    }
    memset(&pace, 0, sizeof(pace));
    TRY(init_context());
    TRY(init_frames());
    TRY(init_programs());
    gxm_set_gamma(1.0f, 0.0f, 0.0f);
    const uint32_t white = 0xffffffff;
    TRY(gxm_upload(0, 1, 1, &white, 0, 0));
    draw_start();
    // The optional resident data must not compete with required shader
    // allocations or the draw thread's stack during GXM initialization.
    Block *faces = reserve(GPU, FACE_PAGES * FACE_UNIT);
    if (faces) g.face_pool = faces->base;
    return 0;
}

int gxm_stream(unsigned nv, unsigned ni, unsigned stride, uint8_t **vertices, uint16_t **indices, int repeat) {
    VALID(nv && nv <= 65535 && ni && ni <= 1048576);
    VALID(stride == sizeof(Vertex) || stride == PAINT_BYTES || stride == sizeof(PortalVertex));
    TRY(acquire_resources(1));
    // A previous stream is immutable until the GPU fence. Never share
    // across a new geometry span, even if the CPU arrays still match.
    int reuse = repeat && g.index_count == ni && g.index_serial == g.serial;
    unsigned bytes = (stride*nv + (reuse ? 0 : sizeof(uint16_t)*ni) + 15) & ~15u;
    unsigned offset;
    if (!stream_take(&g.span, STREAM_BYTES, bytes, &offset)) {
        TRY(acquire_resources(0));
        VALID(stream_take(&g.span, STREAM_BYTES, bytes, &offset));
    }
    g.face_id = 0;
    g.stride = stride;
    *vertices = g.vertices = g.stream + offset;
    if (reuse) {
        *indices = NULL;
    } else {
        *indices = g.indices = (uint16_t *)(g.vertices + nv*stride);
        g.index_count = ni;
        g.index_serial = g.serial;
    }
    return 0;
}

// Return 0 for ordinary streaming, 1 for a new resident range, 2 for
// identical immutable bytes. The index retention of the active batch is
// unchanged. This routine runs solely on the producer thread.
int gxm_face_stream(FaceKey *key, int repeat, uint8_t **v, uint16_t **idx) {
    if (!g.face_pool || !key->nv || key->nv > 65535 || !key->ni || key->ni > 1048576) return 0;
    TRY(acquire_resources(1));
    key->last = g.serial;
    int at, hit;
    if (repeat) {
        if (!g.face_id || g.index_serial != g.serial || g.index_count != key->ni ||
            !key->detail) return 0;
        at = g.face_id - 1;
        FaceSlot *entry = &g.faces.slots[at];
        if (entry->last != g.serial || !face_matches(&g.faces, at, key)) return 0;
        *v = g.vertices = g.face_pool + at*FACE_UNIT + key->nv * sizeof(Vertex);
        *idx = NULL;
        g.stride = PAINT_BYTES;
        hit = entry->ready;
        entry->ready = 1;
        g.face_id = 0;
    } else {
        unsigned bytes = key->nv * (sizeof(Vertex) + (key->detail ? PAINT_BYTES : 0));
        at = face_take(&g.faces, key, bytes + 2 * key->ni, &hit);
        if (at < 0) return 0;
        *v = g.vertices = g.face_pool + at*FACE_UNIT;
        *idx = g.indices = (uint16_t *)(g.vertices + bytes);
        g.face_id = at + 1;
        g.index_count = key->ni;
        g.index_serial = g.serial;
        g.stride = sizeof(Vertex);
    }
    return 1 + hit;
}

static int begin_scene(void) {
    if (g.in_scene) return 0;
    if (g.pending) TRY(acquire_resources(0));
#ifdef ALICE_DEVICE_TEST
    scene_start = sceKernelGetProcessTimeWide();
#endif
    TRY(atomic_load(&display_error));
    Frame *f = &g.frames[g.back];
    TRY(sceGxmBeginScene(g.ctx, 0, g.target, NULL, NULL, f->sync, &f->color, &g.depth));
    g.in_scene = 1;
    return 0;
}

// Source and destination need only their ordinary Draw alignment.
// Transfer fixed-size groups without a libc call or any out-of-bounds
// reads. Texture descriptors are still loaded individually below.
static inline void snapshot_draw(Draw *out, const Draw *in) {
    _Static_assert(sizeof(Draw) == 168, "GXM draw snapshot layout");
    uint8_t *dst = (uint8_t *)out;
    const uint8_t *src = (const uint8_t *)in;
    for (unsigned i = 0; i < 160; i += 32) {
        uint8x16_t a = vld1q_u8(src + i);
        uint8x16_t b = vld1q_u8(src + i + 16);
        vst1q_u8(dst + i, a);
        vst1q_u8(dst + i + 16, b);
    }
    vst1_u8(dst + 160, vld1_u8(src + 160));
}

int gxm_draw(const Draw *d) {
    VALID(g.stride == vertex_stride(d->texture[1]) || g.stride == sizeof(PortalVertex));
    TRY(begin_scene());
    // The geometry stream is append-only until the GPU fence. Snapshot
    // descriptors too, since a texture may be rebound or even deleted
    // while an earlier batch is still waiting for the submission thread.
    int parallel = queue.thread >= 0 && (g.pacing || queue.count);
    if (parallel && queue.count == DRAW_CHUNK) TRY(draw_flush(0));
    Packet direct;
    Packet *packet = parallel ? &queue.chunks[queue.producing].packets[queue.count] : &direct;
    packet->vertices = g.vertices;
    packet->indices = g.indices;
    packet->count = g.index_count;
    packet->portal = g.stride == sizeof(PortalVertex);
    snapshot_draw(&packet->state, d);
    for (unsigned i = 0; i <= !!d->texture[1]; ++i) {
        Texture *t = &g.textures[d->texture[i]];
        VALID(t->capacity);
        t->last_use = g.serial;
        packet->texture[i] = t->descriptor;
    }
    if (!parallel) return issue(packet, NULL);
    ++queue.count;
    return 0;
}

static inline unsigned fragment_for(const Draw *d) {
    unsigned f = (d->texture[1] ? LIGHT : FLAT) + (d->compare[0] != 0);
    if (d->fog[3] > 0) f += FOG_FLAT - FLAT;
    return f;
}

// Only the preceding successful draw in this immutable chunk can supply
// state. No retained pointer across waits, scene boundaries or failures.
// Viewports are compared as bytes, including signed zeros.
static int issue(const Packet *packet, const Packet *previous) {
    const Draw *d = &packet->state;
    static const SceGxmDepthFunc depths[] = {
        SCE_GXM_DEPTH_FUNC_ALWAYS, SCE_GXM_DEPTH_FUNC_LESS_EQUAL, SCE_GXM_DEPTH_FUNC_EQUAL
    };
    static const SceGxmCullMode cull[] = {SCE_GXM_CULL_NONE, SCE_GXM_CULL_CCW, SCE_GXM_CULL_CW};
    unsigned v = d->texture[1] ? WORLD : PAINT;
    // Detail 2x modulate (GL_DST_COLOR, GL_SRC_COLOR) treats 0.5 as neutral;
    // keep its source untinted and skip the gamma fragment shader completely
    // whenever r_gamma is at (or within ~2.5/255 of) default identity.
    float gamma[3];
    int use_gamma = 0;
    if (!(d->src == BF_DST && d->dst == BF_SRC)) {
        read_gamma(gamma);
        use_gamma = !gxm_gamma_is_near_identity(gamma);
    }
    unsigned f = fragment_for(d) + (use_gamma ? (G_FLAT - FLAT) : 0);
    const Draw *p = previous ? &previous->state : NULL;
    if (!p || previous->portal != packet->portal || p->src != d->src || p->dst != d->dst ||
        p->mask != d->mask || g.bound_f != f) {
        TRY(bind_pipeline(d, v, f, packet->portal));
        g.bound_f = f;
    }
    if (!p || memcmp(p->viewport, d->viewport, sizeof(d->viewport))) {
        const float *a = d->viewport;
        sceGxmSetViewport(g.ctx, a[0], a[1], a[2], a[3], a[4], a[5]);
    }
    if (!p || p->cull != d->cull)
        sceGxmSetCullMode(g.ctx, cull[d->cull]);
    if (!p || p->depth != d->depth)
        sceGxmSetFrontDepthFunc(g.ctx, depths[d->depth]);
    if (!p || p->write != d->write)
        sceGxmSetFrontDepthWriteEnable(g.ctx, d->write ? SCE_GXM_DEPTH_WRITE_ENABLED : SCE_GXM_DEPTH_WRITE_DISABLED);
    if (!p || p->bias != d->bias || p->units != d->units)
        sceGxmSetFrontDepthBias(g.ctx, d->bias, d->units);
    void *buf;
    TRY(sceGxmReserveVertexDefaultUniformBuffer(g.ctx, &buf));
    TRY(sceGxmSetUniformDataF(buf, g.matrix[v], 0, 16, d->matrix));
    if (g.compare[f] || g.fog[f] || g.gamma[f]) {
        TRY(sceGxmReserveFragmentDefaultUniformBuffer(g.ctx, &buf));
        if (g.compare[f]) TRY(sceGxmSetUniformDataF(buf, g.compare[f], 0, 4, d->compare));
        if (g.fog[f]) TRY(sceGxmSetUniformDataF(buf, g.fog[f], 0, 4, d->fog));
        if (g.gamma[f]) TRY(sceGxmSetUniformDataF(buf, g.gamma[f], 0, 3, gamma));
    }
    for (unsigned i = 0; i <= v; ++i) {
        SceGxmTexture texture = packet->texture[i];
        TRY(sceGxmTextureSetUAddrMode(&texture, d->clamp[i] & 1 ? SCE_GXM_TEXTURE_ADDR_CLAMP : SCE_GXM_TEXTURE_ADDR_REPEAT));
        TRY(sceGxmTextureSetVAddrMode(&texture, d->clamp[i] & 2 ? SCE_GXM_TEXTURE_ADDR_CLAMP : SCE_GXM_TEXTURE_ADDR_REPEAT));
        TRY(sceGxmSetFragmentTexture(g.ctx, i, &texture));
    }
    TRY(sceGxmSetVertexStream(g.ctx, 0, packet->vertices));
    TRY(sceGxmDraw(g.ctx, SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, packet->indices, packet->count));
    return 0;
}

int gxm_present(void) {
    TRY(begin_scene());
    TRY(draw_flush(1));
    Frame *f = &g.frames[g.back];
    unsigned turn = ++g.turn;
    atomic_store_explicit(&submitted_turn, turn, memory_order_release);
    Flip flip = { .base=f->pixels, .paced=g.pacing, .start_us=g.start_us, .turn=turn };
#ifdef ALICE_DEVICE_TEST
    flip.submission = g.serial;
    flip.frame_start = frame_start;
#endif
    TRY(sceGxmEndScene(g.ctx, NULL, NULL));
    g.in_scene = 0;
    g.pending = 1;
#ifdef ALICE_DEVICE_TEST
    uint64_t submitted = sceKernelGetProcessTimeWide();
#endif
    TRY(sceGxmPadHeartbeat(&f->color, f->sync));
    TRY(sceGxmDisplayQueueAddEntry(g.frames[g.front].sync, f->sync, &flip));
#ifdef ALICE_DEVICE_TEST
    gxm_render_timing.scene_us = submitted - scene_start;
    gxm_render_timing.submit_us = flip.frame_start ? submitted - flip.frame_start : 0;
    gxm_render_timing.finish_us = wait_us;
    gxm_render_timing.queue_us = sceKernelGetProcessTimeWide() - submitted;
    gxm_render_timing.submission = g.serial;
    gxm_render_timing.idle_us = idle_us;
    gxm_render_timing.join_us = queue.join_us;
    gxm_render_timing.issued = queue.submitted;
    if (!smp_active) gxm_last_timing = gxm_render_timing;
    queue.join_us = queue.submitted = 0;
    wait_us = 0;
#endif
    g.front = g.back;
    g.back = (g.back + 1) % SWAP_COUNT;
    return 0;
}

#ifndef ALICE_DEVICE_TEST
// Engine and render thread are idle. Capture one pristine title frame so
// the system overlay never composites over a previous dialog frame.
int gxm_dialog_capture(void *image) {
    if (!g.initialized || g.in_scene) return -1;
    sceGxmFinish(g.ctx);
    TRY(sceGxmDisplayQueueFinish());
    memcpy(image, g.frames[g.front].pixels, AG_WIDTH * AG_HEIGHT * 4);
    return 0;
}

int gxm_dialog_present(const void *image) {
    TRY(atomic_load(&display_error));
    Frame *f = &g.frames[g.back];
    memcpy(f->pixels, image, AG_WIDTH * AG_HEIGHT * 4);
    SceCommonDialogUpdateParam param = {0};
    param.renderTarget.colorFormat = SCE_GXM_COLOR_FORMAT_A8B8G8R8;
    param.renderTarget.surfaceType = SCE_GXM_COLOR_SURFACE_LINEAR;
    param.renderTarget.width = param.renderTarget.strideInPixels = AG_WIDTH;
    param.renderTarget.height = AG_HEIGHT;
    param.renderTarget.colorSurfaceData = f->pixels;
    param.displaySyncObject = f->sync;
    TRY(sceCommonDialogUpdate(&param));
    // Keep the last completed geometry turn. No stream pages were consumed.
    Flip flip = { .base=f->pixels, .turn=g.turn };
    TRY(sceGxmDisplayQueueAddEntry(g.frames[g.front].sync, f->sync, &flip));
    g.front = g.back;
    g.back = (g.back + 1) % SWAP_COUNT;
    return 0;
}

void gxm_dialog_finish(void) {
    sceGxmDisplayQueueFinish();
}
#endif

// Snapshot the last complete screen before its slot can be reused. A
// private cached copy keeps the worker independent of GXM and the ring.
int gxm_copy_display(void *pixels, unsigned bytes) {
    if (!g.initialized || !pixels || bytes != AG_WIDTH * AG_HEIGHT * 4) return -1;
    TRY(acquire_resources(0));
    const void *src = g.frames[g.front].pixels;
    if (!src) return -1;
    if (sceDmacMemcpy(pixels, src, bytes) < 0) memcpy(pixels, src, bytes);
    return 0;
}

// Read the last complete screen for save slots and screenshots. The
// displayed buffer is never the target of an open scene. Capture is rare
// and can afford a fence, unlike ordinary frames.
int gxm_read_rgb(unsigned x, unsigned y, unsigned w, unsigned h, uint8_t *dest) {
    if (!g.initialized || !dest || x > AG_WIDTH || y > AG_HEIGHT ||
        w > AG_WIDTH - x || h > AG_HEIGHT - y) return -1;
    TRY(acquire_resources(0));
    const uint32_t *frame = g.frames[g.front].pixels;
    if (!frame) return -1;
    for (unsigned j = 0; j < h; ++j) {
        const uint32_t *row = frame + (AG_HEIGHT - 1 - y - j) * AG_WIDTH + x;
        for (unsigned i = 0; i < w; ++i) {
            uint32_t p = row[i];
            *dest++ = p;
            *dest++ = p >> 8;
            *dest++ = p >> 16;
        }
    }
    return 0;
}

void gxm_close(void) {
    if (!g.initialized) return;
    draw_stop();
    if (g.in_scene) sceGxmEndScene(g.ctx, NULL, NULL);
    if (g.ctx) sceGxmFinish(g.ctx);
    sceGxmDisplayQueueFinish();
    for (unsigned i = 0; i < g.count; ++i)
        sceGxmShaderPatcherReleaseFragmentProgram(g.patcher, g.pipelines[i].fp);
    for (unsigned i = 0; i < 4; ++i)
        if (g.vp[i]) sceGxmShaderPatcherReleaseVertexProgram(g.patcher, g.vp[i]);
    for (unsigned i = 0; i < g.registered; ++i)
        sceGxmShaderPatcherUnregisterProgram(g.patcher, g.id[i]);
    if (g.patcher) sceGxmShaderPatcherDestroy(g.patcher);
    for (unsigned i = 0; i < SWAP_COUNT; ++i)
        if (g.frames[i].sync) sceGxmSyncObjectDestroy(g.frames[i].sync);
    if (g.target) sceGxmDestroyRenderTarget(g.target);
    if (g.ctx) sceGxmDestroyContext(g.ctx);
    free(g.host);
    while (g.nblocks) {
        Block *b = &g.blocks[--g.nblocks];
        if (b->kind == VERT_USSE) sceGxmUnmapVertexUsseMemory(b->base);
        else if (b->kind == FRAG_USSE) sceGxmUnmapFragmentUsseMemory(b->base);
        else sceGxmUnmapMemory(b->base);
        sceKernelFreeMemBlock(b->id);
    }
    sceGxmTerminate();
    memset(&g, 0, sizeof(g));
}
