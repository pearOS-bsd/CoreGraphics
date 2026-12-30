/* Colour spaces made from data: ICC profiles (matrix and curve ones; LUT ones (mft1, mft2) convert through their
 * tables), calibrated RGB and gray, Lab, indexed, the extended and linear copies, and the ICC data
 * and property lists handed back to programs.  BSD-2-Clause.  Format: ICC.1:2010; behaviour: test/spaces.inc. */
#include <stdio.h>
#include "pcg_cs.h"

static void lut_free(struct pcg_lut *t) {
    if (t) { free(t->itab); free(t->clut); free(t->otab); free(t); }
}
void pcg_profile_free(struct pcg_profile *p) {
    if (!p) return;
    for (int i = 0; i < 3; i++) free(p->trc[i].tab);
    lut_free(p->to_pcs); lut_free(p->from_pcs);
    free(p->icc); free(p);
}
double pcg_curve_decode(const struct pcg_curve *k, double v) {
    double x = fabs(v), y;
    if (k->n) {
        double t = (x > 1 ? 1 : x) * (double)(k->n - 1);
        size_t i = (size_t)t; if (i >= k->n - 1) i = k->n - 2;
        y = (k->tab[i] + (t - (double)i) * (k->tab[i + 1] - k->tab[i])) / 65535.0;
    } else y = x >= k->d ? pow(fmax(k->a * x + k->b, 0), k->g) + k->e : k->c * x + k->f;
    return copysign(y, v);
}
/* the curves rise, so bisection inverts every kind of them */
double pcg_curve_encode(const struct pcg_curve *k, double v) {
    double y = fabs(v), lo = 0, hi = 1;
    while (!k->n && hi < 64 && pcg_curve_decode(k, hi) < y) hi *= 2;
    for (int i = 0; i < 48; i++) { double mid = (lo + hi) / 2; if (pcg_curve_decode(k, mid) < y) lo = mid; else hi = mid; }
    return copysign((lo + hi) / 2, v);
}

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static double s15(const uint8_t *p) { return (int32_t)be32(p) / 65536.0; }
#define SIG(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))
static const uint8_t *icc_tag(const uint8_t *p, size_t n, uint32_t sig, size_t *len) {
    size_t count = be32(p + 128);
    for (size_t i = 0; i < count && 132 + 12 * (i + 1) <= n; i++) {
        const uint8_t *e = p + 132 + 12 * i;
        if (be32(e) != sig) continue;
        size_t off = be32(e + 4), sz = be32(e + 8);
        if (off > n || sz > n - off || sz < 12) return NULL;
        *len = sz;
        return p + off;
    }
    return NULL;
}
static bool icc_xyz(const uint8_t *p, size_t n, uint32_t sig, double out[3]) {
    size_t len; const uint8_t *t = icc_tag(p, n, sig, &len);
    if (!t || len < 20 || be32(t) != SIG('X', 'Y', 'Z', ' ')) return false;
    for (int i = 0; i < 3; i++) out[i] = s15(t + 8 + 4 * i);
    return true;
}
static bool icc_curve(const uint8_t *p, size_t n, uint32_t sig, struct pcg_curve *k) {
    size_t len; const uint8_t *t = icc_tag(p, n, sig, &len);
    if (!t) return false;
    *k = (struct pcg_curve){1, 1, 0, 0, 0, 0, 0, NULL, 0};
    if (be32(t) == SIG('c', 'u', 'r', 'v')) {
        size_t cnt = be32(t + 8);
        if (cnt > (len - 12) / 2) return false;
        if (cnt == 1) k->g = (t[12] << 8 | t[13]) / 256.0;
        else if (cnt > 1) {
            k->tab = malloc(cnt * sizeof *k->tab);
            if (!k->tab) return false;
            for (size_t i = 0; i < cnt; i++) k->tab[i] = (uint16_t)(t[12 + 2 * i] << 8 | t[13 + 2 * i]);
            k->n = cnt;
        }
        return true;
    }
    if (be32(t) != SIG('p', 'a', 'r', 'a')) return false;
    static const int np[] = {1, 3, 4, 5, 7};
    int type = t[8] << 8 | t[9];
    if (type > 4 || 12 + 4 * (size_t)np[type] > len) return false;
    double v[7] = {0};
    for (int i = 0; i < np[type]; i++) v[i] = s15(t + 12 + 4 * i);
    k->g = v[0];
    if (type >= 1) { k->a = v[1]; k->b = v[2]; k->d = v[1] ? -v[2] / v[1] : 0; }
    if (type == 2) k->e = k->f = v[3];
    if (type >= 3) { k->c = v[3]; k->d = v[4]; }
    if (type == 4) { k->e = v[5]; k->f = v[6]; }
    return true;
}

/* ---- lookup tables ---- */
static uint16_t *lut_entries(const uint8_t *p, size_t count, bool wide) {
    uint16_t *v = malloc(count * sizeof *v);
    for (size_t i = 0; v && i < count; i++) v[i] = wide ? (uint16_t)(p[2 * i] << 8 | p[2 * i + 1]) : (uint16_t)(p[i] * 257);
    return v;
}
static struct pcg_lut *icc_lut(const uint8_t *p, size_t n, uint32_t sig, bool lab) {
    size_t len; const uint8_t *t = icc_tag(p, n, sig, &len);
    if (!t || len < 52) return NULL;
    bool wide = be32(t) == SIG('m', 'f', 't', '2');
    if (!wide && be32(t) != SIG('m', 'f', 't', '1')) return NULL;
    int in = t[8], out = t[9], grid = t[10], nin = wide ? t[48] << 8 | t[49] : 256, nout = wide ? t[50] << 8 | t[51] : 256;
    if (in < 1 || in > 4 || out < 1 || out > 4 || grid < 2 || nin < 2 || nout < 2) return NULL;
    size_t cells = (size_t)out, unit = wide ? 2 : 1, at = wide ? 52 : 48;
    for (int i = 0; i < in; i++) cells *= (size_t)grid;
    if (cells > len || at + ((size_t)in * (size_t)nin + cells + (size_t)out * (size_t)nout) * unit > len) return NULL;
    struct pcg_lut *l = calloc(1, sizeof *l);
    if (!l) return NULL;
    *l = (struct pcg_lut){in, out, grid, nin, nout, lab, wide, NULL, NULL, NULL};
    l->itab = lut_entries(t + at, (size_t)in * (size_t)nin, wide); at += (size_t)in * (size_t)nin * unit;
    l->clut = lut_entries(t + at, cells, wide); at += cells * unit;
    l->otab = lut_entries(t + at, (size_t)out * (size_t)nout, wide);
    if (!l->itab || !l->clut || !l->otab) { lut_free(l); return NULL; }
    return l;
}
static double lut_curve(const uint16_t *tab, int n, double v) {
    double t = (v < 0 ? 0 : v > 1 ? 1 : v) * (n - 1);
    int i = (int)t; if (i >= n - 1) i = n - 2;
    return (tab[i] + (t - i) * (tab[i + 1] - tab[i])) / 65535.0;
}
static void lut_run(const struct pcg_lut *l, const double *in, double *out) {
    double frac[4]; size_t stride[4], base = 0, s = (size_t)l->out;
    for (int i = l->in - 1; i >= 0; i--) { stride[i] = s; s *= (size_t)l->grid; }
    for (int i = 0; i < l->in; i++) {
        double x = lut_curve(l->itab + i * l->nin, l->nin, in[i]) * (l->grid - 1);
        int c = (int)x; if (c >= l->grid - 1) c = l->grid - 2;
        frac[i] = x - c; base += (size_t)c * stride[i];
    }
    double v[4] = {0};
    for (int corner = 0; corner < 1 << l->in; corner++) {
        double w = 1; size_t at = base;
        for (int i = 0; i < l->in; i++) {
            if (corner >> i & 1) { w *= frac[i]; at += stride[i]; }
            else w *= 1 - frac[i];
        }
        for (int k = 0; w > 0 && k < l->out; k++) v[k] += w * l->clut[at + (size_t)k];
    }
    for (int k = 0; k < l->out; k++) out[k] = lut_curve(l->otab + k * l->nout, l->nout, v[k] / 65535.0);
}
static const double pcs_white[3] = {0.9642, 1, 0.8249};
void pcg_lut_to_xyz(const struct pcg_lut *l, const double *dev, double xyz[3]) {
    double v[4] = {0};
    lut_run(l, dev, v);
    if (!l->lab) { for (int i = 0; i < 3; i++) xyz[i] = v[i] * 65535 / 32768; return; }
    /* the two table types encode Lab differently */
    double L = l->wide ? v[0] * 65535 * 100 / 65280 : v[0] * 100, a = l->wide ? v[1] * 65535 / 256 - 128 : v[1] * 255 - 128,
           b = l->wide ? v[2] * 65535 / 256 - 128 : v[2] * 255 - 128, fy = (L + 16) / 116, f[3] = {fy + a / 500, fy, fy - b / 200};
    for (int i = 0; i < 3; i++) xyz[i] = pcs_white[i] * (f[i] * f[i] * f[i] > 216.0 / 24389 ? f[i] * f[i] * f[i] : (116 * f[i] - 16) * 27 / 24389);
}
void pcg_lut_from_xyz(const struct pcg_lut *l, const double xyz[3], double *dev) {
    double v[3];
    if (!l->lab) for (int i = 0; i < 3; i++) v[i] = xyz[i] * 32768 / 65535;
    else {
        double f[3];
        for (int i = 0; i < 3; i++) { double t = xyz[i] / pcs_white[i]; f[i] = t > 216.0 / 24389 ? cbrt(t) : (24389.0 / 27 * t + 16) / 116; }
        double L = 116 * f[1] - 16, a = 500 * (f[0] - f[1]), b = 200 * (f[1] - f[2]);
        v[0] = l->wide ? L * 65280 / 100 / 65535 : L / 100;
        v[1] = l->wide ? (a + 128) * 256 / 65535 : (a + 128) / 255;
        v[2] = l->wide ? (b + 128) * 256 / 65535 : (b + 128) / 255;
    }
    lut_run(l, v, dev);
}
/* relative colorimetric (table 1), else the perceptual one; only for spaces of three or four device components */
static void icc_luts(const uint8_t *data, size_t n, int ncomp, struct pcg_profile *p) {
    bool lab = be32(data + 20) == SIG('L', 'a', 'b', ' ');
    p->to_pcs = icc_lut(data, n, SIG('A', '2', 'B', '1'), lab);
    if (!p->to_pcs) p->to_pcs = icc_lut(data, n, SIG('A', '2', 'B', '0'), lab);
    p->from_pcs = icc_lut(data, n, SIG('B', '2', 'A', '1'), lab);
    if (!p->from_pcs) p->from_pcs = icc_lut(data, n, SIG('B', '2', 'A', '0'), lab);
    if (p->to_pcs && (p->to_pcs->in != ncomp || p->to_pcs->out != 3)) { lut_free(p->to_pcs); p->to_pcs = NULL; }
    if (p->from_pcs && (p->from_pcs->in != 3 || p->from_pcs->out != ncomp)) { lut_free(p->from_pcs); p->from_pcs = NULL; }
}
const struct pcg_profile *pcg_generic_cmyk(void) {
    static struct pcg_profile *volatile loaded;
    static volatile int tried;
    if (!tried) {
        FILE *f = fopen("/System/Library/ColorSync/Profiles/Generic CMYK Profile.icc", "rb");
        uint8_t *d = f ? malloc(1 << 20) : NULL;
        size_t n = d ? fread(d, 1, 1 << 20, f) : 0;
        if (f) fclose(f);
        struct pcg_profile *p = n >= 132 ? calloc(1, sizeof *p) : NULL;
        if (p) { icc_luts(d, n, 4, p); loaded = p; } /* kept for the life of the program */
        free(d);
        tried = 1;
    }
    return loaded;
}

/* a space equal to a built-in one gets its name (measured: the Mac's own sRGB, P3, Adobe RGB... files come back named) */
static const char *const known[] = {"kCGColorSpaceSRGB", "kCGColorSpaceDisplayP3", "kCGColorSpaceAdobeRGB1998", "kCGColorSpaceGenericRGB",
                                    "kCGColorSpaceITUR_2020", "kCGColorSpaceROMMRGB", "kCGColorSpaceGenericGrayGamma2_2", "kCGColorSpaceGenericGray", "kCGColorSpaceLinearGray",
                                    "kCGColorSpaceLinearSRGB"};
static pcg_colorspace_ref match_named(int model, const struct pcg_profile *p) {
    for (size_t i = 0; i < sizeof known / sizeof *known; i++) {
        pcg_colorspace_ref s = pcg_cs_named(known[i]);
        struct pcg_profile q;
        if (s->model != model || !pcg_cs_describe(s, &q)) continue;
        bool same = true;
        if (model == PCG_CS_RGB) for (int j = 0; j < 9; j++) same &= fabs(p->m[j] - q.m[j]) < 0.003;
        /* the Mac's ITU-R and ROMM files carry the standards' curves, not the ones CoreGraphics computes with: primaries decide */
        if (same && (strstr(known[i], "2020") || strstr(known[i], "ROMM"))) return s;
        for (int c = 0; c < (model == PCG_CS_RGB ? 3 : 1) && same; c++)
            for (int j = 1; j < 16; j++) same &= fabs(pcg_curve_decode(&p->trc[c], j / 16.0) - pcg_curve_decode(&q.trc[c], j / 16.0)) < 0.004;
        if (same) return s;
    }
    return NULL;
}
static pcg_colorspace_ref from_icc(const uint8_t *data, size_t n) {
    if (!data || n < 132 || be32(data + 36) != SIG('a', 'c', 's', 'p')) return NULL;
    uint32_t space = be32(data + 16);
    int model, ncomp;
    if (space == SIG('R', 'G', 'B', ' ')) model = PCG_CS_RGB, ncomp = 3;
    else if (space == SIG('G', 'R', 'A', 'Y')) model = PCG_CS_GRAY, ncomp = 1;
    else if (space == SIG('C', 'M', 'Y', 'K')) model = PCG_CS_CMYK, ncomp = 4;
    else if (space == SIG('L', 'a', 'b', ' ')) model = PCG_CS_LAB, ncomp = 3;
    else if (space == SIG('X', 'Y', 'Z', ' ')) model = PCG_CS_XYZ, ncomp = 3;
    else return NULL;
    struct pcg_profile *p = calloc(1, sizeof *p);
    if (!p) return NULL;
    p->range[0] = p->range[2] = -128; p->range[1] = p->range[3] = 127;
    double col[3][3];
    if (model == PCG_CS_RGB && icc_xyz(data, n, SIG('r', 'X', 'Y', 'Z'), col[0]) && icc_xyz(data, n, SIG('g', 'X', 'Y', 'Z'), col[1]) &&
        icc_xyz(data, n, SIG('b', 'X', 'Y', 'Z'), col[2])) {
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) p->m[3 * i + j] = col[j][i];
        p->matrix = icc_curve(data, n, SIG('r', 'T', 'R', 'C'), &p->trc[0]) && icc_curve(data, n, SIG('g', 'T', 'R', 'C'), &p->trc[1]) &&
                    icc_curve(data, n, SIG('b', 'T', 'R', 'C'), &p->trc[2]);
    } else if (model == PCG_CS_GRAY) p->matrix = icc_curve(data, n, SIG('k', 'T', 'R', 'C'), &p->trc[0]);
    if (model == PCG_CS_CMYK || (model == PCG_CS_RGB && !p->matrix)) icc_luts(data, n, ncomp, p);
    const char *name = "";
    int flags = 0;
    if (p->matrix) {
        pcg_colorspace_ref s = match_named(model, p);
        if (s) name = s->name, flags = s->flags, p->matrix = false; /* computed as the named space */
    } else if (model == PCG_CS_CMYK) name = "kCGColorSpaceGenericCMYK";
    else if (model == PCG_CS_LAB) name = "kCGColorSpaceGenericLab";
    else if (model == PCG_CS_XYZ) name = "kCGColorSpaceGenericXYZ", flags = PCG_CSF_EXTENDED;
    p->icc = malloc(n);
    pcg_colorspace_ref c = p->icc ? pcg_cs_new(model, ncomp, name, flags) : NULL;
    if (!c) { pcg_profile_free(p); return NULL; }
    memcpy(p->icc, data, n); p->nicc = n;
    ((struct pcg_colorspace *)c)->prof = p;
    return c;
}

/* ---- writing a profile (version 4, matrix and parametric curves) ---- */
struct out { uint8_t b[2048]; size_t n; };
static void w32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static void put32(struct out *o, uint32_t v) { if (o->n + 4 <= sizeof o->b) { w32(o->b + o->n, v); o->n += 4; } }
static void putfix(struct out *o, double v) { put32(o, (uint32_t)(int32_t)lround(v * 65536)); }
static void tag_text(struct out *o, const char *s) {
    size_t len = strlen(s);
    put32(o, SIG('m', 'l', 'u', 'c')); put32(o, 0); put32(o, 1); put32(o, 12); put32(o, SIG('e', 'n', 'U', 'S')); put32(o, (uint32_t)len * 2); put32(o, 28);
    for (size_t i = 0; i < len && o->n + 2 <= sizeof o->b; i++) { o->b[o->n++] = 0; o->b[o->n++] = (uint8_t)s[i]; }
}
static void tag_xyz(struct out *o, const double v[3]) { put32(o, SIG('X', 'Y', 'Z', ' ')); put32(o, 0); for (int i = 0; i < 3; i++) putfix(o, v[i]); }
static void tag_curve(struct out *o, const struct pcg_curve *k) {
    if (k->n) {
        size_t cnt = k->n > 256 ? 256 : k->n;
        put32(o, SIG('c', 'u', 'r', 'v')); put32(o, 0); put32(o, (uint32_t)cnt);
        for (size_t i = 0; i < cnt && o->n + 2 <= sizeof o->b; i++) {
            uint16_t v = k->tab[i * (k->n - 1) / (cnt - 1)];
            o->b[o->n++] = (uint8_t)(v >> 8); o->b[o->n++] = (uint8_t)v;
        }
        return;
    }
    put32(o, SIG('p', 'a', 'r', 'a')); put32(o, 0); put32(o, 4u << 16);
    double v[7] = {k->g, k->a, k->b, k->c, k->d, k->e, k->f};
    for (int i = 0; i < 7; i++) putfix(o, v[i]);
}
static uint8_t *make_icc(pcg_colorspace_ref cs, size_t *size) {
    struct pcg_profile p;
    bool matrix = pcg_cs_describe(cs, &p) && p.matrix;
    static const double d50[3] = {0.9642, 1.0, 0.8249};
    static const uint32_t spaces[] = {0, SIG('R', 'G', 'B', ' '), SIG('G', 'R', 'A', 'Y'), SIG('C', 'M', 'Y', 'K'), SIG('L', 'a', 'b', ' '), SIG('X', 'Y', 'Z', ' ')};
    if (cs->model < 1 || cs->model > 5) return NULL;
    uint32_t sig[9]; size_t off[9], len[9]; int nt = 0;
    struct out body = {{0}, 0};
    #define TAG(s, stmt) do { while (body.n & 3) body.n++; sig[nt] = (s); off[nt] = body.n; stmt; len[nt] = body.n - off[nt]; nt++; } while (0)
    const char *desc = cs->name[0] ? cs->name : "calibrated";
    if (!strncmp(desc, "kCGColorSpace", 13)) desc += 13;
    TAG(SIG('d', 'e', 's', 'c'), tag_text(&body, desc));
    TAG(SIG('c', 'p', 'r', 't'), tag_text(&body, "No copyright"));
    TAG(SIG('w', 't', 'p', 't'), tag_xyz(&body, d50));
    if (matrix && cs->model == PCG_CS_RGB) {
        static const uint32_t xyz[] = {SIG('r', 'X', 'Y', 'Z'), SIG('g', 'X', 'Y', 'Z'), SIG('b', 'X', 'Y', 'Z')};
        static const uint32_t trc[] = {SIG('r', 'T', 'R', 'C'), SIG('g', 'T', 'R', 'C'), SIG('b', 'T', 'R', 'C')};
        for (int j = 0; j < 3; j++) { double v[3] = {p.m[j], p.m[3 + j], p.m[6 + j]}; TAG(xyz[j], tag_xyz(&body, v)); }
        for (int j = 0; j < 3; j++) TAG(trc[j], tag_curve(&body, &p.trc[j]));
    } else if (matrix && cs->model == PCG_CS_GRAY) TAG(SIG('k', 'T', 'R', 'C'), tag_curve(&body, &p.trc[0]));
    #undef TAG
    size_t head = 132 + 12 * (size_t)nt, total = (head + body.n + 3) & ~(size_t)3;
    uint8_t *d = calloc(1, total);
    if (!d) return NULL;
    w32(d, (uint32_t)total); w32(d + 8, 0x04300000); w32(d + 12, SIG('m', 'n', 't', 'r')); w32(d + 16, spaces[cs->model]);
    w32(d + 20, cs->model == PCG_CS_LAB ? spaces[4] : spaces[5]); w32(d + 36, SIG('a', 'c', 's', 'p'));
    for (int i = 0; i < 3; i++) w32(d + 68 + 4 * i, (uint32_t)lround(d50[i] * 65536));
    w32(d + 128, (uint32_t)nt);
    for (int i = 0; i < nt; i++) { w32(d + 132 + 12 * i, sig[i]); w32(d + 136 + 12 * i, (uint32_t)(head + off[i])); w32(d + 140 + 12 * i, (uint32_t)len[i]); }
    memcpy(d + head, body.b, body.n);
    *size = total;
    return d;
}
/* the profile of a space: the bytes it was made from, or one written from its numbers; NULL for device, indexed, pattern */
static uint8_t *icc_of(pcg_colorspace_ref cs, size_t *n) {
    if (!cs || cs->device || cs->model == PCG_CS_INDEXED || cs->model == PCG_CS_PATTERN) return NULL;
    if (cs->prof && cs->prof->icc) {
        uint8_t *d = malloc(cs->prof->nicc);
        if (d) memcpy(d, cs->prof->icc, *n = cs->prof->nicc);
        return d;
    }
    return make_icc(cs, n);
}

/* ---- calibrated, Lab, indexed ---- */
static void mul3(const double a[9], const double b[9], double r[9]) {
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r[3 * i + j] = a[3 * i] * b[j] + a[3 * i + 1] * b[3 + j] + a[3 * i + 2] * b[6 + j];
}
/* Bradford adaptation of a matrix from the given white to D50 */
static void adapt(const pcg_float *white, double m[9]) {
    static const double B[9] = {0.8951, 0.2664, -0.1614, -0.7502, 1.7135, 0.0367, 0.0389, -0.0685, 1.0296};
    static const double Bi[9] = {0.9869929, -0.1470543, 0.1599627, 0.4323053, 0.5183603, 0.0492912, -0.0085287, 0.0400428, 0.9684867};
    static const double d50[3] = {0.9642, 1.0, 0.8249};
    double s[9] = {0}, t[9], u[9], r[9];
    for (int i = 0; i < 3; i++) {
        double from = B[3 * i] * white[0] + B[3 * i + 1] * white[1] + B[3 * i + 2] * white[2];
        double to = B[3 * i] * d50[0] + B[3 * i + 1] * d50[1] + B[3 * i + 2] * d50[2];
        s[4 * i] = from ? to / from : 1;
    }
    mul3(s, B, t); mul3(Bi, t, u); mul3(u, m, r);
    memcpy(m, r, sizeof r);
}
static pcg_colorspace_ref with_profile(int model, int ncomp, const struct pcg_profile *q) {
    struct pcg_profile *p = malloc(sizeof *p);
    pcg_colorspace_ref c = p ? pcg_cs_new(model, ncomp, "", 0) : NULL;
    if (!c) { free(p); return NULL; }
    *p = *q;
    ((struct pcg_colorspace *)c)->prof = p;
    return c;
}
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateCalibratedGray)(const pcg_float *white, const pcg_float *black, pcg_float gamma) {
    PCG_CALL(); (void)black;
    if (!white) return NULL;
    struct pcg_profile p = {0};
    p.matrix = true; p.trc[0] = (struct pcg_curve){gamma, 1, 0, 0, 0, 0, 0, NULL, 0};
    return with_profile(PCG_CS_GRAY, 1, &p);
}
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateCalibratedRGB)(const pcg_float *white, const pcg_float *black, const pcg_float *gamma, const pcg_float *matrix) {
    PCG_CALL(); (void)black;
    if (!white) return NULL;
    struct pcg_profile p = {0};
    p.matrix = true;
    for (int i = 0; i < 3; i++) {
        p.trc[i] = (struct pcg_curve){gamma ? gamma[i] : 1, 1, 0, 0, 0, 0, 0, NULL, 0};
        for (int j = 0; j < 3; j++) p.m[3 * i + j] = matrix ? matrix[3 * j + i] : i == j;
    }
    adapt(white, p.m);
    return with_profile(PCG_CS_RGB, 3, &p);
}
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateLab)(const pcg_float *white, const pcg_float *black, const pcg_float *range) {
    PCG_CALL(); (void)black;
    if (!white) return NULL;
    struct pcg_profile p = {0};
    for (int i = 0; i < 4; i++) p.range[i] = range ? range[i] : i & 1 ? 100 : -100;
    return with_profile(PCG_CS_LAB, 3, &p);
}
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateIndexed)(pcg_colorspace_ref base, size_t last, const unsigned char *table) {
    PCG_CALL();
    if (!base || !table || last > 255 || base->model == PCG_CS_INDEXED || base->model == PCG_CS_PATTERN) return NULL;
    size_t bytes = (last + 1) * (size_t)base->ncomp;
    uint8_t *copy = malloc(bytes);
    struct pcg_colorspace *c = copy ? (struct pcg_colorspace *)pcg_cs_new(PCG_CS_INDEXED, 1, "", 0) : NULL;
    if (!c) { free(copy); return NULL; }
    memcpy(copy, table, bytes);
    c->under = pcg_obj_retain(base); c->table = copy; c->ntable = last + 1;
    return c;
}
PCG_EXPORT void PCG(CGColorSpaceGetColorTable)(pcg_colorspace_ref cs, unsigned char *table) {
    PCG_CALL();
    if (cs && table && cs->model == PCG_CS_INDEXED) memcpy(table, cs->table, cs->ntable * (size_t)cs->under->ncomp);
}
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCopyBaseColorSpace)(pcg_colorspace_ref cs) { PCG_CALL(); return cs ? pcg_obj_retain(cs->under) : NULL; }
PCG_EXPORT bool PCG(CGColorSpaceIsHDR)(pcg_colorspace_ref cs) { PCG_CALL(); return cs && (cs->flags & (PCG_CSF_PQ | PCG_CSF_HLG)); }

/* ---- extended and linear copies ---- */
static const struct { const char *name, *ext, *lin, *extlin; } family[] = {
    {"kCGColorSpaceSRGB", "kCGColorSpaceExtendedSRGB", "kCGColorSpaceLinearSRGB", "kCGColorSpaceExtendedLinearSRGB"},
    {"kCGColorSpaceDisplayP3", "kCGColorSpaceExtendedDisplayP3", "kCGColorSpaceLinearDisplayP3", "kCGColorSpaceExtendedLinearDisplayP3"},
    {"kCGColorSpaceGenericGrayGamma2_2", "kCGColorSpaceExtendedGray", "kCGColorSpaceLinearGray", "kCGColorSpaceExtendedLinearGray"},
};
static pcg_colorspace_ref derive(pcg_colorspace_ref cs, bool extended, bool linear) {
    if (!cs || cs->device || (cs->model != PCG_CS_RGB && cs->model != PCG_CS_GRAY)) return NULL;
    for (size_t i = 0; i < sizeof family / sizeof *family; i++) {
        const char *n = cs->name;
        bool e = !strcmp(n, family[i].ext) || !strcmp(n, family[i].extlin), l = !strcmp(n, family[i].lin) || !strcmp(n, family[i].extlin);
        if (!e && !l && strcmp(n, family[i].name)) continue;
        e |= extended; l |= linear;
        return pcg_obj_retain(pcg_cs_named(e && l ? family[i].extlin : e ? family[i].ext : l ? family[i].lin : family[i].name));
    }
    struct pcg_profile q;
    if (!pcg_cs_describe(cs, &q) || !q.matrix) return NULL;
    struct pcg_profile p = {0};
    p.matrix = true; memcpy(p.m, q.m, sizeof p.m);
    for (int i = 0; i < (cs->model == PCG_CS_RGB ? 3 : 1); i++) {
        if (linear) p.trc[i] = (struct pcg_curve){1, 1, 0, 0, 0, 0, 0, NULL, 0};
        else {
            p.trc[i] = q.trc[i];
            if (q.trc[i].n) {
                p.trc[i].tab = malloc(q.trc[i].n * sizeof(uint16_t));
                if (p.trc[i].tab) memcpy(p.trc[i].tab, q.trc[i].tab, q.trc[i].n * sizeof(uint16_t)); else p.trc[i].n = 0;
            }
        }
    }
    pcg_colorspace_ref c = with_profile(cs->model, cs->ncomp, &p);
    if (c && extended) ((struct pcg_colorspace *)c)->flags = PCG_CSF_EXTENDED | PCG_CSF_WIDE;
    return c;
}
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateExtended)(pcg_colorspace_ref cs) { PCG_CALL(); return derive(cs, true, false); }
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateLinearized)(pcg_colorspace_ref cs) { PCG_CALL(); return derive(cs, false, true); }
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateExtendedLinearized)(pcg_colorspace_ref cs) { PCG_CALL(); return derive(cs, true, true); }

#ifdef PCG_USE_CF
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateWithICCData)(pcg_cf data) {
    PCG_CALL();
    if (!data || CFGetTypeID((CFTypeRef)data) != CFDataGetTypeID()) return NULL;
    return from_icc(CFDataGetBytePtr((CFDataRef)data), (size_t)CFDataGetLength((CFDataRef)data));
}
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateWithICCProfile)(pcg_cf data) { PCG_CALL(); return PCG(CGColorSpaceCreateWithICCData)(data); }
PCG_EXPORT pcg_cf PCG(CGColorSpaceCopyICCData)(pcg_colorspace_ref cs) {
    PCG_CALL();
    size_t n = 0;
    uint8_t *d = icc_of(cs, &n);
    if (!d) return NULL;
    CFDataRef r = CFDataCreate(NULL, d, (CFIndex)n);
    free(d);
    return r;
}
PCG_EXPORT pcg_cf PCG(CGColorSpaceCopyICCProfile)(pcg_colorspace_ref cs) { PCG_CALL(); return PCG(CGColorSpaceCopyICCData)(cs); }
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateICCBased)(size_t n, const pcg_float *range, pcg_provider_ref profile, pcg_colorspace_ref alternate) {
    PCG_CALL(); (void)range;
    CFDataRef d = profile ? (CFDataRef)PCG(CGDataProviderCopyData)(profile) : NULL;
    pcg_colorspace_ref c = NULL;
    if (d) { c = from_icc(CFDataGetBytePtr(d), (size_t)CFDataGetLength(d)); CFRelease(d); }
    if (c && (size_t)c->ncomp != n) { pcg_obj_release(c); c = NULL; }
    return c ? c : pcg_obj_retain(alternate);
}
/* measured: most named spaces answer a number, some their name, a space without a name its profile */
static const struct { int id; const char *name; } ids[] = {
    {1, "GenericGrayGamma2_2"}, {2, "ExtendedGray"}, {3, "LinearGray"}, {4, "ExtendedLinearGray"}, {5, "GenericLab"}, {6, "GenericXYZ"}, {7, "DisplayP3"},
    {8, "ExtendedDisplayP3"}, {9, "LinearDisplayP3"}, {10, "ExtendedLinearDisplayP3"}, {14, "AdobeRGB1998"}, {15, "SRGB"}, {16, "ExtendedSRGB"},
    {17, "LinearSRGB"}, {18, "ExtendedLinearSRGB"}, {19, "ACESCGLinear"}, {23, "ITUR_2020"}, {30, "ROMMRGB"}, {31, "DCIP3"},
};
PCG_EXPORT pcg_cf PCG(CGColorSpaceCopyPropertyList)(pcg_colorspace_ref cs) {
    PCG_CALL();
    if (!cs || cs->model == PCG_CS_PATTERN) return NULL;
    if (cs->model == PCG_CS_INDEXED) {
        CFTypeRef base = PCG(CGColorSpaceCopyPropertyList)(cs->under);
        if (!base) return NULL;
        CFDataRef t = CFDataCreate(NULL, cs->table, (CFIndex)(cs->ntable * (size_t)cs->under->ncomp));
        int last = (int)cs->ntable - 1;
        CFNumberRef l = CFNumberCreate(NULL, kCFNumberIntType, &last);
        const void *k[] = {CFSTR("kCGIndexedBaseColorSpaceKey"), CFSTR("kCGIndexedColorTableKey"), CFSTR("kCGLastIndexKey")}, *v[] = {base, t, l};
        CFDictionaryRef r = CFDictionaryCreate(NULL, k, v, 3, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFRelease(base); CFRelease(t); CFRelease(l);
        return r;
    }
    if (!cs->name[0]) return PCG(CGColorSpaceCopyICCData)(cs);
    for (size_t i = 0; i < sizeof ids / sizeof *ids; i++)
        if (!strncmp(cs->name, "kCGColorSpace", 13) && !strcmp(cs->name + 13, ids[i].name)) return CFNumberCreate(NULL, kCFNumberIntType, &ids[i].id);
    const char *name = !strcmp(cs->name, "kCGColorSpaceDeviceRGB") ? "kCGColorSpaceSRGB"
                     : !strcmp(cs->name, "kCGColorSpaceDeviceGray") ? "kCGColorSpaceGenericGrayGamma2_2" : cs->name;
    return CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
}
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateWithPropertyList)(pcg_cf plist) {
    PCG_CALL();
    if (!plist) return NULL;
    CFTypeID t = CFGetTypeID((CFTypeRef)plist);
    if (t == CFDataGetTypeID()) return PCG(CGColorSpaceCreateWithICCData)(plist);
    if (t == CFStringGetTypeID()) return PCG(CGColorSpaceCreateWithName)(plist);
    if (t == CFNumberGetTypeID()) {
        int id = 0; CFNumberGetValue((CFNumberRef)plist, kCFNumberIntType, &id);
        for (size_t i = 0; i < sizeof ids / sizeof *ids; i++)
            if (ids[i].id == id) { char n[64]; snprintf(n, sizeof n, "kCGColorSpace%s", ids[i].name); return pcg_obj_retain(pcg_cs_named(n)); }
        return NULL;
    }
    if (t != CFDictionaryGetTypeID()) return NULL;
    CFDictionaryRef d = (CFDictionaryRef)plist;
    CFTypeRef b = CFDictionaryGetValue(d, CFSTR("kCGIndexedBaseColorSpaceKey")), tab = CFDictionaryGetValue(d, CFSTR("kCGIndexedColorTableKey")),
              l = CFDictionaryGetValue(d, CFSTR("kCGLastIndexKey"));
    int last = -1;
    if (!b || !tab || !l || CFGetTypeID(tab) != CFDataGetTypeID() || CFGetTypeID(l) != CFNumberGetTypeID() || !CFNumberGetValue(l, kCFNumberIntType, &last)) return NULL;
    pcg_colorspace_ref base = PCG(CGColorSpaceCreateWithPropertyList)(b), r = NULL;
    if (base && last >= 0 && last <= 255 && CFDataGetLength(tab) >= (CFIndex)((size_t)(last + 1) * (size_t)base->ncomp))
        r = PCG(CGColorSpaceCreateIndexed)(base, (size_t)last, CFDataGetBytePtr(tab));
    pcg_obj_release(base);
    return r;
}
#else /* no CoreFoundation: these take and give CF objects */
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateWithICCData)(pcg_cf data) { PCG_CALL(); (void)data; (void)from_icc; return NULL; }
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateWithICCProfile)(pcg_cf data) { PCG_CALL(); (void)data; return NULL; }
PCG_EXPORT pcg_cf PCG(CGColorSpaceCopyICCData)(pcg_colorspace_ref cs) { PCG_CALL(); (void)cs; (void)icc_of; return NULL; }
PCG_EXPORT pcg_cf PCG(CGColorSpaceCopyICCProfile)(pcg_colorspace_ref cs) { PCG_CALL(); (void)cs; return NULL; }
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateICCBased)(size_t n, const pcg_float *range, pcg_provider_ref profile, pcg_colorspace_ref alternate) {
    PCG_CALL(); (void)n; (void)range; (void)profile; return pcg_obj_retain(alternate);
}
PCG_EXPORT pcg_cf PCG(CGColorSpaceCopyPropertyList)(pcg_colorspace_ref cs) { PCG_CALL(); (void)cs; return NULL; }
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateWithPropertyList)(pcg_cf plist) { PCG_CALL(); (void)plist; return NULL; }
#endif
