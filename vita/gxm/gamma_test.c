// SPDX-License-Identifier: GPL-2.0-only
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "gamma.h"

// Replicate R_SetColorMappings() from src/renderer/tr_image.c exactly.
static void build_engine_lut(double g, int shift, unsigned char lut[256]) {
    for (int i = 0; i < 256; ++i) {
        int inf;
        if (g == 1.0) inf = i;
        else inf = (int)(255.0 * pow((double)i / 255.0, 1.0 / g) + 0.5);
        inf <<= shift;
        if (inf < 0) inf = 0;
        if (inf > 255) inf = 255;
        lut[i] = (unsigned char)inf;
    }
}

// IEEE-754 binary16 round-trip to emulate SGX543 half precision on host.
static float to_f16(float f) {
    uint32_t u;
    memcpy(&u, &f, sizeof(u));
    uint32_t sign = (u >> 16) & 0x8000u;
    int exp = (int)((u >> 23) & 0xFFu) - 127;
    uint32_t mant = u & 0x7FFFFFu;
    uint16_t h;
    if (exp > 15) {
        h = (uint16_t)(sign | 0x7BFFu);
    } else if (exp < -14) {
        if (exp < -24) {
            h = (uint16_t)sign;
        } else {
            mant |= 0x800000u;
            int shift = -14 - exp;
            uint32_t sub = mant >> (shift + 13);
            h = (uint16_t)(sign | sub);
        }
    } else {
        uint32_t round = (mant + 0x1000u) >> 13;
        if (round == 0x400u) {
            round = 0;
            ++exp;
        }
        h = (uint16_t)(sign | ((uint32_t)(exp + 15) << 10) | round);
    }
    uint32_t hs = ((uint32_t)(h & 0x8000u)) << 16;
    uint32_t he = (h >> 10) & 0x1Fu;
    uint32_t hm = h & 0x3FFu;
    uint32_t out;
    if (he == 0) {
        if (hm == 0) {
            out = hs;
        } else {
            int e = -14;
            while ((hm & 0x400u) == 0) {
                hm <<= 1;
                --e;
            }
            hm &= 0x3FFu;
            out = hs | ((uint32_t)(e + 127) << 23) | (hm << 13);
        }
    } else {
        out = hs | ((uint32_t)(he - 15 + 127) << 23) | (hm << 13);
    }
    float res;
    memcpy(&res, &out, sizeof(res));
    return res;
}

static float eval_f16(float c, const float k[3]) {
    float hc = to_f16(c);
    float h0 = to_f16(k[0]);
    float h1 = to_f16(k[1]);
    float h2 = to_f16(k[2]);
    float num = to_f16(hc * to_f16(h0 + to_f16(h1 * hc)));
    float den = to_f16(1.0f + to_f16(h2 * hc));
    return gxm_gamma_clampf(to_f16(num / den), 0.0f, 1.0f);
}

int main(void) {
    unsigned char lut[256];
    float k[3];

    // 1. Exact identity at r_gamma = 1.0 (zero visual drift by default).
    build_engine_lut(1.0, 0, lut);
    gxm_gamma_fit_lut(lut, lut, lut, k);
    assert(k[0] == 1.0f && k[1] == 0.0f && k[2] == 0.0f);
    for (int i = 0; i < 256; ++i) {
        float c = (float)i / 255.0f;
        assert(gxm_gamma_eval(c, k) == c);
        assert(eval_f16(c, k) == to_f16(c));
    }

    // 2. Full Brightness slider sweep: r_gamma in [0.5, 1.5] plus default 1.016006.
    double worst_slider_err = 0.0;
    double worst_slider_rms = 0.0;
    double worst_dark_err = 0.0;
    for (int step = 50; step <= 150; step += 2) {
        double g = (double)step / 100.0;
        build_engine_lut(g, 0, lut);
        gxm_gamma_fit_lut(lut, lut, lut, k);
        assert(isfinite(k[0]) && isfinite(k[1]) && isfinite(k[2]));
        assert(k[0] >= 0.0f && k[2] >= 0.0f);

        float prev = -1.0f, prev16 = -1.0f;
        double max_err = 0.0, sum_sq = 0.0;
        for (int i = 0; i < 256; ++i) {
            float c = (float)i / 255.0f;
            float v = gxm_gamma_eval(c, k);
            float v16 = eval_f16(c, k);
            assert(v >= 0.0f && v <= 1.0f);
            assert(v16 >= 0.0f && v16 <= 1.0f);
            assert(v >= prev - 1e-6f);
            assert(v16 >= prev16);
            prev = v;
            prev16 = v16;
            double ref = pow((double)c, 1.0 / g);
            double err = fabs((double)v16 - ref);
            if (err > max_err) max_err = err;
            sum_sq += err * err;
        }
        // Black stays exact 0, white stays exact 1.
        assert(gxm_gamma_eval(0.0f, k) == 0.0f);
        assert(eval_f16(0.0f, k) == 0.0f);
        assert(fabsf(gxm_gamma_eval(1.0f, k) - 1.0f) < 1e-5f);
        assert(fabsf(eval_f16(1.0f, k) - 1.0f) < 2e-3f);

        double rms = sqrt(sum_sq / 256.0);
        if (max_err > worst_slider_err) worst_slider_err = max_err;
        if (rms > worst_slider_rms) worst_slider_rms = rms;
        if (g <= 1.0 && max_err > worst_dark_err) worst_dark_err = max_err;
    }
    assert(worst_dark_err < 0.005);   // < 0.5% for [0.5, 1.0]
    assert(worst_slider_err < 0.022); // < 2.2% worst-case FP16 across [0.5, 1.5]
    assert(worst_slider_rms < 0.006); // < 0.6% RMS across [0.5, 1.5]

    // 3. Monotonic ordering across Brightness values (0.6 < 1.0 < 1.4 at mid-grey).
    float mid[3];
    const double probes[3] = {0.6, 1.0, 1.4};
    for (int p = 0; p < 3; ++p) {
        build_engine_lut(probes[p], 0, lut);
        gxm_gamma_fit_lut(lut, lut, lut, k);
        mid[p] = eval_f16(0.5f, k);
    }
    assert(mid[0] < 0.35f && mid[1] == 0.5f && mid[2] > 0.58f);
    assert(mid[0] < mid[1] && mid[1] < mid[2]);

    // 4. Alice default r_gamma = 1.016006 and SGX543 near-identity fast-path gate.
    build_engine_lut(1.0, 0, lut);
    gxm_gamma_fit_lut(lut, lut, lut, k);
    assert(gxm_gamma_is_near_identity(k));

    build_engine_lut(1.016006, 0, lut);
    gxm_gamma_fit_lut(lut, lut, lut, k);
    assert(fabsf(eval_f16(0.5f, k) - (float)pow(0.5, 1.0 / 1.016006)) < 0.005f);
    assert(gxm_gamma_is_near_identity(k));

    const double non_ident[4] = {0.5, 0.95, 1.05, 1.5};
    for (int i = 0; i < 4; ++i) {
        build_engine_lut(non_ident[i], 0, lut);
        gxm_gamma_fit_lut(lut, lut, lut, k);
        assert(!gxm_gamma_is_near_identity(k));
    }
    build_engine_lut(1.0, 1, lut);
    gxm_gamma_fit_lut(lut, lut, lut, k);
    assert(!gxm_gamma_is_near_identity(k));

    // 5. Overbright shifts (r_overBrightBits = 1 and 2) remain monotonic and accurate.
    for (int shift = 1; shift <= 2; ++shift) {
        const double gs[4] = {0.6, 1.0, 1.2, 1.5};
        for (int j = 0; j < 4; ++j) {
            build_engine_lut(gs[j], shift, lut);
            gxm_gamma_fit_lut(lut, lut, lut, k);
            float prev = -1.0f;
            double max_err = 0.0;
            for (int i = 0; i < 256; ++i) {
                float v = eval_f16((float)i / 255.0f, k);
                assert(v >= 0.0f && v <= 1.0f);
                assert(v >= prev);
                prev = v;
                double err = fabs((double)v - (double)lut[i] / 255.0);
                if (err > max_err) max_err = err;
            }
            assert(max_err < 0.03);
        }
    }

    // 6. Extended console range up to r_gamma = 3.0 and adversarial LUTs.
    build_engine_lut(3.0, 0, lut);
    gxm_gamma_fit_lut(lut, lut, lut, k);
    float prev = -1.0f;
    for (int i = 0; i < 256; ++i) {
        float v = eval_f16((float)i / 255.0f, k);
        assert(v >= prev && v >= 0.0f && v <= 1.0f);
        prev = v;
    }

    unsigned char zeros[256] = {0};
    gxm_gamma_fit_lut(zeros, zeros, zeros, k);
    assert(gxm_gamma_eval(0.5f, k) == 0.0f);

    gxm_gamma_fit_lut(NULL, NULL, NULL, k);
    assert(k[0] == 1.0f && k[1] == 0.0f && k[2] == 0.0f);

    printf("PASS: GXM gamma Pade[2/1] exact identity, slider[0.5..1.5] max_err=%.2f%% (dark=%.2f%%) rms=%.2f%% mid(0.6/1.0/1.4)=%.3f/%.3f/%.3f\n",
           worst_slider_err * 100.0, worst_dark_err * 100.0, worst_slider_rms * 100.0,
           mid[0], mid[1], mid[2]);
    return 0;
}
