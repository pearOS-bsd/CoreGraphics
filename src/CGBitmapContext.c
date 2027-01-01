/* CGBitmapContext: rectangle fills, clip rectangles, CTM, gstate stack.
 * BSD-2-Clause.  Slice only: see README "Coverage". Objects are CF objects when built with PCG_USE_CF. */
#include "pcg_obj.h"
#include "pcg_cs.h"
#include "pcg_path.h"
#include "pcg_ctx.h"
#include "pcg_blend.h"

static void ctx_init(void);
struct pcg_context; static void clip_current(struct pcg_context *c, bool evenodd);
static void mask_unref(struct cmask *m) { if (m && --m->ref == 0) free(m); }

PCG_EXPORT pcg_context_ref PCG(CGBitmapContextCreate)(void *data, size_t width, size_t height, size_t bpc, size_t bpr,
                                                       pcg_colorspace_ref cs, pcg_bitmap_info info) {
    PCG_CALL();
    if (!cs || bpc != 8 || width == 0 || height == 0) return NULL;
    unsigned alpha = info & 0x1F, order = info & 0x7000;
    ctx_init();
    struct pcg_context *c = pcg_obj_new(PCG_CLS_CONTEXT, sizeof *c);
    if (!c) return NULL;
    c->cs = pcg_obj_retain(cs); c->info = info; c->bsx = c->bsy = 1;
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
        /* gray alone, or with premultiplied alpha after (1) or before (2) it */
        if (alpha > 2 || order != 0) { pcg_obj_release(c); return NULL; }
        c->bpp = alpha ? 2 : 1; c->premul = alpha != 0;
        c->off_g = alpha == 2; c->off_a = alpha == 0 ? -1 : alpha == 1;
    }
    c->bpr = bpr ? bpr : (width * c->bpp + 31) & ~(size_t)31; /* measured: 24 -> 32, gray 4 -> 32; more widths in the test */
    if (c->bpr < width * c->bpp) { pcg_obj_release(c); return NULL; }
    if (data) { c->data = data; }
    else { c->data = calloc(height, c->bpr); c->own = true; if (!c->data) { pcg_obj_release(c); return NULL; } }
    struct gstate *g = calloc(1, sizeof *g);
    g->ctm = (pcg_affine){1, 0, 0, -1, 0, (pcg_float)height}; /* base: user space y up -> device rows y down */
    g->fill[3] = 1; g->alpha = 1; g->stroke[3] = 1; g->lw = 1; g->miter = 10;
    g->clip = (pcg_rect){{0, 0}, {(pcg_float)width, (pcg_float)height}}; g->box = g->clip;
    c->gs = g;
    return c;
}
PCG_EXPORT pcg_context_ref PCG(CGContextRetain)(pcg_context_ref c) { PCG_CALL(); return pcg_obj_retain(c); }
PCG_EXPORT void PCG(CGContextRelease)(pcg_context_ref c) { PCG_CALL(); pcg_obj_release(c); }
PCG_EXPORT unsigned long PCG(CGContextGetTypeID)(void) { PCG_CALL(); ctx_init(); return pcg_obj_typeid(PCG_CLS_CONTEXT); }
PCG_EXPORT void *PCG(CGBitmapContextGetData)(pcg_context_ref c) { PCG_CALL(); if (!c) return 0; return c->data; }
PCG_EXPORT size_t PCG(CGBitmapContextGetWidth)(pcg_context_ref c) { PCG_CALL(); if (!c) return 0; return c->w; }
PCG_EXPORT size_t PCG(CGBitmapContextGetHeight)(pcg_context_ref c) { PCG_CALL(); if (!c) return 0; return c->h; }
PCG_EXPORT size_t PCG(CGBitmapContextGetBytesPerRow)(pcg_context_ref c) { PCG_CALL(); if (!c) return 0; return c->bpr; }
PCG_EXPORT size_t PCG(CGBitmapContextGetBitsPerComponent)(pcg_context_ref c) { PCG_CALL(); if (!c) return 0; (void)c; return 8; }
PCG_EXPORT size_t PCG(CGBitmapContextGetBitsPerPixel)(pcg_context_ref c) { PCG_CALL(); if (!c) return 0; return c->bpp * 8; }

/* ---- graphics state ---- */
PCG_EXPORT void PCG(CGContextSaveGState)(pcg_context_ref c) {
    PCG_CALL();
    struct gstate *g = malloc(sizeof *g); *g = *c->gs; g->next = c->gs; c->gs = g;
    if (g->mask) g->mask->ref++;
    pcg_obj_retain(g->fpat); pcg_obj_retain(g->spat); pcg_obj_retain(g->fcs); pcg_obj_retain(g->scs); pcg_obj_retain(g->font);
    if (c->pdf) pdfw_save(c);
}
PCG_EXPORT void PCG(CGContextRestoreGState)(pcg_context_ref c) {
    PCG_CALL();
    if (!c->gs->next) return;
    if (c->pdf) pdfw_restore(c);
    struct gstate *g = c->gs; c->gs = g->next; mask_unref(g->mask); pcg_pattern_release_state(g); free(g);
}
PCG_EXPORT void PCG(CGContextConcatCTM)(pcg_context_ref c, pcg_affine t) { PCG_CALL(); c->gs->ctm = PCG(CGAffineTransformConcat)(t, c->gs->ctm); }
PCG_EXPORT void PCG(CGContextTranslateCTM)(pcg_context_ref c, pcg_float tx, pcg_float ty) { PCG_CALL(); c->gs->ctm = PCG(CGAffineTransformTranslate)(c->gs->ctm, tx, ty); }
PCG_EXPORT void PCG(CGContextScaleCTM)(pcg_context_ref c, pcg_float sx, pcg_float sy) { PCG_CALL(); c->gs->ctm = PCG(CGAffineTransformScale)(c->gs->ctm, sx, sy); }
PCG_EXPORT void PCG(CGContextRotateCTM)(pcg_context_ref c, pcg_float a) { PCG_CALL(); c->gs->ctm = PCG(CGAffineTransformRotate)(c->gs->ctm, a); }
/* CGContextGetCTM is the user->default-user-space matrix: Apple's base matrix is flipped in a bitmap context,
 * but GetCTM reports it relative to the device with y up, i.e. without our row flip. */
PCG_EXPORT pcg_affine PCG(CGContextGetCTM)(pcg_context_ref c) {
    PCG_CALL();
    if (c->pdf) return c->gs->ctm;
    pcg_affine flip = {c->bsx, 0, 0, -c->bsy, 0, (pcg_float)c->h};
    return PCG(CGAffineTransformConcat)(c->gs->ctm, PCG(CGAffineTransformInvert)(flip));
}
PCG_EXPORT void PCG(CGContextSetAlpha)(pcg_context_ref c, pcg_float a) { PCG_CALL(); c->gs->alpha = a < 0 ? 0 : a > 1 ? 1 : a; }
PCG_EXPORT void PCG(CGContextSetInterpolationQuality)(pcg_context_ref c, int q) { PCG_CALL(); c->gs->iq = q; }
PCG_EXPORT int PCG(CGContextGetInterpolationQuality)(pcg_context_ref c) { PCG_CALL(); if (!c) return 0; return c->gs->iq; }
PCG_EXPORT void PCG(CGContextSetBlendMode)(pcg_context_ref c, int m) { PCG_CALL(); if (c && m >= 0 && m <= 27) c->gs->blend = m; }
struct tlayer { struct tlayer *next; void *below; };
static void ctx_fin(void *o) {
    struct pcg_context *c = o;
    if (c->pdf) pdfw_free(c); /* writes the file out if the context was not closed */
    while (c->gs) { struct gstate *n = c->gs->next; mask_unref(c->gs->mask); pcg_pattern_release_state(c->gs); free(c->gs); c->gs = n; }
    if (c->path) pcg_obj_release(c->path);
    pcg_obj_release(c->cs);
    while (c->tl) { struct tlayer *t = c->tl; c->tl = t->next; free(c->data); c->data = t->below; free(t); }
    if (c->data_release) c->data_release(c->data_info, c->data);
    else if (c->own) free(c->data);
}
static void ctx_init(void) { pcg_obj_class(PCG_CLS_CONTEXT, "CGContext", ctx_fin, NULL); }
void pcg_ctx_class(void) { ctx_init(); }
static pcg_float clamp01(pcg_float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
void pcg_pattern_release_state(struct gstate *g) { pcg_obj_release(g->fpat); pcg_obj_release(g->spat); pcg_obj_release(g->fcs); pcg_obj_release(g->scs); pcg_obj_release(g->font); g->font = NULL; g->fpat = g->spat = NULL; g->fcs = g->scs = NULL; }
static void unpattern(struct gstate *g, bool stroke) {
    pcg_pattern_ref *p = stroke ? &g->spat : &g->fpat;
    pcg_obj_release(*p); *p = NULL;
}
PCG_EXPORT void PCG(CGContextSetRGBFillColor)(pcg_context_ref c, pcg_float r, pcg_float g, pcg_float b, pcg_float a) {
    PCG_CALL(); if (c->gs->stencil) return; unpattern(c->gs, false); pcg_obj_release(c->gs->fcs); c->gs->fcs = NULL;
    pcg_float *f = c->gs->fill; f[0] = clamp01(r); f[1] = clamp01(g); f[2] = clamp01(b); f[3] = clamp01(a); c->gs->isgray = false; c->gs->fsp = 2;
}
PCG_EXPORT void PCG(CGContextSetGrayFillColor)(pcg_context_ref c, pcg_float g, pcg_float a) {
    PCG_CALL(); if (c->gs->stencil) return; unpattern(c->gs, false); pcg_obj_release(c->gs->fcs); c->gs->fcs = NULL;
    pcg_float *f = c->gs->fill; f[0] = f[1] = f[2] = clamp01(g); f[3] = clamp01(a); c->gs->isgray = true; c->gs->gray = clamp01(g); c->gs->fsp = 1;
}
PCG_EXPORT void PCG(CGContextClipToRect)(pcg_context_ref c, pcg_rect r) {
    PCG_CALL();
    pcg_affine t = c->gs->ctm;
    if (c->pdf || t.b != 0 || t.c != 0) { /* rotated: through the path clip */
        pcg_path_ref keep = c->path; c->path = NULL;
        PCG(CGContextAddRect)(c, r); clip_current(c, false);
        pcg_obj_release(c->path); c->path = keep;
        return;
    }
    pcg_rect d = PCG(CGRectApplyAffineTransform)(r, t);
    c->gs->box = PCG(CGRectIntersection)(c->gs->box, d);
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
static unsigned clipcov(struct pcg_context *c, long x, long y) {
    unsigned cc = cover8(c->gs->clip, x, y);
    if (cc && c->gs->mask) cc = cc * c->gs->mask->m[(size_t)y * c->w + (size_t)x] / 255;
    return cc;
}
static pcg_float clipf(struct pcg_context *c, long x, long y) {
    pcg_float f = coverf(c->gs->clip, x, y);
    if (f > 0 && c->gs->mask) f *= c->gs->mask->m[(size_t)y * c->w + (size_t)x] / 255.0;
    return f;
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
static struct src make_src(struct pcg_context *c, bool clear, bool stroke) {
    struct gstate *g = c->gs;
    struct src s;
    const pcg_float *f = stroke ? g->stroke : g->fill;
    bool isg = stroke ? g->sisgray : g->isgray; pcg_float gv = stroke ? g->sgray : g->gray;
    s.A = clear ? 0.0f : (float)f[3] * (float)g->alpha;
    s.col[0] = (float)f[0]; s.col[1] = (float)f[1]; s.col[2] = (float)f[2];
    if (c->model == CS_GRAY) s.col[0] = isg ? (float)gv : to_gray(f); /* RGB to gray */
    /* full-coverage source bytes (premultiplied) */
    s.fa = rnd32(s.A * 255.0f); s.fr = rnd32((s.col[0] * s.A) * 255.0f); s.fg = rnd32((s.col[1] * s.A) * 255.0f); s.fb = rnd32((s.col[2] * s.A) * 255.0f);
    s.blend = g->blend;
    return s;
}
/* any mode but Normal and Copy */
static void composite_px(struct pcg_context *c, uint8_t *p, int mode, unsigned r, unsigned g, unsigned b, unsigned a, unsigned cov) {
    if (c->model == CS_GRAY) {
        unsigned d[2] = {p[c->off_g], c->off_a >= 0 ? p[c->off_a] : 255}, s[2] = {r, a};
        pcg_composite_gray(mode, c->off_a >= 0, d, s, cov, c->gs->shadow);
        p[c->off_g] = (uint8_t)d[0];
        if (c->off_a >= 0) p[c->off_a] = (uint8_t)d[1];
        return;
    }
    unsigned d[4] = {p[c->off_r], p[c->off_g], p[c->off_b], p[c->off_a]}, s[4] = {r, g, b, a};
    if (!c->premul) d[3] = 255;
    pcg_composite(mode, 3, d, s, cov);
    p[c->off_r] = (uint8_t)d[0]; p[c->off_g] = (uint8_t)d[1]; p[c->off_b] = (uint8_t)d[2]; p[c->off_a] = (uint8_t)d[3];
}
/* composite one pixel: cov8 = 8-bit coverage, cv = exact coverage (gray path) */
static void blend_px(struct pcg_context *c, uint8_t *p, const struct src *s, unsigned cov8, pcg_float cv) {
    if (s->blend != 0 && s->blend != 17) {
        composite_px(c, p, s->blend, s->fr, s->fg, s->fb, s->fa, cov8);
        return;
    }
    const bool gray = c->model == CS_GRAY;
    if (gray) { composite_px(c, p, s->blend, s->fr, s->fr, s->fr, s->fa, cov8); return; }
    const int off[4] = {gray ? c->off_g : c->off_r, gray ? c->off_a : c->off_g, c->off_b, c->off_a}, n = gray ? (c->off_a >= 0 ? 2 : 1) : 4;
    const unsigned src[4] = {s->fr, gray ? s->fa : s->fg, s->fb, s->fa};
    /* with a shadow set Apple draws shadow and object through coverage masks, also where they cover a pixel fully */
    if (cov8 == 255 && !c->gs->shadow) {
        unsigned keep = s->blend == 17 ? 0 : 255 - s->fa;
        for (int i = 0; i < n; i++) { unsigned o = src[i] + div255(p[off[i]] * keep); p[off[i]] = o > 255 ? 255 : o; }
        return;
    }
    /* Normal and Copy with partial coverage, as CGSColorMaskCopyARGB8888 and argb32_mark_constcolormask of macOS 26.7.2
     * do it: each product keeps its own high byte, opaque black rounds down once more */
    unsigned weight = s->blend == 17 ? 255 - cov8 : 255 - ((s->fa * cov8 + ((s->fa * cov8) >> 8) + 1) >> 8);
    unsigned bias = s->fa == 255 && !(s->fr | s->fg | s->fb) ? 1 : 2;
    for (int i = 0; i < n; i++) {
        unsigned a = src[i] * cov8, b = p[off[i]] * weight;
        /* the alpha of the opaque black case is the coverage itself, not its product with 255 */
        unsigned high = bias == 1 && off[i] == c->off_a ? cov8 : a >> 8;
        unsigned o = (a + high + b + (b >> 8) + bias) >> 8;
        p[off[i]] = o > 255 ? 255 : o;
    }
}
static bool no_aa(const struct pcg_context *c) { return c->gs->noaa || c->gs->noaa_allowed; }
static void paint_raw(struct pcg_context *c, pcg_rect d, bool clear, bool stroke) {
    d = quant(d);
    long x0 = (long)floor(fmax(d.origin.x, 0)), y0 = (long)floor(fmax(d.origin.y, 0));
    long x1 = (long)ceil(fmin(d.origin.x + d.size.width, (pcg_float)c->w)), y1 = (long)ceil(fmin(d.origin.y + d.size.height, (pcg_float)c->h));
    struct src s = make_src(c, clear, stroke);
    for (long y = y0; y < y1; y++) {
        uint8_t *row = (uint8_t *)c->data + (size_t)y * c->bpr;
        for (long x = x0; x < x1; x++) {
            unsigned cov8 = cover8(d, x, y), cc = clipcov(c, x, y);
            /* a stroked rectangle and a list of rectangles are paths to Apple: coverage in 256ths, not in 255ths */
            if (c->as_path) { unsigned v = (unsigned)(coverf(d, x, y) * 256.0 + 1e-9); cov8 = v > 255 ? 255 : v; }
            if (cc != 255) cov8 = cov8 * cc / 255;
            double cv = coverf(d, x, y) * clipf(c, x, y);
            if (no_aa(c)) { cov8 = cov8 ? 255 : 0; cv = cov8 ? 1 : 0; } /* without anti-aliasing every touched pixel is painted */
            if (cov8 == 0) continue;
            blend_px(c, row + (size_t)x * c->bpp, &s, cov8, cv);
        }
    }
}
/* ---- shadows ----
 * Measured on macOS 26.7.2 (research probes of 2026-12-29):
 *   the offset and the blur are in base space (the CTM does not scale them); the offset is rounded to whole pixels;
 *   the blur is a separable Gaussian of radius r = ceil(blur) (none below 0.5), sigma = r / 2, sampled and normalised,
 *   computed with full precision and rounded once: cov8;
 *   source alpha sa = round(shadow alpha * object colour alpha * context alpha * 255), colour round(c * that * 255);
 *   shadow pixel = floor(cov8 * source / 255), composited under the object with the object's blend mode and the clip. */
struct shpass {
    void *data; size_t w, h, bpr, bpp; int model, off_a, off_r, off_g, off_b;
    int r; long ox, oy; float obja;
    pcg_point *keep; /* the path points before the shift */
};
static int shadow_radius(pcg_float blur) { return !(blur >= 0.5) ? 0 : blur > 1000 ? 1000 : (int)ceil(blur); }
/* paint the shadow of the alpha values a (one byte every `step`, `stride` per row, sw x sh): destination pixel (x, y)
 * takes the alpha around (x - ox, y - oy) */
static void shadow_composite(struct pcg_context *c, const uint8_t *a, size_t stride, size_t step, long sw, long sh, long ox, long oy, float obja, bool clear) {
    struct gstate *g = c->gs;
    int r = shadow_radius(g->sblur), n = 2 * r + 1;
    /* bounding box of what was drawn */
    long bx0 = sw, by0 = sh, bx1 = 0, by1 = 0;
    for (long y = 0; y < sh; y++)
        for (long x = 0; x < sw; x++)
            if (a[(size_t)y * stride + (size_t)x * step]) { if (x < bx0) bx0 = x; if (x >= bx1) bx1 = x + 1; if (y < by0) by0 = y; if (y >= by1) by1 = y + 1; }
    if (bx1 <= bx0) return;
    long x0 = bx0 + ox - r, x1 = bx1 + ox + r, y0 = by0 + oy - r, y1 = by1 + oy + r;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > (long)c->w) x1 = (long)c->w;
    if (y1 > (long)c->h) y1 = (long)c->h;
    if (x1 <= x0 || y1 <= y0) return;
    long dw = x1 - x0, rows = y1 - y0 + 2 * r;
    double *k = malloc((size_t)n * sizeof *k), *tmp = calloc((size_t)dw * (size_t)rows, sizeof *tmp), sum = 0;
    if (!k || !tmp) { free(k); free(tmp); return; }
    for (int i = -r; i <= r; i++) { k[i + r] = r ? exp(-(double)i * i / (2.0 * (r / 2.0) * (r / 2.0))) : 1; sum += k[i + r]; }
    for (int i = 0; i < n; i++) k[i] /= sum;
    for (long j = 0; j < rows; j++) { /* horizontal pass */
        long sy = y0 - r + j - oy;
        if (sy < by0 || sy >= by1) continue;
        const uint8_t *line = a + (size_t)sy * stride;
        for (long x = 0; x < dw; x++) {
            long sx = x0 + x - ox, lo = sx - r < bx0 ? bx0 : sx - r, hi = sx + r >= bx1 ? bx1 - 1 : sx + r;
            double v = 0;
            for (long i = lo; i <= hi; i++) v += line[(size_t)i * step] * k[i - sx + r];
            tmp[j * dw + x] = v;
        }
    }
    float A = (float)g->scolor[3] * obja;
    float col[3] = {(float)g->scolor[0], (float)g->scolor[1], (float)g->scolor[2]};
    if (c->model == CS_GRAY) col[0] = to_gray(g->scolor);
    if (clear) { A = 1; col[0] = col[1] = col[2] = 0; } /* measured: the shadow colour plays no part in ClearRect */
    unsigned SA = rnd32(A * 255.0f), SR = rnd32((col[0] * A) * 255.0f), SG = rnd32((col[1] * A) * 255.0f), SB = rnd32((col[2] * A) * 255.0f);
    struct src shc = {A, {col[0], col[1], col[2]}, SA, SR, SG, SB, g->blend};
    for (long y = y0; y < y1; y++) for (long x = x0; x < x1; x++) { /* vertical pass and composite */
        double v = 0;
        for (int i = 0; i < n; i++) v += tmp[(y - y0 + i) * dw + (x - x0)] * k[i];
        unsigned cov = (unsigned)(v + 0.5);
        unsigned cc = clipcov(c, x, y);
        if (!cov || !cc) continue;
        uint8_t *p = (uint8_t *)c->data + (size_t)y * c->bpr + (size_t)x * c->bpp;
        if (cc != 255) cov = cov * cc / 255;
        if (clear) { /* the shadow takes alpha away */
            unsigned keep = 255 - cov * SA / 255;
            if (c->model != CS_GRAY) { for (int q = 0; q < 4; q++) p[q] = (uint8_t)div255(p[q] * keep); } else p[0] = (uint8_t)div255(p[0] * keep);
            continue;
        }
        /* the blurred alpha is the coverage of the shadow colour, whatever the blend mode */
        if (cov) blend_px(c, p, &shc, cov, cov / 255.0);
    }
    free(k); free(tmp);
}
static void shadow_offset(const struct pcg_context *c, long *ox, long *oy) {
    *ox = (long)floor(c->gs->soff.width * c->bsx + 0.5);
    *oy = -(long)floor(c->gs->soff.height * c->bsy + 0.5);
}
static void shift_path(struct pcg_context *c, double dx, double dy) {
    for (int i = 0; c->path && i < c->path->npt; i++) { c->path->pt[i].x += dx; c->path->pt[i].y += dy; }
}
/* Redirect drawing into an empty RGBA picture, r pixels larger on each side and moved by the shadow offset, with the
 * object's colour alpha set aside (obja).  The caller draws once, then calls shadow_end. */
static bool shadow_begin(struct pcg_context *c, struct shpass *s, float obja) {
    struct gstate *g = c->gs;
    if (!g->shadow) return false;
    s->r = shadow_radius(g->sblur);
    shadow_offset(c, &s->ox, &s->oy);
    size_t w = c->w + 2 * (size_t)s->r, h = c->h + 2 * (size_t)s->r;
    void *fresh = calloc(h, w * 4);
    struct gstate *t = malloc(sizeof *t);
    s->keep = c->path && c->path->npt ? malloc((size_t)c->path->npt * sizeof *s->keep) : NULL;
    if (!fresh || !t || (c->path && c->path->npt && !s->keep)) { free(fresh); free(t); free(s->keep); return false; }
    s->data = c->data; s->w = c->w; s->h = c->h; s->bpr = c->bpr; s->bpp = c->bpp; s->model = c->model;
    s->off_a = c->off_a; s->off_r = c->off_r; s->off_g = c->off_g; s->off_b = c->off_b;
    s->obja = obja * (float)g->alpha;
    double mx = (double)(s->r + s->ox), my = (double)(s->r + s->oy);
    /* the picture holds what lands on the canvas after moving by the offset: pixel (X, Y) is canvas (X - r, Y - r) */
    *t = *g; t->next = g; t->mask = NULL; t->shadow = false; t->alpha = 1; t->fill[3] = 1; t->stroke[3] = 1; t->blend = 0;
    t->clip = (pcg_rect){{0, 0}, {(pcg_float)w, (pcg_float)h}}; t->box = t->clip;
    t->ctm.tx += mx; t->ctm.ty += my;
    if (s->keep) { memcpy(s->keep, c->path->pt, (size_t)c->path->npt * sizeof *s->keep); shift_path(c, mx, my); }
    c->gs = t; c->data = fresh; c->w = w; c->h = h; c->bpr = w * 4; c->bpp = 4; c->model = CS_RGB;
    c->off_r = 0; c->off_g = 1; c->off_b = 2; c->off_a = 3;
    return true;
}
static void shadow_end(struct pcg_context *c, struct shpass *s, bool clear) {
    struct gstate *t = c->gs;
    uint8_t *pic = c->data;
    long pw = (long)c->w, ph = (long)c->h;
    c->gs = t->next; free(t);
    c->data = s->data; c->w = s->w; c->h = s->h; c->bpr = s->bpr; c->bpp = s->bpp; c->model = s->model;
    c->off_a = s->off_a; c->off_r = s->off_r; c->off_g = s->off_g; c->off_b = s->off_b;
    if (s->keep) { memcpy(c->path->pt, s->keep, (size_t)c->path->npt * sizeof *s->keep); free(s->keep); }
    shadow_composite(c, pic + 3, (size_t)pw * 4, 4, pw, ph, -s->r, -s->r, s->obja, clear);
    free(pic);
}
static void paint(struct pcg_context *c, pcg_rect d, bool clear, bool stroke) {
    struct shpass s;
    if (shadow_begin(c, &s, clear ? 1 : (float)(stroke ? c->gs->stroke : c->gs->fill)[3])) {
        d.origin.x += (double)(s.r + s.ox); d.origin.y += (double)(s.r + s.oy);
        paint_raw(c, d, false, stroke);
        d.origin.x -= (double)(s.r + s.ox); d.origin.y -= (double)(s.r + s.oy);
        shadow_end(c, &s, clear);
    }
    paint_raw(c, d, clear, stroke);
}
static void fill_path(struct pcg_context *c, bool evenodd);
static double *path_acc(struct pcg_context *c);
PCG_EXPORT void PCG(CGContextFillRect)(pcg_context_ref c, pcg_rect r) {
    PCG_CALL();
    pcg_affine t = c->gs->ctm;
    if (c->pdf || c->gs->fpat || t.b != 0 || t.c != 0) { /* rotated: through the path rasteriser */
        pcg_path_ref keep = c->path; c->path = NULL;
        PCG(CGContextAddRect)(c, r); fill_path(c, false);
        pcg_obj_release(c->path); c->path = keep;
        return;
    }
    paint(c, PCG(CGRectApplyAffineTransform)(r, t), false, false);
}
PCG_EXPORT void PCG(CGContextClearRect)(pcg_context_ref c, pcg_rect r) {
    PCG_CALL();
    pcg_affine t = c->gs->ctm;
    if (c->pdf || t.b != 0 || t.c != 0) return;
    int save = c->gs->blend; c->gs->blend = 17;
    paint(c, PCG(CGRectApplyAffineTransform)(r, t), true, false);
    c->gs->blend = save;
}

/* a colour of a calibrated space is matched to the destination, which behaves as sRGB (measured) */
static const struct pcg_color *matched(const struct pcg_color *k, struct pcg_color *tmp) {
    if (!k || (k->cs->device && k->cs->model != PCG_CS_CMYK)) return k;
    tmp->cs = pcg_cs_named("kCGColorSpaceDeviceRGB");
    pcg_convert(k->cs, k->comp, tmp->cs, tmp->comp);
    return tmp;
}
/* the colour of a stencil is given in the pattern space's base space; a coloured pattern only takes its alpha */
static void set_pattern(struct pcg_context *c, pcg_colorspace_ref cs, pcg_pattern_ref p, const pcg_float *comps, bool stroke) {
    struct gstate *g = c->gs;
    pcg_pattern_ref *slot = stroke ? &g->spat : &g->fpat;
    pcg_obj_retain(p);
    pcg_obj_release(*slot);
    *slot = p;
    pcg_float out[4] = {0, 0, 0, 1}, *col = stroke ? g->spc : g->fpc;
    bool gray = false;
    pcg_colorspace_ref base = cs ? cs->under : NULL;
    if (base && comps) {
        pcg_float in[6] = {0};
        for (int i = 0; i <= base->ncomp && i < 6; i++) in[i] = comps[i];
        if (base->model == PCG_CS_GRAY) { out[0] = out[1] = out[2] = clamp01(in[0]); out[3] = clamp01(in[1]); gray = true; }
        else if (base->device && base->model == PCG_CS_RGB) for (int i = 0; i < 4; i++) out[i] = clamp01(in[i]);
        else pcg_convert(base, in, pcg_cs_named("kCGColorSpaceDeviceRGB"), out);
    } else if (comps) out[3] = clamp01(comps[0]);
    memcpy(col, out, sizeof out);
    if (stroke) { g->spgray = gray; g->stroke[3] = out[3]; } else { g->fpgray = gray; g->fill[3] = out[3]; }
}
PCG_EXPORT void PCG(CGContextSetFillPattern)(pcg_context_ref c, pcg_pattern_ref p, const pcg_float *comps) {
    PCG_CALL();
    if (c->gs->stencil || !p || !c->gs->fcs) return;
    set_pattern(c, c->gs->fcs, p, comps, false);
}
PCG_EXPORT void PCG(CGContextSetStrokePattern)(pcg_context_ref c, pcg_pattern_ref p, const pcg_float *comps) {
    PCG_CALL();
    if (c->gs->stencil || !p || !c->gs->scs) return;
    set_pattern(c, c->gs->scs, p, comps, true);
}
PCG_EXPORT void PCG(CGContextSetPatternPhase)(pcg_context_ref c, pcg_size phase) { PCG_CALL(); c->gs->phase = phase; }
PCG_EXPORT void PCG(CGContextSetFillColorWithColor)(pcg_context_ref c, pcg_color_ref col) {
    PCG_CALL();
    struct pcg_color *k = (struct pcg_color *)col;
    if (c->gs->stencil) return;
    if (k && k->pattern) { set_pattern(c, k->cs, k->pattern, k->comp, false); return; }
    if (k) unpattern(c->gs, false);
    struct pcg_color tmp;
    k = (struct pcg_color *)matched(k, &tmp);
    if (!k) return;
    pcg_float *f = c->gs->fill;
    if (k->cs->model == PCG_CS_GRAY) { f[0] = f[1] = f[2] = clamp01(k->comp[0]); f[3] = clamp01(k->comp[1]); c->gs->isgray = true; c->gs->gray = f[0]; c->gs->fsp = 1; }
    else { f[0] = clamp01(k->comp[0]); f[1] = clamp01(k->comp[1]); f[2] = clamp01(k->comp[2]); f[3] = clamp01(k->comp[3]); c->gs->isgray = false; c->gs->fsp = 2; }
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
static void composite_acc(struct pcg_context *c, const double *acc, bool evenodd, bool stroke) {
    int w = (int)c->w, h = (int)c->h, stride = w + 2;
    struct src s = make_src(c, false, stroke);
    for (int y = 0; y < h; y++) {
        double sum = 0;
        for (int x = 0; x < w; x++) {
            sum += acc[(size_t)y * stride + x];
            double v = fabs(sum);
            if (evenodd) { v = fmod(v, 2.0); if (v > 1) v = 2 - v; } else if (v > 1) v = 1;
            unsigned cov8 = (unsigned)(v * 256.0 + 1e-9); if (cov8 > 255) cov8 = 255;
            unsigned cc = clipcov(c, x, y);
            if (cc != 255) cov8 = cov8 * cc / 255;
            if (no_aa(c)) { cov8 = cov8 ? 255 : 0; v = cov8 ? 1 : 0; }
            if (cov8 == 0) continue;
            blend_px(c, (uint8_t *)c->data + (size_t)y * c->bpr + (size_t)x * c->bpp, &s, cov8, v);
        }
    }
}
static void fill_path_raw(struct pcg_context *c, bool evenodd) {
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
            paint_raw(c, (pcg_rect){{x0, y0}, {x1 - x0, y1 - y0}}, false, false);
            return;
        }
    }
    double *acc = path_acc(c);
    if (!acc) return;
    composite_acc(c, acc, evenodd, false);
    free(acc);
}
/* a translucent pattern is one group: overlapping cells do not add up (measured) */
static void pattern_paint(struct pcg_context *c, const struct pcg_pattern *p, const pcg_float *col, bool gray, pcg_float alpha) {
    c->gs->alpha *= alpha;
    bool group = c->gs->alpha < 1 && !c->pdf;
    if (group) PCG(CGContextBeginTransparencyLayer)(c, NULL);
    pcg_pattern_tile(c, p, col, gray);
    if (group) PCG(CGContextEndTransparencyLayer)(c);
}
static void fill_path(struct pcg_context *c, bool evenodd) {
    struct shpass s;
    if (c->gs->fpat) {
        if (!c->path || !c->path->n) return;
        const struct pcg_pattern *p = c->gs->fpat;
        pcg_float col[4]; memcpy(col, c->gs->fpc, sizeof col);
        bool gray = c->gs->fpgray;
        PCG(CGContextSaveGState)(c);
        clip_current(c, evenodd);
        pattern_paint(c, p, col, gray, c->gs->fill[3]);
        PCG(CGContextRestoreGState)(c);
        return;
    }
    if (c->pdf) { pdfw_paint(c, c->path, evenodd ? 2 : 1, false); return; }
    if (c->path && shadow_begin(c, &s, (float)c->gs->fill[3])) { fill_path_raw(c, evenodd); shadow_end(c, &s, false); }
    fill_path_raw(c, evenodd);
}
/* accumulation buffer of the current path (device space); NULL when empty */
static double *path_acc(struct pcg_context *c) {
    struct pcg_path *p = c->path;
    if (!p || !p->n) return NULL;
    int w = (int)c->w, h = (int)c->h, stride = w + 2;
    double *acc = calloc((size_t)stride * (size_t)h, sizeof(double));
    if (!acc) return NULL;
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
    return acc;
}
PCG_EXPORT void PCG(CGContextFillPath)(pcg_context_ref c) { PCG_CALL(); fill_path(c, false); PCG(CGContextBeginPath)(c); }
PCG_EXPORT void PCG(CGContextEOFillPath)(pcg_context_ref c) { PCG_CALL(); fill_path(c, true); PCG(CGContextBeginPath)(c); }
PCG_EXPORT void PCG(CGContextFillEllipseInRect)(pcg_context_ref c, pcg_rect r) {
    PCG_CALL(); PCG(CGContextBeginPath)(c); PCG(CGContextAddEllipseInRect)(c, r); PCG(CGContextFillPath)(c);
}

/* ---- stroking: the outline is built from pieces (one quad per segment, a wedge per join, a cap piece), each piece
 * oriented the same way and added to the accumulation buffer; uniform CTM scale only ---- */
static void piece(double *acc, int w, int h, int st, const pcg_point *v, int n) {
    double area = 0;
    for (int i = 0; i < n; i++) { const pcg_point *a = &v[i], *b = &v[(i + 1) % n]; area += a->x * b->y - b->x * a->y; }
    for (int i = 0; i < n; i++) {
        pcg_point a = v[area >= 0 ? i : n - 1 - i], b = v[area >= 0 ? (i + 1) % n : (n - 2 - i + n) % n];
        pcg_point qa = {floor(a.x * 256 + .5) / 256, floor(a.y * 256 + .5) / 256}, qb = {floor(b.x * 256 + .5) / 256, floor(b.y * 256 + .5) / 256};
        acc_line(acc, w, h, st, qa.x, qa.y, qb.x, qb.y);
    }
}
static void stroke_sub(struct pcg_context *cx, double *acc, int w, int h, int st, const pcg_point *v, int n, bool closed, double hw, int cap, int join, double miter) {
    /* drop repeated points */
    pcg_point *u = malloc(sizeof(pcg_point) * (size_t)(n + 1));
    int m = 0;
    for (int i = 0; i < n; i++) if (m == 0 || v[i].x != u[m - 1].x || v[i].y != u[m - 1].y) u[m++] = v[i];
    if (closed && m > 1 && u[0].x == u[m - 1].x && u[0].y == u[m - 1].y) m--;
    if (m == 1) { /* a point: only round and square caps draw */
        if (cap == 1) { pcg_point c8[16]; for (int k = 0; k < 16; k++) c8[k] = (pcg_point){u[0].x + hw * cos(k * M_PI / 8), u[0].y + hw * sin(k * M_PI / 8)}; piece(acc, w, h, st, c8, 16); }
        else if (cap == 2) { pcg_point q[4] = {{u[0].x - hw, u[0].y - hw}, {u[0].x + hw, u[0].y - hw}, {u[0].x + hw, u[0].y + hw}, {u[0].x - hw, u[0].y + hw}}; piece(acc, w, h, st, q, 4); }
        free(u); return;
    }
    if (!closed && m == 2 && cap != 1 && (u[0].x == u[1].x || u[0].y == u[1].y)) { /* a straight axis-aligned line is a rectangle: rectangle coverage (measured) */
        double x0 = fmin(u[0].x, u[1].x), x1 = fmax(u[0].x, u[1].x), y0 = fmin(u[0].y, u[1].y), y1 = fmax(u[0].y, u[1].y);
        if (u[0].y == u[1].y) { y0 -= hw; y1 += hw; if (cap == 2) { x0 -= hw; x1 += hw; } }
        else { x0 -= hw; x1 += hw; if (cap == 2) { y0 -= hw; y1 += hw; } }
        paint_raw(cx, (pcg_rect){{x0, y0}, {x1 - x0, y1 - y0}}, false, true);
        free(u); return;
    }
    int segs = closed ? m : m - 1;
    for (int i = 0; i < segs; i++) {
        pcg_point a = u[i], b = u[(i + 1) % m];
        double dx = b.x - a.x, dy = b.y - a.y, l = sqrt(dx * dx + dy * dy), nx = -dy / l * hw, ny = dx / l * hw, ex = dx / l * hw, ey = dy / l * hw;
        pcg_point a2 = a, b2 = b;
        if (!closed && cap == 2) { if (i == 0) { a2.x -= ex; a2.y -= ey; } if (i == segs - 1) { b2.x += ex; b2.y += ey; } }
        pcg_point q[4] = {{a2.x + nx, a2.y + ny}, {b2.x + nx, b2.y + ny}, {b2.x - nx, b2.y - ny}, {a2.x - nx, a2.y - ny}};
        piece(acc, w, h, st, q, 4);
        if (!closed && cap == 1) {
            if (i == 0) { pcg_point f[18]; for (int k = 0; k <= 16; k++) { double t = atan2(-dy, -dx) - M_PI / 2 + k * M_PI / 16; f[k] = (pcg_point){a.x + hw * cos(t), a.y + hw * sin(t)}; } piece(acc, w, h, st, f, 17); }
            if (i == segs - 1) { pcg_point f[18]; for (int k = 0; k <= 16; k++) { double t = atan2(dy, dx) - M_PI / 2 + k * M_PI / 16; f[k] = (pcg_point){b.x + hw * cos(t), b.y + hw * sin(t)}; } piece(acc, w, h, st, f, 17); }
        }
        /* join at b with the next segment */
        if (closed || i < segs - 1) {
            pcg_point c2 = u[(i + 2) % m];
            double dx2 = c2.x - b.x, dy2 = c2.y - b.y, l2 = sqrt(dx2 * dx2 + dy2 * dy2);
            if (l2 == 0) continue;
            double cross = dx * dy2 - dy * dx2, dot = dx * dx2 + dy * dy2;
            if (fabs(cross) < 1e-12 * l * l2 && dot > 0) continue; /* straight on */
            double sgn = cross > 0 ? -1 : 1; /* outer side */
            pcg_point p1 = {b.x + sgn * (-dy / l) * hw, b.y + sgn * (dx / l) * hw}, p2 = {b.x + sgn * (-dy2 / l2) * hw, b.y + sgn * (dx2 / l2) * hw};
            if (join == 1) { /* round: fan from p1 to p2 */
                double a1 = atan2(p1.y - b.y, p1.x - b.x), a2v = atan2(p2.y - b.y, p2.x - b.x), d = a2v - a1;
                while (d > M_PI) d -= 2 * M_PI;
                while (d < -M_PI) d += 2 * M_PI;
                pcg_point f[20]; int k = 0; f[k++] = b;
                for (int j = 0; j <= 16; j++) { double t = a1 + d * j / 16; f[k++] = (pcg_point){b.x + hw * cos(t), b.y + hw * sin(t)}; }
                piece(acc, w, h, st, f, k);
            } else {
                bool useMiter = false; pcg_point mp = {0, 0};
                if (join == 0) {
                    double cosang = -dot / (l * l2); /* angle between segments at the vertex */
                    double sinhalf = sqrt((1 - cosang) / 2);
                    if (sinhalf > 1e-12 && 1 / sinhalf <= miter) { /* miter length / width = 1 / sin(half the vertex angle) */
                        double mx = (p1.x - b.x) + (p2.x - b.x), my = (p1.y - b.y) + (p2.y - b.y), ml = sqrt(mx * mx + my * my);
                        if (ml > 1e-12) { double mlen = hw / sinhalf; mp = (pcg_point){b.x + mx / ml * mlen, b.y + my / ml * mlen}; useMiter = true; }
                    }
                }
                if (useMiter) { pcg_point f[4] = {b, p1, mp, p2}; piece(acc, w, h, st, f, 4); }
                else { pcg_point f[3] = {b, p1, p2}; piece(acc, w, h, st, f, 3); }
            }
        }
    }
    free(u);
}

/* dashes: the flattened sub-path is cut into pieces by walking along it; every piece that is "on" is stroked as an open path */
static void stroke_dashed(struct pcg_context *c, double *acc, int w, int h, int st, const pcg_point *v, int n, bool closed, double hw, int cap, int join, double miter, double scale) {
    struct gstate *g = c->gs;
    if (g->ndash == 0) { stroke_sub(c, acc, w, h, st, v, n, closed, hw, cap, join, miter); return; }
    if (hw * 2 <= 1.0) cap = 0; /* measured: dashes of a line 1 pixel wide or thinner show no cap, whatever the cap style */
    int cnt = g->ndash; double len[16], total = 0;
    for (int i = 0; i < cnt; i++) { len[i] = g->dash[i] * scale; total += len[i]; }
    if (!(total > 0)) { stroke_sub(c, acc, w, h, st, v, n, closed, hw, cap, join, miter); return; }
    double ph = fmod(g->dphase * scale, cnt % 2 ? 2 * total : total); if (ph < 0) ph += cnt % 2 ? 2 * total : total;
    int idx = 0; bool on = true;
    while (ph > 0) { if (ph >= len[idx % cnt]) { ph -= len[idx % cnt]; idx++; on = !on; } else break; }
    double remain = len[idx % cnt] - ph;
    pcg_point *piece = malloc(sizeof(pcg_point) * ((size_t)n * 2 + 8));
    int np = 0;
    int nseg = closed ? n : n - 1;
    if (on) piece[np++] = v[0];
    for (int i = 0; i < nseg; i++) {
        pcg_point a = v[i], b = v[(i + 1) % n];
        double sl = hypot(b.x - a.x, b.y - a.y), pos = 0;
        while (sl - pos > remain) {
            pos += remain;
            pcg_point m = {a.x + (b.x - a.x) * pos / sl, a.y + (b.y - a.y) * pos / sl};
            if (on) { piece[np++] = m; stroke_sub(c, acc, w, h, st, piece, np, false, hw, cap, join, miter); np = 0; }
            else { np = 0; piece[np++] = m; }
            on = !on; idx++; remain = len[idx % cnt];
            if (remain <= 0) remain = 1e-6; /* zero-length pieces: not measured yet */
        }
        remain -= sl - pos;
        if (on) piece[np++] = b;
    }
    if (on && np > 1) stroke_sub(c, acc, w, h, st, piece, np, false, hw, cap, join, miter);
    free(piece);
}
static void stroke_current_raw(struct pcg_context *c) {
    struct pcg_path *p = c->path;
    if (!p || !p->n) return;
    int w = (int)c->w, h = (int)c->h, stride = w + 2;
    double *acc = calloc((size_t)stride * (size_t)h, sizeof(double));
    if (!acc) return;
    struct gstate *g = c->gs;
    double scale = sqrt(fabs(g->ctm.a * g->ctm.d - g->ctm.b * g->ctm.c)), hw = g->lw * scale / 2;
    /* flatten into polylines in device space */
    pcg_point *buf = malloc(sizeof(pcg_point) * 100000);
    int nb = 0;
    pcg_point cur = {0, 0}, start = {0, 0};
    for (int i = 0, k = 0; i < p->n; i++) {
        pcg_point *q = p->pt + k;
        switch (p->type[i]) {
        case EL_MOVE:
            if (nb) stroke_dashed(c, acc, w, h, stride, buf, nb, false, hw, g->cap, g->join, g->miter, scale);
            nb = 0; buf[nb++] = q[0]; cur = start = q[0]; k += 1; break;
        case EL_LINE: buf[nb++] = q[0]; cur = q[0]; k += 1; break;
        case EL_QUAD: case EL_CURVE: {
            pcg_point c1, c2, e;
            if (p->type[i] == EL_QUAD) { c1 = (pcg_point){cur.x + 2.0 / 3 * (q[0].x - cur.x), cur.y + 2.0 / 3 * (q[0].y - cur.y)}; c2 = (pcg_point){q[1].x + 2.0 / 3 * (q[0].x - q[1].x), q[1].y + 2.0 / 3 * (q[0].y - q[1].y)}; e = q[1]; k += 2; }
            else { c1 = q[0]; c2 = q[1]; e = q[2]; k += 3; }
            for (int j = 1; j <= 32 && nb < 99990; j++) { double t = j / 32.0, u = 1 - t; buf[nb++] = (pcg_point){u*u*u*cur.x + 3*u*u*t*c1.x + 3*u*t*t*c2.x + t*t*t*e.x, u*u*u*cur.y + 3*u*u*t*c1.y + 3*u*t*t*c2.y + t*t*t*e.y}; }
            cur = e; break; }
        default:
            if (nb) stroke_dashed(c, acc, w, h, stride, buf, nb, true, hw, g->cap, g->join, g->miter, scale);
            nb = 0; cur = start; break;
        }
    }
    if (nb) stroke_dashed(c, acc, w, h, stride, buf, nb, false, hw, g->cap, g->join, g->miter, scale);
    free(buf);
    composite_acc(c, acc, false, true);
    free(acc);
}
static void stroke_current(struct pcg_context *c) {
    struct shpass s;
    if (c->gs->spat) {
        if (!c->path || !c->path->n) return;
        const struct pcg_pattern *p = c->gs->spat;
        pcg_float col[4]; memcpy(col, c->gs->spc, sizeof col);
        bool gray = c->gs->spgray;
        pcg_path_ref keep = PCG(CGPathCreateMutableCopy)(c->path);
        PCG(CGContextSaveGState)(c);
        PCG(CGContextReplacePathWithStrokedPath)(c);
        clip_current(c, false);
        pattern_paint(c, p, col, gray, c->gs->stroke[3]);
        PCG(CGContextRestoreGState)(c);
        pcg_obj_release(c->path);
        c->path = keep;
        return;
    }
    if (c->pdf) { pdfw_paint(c, c->path, 0, true); return; }
    if (c->path && shadow_begin(c, &s, (float)c->gs->stroke[3])) { stroke_current_raw(c); shadow_end(c, &s, false); }
    stroke_current_raw(c);
}
PCG_EXPORT void PCG(CGContextStrokePath)(pcg_context_ref c) { PCG_CALL(); stroke_current(c); PCG(CGContextBeginPath)(c); }
/* the stroked outline replaces the current path: made in user space, where the line width is measured (dashes are not
 * applied yet) */
PCG_EXPORT void PCG(CGContextReplacePathWithStrokedPath)(pcg_context_ref c) {
    PCG_CALL();
    if (!c->path || !c->path->n) return;
    struct gstate *g = c->gs;
    pcg_path_ref user = PCG(CGContextCopyPath)(c);
    pcg_path_ref out = PCG(CGPathCreateCopyByStrokingPath)(user, &g->ctm, g->lw, g->cap, g->join, g->miter);
    PCG(CGPathRelease)(user);
    pcg_obj_release(c->path);
    c->path = out;
}
PCG_EXPORT void PCG(CGContextSetLineDash)(pcg_context_ref c, pcg_float phase, const pcg_float *lengths, size_t count) {
    PCG_CALL();
    struct gstate *g = c->gs;
    if (!lengths || count == 0) { g->ndash = 0; return; }
    if (count > 16) count = 16;
    for (size_t i = 0; i < count; i++) if (lengths[i] < 0) return;
    for (size_t i = 0; i < count; i++) g->dash[i] = lengths[i];
    g->ndash = (int)count; g->dphase = phase;
}
PCG_EXPORT void PCG(CGContextSetLineWidth)(pcg_context_ref c, pcg_float w) { PCG_CALL(); c->gs->lw = w; }
PCG_EXPORT void PCG(CGContextSetLineCap)(pcg_context_ref c, int cap) { PCG_CALL(); c->gs->cap = cap; }
PCG_EXPORT void PCG(CGContextSetLineJoin)(pcg_context_ref c, int join) { PCG_CALL(); c->gs->join = join; }
PCG_EXPORT void PCG(CGContextSetMiterLimit)(pcg_context_ref c, pcg_float m) { PCG_CALL(); c->gs->miter = m; }
PCG_EXPORT void PCG(CGContextSetRGBStrokeColor)(pcg_context_ref c, pcg_float r, pcg_float g, pcg_float b, pcg_float a) {
    PCG_CALL(); if (c->gs->stencil) return; unpattern(c->gs, true); pcg_obj_release(c->gs->scs); c->gs->scs = NULL;
    pcg_float *f = c->gs->stroke; f[0] = clamp01(r); f[1] = clamp01(g); f[2] = clamp01(b); f[3] = clamp01(a); c->gs->sisgray = false; c->gs->ssp = 2;
}
PCG_EXPORT void PCG(CGContextSetGrayStrokeColor)(pcg_context_ref c, pcg_float g, pcg_float a) {
    PCG_CALL(); if (c->gs->stencil) return; unpattern(c->gs, true); pcg_obj_release(c->gs->scs); c->gs->scs = NULL;
    pcg_float *f = c->gs->stroke; f[0] = f[1] = f[2] = clamp01(g); f[3] = clamp01(a); c->gs->sisgray = true; c->gs->sgray = clamp01(g); c->gs->ssp = 1;
}
PCG_EXPORT void PCG(CGContextStrokeRect)(pcg_context_ref c, pcg_rect r) {
    PCG_CALL(); PCG(CGContextBeginPath)(c); PCG(CGContextAddRect)(c, r);
    if (c) c->as_path = true;
    PCG(CGContextStrokePath)(c);
    if (c) c->as_path = false;
}
PCG_EXPORT void PCG(CGContextStrokeEllipseInRect)(pcg_context_ref c, pcg_rect r) {
    PCG_CALL(); PCG(CGContextBeginPath)(c); PCG(CGContextAddEllipseInRect)(c, r); PCG(CGContextStrokePath)(c);
}

/* ---- path clipping, path queries, DrawPath and the rect conveniences ---- */
static bool lone_axis_rect(struct pcg_path *p, pcg_rect *r) {
    if (p->n != 5 || p->type[0] != EL_MOVE || p->type[1] != EL_LINE || p->type[2] != EL_LINE || p->type[3] != EL_LINE || p->type[4] != EL_CLOSE) return false;
    pcg_point *q = p->pt;
    bool axis = (q[0].y == q[1].y && q[1].x == q[2].x && q[2].y == q[3].y && q[3].x == q[0].x) ||
                (q[0].x == q[1].x && q[1].y == q[2].y && q[2].x == q[3].x && q[3].y == q[0].y);
    if (!axis) return false;
    pcg_float x0 = fmin(fmin(q[0].x, q[1].x), fmin(q[2].x, q[3].x)), x1 = fmax(fmax(q[0].x, q[1].x), fmax(q[2].x, q[3].x));
    pcg_float y0 = fmin(fmin(q[0].y, q[1].y), fmin(q[2].y, q[3].y)), y1 = fmax(fmax(q[0].y, q[1].y), fmax(q[2].y, q[3].y));
    *r = (pcg_rect){{x0, y0}, {x1 - x0, y1 - y0}};
    return true;
}
static void clip_current(struct pcg_context *c, bool evenodd) {
    struct gstate *g = c->gs;
    pcg_rect r;
    if (!c->path || !c->path->n) return; /* measured: an empty path leaves the clip alone */
    g->box = PCG(CGRectIntersection)(g->box, PCG(CGPathGetBoundingBox)(c->path));
    if (c->pdf) { pdfw_clip(c, c->path, evenodd); return; }
    if (lone_axis_rect(c->path, &r) && !g->mask) {
        g->clip = PCG(CGRectIntersection)(g->clip, r);
        if (PCG(CGRectIsNull)(g->clip)) g->clip = (pcg_rect){{0, 0}, {0, 0}};
        return;
    }
    size_t n = c->w * c->h;
    struct cmask *m = malloc(sizeof *m + n);
    if (!m) return;
    m->ref = 1;
    double *acc = path_acc(c);
    if (!acc) memset(m->m, 0, n);
    else {
        int w = (int)c->w, h = (int)c->h, stride = w + 2;
        for (int y = 0; y < h; y++) {
            double sum = 0;
            for (int x = 0; x < w; x++) {
                sum += acc[(size_t)y * stride + x];
                double v = fabs(sum);
                if (evenodd) { v = fmod(v, 2.0); if (v > 1) v = 2 - v; } else if (v > 1) v = 1;
                unsigned cov8 = (unsigned)(v * 256.0 + 1e-9); if (cov8 > 255) cov8 = 255;
                if (g->mask) cov8 = cov8 * g->mask->m[(size_t)y * w + x] / 255;
                m->m[(size_t)y * w + x] = (uint8_t)cov8;
            }
        }
        free(acc);
    }
    mask_unref(g->mask); g->mask = m;
}
PCG_EXPORT void PCG(CGContextClip)(pcg_context_ref c) { PCG_CALL(); clip_current(c, false); PCG(CGContextBeginPath)(c); }
PCG_EXPORT void PCG(CGContextEOClip)(pcg_context_ref c) { PCG_CALL(); clip_current(c, true); PCG(CGContextBeginPath)(c); }
PCG_EXPORT void PCG(CGContextClipToRects)(pcg_context_ref c, const pcg_rect *rects, size_t n) {
    PCG_CALL();
    if (!rects || !n) return;
    if (n == 1) { PCG(CGContextClipToRect)(c, rects[0]); return; }
    pcg_path_ref keep = c->path; c->path = NULL;
    for (size_t i = 0; i < n; i++) PCG(CGContextAddRect)(c, rects[i]);
    clip_current(c, false);
    pcg_obj_release(c->path); c->path = keep;
}
PCG_EXPORT pcg_rect PCG(CGContextGetClipBoundingBox)(pcg_context_ref c) {
    PCG_CALL();
    struct gstate *g = c->gs;
    if (PCG(CGRectIsNull)(g->box)) return PCG(CGRectNull);
    return PCG(CGRectApplyAffineTransform)(g->box, PCG(CGAffineTransformInvert)(g->ctm));
}
PCG_EXPORT bool PCG(CGContextIsPathEmpty)(pcg_context_ref c) { PCG_CALL(); if (!c) return 1; return !c->path || c->path->n == 0; }
PCG_EXPORT pcg_point PCG(CGContextGetPathCurrentPoint)(pcg_context_ref c) {
    PCG_CALL();
    if (!c->path || !c->path->hascur) return (pcg_point){0, 0};
    return PCG(CGPointApplyAffineTransform)(PCG(CGPathGetCurrentPoint)(c->path), PCG(CGAffineTransformInvert)(c->gs->ctm));
}
PCG_EXPORT pcg_rect PCG(CGContextGetPathBoundingBox)(pcg_context_ref c) {
    PCG_CALL();
    if (!c->path || !c->path->n) return PCG(CGRectNull);
    return PCG(CGRectApplyAffineTransform)(PCG(CGPathGetBoundingBox)(c->path), PCG(CGAffineTransformInvert)(c->gs->ctm));
}
PCG_EXPORT pcg_path_ref PCG(CGContextCopyPath)(pcg_context_ref c) {
    PCG_CALL(); if (!c) return 0;
    pcg_path_ref p = PCG(CGPathCreateMutable)();
    pcg_affine inv = PCG(CGAffineTransformInvert)(c->gs->ctm);
    if (c->path && p) PCG(CGPathAddPath)(p, &inv, c->path);
    return p;
}
PCG_EXPORT void PCG(CGContextDrawPath)(pcg_context_ref c, int mode) {
    PCG_CALL();
    /* measured: fill with its shadow first, then stroke with its shadow (the stroke's shadow falls over the fill) */
    if (mode == 0 || mode == 1 || mode == 3 || mode == 4) fill_path(c, mode == 1 || mode == 4);
    if (mode == 2 || mode == 3 || mode == 4) stroke_current(c);
    PCG(CGContextBeginPath)(c);
}
PCG_EXPORT void PCG(CGContextFillRects)(pcg_context_ref c, const pcg_rect *rects, size_t n) {
    PCG_CALL();
    if (c) c->as_path = n > 1;
    for (size_t i = 0; rects && i < n; i++) PCG(CGContextFillRect)(c, rects[i]);
    if (c) c->as_path = false;
}
PCG_EXPORT void PCG(CGContextStrokeRectWithWidth)(pcg_context_ref c, pcg_rect r, pcg_float w) {
    PCG_CALL(); pcg_float keep = c->gs->lw; c->gs->lw = w; PCG(CGContextStrokeRect)(c, r); c->gs->lw = keep;
}
PCG_EXPORT void PCG(CGContextSetStrokeColorWithColor)(pcg_context_ref c, pcg_color_ref col) {
    PCG_CALL();
    struct pcg_color *k = (struct pcg_color *)col;
    if (c->gs->stencil) return;
    if (k && k->pattern) { set_pattern(c, k->cs, k->pattern, k->comp, true); return; }
    if (k) unpattern(c->gs, true);
    struct pcg_color tmp;
    k = (struct pcg_color *)matched(k, &tmp);
    if (!k) return;
    pcg_float *f = c->gs->stroke;
    if (k->cs->model == PCG_CS_GRAY) { f[0] = f[1] = f[2] = clamp01(k->comp[0]); f[3] = clamp01(k->comp[1]); c->gs->sisgray = true; c->gs->sgray = f[0]; c->gs->ssp = 1; }
    else { f[0] = clamp01(k->comp[0]); f[1] = clamp01(k->comp[1]); f[2] = clamp01(k->comp[2]); f[3] = clamp01(k->comp[3]); c->gs->sisgray = false; c->gs->ssp = 2; }
}

/* ---- gradients ---- */
/* Apple dithers gradient pixels with a fixed 16 x 16 threshold matrix (a permutation of 1..256), read off 256 fractional
 * steps of a constant colour (test ditherprobe2; the same for all channels, indexed by device pixel x & 15, row & 15).
 * The byte is floor(value * 255 + (rank - 0.5) / 256). */
const unsigned short pcg_dither16[16][16] = {
    245, 189,  17, 151, 108, 200, 157, 244, 119, 177,  47, 155, 203,   8, 137, 217,
    159,  65, 133, 250, 218,  73,  28, 136,   4,  99, 238, 111,  39, 181, 105,  79,
     43, 207,  93,  52,   6, 185, 113, 230, 206,  54, 145, 221,  85, 255, 197,  29,
    115, 173, 227, 122, 165,  80,  62, 172,  32, 192,  75,  23, 169,  61, 149, 235,
    140,  14, 100, 198,  22, 143, 254, 126,  89, 160, 249, 129, 211, 121,  12,  91,
     70, 248,  37, 152, 239,  46, 210,   9, 232, 102,  18,  66, 178,  34, 225, 186,
    202, 162, 214,  58,  86, 180, 110, 188,  42, 150, 199,  94, 240, 107, 156,  48,
     20,  76, 118,   2, 135, 224,  68, 138,  78, 216,  50, 166,   5,  82, 252, 132,
     98, 176, 236, 190, 106,  26, 168, 242,  13, 120, 228, 114, 144, 194,  56, 219,
     30, 146,  63,  38, 204, 256,  53, 154,  33, 182,  60,  24, 208,  40, 127, 183,
     90, 241, 123, 161,  84, 130, 212,  96, 196, 134,  88, 246, 171,  72, 233,  16,
    205,  45, 222,  11, 184,  31,  74, 112, 234,   1, 158, 104,  10, 139, 109, 153,
    167, 103,  69, 116, 247, 148, 226, 174,  44,  64, 201, 223,  77, 191,  51, 253,
      3, 195, 141, 209,  59,   7, 101,  19, 142, 251, 124,  27, 163,  35, 215,  87,
     55, 231,  25,  83, 170, 128, 193, 220, 164,  81, 187,  95, 243, 117, 175, 147,
    125,  97, 179,  41, 237,  49,  92,  36,  67, 213,  15, 131,  57, 229,  71,  21
};
/* A vertical axis (device dx == 0) reads a different column of the matrix: measured (ditherprobe3) as the column
 * index popcount(x) + (x >= 8) for x = 0..15, i.e. only the first six columns are used. Reversed and diagonal axes use the table above. */
static const unsigned char dither_vcol[16] = {0, 1, 1, 2, 1, 2, 2, 3, 2, 3, 3, 4, 3, 4, 4, 5};
static int dither_vert, dither_half;
static long dither_ox, dither_oy; /* matrix origin: the corner of the painted region (see CGContextDrawLinearGradient) */
static float dither_add(long x, long y) { x -= dither_ox; y -= dither_oy; if (dither_half) x = (x + 1) >> 1; return ((float)pcg_dither16[y & 15][dither_vert ? dither_vcol[x & 15] : (x & 15)] - 0.5f) / 256.0f; }
/* colour of the gradient at t in [0,1]: piecewise linear between stops (float), out = r g b a (premultiplied later) */
static void grad_color(const struct pcg_gradient *g, double t, double *out) {
    int nc = g->ncomp + 1; size_t n = g->n, i = 0;
    while (i + 1 < n && t > g->loc[i + 1]) i++;
    const pcg_float *a = g->comp + i * (size_t)nc;
    if (t <= g->loc[0] || n == 1) { for (int k = 0; k < nc; k++) out[k] = g->comp[k]; return; }
    if (i + 1 >= n) { for (int k = 0; k < nc; k++) out[k] = a[k]; return; }
    const pcg_float *b = a + nc;
    double span = g->loc[i + 1] - g->loc[i], u = span > 0 ? (t - g->loc[i]) / span : 1;
    for (int k = 0; k < nc; k++) out[k] = a[k] + (b[k] - a[k]) * u;
}
static void grad_pixel(struct pcg_context *c, const struct pcg_gradient *g, double t, long x, long y) {
    unsigned cc = clipcov(c, x, y);
    if (!cc) return;
    double v[6]; grad_color(g, t, v);
    struct src s; int nc = g->ncomp;
    float a = (float)v[nc] * (float)c->gs->alpha;
    s.A = a; s.blend = c->gs->blend;
    if (nc == 1) { s.col[0] = s.col[1] = s.col[2] = (float)v[0]; } else { s.col[0] = (float)v[0]; s.col[1] = (float)v[1]; s.col[2] = (float)v[2]; }
    if (c->model == CS_GRAY && nc != 1) s.col[0] = to_gray((pcg_float[]){v[0], v[1], v[2]});
    float d = dither_add(x, y);
    /* dither with the gradient's own alpha, then scale by the context alpha with rounding (measured: grad.clipctm) */
    float a0 = (float)v[nc], ca = (float)c->gs->alpha;
    s.fa = (unsigned)(a0 * 255.0f + d); s.fr = (unsigned)((s.col[0] * a0) * 255.0f + d); s.fg = (unsigned)((s.col[1] * a0) * 255.0f + d); s.fb = (unsigned)((s.col[2] * a0) * 255.0f + d);
    if (ca != 1.0f) { s.fa = rnd32((float)s.fa * ca); s.fr = rnd32((float)s.fr * ca); s.fg = rnd32((float)s.fg * ca); s.fb = rnd32((float)s.fb * ca); }
    blend_px(c, (uint8_t *)c->data + (size_t)y * c->bpr + (size_t)x * c->bpp, &s, cc, clipf(c, x, y));
}
static void linear_raw(pcg_context_ref c, pcg_gradient_ref g, pcg_point start, pcg_point end, unsigned options) {
    pcg_affine inv = PCG(CGAffineTransformInvert)(c->gs->ctm);
    double dx = end.x - start.x, dy = end.y - start.y, len2 = dx * dx + dy * dy;
    /* Apple samples the gradient from a lookup table of K cells along the axis (K = 16 * ceil((device length + 2) / 16) - 2,
     * measured for lengths 3..4000): the colour of a pixel is the colour at the centre of its cell; outside the axis it is the end colour */
    pcg_point ds = PCG(CGPointApplyAffineTransform)(start, c->gs->ctm), de = PCG(CGPointApplyAffineTransform)(end, c->gs->ctm);
    dither_vert = ds.x == de.x && ds.y != de.y; dither_half = 0;
    /* The dither matrix starts at the top left corner of the region the gradient paints: the context rectangle cut by the
     * half planes at the start and end of the axis (when they are not extended). Measured on a diagonal axis: shifted by one pixel. */
    {
        double bx0 = 0, by0 = 0, bx1 = (double)c->w, by1 = (double)c->h;
        if (!PCG(CGRectIsNull)(c->gs->box)) {
            pcg_rect b = c->gs->box;
            if (b.origin.x > bx0) bx0 = b.origin.x;
            if (b.origin.y > by0) by0 = b.origin.y;
            if (b.origin.x + b.size.width < bx1) bx1 = b.origin.x + b.size.width;
            if (b.origin.y + b.size.height < by1) by1 = b.origin.y + b.size.height;
        }
        double px[16] = {bx0, bx1, bx1, bx0}, py[16] = {by0, by0, by1, by1}, qx[16], qy[16];
        int n = 4;
        double ax = de.x - ds.x, ay = de.y - ds.y;
        for (int side = 0; side < 2; side++) {
            if (options & (side ? 2 : 1)) continue;
            double ox = side ? de.x : ds.x, oy = side ? de.y : ds.y, sg = side ? -1 : 1; /* keep sg*((p - o) . a) >= 0 */
            int m = 0;
            for (int i = 0; i < n; i++) {
                int j = (i + 1) % n;
                double di = sg * ((px[i] - ox) * ax + (py[i] - oy) * ay), dj = sg * ((px[j] - ox) * ax + (py[j] - oy) * ay);
                if (di >= 0) { qx[m] = px[i]; qy[m++] = py[i]; }
                if ((di >= 0) != (dj >= 0)) { double u = di / (di - dj); qx[m] = px[i] + (px[j] - px[i]) * u; qy[m++] = py[i] + (py[j] - py[i]) * u; }
            }
            for (int i = 0; i < m; i++) { px[i] = qx[i]; py[i] = qy[i]; }
            n = m;
            if (!n) break;
        }
        double mx = 1e300, my = 1e300;
        for (int i = 0; i < n; i++) { if (px[i] < mx) mx = px[i]; if (py[i] < my) my = py[i]; }
        dither_ox = n ? (long)floor(mx + 1e-9) : 0; dither_oy = n ? (long)floor(my + 1e-9) : 0;
    }
    double ldev = sqrt((de.x - ds.x) * (de.x - ds.x) + (de.y - ds.y) * (de.y - ds.y)), K = 16 * ceil((ldev + 2) / 16) - 2;
    for (long y = 0; y < (long)c->h; y++) for (long x = 0; x < (long)c->w; x++) {
        pcg_point p = PCG(CGPointApplyAffineTransform)((pcg_point){x + 0.5, y + 0.5}, inv);
        double t = len2 > 0 ? ((p.x - start.x) * dx + (p.y - start.y) * dy) / len2 : 0;
        if (t < 0) { if (!(options & 1)) continue; t = 0; }
        if (t > 1 - 1e-12) { if (!(options & 2)) continue; t = 1; } /* measured: the end itself is outside */
        else if (t > 0) { double j = floor(t * K - 0.002);
            if (j < 0) j = 0; if (j > K - 1) j = K - 1; t = (j + 0.5) / K; }
        grad_pixel(c, g, t, x, y);
    }
}

PCG_EXPORT void PCG(CGContextDrawLinearGradient)(pcg_context_ref c, pcg_gradient_ref g, pcg_point start, pcg_point end, unsigned options) {
    PCG_CALL();
    if (!g) return;
    struct shpass s;
    if (c->pdf) { pdfw_gradient(c, g, start, 0, end, 0, false, options); return; }
    if (shadow_begin(c, &s, 1)) { linear_raw(c, g, start, end, options); shadow_end(c, &s, false); }
    linear_raw(c, g, start, end, options);
}

/* Radial gradient: the two circles (c0, r0) and (c1, r1) as in CoreGraphics: a pixel takes the colour of the largest s whose
 * circle (centre c0 + s (c1 - c0), radius r0 + s (r1 - r0) >= 0) passes through it; s outside [0, 1] only with the extend options
 * (1 before the start, 2 after the end). The lookup-table cell rule of the linear gradient is applied to s with
 * K from the extent of the circle family and the dither rules: fitted on gradprobe6 (see below). */
static void radial_raw(pcg_context_ref c, pcg_gradient_ref g, pcg_point sc, pcg_float sr, pcg_point ec, pcg_float er, unsigned options) {
    pcg_affine inv = PCG(CGAffineTransformInvert)(c->gs->ctm);
    double cdx = ec.x - sc.x, cdy = ec.y - sc.y, dr = er - sr;
    double A = cdx * cdx + cdy * cdy - dr * dr;
    pcg_point ds = PCG(CGPointApplyAffineTransform)(sc, c->gs->ctm), de = PCG(CGPointApplyAffineTransform)(ec, c->gs->ctm);
    /* Measured (probes gradprobe6, 12 shapes): the table size follows the largest extent of the circle family in device
     * pixels, L = |centre distance| + |r1 - r0|, K = 16 * ceil((L + 2) / 16) - 2 (lengths 4..206 seen: K 14, 30, 46, 206). gradprobe7
     * (concentric rings 20/24, 10/15) showed |r1 - r0| rather than max(r0, r1); all earlier shapes fit as well (start radius 0). */
    pcg_affine m = c->gs->ctm;
    double scale = sqrt(fabs(m.a * m.d - m.b * m.c));
    double cd = sqrt((de.x - ds.x) * (de.x - ds.x) + (de.y - ds.y) * (de.y - ds.y));
    double K = 16 * ceil((cd + fabs(er - sr) * scale + 2) / 16) - 2;
    /* Dither: the same 16 x 16 matrix, rows = buffer row, columns = pixel x; but when the start is a point on the end centre
     * (a plain circle) the column index is (x + 1) >> 1. The origin is the top left of the painted region: the whole context
     * with an extend option, else the box of the union of both circles (floor). */
    dither_vert = 0;
    dither_half = sr == 0 && ec.x == sc.x && ec.y == sc.y;
    {
        double bx0 = 0, by0 = 0;
        if (!PCG(CGRectIsNull)(c->gs->box)) { if (c->gs->box.origin.x > bx0) bx0 = c->gs->box.origin.x; if (c->gs->box.origin.y > by0) by0 = c->gs->box.origin.y; }
        if (!(options & 3)) {
            double rs = sr * scale, re = er * scale;
            double ux = ds.x - rs < de.x - re ? ds.x - rs : de.x - re, uy = ds.y - rs < de.y - re ? ds.y - rs : de.y - re;
            if (ux > bx0) bx0 = ux;
            if (uy > by0) by0 = uy;
        }
        dither_ox = (long)floor(bx0 + 1e-9); dither_oy = (long)floor(by0 + 1e-9);
    }
    for (long y = 0; y < (long)c->h; y++) for (long x = 0; x < (long)c->w; x++) {
        pcg_point p = PCG(CGPointApplyAffineTransform)((pcg_point){x + 0.5, y + 0.5}, inv);
        double px = p.x - sc.x, py = p.y - sc.y;
        double B = px * cdx + py * cdy + sr * dr, C = px * px + py * py - sr * sr;
        double best = 0; bool have = false;
        double cand[2]; int nc = 0;
        if (fabs(A) < 1e-12) { if (fabs(B) > 1e-12) cand[nc++] = C / (2 * B); }
        else { double disc = B * B - A * C; if (disc >= 0) { double q = sqrt(disc); cand[nc++] = (B + q) / A; cand[nc++] = (B - q) / A; } }
        for (int i = 0; i < nc; i++) {
            double s = cand[i];
            if (sr + s * dr < 0) continue;
            if (s < 0 && !(options & 1)) continue;
            if (s > 1 && !(options & 2)) continue;
            if (!have || s > best) { best = s; have = true; }
        }
        if (!have) continue;
        double t = best;
        if (t < 0) t = 0; else if (t > 1) t = 1;
        else if (t > 0) { double j = floor(t * K - 0.002); if (j < 0) j = 0; if (j > K - 1) j = K - 1; t = (j + 0.5) / K; }
        grad_pixel(c, g, t, x, y);
    }
}

PCG_EXPORT void PCG(CGContextDrawRadialGradient)(pcg_context_ref c, pcg_gradient_ref g, pcg_point sc, pcg_float sr, pcg_point ec, pcg_float er, unsigned options) {
    PCG_CALL();
    if (!g) return;
    struct shpass s;
    if (c->pdf) { pdfw_gradient(c, g, sc, sr, ec, er, true, options); return; }
    if (shadow_begin(c, &s, 1)) { radial_raw(c, g, sc, sr, ec, er, options); shadow_end(c, &s, false); }
    radial_raw(c, g, sc, sr, ec, er, options);
}

/* ---- images ---- */
#include "pcg_image.h"
PCG_EXPORT pcg_colorspace_ref PCG(CGBitmapContextGetColorSpace)(pcg_context_ref c) { PCG_CALL(); if (!c) return 0; return c->cs; }
PCG_EXPORT pcg_bitmap_info PCG(CGBitmapContextGetBitmapInfo)(pcg_context_ref c) { PCG_CALL(); if (!c) return 0; return c->info; }
PCG_EXPORT unsigned PCG(CGBitmapContextGetAlphaInfo)(pcg_context_ref c) { PCG_CALL(); if (!c) return 0; return c->info & 0x1F; }

static void free_copy(void *info, const void *data, size_t size) { (void)info; (void)size; free((void *)data); }
PCG_EXPORT pcg_image_ref PCG(CGBitmapContextCreateImage)(pcg_context_ref c) {
    PCG_CALL();
    size_t n = c->h * c->bpr;
    void *copy = malloc(n);
    if (!copy) return NULL;
    memcpy(copy, c->data, n);
    pcg_provider_ref p = PCG(CGDataProviderCreateWithData)(NULL, copy, n, free_copy);
    pcg_image_ref i = PCG(CGImageCreate)(c->w, c->h, 8, c->bpp * 8, c->bpr, c->cs, c->info, p, NULL, true, 0);
    PCG(CGDataProviderRelease)(p);
    if (i && c->has_edr) { ((struct pcg_image *)i)->headroom = c->edr; ((struct pcg_image *)i)->has_headroom = true; }
    return i;
}

/* one sample of a 1 2 4 or 8 bit single-component image, 0..255, after its decode array */
static unsigned mask_sample(const struct pcg_image *im, size_t x, size_t y) {
    const uint8_t *row = pcg_provider_bytes(im->prov) + im->off + y * im->bpr;
    unsigned v = im->bpc == 8 ? row[x * (im->bpp / 8)] : (row[x * im->bpp / 8] >> (8 - im->bpc - x * im->bpp % 8)) & ((1u << im->bpc) - 1);
    if (im->bpc != 8) v = v * 255 / ((1u << im->bpc) - 1);
    if (im->decode) {
        double d = im->decode[0] + (im->decode[1] - im->decode[0]) * v / 255.0;
        v = (unsigned)(fmin(1.0, fmax(0.0, d)) * 255 + 0.5);
    }
    return v;
}
/* source pixel of an image as premultiplied 8-bit RGBA (a destination colour model is applied by the caller) */
static void img_px(const struct pcg_image *im, size_t x, size_t y, unsigned out[4]) {
    if (im->mask) { /* an image mask: sample 0 (after decode) paints, 255 does not */
        unsigned v = mask_sample(im, x, y);
        out[0] = out[1] = out[2] = 0; out[3] = 255 - v;
        return;
    }
    const uint8_t *p = pcg_provider_bytes(im->prov) + im->off + y * im->bpr + x * (im->bpp / 8);
    unsigned a = 255, r, g, b;
    unsigned ai = im->info & 0x1F;
    if (im->keys) { /* masking colours: a pixel whose every raw component is inside its range is not painted */
        int skip = ai == 4 || ai == 6 ? 1 : 0, k = 0;
        while (k < im->cs->ncomp && p[skip + k] >= im->keys[2 * k] && p[skip + k] <= im->keys[2 * k + 1]) k++;
        if (k == im->cs->ncomp) { out[0] = out[1] = out[2] = out[3] = 0; return; }
    }
    if (im->cs->model == PCG_CS_GRAY) {
        r = g = b = p[0];
        if (ai == 1 || ai == 3) a = p[1]; else if (ai == 2 || ai == 4) { a = p[0]; r = g = b = p[1]; }
    } else {
        bool little = (im->info & 0x7000) == 0x2000 || (im->info & 0x7000) == 0x1000, first = ai == 2 || ai == 4 || ai == 6;
        int wa = first ? 0 : 3, wr = first ? 1 : 0, wg = first ? 2 : 1, wb = first ? 3 : 2;
        if (little) { wa = 3 - wa; wr = 3 - wr; wg = 3 - wg; wb = 3 - wb; }
        r = p[wr]; g = p[wg]; b = p[wb];
        if (ai >= 1 && ai <= 4) a = p[wa];
        if (ai == 3 || ai == 4) { r = div255(r * a); g = div255(g * a); b = div255(b * a); }
    }
    if (im->clip) { /* CGImageCreateWithMask: the mask scales the picture (nearest sample when the sizes differ) */
        const struct pcg_image *m = im->clip;
        unsigned v = mask_sample(m, x * m->w / im->w, y * m->h / im->h), k = m->mask ? 255 - v : v;
        r = div255(r * k); g = div255(g * k); b = div255(b * k); a = div255(a * k);
    }
    out[0] = r; out[1] = g; out[2] = b; out[3] = a;
}
/* Resampling, measured on a macOS runner (test section "images", probes kern.*): every quality except "none" gives the
 * same 2-tap interpolation when the picture is enlarged or reduced up to 2x; the position between two source pixel
 * centres is rounded to 1/8 and the weights of the lower pixel are 255 240 224 192 128 63 31 15 0 (of 255).  The sample
 * outside the picture is the edge pixel.  Reductions above 2x take the nearest pixel (floor). */
static unsigned lerp8(unsigned L, unsigned U, int k) { /* k 0..8; 4 = below the middle, 9 = exactly in the middle or above */
    if (k <= 0) return L;
    if (k == 8) return U;
    /* measured (4800 of 4800 values of the 2D impulse probes): the nearer pixel moved towards the farther one by
     * |difference| >> n, n = 4 3 2 1 for a position 1/8 1/4 3/8 1/2 from the nearer pixel's centre.  Colours that are not
     * 0 or 255 differ by 1 in about 2 of 32 values (Apple seems to keep more bits): known difference. */
    int d = k <= 4 ? k : k == 9 ? 4 : 8 - k, n = 5 - d;
    unsigned N = k <= 4 ? L : U, F = k <= 4 ? U : L;
    return F >= N ? N + ((F - N) >> n) : N - ((N - F) >> n);
}
/* taps of one axis: pixel indices of the lower and upper neighbour and the position step k in 1/8; the vertical axis is
 * measured from the bottom of the picture (Apple's user space has y up), which decides the rounding of ties */
static void axis_taps(double p, long n, bool flip, long *lo, long *up, int *k, bool nearest) {
    if (nearest) { long i = (long)floor(p); i = i < 0 ? 0 : i >= n ? n - 1 : i; *lo = *up = i; *k = 0; return; }
    if (flip) p = (double)n - p;
    double sx = p - 0.5, fl = floor(sx);
    *k = (int)floor((sx - fl) * 8 + 0.5);
    if (*k == 4 && (flip ? sx - fl > 0.5 : sx - fl >= 0.5)) *k = 9;
    long i0 = (long)fl, i1 = i0 + 1;
    if (flip) { i0 = n - 1 - i0; i1 = n - 1 - i1; }
    *lo = i0 < 0 ? 0 : i0 >= n ? n - 1 : i0;
    *up = i1 < 0 ? 0 : i1 >= n ? n - 1 : i1;
}
static void image_raw(pcg_context_ref c, pcg_rect rect, pcg_image_ref im) {
    struct gstate *g = c->gs;
    pcg_affine t = g->ctm;
    rect = PCG(CGRectStandardize)(rect);
    /* image pixel (x right, y down) to device */
    pcg_affine m = {rect.size.width / (pcg_float)im->w, 0, 0, -rect.size.height / (pcg_float)im->h, rect.origin.x, rect.origin.y + rect.size.height};
    m = PCG(CGAffineTransformConcat)(m, t);
    if (m.a * m.d - m.b * m.c == 0) return;
    pcg_affine inv = PCG(CGAffineTransformInvert)(m);
    bool aligned = t.b == 0 && t.c == 0;
    pcg_rect box = PCG(CGRectApplyAffineTransform)((pcg_rect){{0, 0}, {(pcg_float)im->w, (pcg_float)im->h}}, m);
    pcg_rect qbox = quant(box);
    double rx = hypot(inv.a, inv.b), ry = hypot(inv.c, inv.d);
    bool none = g->iq == 1, nx = none || rx > 2, ny = none || ry > 2;
    long x0 = (long)floor(fmax(box.origin.x, 0)), y0 = (long)floor(fmax(box.origin.y, 0));
    long x1 = (long)ceil(fmin(box.origin.x + box.size.width, (pcg_float)c->w)), y1 = (long)ceil(fmin(box.origin.y + box.size.height, (pcg_float)c->h));
    long long sfx = (long long)(inv.a * 65536.0), sfy = (long long)(inv.d * 65536.0);
    long long bfx = (long long)((0.5 * inv.a + inv.tx) * 65536.0), bfy = (long long)((0.5 * inv.d + inv.ty) * 65536.0);
    float A = (float)g->alpha;
    for (long y = y0; y < y1; y++) {
        uint8_t *row = (uint8_t *)c->data + (size_t)y * c->bpr;
        for (long x = x0; x < x1; x++) {
            unsigned cc = clipcov(c, x, y), cov = 255;
            if (!cc) continue;
            pcg_point s = PCG(CGPointApplyAffineTransform)((pcg_point){x + 0.5, y + 0.5}, inv);
            if (aligned) { /* the position is stepped in 16.16 fixed point, truncated (measured: a tie at 2.5x falls below) */
                s.x = (double)((long long)x * sfx + bfx) / 65536.0; s.y = (double)((long long)y * sfy + bfy) / 65536.0;
            }
            if (aligned) cov = cover8(qbox, x, y);
            else if (s.x < 0 || s.y < 0 || s.x >= (pcg_float)im->w || s.y >= (pcg_float)im->h) cov = 0;
            if (!cov) continue;
            long xa, xb, ya, yb; int kx, ky;
            axis_taps(s.x, (long)im->w, false, &xa, &xb, &kx, nx);
            axis_taps(s.y, (long)im->h, true, &ya, &yb, &ky, ny);
            unsigned p00[4], p10[4], p01[4], p11[4], v[4];
            img_px(im, (size_t)xa, (size_t)ya, p00); img_px(im, (size_t)xb, (size_t)ya, p10);
            img_px(im, (size_t)xa, (size_t)yb, p01); img_px(im, (size_t)xb, (size_t)yb, p11);
            for (int q = 0; q < 4; q++) {
                unsigned l = lerp8(p00[q], p01[q], ky), u = lerp8(p10[q], p11[q], ky); /* vertical pass first */
                v[q] = lerp8(l, u, kx);
            }
            if (im->mask) { /* the fill colour painted through the mask */
                struct src f = make_src(c, false, false);
                v[0] = (unsigned)(f.col[0] * (float)v[3]); v[1] = (unsigned)(f.col[1] * (float)v[3]); v[2] = (unsigned)(f.col[2] * (float)v[3]);
                v[0] = rnd32(v[0] * f.A); v[1] = rnd32(v[1] * f.A); v[2] = rnd32(v[2] * f.A); v[3] = rnd32(v[3] * (float)g->fill[3]);
            }
            unsigned a = rnd32(v[3] * A), cr = rnd32(v[0] * A), cg = rnd32(v[1] * A), cb = rnd32(v[2] * A);
            if (c->model == CS_GRAY) { /* luminance of the straight colour, then premultiplied again (measured on translucent pixels) */
                pcg_float d[3] = {0, 0, 0};
                if (v[3]) for (int k = 0; k < 3; k++) d[k] = fmin(1.0, (double)v[k] / v[3]);
                cr = rnd32((float)(to_gray(d) * (float)a));
            }
            unsigned sc = cov == 255 ? cc : cov * cc / 255;
            uint8_t *p = row + (size_t)x * c->bpp;
            if (g->blend != 0 && g->blend != 17) { composite_px(c, p, g->blend, cr, cg, cb, a, sc); continue; }
            if (sc != 255) { a = (a * sc + 127) / 255; cr = (cr * sc + 127) / 255; cg = (cg * sc + 127) / 255; cb = (cb * sc + 127) / 255; }
            unsigned keep = 255 - a, o;
            if (c->model == CS_GRAY) { o = cr + div255(p[0] * keep); p[0] = o > 255 ? 255 : o; continue; }
            o = cr + div255(p[c->off_r] * keep); p[c->off_r] = o > 255 ? 255 : o;
            o = cg + div255(p[c->off_g] * keep); p[c->off_g] = o > 255 ? 255 : o;
            o = cb + div255(p[c->off_b] * keep); p[c->off_b] = o > 255 ? 255 : o;
            o = a + div255(p[c->off_a] * keep); p[c->off_a] = o > 255 ? 255 : o;
            if (!c->premul && A == 1.0f) { /* measured: an opaque-format destination gets 0xff in the skip byte when the context alpha is 1 ... */
                p[c->off_a] = 255;
                if (im->info == c->info) /* ... except when the picture has the destination's own format: its skip byte is copied */
                    p[c->off_a] = pcg_provider_bytes(im->prov)[im->off + (size_t)ya * im->bpr + (size_t)xa * (im->bpp / 8) + (size_t)c->off_a];
            }
        }
    }
}

PCG_EXPORT void PCG(CGContextDrawImage)(pcg_context_ref c, pcg_rect rect, pcg_image_ref im) {
    PCG_CALL();
    if (!im || (im->bpc != 8 && !im->mask)) return;
    if (c->pdf) { pdfw_image(c, rect, im); return; }
    struct shpass s;
    if (shadow_begin(c, &s, im->mask ? (float)c->gs->fill[3] : 1)) { image_raw(c, rect, im); shadow_end(c, &s, false); }
    image_raw(c, rect, im);
}

/* ---- round 5: space conversion, colours by components, line helpers, text state ---- */
PCG_EXPORT pcg_affine PCG(CGContextGetUserSpaceToDeviceSpaceTransform)(pcg_context_ref c) { PCG_CALL(); return c->gs->ctm; }
PCG_EXPORT pcg_point PCG(CGContextConvertPointToDeviceSpace)(pcg_context_ref c, pcg_point p) { PCG_CALL(); return PCG(CGPointApplyAffineTransform)(p, c->gs->ctm); }
PCG_EXPORT pcg_point PCG(CGContextConvertPointToUserSpace)(pcg_context_ref c, pcg_point p) { PCG_CALL(); return PCG(CGPointApplyAffineTransform)(p, PCG(CGAffineTransformInvert)(c->gs->ctm)); }
PCG_EXPORT pcg_size PCG(CGContextConvertSizeToDeviceSpace)(pcg_context_ref c, pcg_size s) { PCG_CALL(); return PCG(CGSizeApplyAffineTransform)(s, c->gs->ctm); }
PCG_EXPORT pcg_size PCG(CGContextConvertSizeToUserSpace)(pcg_context_ref c, pcg_size s) { PCG_CALL(); return PCG(CGSizeApplyAffineTransform)(s, PCG(CGAffineTransformInvert)(c->gs->ctm)); }
PCG_EXPORT pcg_rect PCG(CGContextConvertRectToDeviceSpace)(pcg_context_ref c, pcg_rect r) { PCG_CALL(); return PCG(CGRectApplyAffineTransform)(r, c->gs->ctm); }
PCG_EXPORT pcg_rect PCG(CGContextConvertRectToUserSpace)(pcg_context_ref c, pcg_rect r) { PCG_CALL(); return PCG(CGRectApplyAffineTransform)(r, PCG(CGAffineTransformInvert)(c->gs->ctm)); }

PCG_EXPORT void PCG(CGContextSetFillColorSpace)(pcg_context_ref c, pcg_colorspace_ref cs) {
    PCG_CALL(); if (!cs || cs->model == PCG_CS_CMYK || c->gs->stencil) return;
    unpattern(c->gs, false);
    pcg_obj_release(c->gs->fcs);
    c->gs->fcs = cs->model == PCG_CS_PATTERN || cs->model == PCG_CS_INDEXED || cs->model == PCG_CS_LAB || cs->model == PCG_CS_XYZ || cs->prof ? pcg_obj_retain(cs) : NULL;
    pcg_float *f = c->gs->fill; f[0] = f[1] = f[2] = 0; f[3] = 1;
    c->gs->isgray = cs->model == PCG_CS_GRAY; c->gs->gray = 0; c->gs->fsp = cs->model == PCG_CS_GRAY ? 1 : 2;
}
PCG_EXPORT void PCG(CGContextSetStrokeColorSpace)(pcg_context_ref c, pcg_colorspace_ref cs) {
    PCG_CALL(); if (!cs || cs->model == PCG_CS_CMYK || c->gs->stencil) return;
    unpattern(c->gs, true);
    pcg_obj_release(c->gs->scs);
    c->gs->scs = cs->model == PCG_CS_PATTERN || cs->model == PCG_CS_INDEXED || cs->model == PCG_CS_LAB || cs->model == PCG_CS_XYZ || cs->prof ? pcg_obj_retain(cs) : NULL;
    pcg_float *f = c->gs->stroke; f[0] = f[1] = f[2] = 0; f[3] = 1;
    c->gs->sisgray = cs->model == PCG_CS_GRAY; c->gs->sgray = 0; c->gs->ssp = cs->model == PCG_CS_GRAY ? 1 : 2;
}
/* components in the current colour space, alpha last; a fresh context fills and strokes in DeviceGray */
PCG_EXPORT void PCG(CGContextSetFillColor)(pcg_context_ref c, const pcg_float *comps) {
    PCG_CALL();
    if (c->gs->fcs && c->gs->fcs->model != PCG_CS_PATTERN) {
        pcg_color_ref k = PCG(CGColorCreate)(c->gs->fcs, comps);
        pcg_colorspace_ref keep = pcg_obj_retain(c->gs->fcs);
        PCG(CGContextSetFillColorWithColor)(c, k);
        pcg_obj_release(c->gs->fcs); c->gs->fcs = keep;
        PCG(CGColorRelease)(k);
        return;
    }
    if (c->gs->fsp == 2) PCG(CGContextSetRGBFillColor)(c, comps[0], comps[1], comps[2], comps[3]);
    else PCG(CGContextSetGrayFillColor)(c, comps[0], comps[1]);
}
PCG_EXPORT void PCG(CGContextSetStrokeColor)(pcg_context_ref c, const pcg_float *comps) {
    PCG_CALL();
    if (c->gs->scs && c->gs->scs->model != PCG_CS_PATTERN) {
        pcg_color_ref k = PCG(CGColorCreate)(c->gs->scs, comps);
        pcg_colorspace_ref keep = pcg_obj_retain(c->gs->scs);
        PCG(CGContextSetStrokeColorWithColor)(c, k);
        pcg_obj_release(c->gs->scs); c->gs->scs = keep;
        PCG(CGColorRelease)(k);
        return;
    }
    if (c->gs->ssp == 2) PCG(CGContextSetRGBStrokeColor)(c, comps[0], comps[1], comps[2], comps[3]);
    else PCG(CGContextSetGrayStrokeColor)(c, comps[0], comps[1]);
}
PCG_EXPORT void PCG(CGContextAddLines)(pcg_context_ref c, const pcg_point *pts, size_t n) { PCG_CALL(); PCG(CGPathAddLines)(cur_path(c), &c->gs->ctm, pts, n); }
PCG_EXPORT void PCG(CGContextAddRects)(pcg_context_ref c, const pcg_rect *rs, size_t n) { PCG_CALL(); PCG(CGPathAddRects)(cur_path(c), &c->gs->ctm, rs, n); }
PCG_EXPORT void PCG(CGContextAddArcToPoint)(pcg_context_ref c, pcg_float x1, pcg_float y1, pcg_float x2, pcg_float y2, pcg_float r) { PCG_CALL(); PCG(CGPathAddArcToPoint)(cur_path(c), &c->gs->ctm, x1, y1, x2, y2, r); }
PCG_EXPORT void PCG(CGContextFlush)(pcg_context_ref c) { PCG_CALL(); (void)c; }
PCG_EXPORT void PCG(CGContextSynchronize)(pcg_context_ref c) { PCG_CALL(); (void)c; }

PCG_EXPORT void PCG(CGContextSetTextMatrix)(pcg_context_ref c, pcg_affine t) { PCG_CALL(); c->tm = t; c->tmset = true; }
PCG_EXPORT pcg_affine PCG(CGContextGetTextMatrix)(pcg_context_ref c) { PCG_CALL(); return c->tmset ? c->tm : (pcg_affine){1, 0, 0, 1, 0, 0}; }
PCG_EXPORT void PCG(CGContextSetTextPosition)(pcg_context_ref c, pcg_float x, pcg_float y) {
    PCG_CALL(); if (!c->tmset) { c->tm = (pcg_affine){1, 0, 0, 1, 0, 0}; c->tmset = true; } c->tm.tx = x; c->tm.ty = y;
}
PCG_EXPORT pcg_point PCG(CGContextGetTextPosition)(pcg_context_ref c) { PCG_CALL(); return c->tmset ? (pcg_point){c->tm.tx, c->tm.ty} : (pcg_point){0, 0}; }
PCG_EXPORT void PCG(CGContextSetTextDrawingMode)(pcg_context_ref c, int mode) { PCG_CALL(); c->gs->tmode = mode; }
PCG_EXPORT void PCG(CGContextSetCharacterSpacing)(pcg_context_ref c, pcg_float s) { PCG_CALL(); c->gs->cspace = s; }
PCG_EXPORT void PCG(CGContextSetFontSize)(pcg_context_ref c, pcg_float s) { PCG_CALL(); c->gs->fsize = s; }

PCG_EXPORT void PCG(CGContextSetShadowWithColor)(pcg_context_ref c, pcg_size offset, pcg_float blur, pcg_color_ref color) {
    PCG_CALL();
    struct pcg_color *k = (struct pcg_color *)color;
    struct gstate *g = c->gs;
    g->shadow = k != NULL;
    if (!k) return;
    g->soff = offset; g->sblur = blur;
    if (k->cs->model == PCG_CS_GRAY) { g->scolor[0] = g->scolor[1] = g->scolor[2] = clamp01(k->comp[0]); g->scolor[3] = clamp01(k->comp[1]); }
    else if (k->cs->model == PCG_CS_CMYK) { for (int i = 0; i < 3; i++) g->scolor[i] = clamp01((1 - k->comp[i]) * (1 - k->comp[3])); g->scolor[3] = clamp01(k->comp[4]); }
    else for (int i = 0; i < 4; i++) g->scolor[i] = clamp01(k->comp[i]);
    if (!(g->scolor[3] > 0)) g->shadow = false;
}
/* the shadow without a colour is black at one third opacity (measured: alpha byte 85) */
PCG_EXPORT void PCG(CGContextSetShadow)(pcg_context_ref c, pcg_size offset, pcg_float blur) {
    PCG_CALL();
    struct gstate *g = c->gs;
    g->shadow = true; g->soff = offset; g->sblur = blur;
    g->scolor[0] = g->scolor[1] = g->scolor[2] = 0; g->scolor[3] = 1.0 / 3;
}

/* ---- context switches.  Anti-aliasing changes pixels; the font smoothing and subpixel switches only concern text,
 * which this library does not draw yet ---- */
PCG_EXPORT void PCG(CGContextSetShouldAntialias)(pcg_context_ref c, bool on) { PCG_CALL(); c->gs->noaa = !on; }
PCG_EXPORT void PCG(CGContextSetAllowsAntialiasing)(pcg_context_ref c, bool on) { PCG_CALL(); c->gs->noaa_allowed = !on; }
PCG_EXPORT void PCG(CGContextSetShouldSmoothFonts)(pcg_context_ref c, bool on) { PCG_CALL(); c->gs->nosmooth = !on; }
PCG_EXPORT void PCG(CGContextSetAllowsFontSmoothing)(pcg_context_ref c, bool on) { PCG_CALL(); c->gs->smooth_denied = !on; }
PCG_EXPORT void PCG(CGContextSetShouldSubpixelPositionFonts)(pcg_context_ref c, bool on) { PCG_CALL(); (void)c; (void)on; }
PCG_EXPORT void PCG(CGContextSetAllowsFontSubpixelPositioning)(pcg_context_ref c, bool on) { PCG_CALL(); (void)c; (void)on; }
PCG_EXPORT void PCG(CGContextSetShouldSubpixelQuantizeFonts)(pcg_context_ref c, bool on) { PCG_CALL(); c->gs->noquant = !on; }
PCG_EXPORT void PCG(CGContextSetAllowsFontSubpixelQuantization)(pcg_context_ref c, bool on) { PCG_CALL(); c->gs->quant_denied = !on; }
PCG_EXPORT void PCG(CGContextSetFlatness)(pcg_context_ref c, pcg_float f) { PCG_CALL(); c->gs->flatness = f; }

PCG_EXPORT void PCG(CGContextResetClip)(pcg_context_ref c) {
    PCG_CALL();
    mask_unref(c->gs->mask); c->gs->mask = NULL;
    c->gs->clip = (pcg_rect){{0, 0}, {(pcg_float)c->w, (pcg_float)c->h}}; c->gs->box = c->gs->clip;
}
PCG_EXPORT void PCG(CGContextStrokeLineSegments)(pcg_context_ref c, const pcg_point *pts, size_t n) {
    PCG_CALL();
    if (!pts) return;
    PCG(CGContextBeginPath)(c);
    for (size_t i = 0; i + 1 < n; i += 2) { PCG(CGContextMoveToPoint)(c, pts[i].x, pts[i].y); PCG(CGContextAddLineToPoint)(c, pts[i + 1].x, pts[i + 1].y); }
    PCG(CGContextStrokePath)(c);
}
/* the mask is drawn into a gray picture of the context's size, which then multiplies the clip */
PCG_EXPORT void PCG(CGContextClipToMask)(pcg_context_ref c, pcg_rect rect, pcg_image_ref im) {
    PCG_CALL();
    if (!im || c->pdf) return; /* masks are not recorded in a PDF yet */
    size_t n = c->w * c->h;
    struct cmask *m = malloc(sizeof *m + n);
    if (!m) return;
    m->ref = 1;
    pcg_context_ref g = PCG(CGBitmapContextCreate)(NULL, c->w, c->h, 8, c->w, pcg_cs_named("kCGColorSpaceDeviceGray"), 0);
    if (!g) { free(m); return; }
    g->gs->ctm = c->gs->ctm; g->gs->iq = c->gs->iq;
    if (im->mask) { g->gs->fill[0] = g->gs->fill[1] = g->gs->fill[2] = 1; g->gs->gray = 1; g->gs->isgray = true; }
    PCG(CGContextDrawImage)(g, rect, im);
    const uint8_t *cov = g->data;
    for (size_t i = 0; i < n; i++) m->m[i] = c->gs->mask ? (uint8_t)(cov[i] * c->gs->mask->m[i] / 255) : cov[i];
    PCG(CGContextRelease)(g);
    c->gs->box = PCG(CGRectIntersection)(c->gs->box, PCG(CGRectApplyAffineTransform)(rect, c->gs->ctm));
    mask_unref(c->gs->mask); c->gs->mask = m;
}
PCG_EXPORT pcg_context_ref PCG(CGBitmapContextCreateWithData)(void *data, size_t width, size_t height, size_t bpc, size_t bpr, pcg_colorspace_ref cs,
                                                              pcg_bitmap_info info, void (*release)(void *info, void *data), void *release_info) {
    PCG_CALL();
    pcg_context_ref c = PCG(CGBitmapContextCreate)(data, width, height, bpc, bpr, cs, info);
    if (c && data) { c->data_release = release; c->data_info = release_info; }
    return c;
}

/* ---- transparency layers: drawing goes to an empty picture of the same format, which is composited as one object ---- */
PCG_EXPORT void PCG(CGContextBeginTransparencyLayer)(pcg_context_ref c, pcg_cf aux) {
    PCG_CALL(); (void)aux;
    if (c->pdf) { PCG(CGContextSaveGState)(c); return; }
    struct tlayer *t = malloc(sizeof *t);
    void *fresh = calloc(c->h, c->bpr);
    if (!t || !fresh) { free(t); free(fresh); return; }
    PCG(CGContextSaveGState)(c);
    t->below = c->data; t->next = c->tl; c->tl = t; c->data = fresh;
    c->gs->alpha = 1; c->gs->blend = 0; c->gs->shadow = false;
}
PCG_EXPORT void PCG(CGContextBeginTransparencyLayerWithRect)(pcg_context_ref c, pcg_rect r, pcg_cf aux) {
    PCG_CALL();
    PCG(CGContextBeginTransparencyLayer)(c, aux);
    PCG(CGContextClipToRect)(c, r);
}
PCG_EXPORT void PCG(CGContextEndTransparencyLayer)(pcg_context_ref c) {
    PCG_CALL();
    if (c->pdf) { PCG(CGContextRestoreGState)(c); return; }
    struct tlayer *t = c->tl;
    if (!t) return;
    uint8_t *top = c->data;
    c->data = t->below; c->tl = t->next; free(t);
    PCG(CGContextRestoreGState)(c);
    float A = (float)c->gs->alpha;
    if (c->gs->shadow) {
        long ox, oy;
        shadow_offset(c, &ox, &oy);
        shadow_composite(c, top + (c->model == CS_GRAY ? 0 : c->off_a), c->bpr, c->bpp, (long)c->w, (long)c->h, ox, oy, A, false);
    }
    for (size_t y = 0; y < c->h; y++)
        for (size_t x = 0; x < c->w; x++) {
            const uint8_t *s = top + y * c->bpr + x * c->bpp;
            uint8_t *d = (uint8_t *)c->data + y * c->bpr + x * c->bpp;
            unsigned cc = clipcov(c, (long)x, (long)y);
            if (!cc) continue;
            if (c->gs->blend != 0 && c->gs->blend != 17) {
                unsigned q = c->model == CS_GRAY ? rnd32(s[0] * A) : 0, fa = c->model == CS_GRAY ? c->bpp > 1 ? rnd32(s[1] * A) : 255 : rnd32(s[c->off_a] * A);
                unsigned r = c->model == CS_GRAY ? q : rnd32(s[c->off_r] * A), gn = c->model == CS_GRAY ? 0 : rnd32(s[c->off_g] * A), b = c->model == CS_GRAY ? 0 : rnd32(s[c->off_b] * A);
                composite_px(c, d, c->gs->blend, r, gn, b, fa, cc);
                continue;
            }
            if (c->model == CS_GRAY) { unsigned g = rnd32(s[0] * A), v = g + div255(d[0] * 255); d[0] = v > 255 ? 255 : v; continue; }
            unsigned a = rnd32(s[c->off_a] * A), r = rnd32(s[c->off_r] * A), g = rnd32(s[c->off_g] * A), b = rnd32(s[c->off_b] * A);
            if (cc != 255) { a = div255(a * cc); r = div255(r * cc); g = div255(g * cc); b = div255(b * cc); }
            unsigned keep = 255 - a, o;
            o = r + div255(d[c->off_r] * keep); d[c->off_r] = o > 255 ? 255 : o;
            o = g + div255(d[c->off_g] * keep); d[c->off_g] = o > 255 ? 255 : o;
            o = b + div255(d[c->off_b] * keep); d[c->off_b] = o > 255 ? 255 : o;
            o = a + div255(d[c->off_a] * keep); d[c->off_a] = o > 255 ? 255 : o;
        }
    free(top);
}

/* ---- CGLayer: a picture of the context's kind, drawn later ---- */
struct pcg_layer { PCG_OBJ_HEAD pcg_size size; pcg_context_ref ctx; };
static void layer_fin(void *o) { pcg_obj_release(((struct pcg_layer *)o)->ctx); }
static void layer_init(void) { pcg_obj_class(PCG_CLS_LAYER, "CGLayer", layer_fin, NULL); }
PCG_EXPORT pcg_layer_ref PCG(CGLayerCreateWithContext)(pcg_context_ref c, pcg_size size, pcg_cf aux) {
    PCG_CALL(); (void)aux;
    if (!c || !(size.width > 0) || !(size.height > 0)) return NULL;
    pcg_affine t = c->gs->ctm;
    pcg_float sx = hypot(t.a, t.b), sy = hypot(t.c, t.d);
    size_t w = (size_t)ceil(size.width * sx), h = (size_t)ceil(size.height * sy);
    pcg_context_ref l = PCG(CGBitmapContextCreate)(NULL, w, h, 8, 0, pcg_cs_named("kCGColorSpaceDeviceRGB"), 2 | 0x2000);
    if (!l) return NULL;
    PCG(CGContextScaleCTM)(l, sx, sy);
    l->bsx = sx; l->bsy = sy;
    layer_init();
    struct pcg_layer *y = pcg_obj_new(PCG_CLS_LAYER, sizeof *y);
    if (!y) { PCG(CGContextRelease)(l); return NULL; }
    y->size = size; y->ctx = l;
    return y;
}
PCG_EXPORT pcg_layer_ref PCG(CGLayerRetain)(pcg_layer_ref l) { PCG_CALL(); return pcg_obj_retain(l); }
PCG_EXPORT void PCG(CGLayerRelease)(pcg_layer_ref l) { PCG_CALL(); pcg_obj_release(l); }
PCG_EXPORT unsigned long PCG(CGLayerGetTypeID)(void) { PCG_CALL(); layer_init(); return pcg_obj_typeid(PCG_CLS_LAYER); }
PCG_EXPORT pcg_context_ref PCG(CGLayerGetContext)(pcg_layer_ref l) { PCG_CALL(); return l ? l->ctx : NULL; }
PCG_EXPORT pcg_size PCG(CGLayerGetSize)(pcg_layer_ref l) { PCG_CALL(); return l ? l->size : (pcg_size){0, 0}; }
PCG_EXPORT void PCG(CGContextDrawLayerInRect)(pcg_context_ref c, pcg_rect r, pcg_layer_ref l) {
    PCG_CALL();
    if (!l) return;
    pcg_image_ref im = PCG(CGBitmapContextCreateImage)(l->ctx);
    PCG(CGContextDrawImage)(c, r, im);
    PCG(CGImageRelease)(im);
}
PCG_EXPORT void PCG(CGContextDrawLayerAtPoint)(pcg_context_ref c, pcg_point p, pcg_layer_ref l) {
    PCG_CALL();
    if (l) PCG(CGContextDrawLayerInRect)(c, (pcg_rect){p, l->size}, l);
}

/* paint a path given in device space as the current fill, stroke or clip would, leaving the current path alone */
void pcg_ctx_fill(struct pcg_context *c, pcg_path_ref path) { pcg_path_ref keep = c->path; c->path = path; fill_path(c, false); c->path = keep; }
void pcg_ctx_stroke(struct pcg_context *c, pcg_path_ref path) { pcg_path_ref keep = c->path; c->path = path; stroke_current(c); c->path = keep; }
void pcg_ctx_clip(struct pcg_context *c, pcg_path_ref path) { pcg_path_ref keep = c->path; c->path = path; clip_current(c, false); c->path = keep; }
