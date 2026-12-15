/* Differential test: the same calls, printed exactly (%a), once against Apple's CoreGraphics and once against ours.
 * Build -DPCG_APPLE_TEST on macOS (Apple SDK headers); otherwise against pcg.h.  BSD-2-Clause. */
#include "api.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#ifdef PCG_APPLE_TEST
#include <dlfcn.h>
#endif

static void pd(const char *tag, double v) { printf("%s %a\n", tag, v); }
static void pp(const char *tag, CGPoint p) { printf("%s %a %a\n", tag, p.x, p.y); }
static void ps(const char *tag, CGSize s) { printf("%s %a %a\n", tag, s.width, s.height); }
static void pr(const char *tag, CGRect r) { printf("%s %a %a %a %a\n", tag, r.origin.x, r.origin.y, r.size.width, r.size.height); }
static void pb(const char *tag, int b) { printf("%s %d\n", tag, b); }
static void pt(const char *tag, CGAffineTransform t) { printf("%s %a %a %a %a %a %a\n", tag, t.a, t.b, t.c, t.d, t.tx, t.ty); }

static const CGRect rects[] = {
    {{0, 0}, {10, 10}}, {{5, 5}, {10, 10}}, {{10, 0}, {10, 10}}, {{2, 3}, {-4, -6}}, {{1.5, 2.5}, {3.25, 4.75}},
    {{0, 0}, {0, 0}}, {{3, 3}, {0, 5}}, {{-7.5, -2.25}, {1e3, 2e3}}, {{1, 1}, {1e-300, 1}}, {{0.1, 0.2}, {0.3, 0.7}},
    {{100, 100}, {1, 1}}, {{-5, -5}, {20, 20}}, {{3, 3}, {2, 2}},
};
#define NR (int)(sizeof rects / sizeof *rects)
static const CGPoint pts[] = {{0, 0}, {5, 5}, {10, 10}, {10, 0}, {-1, 2}, {9.999, 3}, {1.5, 2.5}, {0.1, 0.7}};
#define NP (int)(sizeof pts / sizeof *pts)

static void geometry(void) {
    CGRect special[] = {CGRectNull, CGRectInfinite, CGRectZero};
    char tag[96];
    for (int i = 0; i < 3; i++) {
        CGRect r = special[i];
        sprintf(tag, "special%d.isnull", i); pb(tag, CGRectIsNull(r));
        sprintf(tag, "special%d.isinf", i); pb(tag, CGRectIsInfinite(r));
        sprintf(tag, "special%d.isempty", i); pb(tag, CGRectIsEmpty(r));
        sprintf(tag, "special%d.std", i); pr(tag, CGRectStandardize(r));
        sprintf(tag, "special%d.integral", i); pr(tag, CGRectIntegral(r));
        sprintf(tag, "special%d.inset", i); pr(tag, CGRectInset(r, 1, 1));
        sprintf(tag, "special%d.offset", i); pr(tag, CGRectOffset(r, 1, 1));
        sprintf(tag, "special%d.minx", i); pd(tag, CGRectGetMinX(r));
        sprintf(tag, "special%d.maxx", i); pd(tag, CGRectGetMaxX(r));
        sprintf(tag, "special%d.width", i); pd(tag, CGRectGetWidth(r));
    }
    pb("infinite.contains.p", CGRectContainsPoint(CGRectInfinite, CGPointMake(1e300, -1e300)));
    pr("infinite.union", CGRectUnion(CGRectInfinite, rects[0]));
    pr("infinite.intersection", CGRectIntersection(CGRectInfinite, rects[1]));
    pr("null.union", CGRectUnion(CGRectNull, rects[1]));
    pr("null.intersection", CGRectIntersection(CGRectNull, rects[1]));
    pb("null.intersects", CGRectIntersectsRect(CGRectNull, rects[1]));
    pb("null.contains", CGRectContainsRect(rects[1], CGRectNull));
    pb("null.eq", CGRectEqualToRect(CGRectNull, CGRectNull));
    for (int i = 0; i < NR; i++) {
        CGRect r = rects[i];
        sprintf(tag, "r%d.std", i); pr(tag, CGRectStandardize(r));
        sprintf(tag, "r%d.minx", i); pd(tag, CGRectGetMinX(r));
        sprintf(tag, "r%d.miny", i); pd(tag, CGRectGetMinY(r));
        sprintf(tag, "r%d.maxx", i); pd(tag, CGRectGetMaxX(r));
        sprintf(tag, "r%d.maxy", i); pd(tag, CGRectGetMaxY(r));
        sprintf(tag, "r%d.midx", i); pd(tag, CGRectGetMidX(r));
        sprintf(tag, "r%d.midy", i); pd(tag, CGRectGetMidY(r));
        sprintf(tag, "r%d.w", i); pd(tag, CGRectGetWidth(r));
        sprintf(tag, "r%d.h", i); pd(tag, CGRectGetHeight(r));
        sprintf(tag, "r%d.isnull", i); pb(tag, CGRectIsNull(r));
        sprintf(tag, "r%d.isempty", i); pb(tag, CGRectIsEmpty(r));
        sprintf(tag, "r%d.isinf", i); pb(tag, CGRectIsInfinite(r));
        sprintf(tag, "r%d.integral", i); pr(tag, CGRectIntegral(r));
        sprintf(tag, "r%d.inset+", i); pr(tag, CGRectInset(r, 0.75, 1.25));
        sprintf(tag, "r%d.inset-", i); pr(tag, CGRectInset(r, -2, -3));
        sprintf(tag, "r%d.inset.big", i); pr(tag, CGRectInset(r, 100, 100));
        sprintf(tag, "r%d.offset", i); pr(tag, CGRectOffset(r, 1.5, -2.5));
        for (int k = 0; k < 4; k++) {
            CGRect s, m;
            CGRectDivide(r, &s, &m, 3.5, (CGRectEdge)k);
            sprintf(tag, "r%d.div%d.slice", i, k); pr(tag, s);
            sprintf(tag, "r%d.div%d.rem", i, k); pr(tag, m);
            CGRectDivide(r, &s, &m, 1e9, (CGRectEdge)k);
            sprintf(tag, "r%d.divbig%d.slice", i, k); pr(tag, s);
            sprintf(tag, "r%d.divbig%d.rem", i, k); pr(tag, m);
            CGRectDivide(r, &s, &m, -1, (CGRectEdge)k);
            sprintf(tag, "r%d.divneg%d.slice", i, k); pr(tag, s);
            sprintf(tag, "r%d.divneg%d.rem", i, k); pr(tag, m);
        }
        for (int j = 0; j < NR; j++) {
            CGRect q = rects[j];
            sprintf(tag, "r%d.r%d.union", i, j); pr(tag, CGRectUnion(r, q));
            sprintf(tag, "r%d.r%d.inter", i, j); pr(tag, CGRectIntersection(r, q));
            sprintf(tag, "r%d.r%d.intersects", i, j); pb(tag, CGRectIntersectsRect(r, q));
            sprintf(tag, "r%d.r%d.contains", i, j); pb(tag, CGRectContainsRect(r, q));
            sprintf(tag, "r%d.r%d.eq", i, j); pb(tag, CGRectEqualToRect(r, q));
        }
        for (int j = 0; j < NP; j++) {
            sprintf(tag, "r%d.p%d.contains", i, j); pb(tag, CGRectContainsPoint(r, pts[j]));
        }
    }
    for (int i = 0; i < NP; i++)
        for (int j = 0; j < NP; j++) {
            sprintf(tag, "p%d.p%d.eq", i, j); pb(tag, CGPointEqualToPoint(pts[i], pts[j]));
            sprintf(tag, "s%d.s%d.eq", i, j); pb(tag, CGSizeEqualToSize(CGSizeMake(pts[i].x, pts[i].y), CGSizeMake(pts[j].x, pts[j].y)));
        }
}

static const CGAffineTransform xf[] = {
    {1, 0, 0, 1, 0, 0}, {1, 0, 0, 1, 10, -5}, {2, 0, 0, 3, 0, 0}, {0, 1, -1, 0, 0, 0}, {1.5, 0.25, -0.75, 2, 3, 4},
    {0.1, 0.2, 0.3, 0.4, 0.5, 0.6}, {1, 2, 2, 4, 1, 1}, {1e-10, 0, 0, 1e-10, 0, 0}, {1e-160, 0, 0, 1e-160, 0, 0},
    {-1, 0, 0, 1, 100, 0}, {0.8660254037844386, 0.5, -0.5, 0.8660254037844386, 7, 9}, {1e8, 3, 5, 1e-8, 1, 2},
};
#define NX (int)(sizeof xf / sizeof *xf)

static void affine(void) {
    char tag[96];
    pt("identity", CGAffineTransformIdentity);
    pt("make", CGAffineTransformMake(1, 2, 3, 4, 5, 6));
    pt("maketrans", CGAffineTransformMakeTranslation(3.5, -2));
    pt("makescale", CGAffineTransformMakeScale(2, -0.5));
    double angles[] = {0, 0.5, -1.25, 3.14159265358979323846, 3.14159265358979323846 / 2, 3.14159265358979323846 / 4, 1e6, 100};
    for (int i = 0; i < 8; i++) {
        sprintf(tag, "makerot%d", i); pt(tag, CGAffineTransformMakeRotation(angles[i]));
    }
    for (int i = 0; i < NX; i++) {
        CGAffineTransform t = xf[i];
        sprintf(tag, "x%d.isid", i); pb(tag, CGAffineTransformIsIdentity(t));
        sprintf(tag, "x%d.invert", i); pt(tag, CGAffineTransformInvert(t));
        sprintf(tag, "x%d.translate", i); pt(tag, CGAffineTransformTranslate(t, 3, -4));
        sprintf(tag, "x%d.scale", i); pt(tag, CGAffineTransformScale(t, 2, 0.5));
        sprintf(tag, "x%d.rotate", i); pt(tag, CGAffineTransformRotate(t, 0.7));
        for (int j = 0; j < NX; j++) {
            sprintf(tag, "x%d.x%d.concat", i, j); pt(tag, CGAffineTransformConcat(t, xf[j]));
            sprintf(tag, "x%d.x%d.eq", i, j); pb(tag, CGAffineTransformEqualToTransform(t, xf[j]));
        }
        for (int j = 0; j < NP; j++) {
            sprintf(tag, "x%d.p%d.apply", i, j); pp(tag, CGPointApplyAffineTransform(pts[j], t));
            sprintf(tag, "x%d.s%d.apply", i, j); ps(tag, CGSizeApplyAffineTransform(CGSizeMake(pts[j].x, pts[j].y), t));
        }
        for (int j = 0; j < NR; j++) {
            sprintf(tag, "x%d.r%d.apply", i, j); pr(tag, CGRectApplyAffineTransform(rects[j], t));
        }
        sprintf(tag, "x%d.null.apply", i); pr(tag, CGRectApplyAffineTransform(CGRectNull, t));
        sprintf(tag, "x%d.inf.apply", i); pr(tag, CGRectApplyAffineTransform(CGRectInfinite, t));
    }
}

/* ---- pixels ---- */
static void dump(const char *tag, CGContextRef c) {
    size_t w = CGBitmapContextGetWidth(c), h = CGBitmapContextGetHeight(c), bpr = CGBitmapContextGetBytesPerRow(c);
    size_t bpp = CGBitmapContextGetBitsPerPixel(c) / 8;
    unsigned char *d = CGBitmapContextGetData(c);
    for (size_t y = 0; y < h; y++) {
        printf("%s.row%zu ", tag, y);
        for (size_t x = 0; x < w * bpp; x++) printf("%02x", d[y * bpr + x]);
        printf("\n");
    }
}
static CGContextRef mk(size_t w, size_t h, int gray, CGBitmapInfo info) {
    CGColorSpaceRef cs = gray ? CGColorSpaceCreateDeviceGray() : CGColorSpaceCreateDeviceRGB();
    CGContextRef c = CGBitmapContextCreate(NULL, w, h, 8, 0, cs, info);
    CGColorSpaceRelease(cs);
    return c;
}
static void pixels(void) {
    char tag[96];
    CGBitmapInfo fmts[] = {kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little, kCGImageAlphaPremultipliedLast,
                           kCGImageAlphaPremultipliedFirst, kCGImageAlphaNoneSkipFirst | kCGBitmapByteOrder32Little,
                           kCGImageAlphaNoneSkipLast, kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big,
                           kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Big, kCGImageAlphaNoneSkipFirst};
    for (int f = 0; f < 8; f++) {
        CGContextRef c = mk(6, 4, 0, fmts[f]);
        sprintf(tag, "fmt%d.create", f); pb(tag, c != NULL);
        if (!c) continue;
        sprintf(tag, "fmt%d.bpr", f); pd(tag, (double)CGBitmapContextGetBytesPerRow(c));
        CGContextSetRGBFillColor(c, 1, 0.5, 0.25, 1);
        CGContextFillRect(c, CGRectMake(1, 1, 3, 2));
        CGContextSetRGBFillColor(c, 0, 0, 1, 0.5);
        CGContextFillRect(c, CGRectMake(2, 0, 3, 3));
        sprintf(tag, "fmt%d", f); dump(tag, c);
        CGContextRelease(c);
    }
    /* unsupported combinations */
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    pb("unsup.nonpremul", CGBitmapContextCreate(NULL, 4, 4, 8, 0, rgb, kCGImageAlphaNone) != NULL);
    pb("unsup.bpc16", CGBitmapContextCreate(NULL, 4, 4, 16, 0, rgb, kCGImageAlphaPremultipliedLast) != NULL);
    pb("unsup.zero", CGBitmapContextCreate(NULL, 0, 4, 8, 0, rgb, kCGImageAlphaPremultipliedLast) != NULL);
    CGColorSpaceRelease(rgb);
    /* color and alpha sweeps: single pixel, fill over transparent, over opaque white */
    for (int lvl = 0; lvl <= 255; lvl += 5) {
        for (int al = 0; al <= 10; al++) {
            CGContextRef c = mk(2, 1, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
            double v = lvl / 255.0, a = al / 10.0;
            CGContextSetRGBFillColor(c, v, 1 - v, v * 0.5, a);
            CGContextFillRect(c, CGRectMake(0, 0, 1, 1));
            CGContextSetRGBFillColor(c, 1, 1, 1, 1);
            CGContextFillRect(c, CGRectMake(1, 0, 1, 1));
            CGContextSetRGBFillColor(c, v, 1 - v, v * 0.5, a);
            CGContextFillRect(c, CGRectMake(1, 0, 1, 1));
            sprintf(tag, "sweep.%d.%d", lvl, al); dump(tag, c);
            CGContextRelease(c);
        }
    }
    /* fractional edges */
    double fr[][4] = {{0.5, 0.5, 2, 2}, {0.25, 0.75, 3.5, 1.1}, {1.0 / 3, 1.0 / 3, 2.5, 2.5}, {0.1, 0.1, 0.8, 0.8}, {1, 1, 0.3, 2},
                      {-1.5, -1.5, 4, 4}, {2.99, 0, 0.02, 4}, {0, 0, 8, 6}, {3, 3, -2, -2}, {1.5, 1.5, 0, 3}};
    for (int i = 0; i < 10; i++) {
        CGContextRef c = mk(8, 6, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        CGContextSetRGBFillColor(c, 0.2, 0.6, 1, 1);
        CGContextFillRect(c, CGRectMake(fr[i][0], fr[i][1], fr[i][2], fr[i][3]));
        sprintf(tag, "frac%d", i); dump(tag, c);
        CGContextRelease(c);
    }
    /* clip, ctm, gstate, clear, blend */
    {
        CGContextRef c = mk(8, 6, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        CGContextSetRGBFillColor(c, 1, 0, 0, 1);
        CGContextFillRect(c, CGRectMake(0, 0, 8, 6));
        CGContextSaveGState(c);
        CGContextClipToRect(c, CGRectMake(2, 1, 4, 3));
        CGContextSetRGBFillColor(c, 0, 1, 0, 0.5);
        CGContextFillRect(c, CGRectMake(0, 0, 8, 6));
        CGContextRestoreGState(c);
        CGContextSetRGBFillColor(c, 0, 0, 1, 1);
        CGContextFillRect(c, CGRectMake(0, 0, 1, 1));
        dump("clip", c);
        CGContextClearRect(c, CGRectMake(3, 2, 2, 2));
        dump("clear", c);
        CGContextClearRect(c, CGRectMake(0.5, 0.5, 1, 1));
        dump("clearfrac", c);
        CGContextRelease(c);
    }
    {
        CGContextRef c = mk(8, 6, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        CGContextTranslateCTM(c, 2, 1);
        CGContextScaleCTM(c, 2, 1.5);
        CGContextSetRGBFillColor(c, 1, 1, 0, 1);
        CGContextFillRect(c, CGRectMake(0, 0, 2, 2));
        CGAffineTransform t = CGContextGetCTM(c);
        pt("ctm.after", t);
        CGContextConcatCTM(c, CGAffineTransformMakeTranslation(1, 0));
        pt("ctm.concat", CGContextGetCTM(c));
        CGContextSetAlpha(c, 0.5);
        CGContextSetRGBFillColor(c, 0, 1, 1, 1);
        CGContextFillRect(c, CGRectMake(0, 0, 1, 1));
        dump("ctm", c);
        CGContextSetBlendMode(c, kCGBlendModeCopy);
        CGContextSetAlpha(c, 1);
        CGContextSetRGBFillColor(c, 1, 0, 1, 0.5);
        CGContextFillRect(c, CGRectMake(0, 0, 1, 1));
        dump("copy", c);
        CGContextRelease(c);
    }
    {
        CGContextRef c = mk(8, 6, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        pt("ctm.fresh", CGContextGetCTM(c));
        CGContextRotateCTM(c, 3.14159265358979323846 / 2);
        pt("ctm.rot90", CGContextGetCTM(c));
        CGContextRelease(c);
    }
    /* gray */
    for (int i = 0; i < 4; i++) {
        CGContextRef c = mk(4, 2, 1, kCGImageAlphaNone);
        pb("gray.create", c != NULL);
        if (!c) continue;
        pd("gray.bpr", (double)CGBitmapContextGetBytesPerRow(c));
        if (i == 0) CGContextSetGrayFillColor(c, 0.5, 1);
        if (i == 1) CGContextSetGrayFillColor(c, 0.25, 0.5);
        if (i == 2) CGContextSetRGBFillColor(c, 1, 0.5, 0.2, 1);
        if (i == 3) CGContextSetRGBFillColor(c, 0.1, 0.9, 0.5, 0.6);
        CGContextFillRect(c, CGRectMake(0.5, 0, 2, 1.5));
        sprintf(tag, "gray%d", i); dump(tag, c);
        CGContextRelease(c);
    }
    /* bytes per row chosen by the library, many widths */
    for (size_t w = 1; w <= 70; w += (w < 20 ? 1 : 7)) {
        CGContextRef c = mk(w, 1, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        sprintf(tag, "bpr.rgba.%zu", w); pd(tag, (double)CGBitmapContextGetBytesPerRow(c)); CGContextRelease(c);
        c = mk(w, 1, 1, kCGImageAlphaNone);
        sprintf(tag, "bpr.gray.%zu", w); pd(tag, (double)CGBitmapContextGetBytesPerRow(c)); CGContextRelease(c);
    }
    /* RGB colour into a gray context: primaries and mixes, opaque, full pixel */
    {
        double cols[][3] = {{1,0,0},{0,1,0},{0,0,1},{1,1,1},{0,0,0},{.5,.5,.5},{1,1,0},{0,1,1},{1,0,1},{.25,.5,.75},{.1,.2,.3},{.9,.8,.7}};
        for (int i = 0; i < 12; i++) {
            CGContextRef c = mk(1, 1, 1, kCGImageAlphaNone);
            CGContextSetRGBFillColor(c, cols[i][0], cols[i][1], cols[i][2], 1);
            CGContextFillRect(c, CGRectMake(0, 0, 1, 1));
            sprintf(tag, "grayconv%d", i); dump(tag, c); CGContextRelease(c);
        }
        for (int g = 0; g <= 20; g++) {
            CGContextRef c = mk(1, 1, 1, kCGImageAlphaNone);
            CGContextSetGrayFillColor(c, g / 20.0, 1);
            CGContextFillRect(c, CGRectMake(0, 0, 1, 1));
            sprintf(tag, "graylvl%d", g); dump(tag, c); CGContextRelease(c);
        }
    }
    /* rect inset to exactly zero / one-sided */
    pr("inset.zero", CGRectInset(CGRectMake(0, 0, 10, 10), 5, 5));
    pr("inset.zerow", CGRectInset(CGRectMake(0, 0, 10, 10), 5, 1));
    pr("inset.neg1", CGRectInset(CGRectMake(0, 0, 10, 10), 5.5, 1));
    /* user buffer, odd bytes-per-row */
    {
        unsigned char buf[8 * 5 * 4];
        memset(buf, 0x7f, sizeof buf);
        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGContextRef c = CGBitmapContextCreate(buf, 4, 5, 8, 32, cs, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        pb("buf.same", CGBitmapContextGetData(c) == buf);
        CGContextSetRGBFillColor(c, 1, 1, 1, 1);
        CGContextFillRect(c, CGRectMake(1, 1, 2, 2));
        for (size_t i = 0; i < sizeof buf; i++) printf("%02x%s", buf[i], (i % 32 == 31) ? "\nbuf.row " : "");
        printf("\n");
        CGContextRelease(c); CGColorSpaceRelease(cs);
    }
}

int main(int argc, char **argv) {
    const char *which = argc > 1 ? argv[1] : "all";
    int all = !strcmp(which, "all");
    if (all || !strcmp(which, "geometry")) geometry();
    if (all || !strcmp(which, "affine")) affine();
    if (all || !strcmp(which, "pixels")) pixels();
#ifdef PCG_APPLE_TEST
    unsigned long *calls = dlsym(RTLD_DEFAULT, "pcg_calls");
    fprintf(stderr, "OVERRIDE %s calls=%lu\n", calls ? "ours-loaded" : "apple-only", calls ? *calls : 0UL);
#else
    fprintf(stderr, "OVERRIDE ours-static calls=%lu\n", pcg_calls);
#endif
    return 0;
}
