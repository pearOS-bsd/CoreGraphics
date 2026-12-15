/* CGBitmapContext: rectangle fills, clip rectangles, CTM, gstate stack.
 * BSD-2-Clause.  Slice only: see README "Coverage". Objects are CF objects when built with PCG_USE_CF. */
#include "pcg_obj.h"
#include "pcg_cs.h"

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

static void paint(struct pcg_context *c, pcg_rect d, bool clear) {
    struct gstate *g = c->gs;
    d = quant(d);
    long x0 = (long)floor(fmax(d.origin.x, 0)), y0 = (long)floor(fmax(d.origin.y, 0));
    long x1 = (long)ceil(fmin(d.origin.x + d.size.width, (pcg_float)c->w)), y1 = (long)ceil(fmin(d.origin.y + d.size.height, (pcg_float)c->h));
    float A = clear ? 0.0f : (float)g->fill[3] * (float)g->alpha;
    float col[3] = {(float)g->fill[0], (float)g->fill[1], (float)g->fill[2]};
    if (c->model == CS_GRAY) col[0] = g->isgray ? (float)g->gray : to_gray(g->fill); /* RGB to gray */
    /* full-coverage source bytes (premultiplied) */
    unsigned fa = rnd32(A * 255.0f), fr = rnd32((col[0] * A) * 255.0f), fg = rnd32((col[1] * A) * 255.0f), fb = rnd32((col[2] * A) * 255.0f);
    for (long y = y0; y < y1; y++) {
        uint8_t *row = (uint8_t *)c->data + (size_t)y * c->bpr;
        for (long x = x0; x < x1; x++) {
            unsigned cov8 = cover8(d, x, y), cc = cover8(g->clip, x, y);
            if (cc != 255) cov8 = cov8 * cc / 255;
            pcg_float cv = coverf(d, x, y) * coverf(g->clip, x, y); /* the gray path scales with the exact area (measured) */
            if (cov8 == 0) continue;
            uint8_t *p = row + (size_t)x * c->bpp;
            /* partial coverage scales every byte, truncating (measured) */
            /* partial coverage (measured): alpha = round(A * cov8), colour = floor(c * alpha) */
            unsigned sa = cov8 == 255 ? fa : rnd32(A * (float)cov8);
            unsigned sr = cov8 == 255 ? fr : (unsigned)(col[0] * (float)sa), sg = cov8 == 255 ? fg : (unsigned)(col[1] * (float)sa), sb = cov8 == 255 ? fb : (unsigned)(col[2] * (float)sa);
            unsigned keep = g->blend == 17 ? 255 - cov8 : 255 - sa; /* weight of the destination */
            unsigned o;
            if (c->model == CS_GRAY) {
                /* gray scales by coverage with rounding (RGB truncates): measured */
                sr = cov8 == 255 ? fr : rnd32((float)(fr * cv));
                keep = 255 - (g->blend == 17 ? cov8 : cov8 == 255 ? fa : rnd32((float)(fa * cv)));
                o = sr + div255(p[0] * keep); p[0] = o > 255 ? 255 : o;
                continue;
            }
            o = sr + div255(p[c->off_r] * keep); p[c->off_r] = o > 255 ? 255 : o;
            o = sg + div255(p[c->off_g] * keep); p[c->off_g] = o > 255 ? 255 : o;
            o = sb + div255(p[c->off_b] * keep); p[c->off_b] = o > 255 ? 255 : o;
            o = sa + div255(p[c->off_a] * keep); p[c->off_a] = o > 255 ? 255 : o;
        }
    }
}
PCG_EXPORT void PCG(CGContextFillRect)(pcg_context_ref c, pcg_rect r) {
    PCG_CALL();
    pcg_affine t = c->gs->ctm;
    if (t.b != 0 || t.c != 0) return; /* rotated fills: not in the slice */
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
