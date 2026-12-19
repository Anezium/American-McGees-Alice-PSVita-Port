// SPDX-License-Identifier: GPL-2.0-only
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include "tr_local.h"
#include "timing.h"
#include "gxm/device.h"

VitaFrameCost vita_cost;
static VitaFrameCost vita_cur, vita_pending;
static unsigned smp_backend_us;
static int smp_in_flight, smp_woke_frame;

#define TRACE(name, args, call, field) \
    extern void __real_##name args; \
    void __wrap_##name args { \
        unsigned start = sceKernelGetProcessTimeLow(); \
        __real_##name call; \
        vita_cur.field += sceKernelGetProcessTimeLow() - start; \
    }

TRACE(SV_Frame, (int ms), (ms), server)
TRACE(CL_Frame, (int ms), (ms), client)
TRACE(SCR_UpdateScreen, (void), (), screen)
TRACE(S_Update, (void), (), audio)
TRACE(R_RenderView, (void *parms), (parms), view)
TRACE(R_AddWorldSurfaces, (void), (), world)
// Keep the camera with its submission through the SMP handoff. The next
// snapshot can already be facing a different way when a frame is reported.
extern void __real_RE_RenderScene(const refdef_t *fd);
void __wrap_RE_RenderScene(const refdef_t *fd) {
    if (!(fd->rdflags & RDF_NOWORLDMODEL))
        VectorCopy(fd->viewaxis[0], vita_cur.forward);
    unsigned start = sceKernelGetProcessTimeLow();
    __real_RE_RenderScene(fd);
    vita_cur.scene += sceKernelGetProcessTimeLow() - start;
}

extern void __real_RB_ExecuteRenderCommands(const void *cmd);
void __wrap_RB_ExecuteRenderCommands(const void *cmd) {
    unsigned start = sceKernelGetProcessTimeLow();
    __real_RB_ExecuteRenderCommands(cmd);
    unsigned elapsed = sceKernelGetProcessTimeLow() - start;
    if (glConfig.smpActive) smp_backend_us += elapsed;
    else vita_cur.backend += elapsed;
}

extern void __real_GLimp_FrontEndSleep(void);
void __wrap_GLimp_FrontEndSleep(void) {
    __real_GLimp_FrontEndSleep();
    if (smp_in_flight) {
        vita_cost = vita_pending;
        vita_cost.backend = smp_backend_us;
        smp_backend_us = 0;
        smp_in_flight = 0;
    }
}

extern void __real_GLimp_WakeRenderer(void *data);
void __wrap_GLimp_WakeRenderer(void *data) {
    if (data) {
        vita_pending = vita_cur;
        smp_woke_frame = 1;
        smp_in_flight = 1;
    }
    __real_GLimp_WakeRenderer(data);
}

// Expensive per-draw clocks are opt-in. Sample at a prime interval so
// periodic updates do not always coincide with the instrumented frame.
static int details, sample;
static unsigned frame;
void Vita_TraceDetails(int enable) { details = enable; }
#define SAMPLE(name, args, call, field) \
    extern void __real_##name args; \
    void __wrap_##name args { \
        if (!sample) { __real_##name call; return; } \
        unsigned start = sceKernelGetProcessTimeLow(); \
        __real_##name call; \
        vita_cur.field += sceKernelGetProcessTimeLow() - start; \
    }

SAMPLE(R_AddBrushModelSurfaces, (void *ent), (ent), brush)
SAMPLE(R_AddTikiSurfaces, (void *ent), (ent), tiki)
SAMPLE(RB_SkelMesh, (void *surface), (surface), skel)
SAMPLE(RB_TikiMesh, (void *surface), (surface), mesh)
SAMPLE(RB_EndSurface, (void), (), batch)
SAMPLE(RB_StageIteratorSky, (void), (), sky)
SAMPLE(RB_BeginSurface, (shader_t *shader, int fog), (shader, fog), begin)
SAMPLE(R_Sphere_SetupEntity, (void), (), light)
SAMPLE(R_TransformDlights, (int n, dlight_t *dl, orientationr_t *basis), (n, dl, basis), transform)
SAMPLE(R_RotateForEntity, (const trRefEntity_t *e, const viewParms_t *view, orientationr_t *basis), (e, view, basis), orient)
SAMPLE(R_DrawLensFlares, (void), (), flares)
SAMPLE(RB_RenderFlares, (void), (), flares)
SAMPLE(RB_ShadowFinish, (void), (), shadow)
SAMPLE(GLimp_EndFrame, (void), (), swap)
SAMPLE(RE_AddRefEntityToScene, (const refEntity_t *ent), (ent), add_entity)
SAMPLE(RE_AddRefSpriteToScene, (const refEntity_t *ent), (ent), add_sprite)
SAMPLE(CG_ProcessSnapshots, (void), (), snapshot)
SAMPLE(CG_PredictPlayerState, (void), (), predict)
SAMPLE(CG_AddPacketEntities, (void), (), entities)
SAMPLE(CG_AddTempModels, (void), (), temp)
SAMPLE(CG_AddMarks, (void), (), marks)
SAMPLE(CG_AddBeams, (void), (), beams)
SAMPLE(CG_ModelAnim, (void *cent), (cent), modelanim)
SAMPLE(CG_ModelAnimHinted, (void *cent, const void *hint), (cent, hint), modelanim)
SAMPLE(CG_Splash, (void *cent), (cent), splash)
SAMPLE(CG_Emitter, (void *cent), (cent), emitter)
SAMPLE(CG_Rope, (void *cent), (cent), rope)
SAMPLE(CG_UpdateEntity, (int handle, refEntity_t *model, void *cent), (handle, model, cent), update)

#define MARK_ARGS (int count, const vec3_t *p, const vec3_t projection, int cap, \
                   vec3_t out, int max, markFragment_t *fragments)
extern int __real_R_MarkFragments MARK_ARGS;
int __wrap_R_MarkFragments MARK_ARGS {
    unsigned t = sample ? sceKernelGetProcessTimeLow() : 0;
    int n = __real_R_MarkFragments(count, p, projection, cap, out, max, fragments);
    if (sample) {
        ++vita_cur.mark_calls;
        vita_cur.fragments += sceKernelGetProcessTimeLow() - t;
    }
    return n;
}
#undef MARK_ARGS

// Inclusive submeasurements of traces from other cgame units, e.g.
// emitters. Internal calls in cg_predict.c do not cross a link boundary.
#define TRACE_ARGS (trace_t *result, const vec3_t start, const vec3_t mins, \
                    const vec3_t maxs, const vec3_t end, int skip, int mask, \
                    qboolean cylinder, int entities, const char *description)
extern void __real_CG_Trace TRACE_ARGS;
void __wrap_CG_Trace TRACE_ARGS {
    unsigned t = sample ? sceKernelGetProcessTimeLow() : 0;
    __real_CG_Trace(result, start, mins, maxs, end, skip, mask, cylinder, entities, description);
    if (sample) {
        ++vita_cur.cg_traces;
        vita_cur.cg_trace += sceKernelGetProcessTimeLow() - t;
    }
}
#undef TRACE_ARGS

extern int __real_CG_PointContents(const vec3_t point, int skip);
int __wrap_CG_PointContents(const vec3_t point, int skip) {
    unsigned t = sample ? sceKernelGetProcessTimeLow() : 0;
    int contents = __real_CG_PointContents(point, skip);
    if (sample) {
        ++vita_cur.cg_points;
        vita_cur.cg_contents += sceKernelGetProcessTimeLow() - t;
    }
    return contents;
}

// The backend uses a function table, so direct linker wraps miss these.
// Only change the dispatch during sampled frames of the single-threaded
// private renderer. Surface times include any overflow batch they flush.
typedef void (*SurfaceFn)(void *);
static SurfaceFn surface[SF_NUM_SURFACE_TYPES];
#define TRACE_SURFACE(name, field) \
    static void trace_##name(void *p) { \
        unsigned start = sceKernelGetProcessTimeLow(); \
        surface[name](p); \
        vita_cur.field += sceKernelGetProcessTimeLow() - start; \
        if (name == SF_SPRITE) ++vita_cur.count_sprite; \
        if (name == SF_FACE) ++vita_cur.count_face; \
        if (name == SF_GRID) ++vita_cur.count_grid; \
    }
TRACE_SURFACE(SF_FACE, face)
TRACE_SURFACE(SF_GRID, grid)
TRACE_SURFACE(SF_TRIANGLES, triangles)
TRACE_SURFACE(SF_POLY, poly)
TRACE_SURFACE(SF_SPRITE, sprite)

static unsigned stream_start;
// Keep index reuse identical to the normal renderer even if the compiler
// cannot turn the call into a tail call.
extern __typeof__(gxm_stream) __real_gxm_stream, __wrap_gxm_stream;
int __wrap_gxm_stream(unsigned nv, unsigned ni, unsigned stride, uint8_t **v, uint16_t **idx, int repeat) {
    if (sample) stream_start = sceKernelGetProcessTimeLow();
    return __real_gxm_stream(nv, ni, stride, v, idx, repeat);
}
extern int __real_gxm_draw(const Draw *draw);
int __wrap_gxm_draw(const Draw *draw) {
    if (!sample) return __real_gxm_draw(draw);
    unsigned start = sceKernelGetProcessTimeLow();
    if (stream_start) vita_cur.pack += start - stream_start;
    stream_start = 0;
    int result = __real_gxm_draw(draw);
    vita_cur.draw += sceKernelGetProcessTimeLow() - start;
    vita_cur.count++;
    return result;
}

// Sys_Print can also be called from a worker. Charge only the engine thread.
static SceUID engine = -1;
static int in_read;
extern void __real_Com_Frame(void);
void __wrap_Com_Frame(void) {
    __atomic_store_n(&engine, sceKernelGetThreadId(), __ATOMIC_RELAXED);
    memset(&vita_cur, 0, sizeof(vita_cur));
    smp_woke_frame = 0;
    in_read = 0;
    sample = !glConfig.smpActive && details && ++frame % 23 == 0;
    if (sample) {
        stream_start = 0;
        memcpy(surface, rb_surfaceTable, sizeof(surface));
        rb_surfaceTable[SF_FACE] = trace_SF_FACE;
        rb_surfaceTable[SF_GRID] = trace_SF_GRID;
        rb_surfaceTable[SF_TRIANGLES] = trace_SF_TRIANGLES;
        rb_surfaceTable[SF_POLY] = trace_SF_POLY;
        rb_surfaceTable[SF_SPRITE] = trace_SF_SPRITE;
    }
    __real_Com_Frame();
    if (sample) memcpy(rb_surfaceTable, surface, sizeof(surface));
    sample = 0;
    if (glConfig.smpActive) {
        if (smp_woke_frame && smp_in_flight)
            vita_pending = vita_cur;
    } else {
        vita_cost = vita_cur;
    }
    __atomic_store_n(&engine, -1, __ATOMIC_RELAXED);
}

extern void __real_Sys_Print(const char *msg);
// Developer-only heartbeats and save progress can block on the card for
// several milliseconds. Retain them in the report. Keep errors synchronous.
static char heartbeats[131072];
static int progress_line(const char *msg) {
    static const char *const prefixes[] = {
        "GXM: present=", "Saving game...", "SV_ArchiveLevelFile()",
        "SV_ArchiveServerFile(", "G_ArchiveLevel: ActiveList has ",
        "copy " VITA_DATA_DIR "/save/", "VITA: save committed "
    };
    for (unsigned i = 0; i < sizeof(prefixes) / sizeof(*prefixes); ++i)
        if (!strncmp(msg, prefixes[i], strlen(prefixes[i]))) return 1;
    return 0;
}
static unsigned used;
static int buffering;

// Keep cold-path timings independent of the periodic per-draw samples.
// File names and elapsed times stay in RAM until the measured scene ends.
static struct {
    const char *what;
    char name[96];
    unsigned when, us;
} event[96];
static unsigned eventCount, sceneStart, saveMark;
static void record(const char *what, const char *name, unsigned start, unsigned minimum) {
    unsigned us = sceKernelGetProcessTimeLow() - start;
    if (us < minimum || eventCount == sizeof(event) / sizeof(*event)) return;
    event[eventCount].what = what;
    event[eventCount].when = start - sceneStart;
    event[eventCount].us = us;
    Q_strncpyz(event[eventCount].name, name ? name : "", sizeof(event[0].name));
    ++eventCount;
}

#define ON_DEMAND(type, func, args, call, path) \
    extern type __real_##func args; \
    type __wrap_##func args { \
        if (!details || !buffering || __atomic_load_n(&engine, __ATOMIC_RELAXED) != sceKernelGetThreadId()) \
            return __real_##func call; \
        unsigned start = sceKernelGetProcessTimeLow(); \
        type result = __real_##func call; \
        record(#func, path, start, 1000); \
        return result; \
    }

ON_DEMAND(qhandle_t, RE_RegisterModel, (const char *name), (name), name)
ON_DEMAND(int, S_RegisterSound, (const char *name), (name), name)
ON_DEMAND(shader_t *, R_FindShader, (const char *name, int idx, int mip, int pic, int wrap),
          (name, idx, mip, pic, wrap), name)
ON_DEMAND(int, FS_FOpenFileRead, (const char *name, fileHandle_t *f, qboolean unique, qboolean quiet),
          (name, f, unique, quiet), name)

extern int __real_FS_FreeDiskSpaceKB(void);
extern void __real_Vita_SaveBegin(const char *name);
extern void __real_FS_CopyGameFile(const char *from, const char *to);
extern int __real_Vita_SaveThumbnail(const char *path, int source, int w, int h);
extern int __real_Vita_SaveEnd(int ok);

int __wrap_FS_FreeDiskSpaceKB(void) {
    unsigned start = sceKernelGetProcessTimeLow();
    int result = __real_FS_FreeDiskSpaceKB();
    if (buffering) {
        record("space", "", start, 0);
        saveMark = sceKernelGetProcessTimeLow();
    }
    return result;
}
void __wrap_Vita_SaveBegin(const char *name) {
    if (buffering && saveMark) record("slot", name, saveMark, 0);
    unsigned start = sceKernelGetProcessTimeLow();
    __real_Vita_SaveBegin(name);
    if (buffering) record("begin", name, start, 0);
}
void __wrap_FS_CopyGameFile(const char *from, const char *to) {
    unsigned start = sceKernelGetProcessTimeLow();
    __real_FS_CopyGameFile(from, to);
    if (buffering) {
        record("persist", to, start, 0);
        saveMark = sceKernelGetProcessTimeLow();
    }
}
int __wrap_Vita_SaveThumbnail(const char *path, int source, int w, int h) {
    if (buffering && saveMark) record("archive", path, saveMark, 0);
    unsigned start = sceKernelGetProcessTimeLow();
    int result = __real_Vita_SaveThumbnail(path, source, w, h);
    if (buffering) record("thumbnail", path, start, 0);
    return result;
}
int __wrap_Vita_SaveEnd(int ok) {
    unsigned start = sceKernelGetProcessTimeLow();
    int result = __real_Vita_SaveEnd(ok);
    if (buffering) record("publish", "", start, 0);
    saveMark = 0;
    return result;
}

void Vita_TimeScene(int active) {
    buffering = active;
    if (active) {
        saveMark = eventCount = 0;
        sceneStart = sceKernelGetProcessTimeLow();
    }
    if (!active && used) {
        __real_Sys_Print(heartbeats);
        used = 0;
    }
    if (!active) {
        for (unsigned i = 0; i < eventCount; ++i)
            Com_Printf("COLD: at_us=%u us=%u op=%s name=%s\n",
                       event[i].when, event[i].us, event[i].what, event[i].name);
        eventCount = 0;
    }
}
void __wrap_Sys_Print(const char *msg) {
    unsigned start = sceKernelGetProcessTimeLow();
    int main_thread = __atomic_load_n(&engine, __ATOMIC_RELAXED) == sceKernelGetThreadId();
    if (main_thread && buffering && progress_line(msg) &&
        strlen(msg) < sizeof(heartbeats) - used) {
        size_t len = strlen(msg);
        memcpy(heartbeats + used, msg, len + 1);
        used += len;
    } else {
        __real_Sys_Print(msg);
    }
    if (main_thread)
        vita_cur.log += sceKernelGetProcessTimeLow() - start;
}

// The game module imports ReadFileEx directly. Measure both entry points
// and charge a nested read only once, on the engine thread.
static int measure_read(void) {
    if (__atomic_load_n(&engine, __ATOMIC_RELAXED) != sceKernelGetThreadId() || in_read) return 0;
    in_read = 1;
    return 1;
}

static void record_read(const char *path, unsigned start) {
    unsigned cost = sceKernelGetProcessTimeLow() - start;
    in_read = 0;
    vita_cur.reads += cost;
    if (cost > vita_cur.longest) {
        vita_cur.longest = cost;
        Q_strncpyz(vita_cur.file, path, sizeof(vita_cur.file));
    }
}

extern int __real_FS_ReadFile(const char *path, void **out);
int __wrap_FS_ReadFile(const char *path, void **out) {
    if (!measure_read()) return __real_FS_ReadFile(path, out);
    unsigned start = sceKernelGetProcessTimeLow();
    int result = __real_FS_ReadFile(path, out);
    record_read(path, start);
    return result;
}

extern int __real_FS_ReadFileEx(const char *path, void **out, qboolean quiet);
int __wrap_FS_ReadFileEx(const char *path, void **out, qboolean quiet) {
    if (!measure_read()) return __real_FS_ReadFileEx(path, out, quiet);
    unsigned start = sceKernelGetProcessTimeLow();
    int result = __real_FS_ReadFileEx(path, out, quiet);
    record_read(path, start);
    return result;
}
