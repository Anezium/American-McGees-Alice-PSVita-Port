// SPDX-License-Identifier: GPL-2.0-only
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include "q_shared.h"
#include "qcommon.h"
#include "timing.h"

VitaFrameCost vita_cost;

#define TRACE(name, args, call, field) \
    extern void __real_##name args; \
    void __wrap_##name args { \
        unsigned start = sceKernelGetProcessTimeLow(); \
        __real_##name call; \
        vita_cost.field += sceKernelGetProcessTimeLow() - start; \
    }

TRACE(SV_Frame, (int ms), (ms), server)
TRACE(CL_Frame, (int ms), (ms), client)
TRACE(SCR_UpdateScreen, (void), (), screen)
TRACE(RB_ExecuteRenderCommands, (const void *cmd), (cmd), backend)
TRACE(S_Update, (void), (), audio)
TRACE(R_RenderView, (void *parms), (parms), view)
TRACE(R_AddWorldSurfaces, (void), (), world)

// Sys_Print can also be called from a worker. Charge only the engine thread.
static SceUID engine = -1;
extern void __real_Com_Frame(void);
void __wrap_Com_Frame(void) {
    __atomic_store_n(&engine, sceKernelGetThreadId(), __ATOMIC_RELAXED);
    memset(&vita_cost, 0, sizeof(vita_cost));
    __real_Com_Frame();
    __atomic_store_n(&engine, -1, __ATOMIC_RELAXED);
}

extern void __real_Sys_Print(const char *msg);
void __wrap_Sys_Print(const char *msg) {
    unsigned start = sceKernelGetProcessTimeLow();
    __real_Sys_Print(msg);
    if (__atomic_load_n(&engine, __ATOMIC_RELAXED) == sceKernelGetThreadId())
        vita_cost.log += sceKernelGetProcessTimeLow() - start;
}

extern int __real_FS_ReadFile(const char *path, void **out);
int __wrap_FS_ReadFile(const char *path, void **out) {
    unsigned start = sceKernelGetProcessTimeLow();
    int result = __real_FS_ReadFile(path, out);
    unsigned cost = sceKernelGetProcessTimeLow() - start;
    vita_cost.reads += cost;
    if (cost > vita_cost.longest) {
        vita_cost.longest = cost;
        Q_strncpyz(vita_cost.file, path, sizeof(vita_cost.file));
    }
    return result;
}
