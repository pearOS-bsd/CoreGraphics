/* The blend modes other than Normal and Copy, over 8-bit premultiplied pixels.  The arithmetic is that of the masked
 * compositing routines of macOS 26.7.2 (argb32_mark_constmask and the functions it calls): the coverage scales the
 * source first, every mode then works on integers.  Checked by test/blend.inc.  BSD-2-Clause. */
#include "pcg_blend.h"

/* round(v / 255) for v up to 255 * 255 */
static unsigned d255(unsigned v) { v += 128; v = (v + (v >> 8)) >> 8; return v > 255 ? 255 : v; }
/* the part of x that a coverage k keeps, as Apple computes it: x - round(x * (255 - k) / 255) */
static unsigned scale(unsigned x, unsigned k) { return x - d255(x * (255 - k)); }
static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }

/* sa * da * B(backdrop, source) in units of 255 * 255, from premultiplied values */
static int separable(int m, int s, int d, int sa, int da) {
    switch (m) {
    case 1: return s * d;                                                       /* multiply */
    case 2: return s * da + d * sa - s * d;                                     /* screen */
    case 3: return 2 * d <= da ? 2 * s * d : sa * da - 2 * (da - d) * (sa - s); /* overlay */
    case 4: return imin(s * da, d * sa);                                        /* darken */
    case 5: return imax(s * da, d * sa);                                        /* lighten */
    case 6: /* colour dodge: not limited to sa * da, only the pixel's alpha limits the result */
        return d == 0 ? 0 : s >= sa ? 65025 : imin(65025, d * sa * sa / (sa - s));
    case 7: /* colour burn */
        if (d >= da) return sa * da;
        return s == 0 ? -(1 << 30) : sa * da - (da - d) * sa * sa / s;
    case 8: /* soft light */
        return da == 0 ? 0 : imax(0, 2 * d * s - (2 * s - sa) * d * d / da);
    case 9: return 2 * s <= sa + 1 ? 2 * s * d : sa * da - 2 * (da - d) * (sa - s); /* hard light */
    case 10: { int v = s * da - d * sa; return v < 0 ? -v : v; }                   /* difference */
    default: return s * da + d * sa - 2 * s * d;                                    /* exclusion */
    }
}

/* Hue, saturation, colour, luminosity.  Integer weights 77, 151, 28; channels are in units of the result's alpha. */
static int lum(const int *c) { return (77 * c[0] + 151 * c[1] + 28 * c[2] + 128) >> 8; }
static void order(const int *c, int *hi, int *mid, int *lo) {
    int x = c[0] < c[1];
    if (c[2] < (x ? c[0] : c[1])) { *hi = x; *mid = !x; *lo = 2; }
    else if (c[2] > (x ? c[1] : c[0])) { *hi = 2; *mid = x; *lo = !x; }
    else { *hi = x; *mid = 2; *lo = !x; }
}
static void set_sat(int *c, const int *from) {
    int hi, mid, lo, fh, fm, fl;
    order(c, &hi, &mid, &lo);
    order(from, &fh, &fm, &fl);
    int sat = from[fh] - from[fl];
    if (c[hi] > c[lo]) {
        int f = (int)(((unsigned)sat << 16) / (unsigned)(c[hi] - c[lo]));
        c[mid] = ((c[mid] - c[lo]) * f + 0x8000) >> 16;
        c[hi] = sat;
    } else
        c[hi] = c[mid] = 0;
    c[lo] = 0;
}
static void set_lum(int *c, const int *from, int limit) {
    int sum = 77 * (from[0] - c[0]) + 151 * (from[1] - c[1]) + 28 * (from[2] - c[2]), delta = (sum + 128) >> 8;
    for (int i = 0; i < 3; i++) c[i] += delta;
    if (sum >= -128 && sum <= 127) return;
    int n = imin(c[0], imin(c[1], c[2])), x = imax(c[0], imax(c[1], c[2]));
    if (x <= limit && n >= 0) return;
    int l = lum(c), num, den;
    if (delta < 0) { num = l; den = l - n; }
    else { num = limit - l; den = x - l; }
    if (!den) return;
    int f = (int)((long long)num * 65536 / den);
    for (int i = 0; i < 3; i++) c[i] = (int)(((long long)(c[i] - l) * f + 0x8000) >> 16) + l;
}
static void nonseparable(int mode, int n, unsigned *d, const unsigned *s, unsigned *o) {
    int sa = (int)s[n], da = (int)d[n], ab = (int)d255((unsigned)(sa * da)), cs[3], cb[3], r[3];
    unsigned rest[3];
    for (int i = 0; i < 3; i++) {
        int si = imin((int)s[n == 3 ? i : 0], sa), di = imin((int)d[n == 3 ? i : 0], da);
        rest[i] = (unsigned)(di * (255 - sa) + si * (255 - da));
        cs[i] = (int)d255((unsigned)(si * da));
        cb[i] = (int)d255((unsigned)(di * sa));
    }
    if (mode == 12) { for (int i = 0; i < 3; i++) r[i] = cs[i]; set_sat(r, cb); set_lum(r, cb, ab); }
    else if (mode == 13) { for (int i = 0; i < 3; i++) r[i] = cb[i]; set_sat(r, cs); set_lum(r, cb, ab); }
    else if (mode == 14) { for (int i = 0; i < 3; i++) r[i] = cs[i]; set_lum(r, cb, ab); }
    else { for (int i = 0; i < 3; i++) r[i] = cb[i]; set_lum(r, cs, ab); }
    for (int i = 0; i < n; i++) o[i] = (d255(rest[i]) + (unsigned)r[i]) & 0xff;
    o[n] = (unsigned)(sa + da - ab);
}

void pcg_composite(int mode, int n, unsigned *d, const unsigned *full, unsigned cov) {
    unsigned da = d[n], s[4], o[4];
    /* source in, source out (and atop, xor with an opaque source) scale by coverage and destination alpha at once */
    int in = mode == 18 || (mode == 20 && full[n] == 255), out = mode == 19 || (mode == 25 && full[n] == 255);
    unsigned k = in ? d255(da * cov) : out ? d255((255 - da) * cov) : cov;
    for (int i = 0; i <= n; i++) s[i] = scale(full[i], k);
    unsigned sa = s[n];
    if (in || out) {
        for (int i = 0; i <= n; i++) { unsigned v = s[i] + d255(d[i] * (255 - cov)); o[i] = v > 255 ? 255 : v; }
    } else if (mode == 26) { /* plus darker */
        unsigned a = sa + da > 255 ? 255 : sa + da;
        for (int i = 0; i < n; i++) {
            unsigned lack = (da - (d[i] < da ? d[i] : da)) + (sa - (s[i] < sa ? s[i] : sa));
            o[i] = lack > a ? 0 : a - lack;
        }
        o[n] = a;
    } else if (mode >= 16) { /* Porter and Duff, and plus lighter */
        for (int i = 0; i <= n; i++) {
            unsigned v = 0;
            switch (mode) {
            case 16: v = d255(d[i] * (255 - cov)); break;                          /* clear */
            case 20: v = d255(s[i] * da + d[i] * (255 - sa)); break;               /* source atop */
            case 21: v = d[i] + d255(s[i] * (255 - da)); break;                    /* destination over */
            case 22: v = d255(d[i] * (d255(full[n] * cov) + 255 - cov)); break;     /* destination in */
            case 23: v = d255(d[i] * (d255((255 - full[n]) * cov) + 255 - cov)); break; /* destination out */
            case 24: v = d255(s[i] * (255 - da) + d[i] * (d255(full[n] * cov) + 255 - cov)); break; /* destination atop */
            case 25: v = d255(s[i] * (255 - da) + d[i] * (255 - sa)); break;       /* xor */
            default: v = s[i] + d[i]; break;                                       /* plus lighter */
            }
            o[i] = v > 255 ? 255 : v;
        }
    } else {
        if (!sa) return;
        if (mode >= 12)
            nonseparable(mode, n, d, s, o);
        else {
            int both = (int)((sa + da) * 255 - sa * da);
            for (int i = 0; i < n; i++) {
                int si = imin((int)s[i], (int)sa), di = imin((int)d[i], (int)da);
                int v = separable(mode, si, di, (int)sa, (int)da) + di * (int)(255 - sa) + si * (int)(255 - da);
                o[i] = d255((unsigned)imax(0, imin(v, both)));
            }
            o[n] = d255((unsigned)both);
        }
    }
    for (int i = 0; i <= n; i++) d[i] = o[i];
}

/* ---- gray ----
 * macOS 26.7.2 has its own routines for the two gray formats (W8_mark_constmask, GRAYa8_mark_constmask), with their own
 * roundings, and for some modes with results that are not what the mode means; both are reproduced. */
static unsigned floor255(unsigned v) { return v / 255; }
static unsigned ceil255(unsigned v) { return (v + 254) / 255; }
static unsigned clip255(unsigned v) { return v > 255 ? 255 : v; }

/* Gray without alpha: the backdrop is opaque.  g, a: the source at full coverage. */
static unsigned gray_opaque(int mode, unsigned d, unsigned g, unsigned a, unsigned cov) {
    unsigned full_a = a;
    g -= floor255(g * (255 - cov)); a -= floor255(a * (255 - cov)); /* ceil(x * cov / 255) */
    switch (mode) {
    case 0: case 20: return clip255(g + floor255(d * (255 - a)));
    case 17: case 18: return clip255(g + floor255(d * (255 - cov)));
    case 16: case 19: return ceil255(d * (255 - cov));
    case 22: case 24: return ceil255(d * (floor255(full_a * cov) + 255 - cov));
    case 23: case 25: return ceil255(d * (ceil255((255 - full_a) * cov) + 255 - cov));
    case 15: return a ? clip255(g + d255(d * (255 - a))) : d;
    case 26: { int v = (int)(a + 255 > 255 ? 255 : a + 255) - (int)((255 - d) + (a - (g < a ? g : a))); return v < 0 ? 0 : (unsigned)v; }
    case 27: return a ? clip255(g + d) : d;
    }
    if (mode >= 12 || !a) return d; /* destination over, hue, saturation, colour */
    int both = (int)(a * 255 + 255 * 255 - a * 255);
    int si = imin((int)g, (int)a);
    int v = separable(mode, si, (int)d, (int)a, 255) + (int)(d * (255 - a));
    return d255((unsigned)imax(0, imin(v, both)));
}

/* Gray with alpha, cov < 255.  Every division is rounded down here. */
static void gray_alpha(int mode, unsigned *d, const unsigned *full, unsigned cov, int masked) {
    int direct = cov == 255 && !masked; /* the routine without a coverage mask: a few modes differ in it */
    unsigned dg = d[0], da = d[1], sg = full[0], sa = full[1];
    int opaque = sa == 255;
    if (mode == 16) { d[0] = floor255(dg * (255 - cov)); d[1] = floor255(da * (255 - cov)); return; }
    if (mode == 17) { d[0] = floor255(sg * cov) + floor255(dg * (255 - cov)); d[1] = floor255(sa * cov) + floor255(da * (255 - cov)); return; }
    if (mode == 18 || mode == 19 || ((mode == 20 || mode == 25) && opaque)) {
        unsigned k = floor255(cov * (mode == 18 || mode == 20 ? da : 255 - da));
        d[0] = floor255(sg * k) + floor255(dg * (255 - cov)); d[1] = floor255(sa * k) + floor255(da * (255 - cov));
        return;
    }
    if (direct && (mode == 21 || (mode == 24 && opaque))) {
        /* destination over on fully covered pixels weighs the source with its own alpha, not the backdrop's, unless
         * the backdrop is empty or opaque */
        if (da == 255) return;
        if (!da) { d[0] = sg; d[1] = sa; return; }
        d[0] = (dg + floor255(sg * (255 - sa))) & 255; d[1] = (da + floor255(sa * (255 - sa))) & 255; /* wraps around */
        return;
    }
    unsigned g = floor255(sg * cov), a = floor255(sa * cov);
    /* colour burn, exclusion and the two plus modes take the low byte of the product instead of dividing it */
    if (!direct && (mode == 7 || mode == 11 || mode == 26 || mode == 27)) { g = (sg * cov) & 255; a = (sa * cov) & 255; }
    if (mode >= 22 && mode <= 24) {
        unsigned k = mode == 23 ? 255 - floor255(sa * cov) : floor255(sa * cov) + 255 - cov;
        if (mode == 24) { d[0] = floor255(g * (255 - da) + dg * k); d[1] = floor255(a * (255 - da) + da * k); }
        else { d[0] = floor255(dg * k); d[1] = floor255(da * k); }
        return;
    }
    if (mode == 26) { /* plus darker */
        unsigned al = clip255(da + a), lack = clip255(((da - dg) & 255) + (direct ? sa - sg : (cov * ((sa - sg) & 255)) & 255));
        d[0] = (al - lack) & 255; d[1] = al;
        return;
    }
    if (mode == 27) { d[0] = clip255(g + dg); d[1] = clip255(a + da); return; }
    if (!a) return;
    switch (mode) {
    case 0: d[0] = clip255(g + floor255(dg * (255 - a))); d[1] = clip255(a + floor255(da * (255 - a))); return;
    case 20: d[0] = floor255(g * da + dg * (255 - a)); return;
    case 21: d[0] = clip255(dg + floor255(g * (255 - da))); d[1] = clip255(da + floor255(a * (255 - da))); return;
    case 25: d[0] = floor255(g * (255 - da) + dg * (255 - a)); d[1] = floor255(a * (255 - da) + da * (255 - a)); return;
    }
    if (!da) { d[0] = g; d[1] = a; return; }
    if (mode >= 12) { /* hue, saturation, colour keep the gray of the backdrop, luminosity that of the source */
        unsigned kg = dg, ka = da, og = g, oa = a;
        if (mode == 14) { kg = g; ka = a; og = dg; oa = da; }
        unsigned rest = 0, kept = kg;
        if (oa != 255) { rest = (255 - oa) * kg; kept = floor255(oa * kg); }
        if (ka != 255) rest += (255 - ka) * og;
        unsigned t = oa + ka - oa * ka; /* not divided by 255: as Apple computes the alpha */
        d[0] = floor255(rest + kept) & 255;
        d[1] = (((t >> 8) + t + 1) >> 8) & 255;
        return;
    }
    int both = (int)((a + da) * 255 - a * da), B;
    if (mode == 7) B = da == dg ? (int)(a * da) : !g ? -(1 << 30) : (int)(a * da) - (int)((da - dg) * a * a / g);
    else if (mode == 9) B = 2 * g < a ? (int)(2 * g * dg) : (int)(a * da) - 2 * (int)(da - dg) * (int)(a - g);
    else if (mode == 6) B = !dg ? 0 : a == g ? 65025 : (int)(a * dg * a) / ((int)a - (int)g);
    else B = separable(mode, (int)g, (int)dg, (int)a, (int)da);
    int v = (int)(g * (255 - da) + dg * (255 - a)) + B;
    if (mode == 7 || mode == 11) { /* not limited to the alpha */
        if (mode == 11) { v = (int)(255 * (g + dg) - 2 * g * dg); }
        d[0] = floor255((unsigned)imax(0, v)) & 255;
    } else
        d[0] = floor255((unsigned)imax(0, imin(v, both)));
    d[1] = floor255((unsigned)both) & 255;
}

void pcg_composite_gray(int mode, int has_alpha, unsigned *d, const unsigned *full, unsigned cov, int masked) {
    if (!has_alpha) d[0] = gray_opaque(mode, d[0], full[0], full[1], cov);
    else gray_alpha(mode, d, full, cov, masked);
}
