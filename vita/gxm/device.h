// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "face_cache.h"

// The SDK uses short enums. Only pass fixed-layout data across this boundary.
enum { AG_WIDTH = 960, AG_HEIGHT = 544, AG_TEXTURES = 2560 };
enum { BF_ZERO, BF_ONE, BF_SRC, BF_INV_SRC, BF_DST, BF_INV_DST,
       BF_ALPHA, BF_INV_ALPHA, BF_DST_ALPHA, BF_INV_DST_ALPHA, BF_SATURATE };
enum { DEPTH_ALWAYS, DEPTH_LEQUAL, DEPTH_EQUAL };
enum { CULL_OFF, CULL_FRONT, CULL_BACK };
typedef struct {
    float xyz[3];
    uint8_t rgba[4];
    float uv[2][2];
} Vertex;
// paint_v reads the exact prefix up to, but excluding, the lightmap UV.
enum { PAINT_BYTES = offsetof(Vertex, uv[1]) };
static inline unsigned vertex_stride(int dual) {
    return dual ? sizeof(Vertex) : PAINT_BYTES;
}
typedef struct {
    float matrix[16], viewport[6], compare[4], fog[4];
    unsigned texture[2], clamp[2], src, dst;
    int depth, write, cull, mask, bias, units;
} Draw;

int gxm_open(void);
void gxm_close(void);
int gxm_upload(unsigned id, unsigned w, unsigned h, const void *rgba, int rgb_only, int mipmap);
int gxm_mip(unsigned id, unsigned level, unsigned w, unsigned h, const void *rgba);
int gxm_filter(unsigned id, int magnify, int linear, int mips, int trilinear);
void gxm_delete(unsigned id);
// A NULL output value in *indices means the preceding index upload was reused.
int gxm_stream(unsigned nv, unsigned ni, unsigned stride, uint8_t **vertices, uint16_t **indices, int repeat);
int gxm_face_stream(FaceKey *key, int repeat, uint8_t **v, uint16_t **idx);
int gxm_draw(const Draw *draw);
void gxm_set_gamma(float k1, float k2, float k3);
void gxm_on_suspend(void);
void gxm_on_resume(void);
int gxm_present(void);
int gxm_dialog_capture(void *image);
int gxm_dialog_present(const void *image);
void gxm_dialog_finish(void);
int gxm_read_rgb(unsigned x, unsigned y, unsigned w, unsigned h, uint8_t *dest);
int gxm_copy_display(void *pixels, unsigned bytes);
int gxm_pace(unsigned refreshes);
void gxm_set_smp(int active, void (*drain)(void));
void gxm_take_pace(int *paced, unsigned *start_us, unsigned *idle_us, uint64_t *frame_start);
void gxm_apply_pace(int paced, unsigned start_us, unsigned idle_us, uint64_t frame_start);
void gxm_publish_timing(void);
#ifdef ALICE_DEVICE_TEST
void gxm_texture_stats(unsigned *pages, unsigned *chains, unsigned *trimmed, unsigned *overflow);
typedef struct {
    unsigned scene_us, finish_us, queue_us, submission, idle_us, join_us, issued, submit_us;
} GxmTiming;
extern GxmTiming gxm_last_timing;
int gxm_drain_display(void);
unsigned gxm_display_interval(unsigned submission);
unsigned gxm_display_time(unsigned submission);
unsigned gxm_display_ready(unsigned submission);
#endif
