// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <math.h>

// Fit a rational Pade [2/1] curve:
//   f(c) = saturate((c * (k[0] + k[1] * c)) / (1 + k[2] * c))
// to the 256-entry hardware gamma ramp supplied by R_SetColorMappings().
//
// Properties guaranteed for every output coefficient triple:
//   - Exact identity (1, 0, 0) whenever the ramp is identity (r_gamma == 1.0).
//   - f(0) == 0 exactly (pure black never lifts).
//   - k[2] >= 0 so the denominator 1 + k[2]*c >= 1 on [0, 1] (no poles/NaN).
//   - k[0] >= 0 and non-decreasing on [0, 1] for all valid monotonic ramps.
//   - Bounded within FP16-safe range for SGX543 half3 fragment evaluation.

static inline void gxm_gamma_identity(float k[3]) {
    k[0] = 1.0f;
    k[1] = 0.0f;
    k[2] = 0.0f;
}

static inline float gxm_gamma_clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline float gxm_gamma_eval(float c, const float k[3]) {
    if (c <= 0.0f) return 0.0f;
    if (c > 1.0f) c = 1.0f;
    float num = c * (k[0] + k[1] * c);
    float den = 1.0f + k[2] * c;
    return gxm_gamma_clampf(num / den, 0.0f, 1.0f);
}

// Fast-path predicate for SGX543: skip the per-pixel rational division shader
// whenever the fitted ramp is within ~2.5/255 of identity (covers exact 1.0
// as well as stock Alice's default r_gamma = 1.016006, max dev 1.4/255, while
// engaging immediately for any non-default Brightness slider step <=0.95 or >=1.05
// and for any r_overBrightBits > 0).
static inline int gxm_gamma_is_near_identity(const float k[3]) {
    static const float probes[6] = { 0.1f, 0.25f, 0.5f, 0.75f, 0.9f, 1.0f };
    for (int i = 0; i < 6; ++i) {
        if (fabsf(gxm_gamma_eval(probes[i], k) - probes[i]) > 0.010f)
            return 0;
    }
    return 1;
}

static inline void gxm_gamma_fit_unit(const double *y, int hi, double end,
                                      int nonneg_k2, double *out_k1,
                                      double *out_k2, double *out_k3) {
    double x_scale = (double)(hi + 1) / 255.0;
    double k1 = end, k3 = 0.0;
    const double reg = 1e-4;
    for (int iter = 0; iter < 6; ++iter) {
        double a11 = 0.0, a12 = 0.0, a22 = 0.0, r1 = 0.0, r2 = 0.0;
        for (int i = 1; i <= hi; ++i) {
            double u = ((double)i / 255.0) / x_scale;
            double yi = y[i];
            double w = 1.0 / (1.0 + k3 * u);
            double w2 = w * w;
            double b1 = u * (1.0 - u);
            double b2 = u * (end * u - yi);
            double rhs = yi - end * u * u;
            a11 += w2 * b1 * b1;
            a12 += w2 * b1 * b2;
            a22 += w2 * b2 * b2;
            r1 += w2 * rhs * b1;
            r2 += w2 * rhs * b2;
        }
        a22 += reg;
        double det = a11 * a22 - a12 * a12;
        if (fabs(det) < 1e-12) {
            k1 = end;
            k3 = 0.0;
            break;
        }
        k1 = (r1 * a22 - r2 * a12) / det;
        k3 = (a11 * r2 - a12 * r1) / det;
        if (k3 < 0.0) {
            k3 = 0.0;
            double num = 0.0, den = 0.0;
            for (int i = 1; i <= hi; ++i) {
                double u = ((double)i / 255.0) / x_scale;
                double b1 = u * (1.0 - u);
                num += (y[i] - end * u * u) * b1;
                den += b1 * b1;
            }
            k1 = den > 1e-12 ? num / den : end;
            break;
        }
    }
    if (k1 < 0.0) k1 = 0.0;
    // Enforce f'(u) >= 0 on [0, 1]. For f(u) = u*(k1 + k2*u)/(1 + k3*u) with
    // k2 = end*(1 + k3) - k1, f'(1) >= 0 iff k1 <= end*(2 + k3).
    // When fitting a saturated overbright sub-range, require k2 >= 0
    // (k1 <= end*(1 + k3)) so f(u) stays >= 1 for u > 1 without dipping.
    double k1_max = nonneg_k2 ? end * (1.0 + k3) : end * (2.0 + k3);
    if (k1 > k1_max) k1 = k1_max;
    double k2 = end * (1.0 + k3) - k1;
    *out_k1 = k1;
    *out_k2 = k2;
    *out_k3 = k3;
}

static inline void gxm_gamma_fit_lut(const unsigned char r[256],
                                     const unsigned char g[256],
                                     const unsigned char b[256],
                                     float k[3]) {
    if (!r || !g || !b) {
        gxm_gamma_identity(k);
        return;
    }
    int ident = 1;
    double y[256];
    for (int i = 0; i < 256; ++i) {
        if (r[i] != i || g[i] != i || b[i] != i) ident = 0;
        y[i] = (double)(r[i] + g[i] + b[i]) / (3.0 * 255.0);
    }
    if (ident) {
        gxm_gamma_identity(k);
        return;
    }
    if (y[255] <= 0.0) {
        k[0] = k[1] = k[2] = 0.0f;
        return;
    }

    int hi = 254;
    while (hi > 4 && y[hi] >= 254.5 / 255.0) --hi;

    double k1, k2, k3;
    if (hi < 240) {
        // Overbright ramp (r_overBrightBits > 0) saturates well before 255.
        double x_sat = (double)(hi + 1) / 255.0;
        gxm_gamma_fit_unit(y, hi, 1.0, 1, &k1, &k2, &k3);
        k1 /= x_sat;
        k2 /= x_sat * x_sat;
        k3 /= x_sat;
    } else {
        gxm_gamma_fit_unit(y, 254, y[255], 0, &k1, &k2, &k3);
    }

    if (!isfinite(k1) || !isfinite(k2) || !isfinite(k3)) {
        gxm_gamma_identity(k);
        return;
    }
    k[0] = gxm_gamma_clampf((float)k1, 0.0f, 1024.0f);
    k[1] = gxm_gamma_clampf((float)k2, -1024.0f, 1024.0f);
    k[2] = gxm_gamma_clampf((float)k3, 0.0f, 1024.0f);
}
