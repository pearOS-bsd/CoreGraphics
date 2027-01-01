/* Smaller calls that programs and frameworks of a Mac import: content headroom (HDR), tiled images, affine transform
 * components, image queries, ColorSync spaces, the PostScript converter, conic gradients.  BSD-2-Clause.
 * Behaviour measured on macOS 26.7.2 (test/extras.inc) and read from Apple's code where the test does not show it. */
#include "pcg_ctx.h"
#include "pcg_image.h"
#include "pcg_cs.h"
#include <dlfcn.h>

#define PQ_HEADROOM (1000.0f / 203.0f) /* the reference peak over the reference white of BT.2408 */

int pcg_cs_headroom_class(pcg_colorspace_ref cs) {
    if (!cs) return 0;
    if (cs->flags & (PCG_CSF_PQ | PCG_CSF_HLG)) return 2;
    return cs->flags & PCG_CSF_EXTENDED ? 1 : 0;
}
/* measured: an extended gray image is accepted but its headroom stays unknown, and its colours answer 1 */
static bool extended_gray(pcg_colorspace_ref cs) { return cs->model == PCG_CS_GRAY && pcg_cs_headroom_class(cs) == 1; }
float pcg_cs_default_headroom(pcg_colorspace_ref cs) {
    int k = pcg_cs_headroom_class(cs);
    return k == 0 ? 1.0f : k == 1 ? 0.0f : PQ_HEADROOM;
}
/* a headroom is 0 (unknown: the space's default) or at least 1 */
static bool headroom_ok(float h) { return h == 0 || h >= 1; }

/* ---- images ---- */
PCG_EXPORT float PCG(CGImageGetContentHeadroom)(pcg_image_ref i) {
    PCG_CALL();
    if (!i || !i->cs) return 0;
    if (extended_gray(i->cs)) return 0;
    return i->has_headroom && pcg_cs_headroom_class(i->cs) ? i->headroom : pcg_cs_default_headroom(i->cs);
}
static void set_headroom(pcg_image_ref i, float h) {
    struct pcg_image *m = (struct pcg_image *)i;
    m->headroom = h ? h : pcg_cs_default_headroom(i->cs); m->has_headroom = true;
}
PCG_EXPORT pcg_image_ref PCG(CGImageCreateCopyWithContentHeadroom)(float h, pcg_image_ref src) {
    PCG_CALL();
    if (!src || !headroom_ok(h) || !pcg_cs_headroom_class(src->cs)) return NULL;
    pcg_image_ref i = PCG(CGImageCreateWithImageInRect)(src, (pcg_rect){{0, 0}, {(pcg_float)src->w, (pcg_float)src->h}});
    if (i) set_headroom(i, h);
    return i;
}
PCG_EXPORT pcg_image_ref PCG(CGImageCreateWithContentHeadroom)(float h, size_t w, size_t height, size_t bpc, size_t bpp, size_t bpr,
        pcg_colorspace_ref cs, pcg_bitmap_info info, pcg_provider_ref prov, const pcg_float *decode, bool interp, int intent) {
    PCG_CALL();
    if (!headroom_ok(h) || !pcg_cs_headroom_class(cs)) return NULL;
    pcg_image_ref i = PCG(CGImageCreate)(w, height, bpc, bpp, bpr, cs, info, prov, decode, interp, intent);
    if (i) set_headroom(i, h);
    return i;
}
PCG_EXPORT uint32_t PCG(CGImageGetByteOrderInfo)(pcg_image_ref i) { PCG_CALL(); return i ? i->info & 0x7000 : 0; }
PCG_EXPORT uint32_t PCG(CGImageGetPixelFormatInfo)(pcg_image_ref i) { PCG_CALL(); return i ? i->info & 0xF0000 : 0; }
/* images made in memory carry no type identifier; only ImageIO sets one */
PCG_EXPORT pcg_cf PCG(CGImageGetUTType)(pcg_image_ref i) { PCG_CALL(); (void)i; return NULL; }
PCG_EXPORT pcg_image_ref PCG(CGImageCreateWithMaskingColors)(pcg_image_ref src, const pcg_float *comps) {
    PCG_CALL();
    if (!src || !comps || src->mask || src->clip || (src->info & 0x1F) == 1 || (src->info & 0x1F) == 2 || (src->info & 0x1F) == 3 || (src->info & 0x1F) == 4)
        return NULL; /* measured: an image with alpha cannot be colour keyed */
    pcg_image_ref i = PCG(CGImageCreateWithImageInRect)(src, (pcg_rect){{0, 0}, {(pcg_float)src->w, (pcg_float)src->h}});
    if (!i) return NULL;
    struct pcg_image *m = (struct pcg_image *)i;
    size_t n = (size_t)src->cs->ncomp * 2;
    m->keys = malloc(n * sizeof *m->keys);
    if (m->keys) memcpy(m->keys, comps, n * sizeof *m->keys);
    return i;
}

/* ---- colours and contexts ---- */
PCG_EXPORT pcg_color_ref PCG(CGColorCreateWithContentHeadroom)(float h, pcg_colorspace_ref cs, pcg_float r, pcg_float g, pcg_float b, pcg_float a) {
    PCG_CALL();
    if (!cs || cs->ncomp != 3 || (h != 0 && h < 1) || (h > 1 && !pcg_cs_headroom_class(cs))) return NULL;
    pcg_float v[4] = {r, g, b, a};
    pcg_color_ref c = PCG(CGColorCreate)(cs, v);
    if (c) { c->headroom = h ? h : pcg_cs_default_headroom(cs); c->has_headroom = true; }
    return c;
}
PCG_EXPORT float PCG(CGColorGetContentHeadroom)(pcg_color_ref c) {
    PCG_CALL();
    if (!c) return 0;
    if (extended_gray(c->cs)) return 1;
    return c->has_headroom && pcg_cs_headroom_class(c->cs) ? c->headroom : pcg_cs_default_headroom(c->cs);
}
PCG_EXPORT bool PCG(CGContextSetEDRTargetHeadroom)(pcg_context_ref c, float h) {
    PCG_CALL();
    if (!c || !pcg_cs_headroom_class(c->cs)) return false;
    c->edr = h > 0 ? (h < 1 ? 1 : h) : 0; c->has_edr = true;
    return true;
}
PCG_EXPORT float PCG(CGContextGetEDRTargetHeadroom)(pcg_context_ref c) {
    PCG_CALL();
    return !c ? 0 : c->has_edr ? c->edr : pcg_cs_default_headroom(c->cs);
}
/* the intent is used by colour conversions, which here are all relative colorimetric */
PCG_EXPORT void PCG(CGContextSetRenderingIntent)(pcg_context_ref c, int intent) { PCG_CALL(); (void)c; (void)intent; }

static void set_cmyk(pcg_context_ref c, pcg_float cy, pcg_float m, pcg_float y, pcg_float k, pcg_float a, bool stroke) {
    pcg_colorspace_ref cs = PCG(CGColorSpaceCreateDeviceCMYK)();
    pcg_float v[5] = {cy, m, y, k, a};
    for (int i = 0; i < 5; i++) v[i] = v[i] < 0 ? 0 : v[i] > 1 ? 1 : v[i];
    pcg_color_ref col = PCG(CGColorCreate)(cs, v);
    if (stroke) PCG(CGContextSetStrokeColorWithColor)(c, col); else PCG(CGContextSetFillColorWithColor)(c, col);
    PCG(CGColorRelease)(col); PCG(CGColorSpaceRelease)(cs);
}
PCG_EXPORT void PCG(CGContextSetCMYKFillColor)(pcg_context_ref c, pcg_float cy, pcg_float m, pcg_float y, pcg_float k, pcg_float a) {
    PCG_CALL(); set_cmyk(c, cy, m, y, k, a, false);
}
PCG_EXPORT void PCG(CGContextSetCMYKStrokeColor)(pcg_context_ref c, pcg_float cy, pcg_float m, pcg_float y, pcg_float k, pcg_float a) {
    PCG_CALL(); set_cmyk(c, cy, m, y, k, a, true);
}

/* whether the point (in user space) is painted by the current path in the given drawing mode */
PCG_EXPORT bool PCG(CGContextPathContainsPoint)(pcg_context_ref c, pcg_point p, int mode) {
    PCG_CALL();
    if (!c || !c->path) return false;
    bool eo = mode == 1 || mode == 4, fill = mode != 2, stroke = mode >= 2;
    if (fill && PCG(CGPathContainsPoint)(c->path, NULL, PCG(CGPointApplyAffineTransform)(p, c->gs->ctm), eo)) return true;
    if (!stroke) return false;
    pcg_affine inv = PCG(CGAffineTransformInvert)(c->gs->ctm);
    pcg_path_ref user = PCG(CGPathCreateCopyByTransformingPath)(c->path, &inv);
    pcg_path_ref out = PCG(CGPathCreateCopyByStrokingPath)(user, NULL, c->gs->lw, c->gs->cap, c->gs->join, c->gs->miter);
    bool in = out && PCG(CGPathContainsPoint)(out, NULL, p, false);
    PCG(CGPathRelease)(out); PCG(CGPathRelease)(user);
    return in;
}

/* the image repeated over the whole clip; the given rectangle is one of the tiles */
PCG_EXPORT void PCG(CGContextDrawTiledImage)(pcg_context_ref c, pcg_rect r, pcg_image_ref im) {
    PCG_CALL();
    if (!c || !im) return;
    r = PCG(CGRectStandardize)(r);
    if (r.size.width <= 0 || r.size.height <= 0) return;
    pcg_rect clip = PCG(CGContextGetClipBoundingBox)(c);
    if (PCG(CGRectIsNull)(clip) || clip.size.width <= 0 || clip.size.height <= 0) return;
    pcg_affine t = c->gs->ctm;
    /* measured: on an upright context the tiles start on a whole device pixel */
    if (!c->pdf && t.b == 0 && t.c == 0 && t.a != 0 && t.d != 0) {
        r.origin.x = (floor(t.a * r.origin.x + t.tx + 0.5) - t.tx) / t.a;
        r.origin.y = (floor(t.d * r.origin.y + t.ty + 0.5) - t.ty) / t.d;
    }
    double w = r.size.width, h = r.size.height;
    double i0 = floor((clip.origin.x - r.origin.x) / w), i1 = ceil((clip.origin.x + clip.size.width - r.origin.x) / w);
    double j0 = floor((clip.origin.y - r.origin.y) / h), j1 = ceil((clip.origin.y + clip.size.height - r.origin.y) / h);
    if ((i1 - i0) * (j1 - j0) > 1e6) return; /* tiles far below a pixel */
    bool noaa = c->gs->noaa;
    if (!c->pdf) c->gs->noaa = true; /* each pixel centre belongs to one tile: no seams between turned tiles */
    for (double j = j0; j < j1; j++)
        for (double i = i0; i < i1; i++)
            PCG(CGContextDrawImage)(c, (pcg_rect){{r.origin.x + i * w, r.origin.y + j * h}, {w, h}}, im);
    c->gs->noaa = noaa;
}

/* the gradient's colour at location s, premultiplied, as 16 bit table values (255 is 0xff00) */
static void conic_entry(const struct pcg_gradient *g, int nc, double s, unsigned *e) {
    s = s < 0 ? 0 : s > 1 ? 1 : s;
    size_t k = 0;
    while (k + 1 < g->n && s >= g->loc[k + 1]) k++;
    size_t k1 = k + 1 < g->n ? k + 1 : k;
    double span = g->loc[k1] - g->loc[k], f = span > 0 ? (s - g->loc[k]) / span : 0;
    f = f < 0 ? 0 : f > 1 ? 1 : f;
    const pcg_float *a = g->comp + k * ((size_t)g->ncomp + 1), *b = g->comp + k1 * ((size_t)g->ncomp + 1);
    double al = a[g->ncomp] + (b[g->ncomp] - a[g->ncomp]) * f;
    for (int q = 0; q < nc; q++) e[q] = (unsigned)((a[q] + (b[q] - a[q]) * f) * al * 65280 + 0.5);
    e[nc] = (unsigned)(al * 65280 + 0.5);
}

/* the colour turns around the centre: location 0 at the given angle, growing counterclockwise in user space.
 * Measured on macOS 26.7.2 and read from CoreGraphics (ripc_DrawShading, RGBA32_shade_conic_RGB):
 * the function is sampled into a table of n steps, n + 2 = the circle through the farthest corner of the
 * painted pixels rounded up to 32 (288 to 4096; measured, the sizing code was not followed to the end);
 * an angle looks up one step ahead; the last two steps before the seam blend from the last colour to the
 * first; pixels are dithered with the gradient matrix. */
PCG_EXPORT void PCG(CGContextDrawConicGradient)(pcg_context_ref c, pcg_gradient_ref g, pcg_point center, pcg_float angle) {
    PCG_CALL();
    if (!c || !g || !g->n || c->pdf) return;
    pcg_affine t = c->gs->ctm;
    if (t.a * t.d - t.b * t.c == 0) return;
    pcg_rect clip = PCG(CGContextGetClipBoundingBox)(c);
    if (PCG(CGRectIsNull)(clip)) return;
    pcg_rect d = PCG(CGRectIntersection)(PCG(CGRectIntegral)(PCG(CGRectApplyAffineTransform)(clip, t)),
                                         (pcg_rect){{0, 0}, {(pcg_float)c->w, (pcg_float)c->h}});
    if (PCG(CGRectIsNull)(d) || d.size.width < 1 || d.size.height < 1) return;
    size_t w = (size_t)d.size.width, h = (size_t)d.size.height;
    int nc = g->cs->model == PCG_CS_GRAY ? 1 : 3;
    size_t bpp = (size_t)nc + 1;
    uint8_t *px = malloc(w * h * bpp);
    if (!px) return;
    pcg_point dc = PCG(CGPointApplyAffineTransform)(center, t);
    double rx = fmax(fabs(dc.x - d.origin.x), fabs(dc.x - d.origin.x - d.size.width));
    double ry = fmax(fabs(dc.y - d.origin.y), fabs(dc.y - d.origin.y - d.size.height));
    double circle = ceil(2 * M_PI * hypot(rx, ry)) + 2;
    int count = circle > 4096 ? 4096 : circle < 288 ? 288 : (((int)circle + 31) & ~31);
    /* Apple keeps the table with the gradient: a later, smaller drawing uses the larger one it finds */
    if (count > g->conic_count) g->conic_count = count;
    int n = g->conic_count - 2;
    pcg_affine inv = PCG(CGAffineTransformInvert)(t);
    /* device y goes down: the first row made here is the lowest one of the context */
    long left = (long)d.origin.x, bottom = (long)(d.origin.y + d.size.height) - 1;
    for (size_t y = 0; y < h; y++)
        for (size_t x = 0; x < w; x++) {
            pcg_point p = PCG(CGPointApplyAffineTransform)((pcg_point){d.origin.x + x + 0.5, d.origin.y + d.size.height - y - 0.5}, inv);
            float turn = (atan2f((float)(p.y - center.y), (float)(p.x - center.x)) - (float)angle) * (float)(1 / (2 * M_PI));
            turn -= floorf(turn);
            float pos = turn * n;
            unsigned e0[4], e1[4], weight;
            if (pos > n - 2) {
                conic_entry(g, nc, 1, e0); conic_entry(g, nc, 0, e1);
                weight = (unsigned)((pos - (n - 2)) * 0.5f * 255 + 0.5f);
            } else {
                float at = pos + 0.5f, i = floorf(at);
                conic_entry(g, nc, (i + 0.5f) / n, e0); conic_entry(g, nc, (ceilf(at) + 0.5f) / n, e1);
                weight = (unsigned)((at - i) * 255 + 0.5f);
            }
            if (weight > 255) weight = 255;
            unsigned dither = pcg_dither16[((long)h - 1 - (long)y) & 15][x & 15] - 1u;
            uint8_t *o = px + (y * w + x) * bpp;
            for (int q = 0; q <= nc; q++) o[q] = (uint8_t)((((e0[q] * (255 - weight) + e1[q] * weight) >> 8) + dither) >> 8);
        }
    pcg_provider_ref prov = PCG(CGDataProviderCreateWithData)(NULL, px, w * h * bpp, NULL);
    pcg_image_ref im = PCG(CGImageCreate)(w, h, 8, 8 * bpp, w * bpp, g->cs, 1 /* premultiplied last */, prov, NULL, false, 0);
    if (im) {
        PCG(CGContextSaveGState)(c);
        PCG(CGContextConcatCTM)(c, inv); /* draw in device space */
        PCG(CGContextDrawImage)(c, d, im);
        PCG(CGContextRestoreGState)(c);
    }
    PCG(CGImageRelease)(im); PCG(CGDataProviderRelease)(prov); free(px);
}

/* Measured: a standard range picture is drawn only with the default method; a PQ or HLG one also with the reference
 * white method (2), as a plain drawing.  Methods with tone curves of their own (3, 5 on HDR pictures) are not here:
 * the call answers false and draws nothing. */
PCG_EXPORT bool PCG(CGContextDrawImageApplyingToneMapping)(pcg_context_ref c, pcg_rect r, pcg_image_ref im, uint32_t method, pcg_cf options) {
    PCG_CALL();
    (void)options;
    if (!c || !im) return false;
    if (method != 0 && !(method == 2 && pcg_cs_headroom_class(im->cs) == 2)) return false;
    PCG(CGContextDrawImage)(c, r, im);
    return true;
}

/* ATS font references are the only platform fonts there ever were; there is no ATS, so no reference is valid */
PCG_EXPORT struct CGFont *PCG(CGFontCreateWithPlatformFont)(void *reference) {
    PCG_CALL();
    (void)reference;
    return NULL;
}

/* ---- affine transform components ---- */
PCG_EXPORT pcg_components PCG(CGAffineTransformDecompose)(pcg_affine t) {
    PCG_CALL();
    double rot = atan2(t.b, t.a), s = sin(rot), c = cos(rot);
    double sx = fabs(s) > fabs(c) ? t.b / s : t.a / c, sy = t.d * c - t.c * s, div = sy;
    if (sy < 0) { sx = -sx; sy = -sy; rot -= copysign(M_PI, rot); }
    /* Apple divides by the value from before the sign change */
    double shear = div != 0 ? (t.d * s + t.c * c) / div : 0;
    return (pcg_components){{sx, sy}, shear, rot, {t.tx, t.ty}};
}
PCG_EXPORT pcg_affine PCG(CGAffineTransformMakeWithComponents)(pcg_components k) {
    PCG_CALL();
    double s = sin(k.rotation), c = cos(k.rotation), sx = k.scale.width, sy = k.scale.height, sh = k.horizontalShear * sy;
    return (pcg_affine){sx * c, sx * s, sh * c - sy * s, sh * s + sy * c, k.translation.dx, k.translation.dy};
}

/* the user's info of a callback provider; a provider over plain bytes answers something of its own */
PCG_EXPORT void *PCG(CGDataProviderGetInfo)(pcg_provider_ref p) {
    PCG_CALL();
    return !p ? NULL : p->kind == PCG_PROV_PLAIN ? (void *)&p->info : p->info;
}

PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateCopyWithStandardRange)(pcg_colorspace_ref cs) {
    PCG_CALL();
    static const char *const map[][2] = {
        {"kCGColorSpaceExtendedSRGB", "kCGColorSpaceSRGB"}, {"kCGColorSpaceExtendedLinearSRGB", "kCGColorSpaceLinearSRGB"},
        {"kCGColorSpaceExtendedDisplayP3", "kCGColorSpaceDisplayP3"}, {"kCGColorSpaceExtendedLinearDisplayP3", "kCGColorSpaceLinearDisplayP3"},
        {"kCGColorSpaceExtendedGray", "kCGColorSpaceGenericGrayGamma2_2"}, {"kCGColorSpaceExtendedLinearGray", "kCGColorSpaceLinearGray"}};
    if (!cs) return NULL;
    for (size_t i = 0; i < sizeof map / sizeof *map; i++)
        if (!strcmp(cs->name, map[i][0])) return PCG(CGColorSpaceRetain)(pcg_cs_named(map[i][1]));
    return PCG(CGColorSpaceRetain)(cs);
}
#ifdef PCG_USE_CF
/* a ColorSync profile is read through ColorSync, when the system has it */
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateWithColorSyncProfile)(pcg_cf profile, pcg_cf options) {
    PCG_CALL(); (void)options;
    static CFDataRef (*copy)(CFTypeRef, CFErrorRef *);
    if (!copy) *(void **)&copy = dlsym(RTLD_DEFAULT, "ColorSyncProfileCopyData");
    CFDataRef d = profile && copy ? copy(profile, NULL) : NULL;
    if (!d) return NULL;
    pcg_colorspace_ref cs = PCG(CGColorSpaceCreateWithICCData)(d);
    CFRelease(d);
    return cs;
}
/* the old name of the same call */
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateWithPlatformColorSpace)(const void *profile) {
    PCG_CALL(); return PCG(CGColorSpaceCreateWithColorSyncProfile)((pcg_cf)profile, NULL);
}
#endif
/* a gradient states the headroom of its colour space: 1 for standard range, 0 (unknown) for extended range */
PCG_EXPORT float PCG(CGGradientGetContentHeadroom)(pcg_gradient_ref g) {
    PCG_CALL(); return g ? pcg_cs_default_headroom(((struct pcg_gradient *)g)->cs) : 0;
}

/* ---- the PostScript converter: macOS no longer converts PostScript; it reports success and writes nothing ---- */
struct pcg_psconverter { PCG_OBJ_HEAD void *info; pcg_ps_callbacks cb; };
static void ps_fin(void *o) { struct pcg_psconverter *p = o; if (p->cb.releaseInfo) p->cb.releaseInfo(p->info); }
static void ps_init(void) { pcg_obj_class(PCG_CLS_PSCONVERTER, "CGPSConverter", ps_fin, NULL); }
PCG_EXPORT struct pcg_psconverter *PCG(CGPSConverterCreate)(void *info, const pcg_ps_callbacks *cb, pcg_cf options) {
    PCG_CALL(); (void)options; ps_init();
    struct pcg_psconverter *p = pcg_obj_new(PCG_CLS_PSCONVERTER, sizeof *p);
    if (p) { p->info = info; if (cb) p->cb = *cb; }
    return p;
}
PCG_EXPORT bool PCG(CGPSConverterConvert)(struct pcg_psconverter *p, pcg_provider_ref in, pcg_data_consumer_ref out, pcg_cf info) {
    PCG_CALL(); (void)in; (void)out; (void)info;
    if (!p) return false;
    if (p->cb.beginDocument) p->cb.beginDocument(p->info);
    if (p->cb.endDocument) p->cb.endDocument(p->info, true);
    return true;
}
PCG_EXPORT bool PCG(CGPSConverterAbort)(struct pcg_psconverter *p) { PCG_CALL(); (void)p; return false; }
PCG_EXPORT bool PCG(CGPSConverterIsConverting)(struct pcg_psconverter *p) { PCG_CALL(); (void)p; return false; }
PCG_EXPORT unsigned long PCG(CGPSConverterGetTypeID)(void) { PCG_CALL(); ps_init(); return pcg_obj_typeid(PCG_CLS_PSCONVERTER); }
