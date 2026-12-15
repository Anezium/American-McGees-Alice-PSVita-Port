// SPDX-License-Identifier: GPL-2.0-only
#include <psp2/ctrl.h>
#include <psp2/io/dirent.h>
#include "q_shared.h"
#include "client.h"
#include "trial.h"

static char levels[48][MAX_QPATH];
static int count, index_now, first = -1, last = -1, snapshots;
static int checkpoint, phase, origin_time, phase_time;
static vec3_t origin;

static void empty_save_folder(void) {
    SceIoDirent item;
    SceUID dir = sceIoDopen(VITA_DATA_DIR "/save");
    if (dir < 0) Sys_Error("Trial needs a clean save directory");
    int status;
    while ((status = sceIoDread(dir, &item)) > 0) {
        if (strcmp(item.d_name, ".") && strcmp(item.d_name, "..")) {
            sceIoDclose(dir);
            Sys_Error("Refusing to run trial with existing saves");
        }
    }
    sceIoDclose(dir);
    if (status < 0) Sys_Error("Cannot check trial save directory");
}

int Vita_TrialInit(const char *request, char *map) {
    checkpoint = !strcmp(request, "save-hatter1");
    if (!checkpoint && strncmp(request, "route-", 6)) return 0;
    empty_save_folder();
    const char *p = request + (checkpoint ? 5 : 6);
    for (;;) {
        size_t n = strspn(p, "abcdefghijklmnopqrstuvwxyz0123456789_");
        if (!n || n >= MAX_QPATH - 9 || count >= 48 || (p[n] && p[n] != ','))
            Sys_Error("Invalid trial itinerary");
        Q_strncpyz(levels[count++], p, n + 1);
        if (!p[n]) break;
        p += n + 1;
    }
    Q_strncpyz(map, levels[0], MAX_QPATH);
    return 1;
}

// Save at rest, walk away, reload through the server, then move again.
// Simulation time (not card or emulator speed) drives the input windows.
void Vita_TrialPad(SceCtrlData *pad) {
    if (!checkpoint) return;
    pad->buttons = 0;
    pad->lx = pad->ly = pad->rx = pad->ry = 128;
    int dt = cl.snap.serverTime - phase_time;
    if ((phase == 1 || phase == 3) && dt >= 400 && dt < 1700)
        pad->ly = 0;
}

static int save_trial(int t) {
    vec3_t delta;
    VectorSubtract(origin, cl.snap.ps.origin, delta);
    float moved = DotProduct(delta, delta);
    if (!phase && t - first >= 6000) {
        int kb = FS_FreeDiskSpaceKB();
        Com_Printf("TRIAL: free space = %d KB\n", kb);
        if (kb < 4096) Sys_Error("Trial needs space for a save");
        VectorCopy(cl.snap.ps.origin, origin);
        origin_time = phase_time = t;
        phase = 1;
        Com_Printf("TRIAL: saving at %d pos=%.2f,%.2f,%.2f\n", t, origin[0], origin[1], origin[2]);
        Cbuf_AddText("savegame vitatest\n");
    } else if (phase == 1 && t - phase_time >= 2500) {
        if (moved < 100 * 100) Sys_Error("No movement before load");
        Com_Printf("TRIAL: loading at %d distance=%.2f\n", t, sqrt(moved));
        phase_time = t;
        phase = 2;
        Cbuf_AddText("loadgame vitatest\n");
    } else if (phase == 2 && t < phase_time && t >= origin_time - 100) {
        if (t > origin_time + 1500 || moved > 8 * 8) Sys_Error("Save did not recover original state");
        Com_Printf("TRIAL: restored at %d distance=%.2f\n", t, sqrt(moved));
        phase_time = t;
        phase = 3;
    } else if (phase == 3 && t - phase_time >= 2500) {
        if (moved < 100 * 100) Sys_Error("No movement after load");
        Com_Printf("TRIAL: save-load PASS distance=%.2f\n", sqrt(moved));
        return 1;
    }
    return 0;
}

int Vita_TrialFrame(void) {
    char expected[MAX_QPATH];
    Com_sprintf(expected, sizeof(expected), "maps/%s.bsp", levels[index_now]);
    if (Q_stricmp(cl.mapname, expected)) return 0;
    int t = cl.snap.serverTime;
    if (t == last) return 0;
    last = t;
    if (first < 0) first = t;
    ++snapshots;
    if (snapshots == 1 || !(snapshots % 10))
        Com_Printf("VITA: active snapshot %d time=%d entities=%d\n",
                   cl.snap.messageNum, t, cl.snap.numEntities);
    if (checkpoint) return save_trial(t);
    if (t - first < 5000 || snapshots < 30) return 0;
    Com_Printf("TRIAL: level=%s snapshots=%d elapsed=%d\n", levels[index_now], snapshots, t - first);
    if (++index_now == count) {
        Com_Printf("TRIAL: route PASS levels=%d\n", count);
        return 1;
    }
    snapshots = 0;
    first = last = -1;
    Cbuf_AddText(va("map %s\n", levels[index_now]));
    return 0;
}
