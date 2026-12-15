// SPDX-License-Identifier: GPL-2.0-only
// Static sphere lighting. Predict *which* actors are worth preparing, but
// derive every position, ray and projection from this view's immutable inputs.
#pragma once

extern "C" int CM_VitaLightMode(void);
extern "C" int CM_VitaReadLight(const vec3_t a, const vec3_t b, int noCurves);
extern "C" int CM_VitaReadLightSafe(const vec3_t a, const vec3_t b, int noCurves);
static inline float R_Sphere_Axis(const vec3_t v, const vec3_t squares, float radius, int side);

enum { VITA_PROBE_LIMIT = 96, VITA_PROBE_JOBS = 12 };
struct vitaProjection_t {
    spherel_t *source;
    int clear;
    float falloff;
    float axis[6];
};

struct vitaProbe_t {
    const trRefEntity_t *entity;
    vec3_t origin, local, position, axis[3];
    float radius;
    unsigned ready;
    unsigned count;
    vitaProjection_t lights[VITA_PROBE_LIMIT];
};

// Only this view of each source is read off the main thread. In particular
// never snapshot the mutable reference_count at the end of spherel_t.
static struct {
    unsigned wanted[64], frame;
    vitaProbe_t *lookup[64];
    vitaProbe_t jobs[VITA_PROBE_JOBS];
    unsigned count;
    int mode;
    const world_t *world;
    byte areas[MAX_MAP_AREA_BYTES];
#ifdef ALICE_VITA_VERIFY_PROBES
    unsigned planned, hits, missed, compared, checked;
#endif
} probes;

static unsigned RB_VitaProbeSlot(const trRefEntity_t *ent) {
    return ((unsigned)ent->e.entityNumber * 2654435761u) >> 26;
}

int RB_VitaBeginLightPrep(void) {
    probes.count = 0;
    if (backEnd.refdef.rdflags & RDF_NOWORLDMODEL) return 0;
    ++probes.frame;
    if (!tr.world || !tr.world->vis || tr.numSLights < 4 || r_light_lines->integer) return 0;
    probes.mode = glConfig.smpActive ? backEnd.cmNoCurves : CM_VitaLightMode();
    if (probes.mode < 0) return 0;
    probes.world = tr.world;
    memcpy(probes.areas, backEnd.refdef.areamask, sizeof(probes.areas));
    memset(probes.lookup, 0, sizeof(probes.lookup));
    return 1;
}

void RB_VitaOfferLights(const trRefEntity_t *ent) {
    const unsigned id = RB_VitaProbeSlot(ent);
    if (!probes.wanted[id] || probes.frame - probes.wanted[id] > 4u ||
        probes.count == VITA_PROBE_JOBS || probes.lookup[id]) return;

    vitaProbe_t &job = probes.jobs[probes.count];
    if (!R_Sphere_DeriveOrigin(ent, job.origin, job.local, &job.radius)) return;
    VectorCopy(ent->e.origin, job.position);
    memcpy(job.axis, ent->e.axis, sizeof(job.axis));
    job.entity = ent;
    job.count = 0;
    __atomic_store_n(&job.ready, 0u, __ATOMIC_RELAXED);
    probes.lookup[id] = &job;
    ++probes.count;
#ifdef ALICE_VITA_VERIFY_PROBES
    ++probes.planned;
#endif
}

static void RB_VitaProjectSource(const vitaProbe_t &job, vitaProjection_t &out) {
    const spherel_t *light = out.source;
    vec3_t diff, local;
    VectorSubtract(light->origin, job.position, diff);
    for (int i = 0; i < 3; ++i)
        local[i] = DotProduct(diff, job.axis[i]) - job.local[i];
    float inverse = Q_VitaInvSqrt(DotProduct(local, local));
    inverse *= inverse;
    float f = fabsf(light->intensity) * 30000.0 * inverse;
    if (f < 1.f) {
        out.falloff = 0.f;
        return;
    }
    out.falloff = light->falloff && light->falloff < f ? light->falloff : f;
    const vec3_t squares = {local[0] * local[0], local[1] * local[1], local[2] * local[2]};
#pragma GCC unroll 6
    for (int i = 0; i < 6; ++i)
        out.axis[i] = R_Sphere_Axis(local, squares, job.radius, i);
}

// Geometry worker. Recreate the exact leaf order with a local membership
// bitset. Reference counts, fade bytes and dynamic lights stay on the main core.
int RB_VitaTraceLights(unsigned index) {
    if (index >= probes.count) return 0;
    vitaProbe_t &job = probes.jobs[index];
    mnode_t *leaves[4];
    R_Sphere_FindLeaves(job.origin, job.radius, leaves);
    unsigned used[(MAX_MAP_SPHERE_LIGHTS + 31) / 32] = {};
    for (int j = 0; j < 4 && leaves[j]; ++j) {
        const mnode_t *leaf = leaves[j];
        for (int i = 0; i < leaf->numlights; ++i) {
            spherel_t *light = leaf->lights[i];
            unsigned id = (unsigned)(light - tr.sLights);
            unsigned mask = 1u << (id & 31);
            if (used[id >> 5] & mask) continue;
            used[id >> 5] |= mask;
            const unsigned area = (unsigned)light->leaf->area;
            if (area < MAX_MAP_AREA_BYTES * 8 && (probes.areas[area >> 3] & (1u << (area & 7)))) continue;
            if (job.count == VITA_PROBE_LIMIT) return 1;
            vitaProjection_t &out = job.lights[job.count++];
            out.source = light;
            if (light->spot_light) continue;
            out.clear = light->needs_trace
                            ? (glConfig.smpActive ? CM_VitaReadLightSafe(job.origin, light->origin, probes.mode)
                                                  : CM_VitaReadLight(job.origin, light->origin, probes.mode))
                            : 0;
            if (out.clear < 0) return 1;
            out.clear = !out.clear;
            RB_VitaProjectSource(job, out);
        }
    }
    __atomic_store_n(&job.ready, 1u, __ATOMIC_RELEASE);
    return 1;
}

// The full position, basis, current bounds, visibility mask and collision
// mode must agree. On a miss or if the worker has not finished, do not wait.
static const vitaProbe_t *RB_VitaProbe(void) {
    if (!probes.count || tr.world != probes.world || r_light_lines->integer) return NULL;
    const vitaProbe_t *job = probes.lookup[RB_VitaProbeSlot(backEnd.currentEntity)];
    if (!job || !__atomic_load_n(&job->ready, __ATOMIC_ACQUIRE)) return NULL;
    const refEntity_t &e = backEnd.currentEntity->e;
    if (job->entity != backEnd.currentEntity ||
        memcmp(job->origin, backEnd.sphereOrigin, sizeof(vec3_t)) ||
        memcmp(job->local, backEnd.sphereLocalOrigin, sizeof(vec3_t)) ||
        memcmp(&job->radius, &backEnd.sphereRadius, sizeof(float)) ||
        memcmp(job->position, e.origin, sizeof(vec3_t)) ||
        memcmp(job->axis, e.axis, sizeof(job->axis)) ||
        memcmp(probes.areas, backEnd.refdef.areamask, sizeof(probes.areas)) ||
        (glConfig.smpActive ? probes.mode != backEnd.cmNoCurves : probes.mode != CM_VitaLightMode())) return NULL;
    return job;
}

static void RB_VitaAddProjection(const vitaProjection_t &projection) {
    const spherel_t *light = projection.source;
    const bool invisible = (backEnd.currentEntity->e.renderfx & RF_INVISIBLE) != 0;
    if ((light->intensity > 0 && invisible) || (light->intensity < 0 && !invisible)) return;
    float visible = R_Sphere_FadeLight(&s_cache->lights[light - tr.sLights], projection.clear);
    if (!visible || !projection.falloff) return;
    const float weight = visible * projection.falloff;
    for (int i = 0; i < 6; ++i) {
        if (projection.axis[i] < 0.f) continue;
        const float f = projection.axis[i] * weight;
        VectorMA(backEnd.sphereAmbient[i], f, light->color, backEnd.sphereAmbient[i]);
    }
}
