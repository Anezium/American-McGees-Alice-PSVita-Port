// SPDX-License-Identifier: GPL-2.0-only
// Consume the renderer's existing qgl dispatch table, not a GL context.
#include <psp2/kernel/threadmgr.h>
#include <stdatomic.h>
#include "tr_local.h"
#include "tr_vita_face_batch.h"
#include "tr_vita_light_runs.h"
#include "device.h"
#include "gamma.h"
#include "pack.h"
#include "portal.h"
#include "tr_vita_transform.h"

resolution_t g_ValidResolutions[MAX_VALID_RESOLUTIONS] = { { AG_WIDTH, AG_HEIGHT } };
int g_ValidFrequencies[MAX_VALID_FREQUENCIES] = { 60 };
int g_NumValidRes = 1, g_NumValidFreq = 1;
_Static_assert(1024 + MAX_DRAWIMAGES <= AG_TEXTURES, "texture name range");
_Static_assert(SHADER_MAX_VERTEXES <= UINT16_MAX, "GXM index range");

typedef struct {
    const byte *data;
    unsigned stride;
    int enabled;
} Array;
typedef struct {
    float stack[8][16];
    unsigned top;
} Matrix;
static const float identity[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
static struct {
    Matrix model, projection, *current;
    // Owned by the producer. gxm_draw snapshots this complete value
    // before returning, even when the draw thread is active.
    Draw draw;
    int clipValid, perspective, stateDirty;
    Array xyz, uv[2], rgba;
    Vertex vertex;
    unsigned unit, client, bound[2], clamp[AG_TEXTURES];
    int texture[2], blend, depth, alpha, offset, cull, fog;
    float linearFog[4];
    int portalEnabled;
    double portal[4];
    int write, mask, bias, units;
    unsigned src, dst;
    GLenum face, func, env[2], primitive;
    float compare[4], clearDepth;
    byte clearColor[4];
    unsigned count, draws, textured, dual, triangles, samples, start;
    Vertex immediate[SHADER_MAX_VERTEXES];
} s;
static _Atomic unsigned presents;
static unsigned published_presents;
static int initialized;
static struct {
    SceUID thread, wake, done;
    void (*entry)(void);
    _Atomic(void *) data;
    int busy;
} smp = { .thread = -1, .wake = -1, .done = -1 };

#define COMMAND(name, ...) \
    static void cmd##name(__VA_ARGS__); \
    __typeof__(qgl##name) qgl##name = cmd##name; \
    static void cmd##name(__VA_ARGS__)

static void multiply(const float *a, const float *b, float *out) {
#ifdef ALICE_VITA_VERIFY_MATRICES
    float tmp[16];
    for (int i = 0; i < 16; i += 4)
        for (int j = 0; j < 4; ++j)
            tmp[i+j] = a[i]*b[j] + a[i+1]*b[j+4] + a[i+2]*b[j+8] + a[i+3]*b[j+12];
#endif
    R_VitaMatrix4(a, b, out);
#ifdef ALICE_VITA_VERIFY_MATRICES
    if (memcmp(tmp, out, sizeof(tmp))) Sys_Error("GXM matrix disagrees with scalar reference");
#endif
}

static float *top(Matrix *m) { return m->stack[m->top]; }
COMMAND(MatrixMode, GLenum mode) { s.current = mode == GL_PROJECTION ? &s.projection : &s.model; }
COMMAND(LoadMatrixf, const GLfloat *m) {
    float *dest = top(s.current);
    if (s.clipValid && !memcmp(dest, m, sizeof(identity))) return;
    memcpy(dest, m, sizeof(identity));
    s.clipValid = 0;
}
COMMAND(LoadIdentity, void) { cmdLoadMatrixf(identity); }
COMMAND(PushMatrix, void) {
    Matrix *m = s.current;
    if (m->top == 7) Sys_Error("GXM matrix overflow");
    memcpy(m->stack[m->top+1], top(m), sizeof(identity));
    ++m->top;
}
COMMAND(PopMatrix, void) {
    if (!s.current->top) Sys_Error("GXM matrix underflow");
    --s.current->top;
    s.clipValid = 0;
}
COMMAND(Translatef, GLfloat x, GLfloat y, GLfloat z) {
    s.clipValid = 0;
    float *m = top(s.current);
    for (int i = 0; i < 4; ++i)
        m[12+i] += m[i]*x + m[4+i]*y + m[8+i]*z;
}
COMMAND(Ortho, GLdouble l, GLdouble r, GLdouble b, GLdouble t, GLdouble n, GLdouble f) {
    float m[16] = {2/(r-l),0,0,0, 0,2/(t-b),0,0, 0,0,-2/(f-n),0,
                   -(r+l)/(r-l),-(t+b)/(t-b),-(f+n)/(f-n),1};
    multiply(m, top(s.current), top(s.current));
    s.clipValid = 0;
}
COMMAND(Viewport, GLint x, GLint y, GLsizei w, GLsizei h) {
    s.draw.viewport[0] = x + w*.5f;
    s.draw.viewport[1] = w*.5f;
    s.draw.viewport[2] = AG_HEIGHT - y - h*.5f;
    s.draw.viewport[3] = -h*.5f;
}
COMMAND(DepthRange, GLclampd n, GLclampd f) {
    s.draw.viewport[4] = n;
    s.draw.viewport[5] = f-n;
}

static unsigned unit(GLenum token) {
    if (token != GL_TEXTURE0_ARB && token != GL_TEXTURE1_ARB)
        Sys_Error("Invalid GXM texture unit %x", token);
    return token - GL_TEXTURE0_ARB;
}
static void active(GLenum token) { s.unit = unit(token); }
static void client_active(GLenum token) { s.client = unit(token); }
static void multi_coord(GLenum token, GLfloat u, GLfloat v) {
    float *uv = s.vertex.uv[unit(token)];
    uv[0] = u;
    uv[1] = v;
}
COMMAND(BindTexture, GLenum target, GLuint id) {
    if (id >= AG_TEXTURES) Sys_Error("Invalid GXM texture %u", id);
    s.bound[s.unit] = id;
}
COMMAND(DeleteTextures, GLsizei count, const GLuint *ids) {
    for (int i = 0; i < count; ++i) {
        if (ids[i] >= AG_TEXTURES) continue;
        for (int j = 0; j < 2; ++j)
            if (s.bound[j] == ids[i]) s.bound[j] = 0;
        s.clamp[ids[i]] = 0;
        gxm_delete(ids[i]);
    }
}
COMMAND(TexImage2D, GLenum target, GLint level, GLint internal, GLsizei w, GLsizei h,
        GLint border, GLenum format, GLenum type, const GLvoid *pixels) {
    unsigned id = s.bound[s.unit];
    if (level) {
        if (format != GL_RGBA || type != GL_UNSIGNED_BYTE || gxm_mip(id, level, w, h, pixels))
            Sys_Error("GXM mip upload failed: id=%u level=%d size=%dx%d", id, level, w, h);
        return;
    }
    // The RoQ decoder supplies RGB in four-byte cells with a zero padding
    // byte. The requested internal format, not that padding, sets opacity.
    int rgb = internal == 3 || internal == GL_RGB || internal == GL_RGB5 || internal == GL_RGB8;
    // R_CreateImage assigns texture number 1024 + index before Upload32.
    unsigned slot = id - 1024u;
    int mipmap = slot < (unsigned)tr.numImages && tr.images[slot].texnum == id && tr.images[slot].mipmap;
    if (!id || format != GL_RGBA || type != GL_UNSIGNED_BYTE || gxm_upload(id, w, h, pixels, rgb, mipmap))
        Sys_Error("GXM upload failed: id=%u size=%dx%d format=%x", id, w, h, format);
}
COMMAND(TexParameterf, GLenum target, GLenum name, GLfloat value) {
    if (name == GL_TEXTURE_MIN_FILTER || name == GL_TEXTURE_MAG_FILTER) {
        int linear = value == GL_LINEAR || value == GL_LINEAR_MIPMAP_NEAREST || value == GL_LINEAR_MIPMAP_LINEAR;
        int mips = value != GL_NEAREST && value != GL_LINEAR;
        int tri = value == GL_NEAREST_MIPMAP_LINEAR || value == GL_LINEAR_MIPMAP_LINEAR;
        if (gxm_filter(s.bound[s.unit], name == GL_TEXTURE_MAG_FILTER, linear, mips, tri))
            Sys_Error("GXM sampler configuration failed");
        return;
    }
    unsigned bit = name == GL_TEXTURE_WRAP_S ? 1 : name == GL_TEXTURE_WRAP_T ? 2 : 0;
    unsigned *clamp = &s.clamp[s.bound[s.unit]];
    if (value == GL_REPEAT) *clamp &= ~bit;
    else *clamp |= bit;
}
COMMAND(TexParameterfv, GLenum target, GLenum name, const GLfloat *v) {
    cmdTexParameterf(target, name, v[0]);
}
COMMAND(TexEnvf, GLenum target, GLenum name, GLfloat value) {
    if (name == GL_TEXTURE_ENV_MODE) s.env[s.unit] = value;
}

static void enable(GLenum cap, int on) {
    switch (cap) {
    case GL_TEXTURE_2D: s.texture[s.unit] = on; return;
    case GL_BLEND: s.blend = on; break;
    case GL_CLIP_PLANE0: s.portalEnabled = on; break;
    case GL_DEPTH_TEST: s.depth = on; break;
    case GL_ALPHA_TEST: s.alpha = on; break;
    case GL_FOG: s.fog = on; break;
    case GL_CULL_FACE: s.cull = on; break;
    case GL_POLYGON_OFFSET_FILL: s.offset = on; break;
    }
    s.stateDirty = 1;
}
COMMAND(Enable, GLenum cap) { enable(cap, 1); }
COMMAND(Disable, GLenum cap) { enable(cap, 0); }
COMMAND(CullFace, GLenum face) { s.face = face; s.stateDirty = 1; }
COMMAND(DepthFunc, GLenum func) { s.func = func; s.stateDirty = 1; }
COMMAND(DepthMask, GLboolean write) { s.write = write; s.stateDirty = 1; }
COMMAND(PolygonOffset, GLfloat factor, GLfloat units) { s.bias = factor; s.units = units; s.stateDirty = 1; }
COMMAND(ColorMask, GLboolean r, GLboolean g, GLboolean b, GLboolean a) {
    s.stateDirty = 1;
    s.mask = (r ? 2 : 0) | (g ? 4 : 0) | (b ? 8 : 0) | (a ? 1 : 0);
}
COMMAND(AlphaFunc, GLenum func, GLclampf ref) {
    // Test the final alpha, after both texture units and vertex modulation.
    // Keep strict comparisons separate from the threshold. In particular
    // GL_GREATER,0 must retain arbitrarily faint, nonzero bilinear samples.
    s.stateDirty = 1;
    s.compare[0] = func == GL_ALWAYS ? 0 :
                   (func == GL_LESS || func == GL_LEQUAL || func == GL_EQUAL ? -1 : 1);
    s.compare[1] = func == GL_NEVER ? 2 : (ref < 0 ? 0 : ref > 1 ? 1 : ref);
    s.compare[2] = func == GL_EQUAL || func == GL_NOTEQUAL;
    s.compare[3] = func == GL_LESS || func == GL_GREATER || func == GL_NOTEQUAL;
}
static unsigned factor(GLenum token) {
    switch (token) {
    case GL_ZERO: return BF_ZERO;
    case GL_ONE: return BF_ONE;
    case GL_SRC_COLOR: return BF_SRC;
    case GL_ONE_MINUS_SRC_COLOR: return BF_INV_SRC;
    case GL_DST_COLOR: return BF_DST;
    case GL_ONE_MINUS_DST_COLOR: return BF_INV_DST;
    case GL_SRC_ALPHA: return BF_ALPHA;
    case GL_ONE_MINUS_SRC_ALPHA: return BF_INV_ALPHA;
    case GL_DST_ALPHA: return BF_DST_ALPHA;
    case GL_ONE_MINUS_DST_ALPHA: return BF_INV_DST_ALPHA;
    case GL_SRC_ALPHA_SATURATE: return BF_SATURATE;
    default: Sys_Error("Invalid GXM blend factor %x", token); return BF_ZERO;
    }
}
COMMAND(BlendFunc, GLenum src, GLenum dst) { s.src = factor(src); s.dst = factor(dst); s.stateDirty = 1; }

static byte channel(float f) { return f <= 0 ? 0 : f >= 1 ? 255 : (byte)(f*255+.5f); }
COMMAND(Color4f, GLfloat r, GLfloat g, GLfloat b, GLfloat a) {
    byte color[] = {channel(r), channel(g), channel(b), channel(a)};
    memcpy(s.vertex.rgba, color, 4);
}
COMMAND(Color3f, GLfloat r, GLfloat g, GLfloat b) { cmdColor4f(r,g,b,1); }
COMMAND(Color3fv, const GLfloat *v) { cmdColor3f(v[0],v[1],v[2]); }
COMMAND(Color4ubv, const GLubyte *v) { memcpy(s.vertex.rgba, v, 4); }
COMMAND(TexCoord2f, GLfloat u, GLfloat v) { multi_coord(GL_TEXTURE0_ARB, u, v); }
COMMAND(TexCoord2fv, const GLfloat *v) { cmdTexCoord2f(v[0], v[1]); }

static unsigned current_stride(void) {
    return vertex_stride(s.texture[1] && s.bound[1]);
}
static void stream(unsigned nv, unsigned ni, unsigned stride, uint8_t **v, uint16_t **idx, int repeat) {
    // An intervening immediate-mode or alternate indexed draw also
    // invalidates the association with the last uploaded triangle list.
    rbVitaStageVertices = 0;
    if (gxm_stream(nv, ni, stride, v, idx, repeat))
        Sys_Error("GXM stream exhausted: draws=%u vertices=%u indices=%u", s.draws, nv, ni);
}
// The enable bits and the values behind them are independent. Refresh
// on either kind of change and restore exact zeroes for disabled fields.
// A fog value also depends on the type of the current projection.
static void refresh_draw_state(Draw *d) {
    if (s.alpha) memcpy(d->compare, s.compare, sizeof(d->compare));
    else memset(d->compare, 0, sizeof(d->compare));
    if (s.fog && s.perspective) memcpy(d->fog, s.linearFog, sizeof(d->fog));
    else memset(d->fog, 0, sizeof(d->fog));
    d->src = s.blend ? s.src : BF_ONE;
    d->dst = s.blend ? s.dst : BF_ZERO;
    d->depth = !s.depth ? DEPTH_ALWAYS : s.func == GL_EQUAL ? DEPTH_EQUAL : DEPTH_LEQUAL;
    d->write = s.write && s.depth;
    d->mask = s.mask;
    d->cull = !s.cull ? CULL_OFF : s.face == GL_FRONT ? CULL_FRONT : CULL_BACK;
    d->bias = s.offset ? s.bias : 0;
    d->units = s.offset ? s.units : 0;
    s.stateDirty = 0;
}

static void submit(unsigned count, int indexed) {
    Draw *d = &s.draw;
    if (!s.clipValid) {
        float *projection = top(&s.projection);
        multiply(top(&s.model), projection, d->matrix);
        // The engine projects to [-w,w]; GXM clips Z against [0,w].
        for (int i = 2; i < 16; i += 4)
            d->matrix[i] = (d->matrix[i] + d->matrix[i+1]) * .5f;
        s.perspective = projection[11] != 0;
        if (s.fog) s.stateDirty = 1;
        s.clipValid = 1;
    }
    if (s.stateDirty) refresh_draw_state(d);
    // Always resolve both units, including a disabled unit's texture 0.
    // Sampler changes and deletes need not pass through BindTexture.
    for (int i = 0; i < 2; ++i) {
        d->texture[i] = s.texture[i] ? s.bound[i] : 0;
        d->clamp[i] = s.clamp[d->texture[i]];
    }
    if (gxm_draw(d)) Sys_Error("GXM draw failed: %u/%u", d->texture[0], d->texture[1]);
    ++s.draws;
    if (indexed && s.perspective && d->texture[0] && d->mask) {
        ++s.textured;
        s.triangles += count / 3;
        if (d->texture[1]) ++s.dual;
    }
}

static inline void immediate_triangle(uint16_t idx[3], unsigned k) {
    if (s.primitive == GL_QUADS) {
        unsigned base = k/2*4;
        idx[0] = base; idx[1] = base+1+(k&1); idx[2] = base+2+(k&1);
    } else if (s.primitive == GL_TRIANGLES) {
        idx[0] = 3*k; idx[1] = 3*k+1; idx[2] = 3*k+2;
    } else {
        int strip = s.primitive == GL_TRIANGLE_STRIP;
        idx[0] = strip ? k+(k&1) : 0;
        idx[1] = k+1-(strip && (k&1)); idx[2] = k+2;
    }
}

static const byte *element(Array a, unsigned i) {
    return a.data + i*a.stride;
}

// Ordinary views and wholly visible batches keep the existing packed
// stream and its index/face reuse. Only split batches need new geometry.
static int portal_draw(Array xyz, Array color, const Array uv[2],
        unsigned nv, const glIndex_t *src, unsigned count) {
    double p[4];
    portal_local(p, s.portal, top(&s.model));
    // Shared corners in a split batch need the same signed distance for
    // every adjacent triangle. Cache only this draw, in full precision.
    enum { SIDE_LIMIT = 2048 };
    static double distance[SIDE_LIMIT];
    unsigned sides = 0;
    if (nv <= SIDE_LIMIT) {
        for (unsigned i = 0; i < nv; ++i) {
            distance[i] = portal_side(p, element(xyz, i));
            sides |= distance[i] < 0 ? 1u : 2u;
        }
    } else {
        for (unsigned i = 0; i < nv && sides != 3; ++i)
            sides |= portal_side(p, element(xyz, i)) < 0 ? 1u : 2u;
    }
    if (sides == 2) return 0;
    rbVitaStageVertices = 0;
    if (sides == 1) return 1;

    // Keep the original division's rounding (including at cut edges)
    // without dividing four times for every expanded triangle corner.
    static float channel[256];
    if (!channel[255])
        for (unsigned i = 0; i < 256; ++i) channel[i] = i / 255.0f;

    // Bounded scratch, independent of the source mesh. No CPU readback
    // of uncached stream pages. Keep the order across batch boundaries.
    enum { BATCH = 128 };
    static PortalVertex vertices[4*BATCH];
    static uint16_t indices[6*BATCH];
    unsigned n = 0, m = 0;
    for (unsigned i = 0; i < count; i += 3) {
        uint16_t idx[3];
        if (src) {
            for (unsigned j = 0; j < 3; ++j) idx[j] = src[i+j];
        } else {
            immediate_triangle(idx, i/3);
        }
        double side[3];
        for (unsigned j = 0; j < 3; ++j)
            side[j] = nv <= SIDE_LIMIT ? distance[idx[j]] : portal_side(p, element(xyz, idx[j]));
        if (side[0] >= 0 || side[1] >= 0 || side[2] >= 0) {
            PortalVertex cut[3];
            int inside = side[0] >= 0 && side[1] >= 0 && side[2] >= 0;
            PortalVertex *in = inside ? vertices+n : cut;
            for (unsigned j = 0; j < 3; ++j) {
                unsigned k = idx[j];
                memcpy(in[j].xyz, element(xyz,k), sizeof(in[j].xyz));
                const byte *c = element(color, k);
                for (unsigned a = 0; a < 4; ++a) in[j].rgba[a] = channel[c[a]];
                for (unsigned a = 0; a < 2; ++a)
                    memcpy(in[j].uv[a], element(uv[a],k), sizeof(in[j].uv[a]));
            }
            unsigned size = inside ? 3 : portal_polygon(vertices+n, in, side);
            for (unsigned j = 2; j < size; ++j) {
                indices[m++] = n;
                indices[m++] = n+j-1;
                indices[m++] = n+j;
            }
            n += size;
        }
        if (m && (i+3 == count || n+4 > 4*BATCH || m+6 > 6*BATCH)) {
            uint8_t *v;
            uint16_t *idxOut;
            stream(n, m, sizeof(PortalVertex), &v, &idxOut, 0);
            memcpy(v, vertices, n*sizeof(*vertices));
            memcpy(idxOut, indices, m*sizeof(*indices));
            submit(m, src != NULL);
            n = m = 0;
        }
    }
    return 1;
}

static void client_state(GLenum cap, int on) {
    if (cap == GL_COLOR_ARRAY) s.rgba.enabled = on;
    if (cap == GL_TEXTURE_COORD_ARRAY) s.uv[s.client].enabled = on;
}
COMMAND(EnableClientState, GLenum cap) { client_state(cap, 1); }
COMMAND(DisableClientState, GLenum cap) { client_state(cap, 0); }
COMMAND(VertexPointer, GLint size, GLenum type, GLsizei stride, const GLvoid *data) {
    if (type != GL_FLOAT || size != 3) Sys_Error("Unexpected GXM position format");
    s.xyz = (Array){data, stride ? stride : 12, 1};
}
COMMAND(ColorPointer, GLint size, GLenum type, GLsizei stride, const GLvoid *data) {
    if (type != GL_UNSIGNED_BYTE || size != 4) Sys_Error("Unexpected GXM color format");
    s.rgba = (Array){data, stride ? stride : 4, s.rgba.enabled};
}
COMMAND(TexCoordPointer, GLint size, GLenum type, GLsizei stride, const GLvoid *data) {
    if (type != GL_FLOAT || size != 2) Sys_Error("Unexpected GXM UV format");
    Array *uv = &s.uv[s.client];
    *uv = (Array){data, stride ? stride : 8, uv->enabled};
}
static int face_stream(unsigned nv, unsigned ni, unsigned stride,
                       Array color, const Array *uv, const byte *white, int repeat,
                       uint8_t **v, uint16_t **idx) {
    if (nv < 24 || nv > (unsigned)tess.numVertexes) return 0;
    if (color.data != white && !(tess.currentStageIteratorFunc == RB_StageIteratorGeneric &&
        color.data == (const byte *)tess.svars.colors && color.stride == 4))
        return 0;
    if (repeat) {
        if (rbVitaFaces.pass != VITA_FACE_DETAIL || stride != PAINT_BYTES ||
            uv[0].data != (const byte *)tess.svars.texcoords[0] || uv[0].stride != 8) return 0;
    } else {
        if (rbVitaFaces.pass != VITA_FACE_BASE || stride != sizeof(Vertex) ||
            uv[0].data != (const byte *)tess.texCoords || uv[0].stride != 16 ||
            uv[1].data != uv[0].data + 8 || uv[1].stride != 16) return 0;
    }
    FaceKey key = {rbVitaFaces.generation, 0, nv, ni, rbVitaFaces.count, rbVitaFaces.detail,
                   {rbVitaFaces.scale[0], rbVitaFaces.scale[1]}, rbVitaFaces.faces};
    int result = gxm_face_stream(&key, repeat, v, idx);
    if (result < 0) Sys_Error("GXM immutable geometry upload failed");
    return result;
}

// Only the light's synchronous indexed draw can use this mask. Keep
// the reservation, original index range, and actual position of each
// vertex intact, including a partial final group.
static inline void stream_light(uint8_t *v, unsigned nv, const uint8_t *pos,
                                const uint8_t *color, const uint8_t *uv, const uint8_t *used) {
    for (unsigned i = 0; i < nv; i += 4) {
        if (!used[i >> 2]) continue;
        unsigned n = nv - i < 4 ? nv - i : 4;
        stream_paint(v + i * PAINT_BYTES, n, pos + i * 16, 16, 1, color + i * 4, 4, uv + i * 8, 8);
    }
}

COMMAND(DrawElements, GLenum mode, GLsizei count, GLenum type, const GLvoid *elements) {
    if (count <= 0) return;
    if (mode != GL_TRIANGLES || type != GL_INDEX_TYPE || count % 3 || !s.xyz.data)
        Sys_Error("Unexpected GXM indexed draw");
    const glIndex_t *src = elements;
    int same = src == rbVitaStageIndexes && count == tess.numIndexes;
    int repeat = same && rbVitaStageVertices;
    int faces = rbVitaFaces.pass && src == tess.indexes && count == tess.numIndexes && R_VitaFaceOnly();
    unsigned hi;
    if (rbVitaSuffix.pending && (!faces || s.portalEnabled))
        RB_VitaResolvePending();
    if (repeat) hi = rbVitaStageVertices - 1;
    else if (faces && R_VitaFaceUsesLast()) hi = tess.numVertexes - 1;
    else hi = highest_index(src, count);
    if (hi >= SHADER_MAX_VERTEXES) Sys_Error("GXM index out of range");
    unsigned nv = hi + 1;
    uint8_t *v;
    uint16_t *idx;
    unsigned stride = current_stride();
    static const byte white[] = {255,255,255,255};
    Array color = s.rgba, uv[2] = {s.uv[0], s.uv[1]};
    if ((s.texture[0] && s.env[0] == GL_REPLACE) ||
        (color.enabled && color.data == (const byte *)tess.constantColor255))
        color = (Array){white, 0, 1};
    else if (!color.enabled || !color.data) color = (Array){s.vertex.rgba, 0, 1};
    for (int j = 0; j < 2; ++j)
        if (!s.texture[j] || !uv[j].enabled || !uv[j].data)
            uv[j] = (Array){(byte *)s.vertex.uv[j], 0, 1};
    if (s.portalEnabled && portal_draw(s.xyz, color, uv, nv, src, count)) return;
    int padded = s.xyz.stride == sizeof(tess.xyz[0]) &&
                 sizeof(tess.xyz[0]) == 16 && s.xyz.data == (byte *)tess.xyz;
    int resident = padded && faces ? face_stream(nv, count, stride,
        color, uv, white, repeat, &v, &idx) : 0;
    if (rbVitaSuffix.pending) {
#ifdef ALICE_VITA_VERIFY_STREAM
        static unsigned fast, slow, moved;
        if (resident == 2) { ++fast; moved += tess.numVertexes - rbVitaSuffix.initialV; } else ++slow;
        if (!((fast+slow) % 4096)) ri.Printf(PRINT_ALL, "DEFER: hot=%u cold=%u vertices=%u\n", fast, slow, moved);
        RB_VitaResolvePending();
#else
        if (resident != 2) RB_VitaResolvePending();
        else if (rbVitaFaces.pass != VITA_FACE_BASE || !rbVitaFaces.detail)
            rbVitaSuffix.pending = 0;
#endif
    }
    if (!resident) stream(nv, count, stride, &v, &idx, repeat);
    if (idx && resident != 2) stream_indices(idx, src, count);
    rbVitaStageVertices = same ? nv : 0;
#ifdef ALICE_VITA_VERIFY_STREAM
    static const uint16_t *last;
    if (idx) last = idx;
    if (!last || hi != highest_index(src, count))
        Sys_Error("GXM index range mismatch");
    for (int i = 0; i < count; ++i)
        if (last[i] != src[i]) Sys_Error("GXM index %d differs from client array", i);
#endif
    const uint8_t *used = NULL;
    if (src == rbVitaLightRuns.indices && (unsigned)count == rbVitaLightRuns.count &&
        !resident && !repeat && padded && stride == PAINT_BYTES &&
        color.stride == 4 && uv[0].stride == 8)
        used = rbVitaLightRuns.used;
    if (resident != 2) {
        if (used)
            stream_light(v, nv, s.xyz.data, color.data, uv[0].data, used);
        else if (stride == PAINT_BYTES)
            stream_paint(v, nv, s.xyz.data, s.xyz.stride, padded, color.data, color.stride,
                         uv[0].data, uv[0].stride);
        else
            stream_vertices((Vertex *)v, nv, s.xyz.data, s.xyz.stride, padded, color.data, color.stride,
                            uv[0].data, uv[0].stride, uv[1].data, uv[1].stride);
    }
#ifdef ALICE_VITA_VERIFY_STREAM
    // Compare every index in a sparse draw, including repeated corners.
    for (unsigned j = 0; j < (used ? (unsigned)count : nv); ++j) {
        unsigned i = used ? src[j] : j;
        if (used && !used[i >> 2]) Sys_Error("GXM missing projected vertex %u", i);
        uint8_t *p = v + i * stride;
        if (memcmp(p, s.xyz.data + i*s.xyz.stride, 12) ||
            memcmp(p + 12, color.data + i*color.stride, 4) ||
            memcmp(p + 16, uv[0].data + i*uv[0].stride, 8) ||
            (stride == sizeof(Vertex) && memcmp(p + 24, uv[1].data + i*uv[1].stride, 8)))
            Sys_Error("GXM stream differs from client array at %u", i);
    }
    static unsigned checked;
    if ((checked >> 20) != ((checked + nv) >> 20)) {
        char line[64];
        snprintf(line, sizeof(line), "GXM STREAM VERIFY %u equal\n", checked + nv);
        Sys_Print(line);
    }
    checked += nv;
#endif
    submit(count, 1);
}

// Equivalent to enabling and binding the three client arrays for the
// renderer's one-pass, vertex-coloured materials. Keep the same indexed
// submission and texture ordering, including overlapping translucent FX.
static void draw_vertex_stage(void) {
    s.rgba = (Array){(byte *)tess.svars.colors, 4, 1};
    s.uv[s.client] = (Array){(byte *)tess.texCoords, sizeof(tess.texCoords[0]), 1};
    s.xyz = (Array){(byte *)tess.xyz, sizeof(tess.xyz[0]), 1};
    // This iterator has one unmodified, vertex-coloured texture. Keep
    // portals, replacement colour and every possible stream reuse on
    // the general path. Never infer the maximum from the vertex count.
    if (s.client || !s.texture[0] || s.env[0] == GL_REPLACE || s.texture[1] ||
        s.portalEnabled || rbVitaStageIndexes || rbVitaFaces.pass || rbVitaSuffix.pending || rbVitaLightRuns.indices ||
        tess.numIndexes <= 0 || tess.numIndexes % 3) {
        cmdDrawElements(GL_TRIANGLES, tess.numIndexes, GL_INDEX_TYPE, tess.indexes);
        return;
    }
    _Static_assert(sizeof(tess.xyz[0]) == 16, "Vita vertex-stage positions");
    unsigned count = tess.numIndexes;
    unsigned hi = highest_index(tess.indexes, count);
    if (hi >= SHADER_MAX_VERTEXES) Sys_Error("GXM index out of range");
    uint8_t *v;
    uint16_t *idx;
    stream(hi + 1, count, PAINT_BYTES, &v, &idx, 0);
    // Write consecutive bytes of the same stream span, including its
    // trailing indices. A non-repeating allocation always supplies idx.
    stream_paint(v, hi + 1, s.xyz.data, 16, 1, s.rgba.data, 4,
                 s.uv[0].data, sizeof(tess.texCoords[0]));
    stream_indices(idx, tess.indexes, count);
#ifdef ALICE_VITA_VERIFY_STREAM
    for (unsigned j = 0; j < count; ++j)
        if (idx[j] != tess.indexes[j]) Sys_Error("GXM vertex stage index %u", j);
    for (unsigned i = 0; i <= hi; ++i) {
        uint8_t *p = v + i * PAINT_BYTES;
        if (memcmp(p, tess.xyz[i], 12) || memcmp(p+12, tess.svars.colors[i], 4) ||
            memcmp(p+16, tess.texCoords[i], 8)) Sys_Error("GXM vertex stage %u", i);
    }
#endif
    submit(count, 1);
}

COMMAND(Begin, GLenum mode) { s.primitive = mode; s.count = 0; }
COMMAND(Vertex3f, GLfloat x, GLfloat y, GLfloat z) {
    if (s.count >= SHADER_MAX_VERTEXES) Sys_Error("GXM immediate batch too large");
    s.vertex.xyz[0] = x; s.vertex.xyz[1] = y; s.vertex.xyz[2] = z;
    s.immediate[s.count++] = s.vertex;
}
COMMAND(Vertex3fv, const GLfloat *v) { cmdVertex3f(v[0], v[1], v[2]); }
COMMAND(Vertex2f, GLfloat x, GLfloat y) { cmdVertex3f(x, y, 0); }
COMMAND(Vertex2i, GLint x, GLint y) { cmdVertex3f(x, y, 0); }
COMMAND(End, void) {
    unsigned n = s.count, ni;
    if (n < 3) return;
    switch (s.primitive) {
    case GL_TRIANGLES: ni = n/3*3; break;
    case GL_QUADS: ni = n/4*6; break;
    case GL_POLYGON:
    case GL_TRIANGLE_STRIP: ni = (n-2)*3; break;
    default: return; // Debug lines.
    }
    if (!ni) return;
    if (s.portalEnabled) {
        Array xyz = {(const byte *)s.immediate[0].xyz, sizeof(Vertex), 1};
        Array color = {s.immediate[0].rgba, sizeof(Vertex), 1};
        Array uv[2] = {{(const byte *)s.immediate[0].uv[0], sizeof(Vertex), 1},
                       {(const byte *)s.immediate[0].uv[1], sizeof(Vertex), 1}};
        if (portal_draw(xyz, color, uv, n, NULL, ni)) return;
    }
    uint8_t *v;
    uint16_t *idx;
    unsigned stride = current_stride();
    stream(n, ni, stride, &v, &idx, 0);
    if (stride == sizeof(Vertex)) memcpy(v, s.immediate, n*sizeof(Vertex));
    else for (unsigned i = 0; i < n; ++i)
        memcpy(v + i*PAINT_BYTES, &s.immediate[i], PAINT_BYTES);
    for (unsigned i = 0; i < ni; i += 3) immediate_triangle(idx+i, i/3);
    submit(ni, 0);
}

COMMAND(ClearColor, GLclampf r, GLclampf g, GLclampf b, GLclampf a) {
    byte color[] = {channel(r), channel(g), channel(b), channel(a)};
    memcpy(s.clearColor, color, 4);
}
COMMAND(ClearDepth, GLclampd depth) { s.clearDepth = depth; }
COMMAND(Clear, GLbitfield flags) {
    if (!(flags & (GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT))) return;
    Draw d = {.src = BF_ONE, .write = !!(flags & GL_DEPTH_BUFFER_BIT),
              .mask = flags & GL_COLOR_BUFFER_BIT ? s.mask : 0};
    memcpy(d.matrix, identity, sizeof(identity));
    memcpy(d.viewport, s.draw.viewport, sizeof(d.viewport));
    d.viewport[4] = 0;
    d.viewport[5] = 1;
    uint8_t *v;
    uint16_t *idx;
    stream(3, 3, PAINT_BYTES, &v, &idx, 0);
    for (unsigned i = 0; i < 3; ++i) {
        idx[i] = i;
        Vertex clear = {.xyz = {i == 1 ? 3 : -1, i == 2 ? 3 : -1, s.clearDepth}};
        memcpy(clear.rgba, s.clearColor, 4);
        memcpy(v + i*PAINT_BYTES, &clear, PAINT_BYTES);
    }
    if (gxm_draw(&d)) Sys_Error("GXM clear failed");
}

static GLenum get_error(void) { return GL_NO_ERROR; }
__typeof__(qglGetError) qglGetError = get_error;
COMMAND(GetIntegerv, GLenum name, GLint *out) { *out = name == GL_MAX_TEXTURE_SIZE ? 4096 : 0; }
COMMAND(ReadPixels, GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, GLvoid *data) {
    if (w <= 0 || h <= 0 || !data) return;
    if (format == GL_RGB && type == GL_UNSIGNED_BYTE && !gxm_read_rgb(x, y, w, h, data)) return;
    // The tiled depth and stencil surfaces are not directly CPU-readable.
    unsigned bytes = type == GL_FLOAT ? 4 : format == GL_RGB ? 3 : format == GL_RGBA ? 4 : 1;
    memset(data, 0, (size_t)w*h*bytes);
}
// Fixed display target and unsupported desktop/debug states.
COMMAND(Finish, void) {}
COMMAND(DrawBuffer, GLenum mode) {}
COMMAND(PixelStorei, GLenum name, GLint value) {}
COMMAND(ShadeModel, GLenum mode) {}
COMMAND(CallList, GLuint list) {}
COMMAND(ClipPlane, GLenum plane, const GLdouble *eq) {
    if (plane == GL_CLIP_PLANE0) portal_eye(s.portal, eq);
}
COMMAND(Scissor, GLint x, GLint y, GLsizei w, GLsizei h) {}
COMMAND(PolygonMode, GLenum face, GLenum mode) {}
COMMAND(LineStipple, GLint factor, GLushort pattern) {}
COMMAND(LineWidth, GLfloat width) {}
// The engine uses GL_LINEAR with a zero start. Perspective W is positive
// eye depth, so the linked fragment shader gets the same linear factor.
COMMAND(Fogf, GLenum name, GLfloat value) {
    s.stateDirty = 1;
    if (name == GL_FOG_END) s.linearFog[3] = value > 0 ? 1.0f / value : 0;
}
COMMAND(Fogfv, GLenum name, const GLfloat *values) {
    s.stateDirty = 1;
    if (name == GL_FOG_COLOR) memcpy(s.linearFog, values, 3 * sizeof(float));
}
COMMAND(ClearStencil, GLint value) {}
COMMAND(StencilFunc, GLenum func, GLint ref, GLuint mask) {}
COMMAND(StencilMask, GLuint mask) {}
COMMAND(StencilOp, GLenum fail, GLenum zfail, GLenum pass) {}

void GLimp_Init(void) {
    if (!initialized) {
        if (gxm_open()) Sys_Error("Native GXM initialization failed");
        initialized = 1;
        memset(&s, 0, sizeof(s));
        s.current = &s.model;
        memcpy(top(&s.model), identity, sizeof(identity));
        memcpy(top(&s.projection), identity, sizeof(identity));
        s.clipValid = 0;
        cmdColor4f(1, 1, 1, 1);
        cmdViewport(0, 0, AG_WIDTH, AG_HEIGHT);
        cmdDepthRange(0, 1);
        s.clearDepth = 1;
        s.stateDirty = 1;
        s.mask = 15;
        s.src = BF_ONE;
        Sys_Print("VITA: native GXM ready 960x544\n");
    }
    glConfig.vidWidth = AG_WIDTH;
    glConfig.vidHeight = AG_HEIGHT;
    glConfig.windowAspect = (float)AG_WIDTH / AG_HEIGHT;
    glConfig.wideScreen = 1;
    glConfig.isFullscreen = qtrue;
    glConfig.displayFrequency = 60;
    glConfig.colorBits = glConfig.depthBits = 32;
    glConfig.stencilBits = 0;
    glConfig.hardwareType = GLHW_GENERIC;
    glConfig.driverType = GLDRV_ICD;
    glConfig.maxActiveTextures = 2;
    glConfig.textureEnvAddAvailable = qfalse;
    glConfig.deviceSupportsGamma = (r_ignorehwgamma && r_ignorehwgamma->integer) ? qfalse : qtrue;
    Q_strncpyz(glConfig.vendor_string, "PowerVR", sizeof(glConfig.vendor_string));
    Q_strncpyz(glConfig.renderer_string, "Vita SGX543 native GXM", sizeof(glConfig.renderer_string));
    Q_strncpyz(glConfig.version_string, "GXM", sizeof(glConfig.version_string));
    qglActiveTextureARB = active;
    qglClientActiveTextureARB = client_active;
    qglMultiTexCoord2fARB = multi_coord;
    rbVitaDrawVertexStage = draw_vertex_stage;
}

void GLimp_EndFrame(void) {
    if (gxm_present()) Sys_Error("GXM presentation failed");
    unsigned count = atomic_fetch_add_explicit(&presents, 1, memory_order_release) + 1;
    if (s.textured && developer && developer->integer) {
        unsigned now = Sys_Milliseconds();
        if (!s.samples) s.start = now;
        if (++s.samples == 11) {
            char line[160];
            snprintf(line, sizeof(line),
                     "GXM: present=%u indexed3d=%u triangles=%u dual=%u draws=%u ten_ms=%u\n",
                     count, s.textured, s.triangles, s.dual, s.draws, now - s.start);
            Sys_Print(line);
            s.start = now;
            s.samples = 1;
        }
    } else {
        s.samples = 0;
    }
    s.draws = s.textured = s.triangles = s.dual = 0;
}
unsigned Vita_PresentCount(void) {
    return smp.thread >= 0 ? published_presents : atomic_load_explicit(&presents, memory_order_acquire);
}
void GLimp_TakeFramePace(int *paced, unsigned *start_us, unsigned *idle_us, uint64_t *frame_start) {
    gxm_take_pace(paced, start_us, idle_us, frame_start);
}
void GLimp_ApplyFramePace(int paced, unsigned start_us, unsigned idle_us, uint64_t frame_start) {
    gxm_apply_pace(paced, start_us, idle_us, frame_start);
}
void GLimp_Shutdown(void) { gxm_close(); initialized = 0; }
qboolean GLimp_ChangeMode(int mode) { return mode == -1 || mode == 0; }
qboolean GLimp_ChangeFullscreen(qboolean fullscreen) { return fullscreen; }
void GLimp_Suspend(void) {}
void GLimp_Resume(void) {}
void GLimp_LogComment(char *msg) { if (r_logFile && r_logFile->integer) Sys_Print(msg); }
void GLimp_SetGamma(unsigned char r[256], unsigned char g[256], unsigned char b[256]) {
    float k[3];
    gxm_gamma_fit_lut(r, g, b, k);
    gxm_set_gamma(k[0], k[1], k[2]);
}

static int smp_render_loop(SceSize size, void *arg) {
    (void)size;
    (void)arg;
    smp.entry();
    return 0;
}

static void smp_cleanup(void) {
    if (smp.thread >= 0) sceKernelDeleteThread(smp.thread);
    if (smp.wake >= 0) sceKernelDeleteSema(smp.wake);
    if (smp.done >= 0) sceKernelDeleteSema(smp.done);
    smp.thread = smp.wake = smp.done = -1;
    smp.entry = NULL;
    smp.busy = 0;
    atomic_store_explicit(&smp.data, NULL, memory_order_relaxed);
    gxm_set_smp(0, NULL);
}

qboolean GLimp_SpawnRenderThread(void (*fn)(void)) {
    if (smp.thread >= 0) return qtrue;
    smp.wake = sceKernelCreateSema("AliceSmpWake", 0, 0, 1, NULL);
    smp.done = sceKernelCreateSema("AliceSmpDone", 0, 0, 1, NULL);
    if (smp.wake < 0 || smp.done < 0) {
        smp_cleanup();
        return qfalse;
    }
    smp.entry = fn;
    smp.busy = 0;
    atomic_store_explicit(&smp.data, NULL, memory_order_relaxed);
    smp.thread = sceKernelCreateThread("AliceRender", smp_render_loop, 0x10000100,
                                       512 * 1024, 0, SCE_KERNEL_CPU_MASK_USER_1, NULL);
    if (smp.thread < 0 || sceKernelStartThread(smp.thread, 0, NULL) < 0) {
        smp_cleanup();
        return qfalse;
    }
    unsigned timeout = 10000000;
    if (sceKernelWaitSema(smp.done, 1, &timeout) < 0) {
        smp_cleanup();
        return qfalse;
    }
    published_presents = atomic_load_explicit(&presents, memory_order_acquire);
    gxm_set_smp(1, GLimp_FrontEndSleep);
    Sys_Print("VITA: SMP render thread active on Core 1\n");
    return qtrue;
}

void *GLimp_RendererSleep(void) {
    if (sceKernelSignalSema(smp.done, 1) < 0) return NULL;
    if (sceKernelWaitSema(smp.wake, 1, NULL) < 0) return NULL;
    return atomic_load_explicit(&smp.data, memory_order_acquire);
}

void GLimp_FrontEndSleep(void) {
    if (smp.thread < 0 || !smp.busy) return;
    unsigned timeout = 10000000;
    if (sceKernelWaitSema(smp.done, 1, &timeout) < 0)
        Sys_Error("SMP render thread stalled");
    smp.busy = 0;
    gxm_publish_timing();
    published_presents = atomic_load_explicit(&presents, memory_order_acquire);
}

void GLimp_WakeRenderer(void *data) {
    if (smp.thread < 0) Sys_Error("Unexpected threaded renderer");
    if (!data) {
        GLimp_FrontEndSleep();
        atomic_store_explicit(&smp.data, NULL, memory_order_release);
        sceKernelSignalSema(smp.wake, 1);
        unsigned timeout = 10000000;
        sceKernelWaitThreadEnd(smp.thread, NULL, &timeout);
        smp_cleanup();
        return;
    }
    if (smp.busy) GLimp_FrontEndSleep();
    atomic_store_explicit(&smp.data, data, memory_order_release);
    smp.busy = 1;
    if (sceKernelSignalSema(smp.wake, 1) < 0)
        Sys_Error("SMP render wake failed");
}
