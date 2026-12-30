/* CGContextDrawPDFPage: the graphics operators of a page's content stream carried out with CGContext calls.
 * BSD-2-Clause.  Covered: paths, fills, strokes, clipping, device / ICC (by component count) / indexed / separation /
 * Lab colours, images and image masks with soft masks, forms, axial and radial shadings, tiling and shading patterns,
 * constant alpha, blend modes.  Not yet: text (there are no fonts), mesh shadings, soft masks of groups. */
#include "pcg_pdfcs.h"
#include "pcg_pdftext.h"
#include "pcg_cs.h"
#include <stdio.h>
#ifdef PCG_USE_CF
#include <dlfcn.h>
#endif

/* ---- PDF functions (PDF 32000-1, 7.10) ---- */
#define FN_MAX 32
static double clampd(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
static double interp(double x, double x0, double x1, double y0, double y1) { return x1 == x0 ? y0 : y0 + (x - x0) * (y1 - y0) / (x1 - x0); }

/* type 4: the PostScript calculator */
struct ps { double v[100]; int n; int steps; };
static void ps_push(struct ps *s, double v) { if (s->n < 100) s->v[s->n++] = v; }
static double ps_pop(struct ps *s) { return s->n ? s->v[--s->n] : 0; }
/* the closing brace matching the one before p */
static const char *ps_close(const char *p, const char *end) {
    int depth = 1;
    for (; p < end; p++) { if (*p == '{') depth++; else if (*p == '}' && !--depth) return p; }
    return end;
}
static void ps_run(struct ps *s, const char *p, const char *end, int depth) {
    const char *blk[2][2];
    int nb = 0;
    while (p < end && s->steps++ < 100000 && depth < 16) {
        if (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t' || *p == '}') { p++; continue; }
        if (*p == '{') {
            const char *e = ps_close(p + 1, end);
            if (nb < 2) { blk[nb][0] = p + 1; blk[nb][1] = e; nb++; }
            p = e < end ? e + 1 : end;
            continue;
        }
        char t[24];
        size_t k = 0;
        while (p < end && !strchr(" \n\r\t{}", *p)) { if (k < sizeof t - 1) t[k++] = *p; p++; }
        t[k] = 0;
        if ((t[0] >= '0' && t[0] <= '9') || t[0] == '-' || t[0] == '.' || t[0] == '+') { ps_push(s, strtod(t, NULL)); continue; }
        if (!strcmp(t, "if")) { if (ps_pop(s) != 0 && nb > 0) ps_run(s, blk[0][0], blk[0][1], depth + 1); nb = 0; continue; }
        if (!strcmp(t, "ifelse")) { int w = ps_pop(s) != 0 ? 0 : 1; if (nb == 2) ps_run(s, blk[w][0], blk[w][1], depth + 1); nb = 0; continue; }
        if (!strcmp(t, "true")) { ps_push(s, 1); continue; }
        if (!strcmp(t, "false")) { ps_push(s, 0); continue; }
        if (!strcmp(t, "pop")) { ps_pop(s); continue; }
        if (!strcmp(t, "exch")) { double a = ps_pop(s), b = ps_pop(s); ps_push(s, a); ps_push(s, b); continue; }
        if (!strcmp(t, "dup")) { double a = ps_pop(s); ps_push(s, a); ps_push(s, a); continue; }
        if (!strcmp(t, "copy")) { int c = (int)ps_pop(s); if (c > 0 && c <= s->n) { int from = s->n - c; for (int i = 0; i < c; i++) ps_push(s, s->v[from + i]); } continue; }
        if (!strcmp(t, "index")) { int c = (int)ps_pop(s); ps_push(s, c >= 0 && c < s->n ? s->v[s->n - 1 - c] : 0); continue; }
        if (!strcmp(t, "roll")) {
            int j = (int)ps_pop(s), c = (int)ps_pop(s);
            if (c > 0 && c <= s->n) {
                double tmp[100], *base = s->v + s->n - c;
                for (int i = 0; i < c; i++) tmp[((i + j) % c + c) % c] = base[i];
                memcpy(base, tmp, (size_t)c * sizeof *tmp);
            }
            continue;
        }
        double b = ps_pop(s);
        if (!strcmp(t, "neg")) ps_push(s, -b);
        else if (!strcmp(t, "abs")) ps_push(s, fabs(b));
        else if (!strcmp(t, "ceiling")) ps_push(s, ceil(b));
        else if (!strcmp(t, "floor")) ps_push(s, floor(b));
        else if (!strcmp(t, "round")) ps_push(s, floor(b + 0.5));
        else if (!strcmp(t, "truncate") || !strcmp(t, "cvi")) ps_push(s, trunc(b));
        else if (!strcmp(t, "cvr")) ps_push(s, b);
        else if (!strcmp(t, "sqrt")) ps_push(s, sqrt(b));
        else if (!strcmp(t, "sin")) ps_push(s, sin(b * M_PI / 180));
        else if (!strcmp(t, "cos")) ps_push(s, cos(b * M_PI / 180));
        else if (!strcmp(t, "ln")) ps_push(s, log(b));
        else if (!strcmp(t, "log")) ps_push(s, log10(b));
        else if (!strcmp(t, "not")) ps_push(s, b == 0 || b == 1 ? b == 0 : (double)~(long)b);
        else {
            double a = ps_pop(s), r = 0;
            if (!strcmp(t, "add")) r = a + b;
            else if (!strcmp(t, "sub")) r = a - b;
            else if (!strcmp(t, "mul")) r = a * b;
            else if (!strcmp(t, "div")) r = b ? a / b : 0;
            else if (!strcmp(t, "idiv")) r = (long)b ? (double)((long)a / (long)b) : 0;
            else if (!strcmp(t, "mod")) r = (long)b ? (double)((long)a % (long)b) : 0;
            else if (!strcmp(t, "exp")) r = pow(a, b);
            else if (!strcmp(t, "atan")) { r = atan2(a, b) * 180 / M_PI; if (r < 0) r += 360; }
            else if (!strcmp(t, "eq")) r = a == b;
            else if (!strcmp(t, "ne")) r = a != b;
            else if (!strcmp(t, "gt")) r = a > b;
            else if (!strcmp(t, "ge")) r = a >= b;
            else if (!strcmp(t, "lt")) r = a < b;
            else if (!strcmp(t, "le")) r = a <= b;
            else if (!strcmp(t, "and")) r = (double)((long)a & (long)b);
            else if (!strcmp(t, "or")) r = (double)((long)a | (long)b);
            else if (!strcmp(t, "xor")) r = (double)((long)a ^ (long)b);
            else if (!strcmp(t, "bitshift")) r = b >= 0 ? (double)((long)a << ((long)b & 31)) : (double)((long)a >> ((long)-b & 31));
            ps_push(s, r);
        }
    }
}
struct pdffn { pdfobj *obj; uint8_t *data; size_t len; int depth; };
static unsigned long bits_at(const uint8_t *d, size_t len, size_t pos, int n) {
    unsigned long v = 0;
    for (int i = 0; i < n; i++, pos++) v = v << 1 | (pos / 8 < len ? (d[pos / 8] >> (7 - pos % 8)) & 1 : 0);
    return v;
}
/* out[0..nout); returns the number of outputs the function has */
static int fn_eval(pdfobj *o, const double *in, int nin, double *out, int depth) {
    if (!o || depth > 4) return 0;
    if (o->type == PDF_ARRAY) { /* one single-output function per component */
        int n = 0;
        for (size_t i = 0; i < o->u.arr.n && n < FN_MAX; i++) {
            double t[FN_MAX] = {0};
            if (fn_eval(pdf_array_get(&o->u.arr, i), in, nin, t, depth + 1) > 0) out[n++] = t[0];
        }
        return n;
    }
    struct CGPDFDictionary *d = o->type == PDF_DICT ? &o->u.dict : o->type == PDF_STREAM ? &o->u.stm.dict : NULL;
    if (!d) return 0;
    double type = -1;
    pdf_number(pdf_dict_get(d, "FunctionType"), &type);
    struct CGPDFArray *dom = pdf_dict_array(d, "Domain"), *rng = pdf_dict_array(d, "Range");
    if (nin > FN_MAX) return 0;
    double x[FN_MAX];
    for (int i = 0; i < nin; i++) x[i] = dom ? clampd(in[i], pdf_array_num(dom, 2 * (size_t)i, 0), pdf_array_num(dom, 2 * (size_t)i + 1, 1)) : in[i];
    int nout = rng ? (int)(rng->n / 2) : 0;
    if (nout > FN_MAX) return 0;
    if (type == 2) {
        struct CGPDFArray *c0 = pdf_dict_array(d, "C0"), *c1 = pdf_dict_array(d, "C1");
        double e = 1;
        pdf_number(pdf_dict_get(d, "N"), &e);
        nout = c0 ? (int)c0->n : c1 ? (int)c1->n : 1;
        if (nout > FN_MAX) return 0;
        double p = e == 1 ? x[0] : pow(x[0], e);
        for (int i = 0; i < nout; i++) { double a = pdf_array_num(c0, (size_t)i, 0), b = pdf_array_num(c1, (size_t)i, 1); out[i] = a + p * (b - a); }
    } else if (type == 3) {
        struct CGPDFArray *fns = pdf_dict_array(d, "Functions"), *bounds = pdf_dict_array(d, "Bounds"), *enc = pdf_dict_array(d, "Encode");
        if (!fns || !fns->n || !dom) return 0;
        size_t k = 0;
        while (bounds && k < bounds->n && k + 1 < fns->n && x[0] >= pdf_array_num(bounds, k, 0)) k++;
        double lo = k ? pdf_array_num(bounds, k - 1, 0) : pdf_array_num(dom, 0, 0);
        double hi = k + 1 < fns->n ? pdf_array_num(bounds, k, 1) : pdf_array_num(dom, 1, 1);
        double t = interp(x[0], lo, hi, pdf_array_num(enc, 2 * k, 0), pdf_array_num(enc, 2 * k + 1, 1));
        nout = fn_eval(pdf_array_get(fns, k), &t, 1, out, depth + 1);
    } else if (type == 0 && o->type == PDF_STREAM && nout > 0 && nin >= 1 && nin <= 4) {
        struct CGPDFArray *size = pdf_dict_array(d, "Size"), *enc = pdf_dict_array(d, "Encode"), *dec = pdf_dict_array(d, "Decode");
        double bps = 8;
        pdf_number(pdf_dict_get(d, "BitsPerSample"), &bps);
        if (!size || (bps != 1 && bps != 2 && bps != 4 && bps != 8 && bps != 12 && bps != 16 && bps != 24 && bps != 32)) return 0;
        size_t len;
        uint8_t *s = pdf_stream_data(&o->u.stm, &len, NULL);
        if (!s) return 0;
        long sz[4]; double e[4];
        for (int i = 0; i < nin; i++) {
            sz[i] = (long)pdf_array_num(size, (size_t)i, 1);
            if (sz[i] < 1) sz[i] = 1;
            double a = dom ? pdf_array_num(dom, 2 * (size_t)i, 0) : 0, b = dom ? pdf_array_num(dom, 2 * (size_t)i + 1, 1) : 1;
            e[i] = clampd(interp(x[i], a, b, pdf_array_num(enc, 2 * (size_t)i, 0), pdf_array_num(enc, 2 * (size_t)i + 1, (double)(sz[i] - 1))), 0, (double)(sz[i] - 1));
        }
        double max = (double)((1ull << (int)bps) - 1);
        for (int j = 0; j < nout; j++) out[j] = 0;
        for (int corner = 0; corner < 1 << nin; corner++) { /* multilinear */
            double w = 1; size_t idx = 0, mul = 1;
            for (int i = 0; i < nin; i++) {
                long lo = (long)floor(e[i]), hi = lo + 1 < sz[i] ? lo + 1 : lo;
                double f = e[i] - (double)lo;
                w *= corner >> i & 1 ? f : 1 - f;
                idx += (size_t)(corner >> i & 1 ? hi : lo) * mul; mul *= (size_t)sz[i];
            }
            if (w == 0) continue;
            for (int j = 0; j < nout; j++) out[j] += w * (double)bits_at(s, len, (idx * (size_t)nout + (size_t)j) * (size_t)bps, (int)bps);
        }
        for (int j = 0; j < nout; j++) {
            double a = pdf_array_num(rng, 2 * (size_t)j, 0), b = pdf_array_num(rng, 2 * (size_t)j + 1, 1);
            out[j] = interp(out[j], 0, max, pdf_array_num(dec, 2 * (size_t)j, a), pdf_array_num(dec, 2 * (size_t)j + 1, b));
        }
        free(s);
    } else if (type == 4 && o->type == PDF_STREAM && nout > 0) {
        size_t len;
        uint8_t *s = pdf_stream_data(&o->u.stm, &len, NULL);
        if (!s) return 0;
        const char *p = (const char *)s, *end = p + len;
        while (p < end && *p != '{') p++;
        struct ps st = {{0}, 0, 0};
        for (int i = 0; i < nin; i++) ps_push(&st, x[i]);
        if (p < end) ps_run(&st, p + 1, ps_close(p + 1, end), 0);
        for (int j = nout - 1; j >= 0; j--) out[j] = ps_pop(&st);
        free(s);
    } else return 0;
    for (int j = 0; rng && j < nout && 2 * j + 1 < (int)rng->n; j++) out[j] = clampd(out[j], pdf_array_num(rng, 2 * (size_t)j, 0), pdf_array_num(rng, 2 * (size_t)j + 1, 1));
    return nout;
}

/* ---- colour spaces of a PDF, all turned into RGB ---- */
enum { K_GRAY = 1, K_RGB, K_CMYK, K_LAB, K_INDEXED, K_TINT, K_PATTERN };
struct pcs {
    int kind, n;
    struct pcs *base;           /* indexed: the base; tint: the alternate; pattern: the underlying space */
    uint8_t *lookup; size_t nlookup;
    pdfobj *tint;
    double white[3], range[4];
};
static struct pcs *pcs_new(struct pdfarena *a, int kind, int n) { struct pcs *s = pdf_alloc(a, sizeof *s); s->kind = kind; s->n = n; return s; }
static struct pcs *pcs_parse(struct pdfarena *a, pdfobj *o, struct CGPDFDictionary *res, int depth) {
    if (!o || depth > 4) return NULL;
    if (o->type == PDF_NAME) {
        const char *n = o->u.name;
        if (!strcmp(n, "DeviceGray") || !strcmp(n, "G") || !strcmp(n, "CalGray")) return pcs_new(a, K_GRAY, 1);
        if (!strcmp(n, "DeviceRGB") || !strcmp(n, "RGB") || !strcmp(n, "CalRGB")) return pcs_new(a, K_RGB, 3);
        if (!strcmp(n, "DeviceCMYK") || !strcmp(n, "CMYK")) return pcs_new(a, K_CMYK, 4);
        if (!strcmp(n, "Pattern")) return pcs_new(a, K_PATTERN, 0);
        return pcs_parse(a, pdf_dict_get(pdf_dict_dict(res, "ColorSpace"), n), res, depth + 1);
    }
    if (o->type != PDF_ARRAY || !o->u.arr.n) return NULL;
    struct CGPDFArray *v = &o->u.arr;
    pdfobj *f = pdf_array_get(v, 0);
    if (!f || f->type != PDF_NAME) return NULL;
    const char *n = f->u.name;
    if (!strcmp(n, "ICCBased")) {
        pdfobj *s = pdf_array_get(v, 1);
        double nc = 3;
        if (s && s->type == PDF_STREAM) pdf_number(pdf_dict_get(&s->u.stm.dict, "N"), &nc);
        return pcs_new(a, nc == 1 ? K_GRAY : nc == 4 ? K_CMYK : K_RGB, nc == 1 ? 1 : nc == 4 ? 4 : 3);
    }
    if (!strcmp(n, "CalGray")) return pcs_new(a, K_GRAY, 1);
    if (!strcmp(n, "CalRGB")) return pcs_new(a, K_RGB, 3);
    if (!strcmp(n, "Lab")) {
        struct pcs *s = pcs_new(a, K_LAB, 3);
        pdfobj *d = pdf_array_get(v, 1);
        struct CGPDFArray *w = d && d->type == PDF_DICT ? pdf_dict_array(&d->u.dict, "WhitePoint") : NULL, *r = d && d->type == PDF_DICT ? pdf_dict_array(&d->u.dict, "Range") : NULL;
        for (size_t i = 0; i < 3; i++) s->white[i] = pdf_array_num(w, i, i == 0 ? 0.9642 : i == 1 ? 1 : 0.8249);
        for (size_t i = 0; i < 4; i++) s->range[i] = pdf_array_num(r, i, i & 1 ? 100 : -100);
        return s;
    }
    if (!strcmp(n, "Indexed") || !strcmp(n, "I")) {
        struct pcs *s = pcs_new(a, K_INDEXED, 1);
        s->base = pcs_parse(a, pdf_array_get(v, 1), res, depth + 1);
        if (!s->base || s->base->kind == K_INDEXED || s->base->kind == K_PATTERN) return NULL;
        double hi = pdf_array_num(v, 2, 0);
        size_t want = (size_t)(hi < 0 ? 1 : hi > 255 ? 256 : hi + 1) * (size_t)s->base->n;
        s->lookup = pdf_alloc(a, want); s->nlookup = want;
        pdfobj *t = pdf_array_get(v, 3);
        if (t && t->type == PDF_STRING) memcpy(s->lookup, t->u.str.bytes, t->u.str.len < want ? t->u.str.len : want);
        else if (t && t->type == PDF_STREAM) {
            size_t len;
            uint8_t *d = pdf_stream_data(&t->u.stm, &len, NULL);
            if (d) memcpy(s->lookup, d, len < want ? len : want);
            free(d);
        }
        return s;
    }
    if (!strcmp(n, "Separation") || !strcmp(n, "DeviceN")) {
        pdfobj *names = pdf_array_get(v, 1);
        size_t nc = names && names->type == PDF_ARRAY ? names->u.arr.n : 1;
        if (nc < 1 || nc > FN_MAX) return NULL;
        struct pcs *s = pcs_new(a, K_TINT, (int)nc);
        s->base = pcs_parse(a, pdf_array_get(v, 2), res, depth + 1);
        s->tint = pdf_array_get(v, 3);
        return s->base ? s : NULL;
    }
    if (!strcmp(n, "Pattern")) {
        struct pcs *s = pcs_new(a, K_PATTERN, 0);
        if (v->n > 1) s->base = pcs_parse(a, pdf_array_get(v, 1), res, depth + 1);
        return s;
    }
    return NULL;
}
static double srgb_curve(double v) { v = clampd(v, 0, 1); return v <= 0.0031308 ? 12.92 * v : 1.055 * pow(v, 1 / 2.4) - 0.055; }
static double lab_f(double t) { return t > 6.0 / 29 ? t * t * t : 3 * (6.0 / 29) * (6.0 / 29) * (t - 4.0 / 29); }
static void pcs_rgb(const struct pcs *s, const double *c, double *rgb) {
    switch (s ? s->kind : 0) {
    case K_GRAY: rgb[0] = rgb[1] = rgb[2] = clampd(c[0], 0, 1); return;
    case K_RGB: for (int i = 0; i < 3; i++) rgb[i] = clampd(c[i], 0, 1); return;
    case K_CMYK: for (int i = 0; i < 3; i++) rgb[i] = (1 - clampd(c[i], 0, 1)) * (1 - clampd(c[3], 0, 1)); return;
    case K_LAB: {
        double fy = (c[0] + 16) / 116, fx = fy + clampd(c[1], s->range[0], s->range[1]) / 500, fz = fy - clampd(c[2], s->range[2], s->range[3]) / 200;
        /* relative to the white, adapted to D50, then the D50 sRGB matrix */
        double X = 0.9642 * lab_f(fx), Y = lab_f(fy), Z = 0.8249 * lab_f(fz);
        rgb[0] = srgb_curve(3.1338561 * X - 1.6168667 * Y - 0.4906146 * Z);
        rgb[1] = srgb_curve(-0.9787684 * X + 1.9161415 * Y + 0.0334540 * Z);
        rgb[2] = srgb_curve(0.0719453 * X - 0.2289914 * Y + 1.4052427 * Z);
        return;
    }
    case K_INDEXED: {
        size_t i = c[0] > 0 ? (size_t)(c[0] + 0.5) : 0, n = (size_t)s->base->n;
        if (i >= s->nlookup / n) i = s->nlookup / n - 1;
        double b[FN_MAX] = {0};
        for (size_t k = 0; k < n; k++) {
            double v = s->lookup[i * n + k] / 255.0;
            if (s->base->kind == K_LAB) v = k == 0 ? v * 100 : s->base->range[2 * k - 2] + v * (s->base->range[2 * k - 1] - s->base->range[2 * k - 2]);
            b[k] = v;
        }
        pcs_rgb(s->base, b, rgb);
        return;
    }
    case K_TINT: {
        double out[FN_MAX] = {0};
        if (fn_eval(s->tint, c, s->n, out, 0) > 0) pcs_rgb(s->base, out, rgb);
        else rgb[0] = rgb[1] = rgb[2] = 1 - clampd(c[0], 0, 1);
        return;
    }
    default: rgb[0] = rgb[1] = rgb[2] = 0;
    }
}

/* ---- the graphics state the context does not keep for us ---- */
struct pstate { struct pcs *fcs, *scs; double fc[FN_MAX], sc[FN_MAX], fa, sa; char *fpat, *spat; struct pdftext text; };
struct draw {
    pcg_context_ref c;
    struct CGPDFDocument *doc;
    struct pdfarena arena;
    int depth;
    struct pdffont *fonts; /* those the page has used */
    pcg_affine base; /* the context's CTM when the current content stream began: pattern space starts there */
};
static void set_color(struct draw *d, const struct pstate *g, bool stroke) {
    const struct pcs *s = stroke ? g->scs : g->fcs;
    const double *comp = stroke ? g->sc : g->fc;
    double a = stroke ? g->sa : g->fa, rgb[3];
    if (!s || s->kind == K_PATTERN) return;
    pcs_rgb(s, comp, rgb);
    if (s->kind == K_GRAY) { if (stroke) PCG(CGContextSetGrayStrokeColor)(d->c, rgb[0], a); else PCG(CGContextSetGrayFillColor)(d->c, rgb[0], a); }
    else { if (stroke) PCG(CGContextSetRGBStrokeColor)(d->c, rgb[0], rgb[1], rgb[2], a); else PCG(CGContextSetRGBFillColor)(d->c, rgb[0], rgb[1], rgb[2], a); }
}

static void run(struct draw *d, struct CGPDFStream *const *streams, size_t n, struct CGPDFDictionary *res, struct pstate start);

static bool matrix_of(struct CGPDFArray *a, pcg_affine *m) {
    if (!a || a->n < 6) return false;
    *m = (pcg_affine){pdf_array_num(a, 0, 1), pdf_array_num(a, 1, 0), pdf_array_num(a, 2, 0), pdf_array_num(a, 3, 1), pdf_array_num(a, 4, 0), pdf_array_num(a, 5, 0)};
    return true;
}
static bool rect_of(struct CGPDFArray *a, pcg_rect *r) {
    if (!a || a->n < 4) return false;
    double x0 = pdf_array_num(a, 0, 0), y0 = pdf_array_num(a, 1, 0), x1 = pdf_array_num(a, 2, 0), y1 = pdf_array_num(a, 3, 0);
    *r = (pcg_rect){{fmin(x0, x1), fmin(y0, y1)}, {fabs(x1 - x0), fabs(y1 - y0)}};
    return true;
}

/* ---- shadings ---- */
struct shinfo { pdfobj *fn; const struct pcs *cs; double alpha; };
static void sh_eval(void *info, const pcg_float *in, pcg_float *out) {
    struct shinfo *s = info;
    double x = in[0], v[FN_MAX] = {0}, rgb[3];
    fn_eval(s->fn, &x, 1, v, 0);
    pcs_rgb(s->cs, v, rgb);
    out[0] = rgb[0]; out[1] = rgb[1]; out[2] = rgb[2]; out[3] = s->alpha;
}
static void shading(struct draw *d, pdfobj *o, struct CGPDFDictionary *res, double alpha) {
    struct CGPDFDictionary *sh = !o ? NULL : o->type == PDF_DICT ? &o->u.dict : o->type == PDF_STREAM ? &o->u.stm.dict : NULL;
    if (!sh) return;
    double type = 0;
    pdf_number(pdf_dict_get(sh, "ShadingType"), &type);
    struct shinfo info = {pdf_dict_get(sh, "Function"), pcs_parse(&d->arena, pdf_dict_get(sh, "ColorSpace"), res, 0), alpha};
    struct CGPDFArray *co = pdf_dict_array(sh, "Coords"), *dom = pdf_dict_array(sh, "Domain"), *ext = pdf_dict_array(sh, "Extend");
    if ((type != 2 && type != 3) || !info.fn || !info.cs || !co) return;
    pcg_float domain[2] = {pdf_array_num(dom, 0, 0), pdf_array_num(dom, 1, 1)}, range[8] = {0, 1, 0, 1, 0, 1, 0, 1};
    pcg_function_callbacks cb = {0, sh_eval, NULL};
    pcg_function_ref f = PCG(CGFunctionCreate)(&info, 1, domain, 4, range, &cb);
    pcg_colorspace_ref rgb = PCG(CGColorSpaceCreateDeviceRGB)();
    pdfobj *e0 = pdf_array_get(ext, 0), *e1 = pdf_array_get(ext, 1);
    bool es = e0 && e0->type == PDF_BOOL && e0->u.b, ee = e1 && e1->type == PDF_BOOL && e1->u.b;
    pcg_shading_ref s = type == 2
        ? PCG(CGShadingCreateAxial)(rgb, (pcg_point){pdf_array_num(co, 0, 0), pdf_array_num(co, 1, 0)}, (pcg_point){pdf_array_num(co, 2, 0), pdf_array_num(co, 3, 0)}, f, es, ee)
        : PCG(CGShadingCreateRadial)(rgb, (pcg_point){pdf_array_num(co, 0, 0), pdf_array_num(co, 1, 0)}, pdf_array_num(co, 2, 0),
                                     (pcg_point){pdf_array_num(co, 3, 0), pdf_array_num(co, 4, 0)}, pdf_array_num(co, 5, 0), f, es, ee);
    pcg_rect box;
    PCG(CGContextSaveGState)(d->c);
    if (rect_of(pdf_dict_array(sh, "BBox"), &box)) PCG(CGContextClipToRect)(d->c, box);
    PCG(CGContextDrawShading)(d->c, s);
    PCG(CGContextRestoreGState)(d->c);
    PCG(CGShadingRelease)(s); PCG(CGColorSpaceRelease)(rgb); PCG(CGFunctionRelease)(f);
}

/* fill the current clip with a pattern */
static void pattern(struct draw *d, const struct pstate *g, bool stroke, struct CGPDFDictionary *res) {
    const char *name = stroke ? g->spat : g->fpat;
    pdfobj *o = name ? pdf_dict_get(pdf_dict_dict(res, "Pattern"), name) : NULL;
    struct CGPDFDictionary *p = !o ? NULL : o->type == PDF_DICT ? &o->u.dict : o->type == PDF_STREAM ? &o->u.stm.dict : NULL;
    if (!p) return;
    double type = 0;
    pdf_number(pdf_dict_get(p, "PatternType"), &type);
    pcg_affine m = {1, 0, 0, 1, 0, 0};
    matrix_of(pdf_dict_array(p, "Matrix"), &m);
    pcg_affine now = PCG(CGContextGetCTM)(d->c);
    PCG(CGContextSaveGState)(d->c);
    PCG(CGContextConcatCTM)(d->c, PCG(CGAffineTransformConcat)(PCG(CGAffineTransformConcat)(m, d->base), PCG(CGAffineTransformInvert)(now)));
    if (type == 2) shading(d, pdf_dict_get(p, "Shading"), res, stroke ? g->sa : g->fa);
    else if (type == 1 && o->type == PDF_STREAM && d->depth < 8) {
        pcg_rect bbox, clip = PCG(CGContextGetClipBoundingBox)(d->c);
        double xs = 0, ys = 0, paint = 1;
        pdf_number(pdf_dict_get(p, "XStep"), &xs); pdf_number(pdf_dict_get(p, "YStep"), &ys); pdf_number(pdf_dict_get(p, "PaintType"), &paint);
        xs = fabs(xs); ys = fabs(ys);
        if (rect_of(pdf_dict_array(p, "BBox"), &bbox) && xs > 0 && ys > 0) {
            double i0 = floor((clip.origin.x - bbox.origin.x - bbox.size.width) / xs), i1 = ceil((clip.origin.x + clip.size.width - bbox.origin.x) / xs);
            double j0 = floor((clip.origin.y - bbox.origin.y - bbox.size.height) / ys), j1 = ceil((clip.origin.y + clip.size.height - bbox.origin.y) / ys);
            struct CGPDFStream *s = &o->u.stm;
            struct CGPDFDictionary *r = pdf_dict_dict(p, "Resources");
            struct pstate st = {0};
            st.fa = stroke ? g->sa : g->fa; st.sa = st.fa;
            if (paint == 2) { /* a stencil: painted in the colour given with scn */
                const struct pcs *ps = stroke ? g->scs : g->fcs;
                st.fcs = st.scs = ps ? ps->base : NULL;
                memcpy(st.fc, stroke ? g->sc : g->fc, sizeof st.fc); memcpy(st.sc, st.fc, sizeof st.sc);
            } else { st.fcs = st.scs = pcs_new(&d->arena, K_GRAY, 1); }
            st.text.th = 1;
            if ((i1 - i0) * (j1 - j0) <= 20000)
                for (double j = j0; j <= j1; j++) for (double i = i0; i <= i1; i++) {
                    PCG(CGContextSaveGState)(d->c);
                    PCG(CGContextTranslateCTM)(d->c, i * xs, j * ys);
                    PCG(CGContextClipToRect)(d->c, bbox);
                    set_color(d, &st, false); set_color(d, &st, true);
                    pcg_affine keep = d->base;
                    d->base = PCG(CGContextGetCTM)(d->c); d->depth++;
                    run(d, &s, 1, r ? r : res, st);
                    d->depth--; d->base = keep;
                    PCG(CGContextRestoreGState)(d->c);
                }
        }
    }
    PCG(CGContextRestoreGState)(d->c);
}

/* ---- images ---- */
struct img { size_t w, h; int bpc, n; uint8_t *data; size_t len; };
static pdfobj *either(struct CGPDFDictionary *d, const char *longname, const char *shortname) {
    pdfobj *o = pdf_dict_get(d, longname);
    return o ? o : pdf_dict_get(d, shortname);
}
/* JPEG data goes through ImageIO, as on a Mac it goes through the system's JPEG decoder; without it the image is left out */
/* PNG and JPEG images are ImageIO's to decode, as they are on a Mac (the image it returns is its CoreGraphics's) */
#ifdef PCG_USE_CF
static pcg_image_ref imageio_image(pcg_provider_ref provider) {
    static void *io;
    if (!io) io = dlopen("/System/Library/Frameworks/ImageIO.framework/ImageIO", RTLD_LAZY);
    if (!io || !provider) return NULL;
    CFTypeRef (*src)(CFDataRef, CFDictionaryRef) = (CFTypeRef (*)(CFDataRef, CFDictionaryRef))dlsym(io, "CGImageSourceCreateWithData");
    pcg_image_ref (*img)(CFTypeRef, size_t, CFDictionaryRef) = (pcg_image_ref (*)(CFTypeRef, size_t, CFDictionaryRef))dlsym(io, "CGImageSourceCreateImageAtIndex");
    CFDataRef d = src && img ? (CFDataRef)PCG(CGDataProviderCopyData)(provider) : NULL;
    CFTypeRef s = d ? src(d, NULL) : NULL;
    pcg_image_ref image = s ? img(s, 0, NULL) : NULL;
    if (s) CFRelease(s);
    if (d) CFRelease(d);
    return image;
}
#else
static pcg_image_ref imageio_image(pcg_provider_ref provider) { (void)provider; return NULL; }
#endif
PCG_EXPORT pcg_image_ref PCG(CGImageCreateWithPNGDataProvider)(pcg_provider_ref provider, const pcg_float *decode, bool interpolate, int intent) {
    PCG_CALL(); (void)decode; (void)interpolate; (void)intent; return imageio_image(provider);
}
PCG_EXPORT pcg_image_ref PCG(CGImageCreateWithJPEGDataProvider)(pcg_provider_ref provider, const pcg_float *decode, bool interpolate, int intent) {
    PCG_CALL(); (void)decode; (void)interpolate; (void)intent; return imageio_image(provider);
}
static uint8_t *jpeg_rgb(const uint8_t *data, size_t len, size_t w, size_t h) {
#ifdef PCG_USE_CF
    static void *io;
    if (!io) io = dlopen("/System/Library/Frameworks/ImageIO.framework/ImageIO", RTLD_LAZY);
    if (!io) return NULL;
    CFTypeRef (*src)(CFDataRef, CFDictionaryRef) = (CFTypeRef (*)(CFDataRef, CFDictionaryRef))dlsym(io, "CGImageSourceCreateWithData");
    void *(*img)(CFTypeRef, size_t, CFDictionaryRef) = (void *(*)(CFTypeRef, size_t, CFDictionaryRef))dlsym(io, "CGImageSourceCreateImageAtIndex");
    if (!src || !img) return NULL;
    CFDataRef cf = CFDataCreate(NULL, data, (CFIndex)len);
    CFTypeRef s = cf ? src(cf, NULL) : NULL;
    void *image = s ? img(s, 0, NULL) : NULL;
    uint8_t *px = image ? calloc(h, w * 4) : NULL;
    if (px) {
        pcg_colorspace_ref rgb = PCG(CGColorSpaceCreateDeviceRGB)();
        pcg_context_ref c = PCG(CGBitmapContextCreate)(px, w, h, 8, w * 4, rgb, 1 /* premultiplied last */);
        if (c) PCG(CGContextDrawImage)(c, (pcg_rect){{0, 0}, {(pcg_float)w, (pcg_float)h}}, image);
        PCG(CGContextRelease)(c); PCG(CGColorSpaceRelease)(rgb);
    }
    if (image) PCG(CGImageRelease)(image);
    if (s) CFRelease(s);
    if (cf) CFRelease(cf);
    return px;
#else
    (void)data; (void)len; (void)w; (void)h;
    return NULL;
#endif
}
/* the samples of an image stream, unpacked: one byte per component, not yet decoded */
static uint16_t *samples(const uint8_t *d, size_t len, size_t w, size_t h, int n, int bpc) {
    uint16_t *s = malloc(w * h * (size_t)n * sizeof *s);
    size_t row = (w * (size_t)n * (size_t)bpc + 7) / 8;
    for (size_t y = 0; s && y < h; y++)
        for (size_t x = 0; x < w * (size_t)n; x++)
            s[y * w * (size_t)n + x] = (uint16_t)(y * row < len ? bits_at(d + y * row, len - y * row, x * (size_t)bpc, bpc) : 0);
    return s;
}
/* a soft mask or stencil mask as 8 bit coverage, sampled onto a w x h grid */
static uint8_t *mask_of(struct CGPDFStream *s, size_t w, size_t h, bool stencil) {
    double mw = 0, mh = 0, bpc = 8;
    pdf_number(either(&s->dict, "Width", "W"), &mw); pdf_number(either(&s->dict, "Height", "H"), &mh);
    if (!stencil) pdf_number(either(&s->dict, "BitsPerComponent", "BPC"), &bpc); else bpc = 1;
    if (!(mw >= 1 && mw < 32768 && mh >= 1 && mh < 32768) || (bpc != 1 && bpc != 2 && bpc != 4 && bpc != 8 && bpc != 16)) return NULL;
    size_t len;
    int fmt;
    uint8_t *d = pdf_stream_data(s, &len, &fmt);
    if (!d || fmt) { free(d); return NULL; }
    uint16_t *v = samples(d, len, (size_t)mw, (size_t)mh, 1, (int)bpc);
    free(d);
    struct CGPDFArray *dec = pdf_dict_array(&s->dict, "Decode");
    double d0 = pdf_array_num(dec, 0, 0), d1 = pdf_array_num(dec, 1, 1), max = (double)((1u << (int)bpc) - 1);
    uint8_t *m = v ? malloc(w * h) : NULL;
    for (size_t y = 0; m && y < h; y++) for (size_t x = 0; x < w; x++) {
        double a = d0 + v[(size_t)((double)y * mh / (double)h) * (size_t)mw + (size_t)((double)x * mw / (double)w)] / max * (d1 - d0);
        if (stencil) a = a < 0.5 ? 1 : 0; /* a sample decoding to 0 paints */
        m[y * w + x] = (uint8_t)(clampd(a, 0, 1) * 255 + 0.5);
    }
    free(v);
    return m;
}
static void free_px(void *info, const void *data, size_t size) { (void)info; (void)size; free((void *)data); }
static void image(struct draw *d, struct CGPDFStream *s, struct CGPDFDictionary *res, const struct pstate *g) {
    double w = 0, h = 0, bpc = 8;
    pdf_number(either(&s->dict, "Width", "W"), &w); pdf_number(either(&s->dict, "Height", "H"), &h);
    pdfobj *im = either(&s->dict, "ImageMask", "IM");
    bool stencil = im && im->type == PDF_BOOL && im->u.b;
    if (stencil) bpc = 1; else pdf_number(either(&s->dict, "BitsPerComponent", "BPC"), &bpc);
    if (!(w >= 1 && w < 32768 && h >= 1 && h < 32768 && w * h < 1 << 26)) return;
    size_t W = (size_t)w, H = (size_t)h;
    uint8_t *px = NULL;
    if (stencil) {
        uint8_t *m = mask_of(s, W, H, true);
        if (!m) return;
        double rgb[3] = {0, 0, 0};
        if (g->fcs && g->fcs->kind != K_PATTERN) pcs_rgb(g->fcs, g->fc, rgb);
        px = malloc(W * H * 4);
        for (size_t i = 0; px && i < W * H; i++) {
            double a = m[i] / 255.0 * g->fa;
            for (int k = 0; k < 3; k++) px[i * 4 + (size_t)k] = (uint8_t)(rgb[k] * a * 255 + 0.5);
            px[i * 4 + 3] = (uint8_t)(a * 255 + 0.5);
        }
        free(m);
    } else {
        size_t len;
        int fmt;
        uint8_t *data = pdf_stream_data(s, &len, &fmt);
        if (!data) return;
        if (fmt) px = jpeg_rgb(data, len, W, H);
        else {
            pdfobj *cso = either(&s->dict, "ColorSpace", "CS");
            struct pcs *cs = pcs_parse(&d->arena, cso, res, 0);
            if (cs && cs->kind != K_PATTERN && (bpc == 1 || bpc == 2 || bpc == 4 || bpc == 8 || bpc == 16)) {
                uint16_t *v = samples(data, len, W, H, cs->n, (int)bpc);
                struct CGPDFArray *dec = either(&s->dict, "Decode", "D") && either(&s->dict, "Decode", "D")->type == PDF_ARRAY ? &either(&s->dict, "Decode", "D")->u.arr : NULL;
                struct CGPDFArray *key = pdf_dict_array(&s->dict, "Mask"); /* colour key */
                double max = (double)((1u << (int)bpc) - 1);
                px = v ? malloc(W * H * 4) : NULL;
                for (size_t i = 0; px && i < W * H; i++) {
                    double c[FN_MAX], rgb[3];
                    bool keyed = key != NULL;
                    for (int k = 0; k < cs->n; k++) {
                        uint16_t raw = v[i * (size_t)cs->n + (size_t)k];
                        if (key && (raw < pdf_array_num(key, 2 * (size_t)k, 0) || raw > pdf_array_num(key, 2 * (size_t)k + 1, -1))) keyed = false;
                        double lo = 0, hi = cs->kind == K_INDEXED ? max : 1;
                        if (cs->kind == K_LAB) { lo = k ? cs->range[2 * k - 2] : 0; hi = k ? cs->range[2 * k - 1] : 100; }
                        lo = pdf_array_num(dec, 2 * (size_t)k, lo); hi = pdf_array_num(dec, 2 * (size_t)k + 1, hi);
                        c[k] = lo + raw / max * (hi - lo);
                    }
                    pcs_rgb(cs, c, rgb);
                    for (int k = 0; k < 3; k++) px[i * 4 + (size_t)k] = keyed ? 0 : (uint8_t)(rgb[k] * 255 + 0.5);
                    px[i * 4 + 3] = keyed ? 0 : 255;
                }
                free(v);
            }
        }
        free(data);
        if (!px) return;
        struct CGPDFStream *sm = pdf_dict_stream(&s->dict, "SMask"), *em = pdf_dict_stream(&s->dict, "Mask");
        uint8_t *m = sm ? mask_of(sm, W, H, false) : em ? mask_of(em, W, H, true) : NULL;
        for (size_t i = 0; i < W * H; i++) {
            double a = (m ? m[i] / 255.0 : 1) * g->fa;
            if (a >= 1) continue;
            for (int k = 0; k < 4; k++) px[i * 4 + (size_t)k] = (uint8_t)(px[i * 4 + (size_t)k] * a + 0.5);
        }
        free(m);
    }
    if (!px) return;
    pcg_provider_ref p = PCG(CGDataProviderCreateWithData)(NULL, px, W * H * 4, free_px);
    if (!p) { free(px); return; }
    pcg_colorspace_ref rgb = PCG(CGColorSpaceCreateDeviceRGB)();
    pdfobj *ip = either(&s->dict, "Interpolate", "I");
    pcg_image_ref img = PCG(CGImageCreate)(W, H, 8, 32, W * 4, rgb, 1 /* premultiplied last */, p, NULL, ip && ip->type == PDF_BOOL && ip->u.b, 0);
    if (img) PCG(CGContextDrawImage)(d->c, (pcg_rect){{0, 0}, {1, 1}}, img);
    PCG(CGImageRelease)(img); PCG(CGColorSpaceRelease)(rgb); PCG(CGDataProviderRelease)(p);
}
static void xobject(struct draw *d, const char *name, struct CGPDFDictionary *res, struct pstate g) {
    struct CGPDFStream *s = pdf_dict_stream(pdf_dict_dict(res, "XObject"), name);
    if (!s) return;
    const char *sub = pdf_dict_name(&s->dict, "Subtype");
    if (sub && !strcmp(sub, "Image")) image(d, s, res, &g);
    else if (sub && !strcmp(sub, "Form") && d->depth < 12) {
        pcg_affine m;
        pcg_rect box;
        PCG(CGContextSaveGState)(d->c);
        if (matrix_of(pdf_dict_array(&s->dict, "Matrix"), &m)) PCG(CGContextConcatCTM)(d->c, m);
        if (rect_of(pdf_dict_array(&s->dict, "BBox"), &box)) PCG(CGContextClipToRect)(d->c, box);
        struct CGPDFDictionary *r = pdf_dict_dict(&s->dict, "Resources");
        pcg_affine keep = d->base;
        d->base = PCG(CGContextGetCTM)(d->c); d->depth++;
        run(d, &s, 1, r ? r : res, g);
        d->depth--; d->base = keep;
        PCG(CGContextRestoreGState)(d->c);
    }
}

/* ---- the operators ---- */
static void ext_gstate(struct draw *d, struct CGPDFDictionary *e, struct pstate *g) {
    double v;
    if (pdf_number(pdf_dict_get(e, "ca"), &v)) g->fa = v;
    if (pdf_number(pdf_dict_get(e, "CA"), &v)) g->sa = v;
    if (pdf_number(pdf_dict_get(e, "LW"), &v)) PCG(CGContextSetLineWidth)(d->c, v);
    if (pdf_number(pdf_dict_get(e, "LC"), &v)) PCG(CGContextSetLineCap)(d->c, (int)v);
    if (pdf_number(pdf_dict_get(e, "LJ"), &v)) PCG(CGContextSetLineJoin)(d->c, (int)v);
    if (pdf_number(pdf_dict_get(e, "ML"), &v)) PCG(CGContextSetMiterLimit)(d->c, v);
    pdfobj *bm = pdf_dict_get(e, "BM");
    if (bm && bm->type == PDF_ARRAY) bm = pdf_array_get(&bm->u.arr, 0);
    if (bm && bm->type == PDF_NAME) {
        static const char *const modes[] = {"Normal", "Multiply", "Screen", "Overlay", "Darken", "Lighten", "ColorDodge", "ColorBurn",
                                            "SoftLight", "HardLight", "Difference", "Exclusion", "Hue", "Saturation", "Color", "Luminosity"};
        for (int i = 0; i < 16; i++) if (!strcmp(bm->u.name, modes[i])) PCG(CGContextSetBlendMode)(d->c, i);
    }
}
/* paint the current path.  fill: 0 none, 1 non-zero, 2 even-odd; clip the same for a pending W */
static void finish(struct draw *d, const struct pstate *g, struct CGPDFDictionary *res, int fill, bool stroke, int clip) {
    pcg_context_ref c = d->c;
    pcg_path_ref path = PCG(CGContextCopyPath)(c);
    bool fp = fill && g->fcs && g->fcs->kind == K_PATTERN, sp = stroke && g->scs && g->scs->kind == K_PATTERN;
    PCG(CGContextBeginPath)(c);
    if (path && fill && !fp) {
        set_color(d, g, false);
        PCG(CGContextAddPath)(c, path);
        if (fill == 2) PCG(CGContextEOFillPath)(c); else PCG(CGContextFillPath)(c);
    }
    if (path && fp) {
        PCG(CGContextSaveGState)(c);
        PCG(CGContextAddPath)(c, path);
        if (fill == 2) PCG(CGContextEOClip)(c); else PCG(CGContextClip)(c);
        pattern(d, g, false, res);
        PCG(CGContextRestoreGState)(c);
    }
    if (path && stroke && !sp) { set_color(d, g, true); PCG(CGContextAddPath)(c, path); PCG(CGContextStrokePath)(c); }
    if (path && sp) {
        PCG(CGContextSaveGState)(c);
        PCG(CGContextAddPath)(c, path);
        PCG(CGContextReplacePathWithStrokedPath)(c);
        PCG(CGContextClip)(c);
        pattern(d, g, true, res);
        PCG(CGContextRestoreGState)(c);
    }
    if (path && clip) { PCG(CGContextAddPath)(c, path); if (clip == 2) PCG(CGContextEOClip)(c); else PCG(CGContextClip)(c); }
    PCG(CGPathRelease)(path);
}
static double num(struct pdfops *o, int back) {
    double v = 0;
    if (o->n > back) pdf_number(o->stack[o->n - 1 - back], &v);
    return v;
}
static const char *name_top(struct pdfops *o) { return o->n && o->stack[o->n - 1]->type == PDF_NAME ? o->stack[o->n - 1]->u.name : NULL; }
/* components given to sc/scn, g, rg, k */
static void comps(struct pdfops *o, double *c) {
    int n = o->n, i0 = 0;
    if (n && o->stack[n - 1]->type == PDF_NAME) n--;
    if (n > FN_MAX) i0 = n - FN_MAX;
    for (int i = i0; i < n; i++) { double v = 0; pdf_number(o->stack[i], &v); c[i - i0] = v; }
}
static void set_space(struct pstate *g, bool stroke, struct pcs *cs) {
    double *c = stroke ? g->sc : g->fc;
    memset(c, 0, sizeof g->fc);
    if (cs && cs->kind == K_CMYK) c[3] = 1;
    if (cs && cs->kind == K_TINT) for (int i = 0; i < cs->n; i++) c[i] = 1;
    if (stroke) { g->scs = cs; g->spat = NULL; } else { g->fcs = cs; g->fpat = NULL; }
}

/* a string of the page, in the colours of its state */
static void show(struct draw *d, const struct pstate *g, pcg_affine *tm, const pdfobj *s) {
    set_color(d, g, false); set_color(d, g, true);
    pdf_text_show(d->c, &g->text, tm, s->u.str.bytes, s->u.str.len);
}

static void run(struct draw *d, struct CGPDFStream *const *streams, size_t n, struct CGPDFDictionary *res, struct pstate g) {
    struct pdfops o;
    pdf_ops_open(&o, d->doc, streams, n);
    pcg_context_ref c = d->c;
    struct pstate *saved = NULL;
    size_t depth = 0, cap = 0;
    int clip = 0;
    pcg_affine tm = {1, 0, 0, 1, 0, 0}, line = tm; /* the text and line matrices */
    char op[16];
    long budget = 2000000;
    while (budget-- > 0 && pdf_ops_next(&o, op, sizeof op)) {
#define IS(s) (!strcmp(op, s))
        if (IS("q")) {
            if (depth == cap) {
                size_t nc = cap ? cap * 2 : 8;
                struct pstate *m = nc <= 4096 ? realloc(saved, nc * sizeof *m) : NULL;
                if (!m) break;
                saved = m; cap = nc;
            }
            saved[depth++] = g;
            PCG(CGContextSaveGState)(c);
        } else if (IS("Q")) { if (depth) { g = saved[--depth]; PCG(CGContextRestoreGState)(c); } }
        else if (IS("cm")) PCG(CGContextConcatCTM)(c, (pcg_affine){num(&o, 5), num(&o, 4), num(&o, 3), num(&o, 2), num(&o, 1), num(&o, 0)});
        else if (IS("w")) PCG(CGContextSetLineWidth)(c, num(&o, 0));
        else if (IS("J")) PCG(CGContextSetLineCap)(c, (int)num(&o, 0));
        else if (IS("j")) PCG(CGContextSetLineJoin)(c, (int)num(&o, 0));
        else if (IS("M")) PCG(CGContextSetMiterLimit)(c, num(&o, 0));
        else if (IS("i")) PCG(CGContextSetFlatness)(c, num(&o, 0));
        else if (IS("d")) {
            if (o.n >= 2 && o.stack[o.n - 2]->type == PDF_ARRAY) {
                struct CGPDFArray *a = &o.stack[o.n - 2]->u.arr;
                pcg_float l[16];
                size_t k = a->n < 16 ? a->n : 16;
                for (size_t i = 0; i < k; i++) l[i] = pdf_array_num(a, i, 0);
                PCG(CGContextSetLineDash)(c, num(&o, 0), k ? l : NULL, k);
            }
        } else if (IS("gs")) ext_gstate(d, pdf_dict_dict(pdf_dict_dict(res, "ExtGState"), name_top(&o)), &g);
        else if (IS("m")) PCG(CGContextMoveToPoint)(c, num(&o, 1), num(&o, 0));
        else if (IS("l")) PCG(CGContextAddLineToPoint)(c, num(&o, 1), num(&o, 0));
        else if (IS("c")) PCG(CGContextAddCurveToPoint)(c, num(&o, 5), num(&o, 4), num(&o, 3), num(&o, 2), num(&o, 1), num(&o, 0));
        else if (IS("v")) { pcg_point p = PCG(CGContextGetPathCurrentPoint)(c); PCG(CGContextAddCurveToPoint)(c, p.x, p.y, num(&o, 3), num(&o, 2), num(&o, 1), num(&o, 0)); }
        else if (IS("y")) PCG(CGContextAddCurveToPoint)(c, num(&o, 3), num(&o, 2), num(&o, 1), num(&o, 0), num(&o, 1), num(&o, 0));
        else if (IS("h")) PCG(CGContextClosePath)(c);
        else if (IS("re")) PCG(CGContextAddRect)(c, (pcg_rect){{num(&o, 3), num(&o, 2)}, {num(&o, 1), num(&o, 0)}});
        else if (IS("W")) clip = 1;
        else if (IS("W*")) clip = 2;
        else if (IS("n") || IS("S") || IS("s") || IS("f") || IS("F") || IS("f*") || IS("B") || IS("B*") || IS("b") || IS("b*")) {
            if (IS("s") || IS("b") || IS("b*")) PCG(CGContextClosePath)(c);
            int fill = IS("f") || IS("F") || IS("B") || IS("b") ? 1 : IS("f*") || IS("B*") || IS("b*") ? 2 : 0;
            bool stroke = IS("S") || IS("s") || IS("B") || IS("B*") || IS("b") || IS("b*");
            finish(d, &g, res, fill, stroke, clip);
            clip = 0;
        } else if (IS("g") || IS("G")) { set_space(&g, op[0] == 'G', pcs_new(&d->arena, K_GRAY, 1)); comps(&o, op[0] == 'G' ? g.sc : g.fc); }
        else if (IS("rg") || IS("RG")) { set_space(&g, op[0] == 'R', pcs_new(&d->arena, K_RGB, 3)); comps(&o, op[0] == 'R' ? g.sc : g.fc); }
        else if (IS("k") || IS("K")) { set_space(&g, op[0] == 'K', pcs_new(&d->arena, K_CMYK, 4)); comps(&o, op[0] == 'K' ? g.sc : g.fc); }
        else if (IS("cs") || IS("CS")) { if (o.n) set_space(&g, op[0] == 'C', pcs_parse(&d->arena, o.stack[o.n - 1], res, 0)); }
        else if (IS("sc") || IS("scn")) { comps(&o, g.fc); if (name_top(&o)) g.fpat = (char *)name_top(&o); }
        else if (IS("SC") || IS("SCN")) { comps(&o, g.sc); if (name_top(&o)) g.spat = (char *)name_top(&o); }
        else if (IS("sh")) { const char *s = name_top(&o); if (s) shading(d, pdf_dict_get(pdf_dict_dict(res, "Shading"), s), res, g.fa); }
        else if (IS("Do")) { const char *s = name_top(&o); if (s) xobject(d, s, res, g); }
        else if (IS("EI")) { if (o.n) image(d, &o.stack[o.n - 1]->u.stm, res, &g); }
        else if (IS("BT")) tm = line = (pcg_affine){1, 0, 0, 1, 0, 0};
        else if (IS("Tf")) {
            const char *s = o.n >= 2 && o.stack[o.n - 2]->type == PDF_NAME ? o.stack[o.n - 2]->u.name : NULL;
            g.text.font = s ? pdf_font_get(&d->fonts, pdf_dict_dict(pdf_dict_dict(res, "Font"), s)) : NULL;
            g.text.size = num(&o, 0);
        } else if (IS("Tc")) g.text.tc = num(&o, 0);
        else if (IS("Tw")) g.text.tw = num(&o, 0);
        else if (IS("Tz")) g.text.th = num(&o, 0) / 100;
        else if (IS("TL")) g.text.tl = num(&o, 0);
        else if (IS("Ts")) g.text.ts = num(&o, 0);
        else if (IS("Tr")) g.text.mode = (int)num(&o, 0);
        else if (IS("Tm")) tm = line = (pcg_affine){num(&o, 5), num(&o, 4), num(&o, 3), num(&o, 2), num(&o, 1), num(&o, 0)};
        else if (IS("Td") || IS("TD") || IS("T*") || IS("'") || IS("\"")) {
            double x = 0, y = -g.text.tl;
            if (IS("Td") || IS("TD")) { x = num(&o, 1); y = num(&o, 0); }
            if (IS("TD")) g.text.tl = -y;
            if (IS("\"")) { g.text.tw = num(&o, 2); g.text.tc = num(&o, 1); }
            line.tx += x * line.a + y * line.c; line.ty += x * line.b + y * line.d;
            tm = line;
            if ((IS("'") || IS("\"")) && o.n && o.stack[o.n - 1]->type == PDF_STRING) show(d, &g, &tm, o.stack[o.n - 1]);
        } else if (IS("Tj")) { if (o.n && o.stack[o.n - 1]->type == PDF_STRING) show(d, &g, &tm, o.stack[o.n - 1]); }
        else if (IS("TJ") && o.n && o.stack[o.n - 1]->type == PDF_ARRAY) {
            struct CGPDFArray *a = &o.stack[o.n - 1]->u.arr;
            for (size_t i = 0; i < a->n; i++) {
                pdfobj *e = a->v[i];
                double v;
                if (e->type == PDF_STRING) show(d, &g, &tm, e);
                else if (pdf_number(e, &v)) { double x = -v / 1000 * g.text.size * g.text.th; tm.tx += x * tm.a; tm.ty += x * tm.b; }
            }
        }
#undef IS
    }
    while (depth--) PCG(CGContextRestoreGState)(c);
    free(saved);
    PCG(CGContextBeginPath)(c);
    pdf_ops_close(&o);
}

PCG_EXPORT void PCG(CGContextDrawPDFPage)(pcg_context_ref c, struct CGPDFPage *page) {
    PCG_CALL();
    if (!c || !page) return;
    struct draw d = {c, page->doc, {0}, 0, NULL, {1, 0, 0, 1, 0, 0}};
    struct pstate g = {0};
    g.fcs = g.scs = pcs_new(&d.arena, K_GRAY, 1);
    g.fa = g.sa = 1;
    g.text.th = 1;
    size_t n;
    struct CGPDFStream **s = pdf_page_contents(page, &n);
    pdfobj *r = pdf_page_attr(page, "Resources");
    PCG(CGContextSaveGState)(c);
    PCG(CGContextBeginPath)(c);
    set_color(&d, &g, false); set_color(&d, &g, true);
    PCG(CGContextSetLineWidth)(c, 1); PCG(CGContextSetLineCap)(c, 0); PCG(CGContextSetLineJoin)(c, 0);
    PCG(CGContextSetMiterLimit)(c, 10); PCG(CGContextSetLineDash)(c, 0, NULL, 0);
    d.base = PCG(CGContextGetCTM)(c);
    if (s) run(&d, s, n, r && r->type == PDF_DICT ? &r->u.dict : NULL, g);
    PCG(CGContextRestoreGState)(c);
    free(s);
    pdf_font_free(d.fonts);
    pdf_arena_free(&d.arena);
}
/* deprecated: the box of the page is scaled into the rectangle */
PCG_EXPORT void PCG(CGContextDrawPDFDocument)(pcg_context_ref c, pcg_rect rect, struct CGPDFDocument *doc, int number) {
    PCG_CALL();
    struct CGPDFPage *p = PCG(CGPDFDocumentGetPage)(doc, (size_t)number);
    if (!c || !p) return;
    pcg_rect b = PCG(CGPDFPageGetBoxRect)(p, 0);
    if (!(b.size.width > 0 && b.size.height > 0)) return;
    PCG(CGContextSaveGState)(c);
    PCG(CGContextTranslateCTM)(c, rect.origin.x, rect.origin.y);
    PCG(CGContextScaleCTM)(c, rect.size.width / b.size.width, rect.size.height / b.size.height);
    PCG(CGContextTranslateCTM)(c, -b.origin.x, -b.origin.y);
    PCG(CGContextDrawPDFPage)(c, p);
    PCG(CGContextRestoreGState)(c);
}
