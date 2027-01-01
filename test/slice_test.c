/* Differential test: the same calls, printed exactly (%a), once against Apple's CoreGraphics and once against ours.
 * Build -DPCG_APPLE_TEST on macOS (Apple SDK headers); otherwise against pcg.h.  BSD-2-Clause. */
#include "api.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dlfcn.h>
int th_have_cf(void); const void *th_str(const char *); void th_free(const void *); const char *th_cstr(const void *, char *, size_t);
unsigned long th_typeid(const void *); long th_retaincount(const void *); void th_retain(const void *); int th_equal(const void *, const void *);
long th_datalen(const void *); const unsigned char *th_databytes(const void *); const void *th_cfdata(const unsigned char *, long);
const void *th_dict(const char *); const char *th_dictdesc(const void *, char *, size_t); const void *th_array(const void **, long);
const void *th_fileurl(const char *); const void *th_mutabledata(void);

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
    /* coverage of a single pixel by rectangles of fractional size (alpha byte, white, A=1) */
    {
        double offs[] = {0, 0.1, 0.25, 0.5, 0.75, 1.0 / 3};
        for (int oi = 0; oi < 6; oi++)
            for (int k = 0; k <= 64; k++) {
                double w = k / 64.0 * 1.5;
                CGContextRef c = mk(3, 3, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
                CGContextSetRGBFillColor(c, 1, 1, 1, 1);
                CGContextFillRect(c, CGRectMake(offs[oi], 0, w, 3));      /* x only: columns */
                unsigned char *d = CGBitmapContextGetData(c);
                sprintf(tag, "covx.%d.%d", oi, k); printf("%s %02x %02x %02x\n", tag, d[3], d[7], d[11]);
                CGContextRelease(c);
                c = mk(3, 3, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
                CGContextSetRGBFillColor(c, 1, 1, 1, 1);
                CGContextFillRect(c, CGRectMake(0, offs[oi], 3, w));      /* y only: rows (bottom row = user y 0..1) */
                d = CGBitmapContextGetData(c); size_t bpr = CGBitmapContextGetBytesPerRow(c);
                sprintf(tag, "covy.%d.%d", oi, k); printf("%s %02x %02x %02x\n", tag, d[3 + 2 * bpr], d[3 + 1 * bpr], d[3]);
                CGContextRelease(c);
            }
        /* two-dimensional: w x h boxes inside one pixel */
        for (int a = 1; a <= 16; a++)
            for (int b = 1; b <= 16; b++) {
                CGContextRef c = mk(2, 2, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
                CGContextSetRGBFillColor(c, 1, 1, 1, 1);
                CGContextFillRect(c, CGRectMake(0.25, 0.25, a / 16.0 * 0.75, b / 16.0 * 0.75));
                unsigned char *d = CGBitmapContextGetData(c); size_t bpr = CGBitmapContextGetBytesPerRow(c);
                sprintf(tag, "covxy.%d.%d", a, b); printf("%s %02x\n", tag, d[3 + 1 * bpr]);
                CGContextRelease(c);
            }
    }
    /* path fills: polygons, curves, even-odd */
    {
        for (int t = 0; t < 12; t++) {
            CGContextRef c = mk(8, 8, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
            CGContextSetRGBFillColor(c, 0.2, 0.6, 1, 1);
            CGContextBeginPath(c);
            int eo = 0;
            switch (t) {
            case 0: CGContextMoveToPoint(c, 1, 1); CGContextAddLineToPoint(c, 7, 1); CGContextAddLineToPoint(c, 1, 7); CGContextClosePath(c); break;
            case 1: CGContextMoveToPoint(c, 0.5, 0.5); CGContextAddLineToPoint(c, 6.5, 2.25); CGContextAddLineToPoint(c, 3.25, 7.75); CGContextClosePath(c); break;
            case 2: CGContextAddEllipseInRect(c, CGRectMake(1, 1, 6, 6)); break;
            case 3: CGContextAddEllipseInRect(c, CGRectMake(0.5, 1.5, 7, 4)); break;
            case 4: CGContextAddRect(c, CGRectMake(1.5, 1.5, 4, 3)); break;
            case 5: case 6: eo = t == 6;
                CGContextMoveToPoint(c, 4, 7.5); CGContextAddLineToPoint(c, 6.5, 0.5); CGContextAddLineToPoint(c, 0.5, 5); CGContextAddLineToPoint(c, 7.5, 5);
                CGContextAddLineToPoint(c, 1.5, 0.5); CGContextClosePath(c); break;
            case 7: CGContextMoveToPoint(c, 0, 3.5); CGContextAddLineToPoint(c, 8, 3.7); CGContextAddLineToPoint(c, 8, 4.2); CGContextAddLineToPoint(c, 0, 4); CGContextClosePath(c); break;
            case 8: CGContextMoveToPoint(c, 1, 1); CGContextAddCurveToPoint(c, 3, 8, 6, -2, 7, 7); CGContextAddLineToPoint(c, 1, 7); CGContextClosePath(c); break;
            case 9: CGContextMoveToPoint(c, 1, 1); CGContextAddQuadCurveToPoint(c, 7, 1, 7, 7); CGContextClosePath(c); break;
            case 10: CGContextAddRect(c, CGRectMake(1, 1, 6, 6)); CGContextAddRect(c, CGRectMake(2.5, 2.5, 3, 3)); break;
            case 11: CGContextAddRect(c, CGRectMake(1, 1, 6, 6)); CGContextAddRect(c, CGRectMake(2.5, 2.5, 3, 3)); eo = 1; break;
            }
            if (eo) CGContextEOFillPath(c); else CGContextFillPath(c);
            sprintf(tag, "pf%d", t); dump(tag, c);
            CGContextRelease(c);
        }
        CGContextRef c = mk(8, 8, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        CGContextSetRGBFillColor(c, 1, 0, 0, 0.5);
        CGContextFillEllipseInRect(c, CGRectMake(1.25, 1.25, 5.5, 5.5));
        dump("pfellipse", c);
        CGContextTranslateCTM(c, 2, 1); CGContextRotateCTM(c, 0.5);
        CGContextSetRGBFillColor(c, 0, 0, 1, 1);
        CGContextBeginPath(c); CGContextAddRect(c, CGRectMake(0, 0, 3, 2)); CGContextFillPath(c);
        dump("pfrot", c);
        CGContextRelease(c);
    }
    /* strokes */
    {
        for (int t = 0; t < 16; t++) {
            CGContextRef c = mk(10, 10, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
            CGContextSetRGBStrokeColor(c, 1, 0.5, 0.25, 1);
            CGContextBeginPath(c);
            switch (t) {
            case 0: CGContextSetLineWidth(c, 1); CGContextMoveToPoint(c, 1, 4.5); CGContextAddLineToPoint(c, 9, 4.5); break;
            case 1: CGContextSetLineWidth(c, 1); CGContextMoveToPoint(c, 1, 4); CGContextAddLineToPoint(c, 9, 4); break;
            case 2: CGContextSetLineWidth(c, 2.5); CGContextMoveToPoint(c, 4.5, 1); CGContextAddLineToPoint(c, 4.5, 9); break;
            case 3: CGContextSetLineWidth(c, 1); CGContextMoveToPoint(c, 1, 1); CGContextAddLineToPoint(c, 9, 9); break;
            case 4: CGContextSetLineWidth(c, 2); CGContextMoveToPoint(c, 1, 2); CGContextAddLineToPoint(c, 9, 6); break;
            case 5: CGContextSetLineWidth(c, 0.3); CGContextMoveToPoint(c, 0, 5.2); CGContextAddLineToPoint(c, 10, 5.4); break;
            case 6: CGContextSetLineWidth(c, 2); CGContextMoveToPoint(c, 2, 8); CGContextAddLineToPoint(c, 5, 2); CGContextAddLineToPoint(c, 8, 8); break;
            case 7: CGContextSetLineWidth(c, 2); CGContextSetLineJoin(c, 2); CGContextMoveToPoint(c, 2, 8); CGContextAddLineToPoint(c, 5, 2); CGContextAddLineToPoint(c, 8, 8); break;
            case 8: CGContextSetLineWidth(c, 2); CGContextSetLineJoin(c, 1); CGContextMoveToPoint(c, 2, 8); CGContextAddLineToPoint(c, 5, 2); CGContextAddLineToPoint(c, 8, 8); break;
            case 9: CGContextSetLineWidth(c, 3); CGContextSetLineCap(c, 1); CGContextMoveToPoint(c, 3, 5); CGContextAddLineToPoint(c, 7, 5); break;
            case 10: CGContextSetLineWidth(c, 3); CGContextSetLineCap(c, 2); CGContextMoveToPoint(c, 3, 5); CGContextAddLineToPoint(c, 7, 5); break;
            case 11: CGContextSetLineWidth(c, 1); CGContextAddRect(c, CGRectMake(2.5, 2.5, 5, 4)); break;
            case 12: CGContextSetLineWidth(c, 1.5); CGContextAddEllipseInRect(c, CGRectMake(1.5, 1.5, 7, 6)); break;
            case 13: CGContextSetLineWidth(c, 2); CGContextMoveToPoint(c, 1, 8); CGContextAddCurveToPoint(c, 3, 0, 7, 0, 9, 8); break;
            case 14: CGContextSetLineWidth(c, 2); CGContextSetMiterLimit(c, 1.2); CGContextMoveToPoint(c, 2, 8); CGContextAddLineToPoint(c, 5, 2); CGContextAddLineToPoint(c, 8, 8); break;
            case 15: CGContextSetLineWidth(c, 1); CGContextMoveToPoint(c, 2, 2); CGContextAddLineToPoint(c, 8, 2); CGContextAddLineToPoint(c, 8, 8); CGContextClosePath(c); break;
            }
            CGContextStrokePath(c);
            sprintf(tag, "st%d", t); dump(tag, c);
            CGContextRelease(c);
        }
    }
    /* miter limit: default and sweeps, apex of different angles */
    {
        double angs[] = {20, 30, 45, 60, 90, 120, 150};
        for (int ai = 0; ai < 7; ai++) {
            double half = angs[ai] / 2 * 3.14159265358979323846 / 180;
            for (int li = 0; li < 8; li++) {
                double lims[] = {-1, 1.0, 1.5, 2, 2.5, 3, 4, 20};
                CGContextRef c = mk(12, 12, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
                CGContextSetRGBStrokeColor(c, 1, 1, 1, 1);
                CGContextSetLineWidth(c, 1.5);
                if (lims[li] > 0) CGContextSetMiterLimit(c, lims[li]);
                double len = 7;
                CGContextBeginPath(c);
                CGContextMoveToPoint(c, 6 - len * sin(half), 3 + len * cos(half) * 0.9);
                CGContextAddLineToPoint(c, 6, 3);
                CGContextAddLineToPoint(c, 6 + len * sin(half), 3 + len * cos(half) * 0.9);
                CGContextStrokePath(c);
                sprintf(tag, "miter.%d.%d", (int)angs[ai], li); dump(tag, c);
                CGContextRelease(c);
            }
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


/* ---- paths ---- */
struct pdump { const char *tag; int n; };
static void pcb(void *info, const CGPathElement *e) {
    struct pdump *d = info;
    static const int np[] = {1, 1, 2, 3, 0};
    printf("%s.el%d %d", d->tag, d->n++, (int)e->type);
    for (int i = 0; i < np[e->type]; i++) printf(" %a %a", e->points[i].x, e->points[i].y);
    printf("\n");
}
static void dumppath(const char *tag, CGPathRef p) {
    struct pdump d = {tag, 0};
    CGPathApply(p, &d, pcb);
    char t[128];
    sprintf(t, "%s.count", tag); pd(t, d.n);
    sprintf(t, "%s.isempty", tag); pb(t, CGPathIsEmpty(p));
    sprintf(t, "%s.cur", tag); pp(t, CGPathGetCurrentPoint(p));
    sprintf(t, "%s.bbox", tag); pr(t, CGPathGetBoundingBox(p));
    sprintf(t, "%s.pathbbox", tag); pr(t, CGPathGetPathBoundingBox(p));
}
static void paths(void) {
    char tag[96];
    CGMutablePathRef p = CGPathCreateMutable();
    dumppath("p.empty", p);
    CGPathCloseSubpath(p); dumppath("p.closeempty", p);
    CGPathRelease(p);
    p = CGPathCreateMutable();
    CGPathAddLineToPoint(p, NULL, 3, 4); dumppath("p.linefirst", p);
    CGPathMoveToPoint(p, NULL, 1, 1); CGPathMoveToPoint(p, NULL, 2, 2); dumppath("p.movemove", p);
    CGPathAddLineToPoint(p, NULL, 5, 2); CGPathAddQuadCurveToPoint(p, NULL, 6, 5, 8, 2);
    CGPathAddCurveToPoint(p, NULL, 9, -4, 12, 6, 14, 1); dumppath("p.mixed", p);
    CGPathCloseSubpath(p); dumppath("p.closed", p);
    CGPathCloseSubpath(p); dumppath("p.closedtwice", p);
    CGPathAddLineToPoint(p, NULL, 20, 20); dumppath("p.afterclose", p);
    CGPathRef cp = CGPathCreateCopy(p);
    pb("p.copy.equal", CGPathEqualToPath(cp, p));
    CGPathMoveToPoint(p, NULL, 0, 0);
    pb("p.copy.differs", CGPathEqualToPath(cp, p));
    CGPathRelease(cp); CGPathRelease(p);
    p = CGPathCreateMutable();
    CGPathAddCurveToPoint(p, NULL, 1, 2, 3, 4, 5, 6); dumppath("p.curvefirst", p);
    CGPathRelease(p);
    p = CGPathCreateMutable();
    CGPathAddQuadCurveToPoint(p, NULL, 1, 2, 3, 4); dumppath("p.quadfirst", p);
    CGPathRelease(p);
    CGAffineTransform ms[] = {{1, 0, 0, 1, 10, 20}, {2, 0, 0, 3, 1, 1}, {0, 1, -1, 0, 5, 5}, {0.8660254037844386, 0.5, -0.5, 0.8660254037844386, 0, 0}};
    for (int m = 0; m < 4; m++) {
        p = CGPathCreateMutable();
        CGPathMoveToPoint(p, &ms[m], 1, 2); CGPathAddLineToPoint(p, &ms[m], 4, 5);
        CGPathAddCurveToPoint(p, &ms[m], 6, 0, 8, 9, 10, 3); CGPathAddQuadCurveToPoint(p, &ms[m], 1, 1, 0, 0);
        sprintf(tag, "p.xf%d", m); dumppath(tag, p); CGPathRelease(p);
    }
    for (int i = 0; i < NR; i++) {
        sprintf(tag, "p.rect%d", i);
        CGPathRef r = CGPathCreateWithRect(rects[i], NULL); dumppath(tag, r); CGPathRelease(r);
        sprintf(tag, "p.ellipse%d", i);
        r = CGPathCreateWithEllipseInRect(rects[i], NULL); dumppath(tag, r); CGPathRelease(r);
        sprintf(tag, "p.rrect%d", i);
        r = CGPathCreateWithRoundedRect(rects[i], 2, 3, NULL); dumppath(tag, r); CGPathRelease(r);
        sprintf(tag, "p.rrectbig%d", i);
        r = CGPathCreateWithRoundedRect(rects[i], 100, 100, NULL); dumppath(tag, r); CGPathRelease(r);
        sprintf(tag, "p.rrect0%d", i);
        r = CGPathCreateWithRoundedRect(rects[i], 0, 0, NULL); dumppath(tag, r); CGPathRelease(r);
    }
    p = CGPathCreateMutable();
    CGPathAddRect(p, &ms[1], CGRectMake(1, 2, 3, 4)); CGPathAddEllipseInRect(p, &ms[3], CGRectMake(0, 0, 10, 6));
    dumppath("p.addmulti", p); CGPathRelease(p);
    p = CGPathCreateMutable();
    CGPoint lp[] = {{0, 0}, {4, 0}, {4, 3}, {1, 7}};
    CGPathAddLines(p, NULL, lp, 4); dumppath("p.lines", p);
    CGPathAddLines(p, NULL, lp, 0); dumppath("p.lines0", p);
    CGMutablePathRef q = CGPathCreateMutable();
    CGPathAddPath(q, &ms[0], p); dumppath("p.addpath", q);
    CGPathRelease(q); CGPathRelease(p);
    /* arcs */
    double PI = 3.14159265358979323846;
    double arcs[][3] = {{0, PI / 2, 0}, {0, PI / 2, 1}, {0, PI, 0}, {0, PI, 1}, {0, 2 * PI, 0}, {0, 2 * PI, 1}, {0, 4 * PI, 0},
                        {PI / 4, 7 * PI / 4, 0}, {PI / 4, 7 * PI / 4, 1}, {1, -1, 0}, {1, -1, 1}, {0, 0, 0}, {0, 0, 1},
                        {0, 1e-3, 0}, {0, 0.5, 0}, {0.3, 2.9, 0}, {-2, 2, 0}, {-2, 2, 1}, {3, -3, 0}, {PI, 0, 0}, {PI, 0, 1},
                        {0, 3 * PI / 2, 0}, {0, 1.0001 * PI / 2, 0}, {PI / 2, PI / 2 + 2 * PI, 0}, {0, -PI / 2, 0}, {10, 20, 0}};
    for (int i = 0; i < (int)(sizeof arcs / sizeof *arcs); i++) {
        p = CGPathCreateMutable();
        CGPathAddArc(p, NULL, 10, 20, 5, arcs[i][0], arcs[i][1], arcs[i][2] != 0);
        sprintf(tag, "p.arc%d", i); dumppath(tag, p);
        CGPathRelease(p);
        p = CGPathCreateMutable();
        CGPathMoveToPoint(p, NULL, 0, 0);
        CGPathAddArc(p, &ms[1], 10, 20, 5, arcs[i][0], arcs[i][1], arcs[i][2] != 0);
        sprintf(tag, "p.arcm%d", i); dumppath(tag, p);
        CGPathRelease(p);
    }
    p = CGPathCreateMutable();
    CGPathAddArc(p, NULL, 0, 0, -5, 0, 1, 0); dumppath("p.arcnegr", p);
    CGPathAddArc(p, NULL, 0, 0, 0, 0, 1, 0); dumppath("p.arczeror", p);
    CGPathRelease(p);
}

/* ---- colours ---- */
#define cfs th_cstr
static void colors(void) {
    char tag[96];
    char buf[128];
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB(), gray = CGColorSpaceCreateDeviceGray();
    pd("cs.rgb.ncomp", (double)CGColorSpaceGetNumberOfComponents(rgb));
    pd("cs.gray.ncomp", (double)CGColorSpaceGetNumberOfComponents(gray));
    pd("cs.rgb.model", (double)CGColorSpaceGetModel(rgb));
    pd("cs.gray.model", (double)CGColorSpaceGetModel(gray));
    pb("cs.rgb.same", CGColorSpaceCreateDeviceRGB() == rgb);
    pb("cs.typeid.differs", CGColorSpaceGetTypeID() != CGColorGetTypeID() && CGPathGetTypeID() != CGContextGetTypeID());
if (th_have_cf()) {
    printf("cs.rgb.name %s\n", cfs(CGColorSpaceGetName(rgb), buf, sizeof buf));
    printf("cs.gray.name %s\n", cfs(CGColorSpaceGetName(gray), buf, sizeof buf));
    const char *names[] = {"kCGColorSpaceGenericRGB", "kCGColorSpaceSRGB", "kCGColorSpaceGenericGray", "kCGColorSpaceDisplayP3",
                           "kCGColorSpaceGenericGrayGamma2_2", "kCGColorSpaceGenericRGBLinear", "kCGColorSpaceLinearSRGB",
                           "kCGColorSpaceExtendedSRGB", "kCGColorSpaceGenericCMYK", "NoSuchSpace"};
    for (int i = 0; i < 10; i++) {
        const void *n = th_str(names[i]);
        CGColorSpaceRef cs = CGColorSpaceCreateWithName(n);
        sprintf(tag, "cs.named.%s", names[i]);
        printf("%s %d %d %d %s\n", tag, cs != NULL, cs ? (int)CGColorSpaceGetNumberOfComponents(cs) : -1, cs ? (int)CGColorSpaceGetModel(cs) : -9,
               cs ? cfs(CGColorSpaceGetName(cs), buf, sizeof buf) : "-");
        CGColorSpaceRelease(cs); th_free(n);
    }
    const void *dn = th_str("DeviceRGB");
    pb("cs.named.DeviceRGB", CGColorSpaceCreateWithName(dn) != NULL);
    th_free(dn);
    }
    CGFloat c3[4] = {0.25, 0.5, 0.75, 0.5}, c1[2] = {0.4, 0.9};
    CGColorRef a = CGColorCreate(rgb, c3), b = CGColorCreate(gray, c1), g1 = CGColorCreateGenericRGB(0.1, 0.2, 0.3, 0.4), g2 = CGColorCreateGenericGray(0.6, 0.7);
    CGColorRef list[4] = {a, b, g1, g2};
    for (int i = 0; i < 4; i++) {
        size_t n = CGColorGetNumberOfComponents(list[i]);
        sprintf(tag, "col%d.ncomp", i); pd(tag, (double)n);
        const CGFloat *cc = CGColorGetComponents(list[i]);
        for (size_t k = 0; k < n; k++) { sprintf(tag, "col%d.c%zu", i, k); pd(tag, cc[k]); }
        sprintf(tag, "col%d.alpha", i); pd(tag, CGColorGetAlpha(list[i]));
        sprintf(tag, "col%d.cs.ncomp", i); pd(tag, (double)CGColorSpaceGetNumberOfComponents(CGColorGetColorSpace(list[i])));
        if (th_have_cf()) { sprintf(tag, "col%d.cs.name", i); printf("%s %s\n", tag, cfs(CGColorSpaceGetName(CGColorGetColorSpace(list[i])), buf, sizeof buf)); }
        for (int j = 0; j < 4; j++) { sprintf(tag, "col%d.col%d.eq", i, j); pb(tag, CGColorEqualToColor(list[i], list[j])); }
        CGColorRef w = CGColorCreateCopyWithAlpha(list[i], 0.125), cpy = CGColorCreateCopy(list[i]);
        sprintf(tag, "col%d.withalpha", i); pd(tag, CGColorGetAlpha(w));
        sprintf(tag, "col%d.copy.eq", i); pb(tag, CGColorEqualToColor(cpy, list[i]));
        sprintf(tag, "col%d.withalpha.eq", i); pb(tag, CGColorEqualToColor(w, list[i]));
        CGColorRelease(w); CGColorRelease(cpy);
    }
    if (th_have_cf()) {
    pb("col.cfeq", th_equal(a, CGColorCreate(rgb, c3)));
    pd("col.retaincount.initial", (double)th_retaincount(a));
    th_retain(a); pd("col.retaincount.after.cfretain", (double)th_retaincount(a)); CGColorRelease(a);
    pb("col.typeid", th_typeid(a) == CGColorGetTypeID());
    CGColorRef rr = CGColorRetain(a); pb("col.retain.same", rr == a); CGColorRelease(rr);
    CGMutablePathRef pp_ = CGPathCreateMutable();
    pb("path.typeid", th_typeid(pp_) == CGPathGetTypeID());
    th_free(pp_);
    CGContextRef cx = mk(2, 2, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
    pb("ctx.typeid", th_typeid(cx) == CGContextGetTypeID());
    th_free(cx);
    }
    /* generic colours into a DeviceRGB / gray bitmap: colour matching */
    CGFloat vals[][4] = {{1, 0, 0, 1}, {0, 1, 0, 1}, {0, 0, 1, 1}, {0.5, 0.5, 0.5, 1}, {0.2, 0.4, 0.8, 1}, {0.9, 0.1, 0.5, 0.5}, {1, 1, 1, 1}, {0, 0, 0, 1}};
    for (int i = 0; i < 8; i++) {
        CGContextRef c = mk(1, 1, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        CGColorRef k = CGColorCreateGenericRGB(vals[i][0], vals[i][1], vals[i][2], vals[i][3]);
        CGContextSetFillColorWithColor(c, k);
        CGContextFillRect(c, CGRectMake(0, 0, 1, 1));
        sprintf(tag, "genfill%d", i); dump(tag, c);
        CGColorRelease(k); CGContextRelease(c);
        c = mk(1, 1, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        k = CGColorCreate(rgb, vals[i]);
        CGContextSetFillColorWithColor(c, k);
        CGContextFillRect(c, CGRectMake(0, 0, 1, 1));
        sprintf(tag, "devfill%d", i); dump(tag, c);
        CGColorRelease(k); CGContextRelease(c);
        c = mk(1, 1, 1, kCGImageAlphaNone);
        k = CGColorCreateGenericGray(vals[i][0], 1);
        CGContextSetFillColorWithColor(c, k);
        CGContextFillRect(c, CGRectMake(0, 0, 1, 1));
        sprintf(tag, "gengrayfill%d", i); dump(tag, c);
        CGColorRelease(k); CGContextRelease(c);
    }
    CGColorRelease(a); CGColorRelease(b); CGColorRelease(g1); CGColorRelease(g2);
    CGColorSpaceRelease(rgb); CGColorSpaceRelease(gray);
}

/* ---- images ---- */
enum { kCGImageAlphaLast_ = 3, kCGImageAlphaFirst_ = 4, kCGImageAlphaOnly_ = 7 };
static int relcount;
static void relcb(void *info, const void *data, size_t size) { (void)info; (void)data; (void)size; relcount++; }
static void hex(const char *tag, const unsigned char *d, size_t n) { printf("%s ", tag); for (size_t i = 0; i < n; i++) printf("%02x", d[i]); printf("\n"); }
/* a 4x3 test picture with valid premultiplied colours; layout: string of r g b a / x in byte order (4 chars), or "g", "ga" */
static void pack(unsigned char *out, size_t bpr, const char *lay, int premul) {
    size_t n = strlen(lay);
    for (int y = 0; y < 3; y++) for (int x = 0; x < 4; x++) {
        unsigned a = 255 - 50 * (unsigned)x - 20 * (unsigned)y, r = 200 - 40 * (unsigned)x, g = 40 + 60 * (unsigned)y, b = 90 + 20 * (unsigned)x + 10 * (unsigned)y;
        if (premul) { r = (r * a + 127) / 255; g = (g * a + 127) / 255; b = (b * a + 127) / 255; }
        unsigned char *p = out + (size_t)y * bpr + (size_t)x * n;
        for (size_t k = 0; k < n; k++) p[k] = lay[k] == 'r' ? r : lay[k] == 'g' ? (n <= 2 ? (r + g + b) / 3 : g) : lay[k] == 'b' ? b : lay[k] == 'a' ? a : 0x77;
    }
}
static void images(void) {
    char tag[96];
    struct { const char *lay; int bpp, gray, premul; CGBitmapInfo info; } fm[] = {
        {"rgba", 32, 0, 1, kCGImageAlphaPremultipliedLast}, {"argb", 32, 0, 1, kCGImageAlphaPremultipliedFirst},
        {"bgra", 32, 0, 1, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little}, {"rgba", 32, 0, 0, 3},
        {"rgbx", 32, 0, 1, kCGImageAlphaNoneSkipLast}, {"xrgb", 32, 0, 1, kCGImageAlphaNoneSkipFirst},
        {"g", 8, 1, 0, kCGImageAlphaNone}, {"ga", 16, 1, 1, kCGImageAlphaPremultipliedLast},
    };
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB(), gray = CGColorSpaceCreateDeviceGray();
    CGImageRef im[8];
    for (int f = 0; f < 8; f++) {
        size_t bpr = (size_t)fm[f].bpp / 8 * 4 + 3; /* odd row size */
        unsigned char *buf = calloc(bpr * 3, 1);
        pack(buf, bpr, fm[f].lay, fm[f].premul);
        relcount = 0;
        CGDataProviderRef p = CGDataProviderCreateWithData(buf + 0, buf, bpr * 3, relcb);
        im[f] = CGImageCreate(4, 3, 8, (size_t)fm[f].bpp, bpr, fm[f].gray ? gray : rgb, fm[f].info, p, NULL, false, 0);
        sprintf(tag, "img%d.create", f); pb(tag, im[f] != NULL);
        sprintf(tag, "img%d.prov.rc", f); pd(tag, (double)th_retaincount(p));
        CGDataProviderRelease(p);
        sprintf(tag, "img%d.rel.after.prov", f); pb(tag, relcount);
        if (!im[f]) continue;
        CGImageRef r = im[f];
        printf("img%d.get %zu %zu %zu %zu %zu %u %u %d %d %d\n", f, CGImageGetWidth(r), CGImageGetHeight(r), CGImageGetBitsPerComponent(r),
               CGImageGetBitsPerPixel(r), CGImageGetBytesPerRow(r), (unsigned)CGImageGetBitmapInfo(r), (unsigned)CGImageGetAlphaInfo(r),
               (int)CGImageGetShouldInterpolate(r), (int)CGImageGetRenderingIntent(r), (int)CGImageIsMask(r));
        sprintf(tag, "img%d.cs", f); pb(tag, CGImageGetColorSpace(r) == (fm[f].gray ? gray : rgb));
        sprintf(tag, "img%d.decode", f); pb(tag, CGImageGetDecode(r) != NULL);
        sprintf(tag, "img%d.dp.same", f); pb(tag, CGImageGetDataProvider(r) != NULL);
        sprintf(tag, "img%d.typeid", f); pb(tag, th_typeid(r) == CGImageGetTypeID());
        CGImageRetain(r); sprintf(tag, "img%d.rc", f); pd(tag, (double)th_retaincount(r)); CGImageRelease(r);
#if defined(PCG_APPLE_TEST) || defined(PCG_HAVE_CF)
        if (th_have_cf()) {
            const void *d = CGDataProviderCopyData(CGImageGetDataProvider(r));
            sprintf(tag, "img%d.copydata.len", f); pd(tag, (double)th_datalen(d));
            if (d && th_datalen(d) == (long)(bpr * 3)) { sprintf(tag, "img%d.copydata", f); hex(tag, th_databytes(d), bpr * 3); }
            th_free(d);
        }
#endif
    }
    /* invalid parameters */
    {
        unsigned char b[64] = {0};
        CGDataProviderRef p = CGDataProviderCreateWithData(NULL, b, sizeof b, NULL);
        CGImageRef r;
        struct { size_t w, h, bpc, bpp, bpr; int cs; CGBitmapInfo info; int prov; } bad[] = {
            {0, 3, 8, 32, 16, 0, kCGImageAlphaPremultipliedLast, 1}, {4, 0, 8, 32, 16, 0, kCGImageAlphaPremultipliedLast, 1},
            {4, 3, 7, 32, 16, 0, kCGImageAlphaPremultipliedLast, 1}, {4, 3, 8, 24, 16, 0, kCGImageAlphaPremultipliedLast, 1},
            {4, 3, 8, 32, 15, 0, kCGImageAlphaPremultipliedLast, 1}, {4, 3, 8, 32, 16, 1, kCGImageAlphaPremultipliedLast, 1},
            {4, 3, 8, 32, 16, 0, kCGImageAlphaPremultipliedLast, 0}, {4, 3, 8, 8, 4, 0, kCGImageAlphaNone, 1},
            {4, 3, 16, 64, 32, 0, kCGImageAlphaPremultipliedLast, 1}, {4, 3, 5, 16, 8, 0, kCGImageAlphaNoneSkipFirst, 1},
            {4, 3, 8, 32, 16, 0, 0, 1}, {4, 3, 8, 32, 16, 0, kCGImageAlphaNoneSkipLast, 1}, {4, 3, 8, 32, 16, 0, 9, 1},
            {4, 3, 8, 32, 0, 0, kCGImageAlphaPremultipliedLast, 1}, {4, 3, 8, 24, 12, 0, kCGImageAlphaNone, 1},
            {4, 3, 8, 16, 8, 0, kCGImageAlphaPremultipliedLast, 1}, {4, 3, 8, 8, 4, 1, kCGImageAlphaPremultipliedLast, 1},
            {4, 3, 16, 48, 24, 0, kCGImageAlphaNone, 1}, {4, 3, 16, 64, 32, 0, kCGImageAlphaNoneSkipLast, 1}, {4, 3, 16, 64, 32, 0, kCGImageAlphaPremultipliedLast | 0x1000, 1},
            {4, 3, 16, 64, 32, 0, kCGImageAlphaPremultipliedLast | 0x3000, 1}, {4, 3, 16, 16, 8, 1, kCGImageAlphaNone, 1}, {4, 3, 8, 32, 16, 0, kCGImageAlphaLast_, 1},
            {4, 3, 8, 32, 16, 0, kCGImageAlphaFirst_, 1}, {4, 3, 8, 32, 16, 0, kCGImageAlphaPremultipliedLast | 0x2000, 1}, {4, 3, 8, 32, 16, 0, kCGImageAlphaPremultipliedFirst | 0x4000, 1},
            {4, 3, 8, 16, 8, 1, kCGImageAlphaLast_, 1}, {4, 3, 8, 16, 8, 1, kCGImageAlphaNoneSkipLast, 1}, {4, 3, 8, 16, 8, 1, kCGImageAlphaPremultipliedFirst, 1}, {4, 3, 8, 24, 12, 0, kCGImageAlphaNoneSkipLast, 1},
            {4, 3, 8, 32, 16, 0, kCGImageAlphaOnly_, 1}, {4, 3, 8, 8, 4, 1, kCGImageAlphaOnly_, 1}, {4, 3, 32, 128, 64, 0, kCGImageAlphaNoneSkipLast | 0x100, 1}, {4, 3, 1, 1, 1, 1, kCGImageAlphaNone, 1}, {4, 3, 2, 2, 1, 1, kCGImageAlphaNone, 1}, {4, 3, 4, 4, 2, 1, kCGImageAlphaNone, 1},
        };
        for (int i = 0; i < (int)(sizeof bad / sizeof *bad); i++) {
            r = CGImageCreate(bad[i].w, bad[i].h, bad[i].bpc, bad[i].bpp, bad[i].bpr, bad[i].cs == 0 ? rgb : bad[i].cs == 1 ? gray : NULL,
                              bad[i].info, bad[i].prov ? p : NULL, NULL, true, 1);
            sprintf(tag, "imgbad%d", i); pb(tag, r != NULL);
            if (r) { printf("imgbad%d.get %zu %zu %u %d %d\n", i, CGImageGetBitsPerPixel(r), CGImageGetBytesPerRow(r), (unsigned)CGImageGetBitmapInfo(r), (int)CGImageGetShouldInterpolate(r), (int)CGImageGetRenderingIntent(r)); CGImageRelease(r); }
        }
        CGDataProviderRelease(p);
        /* a nonzero rendering intent and decode array */
        CGFloat dec[6] = {1, 0, 1, 0, 1, 0};
        p = CGDataProviderCreateWithData(NULL, b, sizeof b, NULL);
        r = CGImageCreate(4, 3, 8, 32, 16, rgb, kCGImageAlphaNoneSkipLast, p, dec, true, 3);
        if (r) { const CGFloat *d = CGImageGetDecode(r); pb("img.dec.set", d != NULL); if (d) printf("img.dec %a %a %a %a %a %a\n", d[0], d[1], d[2], d[3], d[4], d[5]); printf("img.intent %d interp %d\n", (int)CGImageGetRenderingIntent(r), (int)CGImageGetShouldInterpolate(r)); CGImageRelease(r); }
        CGDataProviderRelease(p);
#if defined(PCG_APPLE_TEST) || defined(PCG_HAVE_CF)
        if (th_have_cf()) {
            unsigned char cb[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
            const void *cd = th_cfdata(cb, 16);
            CGDataProviderRef q = CGDataProviderCreateWithCFData(cd);
            const void *back = CGDataProviderCopyData(q);
            pd("prov.cfdata.len", (double)th_datalen(back)); hex("prov.cfdata", th_databytes(back), 16);
            th_free(back); CGDataProviderRelease(q); th_free(cd);
            pb("prov.null.cfdata", CGDataProviderCreateWithCFData(NULL) == NULL);
        }
#endif
        pb("prov.typeid", CGDataProviderGetTypeID() != CGImageGetTypeID());
    }
    /* drawing: destination 8x6 context with a grey background, then image formats at several places */
    CGBitmapInfo dinfo[] = {kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little, kCGImageAlphaPremultipliedLast,
                            kCGImageAlphaNoneSkipFirst | kCGBitmapByteOrder32Little, kCGImageAlphaNoneSkipLast, kCGImageAlphaNoneSkipFirst | kCGBitmapByteOrder32Little};
    struct { const char *name; double x, y, w, h; double alpha; } dr[] = {
        {"d1to1", 2, 1, 4, 3, 1}, {"dalpha", 2, 1, 4, 3, 0.5}, {"dfrac", 2.5, 1.25, 4, 3, 1}, {"dup2", 0, 0, 8, 6, 1},
        {"ddown", 1, 1, 2, 1.5, 1}, {"dup15", 1, 0, 6, 4.5, 1}, {"dflip", 2, 1, 4, -3, 1}, {"dfliph", 2, 1, -4, 3, 1},
        {"dsmall", 3, 2, 1, 1, 1}, {"dfracup", 0.5, 0.5, 6.5, 5, 1}, {"dthird", 0, 0, 12, 9, 1}, {"dedge", -2, -1, 4, 3, 1},
    };
    for (int dk = 0; dk < 5; dk++) for (int f = 0; f < 8; f++) for (int k = 0; k < (int)(sizeof dr / sizeof *dr); k++) {
        if (dk == 1 && (f > 2 || k > 3)) continue;
        if (dk >= 2 && k > 1) continue;
        if (!im[f]) continue;
        if (f > 3 && k > 3 && k != 6) continue;
        CGContextRef c = mk(8, 6, 0, dinfo[dk]);
        if (dk != 4) { CGContextSetRGBFillColor(c, 0.2, 0.4, 0.6, 1); CGContextFillRect(c, CGRectMake(0, 0, 8, 6)); }
        CGContextSetAlpha(c, dr[k].alpha);
        CGContextDrawImage(c, CGRectMake(dr[k].x, dr[k].y, dr[k].w, dr[k].h), im[f]);
        sprintf(tag, "draw.%s.f%d.d%d", dr[k].name, f, dk); dump(tag, c);
        CGContextRelease(c);
    }
    /* rotated and clipped */
    for (int f = 0; f < 3; f++) {
        CGContextRef c = mk(8, 6, 0, dinfo[0]);
        CGContextSetRGBFillColor(c, 0.2, 0.4, 0.6, 1); CGContextFillRect(c, CGRectMake(0, 0, 8, 6));
        CGContextTranslateCTM(c, 6, 0); CGContextRotateCTM(c, 3.14159265358979323846 / 2);
        CGContextDrawImage(c, CGRectMake(0, 0, 4, 3), im[f]);
        sprintf(tag, "draw.rot90.f%d", f); dump(tag, c); CGContextRelease(c);
        c = mk(8, 6, 0, dinfo[0]);
        CGContextSetRGBFillColor(c, 0.2, 0.4, 0.6, 1); CGContextFillRect(c, CGRectMake(0, 0, 8, 6));
        CGContextClipToRect(c, CGRectMake(3, 2, 2.5, 2.5));
        CGContextDrawImage(c, CGRectMake(2, 1, 4, 3), im[f]);
        sprintf(tag, "draw.clip.f%d", f); dump(tag, c); CGContextRelease(c);
        c = mk(8, 6, 0, dinfo[0]);
        CGContextSetRGBFillColor(c, 0.2, 0.4, 0.6, 1); CGContextFillRect(c, CGRectMake(0, 0, 8, 6));
        CGContextConcatCTM(c, CGAffineTransformMake(1, 0.5, 0, 1, 0, 0));
        CGContextDrawImage(c, CGRectMake(1, 0, 4, 3), im[f]);
        sprintf(tag, "draw.shear.f%d", f); dump(tag, c); CGContextRelease(c);
    }
    /* gray destination, image with and without interpolation flag at 2x */
    for (int f = 0; f < 8; f++) if (im[f]) {
        CGContextRef c = mk(8, 6, 1, kCGImageAlphaNone);
        CGContextSetGrayFillColor(c, 0.5, 1); CGContextFillRect(c, CGRectMake(0, 0, 8, 6));
        CGContextDrawImage(c, CGRectMake(2, 1, 4, 3), im[f]);
        sprintf(tag, "draw.graydest.f%d", f); dump(tag, c); CGContextRelease(c);
    }
    {
        unsigned char *buf = calloc(16 * 3, 1); pack(buf, 16, "rgba", 1);
        CGDataProviderRef p = CGDataProviderCreateWithData(NULL, buf, 48, NULL);
        CGImageRef ii = CGImageCreate(4, 3, 8, 32, 16, rgb, kCGImageAlphaPremultipliedLast, p, NULL, true, 0);
        CGContextRef c = mk(8, 6, 0, dinfo[0]);
        CGContextDrawImage(c, CGRectMake(0, 0, 8, 6), ii); dump("draw.interp.up2", c); CGContextRelease(c);
        c = mk(8, 6, 0, dinfo[0]);
        CGContextDrawImage(c, CGRectMake(0, 0, 12, 9), ii); dump("draw.interp.up3", c); CGContextRelease(c);
        CGImageRelease(ii); CGDataProviderRelease(p);
    }
    /* resampling kernel: a 1-row gray picture with an impulse and with a step, scaled by several factors and qualities */
    {
        unsigned char imp[16] = {0}, stp[16] = {0}, r5[25] = {0};
        imp[6] = 255; for (int i = 8; i < 16; i++) stp[i] = 255; r5[12] = 255;
        const unsigned char *srcs[2] = {imp, stp};
        const char *nm[2] = {"imp", "step"};
        int widths[] = {16, 24, 32, 48, 64, 8, 4, 10, 40};
        int quals[] = {-1, 0, 1, 2, 3, 4};
        for (int si = 0; si < 2; si++) for (int wi = 0; wi < 9; wi++) for (int qi = 0; qi < 6; qi++) for (int ip = 0; ip < 2; ip++) {
            if (ip && (qi != 0 || wi > 3)) continue;
            CGDataProviderRef p = CGDataProviderCreateWithData(NULL, srcs[si], 16, NULL);
            CGImageRef ii = CGImageCreate(16, 1, 8, 8, 16, gray, kCGImageAlphaNone, p, NULL, ip, 0);
            CGContextRef c = mk(64, 1, 1, kCGImageAlphaNone);
            if (quals[qi] >= 0) CGContextSetInterpolationQuality(c, quals[qi]);
            if (si == 1) { CGContextSetGrayFillColor(c, 0, 1); }
            CGContextDrawImage(c, CGRectMake(0, 0, widths[wi], 1), ii);
            sprintf(tag, "kern.%s.w%d.q%d.i%d", nm[si], widths[wi], quals[qi], ip); dump(tag, c);
            CGContextRelease(c); CGImageRelease(ii); CGDataProviderRelease(p);
        }
        /* vertical, fractional offset, and 2D */
        for (int vi = 0; vi < 3; vi++) {
            CGDataProviderRef p = CGDataProviderCreateWithData(NULL, imp, 16, NULL);
            CGImageRef ii = CGImageCreate(1, 16, 8, 8, 1, gray, kCGImageAlphaNone, p, NULL, false, 0);
            CGContextRef c = mk(1, 64, 1, kCGImageAlphaNone);
            CGContextDrawImage(c, CGRectMake(0, vi == 2 ? 0.37 : 0, 1, vi == 0 ? 32 : 48), ii);
            sprintf(tag, "kern.vert%d", vi); dump(tag, c); CGContextRelease(c); CGImageRelease(ii); CGDataProviderRelease(p);
        }
        for (int fo = 0; fo < 4; fo++) {
            CGDataProviderRef p = CGDataProviderCreateWithData(NULL, imp, 16, NULL);
            CGImageRef ii = CGImageCreate(16, 1, 8, 8, 16, gray, kCGImageAlphaNone, p, NULL, false, 0);
            CGContextRef c = mk(64, 1, 1, kCGImageAlphaNone);
            CGContextDrawImage(c, CGRectMake(0.25 * fo + 0.1, 0, 32, 1), ii);
            sprintf(tag, "kern.off%d", fo); dump(tag, c); CGContextRelease(c); CGImageRelease(ii); CGDataProviderRelease(p);
        }
        CGDataProviderRef p = CGDataProviderCreateWithData(NULL, r5, 25, NULL);
        CGImageRef ii = CGImageCreate(5, 5, 8, 8, 5, gray, kCGImageAlphaNone, p, NULL, false, 0);
        CGContextRef c = mk(15, 15, 1, kCGImageAlphaNone);
        CGContextDrawImage(c, CGRectMake(0, 0, 15, 15), ii); dump("kern.2d", c);
        CGContextRelease(c); CGImageRelease(ii); CGDataProviderRelease(p);
        c = mk(4, 4, 1, kCGImageAlphaNone);
        printf("iq.default %d\n", (int)CGContextGetInterpolationQuality(c));
        for (int q = 0; q < 5; q++) { CGContextSetInterpolationQuality(c, q); printf("iq.set%d %d\n", q, (int)CGContextGetInterpolationQuality(c)); }
        CGContextSetInterpolationQuality(c, 2); CGContextSaveGState(c); CGContextSetInterpolationQuality(c, 3); CGContextRestoreGState(c);
        printf("iq.restore %d\n", (int)CGContextGetInterpolationQuality(c));
        CGContextRelease(c);
    }
    /* 2D weights: a 5x5 picture with one centre pixel, scaled 4x at four origin offsets, three impulse values */
    {
        int vals[3] = {255, 200, 77};
        double offs[4][2] = {{0, 0}, {0.5, 0.5}, {0.5, 0}, {0, 0.5}};
        for (int vi = 0; vi < 3; vi++) for (int oi = 0; oi < 4; oi++) {
            unsigned char r5[25] = {0}; r5[12] = (unsigned char)vals[vi];
            CGDataProviderRef p = CGDataProviderCreateWithData(NULL, r5, 25, NULL);
            CGImageRef ii = CGImageCreate(5, 5, 8, 8, 5, gray, kCGImageAlphaNone, p, NULL, false, 0);
            CGContextRef c = mk(20, 20, 1, kCGImageAlphaNone);
            CGContextDrawImage(c, CGRectMake(offs[oi][0], -offs[oi][1], 20, 20), ii);
            sprintf(tag, "kern2.v%d.o%d", vi, oi); dump(tag, c);
            CGContextRelease(c); CGImageRelease(ii); CGDataProviderRelease(p);
        }
        /* colour: a red/transparent edge to see whether the colour is blended premultiplied */
        unsigned char px[8] = {255, 0, 0, 255, 0, 0, 255, 0}; /* rgba: opaque red, then blue with alpha 0 (premultiplied) */
        CGDataProviderRef p = CGDataProviderCreateWithData(NULL, px, 8, NULL);
        CGImageRef ii = CGImageCreate(2, 1, 8, 32, 8, rgb, kCGImageAlphaPremultipliedLast, p, NULL, false, 0);
        CGContextRef c = mk(8, 1, 0, dinfo[0]);
        CGContextDrawImage(c, CGRectMake(0, 0, 8, 1), ii); dump("kern.alpha", c);
        CGContextRelease(c); CGImageRelease(ii); CGDataProviderRelease(p);
        unsigned char px2[8] = {255, 0, 0, 255, 0, 0, 255, 128};
        p = CGDataProviderCreateWithData(NULL, px2, 8, NULL);
        ii = CGImageCreate(2, 1, 8, 32, 8, rgb, kCGImageAlphaLast_, p, NULL, false, 0);
        c = mk(8, 1, 0, dinfo[0]);
        CGContextDrawImage(c, CGRectMake(0, 0, 8, 1), ii); dump("kern.alpha2", c);
        CGContextRelease(c); CGImageRelease(ii); CGDataProviderRelease(p);
    }
    /* contexts to images, copy semantics, sub-images */
    for (int f = 0; f < 8; f++) {
        CGBitmapInfo fi[] = {kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little, kCGImageAlphaPremultipliedLast, kCGImageAlphaNoneSkipFirst,
                             kCGImageAlphaPremultipliedFirst, kCGImageAlphaNoneSkipLast, 0, 0, 0};
        if (f == 5) { CGContextRef c = mk(5, 3, 1, kCGImageAlphaNone); CGContextSetGrayFillColor(c, 0.3, 1); CGContextFillRect(c, CGRectMake(0, 0, 5, 3));
            CGImageRef i2 = CGBitmapContextCreateImage(c); printf("ctximg5 %d %zu %zu %zu %zu %zu %u\n", i2 != NULL, CGImageGetWidth(i2), CGImageGetHeight(i2), CGImageGetBitsPerPixel(i2), CGImageGetBytesPerRow(i2), CGImageGetBitsPerComponent(i2), (unsigned)CGImageGetBitmapInfo(i2));
            CGImageRelease(i2); CGContextRelease(c); continue; }
        if (f > 4) continue;
        CGContextRef c = mk(5, 3, 0, fi[f]);
        CGContextSetRGBFillColor(c, 1, 0.5, 0.25, 0.75); CGContextFillRect(c, CGRectMake(1, 1, 3, 2));
        CGImageRef i2 = CGBitmapContextCreateImage(c);
        printf("ctximg%d %d %zu %zu %zu %zu %zu %u %u cs=%d interp=%d\n", f, i2 != NULL, CGImageGetWidth(i2), CGImageGetHeight(i2), CGImageGetBitsPerPixel(i2),
               CGImageGetBytesPerRow(i2), CGImageGetBitsPerComponent(i2), (unsigned)CGImageGetBitmapInfo(i2), (unsigned)CGImageGetAlphaInfo(i2),
               CGImageGetColorSpace(i2) == rgb, (int)CGImageGetShouldInterpolate(i2));
        CGContextSetRGBFillColor(c, 0, 1, 0, 1); CGContextFillRect(c, CGRectMake(0, 0, 5, 3)); /* the image must not change */
        CGContextRef d = mk(5, 3, 0, fi[f]);
        CGContextDrawImage(d, CGRectMake(0, 0, 5, 3), i2);
        sprintf(tag, "ctximg%d.copy", f); dump(tag, d); CGContextRelease(d);
        sprintf(tag, "ctximg%d.cget", f); printf("%s %zu %u %u %d\n", tag, CGBitmapContextGetBitsPerPixel(c), (unsigned)CGBitmapContextGetBitmapInfo(c), (unsigned)CGBitmapContextGetAlphaInfo(c), CGBitmapContextGetColorSpace(c) == rgb);
        CGImageRelease(i2); CGContextRelease(c);
    }
    {
        struct { double x, y, w, h; } sub[] = {{1, 1, 2, 2}, {0, 0, 4, 3}, {1.5, 0.5, 2, 2}, {-1, -1, 3, 3}, {2, 1, 10, 10}, {5, 5, 1, 1}, {1, 1, 0, 2}, {0.2, 0.2, 0.2, 0.2}, {1, 0, 2.1, 1.1}};
        for (int k = 0; k < 9; k++) {
            CGImageRef s = CGImageCreateWithImageInRect(im[0], CGRectMake(sub[k].x, sub[k].y, sub[k].w, sub[k].h));
            printf("sub%d %d", k, s != NULL);
            if (s) {
                printf(" %zu %zu %zu %zu %u", CGImageGetWidth(s), CGImageGetHeight(s), CGImageGetBitsPerPixel(s), CGImageGetBytesPerRow(s), (unsigned)CGImageGetBitmapInfo(s));
                printf("\n");
                CGContextRef c = mk(8, 6, 0, dinfo[0]);
                CGContextDrawImage(c, CGRectMake(1, 1, (double)CGImageGetWidth(s), (double)CGImageGetHeight(s)), s);
                sprintf(tag, "sub%d.draw", k); dump(tag, c); CGContextRelease(c);
                CGImageRelease(s);
            } else printf("\n");
        }
    }
    for (int f = 0; f < 8; f++) if (im[f]) CGImageRelease(im[f]);
    CGColorSpaceRelease(rgb); CGColorSpaceRelease(gray);
}

static void dashes(void) {
    char tag[96];
    CGFloat d1[] = {4, 2}, d2[] = {3}, d3[] = {1, 2, 3}, d4[] = {5, 3, 1, 3}, d5[] = {2.5, 1.5};
    struct { const CGFloat *l; size_t n; double ph; } ds[] = {{d1, 2, 0}, {d1, 2, 1}, {d1, 2, 3.5}, {d1, 2, -1}, {d2, 1, 0}, {d2, 1, 2}, {d3, 3, 0}, {d4, 4, 2}, {d5, 2, 0}, {d1, 2, 100.25}};
    for (int cap = 0; cap < 3; cap++) for (int k = 0; k < 10; k++) for (int shape = 0; shape < 3; shape++) {
        if (cap > 0 && k > 3 && k < 9) continue;
        CGContextRef c = mk(24, 12, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        CGContextSetRGBStrokeColor(c, 1, 0, 0, 1);
        CGContextSetLineWidth(c, shape == 1 ? 2 : 1); CGContextSetLineCap(c, cap);
        CGContextSetLineDash(c, ds[k].ph, ds[k].l, ds[k].n);
        if (shape == 0) { CGContextMoveToPoint(c, 1, 6.5); CGContextAddLineToPoint(c, 22, 6.5); }
        else if (shape == 1) { CGContextMoveToPoint(c, 2, 3); CGContextAddLineToPoint(c, 20, 3); CGContextAddLineToPoint(c, 20, 10); }
        else { CGContextAddRect(c, CGRectMake(2.5, 2.5, 18, 7)); }
        CGContextStrokePath(c);
        sprintf(tag, "dash.c%d.d%d.s%d", cap, k, shape); dump(tag, c); CGContextRelease(c);
    }
    CGContextRef c = mk(8, 4, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
    CGFloat zero[] = {0, 0}, neg[] = {-1, 2}, z2[] = {2, 0};
    CGContextSetRGBStrokeColor(c, 1, 0, 0, 1); CGContextSetLineWidth(c, 1);
    CGContextSetLineDash(c, 0, d1, 2); CGContextSetLineDash(c, 0, NULL, 0); /* off again */
    CGContextMoveToPoint(c, 0, 1.5); CGContextAddLineToPoint(c, 8, 1.5); CGContextStrokePath(c); dump("dash.off", c);
    CGContextSetLineDash(c, 0, neg, 2); CGContextSetLineDash(c, 0, zero, 2); CGContextMoveToPoint(c, 0, 2.5); CGContextAddLineToPoint(c, 8, 2.5); CGContextStrokePath(c); dump("dash.zero", c);
    CGContextSetLineDash(c, 0, z2, 2); CGContextMoveToPoint(c, 0, 0.5); CGContextAddLineToPoint(c, 8, 0.5); CGContextStrokePath(c); dump("dash.z2", c);
    CGContextRelease(c);
}


static void tri(CGContextRef c, double x0, double y0, double x1, double y1, double x2, double y2) {
    CGContextMoveToPoint(c, x0, y0); CGContextAddLineToPoint(c, x1, y1); CGContextAddLineToPoint(c, x2, y2); CGContextClosePath(c);
}
static void clips(void) {
    char tag[96];
    const CGBitmapInfo bi = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
    /* path clips, then a fill of the whole context; variants: 0 integer rect, 1 fractional rect, 2 triangle, 3 ellipse,
       4 even-odd nested rects, 5 nonzero nested rects, 6 two triangles, 7 empty path, 8 rotated rect, 9 scaled ctm rect */
    for (int v = 0; v < 12; v++) for (int mode = 0; mode < 2; mode++) {
        CGContextRef c = mk(12, 10, mode == 2, bi);
        CGContextSetRGBFillColor(c, 1, 1, 1, 1); CGContextFillRect(c, CGRectMake(0, 0, 12, 10));
        if (v == 0) CGContextAddRect(c, CGRectMake(2, 3, 6, 4));
        if (v == 1) CGContextAddRect(c, CGRectMake(2.5, 3.25, 5.5, 3.5));
        if (v == 2) tri(c, 1, 1, 11, 2, 5, 9);
        if (v == 3) CGContextAddEllipseInRect(c, CGRectMake(1, 1, 10, 8));
        if (v == 4 || v == 5) { CGContextAddRect(c, CGRectMake(1, 1, 10, 8)); CGContextAddRect(c, CGRectMake(3, 3, 6, 4)); }
        if (v == 6) { tri(c, 1, 1, 9, 1, 1, 9); tri(c, 11, 9, 3, 9, 11, 1); }
        if (v == 8) { CGContextRotateCTM(c, 0.3); CGContextAddRect(c, CGRectMake(3, 0, 6, 5)); }
        if (v == 10) { CGContextMoveToPoint(c, 2, 2); CGContextAddCurveToPoint(c, 4, 12, 10, 12, 11, 3); CGContextClosePath(c); }
        if (v == 11) { CGContextRotateCTM(c, -0.5); CGContextClipToRect(c, CGRectMake(3, 3, 6, 4)); }
        if (v == 9) { CGContextScaleCTM(c, 2, 1.5); CGContextAddRect(c, CGRectMake(1, 1, 3.25, 4)); }
        if (v == 4) CGContextEOClip(c); else if (v != 11) CGContextClip(c);
        CGContextSetRGBFillColor(c, 0, 0, 1, mode ? 0.5 : 1);
        CGContextConcatCTM(c, CGAffineTransformInvert(CGContextGetCTM(c))); /* back to base */
        CGContextFillRect(c, CGRectMake(0, 0, 12, 10));
        sprintf(tag, "clip.v%d.m%d", v, mode); dump(tag, c);
        CGRect bb = CGContextGetClipBoundingBox(c); sprintf(tag, "clip.v%d.m%d.bbox", v, mode); pr(tag, bb);
        sprintf(tag, "clip.v%d.m%d.pathempty", v, mode); pb(tag, CGContextIsPathEmpty(c));
        CGContextRelease(c);
    }
    /* gray destination, nested clips, save/restore */
    {
        CGContextRef c = mk(12, 10, 1, 0);
        CGContextSetGrayFillColor(c, 1, 1); CGContextFillRect(c, CGRectMake(0, 0, 12, 10));
        CGContextSaveGState(c);
        CGContextAddEllipseInRect(c, CGRectMake(1, 1, 10, 8)); CGContextClip(c);
        CGContextSaveGState(c);
        tri(c, 0, 0, 12, 0, 0, 10); CGContextClip(c);
        CGContextSetGrayFillColor(c, 0.25, 1); CGContextFillRect(c, CGRectMake(0, 0, 12, 10));
        dump("clipgray.nested", c);
        CGContextRestoreGState(c);
        CGContextSetGrayFillColor(c, 0.5, 0.5); CGContextFillRect(c, CGRectMake(0, 0, 12, 10));
        dump("clipgray.one", c);
        CGContextRestoreGState(c);
        pr("clipgray.bbox", CGContextGetClipBoundingBox(c));
        CGContextSetGrayFillColor(c, 0, 1); CGContextFillRect(c, CGRectMake(0, 0, 1, 1));
        dump("clipgray.after", c);
        CGContextRelease(c);
    }
    /* clip to rects, bounding box, rect clip then path clip */
    {
        CGContextRef c = mk(12, 10, 0, bi);
        CGRect rs[] = {CGRectMake(1, 1, 4, 3), CGRectMake(3, 2, 6, 5), CGRectMake(10.5, 8.5, 3, 3)};
        pr("cliprects.bbox0", CGContextGetClipBoundingBox(c));
        CGContextClipToRects(c, rs, 3);
        pr("cliprects.bbox", CGContextGetClipBoundingBox(c));
        CGContextSetRGBFillColor(c, 1, 0, 0, 1); CGContextFillRect(c, CGRectMake(0, 0, 12, 10));
        dump("cliprects", c);
        CGContextRelease(c);
        c = mk(12, 10, 0, bi);
        CGContextClipToRect(c, CGRectMake(2.5, 2.5, 7, 5));
        pr("cliprect.bbox", CGContextGetClipBoundingBox(c));
        CGContextTranslateCTM(c, 3, 2);
        pr("cliprect.bbox.t", CGContextGetClipBoundingBox(c));
        CGContextClipToRect(c, CGRectMake(100, 100, 1, 1));
        pr("cliprect.bbox.empty", CGContextGetClipBoundingBox(c));
        CGContextRelease(c);
    }
    /* path state queries */
    {
        CGContextRef c = mk(12, 10, 0, bi);
        pb("pathq.empty0", CGContextIsPathEmpty(c)); pp("pathq.cur0", CGContextGetPathCurrentPoint(c)); pr("pathq.bb0", CGContextGetPathBoundingBox(c));
        CGContextMoveToPoint(c, 1, 2);
        pb("pathq.empty1", CGContextIsPathEmpty(c)); pp("pathq.cur1", CGContextGetPathCurrentPoint(c)); pr("pathq.bb1", CGContextGetPathBoundingBox(c));
        CGContextAddLineToPoint(c, 5, 3.5); CGContextAddCurveToPoint(c, 6, 8, 2, 8, 1, 6);
        pb("pathq.empty2", CGContextIsPathEmpty(c)); pp("pathq.cur2", CGContextGetPathCurrentPoint(c)); pr("pathq.bb2", CGContextGetPathBoundingBox(c));
        CGPathRef cp = CGContextCopyPath(c); pr("pathq.copy.bb", CGPathGetBoundingBox(cp)); pp("pathq.copy.cur", CGPathGetCurrentPoint(cp)); CGPathRelease(cp);
        CGContextScaleCTM(c, 2, 0.5); CGContextTranslateCTM(c, 1, 1);
        pp("pathq.cur.scaled", CGContextGetPathCurrentPoint(c)); pr("pathq.bb.scaled", CGContextGetPathBoundingBox(c));
        CGContextAddLineToPoint(c, 4, 4);
        pp("pathq.cur.scaled2", CGContextGetPathCurrentPoint(c)); pr("pathq.bb.scaled2", CGContextGetPathBoundingBox(c));
        cp = CGContextCopyPath(c); pr("pathq.copy2.bb", CGPathGetBoundingBox(cp)); CGPathRelease(cp);
        CGContextBeginPath(c);
        cp = CGContextCopyPath(c); pb("pathq.copy.empty", CGPathIsEmpty(cp)); CGPathRelease(cp);
        CGContextRelease(c);
    }
    /* DrawPath modes, FillRects, StrokeRectWithWidth, SetStrokeColorWithColor */
    for (int mode = 0; mode < 5; mode++) {
        CGContextRef c = mk(12, 10, 0, bi);
        CGContextSetRGBFillColor(c, 0, 0, 1, 1); CGContextSetRGBStrokeColor(c, 1, 0, 0, 0.5); CGContextSetLineWidth(c, 2);
        CGContextAddRect(c, CGRectMake(2.5, 2.5, 3, 3)); CGContextAddRect(c, CGRectMake(3.5, 3.5, 1, 1)); CGContextAddEllipseInRect(c, CGRectMake(5, 4, 6, 5));
        CGContextDrawPath(c, mode);
        sprintf(tag, "drawpath.m%d", mode); dump(tag, c); pb("drawpath.empty", CGContextIsPathEmpty(c));
        CGContextRelease(c);
    }
    {
        CGContextRef c = mk(12, 10, 0, bi);
        CGRect rs[] = {CGRectMake(0, 0, 3, 3), CGRectMake(2, 2, 3, 3), CGRectMake(8.5, 6.5, 2, 2)};
        CGContextSetRGBFillColor(c, 0, 1, 0, 0.5); CGContextFillRects(c, rs, 3); dump("fillrects", c);
        CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
        CGFloat comp[] = {0, 0.5, 1, 1}; CGColorRef col = CGColorCreate(rgb, comp);
        CGContextSetStrokeColorWithColor(c, col); CGContextSetLineWidth(c, 3);
        CGContextStrokeRectWithWidth(c, CGRectMake(5.5, 1.5, 4, 3), 1); dump("strokerectw", c);
        CGContextStrokeRect(c, CGRectMake(1.5, 5.5, 4, 3)); dump("strokerect.after", c);
        CGColorRelease(col); CGColorSpaceRelease(rgb);
        CGContextRelease(c);
    }
}

static void gradients(void) {
    char tag[96];
    const CGBitmapInfo bi = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB(), gry = CGColorSpaceCreateDeviceGray();
    CGFloat bw[] = {0, 0, 0, 1, 1, 1, 1, 1};
    CGFloat rb[] = {1, 0, 0, 1, 0, 0, 1, 1};
    CGFloat three[] = {1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 1}; CGFloat loc3[] = {0, 0.3, 1};
    CGFloat tr[] = {1, 0, 0, 1, 0, 0, 1, 0};
    CGFloat gg[] = {0, 1, 1, 0.25};
    struct { CGColorSpaceRef cs; const CGFloat *c; const CGFloat *l; size_t n; } gs[] = {
        {rgb, bw, NULL, 2}, {rgb, rb, NULL, 2}, {rgb, three, loc3, 3}, {rgb, three, NULL, 3}, {rgb, tr, NULL, 2}, {gry, gg, NULL, 2}};
    struct { double sx, sy, ex, ey; } ln[] = {{0, 2, 16, 2}, {0.5, 0, 15.5, 6}, {16, 2, 0, 2}, {4, 1, 12, 5}, {3.3, 3, 3.3 + 1e-3, 3}};
    for (int gi = 0; gi < 6; gi++) {
        CGGradientRef g = CGGradientCreateWithColorComponents(gs[gi].cs, gs[gi].c, gs[gi].l, gs[gi].n);
        pb("grad.created", g != NULL);
        for (int li = 0; li < 5; li++) for (int opt = 0; opt < 4; opt += (li == 0 ? 1 : 3)) {
            if (gi >= 4 && li > 1) continue;
            CGContextRef c = mk(16, 6, 0, bi);
            CGContextSetRGBFillColor(c, 1, 1, 1, 1); CGContextFillRect(c, CGRectMake(0, 0, 16, 6));
            if (gi == 5) { CGContextRelease(c); c = mk(16, 6, 1, 0); }
            CGContextDrawLinearGradient(c, g, CGPointMake(ln[li].sx, ln[li].sy), CGPointMake(ln[li].ex, ln[li].ey), opt);
            sprintf(tag, "grad.g%d.l%d.o%d", gi, li, opt); dump(tag, c); CGContextRelease(c);
        }
        CGGradientRelease(g);
    }
    /* clipped, with ctm, with context alpha */
    {
        CGGradientRef g = CGGradientCreateWithColorComponents(rgb, rb, NULL, 2);
        CGContextRef c = mk(16, 6, 0, bi);
        CGContextSetAlpha(c, 0.5); CGContextClipToRect(c, CGRectMake(2, 1, 10, 4)); CGContextScaleCTM(c, 0.5, 2);
        CGContextDrawLinearGradient(c, g, CGPointMake(0, 0), CGPointMake(32, 0), 3);
        dump("grad.clipctm", c);
        CGGradientRelease(g); CGContextRelease(c);
    }
    CGColorSpaceRelease(rgb); CGColorSpaceRelease(gry);
}

static void gradprobe(void) {
    const CGBitmapInfo bi = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB(), gry = CGColorSpaceCreateDeviceGray();
    CGFloat bw[] = {0, 0, 0, 1, 1, 1, 1, 1}, half[] = {0.5, 0.5, 0.5, 1, 0.5, 0.5, 0.5, 1}, q[] = {0.25, 0.25, 0.25, 1, 0.25, 0.25, 0.25, 1};
    CGFloat gw[] = {0, 1, 1, 1}, ro[] = {1, 0, 0, 1, 1, 0, 0, 0};
    struct { const char *name; int w, h, gray; CGColorSpaceRef cs; const CGFloat *c; double sx, ex; int opt; int white; } P[] = {
        {"p256", 256, 4, 0, rgb, bw, 0, 256, 0, 0}, {"p64", 64, 4, 0, rgb, bw, 0, 64, 0, 0}, {"p1000", 1000, 2, 0, rgb, bw, 0, 1000, 0, 0},
        {"p256g", 256, 4, 1, gry, gw, 0, 256, 0, 0}, {"phalf", 64, 8, 0, rgb, half, 0, 64, 0, 0}, {"pq", 64, 8, 0, rgb, q, 0, 64, 0, 0},
        {"p90", 100, 3, 0, rgb, bw, 10, 90, 3, 0}, {"palpha", 64, 4, 0, rgb, ro, 0, 64, 0, 1}, {"p256o", 256, 4, 0, rgb, bw, 0.5, 255.5, 3, 0},
    };
    for (size_t i = 0; i < sizeof P / sizeof *P; i++) {
        CGGradientRef g = CGGradientCreateWithColorComponents(P[i].cs, P[i].c, NULL, 2);
        CGContextRef c = mk(P[i].w, P[i].h, P[i].gray, P[i].gray ? 0 : bi);
        if (P[i].white) { CGContextSetRGBFillColor(c, 1, 1, 1, 1); CGContextFillRect(c, CGRectMake(0, 0, P[i].w, P[i].h)); }
        CGContextDrawLinearGradient(c, g, CGPointMake(P[i].sx, 1), CGPointMake(P[i].ex, 1), P[i].opt);
        char tag[64]; sprintf(tag, "gp.%s", P[i].name); dump(tag, c);
        CGGradientRelease(g); CGContextRelease(c);
    }
    CGColorSpaceRelease(rgb); CGColorSpaceRelease(gry);
}

/* dither matrix probe: a constant-colour gradient whose value sits between two byte values, in 32 fractional steps;
 * the pixels that round up show the threshold of each pixel of the (16 x 16 ?) pattern; three channels with different bases */
static void ditherprobe(void) {
    const CGBitmapInfo bi = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    for (int j = 0; j < 32; j++) {
        double f = (j + 0.5) / 32;
        CGFloat comp[] = {(100 + f) / 255, (60 + f) / 255, (200 + f) / 255, 1, (100 + f) / 255, (60 + f) / 255, (200 + f) / 255, 1};
        CGGradientRef g = CGGradientCreateWithColorComponents(rgb, comp, NULL, 2);
        CGContextRef c = mk(16, 32, 0, bi);
        CGContextDrawLinearGradient(c, g, CGPointMake(0, 0), CGPointMake(16, 0), 3);
        char tag[64]; sprintf(tag, "dp.j%d", j); dump(tag, c);
        CGGradientRelease(g); CGContextRelease(c);
    }
    /* the same at a translated origin: does the pattern follow the device pixel or the gradient origin? */
    {
        double f = 0.5; CGFloat comp[] = {(100 + f) / 255, (100 + f) / 255, (100 + f) / 255, 1, (100 + f) / 255, (100 + f) / 255, (100 + f) / 255, 1};
        CGGradientRef g = CGGradientCreateWithColorComponents(rgb, comp, NULL, 2);
        CGContextRef c = mk(16, 8, 0, bi);
        CGContextTranslateCTM(c, 3, 2); CGContextDrawLinearGradient(c, g, CGPointMake(-10, 0), CGPointMake(26, 0), 3);
        dump("dp.translated", c); CGGradientRelease(g); CGContextRelease(c);
    }
    CGColorSpaceRelease(rgb);
}

static void ditherprobe2(void) {
    const CGBitmapInfo bi = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    for (int j = 0; j < 256; j++) {
        double f = (j + 0.5) / 256;
        CGFloat comp[] = {(100 + f) / 255, (100 + f) / 255, (100 + f) / 255, 1, (100 + f) / 255, (100 + f) / 255, (100 + f) / 255, 1};
        CGGradientRef g = CGGradientCreateWithColorComponents(rgb, comp, NULL, 2);
        CGContextRef c = mk(16, 16, 0, bi);
        CGContextDrawLinearGradient(c, g, CGPointMake(0, 0), CGPointMake(16, 0), 3);
        char tag[64]; sprintf(tag, "dq.j%d", j); dump(tag, c);
        CGGradientRelease(g); CGContextRelease(c);
    }
    CGColorSpaceRelease(rgb);
}

/* slow ramps: one byte level over the whole width, so the dither pattern of 16 rows reads g(x) to 1/16 */
static void gradprobe3(void) {
    const CGBitmapInfo bi = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    struct { const char *n; int w; double sx, ex; double c0, c1; int vert; } P[] = {
        {"slow256", 256, 0, 256, 100, 101, 0}, {"slow64", 64, 0, 64, 100, 101, 0}, {"slow256b", 256, 0, 256, 100.5, 101.5, 0}, {"slow256o", 256, 64, 192, 100, 101, 0},
        {"slow256v", 256, 0, 256, 100, 101, 1}, {"slow17", 17, 0, 17, 100, 101, 0},
    };
    for (size_t i = 0; i < sizeof P / sizeof *P; i++) {
        CGFloat comp[] = {P[i].c0 / 255, P[i].c0 / 255, P[i].c0 / 255, 1, P[i].c1 / 255, P[i].c1 / 255, P[i].c1 / 255, 1};
        CGGradientRef g = CGGradientCreateWithColorComponents(rgb, comp, NULL, 2);
        int w = P[i].vert ? 16 : P[i].w, h = P[i].vert ? P[i].w : 16;
        CGContextRef c = mk(w, h, 0, bi);
        if (P[i].vert) CGContextDrawLinearGradient(c, g, CGPointMake(0, P[i].sx), CGPointMake(0, P[i].ex), 3);
        else CGContextDrawLinearGradient(c, g, CGPointMake(P[i].sx, 0), CGPointMake(P[i].ex, 0), 3);
        char tag[64]; sprintf(tag, "gs.%s", P[i].n); dump(tag, c);
        CGGradientRelease(g); CGContextRelease(c);
    }
    CGColorSpaceRelease(rgb);
}

/* full-range ramps of different widths / geometry, to find what Apple quantises (per-column value is read back with the dither matrix) */
static void gradprobe4(void) {
    const CGBitmapInfo bi = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    CGFloat bw[] = {0, 0, 0, 1, 1, 1, 1, 1}, mid[] = {0.4, 0.4, 0.4, 1, 0.6, 0.6, 0.6, 1};
    struct { const char *n; int w; double sx, ex, scale; const CGFloat *c; int vert; } P[] = {
        {"w32", 32, 0, 32, 1, bw, 0}, {"w48", 48, 0, 48, 1, bw, 0}, {"w96", 96, 0, 96, 1, bw, 0}, {"w128", 128, 0, 128, 1, bw, 0},
        {"w192", 192, 0, 192, 1, bw, 0}, {"w384", 384, 0, 384, 1, bw, 0}, {"w512", 512, 0, 512, 1, bw, 0},
        {"w64h", 64, 0, 128, 1, bw, 0}, {"w64o", 64, 10, 74, 1, bw, 0}, {"w64s", 64, 0, 32, 2, bw, 0}, {"w64v", 64, 0, 64, 1, bw, 1},
        {"m64", 64, 0, 64, 1, mid, 0}, {"m256", 256, 0, 256, 1, mid, 0}, {"w64r", 64, 64, 0, 1, bw, 0},
    };
    for (size_t i = 0; i < sizeof P / sizeof *P; i++) {
        CGGradientRef g = CGGradientCreateWithColorComponents(rgb, P[i].c, NULL, 2);
        int w = P[i].vert ? 16 : P[i].w, h = P[i].vert ? P[i].w : 16;
        CGContextRef c = mk(w, h, 0, bi);
        CGContextScaleCTM(c, P[i].scale, P[i].scale);
        if (P[i].vert) CGContextDrawLinearGradient(c, g, CGPointMake(0, P[i].sx), CGPointMake(0, P[i].ex), 3);
        else CGContextDrawLinearGradient(c, g, CGPointMake(P[i].sx, 0), CGPointMake(P[i].ex, 0), 3);
        char tag[64]; sprintf(tag, "g4.%s", P[i].n); dump(tag, c);
        CGGradientRelease(g); CGContextRelease(c);
    }
    CGColorSpaceRelease(rgb);
}

/* cell count of the lookup table versus gradient length: long ramps seen through a 64 px window, fractional lengths */
static void gradprobe5(void) {
    const CGBitmapInfo bi = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    CGFloat bw[] = {0, 0, 0, 1, 1, 1, 1, 1};
    static const double L[] = {100, 200, 300, 400, 500, 512, 600, 700, 800, 900, 1000, 1024, 1100, 1200, 1500, 2000, 4000, 100.5, 64.5, 63.5, 63, 20, 10, 5, 3};
    for (size_t i = 0; i < sizeof L / sizeof *L; i++) {
        CGGradientRef g = CGGradientCreateWithColorComponents(rgb, bw, NULL, 2);
        CGContextRef c = mk(64, 16, 0, bi);
        CGContextDrawLinearGradient(c, g, CGPointMake(0, 0), CGPointMake(L[i], 0), 3);
        char tag[64]; sprintf(tag, "g5.L%g", L[i]); dump(tag, c);
        CGGradientRelease(g); CGContextRelease(c);
    }
    /* three stops, alpha, and gray */
    {
        CGFloat comp[] = {1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 1}, loc[] = {0, 0.3, 1};
        CGGradientRef g = CGGradientCreateWithColorComponents(rgb, comp, loc, 3);
        CGContextRef c = mk(256, 16, 0, bi);
        CGContextDrawLinearGradient(c, g, CGPointMake(0, 0), CGPointMake(256, 0), 3);
        dump("g5.stops3", c); CGGradientRelease(g); CGContextRelease(c);
    }
    CGColorSpaceRelease(rgb);
}

/* the dither pattern of constant-colour gradients along other axes: vertical, reversed, diagonal */
static void ditherprobe3(void) {
    const CGBitmapInfo bi = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    static const double ax[3][4] = {{0, 0, 0, 16}, {16, 0, 0, 0}, {0, 0, 16, 16}};
    static const char *nm[3] = {"v", "r", "d"};
    for (int k = 0; k < 3; k++) for (int j = 0; j < 256; j += (k ? 4 : 1)) {
        double f = (j + 0.5) / 256;
        CGFloat comp[] = {(100 + f) / 255, (100 + f) / 255, (100 + f) / 255, 1, (100 + f) / 255, (100 + f) / 255, (100 + f) / 255, 1};
        CGGradientRef g = CGGradientCreateWithColorComponents(rgb, comp, NULL, 2);
        CGContextRef c = mk(16, 16, 0, bi);
        CGContextDrawLinearGradient(c, g, CGPointMake(ax[k][0], ax[k][1]), CGPointMake(ax[k][2], ax[k][3]), 3);
        char tag[64]; sprintf(tag, "dr.%s.j%d", nm[k], j); dump(tag, c);
        CGGradientRelease(g); CGContextRelease(c);
    }
    CGColorSpaceRelease(rgb);
}

/* radial gradients: concentric, offset, start radius > 0, extend options, a scaled CTM; black to white */
static void gradprobe6(void) {
    const CGBitmapInfo bi = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    CGFloat bw[] = {0, 0, 0, 1, 1, 1, 1, 1};
    struct { const char *n; double sx, sy, sr, ex, ey, er; int opt; double scale; } P[] = {
        {"conc", 32, 32, 0, 32, 32, 28, 3, 1}, {"conc0", 32, 32, 0, 32, 32, 28, 0, 1}, {"conc1", 32, 32, 0, 32, 32, 28, 1, 1}, {"conc2", 32, 32, 0, 32, 32, 28, 2, 1},
        {"ring", 32, 32, 8, 32, 32, 24, 3, 1}, {"ring0", 32, 32, 8, 32, 32, 24, 0, 1}, {"off", 24, 32, 0, 40, 32, 20, 3, 1}, {"off0", 24, 32, 0, 40, 32, 20, 0, 1},
        {"big", 32, 32, 0, 32, 32, 200, 3, 1}, {"sm", 32, 32, 0, 32, 32, 6, 3, 1}, {"sc", 16, 16, 0, 16, 16, 14, 3, 2}, {"inv", 32, 32, 28, 32, 32, 0, 3, 1},
    };
    for (size_t i = 0; i < sizeof P / sizeof *P; i++) {
        CGGradientRef g = CGGradientCreateWithColorComponents(rgb, bw, NULL, 2);
        CGContextRef c = mk(64, 64, 0, bi);
        CGContextScaleCTM(c, P[i].scale, P[i].scale);
        CGContextDrawRadialGradient(c, g, CGPointMake(P[i].sx, P[i].sy), P[i].sr, CGPointMake(P[i].ex, P[i].ey), P[i].er, P[i].opt);
        char tag[64]; sprintf(tag, "g6.%s", P[i].n); dump(tag, c);
        CGGradientRelease(g); CGContextRelease(c);
    }
    CGColorSpaceRelease(rgb);
}

/* radial gradients 2: which length decides the table size, the dither origin with one extend option, cones with a start radius */
static void gradprobe7(void) {
    const CGBitmapInfo bi = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    CGFloat bw[] = {0, 0, 0, 1, 1, 1, 1, 1};
    struct { const char *n; double sx, sy, sr, ex, ey, er; int opt; double scale; } P[] = {
        {"r20_24", 32, 32, 20, 32, 32, 24, 3, 1}, {"r24_20", 32, 32, 24, 32, 32, 20, 3, 1}, {"r10_15", 32, 32, 10, 32, 32, 15, 3, 1}, {"r15_10", 32, 32, 15, 32, 32, 10, 3, 1},
        {"r1_4", 32, 32, 1, 32, 32, 4, 3, 1}, {"r4_30", 32, 32, 4, 32, 32, 30, 3, 1},
        {"ring1", 32, 32, 8, 32, 32, 24, 1, 1}, {"ring2", 32, 32, 8, 32, 32, 24, 2, 1}, {"off1", 24, 32, 0, 40, 32, 20, 1, 1}, {"off2", 24, 32, 0, 40, 32, 20, 2, 1},
        {"cone3", 24, 32, 4, 40, 32, 12, 3, 1}, {"cone0", 24, 32, 4, 40, 32, 12, 0, 1}, {"cone1", 24, 32, 4, 40, 32, 12, 1, 1}, {"cone2", 24, 32, 4, 40, 32, 12, 2, 1},
        {"cone_d", 20, 20, 3, 44, 40, 9, 3, 1}, {"cone_d0", 20, 20, 3, 44, 40, 9, 0, 1}, {"conesc", 12, 16, 2, 20, 16, 6, 3, 2}, {"conesc0", 12, 16, 2, 20, 16, 6, 0, 2},
        {"sr_off", 28, 32, 0, 36, 32, 12, 3, 1}, {"sr_far", 16, 32, 0, 48, 32, 8, 3, 1}, {"sr_far0", 16, 32, 0, 48, 32, 8, 0, 1},
    };
    for (size_t i = 0; i < sizeof P / sizeof *P; i++) {
        CGGradientRef g = CGGradientCreateWithColorComponents(rgb, bw, NULL, 2);
        CGContextRef c = mk(64, 64, 0, bi);
        CGContextScaleCTM(c, P[i].scale, P[i].scale);
        CGContextDrawRadialGradient(c, g, CGPointMake(P[i].sx, P[i].sy), P[i].sr, CGPointMake(P[i].ex, P[i].ey), P[i].er, P[i].opt);
        char tag[64]; sprintf(tag, "g7.%s", P[i].n); dump(tag, c);
        CGGradientRelease(g); CGContextRelease(c);
    }
    CGColorSpaceRelease(rgb);
}

/* round 5: path functions added later */
static void paths2(void) {
    char t[96];
    CGAffineTransform xf = CGAffineTransformMake(1.5, 0.25, -0.5, 2, 7, -3);
    { CGRect rs[3] = {{{1, 2}, {3, 4}}, {{-5, 6}, {7, -8}}, {{0, 0}, {0, 5}}};
      CGMutablePathRef p = CGPathCreateMutable(); CGPathAddRects(p, NULL, rs, 3); dumppath("q.rects", p);
      CGMutablePathRef q = CGPathCreateMutable(); CGPathAddRects(q, &xf, rs, 2); dumppath("q.rectsx", q);
      CGMutablePathRef z = CGPathCreateMutable(); CGPathAddRects(z, NULL, rs, 0); dumppath("q.rects0", z); }
    double rel[][4] = {{0, 1, 3.14159, 0}, {1, 1, -2, 0.5}, {0, 0, 6.5, 1}, {0, 0, -6.5, 1}, {2, 3, 0, 0}, {0, 0, 1.2, -0.3}, {0, 0, 0.5, 5}};
    for (int i = 0; i < 7; i++) {
        CGMutablePathRef p = CGPathCreateMutable();
        CGPathAddRelativeArc(p, NULL, rel[i][0], rel[i][1], 10, rel[i][3], rel[i][2]);
        sprintf(t, "q.rel%d", i); dumppath(t, p);
        CGMutablePathRef q = CGPathCreateMutable(); CGPathMoveToPoint(q, NULL, -3, -3);
        CGPathAddRelativeArc(q, &xf, rel[i][0], rel[i][1], 4, rel[i][3], rel[i][2]);
        sprintf(t, "q.relm%d", i); dumppath(t, q);
    }
    /* arc to point: right angle, acute, obtuse, collinear, zero and negative radius, big radius, with transform, without current point */
    double a2p[][7] = {{0, 0, 10, 0, 10, 10, 3}, {0, 0, 10, 0, 20, 5, 2}, {0, 0, 10, 0, 0, 10, 4}, {0, 0, 10, 0, 20, 0, 3}, {0, 0, 10, 0, 10, 10, 0},
                       {0, 0, 10, 0, 10, 10, -3}, {0, 0, 10, 0, 10, 10, 50}, {5, 5, 10, 0, 10, 10, 3}, {0, 0, 10, 0, 5, 0, 2}, {0, 0, 10, 0, 10, 10, 1e-9},
                       {0, 0, 10, 10, 10, 20, 7}, {0, 0, 10, 0, 9, 1, 3}, {0, 0, 10, 0, 10, -10, 3}};
    for (int i = 0; i < 13; i++) {
        CGMutablePathRef p = CGPathCreateMutable(); CGPathMoveToPoint(p, NULL, a2p[i][0], a2p[i][1]);
        CGPathAddArcToPoint(p, NULL, a2p[i][2], a2p[i][3], a2p[i][4], a2p[i][5], a2p[i][6]);
        sprintf(t, "q.a2p%d", i); dumppath(t, p);
        CGMutablePathRef q = CGPathCreateMutable(); CGPathMoveToPoint(q, &xf, a2p[i][0], a2p[i][1]);
        CGPathAddArcToPoint(q, &xf, a2p[i][2], a2p[i][3], a2p[i][4], a2p[i][5], a2p[i][6]);
        sprintf(t, "q.a2px%d", i); dumppath(t, q);
    }
    { CGMutablePathRef p = CGPathCreateMutable(); CGPathAddArcToPoint(p, NULL, 10, 0, 10, 10, 3); dumppath("q.a2pnocur", p); }
    /* transformed copies */
    CGMutablePathRef src[4]; for (int i = 0; i < 4; i++) src[i] = CGPathCreateMutable();
    CGPathAddRect(src[0], NULL, CGRectMake(1, 2, 3, 4)); CGPathAddEllipseInRect(src[1], NULL, CGRectMake(-3, 4, 9, 5));
    CGPathMoveToPoint(src[2], NULL, 0, 0); CGPathAddLineToPoint(src[2], NULL, 4, 1); CGPathAddQuadCurveToPoint(src[2], NULL, 6, 2, 3, 9); CGPathAddCurveToPoint(src[2], NULL, 1, 1, 2, 2, 3, 3); CGPathCloseSubpath(src[2]);
    CGPathMoveToPoint(src[3], NULL, 5, 5);
    for (int i = 0; i < 4; i++) {
        CGPathRef c1 = CGPathCreateCopyByTransformingPath(src[i], &xf), c0 = CGPathCreateCopyByTransformingPath(src[i], NULL);
        sprintf(t, "q.tx%d", i); dumppath(t, c1); sprintf(t, "q.tx0%d", i); dumppath(t, c0);
        CGAffineTransform id = CGAffineTransformIdentity; CGPathRef ci = CGPathCreateCopyByTransformingPath(src[i], &id);
        sprintf(t, "q.txid%d", i); dumppath(t, ci);
        CGMutablePathRef cm = CGPathCreateMutableCopyByTransformingPath(src[i], &xf); CGPathAddLineToPoint(cm, NULL, 1, 1);
        sprintf(t, "q.txm%d", i); dumppath(t, cm);
    }
    /* IsRect */
    { struct { const char *n; int kind; } K[] = {{"rect", 0}, {"lines4", 1}, {"lines5", 2}, {"lines4close", 3}, {"rot", 4}, {"rev", 5}, {"two", 6}, {"ell", 7}, {"empty", 8}, {"tri", 9}, {"open3", 10}, {"lone", 11}, {"neg", 12}, {"xf", 13}, {"degen", 14}};
      for (size_t i = 0; i < sizeof K / sizeof *K; i++) {
        CGMutablePathRef p = CGPathCreateMutable(); const CGAffineTransform *mm = NULL;
        switch (K[i].kind) {
        case 0: CGPathAddRect(p, NULL, CGRectMake(1, 2, 3, 4)); break;
        case 1: CGPathMoveToPoint(p, NULL, 0, 0); CGPathAddLineToPoint(p, NULL, 4, 0); CGPathAddLineToPoint(p, NULL, 4, 3); CGPathAddLineToPoint(p, NULL, 0, 3); break;
        case 2: CGPathMoveToPoint(p, NULL, 0, 0); CGPathAddLineToPoint(p, NULL, 4, 0); CGPathAddLineToPoint(p, NULL, 4, 3); CGPathAddLineToPoint(p, NULL, 0, 3); CGPathAddLineToPoint(p, NULL, 0, 0); break;
        case 3: CGPathMoveToPoint(p, NULL, 0, 0); CGPathAddLineToPoint(p, NULL, 4, 0); CGPathAddLineToPoint(p, NULL, 4, 3); CGPathAddLineToPoint(p, NULL, 0, 3); CGPathCloseSubpath(p); break;
        case 4: CGPathMoveToPoint(p, NULL, 0, 0); CGPathAddLineToPoint(p, NULL, 4, 1); CGPathAddLineToPoint(p, NULL, 3, 5); CGPathAddLineToPoint(p, NULL, -1, 4); CGPathCloseSubpath(p); break;
        case 5: CGPathMoveToPoint(p, NULL, 0, 0); CGPathAddLineToPoint(p, NULL, 0, 3); CGPathAddLineToPoint(p, NULL, 4, 3); CGPathAddLineToPoint(p, NULL, 4, 0); CGPathCloseSubpath(p); break;
        case 6: CGPathAddRect(p, NULL, CGRectMake(1, 2, 3, 4)); CGPathAddRect(p, NULL, CGRectMake(10, 2, 3, 4)); break;
        case 7: CGPathAddEllipseInRect(p, NULL, CGRectMake(0, 0, 4, 3)); break;
        case 8: break;
        case 9: CGPathMoveToPoint(p, NULL, 0, 0); CGPathAddLineToPoint(p, NULL, 4, 0); CGPathAddLineToPoint(p, NULL, 4, 3); CGPathCloseSubpath(p); break;
        case 10: CGPathMoveToPoint(p, NULL, 0, 0); CGPathAddLineToPoint(p, NULL, 4, 0); CGPathAddLineToPoint(p, NULL, 4, 3); break;
        case 11: CGPathMoveToPoint(p, NULL, 0, 0); break;
        case 12: CGPathAddRect(p, NULL, CGRectMake(4, 5, -3, -2)); break;
        case 13: { static CGAffineTransform sc = {2, 0, 0, 3, 1, 1}; CGPathAddRect(p, &sc, CGRectMake(1, 2, 3, 4)); mm = &sc; } break;
        case 14: CGPathAddRect(p, NULL, CGRectMake(1, 2, 0, 4)); break;
        }
        (void)mm; CGRect r = CGRectMake(-99, -99, -99, -99); bool y = CGPathIsRect(p, &r);
        sprintf(t, "q.isrect.%s", K[i].n); pb(t, y); sprintf(t, "q.isrect.%s.r", K[i].n); pr(t, r);
        CGRect r2 = CGRectMake(-99, -99, -99, -99); bool y2 = CGPathIsRect(p, NULL);
        sprintf(t, "q.isrect.%s.null", K[i].n); pb(t, y2); (void)r2;
      } }
    /* ContainsPoint: grid over a few shapes, both rules, with and without a transform */
    { CGMutablePathRef star = CGPathCreateMutable(); CGPathMoveToPoint(star, NULL, 5, 0); CGPathAddLineToPoint(star, NULL, 2, 10); CGPathAddLineToPoint(star, NULL, 9.5, 3.8); CGPathAddLineToPoint(star, NULL, 0.5, 3.8); CGPathAddLineToPoint(star, NULL, 8, 10); CGPathCloseSubpath(star);
      CGMutablePathRef ell = CGPathCreateMutable(); CGPathAddEllipseInRect(ell, NULL, CGRectMake(0, 0, 10, 6));
      CGMutablePathRef rr = CGPathCreateMutable(); CGPathAddRect(rr, NULL, CGRectMake(1, 1, 8, 8)); CGPathAddRect(rr, NULL, CGRectMake(3, 3, 4, 4));
      CGMutablePathRef rr2 = CGPathCreateMutable(); CGPathAddRect(rr2, NULL, CGRectMake(1, 1, 8, 8)); CGPathAddRect(rr2, NULL, CGRectMake(3, 3, 4, 4)); /* both same winding */
      CGMutablePathRef open = CGPathCreateMutable(); CGPathMoveToPoint(open, NULL, 0, 0); CGPathAddLineToPoint(open, NULL, 10, 0); CGPathAddLineToPoint(open, NULL, 10, 10);
      CGPathRef sh[5] = {star, ell, rr, rr2, open}; const char *nm[5] = {"star", "ell", "rr", "rr2", "open"};
      for (int s2 = 0; s2 < 5; s2++) for (int xfm = 0; xfm < 2; xfm++) for (int eo = 0; eo < 2; eo++) {
        char bits[400]; int n = 0;
        for (int yy = -1; yy <= 11; yy++) for (int xx = -1; xx <= 11; xx++) {
            double px = xx + (xx & 1 ? 0.5 : 0), py = yy + (yy & 1 ? 0.25 : 0);   /* whole numbers hit edges and corners, others do not */
            bits[n++] = CGPathContainsPoint(sh[s2], xfm ? &xf : NULL, CGPointMake(px, py), eo) ? '1' : '0';
        }
        bits[n] = 0; sprintf(t, "q.contains.%s.x%d.eo%d", nm[s2], xfm, eo); printf("%s %s\n", t, bits);
      } }
}

/* round 5: contexts: space conversion, colours by components, line helpers, text state */
static void ctx2(void) {
    const CGBitmapInfo bi = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
    char t[96];
    CGAffineTransform ctms[4] = {{1, 0, 0, 1, 0, 0}, {2, 0, 0, 3, 5, 7}, {0.8, 0.6, -0.6, 0.8, 3, 4}, {-1, 0, 0, -1, 20, 30}};
    for (int i = 0; i < 4; i++) {
        CGContextRef c = mk(40, 30, 0, bi); CGContextConcatCTM(c, ctms[i]);
        sprintf(t, "x2.ctm%d", i); { CGAffineTransform m = CGContextGetCTM(c); printf("%s %a %a %a %a %a %a\n", t, m.a, m.b, m.c, m.d, m.tx, m.ty); }
        { CGAffineTransform m = CGContextGetUserSpaceToDeviceSpaceTransform(c); printf("x2.u2d%d %a %a %a %a %a %a\n", i, m.a, m.b, m.c, m.d, m.tx, m.ty); }
        sprintf(t, "x2.pd%d", i); pp(t, CGContextConvertPointToDeviceSpace(c, CGPointMake(3, 4)));
        sprintf(t, "x2.pu%d", i); pp(t, CGContextConvertPointToUserSpace(c, CGPointMake(3, 4)));
        sprintf(t, "x2.sd%d", i); { CGSize s = CGContextConvertSizeToDeviceSpace(c, CGSizeMake(3, -4)); printf("%s %a %a\n", t, s.width, s.height); }
        sprintf(t, "x2.su%d", i); { CGSize s = CGContextConvertSizeToUserSpace(c, CGSizeMake(3, -4)); printf("%s %a %a\n", t, s.width, s.height); }
        sprintf(t, "x2.rd%d", i); pr(t, CGContextConvertRectToDeviceSpace(c, CGRectMake(1, 2, 3, 4)));
        sprintf(t, "x2.ru%d", i); pr(t, CGContextConvertRectToUserSpace(c, CGRectMake(1, 2, 3, 4)));
        CGContextRelease(c);
    }
    /* colours by components */
    {   CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB(), gray = CGColorSpaceCreateDeviceGray();
        CGFloat c3[4] = {0.9, 0.2, 0.4, 0.75}, c1[2] = {0.6, 0.5};
        for (int k = 0; k < 8; k++) {
            CGContextRef c = mk(8, 4, 0, bi);
            switch (k) {
            case 0: CGContextSetFillColor(c, c1); break;                         /* default space: gray */
            case 1: CGContextSetFillColor(c, c3); break;                         /* default space with 3 components: gray from the first */
            case 2: CGContextSetFillColorSpace(c, rgb); CGContextSetFillColor(c, c3); break;
            case 3: CGContextSetFillColorSpace(c, rgb); break;                   /* initial colour of the space */
            case 4: CGContextSetFillColorSpace(c, gray); break;
            case 5: CGContextSetRGBFillColor(c, 1, 0, 0, 1); CGContextSetFillColor(c, c3); break;
            case 6: CGContextSetStrokeColorSpace(c, rgb); CGContextSetStrokeColor(c, c3); CGContextSetLineWidth(c, 4); CGContextMoveToPoint(c, 0, 2); CGContextAddLineToPoint(c, 8, 2); CGContextStrokePath(c); break;
            case 7: CGContextSetGrayFillColor(c, 0.3, 1); CGContextSetFillColor(c, c1); break;
            }
            if (k != 6) CGContextFillRect(c, CGRectMake(0, 0, 8, 4));
            sprintf(t, "x2.col%d", k); dump(t, c); CGContextRelease(c);
        }
        CGColorSpaceRelease(rgb); CGColorSpaceRelease(gray);
    }
    /* line helpers: path state after AddLines, AddRects, AddArcToPoint; strokes of them */
    {   CGContextRef c = mk(40, 30, 0, bi);
        CGPoint pts[4] = {{2, 2}, {30, 3}, {35, 25}, {5, 20}}; CGRect rs[2] = {{{4, 4}, {10, 8}}, {{20, 10}, {12, 15}}};
        CGContextAddLines(c, pts, 4); pr("x2.lines.bbox", CGContextGetPathBoundingBox(c)); pp("x2.lines.cur", CGContextGetPathCurrentPoint(c));
        CGContextAddRects(c, rs, 2); pr("x2.rects.bbox", CGContextGetPathBoundingBox(c));
        CGContextSetRGBFillColor(c, 0, 0, 1, 1); CGContextEOFillPath(c); dump("x2.lines.fill", c); CGContextRelease(c);
        CGContextRef d = mk(40, 30, 0, bi); CGContextSetRGBStrokeColor(d, 1, 0, 0, 1); CGContextSetLineWidth(d, 3);
        CGContextMoveToPoint(d, 3, 3); CGContextAddArcToPoint(d, 30, 3, 30, 25, 8); CGContextAddLineToPoint(d, 30, 28);
        pr("x2.a2p.bbox", CGContextGetPathBoundingBox(d)); pp("x2.a2p.cur", CGContextGetPathCurrentPoint(d));
        CGContextStrokePath(d); dump("x2.a2p.stroke", d); CGContextRelease(d); }
    /* flush and synchronize change nothing */
    {   CGContextRef c = mk(8, 4, 0, bi); CGContextSetRGBFillColor(c, 1, 0.5, 0, 1); CGContextFillRect(c, CGRectMake(1, 1, 5, 2)); CGContextFlush(c); CGContextSynchronize(c); dump("x2.flush", c); CGContextRelease(c); }
    /* text state */
    {   CGContextRef c = mk(8, 4, 0, bi);
        { CGAffineTransform m = CGContextGetTextMatrix(c); printf("x2.tm.init %a %a %a %a %a %a\n", m.a, m.b, m.c, m.d, m.tx, m.ty); }
        pp("x2.tp.init", CGContextGetTextPosition(c));
        CGContextSetTextPosition(c, 3.5, -2); pp("x2.tp.set", CGContextGetTextPosition(c));
        { CGAffineTransform m = CGContextGetTextMatrix(c); printf("x2.tm.afterpos %a %a %a %a %a %a\n", m.a, m.b, m.c, m.d, m.tx, m.ty); }
        CGContextSetTextMatrix(c, CGAffineTransformMake(2, 1, 0, 3, 10, 20)); pp("x2.tp.afterm", CGContextGetTextPosition(c));
        CGContextSetTextPosition(c, 1, 2);
        { CGAffineTransform m = CGContextGetTextMatrix(c); printf("x2.tm.pos2 %a %a %a %a %a %a\n", m.a, m.b, m.c, m.d, m.tx, m.ty); }
        CGContextSaveGState(c); CGContextSetTextPosition(c, 50, 60); CGContextSetTextMatrix(c, CGAffineTransformMake(5, 0, 0, 5, 7, 8)); CGContextRestoreGState(c);
        { CGAffineTransform m = CGContextGetTextMatrix(c); printf("x2.tm.restored %a %a %a %a %a %a\n", m.a, m.b, m.c, m.d, m.tx, m.ty); }
        CGContextTranslateCTM(c, 5, 5); CGContextScaleCTM(c, 2, 2); pp("x2.tp.ctm", CGContextGetTextPosition(c));
        CGContextSetTextDrawingMode(c, 1); CGContextSetCharacterSpacing(c, 2); CGContextSetFontSize(c, 14);
        CGContextRelease(c); }
}


/* CGEvent / CGEventSource: the data model; every integer and double field of fresh events, setters, copies, unicode, errors */
static void evdump(const char *tag, CGEventRef e) {
    char t[96];
    if (!e) { sprintf(t, "%s.null", tag); pb(t, 1); return; }
    sprintf(t, "%s.type", tag); pb(t, (int)CGEventGetType(e));
    sprintf(t, "%s.flags", tag); printf("%s %llx\n", t, (unsigned long long)CGEventGetFlags(e));
    sprintf(t, "%s.loc", tag); pp(t, CGEventGetLocation(e));
    sprintf(t, "%s.ts", tag); pb(t, CGEventGetTimestamp(e) != 0);
    for (unsigned f = 0; f < 200; f++) {
        long long iv = CGEventGetIntegerValueField(e, f); double dv = CGEventGetDoubleValueField(e, f);
        if (iv) { sprintf(t, "%s.i%u", tag, f); printf("%s %lld\n", t, iv); }
        if (dv != 0) { sprintf(t, "%s.d%u", tag, f); pd(t, dv); }
    }
    UniChar u[32]; UniCharCount n = 99; memset(u, 0, sizeof u);
    CGEventKeyboardGetUnicodeString(e, 32, &n, u);
    sprintf(t, "%s.ulen", tag); pb(t, (int)n);
    for (UniCharCount k = 0; k < n && k < 32; k++) { sprintf(t, "%s.u%d", tag, (int)k); pb(t, u[k]); }
}
static void events(void) {
    char t[96];
    int states[] = {-1, 0, 1}; /* invalid states (2, -2) deadlock inside Apple's SkyLight, so they are not asked */
    for (int i = 0; i < 3; i++) {
        CGEventSourceRef s = CGEventSourceCreate(states[i]);
        sprintf(t, "ev.src%d.null", i); pb(t, s == NULL);
        if (!s) continue;
        sprintf(t, "ev.src%d.state", i); pb(t, CGEventSourceGetSourceStateID(s));
        sprintf(t, "ev.src%d.kbtype", i); pb(t, (int)CGEventSourceGetKeyboardType(s));
        sprintf(t, "ev.src%d.ppl", i); pd(t, CGEventSourceGetPixelsPerLine(s));
        sprintf(t, "ev.src%d.userdata", i); pb(t, (int)CGEventSourceGetUserData(s));
        sprintf(t, "ev.src%d.supint", i); pd(t, CGEventSourceGetLocalEventsSuppressionInterval(s));
        for (unsigned st = 0; st < 3; st++) { sprintf(t, "ev.src%d.filter%u", i, st); pb(t, (int)CGEventSourceGetLocalEventsFilterDuringSuppressionState(s, st)); }
        CGEventSourceSetKeyboardType(s, 40); sprintf(t, "ev.src%d.kbtype2", i); pb(t, (int)CGEventSourceGetKeyboardType(s));
        CGEventSourceSetPixelsPerLine(s, 7.5); sprintf(t, "ev.src%d.ppl2", i); pd(t, CGEventSourceGetPixelsPerLine(s));
        CGEventSourceSetUserData(s, 123456789012LL); sprintf(t, "ev.src%d.userdata2", i); printf("%s %lld\n", t, (long long)CGEventSourceGetUserData(s));
        CGEventSourceSetLocalEventsSuppressionInterval(s, 0.5); sprintf(t, "ev.src%d.supint2", i); pd(t, CGEventSourceGetLocalEventsSuppressionInterval(s));
        CGEventSourceSetLocalEventsFilterDuringSuppressionState(s, 7, 1);
        for (unsigned st = 0; st < 4; st++) { sprintf(t, "ev.src%d.filter2_%u", i, st); pb(t, (int)CGEventSourceGetLocalEventsFilterDuringSuppressionState(s, st)); }
        CGEventRef e = CGEventCreate(s); sprintf(t, "ev.src%d.evnull", i); evdump(t, e);
        CGEventRef k = CGEventCreateKeyboardEvent(s, 36, true); sprintf(t, "ev.src%d.key", i); evdump(t, k);
        CGEventSourceRef s2 = e ? CGEventCreateSourceFromEvent(e) : NULL;
        sprintf(t, "ev.src%d.fromev.null", i); pb(t, s2 == NULL);
        if (s2) { sprintf(t, "ev.src%d.fromev.state", i); pb(t, CGEventSourceGetSourceStateID(s2)); sprintf(t, "ev.src%d.fromev.kb", i); pb(t, (int)CGEventSourceGetKeyboardType(s2)); sprintf(t, "ev.src%d.fromev.ud", i); printf("%s %lld\n", t, (long long)CGEventSourceGetUserData(s2)); CGEventSourceRef rr = s2; (void)rr; }
        for (unsigned st = 0; st < 2; st++) { sprintf(t, "ev.src%d.flagsstate%u", i, st); printf("%s %llx\n", t, (unsigned long long)CGEventSourceFlagsState(st)); }
    }
    CGEventRef n = CGEventCreate(NULL); evdump("ev.create", n);
    CGPoint p = {10.5, 20.25};
    int mt[] = {1, 2, 3, 4, 5, 6, 7, 25, 26, 27, 0, 10, 22, 8, 9, 13, 14, 15, 16, 20, 21, 23, 24, 29, 30};
    for (size_t i = 0; i < sizeof mt / sizeof *mt; i++)
        for (int b = 0; b < 3; b += (mt[i] == 25 || mt[i] == 26 || mt[i] == 27 || mt[i] == 1) ? 1 : 3) {
            CGEventRef m = CGEventCreateMouseEvent(NULL, mt[i], p, b);
            sprintf(t, "ev.mouse%d_%d", mt[i], b); evdump(t, m);
        }
    CGEventRef kb;
    unsigned short keys[] = {0, 36, 53, 126, 255, 65535};
    for (int d = 0; d < 2; d++) for (size_t i = 0; i < sizeof keys / sizeof *keys; i++) {
        kb = CGEventCreateKeyboardEvent(NULL, keys[i], d); sprintf(t, "ev.kb%d_%d", d, keys[i]); evdump(t, kb);
    }
    int units[] = {0, 1, 2};
    for (int u = 0; u < 3; u++) for (int c = 0; c < 5; c++) {
        CGEventRef sc = CGEventCreateScrollWheelEvent2(NULL, units[u], c, 3, -5, 7);
        sprintf(t, "ev.scroll%d_%d", u, c); evdump(t, sc);
    }
    { CGEventSourceRef s = CGEventSourceCreate(1); CGEventSourceSetPixelsPerLine(s, 4);
      CGEventRef sc = CGEventCreateScrollWheelEvent2(s, 1, 2, 3, -5, 0); evdump("ev.scroll.ppl4", sc); }
    /* setters */
    CGEventRef e = CGEventCreate(NULL);
    CGEventSetType(e, 5); CGEventSetFlags(e, 0x120000); CGEventSetLocation(e, p); CGEventSetTimestamp(e, 123456789ull);
    CGEventSetIntegerValueField(e, 4, 17); CGEventSetIntegerValueField(e, 5, -3); CGEventSetDoubleValueField(e, 2, 0.75);
    CGEventSetDoubleValueField(e, 1, 2.9); CGEventSetDoubleValueField(e, 4, -2.5); CGEventSetIntegerValueField(e, 1, 3);
    CGEventSetIntegerValueField(e, 9, 36); CGEventSetIntegerValueField(e, 3, 2); CGEventSetDoubleValueField(e, 11, 1.5); CGEventSetDoubleValueField(e, 93, 2.5);
    CGEventSetIntegerValueField(e, 101, 42); CGEventSetIntegerValueField(e, 55, 0x1234567812345678LL); CGEventSetDoubleValueField(e, 150, 1e10);
    CGEventSetIntegerValueField(e, 300, 5); CGEventSetIntegerValueField(e, 91, 77); CGEventSetIntegerValueField(e, 40, 0x7fffffffffLL);
    evdump("ev.set", e); { char u[8]; (void)u; }
    printf("ev.set.ts %llu\n", (unsigned long long)CGEventGetTimestamp(e));
    printf("ev.set.f300 %lld\n", (long long)CGEventGetIntegerValueField(e, 300));
    UniChar uc[25]; for (int k = 0; k < 25; k++) uc[k] = (UniChar)(0x41 + k);
    CGEventKeyboardSetUnicodeString(e, 25, uc); evdump("ev.setuni25", e);
    CGEventKeyboardSetUnicodeString(e, 3, uc); evdump("ev.setuni3", e);
    UniChar small[2] = {1, 2}; UniCharCount na = 0; CGEventKeyboardGetUnicodeString(e, 2, &na, small);
    pb("ev.uni.smallactual", (int)na); pb("ev.uni.small0", small[0]); pb("ev.uni.small1", small[1]);
    CGEventKeyboardSetUnicodeString(e, 0, uc); evdump("ev.setuni0", e);
    CGEventRef cp = CGEventCreateCopy(e); evdump("ev.copy", cp);
    CGEventSetIntegerValueField(cp, 4, 99); pb("ev.copy.indep", (int)CGEventGetIntegerValueField(e, 4));
    pb("ev.copy.null", CGEventCreateCopy(NULL) == NULL);
    pb("ev.null.type", (int)CGEventGetType(NULL)); pb("ev.null.flags", (int)CGEventGetFlags(NULL)); pb("ev.null.int", (int)CGEventGetIntegerValueField(NULL, 1));
    pb("ev.typeid.src", th_have_cf() ? th_typeid(CGEventCreate(NULL)) != 0 : 1);
    pb("ev.typeid.same", th_have_cf() ? th_typeid(CGEventCreate(NULL)) == CGEventGetTypeID() : 1);
    pb("ev.srctypeid.same", th_have_cf() ? th_typeid(CGEventSourceCreate(0)) == CGEventSourceGetTypeID() : 1);
    { CGEventSourceRef s = CGEventSourceCreate(0); CGEventSourceSetKeyboardType(s, 91); CGEventRef x = CGEventCreate(s);
      CGEventRef y = CGEventCreateKeyboardEvent(s, 1, true); evdump("ev.kbsrc", y);
      CGEventSourceRef s3 = CGEventCreateSourceFromEvent(x); pb("ev.fromev.kb", (int)CGEventSourceGetKeyboardType(s3)); pb("ev.fromev.state", CGEventSourceGetSourceStateID(s3)); }
    { CGEventRef x = CGEventCreateKeyboardEvent(NULL, 5, true); pb("ev.nosrc.fromev.null", CGEventCreateSourceFromEvent(x) == NULL);
      CGEventSourceRef s = CGEventSourceCreate(-1); CGEventSetSource(x, s); CGEventSourceRef s4 = CGEventCreateSourceFromEvent(x); pb("ev.setsource.state", s4 ? CGEventSourceGetSourceStateID(s4) : 99); }
#ifdef PCG_APPLE_TEST
    /* the serialised form (Apple only until ours writes it) */
    { CGEventRef x = CGEventCreateKeyboardEvent(NULL, 36, true); CGEventSetFlags(x, 0x100); CGEventSetTimestamp(x, 1000); CGEventSetLocation(x, p);
      const void *d = CGEventCreateData(NULL, x);
      pb("ev.data.len", (int)th_datalen(d)); if (d) hex("ev.data", th_databytes(d), (size_t)th_datalen(d));
      CGEventRef back = CGEventCreateFromData(NULL, d); evdump("ev.data.back", back); }
    { CGEventRef x = CGEventCreateMouseEvent(NULL, 1, p, 0); const void *d = CGEventCreateData(NULL, x); pb("ev.datam.len", (int)th_datalen(d)); if (d) hex("ev.datam", th_databytes(d), (size_t)th_datalen(d)); }
    { CGEventRef x = CGEventCreateScrollWheelEvent2(NULL, 1, 2, 3, -5, 0); const void *d = CGEventCreateData(NULL, x); pb("ev.datas.len", (int)th_datalen(d)); if (d) hex("ev.datas", th_databytes(d), (size_t)th_datalen(d)); }
#endif
}
static int eval_calls;
static void fn_eval3(void *info, const CGFloat *in, CGFloat *out) { (void)info; eval_calls++; out[0] = in[0]; out[1] = in[0] < 0.5 ? 2 * in[0] : 2 - 2 * in[0]; out[2] = 1 - in[0]; }

/* CGFunction and CGDataConsumer lifecycle, argument checks, type ids */
static int fn_rel, dc_rel; static size_t dc_put;
static void fn_eval(void *info, const CGFloat *in, CGFloat *out) { (void)info; out[0] = in[0]; out[1] = 1 - in[0]; out[2] = 0; out[3] = 1; }
static void fn_release(void *info) { fn_rel += *(int *)info; }
static size_t dc_putb(void *info, const void *b, size_t n) { (void)info; (void)b; dc_put += n; return n; }
static void dc_release(void *info) { dc_rel += *(int *)info; }
static void objs(void) {
    CGFloat dom[2] = {0, 1}, rng[8] = {0, 1, 0, 1, 0, 1, 0, 1};
    int tag1 = 1;
    struct { const char *n; unsigned ver; int ev, rel; size_t din, dout; const CGFloat *d, *r; } F[] = {
        {"ok", 0, 1, 1, 1, 4, dom, rng}, {"ver1", 1, 1, 1, 1, 4, dom, rng}, {"noeval", 0, 0, 1, 1, 4, dom, rng}, {"norel", 0, 1, 0, 1, 4, dom, rng},
        {"din0", 0, 1, 1, 0, 4, NULL, rng}, {"dout0", 0, 1, 1, 1, 0, dom, rng}, {"nodomain", 0, 1, 1, 1, 4, NULL, rng}, {"norange", 0, 1, 1, 1, 4, dom, NULL},
        {"din2", 0, 1, 1, 2, 4, dom, rng},
    };
    for (size_t i = 0; i < sizeof F / sizeof *F; i++) {
        CGFunctionCallbacks cb = {F[i].ver, F[i].ev ? fn_eval : NULL, F[i].rel ? fn_release : NULL};
        fn_rel = 0; CGFunctionRef f = CGFunctionCreate(&tag1, F[i].din, F[i].d, F[i].dout, F[i].r, &cb);
        char t[64]; sprintf(t, "obj.fn.%s", F[i].n); pb(t, f != NULL);
        if (f) { sprintf(t, "obj.fn.%s.typeid", F[i].n); pb(t, th_have_cf() ? th_typeid(f) == CGFunctionGetTypeID() : 1);
                 sprintf(t, "obj.fn.%s.retain", F[i].n); CGFunctionRetain(f); pb(t, th_have_cf() ? (int)th_retaincount(f) : 2);
                 CGFunctionRelease(f); sprintf(t, "obj.fn.%s.norel1", F[i].n); pb(t, fn_rel); CGFunctionRelease(f); sprintf(t, "obj.fn.%s.rel", F[i].n); pb(t, fn_rel); }
    }
    pb("obj.fn.nullcb", CGFunctionCreate(&tag1, 1, dom, 4, rng, NULL) != NULL);
    int tag2 = 5;
    struct { const char *n; int put, rel; } C[] = {{"ok", 1, 1}, /* without putBytes Apple crashes on the last release */ {"norel", 1, 0}};
    for (size_t i = 0; i < sizeof C / sizeof *C; i++) {
        CGDataConsumerCallbacks cb = {C[i].put ? dc_putb : NULL, C[i].rel ? dc_release : NULL};
        dc_rel = 0; CGDataConsumerRef c = CGDataConsumerCreate(&tag2, &cb);
        char t[64]; sprintf(t, "obj.dc.%s", C[i].n); pb(t, c != NULL);
        if (c) { sprintf(t, "obj.dc.%s.typeid", C[i].n); pb(t, th_have_cf() ? th_typeid(c) == CGDataConsumerGetTypeID() : 1);
                 CGDataConsumerRetain(c); CGDataConsumerRelease(c); sprintf(t, "obj.dc.%s.norel1", C[i].n); pb(t, dc_rel); CGDataConsumerRelease(c); sprintf(t, "obj.dc.%s.rel", C[i].n); pb(t, dc_rel); }
    }
    /* NULL callbacks crash inside Apple's CGDataConsumerCreate, so that case is not asked */
    pb("obj.typeids.differ", CGFunctionGetTypeID() != CGDataConsumerGetTypeID());
    (void)dc_put;
    /* shadings (axial and radial) through a function */
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    CGFloat dom1[2] = {0, 1}, rng3[6] = {0, 1, 0, 1, 0, 1};
    struct { const char *n; int radial; double x0, y0, r0, x1, y1, r1; int es, ee; } S[] = {
        {"ax", 0, 8, 8, 0, 56, 8, 0, 0, 0}, {"axe", 0, 8, 8, 0, 56, 8, 0, 1, 1}, {"axd", 0, 8, 8, 0, 40, 40, 0, 1, 0}, {"rad", 1, 32, 32, 0, 32, 32, 24, 0, 0},
        {"rade", 1, 32, 32, 4, 32, 32, 20, 1, 1}, {"cone", 1, 20, 32, 2, 44, 32, 10, 1, 1},
    };
    for (size_t i = 0; i < sizeof S / sizeof *S; i++) {
        CGFunctionCallbacks cb = {0, fn_eval3, NULL};
        CGFunctionRef f = CGFunctionCreate(NULL, 1, dom1, 3, rng3, &cb);
        CGShadingRef sh = S[i].radial ? CGShadingCreateRadial(rgb, CGPointMake(S[i].x0, S[i].y0), S[i].r0, CGPointMake(S[i].x1, S[i].y1), S[i].r1, f, S[i].es, S[i].ee)
                                      : CGShadingCreateAxial(rgb, CGPointMake(S[i].x0, S[i].y0), CGPointMake(S[i].x1, S[i].y1), f, S[i].es, S[i].ee);
        CGContextRef c = mk(64, 64, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        eval_calls = 0; CGContextDrawShading(c, sh); char t[64]; sprintf(t, "shade.%s", S[i].n); dump(t, c);
        sprintf(t, "shade.%s.evalcalls", S[i].n); pb(t, eval_calls);
        CGContextRelease(c); CGShadingRelease(sh); CGFunctionRelease(f);
    }
}

#include "more.inc"
void pdfoutline(void), colorconversion(void); /* test/outline.c */
#include "pdf.inc"
#include "pattern.inc"
#include "spaces.inc"
#include "text.inc"

#include "extras.inc"
#include "boolean.inc"
#include "pathlines.inc"
#include "spi.inc"
#include "region.inc"
#ifdef __APPLE__ /* needs the fonts and CoreFoundation strings of a Mac */
#include "fontspi.inc"
#endif
#ifdef __APPLE__
#include "nulls.c.inc"
#endif
#include "blend.inc"
#include "imports2.inc"
int main(int argc, char **argv) {
    const char *which = argc > 1 ? argv[1] : "all";
    int all = !strcmp(which, "all");
    setvbuf(stdout, NULL, _IOLBF, 0); /* keep what was printed when a section dies */
    if (all || !strcmp(which, "boolean")) boolean();
    if (all || !strcmp(which, "pathlines")) pathlines();
    if (all || !strcmp(which, "dashpaths")) { dashpaths(); headroom_gradient(); }
    if (all || !strcmp(which, "spi")) spi();
    if (all || !strcmp(which, "region")) region();
#ifdef __APPLE__
    if (all || !strcmp(which, "fontspi")) fontspi();
#endif
#ifdef __APPLE__ /* some of the getters exist only with CoreFoundation */
    if (all || !strcmp(which, "nulls")) nulls();
#endif
    if (all || !strcmp(which, "blend")) blend();
    if (all || !strcmp(which, "imports2")) imports2();
    if (all || !strcmp(which, "geometry")) geometry();
    if (all || !strcmp(which, "affine")) affine();
    if (all || !strcmp(which, "pixels")) pixels();
    if (all || !strcmp(which, "paths")) paths();
    if (all || !strcmp(which, "colors")) colors();
    if (all || !strcmp(which, "images")) images();
    if (all || !strcmp(which, "dashes")) dashes();
    if (all || !strcmp(which, "clips")) clips();
    if (all || !strcmp(which, "gradients")) gradients();
    if (all || !strcmp(which, "gradprobe")) gradprobe();
    if (all || !strcmp(which, "ditherprobe")) ditherprobe();
    if (all || !strcmp(which, "ditherprobe2")) ditherprobe2();
    if (all || !strcmp(which, "gradprobe3")) gradprobe3();
    if (all || !strcmp(which, "gradprobe4")) gradprobe4();
    if (all || !strcmp(which, "gradprobe5")) gradprobe5();
    if (all || !strcmp(which, "gradprobe6")) gradprobe6();
    if (all || !strcmp(which, "gradprobe7")) gradprobe7();
    if (all || !strcmp(which, "paths2")) paths2();
    if (all || !strcmp(which, "ctx2")) ctx2();
    if (all || !strcmp(which, "ditherprobe3")) ditherprobe3();
    if (all || !strcmp(which, "objs")) objs();
    if (all || !strcmp(which, "dicts")) dicts();
    if (all || !strcmp(which, "levels")) levels();
    if (all || !strcmp(which, "colors2")) colors2();
    if (all || !strcmp(which, "switches")) switches();
    if (all || !strcmp(which, "gradcolors")) gradcolors();
    if (all || !strcmp(which, "providers")) providers();
    if (all || !strcmp(which, "masks")) masks();
    if (all || !strcmp(which, "layers")) layers();
    if (all || !strcmp(which, "applyblock")) applyblock();
    if (all || !strcmp(which, "shadows")) shadows();
    if (all || !strcmp(which, "shadings")) shadings();
    if (all || !strcmp(which, "strokepaths")) strokepaths();
    if (all || !strcmp(which, "matching")) matching();
    if (all || !strcmp(which, "pdfdoc")) pdfdoc();
    if (all || !strcmp(which, "pdfobj")) pdfobjects();
    if (all || !strcmp(which, "pdfstream")) pdfstreams();
    if (all || !strcmp(which, "pdfxref")) pdfxrefstm();
    if (all || !strcmp(which, "pdfscan")) pdfscan();
    if (all || !strcmp(which, "pdfdraw")) pdfdraw();
    if (all || !strcmp(which, "pdfimg")) pdfimg();
    if (all || !strcmp(which, "pdfwrite")) pdfwrite();
    if ((all || !strcmp(which, "pdfoutline")) && th_have_cf()) pdfoutline();
    if ((all || !strcmp(which, "colorconversion")) && th_have_cf()) colorconversion();
    if (all || !strcmp(which, "patterns")) patterns();
    if (all || !strcmp(which, "spaces")) spaces();
    if (all || !strcmp(which, "text")) text();
    if (all || !strcmp(which, "headroom")) headroom();
    if (all || !strcmp(which, "queries")) queries();
    if (all || !strcmp(which, "transforms")) transforms();
    if (all || !strcmp(which, "tiles")) tiles();
    if (all || !strcmp(which, "contains")) contains();
    if (all || !strcmp(which, "conic")) conic();
    if (all || !strcmp(which, "colorsync")) colorsync();
    if (all || !strcmp(which, "psconvert")) psconvert();
    if (all || !strcmp(which, "pdftags")) pdftags();
    if (!strcmp(which, "events")) events(); /* not in "all": the CI runs it on its own, a crash there must not lose the rest */
#ifdef PCG_APPLE_TEST
    unsigned long *calls = dlsym(RTLD_DEFAULT, "pcg_calls");
    fprintf(stderr, "OVERRIDE %s calls=%lu\n", calls ? "ours-loaded" : "apple-only", calls ? *calls : 0UL);
#else
    fprintf(stderr, "OVERRIDE ours-static calls=%lu\n", pcg_calls);
#endif
    return 0;
}
