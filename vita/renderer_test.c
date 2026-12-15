// SPDX-License-Identifier: GPL-2.0-only
// Exercise the real stage combiner and GL state cache on the host. The linker
// discards unrelated renderer functions. No GL context or assets are needed.
#include "../src/renderer/tr_backend.c"
#include "../src/renderer/tr_shader.c"
#include <assert.h>

glconfig_t glConfig;
glstate_t glState;
refimport_t ri;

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

int main(void) {
    transitions();
    for (int i = 0; i+1 < MAX_SHADER_STAGES; ++i) {
        merge(i, 0);
        merge(i, 1);
    }
    return 0;
}
