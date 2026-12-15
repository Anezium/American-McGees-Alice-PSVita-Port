// SPDX-License-Identifier: GPL-2.0-only
// Opportunistic static-light visibility during geometry preparation.
// Only destinations are predicted. Results are evaluated for this draw
// list, and accepted only for identical input bytes and collision mode.
#pragma once

extern "C" int CM_VitaLightMode(void);
extern "C" int CM_VitaReadLight(const vec3_t a, const vec3_t b, int noCurves);

enum { VITA_RAY_LIGHTS = 32, VITA_RAY_JOBS = 12 };

struct vitaLightHint_t {
    vec3_t ends[VITA_RAY_LIGHTS];
    unsigned frame, count;
};

struct vitaLightWork_t {
    vec3_t origin;
    vec3_t ends[VITA_RAY_LIGHTS];
    unsigned count;
    int hits[VITA_RAY_LIGHTS];
    unsigned ready;
};

static struct {
    // All hints and the job lookup table belong to the submitting thread.
    vitaLightHint_t hints[64];
    vitaLightWork_t *lookup[64];
    unsigned frame;
    unsigned active;
    // The following prefix is frozen at the same fence as the pose jobs.
    vitaLightWork_t jobs[VITA_RAY_JOBS];
    unsigned count;
    int mode;
#ifdef ALICE_VITA_VERIFY_RAYS
    unsigned checked, asked, planned, late, changed, blocked, offered, sampled;
#endif
} rays;

static unsigned RB_VitaRaySlot(const trRefEntity_t *ent) {
    return ((unsigned)ent->e.entityNumber * 2654435761u) >> 26;
}

int RB_VitaBeginLightPrep(void) {
    rays.count = 0;
    // The HUD can emit many separate model views between two world views.
    if (backEnd.refdef.rdflags & RDF_NOWORLDMODEL) return 0;
    ++rays.frame;
    if (!rays.active) return 0;
    --rays.active;
    memset(rays.lookup, 0, sizeof(rays.lookup));
    rays.mode = CM_VitaLightMode();
    return rays.mode >= 0;
}

void RB_VitaOfferLights(const trRefEntity_t *ent) {
#ifdef ALICE_VITA_VERIFY_RAYS
    ++rays.offered;
#endif
    unsigned id = RB_VitaRaySlot(ent);
    const vitaLightHint_t &hint = rays.hints[id];
    if (rays.frame - hint.frame > 6u || hint.count < 4 ||
        rays.count == VITA_RAY_JOBS || rays.lookup[id]) return;

    vitaLightWork_t *job = &rays.jobs[rays.count];
#ifdef ALICE_VITA_VERIFY_RAYS
    ++rays.sampled;
#endif
    float radius;
    vec3_t center;
    if (!R_Sphere_DeriveOrigin(ent, job->origin, center, &radius)) return;
    job->count = hint.count;
    memcpy(job->ends, hint.ends, job->count * sizeof(vec3_t));
    __atomic_store_n(&job->ready, 0u, __ATOMIC_RELAXED);
    rays.lookup[id] = job;
    ++rays.count;
#ifdef ALICE_VITA_VERIFY_RAYS
    rays.planned += job->count;
#endif
}

// Called only by the geometry worker. No writes to the renderer or CM
// world. Publish small groups, so a partially prepared actor is useful.
int RB_VitaTraceLights(unsigned index) {
    if (index >= rays.count) return 0;
    vitaLightWork_t &job = rays.jobs[index];
    for (unsigned i = 0; i < job.count; ++i) {
        job.hits[i] = CM_VitaReadLight(job.origin, job.ends[i], rays.mode);
        if ((i & 3) == 3 || i + 1 == job.count)
            __atomic_store_n(&job.ready, i + 1, __ATOMIC_RELEASE);
    }
    return 1;
}

// No waiting on a worker and no reuse across frames. An alias in the
// hint table can only cause a miss. An unsupported brush also falls back.
static int RB_VitaLightBlocked(const vec3_t origin, const vec3_t end) {
    unsigned id = RB_VitaRaySlot(backEnd.currentEntity);
    vitaLightHint_t &hint = rays.hints[id];
    if (hint.frame != rays.frame) {
        hint.frame = rays.frame;
        hint.count = 0;
    }
    if (hint.count == VITA_RAY_LIGHTS) return CM_VitaLightBlocked(origin, end);
    unsigned i = hint.count++;
    VectorCopy(end, hint.ends[i]);
    if (i >= 3) rays.active = 6;

    const vitaLightWork_t *job = rays.count ? rays.lookup[id] : NULL;
    int hit = -1;
    if (job && i < __atomic_load_n(&job->ready, __ATOMIC_ACQUIRE)) {
        if (!memcmp(origin, job->origin, sizeof(vec3_t)) &&
            !memcmp(end, job->ends[i], sizeof(vec3_t)) && CM_VitaLightMode() == rays.mode) {
            hit = job->hits[i];
        }
#ifdef ALICE_VITA_VERIFY_RAYS
        else ++rays.changed;
    } else if (job) {
        ++rays.late;
#endif
    }
#ifdef ALICE_VITA_VERIFY_RAYS
    int expected = CM_VitaLightBlocked(origin, end);
    if (hit >= 0) {
        ++rays.checked;
        rays.blocked += hit;
        if (hit != expected) ri.Error(ERR_FATAL, "Geometry worker light mismatch");
    }
    if (!(++rays.asked & 4095u))
        ri.Printf(PRINT_ALL, "RAY PROOF: checked=%u blocked=%u asked=%u planned=%u late=%u changed=%u at=%u offered=%u sampled=%u\n",
                  rays.checked, rays.blocked, rays.asked, rays.planned, rays.late, rays.changed, rays.frame, rays.offered, rays.sampled);
    return expected;
#else
    return hit < 0 ? CM_VitaLightBlocked(origin, end) : hit;
#endif
}
