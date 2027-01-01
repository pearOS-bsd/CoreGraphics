/* The blend modes other than Normal and Copy, over 8-bit premultiplied pixels.  Formulas and rounding measured on
 * macOS 26.7.2 (test/blend.inc).  BSD-2-Clause. */
#include <math.h>
#include "pcg_blend.h"

static unsigned d255(unsigned v) { v = (v + 127) / 255; return v > 255 ? 255 : v; }

/* sa * da * B(backdrop, source) in units of 255 * 255, from premultiplied values */
static double separable(int m, double s, double d, double sa, double da) {
    switch (m) {
    case 1: return s * d;                                                       /* multiply */
    case 2: return s * da + d * sa - s * d;                                     /* screen */
    case 3: return 2 * d <= da ? 2 * s * d : sa * da - 2 * (da - d) * (sa - s); /* overlay */
    case 4: return fmin(s * da, d * sa);                                        /* darken */
    case 5: return fmax(s * da, d * sa);                                        /* lighten */
    case 6: /* colour dodge: not limited to one, only the pixel's alpha limits the result */
        return d == 0 || sa == 0 ? 0 : s >= sa ? 1e9 : d * sa * sa / (sa - s);
    case 7: /* colour burn */
        if (d >= da) return sa * da;
        return sa == 0 ? 0 : s == 0 ? -1e9 : sa * da - (da - d) * sa * sa / s;
    case 8: { /* soft light */
        if (sa == 0 || da == 0) return 0;
        double cs = s / sa, cb = d / da;
        return (cb * cb + 2 * cs * cb * (1 - cb)) * sa * da;
    }
    case 9: return 2 * s <= sa + 1 ? 2 * s * d : sa * da - 2 * (da - d) * (sa - s); /* hard light */
    case 10: return fabs(s * da - d * sa);                                          /* difference */
    default: return s * da + d * sa - 2 * s * d;                                    /* exclusion */
    }
}

static double lum(const double *c) { return 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2]; }
static void set_lum(double *c, double l) {
    double d = l - lum(c);
    for (int i = 0; i < 3; i++) c[i] += d;
    double n = fmin(c[0], fmin(c[1], c[2])), x = fmax(c[0], fmax(c[1], c[2]));
    l = lum(c);
    for (int i = 0; i < 3; i++) {
        if (n < 0) c[i] = l + (c[i] - l) * l / (l - n);
        if (x > 1) c[i] = l + (c[i] - l) * (1 - l) / (x - l);
    }
}
static double sat(const double *c) { return fmax(c[0], fmax(c[1], c[2])) - fmin(c[0], fmin(c[1], c[2])); }
static void set_sat(double *c, double s) {
    int hi = 0, lo = 0;
    for (int i = 1; i < 3; i++) { if (c[i] > c[hi]) hi = i; if (c[i] < c[lo]) lo = i; }
    if (c[hi] <= c[lo]) { c[0] = c[1] = c[2] = 0; return; }
    int mid = 3 - hi - lo;
    c[mid] = (c[mid] - c[lo]) * s / (c[hi] - c[lo]);
    c[hi] = s; c[lo] = 0;
}

void pcg_composite(int mode, int n, unsigned *d, const unsigned *s, unsigned full_alpha, unsigned cov) {
    unsigned sa = s[n], da = d[n], o[4];
    if (mode >= 16 && mode != 26) { /* Porter and Duff, and plus lighter: source * fa + backdrop * fb */
        unsigned fa = 0, fb = 0;
        switch (mode) {
        case 18: fa = da; break;                          /* source in */
        case 19: fa = 255 - da; break;                    /* source out */
        case 20: fa = da; fb = 255 - full_alpha; break;   /* source atop */
        case 21: fa = 255 - da; fb = 255; break;          /* destination over */
        case 22: fb = full_alpha; break;                  /* destination in */
        case 23: fb = 255 - full_alpha; break;            /* destination out */
        case 24: fa = 255 - da; fb = full_alpha; break;   /* destination atop */
        case 25: fa = 255 - da; fb = 255 - full_alpha; break; /* xor */
        case 27: fa = 255; fb = 255; break;               /* plus lighter */
        }
        fb = (fb * cov + 127) / 255 + 255 - cov; /* outside the coverage the backdrop stays */
        for (int i = 0; i <= n; i++) o[i] = d255(s[i] * fa + d[i] * fb);
    } else if (mode == 26) { /* plus darker */
        unsigned a = sa + da > 255 ? 255 : sa + da;
        for (int i = 0; i < n; i++) {
            unsigned lack = (da - (d[i] < da ? d[i] : da)) + (sa - (s[i] < sa ? s[i] : sa));
            o[i] = lack > a ? 0 : a - lack;
        }
        o[n] = a;
    } else {
        o[n] = d255(255 * sa + da * (255 - sa));
        double x[3] = {0, 0, 0};
        if (mode >= 12) { /* hue, saturation, colour, luminosity */
            if (sa && da) {
                double cs[3], cb[3], r[3];
                for (int i = 0; i < 3; i++) { cs[i] = (double)s[n == 3 ? i : 0] / sa; cb[i] = (double)d[n == 3 ? i : 0] / da; }
                if (mode == 12) { for (int i = 0; i < 3; i++) r[i] = cs[i]; set_sat(r, sat(cb)); set_lum(r, lum(cb)); }
                else if (mode == 13) { for (int i = 0; i < 3; i++) r[i] = cb[i]; set_sat(r, sat(cs)); set_lum(r, lum(cb)); }
                else if (mode == 14) { for (int i = 0; i < 3; i++) r[i] = cs[i]; set_lum(r, lum(cb)); }
                else { for (int i = 0; i < 3; i++) r[i] = cb[i]; set_lum(r, lum(cs)); }
                for (int i = 0; i < 3; i++) x[i] = r[i] * sa * da;
            }
        } else
            for (int i = 0; i < n; i++) x[i] = separable(mode, s[i], d[i], sa, da);
        for (int i = 0; i < n; i++) {
            double v = floor((s[i] * (double)(255 - da) + d[i] * (double)(255 - sa) + x[i] + 127) / 255);
            o[i] = v < 0 ? 0 : v > o[n] ? o[n] : (unsigned)v;
        }
    }
    for (int i = 0; i <= n; i++) d[i] = o[i];
}
