// SPDX-License-Identifier: GPL-2.0-only
// Exercise the real stage combiner and GL state cache on the host. The linker
// discards unrelated renderer functions. No GL context or assets are needed.
#include "../src/renderer/tr_backend.c"
#include "../src/renderer/tr_shader.c"
#include "../src/renderer/tr_sprite.c"
#include "../src/renderer/tr_vita_pvs.h"
#include <assert.h>

glconfig_t glConfig;
glstate_t glState;
refimport_t ri;
shaderCommands_t tess;
static model_t sprite_model;

model_t *R_GetModelByHandle(qhandle_t model) {
    return model == 1 ? &sprite_model : NULL;
}

void RB_CheckOverflow(int vertices, int indexes) {
    assert(vertices == 4 && indexes == 6 && !tess.numVertexes && !tess.numIndexes);
}

vec_t VectorNormalize(vec3_t v) {
    vec_t norm = sqrtf(DotProduct(v, v));
    if (norm) { VectorScale(v, 1.f / norm, v); }
    return norm;
}

static void sprites(void) {
    static sprite_t billboard;
    static shader_t material;
    const spriteType_t types[] = {
        SPRITE_PARALLEL, SPRITE_PARALLEL_UPRIGHT, SPRITE_PARALLEL_ORIENTED, SPRITE_ORIENTED
    };
    const unsigned masks[] = {0, 0, 2, 6};
    assert(R_VitaSpriteAxes(0) == 7 && R_VitaSpriteAxes(1) == 7);
    sprite_model.sprite = &billboard;
    assert(R_VitaSpriteAxes(1) == 7);
    billboard.shader = &material;
    billboard.origin_x = 3;
    billboard.origin_y = 5;
    billboard.scale = 1;
    for (int i = 0; i < 4; ++i) backEnd.viewParms.frustum[i].dist = -10000;
    VectorSet(backEnd.viewParms.or.axis[0], 1, 0, 0);
    VectorSet(backEnd.viewParms.or.axis[1], 0, 1, 0);
    VectorSet(backEnd.viewParms.or.axis[2], 0, 0, 1);
    for (int m = 0; m < 2; ++m) {
        backEnd.viewParms.isMirror = m;
        for (int j = 0; j < 4; ++j) {
            material.sprite.type = types[j];
            unsigned mask = R_VitaSpriteAxes(1);
            assert(mask == masks[j]);
            refSprite_t item = { .hModel = 1, .scale = 2 };
            VectorSet(item.axis[0], 1, 0, 0);
            VectorSet(item.axis[1], 0, .8f, .6f);
            VectorSet(item.axis[2], 0, -.6f, .8f);
            vec3_t corners[4];
            for (int pass = 0; pass < 2; ++pass) {
                if (pass) {
                    for (int k = 0; k < 3; ++k)
                        if (!(mask & (1u << k))) {
                            VectorSet(item.axis[k], 42 + k, -6, 70);
                        }
                }
                tess.numVertexes = tess.numIndexes = 0;
                RB_DrawSprite(&item);
                assert(tess.numVertexes == 4 && tess.numIndexes == 6);
                for (int i = 0; i < 4; ++i) {
                    if (pass) assert(!memcmp(corners[i], tess.xyz[i], sizeof(vec3_t)));
                    else memcpy(corners[i], tess.xyz[i], sizeof(vec3_t));
                }
            }
        }
    }
}

static GLenum last_mode;
static float last_ref;
static int enabled, updates;

static void enable(GLenum cap) {
    assert(cap == GL_ALPHA_TEST);
    enabled = 1;
    ++updates;
}
static void disable(GLenum cap) {
    assert(cap == GL_ALPHA_TEST);
    enabled = 0;
    ++updates;
}
static void alpha(GLenum mode, GLclampf ref) {
    assert(enabled);
    last_mode = mode;
    last_ref = ref;
    ++updates;
}

void (*qglEnable)(GLenum) = enable;
void (*qglDisable)(GLenum) = disable;
void (*qglAlphaFunc)(GLenum, GLclampf) = alpha;
void (*qglDepthFunc)(GLenum);
void (*qglDepthMask)(GLboolean);
void (*qglActiveTextureARB)(GLenum);
void (*qglClientActiveTextureARB)(GLenum);
void (*qglPolygonMode)(GLenum, GLenum);
void (*qglBlendFunc)(GLenum, GLenum);
void (*qglTexEnvf)(GLenum, GLenum, GLfloat);
void (*qglTexParameterf)(GLenum, GLenum, GLfloat);

typedef struct {
    unsigned bits;
    GLenum mode;
    float ref;
} Test;

static void expect(Test t) {
    GL_State(t.bits);
    assert(enabled == !!t.mode);
    if (enabled) {
        assert(last_mode == t.mode);
        assert(last_ref == t.ref);
    }
    int before = updates;
    GL_State(t.bits);
    assert(updates == before);
}

static void transitions(void) {
    static const GLenum modes[] = {0, GL_EQUAL, GL_NOTEQUAL, GL_GREATER, GL_LESS, GL_GEQUAL, GL_LEQUAL};
    static const unsigned refs[] = {0, 1, 76, 127, 128, 254, 255};
    Test tests[64] = {
        {0, 0, 0}, {GLS_ATEST_GT_0, GL_GREATER, 0},
        {GLS_ATEST_LT_80, GL_LESS, .5f}, {GLS_ATEST_GE_80, GL_GEQUAL, .5f}
    };
    unsigned n = 4;
    for (unsigned f = 1; f < sizeof(modes)/sizeof(*modes); ++f)
        for (unsigned i = 0; i < sizeof(refs)/sizeof(*refs); ++i) {
            unsigned bits = (f << GLS_ATEST_FUNC_SHIFT) | (refs[i] << GLS_ATEST_REF_SHIFT);
            tests[n++] = (Test){bits, modes[f], refs[i] / 256.f};
        }
    for (unsigned i = 0; i < n; ++i)
        for (unsigned j = 0; j < n; ++j) {
            expect(tests[i]);
            expect(tests[j]);
        }
}

static void merge(int first, int add) {
    const byte a[4] = {128, 255, 96, 17}, b[4] = {96, 1, 255, 90};
    int count = MAX_SHADER_STAGES;
    memset(unfoggedStages, 0, sizeof(unfoggedStages));
    for (int i = 0; i < count; ++i) {
        shaderStage_t *s = &unfoggedStages[i];
        s->active = qtrue;
        s->rgbGen = CGEN_CONSTANT;
        s->alphaGen = AGEN_CONSTANT;
        memset(s->constantColor, 100+i, 4);
    }
    shaderStage_t *dst = &unfoggedStages[first];
    memcpy(dst[0].constantColor, a, 4);
    memcpy(dst[1].constantColor, b, 4);
    dst[1].stateBits = add ? GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE :
                             GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ZERO;
    glConfig.textureEnvAddAvailable = add;
    CollapseMultitexture(&count);
    assert(count == MAX_SHADER_STAGES-1);
    assert(dst->multitextureEnv == (add ? MTENV_ADD : MTENV_MODULATE));
    for (int c = 0; c < 4; ++c) {
        int value = add ? a[c]+b[c] : a[c]*b[c]/255;
        assert(dst->constantColor[c] == (value > 255 ? 255 : value));
        for (int i = 0; i < count; ++i)
            if (i != first)
                assert(unfoggedStages[i].constantColor[c] == 100+i+(i>first));
    }
}

static void portals(void) {
    world_t w = {0};
    mnode_t nodes[3] = {0};
    byte areas[MAX_MAP_AREA_BYTES] = {0};
    w.nodes = nodes;
    w.numnodes = 3;
    // Alternate between the main camera and the sky room.
    assert(!R_VitaReusePVS(&w, 42, areas, 0));
    nodes[0].visframe |= w.pvs.current;
    nodes[2].visframe |= w.pvs.current;
    assert(!R_VitaReusePVS(&w, 21, areas, 0));
    nodes[1].visframe |= w.pvs.current;
    for (int i = 0; i < 2048; ++i) {
        assert(R_VitaReusePVS(&w, i & 1 ? 21 : 42, areas, 0));
        assert(!!(nodes[0].visframe & w.pvs.current) == !(i & 1));
        assert(!!(nodes[1].visframe & w.pvs.current) == (i & 1));
    }

    areas[sizeof(areas)-1] = 128;
    assert(!R_VitaReusePVS(&w, 42, areas, 0));
    assert(!(nodes[0].visframe & w.pvs.current));
    assert(!R_VitaReusePVS(&w, 42, areas, 1));
    assert(!R_VitaReusePVS(&w, -1, areas, 0));
    areas[sizeof(areas)-1] = 0;
    assert(R_VitaReusePVS(&w, 42, areas, 0));
    assert(w.pvs.current == 1 && w.pvs.used == 5);

    for (int pass = 0; pass < 3; ++pass) {
        while (w.pvs.used < VITA_PVS_SLOTS) {
            unsigned i = w.pvs.used;
            assert(!R_VitaReusePVS(&w, 100+i, areas, 0));
            assert(w.pvs.current == (1u << i));
            nodes[0].visframe |= w.pvs.current;
        }
        assert(R_VitaReusePVS(&w, 131, areas, 0));
        assert(w.pvs.current == (1u << 31));
        assert(!R_VitaReusePVS(&w, 600+pass, areas, 0));
        assert(w.pvs.current == 1 && w.pvs.used == 1);
        for (int i = 0; i < 3; ++i) assert(!nodes[i].visframe);
    }
}

static void vertex_stages(void) {
    shader_t s = {0};
    shaderStage_t p = {0};
    static image_t texture;
    s.numUnfoggedPasses = 1;
    p.active = qtrue;
    p.bundle[0].image[0] = &texture;
    p.bundle[0].tcGen = TCGEN_TEXTURE;
    p.rgbGen = CGEN_VERTEX;
    p.alphaGen = AGEN_VERTEX;
    assert(VitaVertexStage(&s, &p));
    p.rgbGen = CGEN_EXACT_VERTEX;
    p.alphaGen = AGEN_SKIP;
    assert(VitaVertexStage(&s, &p));
#define EXCLUDE(field, value) do { \
    __typeof__(field) saved = (field); \
    (field) = (value); \
    assert(!VitaVertexStage(&s, &p)); \
    (field) = saved; \
} while (0)
    EXCLUDE(s.numUnfoggedPasses, 2);
    EXCLUDE(s.numDeforms, 1);
    EXCLUDE(s.polygonOffset, qtrue);
    EXCLUDE(s.isSky, qtrue);
    EXCLUDE(p.active, qfalse);
    EXCLUDE(p.isDetail, qtrue);
    EXCLUDE(p.adjustColorsForFog, ACFF_MODULATE_RGB);
    EXCLUDE(p.multitextureEnv, MTENV_MODULATE);
    EXCLUDE(p.bundle[1].image[0], &texture);
    EXCLUDE(p.bundle[0].image[0], NULL);
    EXCLUDE(p.bundle[0].vertexLightmap, qtrue);
    EXCLUDE(p.bundle[0].tcGen, TCGEN_LIGHTMAP);
    EXCLUDE(p.bundle[0].numTexMods, 1);
    EXCLUDE(p.rgbGen, CGEN_LIGHTING_DIFFUSE);
    EXCLUDE(p.alphaGen, AGEN_ENTITY);
    EXCLUDE(p.alphaGen, AGEN_IDENTITY);
#undef EXCLUDE
}

// Production qsortFast swaps two 32-bit words. Drive the permutation
// cache with a host-width sort that deliberately reverses equal keys.
static int key_order(const void *p, const void *q) {
    unsigned a = ((const drawSurf_t *)p)->sort, b = ((const drawSurf_t *)q)->sort;
    return (a > b) - (a < b);
}

static void qsortFast(drawSurf_t *draw, unsigned n, unsigned width) {
    assert(width == sizeof(*draw));
    qsort(draw, n, width, key_order);
    for (unsigned i = 0, end; i < n; i = end) {
        end = i + 1;
        while (end < n && draw[i].sort == draw[end].sort) ++end;
        for (unsigned j = 0; j < (end - i) / 2; ++j) {
            drawSurf_t saved = draw[i + j];
            draw[i + j] = draw[end - 1 - j];
            draw[end - 1 - j] = saved;
        }
    }
}

#include "../src/renderer/tr_vita_order.h"

static void surface_order(void) {
    static drawSurf_t draw[VITA_ORDER_MAX + 1], expected[VITA_ORDER_MAX + 1];
    static int objects[4][VITA_ORDER_MAX + 1];
    const int sizes[] = {0, 79, 80, 81, 1024, 1025, 2169, 2304, 2305};
    for (unsigned k = 0; k < sizeof(sizes) / sizeof(*sizes); ++k) {
        int n = sizes[k];
        for (int pass = 0; pass < 4; ++pass) {
            for (int i = 0; i < n; ++i) {
                draw[i].sort = (unsigned)i * 13 % 15;
                draw[i].surface = &objects[pass][i];
            }
            // Index 3 is not in the quick rejection sample.
            if (pass == 3 && n > 3) draw[3].sort ^= 0x80000000u;
            memcpy(expected, draw, n * sizeof(*draw));
            int reuse = R_VitaOrder(draw, n);
            assert(reuse == (n >= 80 && n <= VITA_ORDER_MAX && (pass == 1 || pass == 2)));
            if (reuse) qsortFast(expected, n, sizeof(*expected));
            for (int i = 0; i < n; ++i) {
                assert(draw[i].sort == expected[i].sort);
                assert(draw[i].surface == expected[i].surface);
            }
        }
    }
}

int main(void) {
    surface_order();
    vertex_stages();
    sprites();
    portals();
    transitions();
    for (int i = 0; i+1 < MAX_SHADER_STAGES; ++i) {
        merge(i, 0);
        merge(i, 1);
    }
    return 0;
}
