/* CGBitmapContext: rectangle fills, clip rectangles, CTM, gstate stack.
 * BSD-2-Clause.  Slice only: see README "Coverage". Objects are CF objects when built with PCG_USE_CF. */
#include "pcg_obj.h"
#include "pcg_cs.h"
#include "pcg_path.h"

static void ctx_init(void);
enum { CS_RGB = 1, CS_GRAY = 2 };

struct gstate {
    pcg_affine ctm;
    pcg_float fill[4]; /* r g b a, or gray in [0] */
    pcg_float alpha;
    pcg_rect clip;    /* device space, pixels, y down */
    int blend;
    bool isgray; pcg_float gray; /* fill colour was set in the gray space */
    struct gstate *next;
};
struct pcg_context {
    PCG_OBJ_HEAD
    void *data; bool own;
    size_t w, h, bpr, bpp;
    int model;                 /* CS_* of the destination */
    int off_a, off_r, off_g, off_b; /* byte offsets; -1 = none */
    bool premul;
    struct gstate *gs;
    pcg_path_ref path; /* current path, in device space */
};

PCG_EXPORT pcg_context_ref PCG(CGBitmapContextCreate)(void *data, size_t width, size_t height, size_t bpc, size_t bpr,
                                                       pcg_colorspace_ref cs, pcg_bitmap_info info) {
    PCG_CALL();
    if (!cs || bpc != 8 || width == 0 || height == 0) return NULL;
    unsigned alpha = info & 0x1F, order = info & 0x7000;
    ctx_init();
    struct pcg_context *c = pcg_obj_new(PCG_CLS_CONTEXT, sizeof *c);
    if (!c) return NULL;
    c->w = width; c->h = height; c->model = cs->model == PCG_CS_GRAY ? CS_GRAY : CS_RGB;
    c->off_a = c->off_r = c->off_g = c->off_b = -1;
    if (c->model == CS_RGB) {
        /* alpha: 1 premul last, 2 premul first, 5 skip last, 6 skip first; 3/4 (non-premul) unsupported by Apple for RGB */
        bool first;
        if (alpha == 1 || alpha == 5) first = false;
        else if (alpha == 2 || alpha == 6) first = true;
        else { pcg_obj_release(c); return NULL; }
        bool little = (order == 0x2000);
        if (order != 0 && order != 0x2000 && order != 0x4000) { pcg_obj_release(c); return NULL; }
        c->bpp = 4;
        c->premul = (alpha == 1 || alpha == 2);
        /* byte offsets in memory of the components of the 32-bit word */
        int w_a, w_r, w_g, w_b; /* position in word, 0 = most significant */
        if (first) { w_a = 0; w_r = 1; w_g = 2; w_b = 3; } else { w_r = 0; w_g = 1; w_b = 2; w_a = 3; }
        if (little) { w_a = 3 - w_a; w_r = 3 - w_r; w_g = 3 - w_g; w_b = 3 - w_b; }
        c->off_a = w_a; c->off_r = w_r; c->off_g = w_g; c->off_b = w_b;
    } else {
        if (alpha != 0 || (order != 0)) { pcg_obj_release(c); return NULL; }
        c->bpp = 1; c->off_g = 0;
    }
    c->bpr = bpr ? bpr : (width * c->bpp + 31) & ~(size_t)31; /* measured: 24 -> 32, gray 4 -> 32; more widths in the test */
    if (c->bpr < width * c->bpp) { pcg_obj_release(c); return NULL; }
    if (data) { c->data = data; }
    else { c->data = calloc(height, c->bpr); c->own = true; if (!c->data) { pcg_obj_release(c); return NULL; } }
    struct gstate *g = calloc(1, sizeof *g);
    g->ctm = (pcg_affine){1, 0, 0, -1, 0, (pcg_float)height}; /* base: user space y up -> device rows y down */
    g->fill[3] = 1; g->alpha = 1;
    g->clip = (pcg_rect){{0, 0}, {(pcg_float)width, (pcg_float)height}};
    c->gs = g;
    return c;
}
PCG_EXPORT pcg_context_ref PCG(CGContextRetain)(pcg_context_ref c) { PCG_CALL(); return pcg_obj_retain(c); }
PCG_EXPORT void PCG(CGContextRelease)(pcg_context_ref c) { PCG_CALL(); pcg_obj_release(c); }
PCG_EXPORT unsigned long PCG(CGContextGetTypeID)(void) { PCG_CALL(); ctx_init(); return pcg_obj_typeid(PCG_CLS_CONTEXT); }
PCG_EXPORT void *PCG(CGBitmapContextGetData)(pcg_context_ref c) { PCG_CALL(); return c->data; }
PCG_EXPORT size_t PCG(CGBitmapContextGetWidth)(pcg_context_ref c) { PCG_CALL(); return c->w; }
PCG_EXPORT size_t PCG(CGBitmapContextGetHeight)(pcg_context_ref c) { PCG_CALL(); return c->h; }
PCG_EXPORT size_t PCG(CGBitmapContextGetBytesPerRow)(pcg_context_ref c) { PCG_CALL(); return c->bpr; }
PCG_EXPORT size_t PCG(CGBitmapContextGetBitsPerComponent)(pcg_context_ref c) { PCG_CALL(); (void)c; return 8; }
PCG_EXPORT size_t PCG(CGBitmapContextGetBitsPerPixel)(pcg_context_ref c) { PCG_CALL(); return c->bpp * 8; }

/* ---- graphics state ---- */
PCG_EXPORT void PCG(CGContextSaveGState)(pcg_context_ref c) {
    PCG_CALL();
    struct gstate *g = malloc(sizeof *g); *g = *c->gs; g->next = c->gs; c->gs = g;
}
PCG_EXPORT void PCG(CGContextRestoreGState)(pcg_context_ref c) {
    PCG_CALL();
    if (!c->gs->next) return;
    struct gstate *g = c->gs; c->gs = g->next; free(g);
}
PCG_EXPORT void PCG(CGContextConcatCTM)(pcg_context_ref c, pcg_affine t) { PCG_CALL(); c->gs->ctm = PCG(CGAffineTransformConcat)(t, c->gs->ctm); }
PCG_EXPORT void PCG(CGContextTranslateCTM)(pcg_context_ref c, pcg_float tx, pcg_float ty) { PCG_CALL(); c->gs->ctm = PCG(CGAffineTransformTranslate)(c->gs->ctm, tx, ty); }
PCG_EXPORT void PCG(CGContextScaleCTM)(pcg_context_ref c, pcg_float sx, pcg_float sy) { PCG_CALL(); c->gs->ctm = PCG(CGAffineTransformScale)(c->gs->ctm, sx, sy); }
PCG_EXPORT void PCG(CGContextRotateCTM)(pcg_context_ref c, pcg_float a) { PCG_CALL(); c->gs->ctm = PCG(CGAffineTransformRotate)(c->gs->ctm, a); }
/* CGContextGetCTM is the user->default-user-space matrix: Apple's base matrix is flipped in a bitmap context,
 * but GetCTM reports it relative to the device with y up, i.e. without our row flip. */
PCG_EXPORT pcg_affine PCG(CGContextGetCTM)(pcg_context_ref c) {
    PCG_CALL();
    pcg_affine flip = {1, 0, 0, -1, 0, (pcg_float)c->h};
    return PCG(CGAffineTransformConcat)(c->gs->ctm, PCG(CGAffineTransformInvert)(flip));
}
PCG_EXPORT void PCG(CGContextSetAlpha)(pcg_context_ref c, pcg_float a) { PCG_CALL(); c->gs->alpha = a < 0 ? 0 : a > 1 ? 1 : a; }
PCG_EXPORT void PCG(CGContextSetBlendMode)(pcg_context_ref c, int m) { PCG_CALL(); c->gs->blend = m; }
static void ctx_fin(void *o) {
    struct pcg_context *c = o;
    while (c->gs) { struct gstate *n = c->gs->next; free(c->gs); c->gs = n; }
    if (c->path) pcg_obj_release(c->path);
    if (c->own) free(c->data);
}
static void ctx_init(void) { pcg_obj_class(PCG_CLS_CONTEXT, "CGContext", ctx_fin, NULL); }
static pcg_float clamp01(pcg_float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
PCG_EXPORT void PCG(CGContextSetRGBFillColor)(pcg_context_ref c, pcg_float r, pcg_float g, pcg_float b, pcg_float a) {
    PCG_CALL(); pcg_float *f = c->gs->fill; f[0] = clamp01(r); f[1] = clamp01(g); f[2] = clamp01(b); f[3] = clamp01(a); c->gs->isgray = false;
}
PCG_EXPORT void PCG(CGContextSetGrayFillColor)(pcg_context_ref c, pcg_float g, pcg_float a) {
    PCG_CALL(); pcg_float *f = c->gs->fill; f[0] = f[1] = f[2] = clamp01(g); f[3] = clamp01(a); c->gs->isgray = true; c->gs->gray = clamp01(g);
}
PCG_EXPORT void PCG(CGContextClipToRect)(pcg_context_ref c, pcg_rect r) {
    PCG_CALL();
    pcg_affine t = c->gs->ctm;
    if (t.b != 0 || t.c != 0) return; /* rotated clips: not in the slice */
    pcg_rect d = PCG(CGRectApplyAffineTransform)(r, t);
    c->gs->clip = PCG(CGRectIntersection)(c->gs->clip, d);
    if (PCG(CGRectIsNull)(c->gs->clip)) c->gs->clip = (pcg_rect){{0, 0}, {0, 0}};
}

/* Edge coverage, measured on a macOS runner (480 pixels of fractional rects and 256 boxes, 0 differences):
 * rectangle edges are rounded to 1/256 pixel, the coverage of a pixel is the product of an x part and a y part,
 * each truncated to 8 bits (floor(255 * overlap)), the product is floor(cx * cy / 255). */
static pcg_float q256(pcg_float v) { return floor(v * 256 + 0.5) / 256; }
static pcg_rect quant(pcg_rect d) {
    pcg_float x0 = q256(d.origin.x), y0 = q256(d.origin.y), x1 = q256(d.origin.x + d.size.width), y1 = q256(d.origin.y + d.size.height);
    return (pcg_rect){{x0, y0}, {x1 - x0, y1 - y0}};
}
static pcg_float coverf(pcg_rect d, long px, long py) {
    pcg_float x0 = fmax(d.origin.x, (pcg_float)px), x1 = fmin(d.origin.x + d.size.width, (pcg_float)px + 1);
    pcg_float y0 = fmax(d.origin.y, (pcg_float)py), y1 = fmin(d.origin.y + d.size.height, (pcg_float)py + 1);
    return x1 <= x0 || y1 <= y0 ? 0 : (x1 - x0) * (y1 - y0);
}
static unsigned cover8(pcg_rect d, long px, long py) {
    pcg_float x0 = fmax(d.origin.x, (pcg_float)px), x1 = fmin(d.origin.x + d.size.width, (pcg_float)px + 1);
    pcg_float y0 = fmax(d.origin.y, (pcg_float)py), y1 = fmin(d.origin.y + d.size.height, (pcg_float)py + 1);
    if (x1 <= x0 || y1 <= y0) return 0;
    unsigned cx = (unsigned)((x1 - x0) * 255.0 + 1e-9), cy = (unsigned)((y1 - y0) * 255.0 + 1e-9);
    return cx * cy / 255;
}
/* Apple's 8-bit pipeline, measured on a macOS runner (test sweep, 572 of 572 pixels equal):
 *   source alpha byte  sa = round(A * 255), A in float
 *   premultiplied byte sc = round(c * A * 255) with c and A as float (single precision)
 *   result = sc + round(d * (255 - sa) / 255)   (rounding: (x + 127) / 255)
 * Edge coverage is an 8-bit value cov8 = floor(area * 255) that scales A (approximate for fractional edges). */
static unsigned rnd32(float v) { return (unsigned)(v + 0.5f); }
static unsigned div255(unsigned t) { return (t + 127) / 255; }

/* DeviceRGB to DeviceGray: luminance of the D50 sRGB matrix row (0.2225, 0.7169, 0.0606) in linear light with the sRGB
 * curve both ways.  Fits 12 of 12 measured colours exactly (test grayconv). */
static double srgb_dec(double v) { return v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4); }
static double srgb_enc(double v) { return v <= 0.0031308 ? v * 12.92 : 1.055 * pow(v, 1 / 2.4) - 0.055; }
static float to_gray(const pcg_float *rgb) {
    double y = 0.2225045 * srgb_dec(rgb[0]) + 0.7168786 * srgb_dec(rgb[1]) + 0.0606169 * srgb_dec(rgb[2]);
    return (float)srgb_enc(y);
}

struct src { float A, col[3]; unsigned fa, fr, fg, fb; int blend; };
static struct src make_src(struct pcg_context *c, bool clear) {
    struct gstate *g = c->gs;
    struct src s;
    s.A = clear ? 0.0f : (float)g->fill[3] * (float)g->alpha;
    s.col[0] = (float)g->fill[0]; s.col[1] = (float)g->fill[1]; s.col[2] = (float)g->fill[2];
    if (c->model == CS_GRAY) s.col[0] = g->isgray ? (float)g->gray : to_gray(g->fill); /* RGB to gray */
    /* full-coverage source bytes (premultiplied) */
    s.fa = rnd32(s.A * 255.0f); s.fr = rnd32((s.col[0] * s.A) * 255.0f); s.fg = rnd32((s.col[1] * s.A) * 255.0f); s.fb = rnd32((s.col[2] * s.A) * 255.0f);
    s.blend = g->blend;
    return s;
}
/* composite one pixel: cov8 = 8-bit coverage, cv = exact coverage (gray path) */
static void blend_px(struct pcg_context *c, uint8_t *p, const struct src *s, unsigned cov8, pcg_float cv) {
    /* partial coverage (measured): alpha = round(A * cov8), colour = floor(c * alpha) */
    unsigned sa = cov8 == 255 ? s->fa : rnd32(s->A * (float)cov8);
    unsigned sr = cov8 == 255 ? s->fr : (unsigned)(s->col[0] * (float)sa), sg = cov8 == 255 ? s->fg : (unsigned)(s->col[1] * (float)sa), sb = cov8 == 255 ? s->fb : (unsigned)(s->col[2] * (float)sa);
    unsigned keep = s->blend == 17 ? 255 - cov8 : 255 - sa; /* weight of the destination */
    unsigned o;
    if (c->model == CS_GRAY) {
        /* gray scales by the exact coverage with rounding (RGB truncates): measured */
        sr = cov8 == 255 ? s->fr : rnd32((float)(s->fr * cv));
        keep = 255 - (s->blend == 17 ? cov8 : cov8 == 255 ? s->fa : rnd32((float)(s->fa * cv)));
        o = sr + div255(p[0] * keep); p[0] = o > 255 ? 255 : o;
        return;
    }
    o = sr + div255(p[c->off_r] * keep); p[c->off_r] = o > 255 ? 255 : o;
    o = sg + div255(p[c->off_g] * keep); p[c->off_g] = o > 255 ? 255 : o;
    o = sb + div255(p[c->off_b] * keep); p[c->off_b] = o > 255 ? 255 : o;
    o = sa + div255(p[c->off_a] * keep); p[c->off_a] = o > 255 ? 255 : o;
}
static void paint(struct pcg_context *c, pcg_rect d, bool clear) {
    struct gstate *g = c->gs;
    d = quant(d);
    long x0 = (long)floor(fmax(d.origin.x, 0)), y0 = (long)floor(fmax(d.origin.y, 0));
    long x1 = (long)ceil(fmin(d.origin.x + d.size.width, (pcg_float)c->w)), y1 = (long)ceil(fmin(d.origin.y + d.size.height, (pcg_float)c->h));
    struct src s = make_src(c, clear);
    for (long y = y0; y < y1; y++) {
        uint8_t *row = (uint8_t *)c->data + (size_t)y * c->bpr;
        for (long x = x0; x < x1; x++) {
            unsigned cov8 = cover8(d, x, y), cc = cover8(g->clip, x, y);
            if (cc != 255) cov8 = cov8 * cc / 255;
            if (cov8 == 0) continue;
            blend_px(c, row + (size_t)x * c->bpp, &s, cov8, coverf(d, x, y) * coverf(g->clip, x, y));
        }
    }
}
static void fill_path(struct pcg_context *c, bool evenodd);
PCG_EXPORT void PCG(CGContextFillRect)(pcg_context_ref c, pcg_rect r) {
    PCG_CALL();
    pcg_affine t = c->gs->ctm;
    if (t.b != 0 || t.c != 0) { /* rotated: through the path rasteriser */
        pcg_path_ref keep = c->path; c->path = NULL;
        PCG(CGContextAddRect)(c, r); fill_path(c, false);
        pcg_obj_release(c->path); c->path = keep;
        return;
    }
    paint(c, PCG(CGRectApplyAffineTransform)(r, t), false);
}
PCG_EXPORT void PCG(CGContextClearRect)(pcg_context_ref c, pcg_rect r) {
    PCG_CALL();
    pcg_affine t = c->gs->ctm;
    if (t.b != 0 || t.c != 0) return;
    int save = c->gs->blend; c->gs->blend = 17;
    paint(c, PCG(CGRectApplyAffineTransform)(r, t), true);
    c->gs->blend = save;
}

PCG_EXPORT void PCG(CGContextSetFillColorWithColor)(pcg_context_ref c, pcg_color_ref col) {
    PCG_CALL();
    struct pcg_color *k = (struct pcg_color *)col;
    if (!k) return;
    pcg_float *f = c->gs->fill;
    if (k->cs->model == PCG_CS_GRAY) { f[0] = f[1] = f[2] = clamp01(k->comp[0]); f[3] = clamp01(k->comp[1]); c->gs->isgray = true; c->gs->gray = f[0]; }
    else { f[0] = clamp01(k->comp[0]); f[1] = clamp01(k->comp[1]); f[2] = clamp01(k->comp[2]); f[3] = clamp01(k->comp[3]); c->gs->isgray = false; }
}

/* ---- paths in the context and the fill rasteriser ---- */
static pcg_path_ref cur_path(struct pcg_context *c) { if (!c->path) c->path = PCG(CGPathCreateMutable)(); return c->path; }
PCG_EXPORT void PCG(CGContextBeginPath)(pcg_context_ref c) { PCG_CALL(); if (c->path) { pcg_obj_release(c->path); c->path = NULL; } }
PCG_EXPORT void PCG(CGContextMoveToPoint)(pcg_context_ref c, pcg_float x, pcg_float y) { PCG_CALL(); PCG(CGPathMoveToPoint)(cur_path(c), &c->gs->ctm, x, y); }
PCG_EXPORT void PCG(CGContextAddLineToPoint)(pcg_context_ref c, pcg_float x, pcg_float y) { PCG_CALL(); PCG(CGPathAddLineToPoint)(cur_path(c), &c->gs->ctm, x, y); }
PCG_EXPORT void PCG(CGContextAddQuadCurveToPoint)(pcg_context_ref c, pcg_float cx, pcg_float cy, pcg_float x, pcg_float y) { PCG_CALL(); PCG(CGPathAddQuadCurveToPoint)(cur_path(c), &c->gs->ctm, cx, cy, x, y); }
PCG_EXPORT void PCG(CGContextAddCurveToPoint)(pcg_context_ref c, pcg_float c1x, pcg_float c1y, pcg_float c2x, pcg_float c2y, pcg_float x, pcg_float y) { PCG_CALL(); PCG(CGPathAddCurveToPoint)(cur_path(c), &c->gs->ctm, c1x, c1y, c2x, c2y, x, y); }
PCG_EXPORT void PCG(CGContextClosePath)(pcg_context_ref c) { PCG_CALL(); PCG(CGPathCloseSubpath)(cur_path(c)); }
PCG_EXPORT void PCG(CGContextAddRect)(pcg_context_ref c, pcg_rect r) { PCG_CALL(); PCG(CGPathAddRect)(cur_path(c), &c->gs->ctm, r); }
PCG_EXPORT void PCG(CGContextAddEllipseInRect)(pcg_context_ref c, pcg_rect r) { PCG_CALL(); PCG(CGPathAddEllipseInRect)(cur_path(c), &c->gs->ctm, r); }
PCG_EXPORT void PCG(CGContextAddPath)(pcg_context_ref c, pcg_path_ref p) { PCG_CALL(); PCG(CGPathAddPath)(cur_path(c), &c->gs->ctm, p); }
PCG_EXPORT void PCG(CGContextAddArc)(pcg_context_ref c, pcg_float x, pcg_float y, pcg_float r, pcg_float a0, pcg_float a1, int cw) { PCG_CALL(); PCG(CGPathAddArc)(cur_path(c), &c->gs->ctm, x, y, r, a0, a1, cw != 0); }

/* exact-area accumulation (signed area per cell, summed along the row), edges rounded to 1/256 pixel */
static void acc_line(double *a, int w, int h, int stride, double x0, double y0, double x1, double y1) {
    if (y0 == y1) return;
    double dir = 1;
    if (y0 > y1) { double t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; dir = -1; }
    double dxdy = (x1 - x0) / (y1 - y0), x = x0;
    if (y0 < 0) x -= y0 * dxdy;
    int ys = y0 < 0 ? 0 : (int)y0, ye = y1 > h ? h : (int)ceil(y1);
    for (int y = ys; y < ye; y++) {
        double ya = fmax(y, y0), yb = fmin(y + 1, y1), dy = yb - ya;
        double xn = x + dxdy * dy, d = dy * dir;
        double xa = x < xn ? x : xn, xb = x < xn ? xn : x;
        xa = xa < 0 ? 0 : xa > w ? w : xa; xb = xb < 0 ? 0 : xb > w ? w : xb;
        double xf = floor(xa); int xi0 = (int)xf, xi1 = (int)ceil(xb);
        double *row = a + (size_t)y * stride;
        if (xi1 <= xi0 + 1) {
            double xmf = 0.5 * (xa + xb) - xf;
            row[xi0] += (d - d * xmf); row[xi0 + 1] += (d * xmf);
        } else {
            double s = 1.0 / (xb - xa), x0f = xa - xf, a0 = 0.5 * s * (1 - x0f) * (1 - x0f);
            double x1f = xb - xi1 + 1, am = 0.5 * s * x1f * x1f;
            row[xi0] += (d * a0);
            if (xi1 == xi0 + 2) row[xi0 + 1] += (d * (1 - a0 - am));
            else {
                double a1 = s * (1.5 - x0f);
                row[xi0 + 1] += (d * (a1 - a0));
                for (int xi = xi0 + 2; xi < xi1 - 1; xi++) row[xi] += (d * s);
                double a2 = a1 + (xi1 - xi0 - 3) * s;
                row[xi1 - 1] += (d * (1 - a2 - am));
            }
            row[xi1] += (d * am);
        }
        x = xn;
        if (x < 0 && 0) x = 0;
    }
}
/* Curves: recursive halving until both control points are within `tol` of the chord (Apple's exact flatness test is
 * not known: the tolerance is fitted on the test shapes). */
#define PCG_FLAT_TOL 0.06 /* fitted: 0.06 reproduces Apple on 3 of 5 curved test shapes */
static double flat_tol(void) { return PCG_FLAT_TOL; }
static double chord_dist(pcg_point a, pcg_point b, pcg_point p) {
    double dx = b.x - a.x, dy = b.y - a.y, l = sqrt(dx * dx + dy * dy);
    if (l < 1e-12) return sqrt((p.x - a.x) * (p.x - a.x) + (p.y - a.y) * (p.y - a.y));
    return fabs((p.x - a.x) * dy - (p.y - a.y) * dx) / l;
}
static void flat_rec(double *a, int w, int h, int st, pcg_point p0, pcg_point c1, pcg_point c2, pcg_point p3, int depth) {
    if (depth >= 12 || (chord_dist(p0, p3, c1) <= flat_tol() && chord_dist(p0, p3, c2) <= flat_tol())) {
        pcg_point qa = {floor(p0.x * 256 + .5) / 256, floor(p0.y * 256 + .5) / 256}, qb = {floor(p3.x * 256 + .5) / 256, floor(p3.y * 256 + .5) / 256};
        acc_line(a, w, h, st, qa.x, qa.y, qb.x, qb.y);
        return;
    }
    pcg_point m01 = {(p0.x + c1.x) / 2, (p0.y + c1.y) / 2}, m12 = {(c1.x + c2.x) / 2, (c1.y + c2.y) / 2}, m23 = {(c2.x + p3.x) / 2, (c2.y + p3.y) / 2};
    pcg_point m012 = {(m01.x + m12.x) / 2, (m01.y + m12.y) / 2}, m123 = {(m12.x + m23.x) / 2, (m12.y + m23.y) / 2};
    pcg_point mid = {(m012.x + m123.x) / 2, (m012.y + m123.y) / 2};
    flat_rec(a, w, h, st, p0, m01, m012, mid, depth + 1);
    flat_rec(a, w, h, st, mid, m123, m23, p3, depth + 1);
}
static void flat_curve(double *a, int w, int h, int st, pcg_point p0, pcg_point c1, pcg_point c2, pcg_point p3, pcg_point *last) {
    flat_rec(a, w, h, st, p0, c1, c2, p3, 0);
    *last = p3;
}
static void fill_path(struct pcg_context *c, bool evenodd) {
    struct pcg_path *p = c->path;
    if (!p || !p->n) return;
    /* a lone axis-aligned rectangle takes the rectangle route (measured: coverage of the rectangle fill, not the polygon one) */
    if (p->n == 5 && p->type[0] == EL_MOVE && p->type[1] == EL_LINE && p->type[2] == EL_LINE && p->type[3] == EL_LINE && p->type[4] == EL_CLOSE) {
        pcg_point *q = p->pt;
        bool axis = (q[0].y == q[1].y && q[1].x == q[2].x && q[2].y == q[3].y && q[3].x == q[0].x) ||
                    (q[0].x == q[1].x && q[1].y == q[2].y && q[2].x == q[3].x && q[3].y == q[0].y);
        if (axis) {
            pcg_float x0 = fmin(fmin(q[0].x, q[1].x), fmin(q[2].x, q[3].x)), x1 = fmax(fmax(q[0].x, q[1].x), fmax(q[2].x, q[3].x));
            pcg_float y0 = fmin(fmin(q[0].y, q[1].y), fmin(q[2].y, q[3].y)), y1 = fmax(fmax(q[0].y, q[1].y), fmax(q[2].y, q[3].y));
            paint(c, (pcg_rect){{x0, y0}, {x1 - x0, y1 - y0}}, false);
            return;
        }
    }
    int w = (int)c->w, h = (int)c->h, stride = w + 2;
    double *acc = calloc((size_t)stride * (size_t)h, sizeof(double));
    if (!acc) return;
    pcg_point start = {0, 0}, cur = {0, 0};
    bool open = false;
    #define QV(pt) ((pcg_point){floor((pt).x * 256 + .5) / 256, floor((pt).y * 256 + .5) / 256})
    #define LINE(A, B) do { pcg_point qa_ = QV(A), qb_ = QV(B); acc_line(acc, w, h, stride, qa_.x, qa_.y, qb_.x, qb_.y); } while (0)
    for (int i = 0, k = 0; i < p->n; i++) {
        pcg_point *q = p->pt + k;
        switch (p->type[i]) {
        case EL_MOVE: if (open) LINE(cur, start); start = cur = q[0]; open = true; k += 1; break;
        case EL_LINE: LINE(cur, q[0]); cur = q[0]; k += 1; break;
        case EL_QUAD: {
            pcg_point c1 = {cur.x + 2.0 / 3 * (q[0].x - cur.x), cur.y + 2.0 / 3 * (q[0].y - cur.y)};
            pcg_point c2 = {q[1].x + 2.0 / 3 * (q[0].x - q[1].x), q[1].y + 2.0 / 3 * (q[0].y - q[1].y)};
            flat_curve(acc, w, h, stride, cur, c1, c2, q[1], &cur); k += 2; break; }
        case EL_CURVE: flat_curve(acc, w, h, stride, cur, q[0], q[1], q[2], &cur); k += 3; break;
        default: LINE(cur, start); cur = start; break;
        }
    }
    if (open) LINE(cur, start);
    struct gstate *g = c->gs;
    struct src s = make_src(c, false);
    for (int y = 0; y < h; y++) {
        double sum = 0;
        for (int x = 0; x < w; x++) {
            sum += acc[(size_t)y * stride + x];
            double v = fabs(sum);
            if (evenodd) { v = fmod(v, 2.0); if (v > 1) v = 2 - v; } else if (v > 1) v = 1;
            unsigned cov8 = (unsigned)(v * 256.0 + 1e-9); if (cov8 > 255) cov8 = 255;
            unsigned cc = cover8(g->clip, x, y);
            if (cc != 255) cov8 = cov8 * cc / 255;
            if (cov8 == 0) continue;
            blend_px(c, (uint8_t *)c->data + (size_t)y * c->bpr + (size_t)x * c->bpp, &s, cov8, v);
        }
    }
    free(acc);
}
PCG_EXPORT void PCG(CGContextFillPath)(pcg_context_ref c) { PCG_CALL(); fill_path(c, false); PCG(CGContextBeginPath)(c); }
PCG_EXPORT void PCG(CGContextEOFillPath)(pcg_context_ref c) { PCG_CALL(); fill_path(c, true); PCG(CGContextBeginPath)(c); }
PCG_EXPORT void PCG(CGContextFillEllipseInRect)(pcg_context_ref c, pcg_rect r) {
    PCG_CALL(); PCG(CGContextBeginPath)(c); PCG(CGContextAddEllipseInRect)(c, r); PCG(CGContextFillPath)(c);
}
