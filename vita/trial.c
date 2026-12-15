// SPDX-License-Identifier: GPL-2.0-only
#include <psp2/ctrl.h>
#include <psp2/io/dirent.h>
#include "q_shared.h"
#include "client.h"
#include "trial.h"

// The game changes levels with gamemap, including the spawn selector
// on each return visit. This path carries player data and auto-saves.
// Only the private test SELF reads this fixed itinerary.
static const char *const campaignStops[] = {
    "gvillage", "pandemonium$player_start", "fortress1$fortress1_start1",
    "fortress2", "fortress1$fortress1_start2", "skool1$skool1_start1",
    "skool2$skool2_start1", "skool1$skool1_start2", "potears1$potears1_start1",
    "potears2$potears2_start1", "potears3$potears3_start1", "utemple",
    "garden1$garden1_start1", "garden2$garden2_start1", "garden3$garden3_start1",
    "garden4$garden4_start1", "centipede1$centipede1_start1", "centipede2$centipede2_start1",
    "wforest$wforest_start1", "wchess1$wchess1_start1", "wchess2$wchess2_start1",
    "rchess1$rchess1_start1", "funhouse$funhouse_start1", "hatter1$hatter1_start1",
    "hatter2", "jlair1$jlair1_start1", "jlair2$jlair2_start1",
    "wforest$wforest_start2", "hedge1$hedge1_start1", "tower1$tower1_start1",
    "hedge2$hedge2_start1", "tower2$tower2_start1", "hedge3$hedge3_start1",
    "tower3$tower3_start1", "grounds1$grounds1_start1", "grounds2$grounds2_start1",
    "facade$facade_start1", "keep$keep_start1", "qlair$qlair_start1",
};
static char levels[48][MAX_QPATH];
enum { CAMPAIGN_VISITS = sizeof(campaignStops) / sizeof(*campaignStops) };
_Static_assert(CAMPAIGN_VISITS <= sizeof(levels) / sizeof(*levels), "campaign itinerary too large");
static int campaign, checkSaves, restoring;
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
    checkSaves = !strcmp(request, "campaign-reload");
    campaign = checkSaves || !strcmp(request, "campaign");
    if (campaign) {
        empty_save_folder();
        count = CAMPAIGN_VISITS;
        for (int i = 0; i < count; ++i) {
            size_t length = strcspn(campaignStops[i], "$");
            if (!length || length >= MAX_QPATH - 9) Sys_Error("Invalid campaign map");
            Q_strncpyz(levels[i], campaignStops[i], length + 1);
        }
        Q_strncpyz(map, levels[0], MAX_QPATH);
        return 1;
    }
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
    if (campaign && first < 0) {
        const char *server = Cvar_VariableString("mapname");
        if (Q_stricmp(server, restoring ? levels[index_now] : campaignStops[index_now])) return 0;
        if (Q_stricmp(cl.mapname, expected))
            Sys_Error("Campaign preload path %s, expected %s", cl.mapname, expected);
        Com_Printf("TRIAL: %s=%d server=%s file=%s\n", restoring ? "reload" : "visit",
                   index_now + 1, server, cl.mapname);
    }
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
        if (restoring) {
            Com_Printf("TRIAL: reload PASS slots=%d\n", count - 1);
            return 1;
        }
        Com_Printf("TRIAL: %s PASS levels=%d\n", campaign ? "campaign" : "route", count);
        if (!checkSaves) return 1;
        // The first entry used map, so begin with the first gamemap save.
        index_now = 1;
        restoring = 1;
    }
    snapshots = 0;
    first = last = -1;
    if (restoring) {
        int slot = 0;
        for (int i = 1; i < index_now; ++i)
            if (!strcmp(levels[i], levels[index_now])) ++slot;
        Cbuf_AddText(va("loadgame %s%04d\n", levels[index_now], slot));
    } else if (campaign)
        Cbuf_AddText(va("gamemap \"%s\"\n", campaignStops[index_now]));
    else
        Cbuf_AddText(va("map %s\n", levels[index_now]));
    return 0;
}
