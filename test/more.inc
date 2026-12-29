/* second batch of functions (most imported by Mac programs): dictionaries, window levels, constant colours and colour
 * space queries, context switches, line segments, gradients from colours, providers, image copies and masks, layers,
 * transparency layers, path applying with a block.  Included by slice_test.c.  BSD-2-Clause. */

static void prstr(const char *tag, const void *s) { char b[256]; printf("%s %s\n", tag, th_cstr(s, b, sizeof b)); }

static void dicts(void) {
    if (!th_have_cf()) return;
    CGPoint p = {1.5, -2}; CGSize s = {3, 4.25}; CGRect r = {{1, 2}, {-3, 4}};
    const void *dp = CGPointCreateDictionaryRepresentation(p), *ds = CGSizeCreateDictionaryRepresentation(s), *dr = CGRectCreateDictionaryRepresentation(r);
    char b[512];
    printf("dict.point %s\n", th_dictdesc(dp, b, sizeof b));
    printf("dict.size %s\n", th_dictdesc(ds, b, sizeof b));
    printf("dict.rect %s\n", th_dictdesc(dr, b, sizeof b));
    printf("dict.null %s\n", th_dictdesc(CGRectCreateDictionaryRepresentation(CGRectNull), b, sizeof b));
    const void *in[] = {dp, ds, dr, th_dict("X=1 Y=2"), th_dict("X=1"), th_dict("Width=5 Height=6"), th_dict("X=1 Y=2 Width=3"),
                        th_dict("X=1 Y=2 Width=3 Height=4 Z=9"), /* a string value raises an exception inside Apple's library */ th_dict("x=1 y=2"), th_dict("")};
    for (int i = 0; i < (int)(sizeof in / sizeof *in); i++) {
        char t[64]; CGPoint op = {7, 8}; CGSize os = {7, 8}; CGRect orc = {{7, 8}, {9, 10}};
        sprintf(t, "dict.mkpoint%d.ok", i); pb(t, CGPointMakeWithDictionaryRepresentation((CFDictionaryRef)in[i], &op));
        sprintf(t, "dict.mkpoint%d", i); pp(t, op);
        sprintf(t, "dict.mksize%d.ok", i); pb(t, CGSizeMakeWithDictionaryRepresentation((CFDictionaryRef)in[i], &os));
        sprintf(t, "dict.mksize%d", i); ps(t, os);
        sprintf(t, "dict.mkrect%d.ok", i); pb(t, CGRectMakeWithDictionaryRepresentation((CFDictionaryRef)in[i], &orc));
        sprintf(t, "dict.mkrect%d", i); pr(t, orc);
    }
    CGPoint op = {7, 8}; pb("dict.mknull.ok", CGPointMakeWithDictionaryRepresentation(NULL, &op)); pp("dict.mknull", op);
}

static void levels(void) {
    for (int k = -2; k <= 23; k++) printf("level.%d %d\n", k + 100, (int)CGWindowLevelForKey(k));
    printf("level.shield %d\n", (int)CGShieldingWindowLevel());
}

static void colordump(const char *tag, CGColorRef c) {
    printf("%s ", tag);
    if (!c) { printf("NULL\n"); return; }
    char b[128] = "n/a";
    if (th_have_cf()) { const void *n = CGColorSpaceCopyName(CGColorGetColorSpace(c)); th_cstr(n, b, sizeof b); th_free(n); }
    size_t n = CGColorGetNumberOfComponents(c);
    printf("%s model %d n %zu", b, (int)CGColorSpaceGetModel(CGColorGetColorSpace(c)), n);
    for (size_t i = 0; i < n; i++) printf(" %a", (double)CGColorGetComponents(c)[i]);
    printf("\n");
}

static void colors2(void) {
    if (th_have_cf()) {
        const void *names[] = {th_str("kCGColorWhite"), th_str("kCGColorBlack"), th_str("kCGColorClear"), th_str("nothing")};
        for (int i = 0; i < 4; i++) { char t[32]; sprintf(t, "col.const%d", i); colordump(t, CGColorGetConstantColor((CFStringRef)names[i])); }
    }
    CGColorRef s = CGColorCreateSRGB(0.25, 0.5, 0.75, 0.5); colordump("col.srgb", s); CGColorRelease(s);
    s = CGColorCreateSRGB(2, -1, 0.75, 3); colordump("col.srgbrange", s); CGColorRelease(s);
    s = CGColorCreateGenericGrayGamma2_2(0.25, 0.5); colordump("col.gray22", s); CGColorRelease(s);
    s = CGColorCreateGenericCMYK(0.1, 0.2, 0.3, 0.4, 0.5); colordump("col.cmyk", s); CGColorRelease(s);
    if (!th_have_cf()) return;
    const char *sp[] = {"kCGColorSpaceSRGB", "kCGColorSpaceGenericRGB", "kCGColorSpaceDisplayP3", "kCGColorSpaceExtendedSRGB",
                        "kCGColorSpaceExtendedLinearSRGB", "kCGColorSpaceExtendedDisplayP3", "kCGColorSpaceLinearSRGB", "kCGColorSpaceGenericGrayGamma2_2",
                        "kCGColorSpaceExtendedGray", "kCGColorSpaceLinearGray", "kCGColorSpaceGenericCMYK", "kCGColorSpaceITUR_2020",
                        "kCGColorSpaceITUR_2100_PQ", "kCGColorSpaceITUR_2100_HLG", "kCGColorSpaceDisplayP3_PQ", "kCGColorSpaceDisplayP3_HLG",
                        "kCGColorSpaceAdobeRGB1998", "kCGColorSpaceGenericLab", "kCGColorSpaceACESCGLinear", "kCGColorSpaceGenericXYZ",
                        "kCGColorSpaceDCIP3", "kCGColorSpaceROMMRGB", "kCGColorSpaceExtendedLinearGray", "kCGColorSpaceDeviceRGB", "kCGColorSpaceDeviceGray", "bogus"};
    for (int i = -3; i < (int)(sizeof sp / sizeof *sp); i++) {
        CGColorSpaceRef c = i == -3 ? CGColorSpaceCreateDeviceRGB() : i == -2 ? CGColorSpaceCreateDeviceGray() : i == -1 ? CGColorSpaceCreateDeviceCMYK()
                                                                                                             : CGColorSpaceCreateWithName((CFStringRef)th_str(sp[i]));
        char t[64]; sprintf(t, "cs.%d.ok", i + 100); pb(t, c != NULL);
        if (!c) continue;
        const void *n = CGColorSpaceCopyName(c); sprintf(t, "cs.%d.name", i + 100); prstr(t, n);
        sprintf(t, "cs.%d.ncomp", i + 100); pb(t, (int)CGColorSpaceGetNumberOfComponents(c));
        sprintf(t, "cs.%d.model", i + 100); pb(t, (int)CGColorSpaceGetModel(c));
        sprintf(t, "cs.%d.wide", i + 100); pb(t, CGColorSpaceIsWideGamutRGB(c));
        sprintf(t, "cs.%d.extrange", i + 100); pb(t, CGColorSpaceUsesExtendedRange(c));
        sprintf(t, "cs.%d.itur", i + 100); pb(t, CGColorSpaceUsesITUR_2100TF(c));
        sprintf(t, "cs.%d.pq", i + 100); pb(t, CGColorSpaceIsPQBased(c));
        sprintf(t, "cs.%d.hlg", i + 100); pb(t, CGColorSpaceIsHLGBased(c));
        sprintf(t, "cs.%d.output", i + 100); pb(t, CGColorSpaceSupportsOutput(c));
        sprintf(t, "cs.%d.base", i + 100); pb(t, CGColorSpaceGetBaseColorSpace(c) != NULL);
        sprintf(t, "cs.%d.tablen", i + 100); pb(t, (int)CGColorSpaceGetColorTableCount(c));
    }
}

/* context switches that change pixels */
static void shapes(CGContextRef c) {
    CGContextFillRect(c, CGRectMake(2.3, 2.6, 7.4, 5.7));
    CGContextFillEllipseInRect(c, CGRectMake(12, 2, 17, 13));
    CGContextMoveToPoint(c, 2, 14); CGContextAddLineToPoint(c, 11, 29); CGContextAddLineToPoint(c, 15, 16); CGContextFillPath(c);
    CGContextSetLineWidth(c, 2.5); CGContextMoveToPoint(c, 17, 18); CGContextAddLineToPoint(c, 30, 27); CGContextStrokePath(c);
    CGContextStrokeRect(c, CGRectMake(3.5, 30.25, 10, 8));
}
static void switches(void) {
    const unsigned info = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
    for (int v = 0; v < 6; v++) {
        CGContextRef c = mk(32, 40, 0, info);
        CGContextSetRGBFillColor(c, 1, 0.6, 0.2, 1); CGContextSetRGBStrokeColor(c, 0.2, 0.6, 1, 1);
        if (v == 1) CGContextSetShouldAntialias(c, 0);
        if (v == 2) CGContextSetAllowsAntialiasing(c, 0);
        if (v == 3) { CGContextSetAllowsAntialiasing(c, 0); CGContextSetShouldAntialias(c, 1); }
        if (v == 4) { CGContextSaveGState(c); CGContextSetShouldAntialias(c, 0); CGContextRestoreGState(c); }
        if (v == 5) { CGContextSaveGState(c); CGContextSetAllowsAntialiasing(c, 0); CGContextRestoreGState(c); }
        CGContextSetShouldSmoothFonts(c, 0); CGContextSetAllowsFontSmoothing(c, 0); CGContextSetShouldSubpixelPositionFonts(c, 0);
        CGContextSetAllowsFontSubpixelPositioning(c, 0); CGContextSetShouldSubpixelQuantizeFonts(c, 0); CGContextSetAllowsFontSubpixelQuantization(c, 0);
        CGContextSetFlatness(c, v);
        shapes(c);
        char t[32]; sprintf(t, "sw.v%d", v); dump(t, c);
        CGContextRelease(c);
    }
    { CGContextRef c = mk(24, 24, 0, info);
      CGContextSetRGBStrokeColor(c, 1, 0, 0, 1); CGContextSetLineWidth(c, 2);
      CGPoint seg[] = {{2, 2}, {20, 2}, {2, 6}, {2, 20}, {6, 6}, {18, 6}, {18, 18}};
      CGContextStrokeLineSegments(c, seg, 7);
      pb("sw.seg.empty", CGContextIsPathEmpty(c)); dump("sw.seg", c);
      CGContextRelease(c); }
    { CGContextRef c = mk(16, 16, 0, info);
      CGContextClipToRect(c, CGRectMake(2, 2, 4, 4)); pr("sw.clip.before", CGContextGetClipBoundingBox(c));
      CGContextResetClip(c); pr("sw.clip.after", CGContextGetClipBoundingBox(c));
      CGContextSetRGBFillColor(c, 0, 1, 0, 1); CGContextFillRect(c, CGRectMake(0, 0, 16, 16)); dump("sw.reset", c);
      CGContextRelease(c); }
}

static void gradcolors(void) {
    if (!th_have_cf()) return;
    /* device colours: converting from sRGB needs colour management, which ours does not have */
    CGColorSpaceRef dev = CGColorSpaceCreateDeviceRGB();
    CGFloat ca[4] = {1, 0, 0, 1}, cb[4] = {0, 0, 1, 0.5};
    CGColorRef a = CGColorCreate(dev, ca), b = CGColorCreate(dev, cb);
    const void *cols[2] = {a, b};
    const void *arr = th_array(cols, 2);
    CGFloat locs[2] = {0.25, 0.75};
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    for (int v = 0; v < 3; v++) {
        CGGradientRef g = CGGradientCreateWithColors(v == 2 ? NULL : rgb, (CFArrayRef)arr, v == 1 ? locs : NULL);
        char t[32]; sprintf(t, "gc.v%d.ok", v); pb(t, g != NULL);
        if (!g) continue;
        CGContextRef c = mk(32, 4, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        CGContextDrawLinearGradient(c, g, CGPointMake(0, 0), CGPointMake(32, 0), 3);
        sprintf(t, "gc.v%d", v); dump(t, c);
        CGContextRelease(c); CGGradientRelease(g);
    }
}

static int gp_get, gp_rel, gp_info;
static const void *gp_bytes(void *info) { gp_get++; return info; }
static void gp_relb(void *info, const void *p) { (void)info; (void)p; gp_rel++; }
static size_t gp_at(void *info, void *buf, off_t pos, size_t n) { size_t tot = 32; if ((size_t)pos >= tot) return 0; if (n > tot - (size_t)pos) n = tot - (size_t)pos; memcpy(buf, (char *)info + pos, n); return n; }
static void gp_relinfo(void *info) { (void)info; gp_info++; }
static size_t gs_pos;
static size_t gs_get(void *info, void *buf, size_t n) { size_t tot = 32 - gs_pos; if (n > tot) n = tot; if (n > 5) n = 5; memcpy(buf, (char *)info + gs_pos, n); gs_pos += n; return n; }
static off_t gs_skip(void *info, off_t n) { (void)info; gs_pos += (size_t)n; return n; }
static void gs_rewind(void *info) { (void)info; gs_pos = 0; }
static void copydump(const char *tag, CGDataProviderRef p) {
    char t[64];
    sprintf(t, "%s.ok", tag); pb(t, p != NULL);
    if (!p || !th_have_cf()) return;
    const void *d = CGDataProviderCopyData(p);
    sprintf(t, "%s.len", tag); pb(t, (int)th_datalen(d));
    if (d) { sprintf(t, "%s.data", tag); hex(t, th_databytes(d), (size_t)th_datalen(d)); th_free(d); }
}
static void providers(void) {
    static unsigned char buf[32]; for (int i = 0; i < 32; i++) buf[i] = (unsigned char)(i * 7 + 1);
    CGDataProviderDirectCallbacks d1 = {0, gp_bytes, gp_relb, NULL, gp_relinfo}, d2 = {0, NULL, NULL, gp_at, gp_relinfo};
    CGDataProviderRef p = CGDataProviderCreateDirect(buf, 32, &d1); copydump("prov.direct", p); CGDataProviderRelease(p);
    pb("prov.direct.rel", gp_info); pb("prov.direct.balanced", gp_get == gp_rel);
    gp_info = 0; p = CGDataProviderCreateDirect(buf, 32, &d2); copydump("prov.at", p); CGDataProviderRelease(p); pb("prov.at.rel", gp_info);
    gp_info = 0;
    CGDataProviderSequentialCallbacks sc = {0, gs_get, gs_skip, gs_rewind, gp_relinfo};
    p = CGDataProviderCreateSequential(buf, &sc); copydump("prov.seq", p); copydump("prov.seq2", p); CGDataProviderRelease(p); pb("prov.seq.rel", gp_info);
    const char *fn = "/tmp/pcg_test_provider.bin";
    FILE *f = fopen(fn, "wb"); if (f) { fwrite(buf, 1, 32, f); fclose(f); }
    p = CGDataProviderCreateWithFilename(fn); copydump("prov.file", p); CGDataProviderRelease(p);
    p = CGDataProviderCreateWithFilename("/nonexistent/x"); pb("prov.nofile", p != NULL);
    if (th_have_cf()) {
        const void *u = th_fileurl(fn); p = CGDataProviderCreateWithURL((CFURLRef)u); copydump("prov.url", p); CGDataProviderRelease(p);
        const void *md = th_mutabledata();
        CGDataConsumerRef dc = CGDataConsumerCreateWithCFData((CFMutableDataRef)md); pb("cons.data.ok", dc != NULL); CGDataConsumerRelease(dc);
        dc = CGDataConsumerCreateWithURL((CFURLRef)u); pb("cons.url.ok", dc != NULL); CGDataConsumerRelease(dc);
    }
    remove(fn);
}

static void imgprobe(const char *tag, CGImageRef im) {
    char t[64];
    sprintf(t, "%s.ok", tag); pb(t, im != NULL);
    if (!im) return;
    sprintf(t, "%s.geom", tag); printf("%s %zu %zu %zu %zu %zu mask %d cs %d info %x interp %d intent %d\n", t, CGImageGetWidth(im), CGImageGetHeight(im),
        CGImageGetBitsPerComponent(im), CGImageGetBitsPerPixel(im), CGImageGetBytesPerRow(im), CGImageIsMask(im),
        CGImageGetColorSpace(im) != NULL, (unsigned)CGImageGetBitmapInfo(im), CGImageGetShouldInterpolate(im), (int)CGImageGetRenderingIntent(im));
}
static void masks(void) {
    static unsigned char m[8 * 8], rgb[8 * 8 * 4], gr[8 * 8];
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        m[y * 8 + x] = (unsigned char)(x * 36 + (y > 3 ? 3 : 0));
        gr[y * 8 + x] = (unsigned char)(y * 36 + x);
        unsigned char *q = rgb + (y * 8 + x) * 4; q[0] = (unsigned char)(x * 30); q[1] = (unsigned char)(y * 30); q[2] = 200; q[3] = 255;
    }
    CGDataProviderRef pm = CGDataProviderCreateWithData(NULL, m, sizeof m, NULL), pc = CGDataProviderCreateWithData(NULL, rgb, sizeof rgb, NULL),
                      pg = CGDataProviderCreateWithData(NULL, gr, sizeof gr, NULL);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB(), gcs = CGColorSpaceCreateDeviceGray();
    CGImageRef mask = CGImageMaskCreate(8, 8, 8, 8, 8, pm, NULL, 0);
    CGImageRef gray = CGImageCreate(8, 8, 8, 8, 8, gcs, kCGImageAlphaNone, pg, NULL, 0, 0);
    CGImageRef pic = CGImageCreate(8, 8, 8, 32, 32, cs, kCGImageAlphaPremultipliedLast, pc, NULL, 0, 0);
    imgprobe("mk.mask", mask); imgprobe("mk.gray", gray); imgprobe("mk.pic", pic);
    CGImageRef cp = CGImageCreateCopy(pic); imgprobe("mk.copy", cp); pb("mk.copy.same", cp == pic);
    CGImageRef cps = CGImageCreateCopyWithColorSpace(pic, cs); imgprobe("mk.copycs", cps);
    CGImageRef cpg = CGImageCreateCopyWithColorSpace(pic, gcs); imgprobe("mk.copycsg", cpg);
    CGImageRef wm = CGImageCreateWithMask(pic, mask); imgprobe("mk.withmask", wm);
    CGImageRef wg = CGImageCreateWithMask(pic, gray); imgprobe("mk.withgray", wg);
    const unsigned info = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
    struct { const char *n; CGImageRef im; } D[] = {{"mk.d.mask", mask}, {"mk.d.withmask", wm}, {"mk.d.withgray", wg}};
    for (int i = 0; i < 3; i++) {
        CGContextRef c = mk(8, 8, 0, info);
        CGContextSetRGBFillColor(c, 0.2, 0.8, 0.4, 1);
        if (D[i].im) CGContextDrawImage(c, CGRectMake(0, 0, 8, 8), D[i].im);
        dump(D[i].n, c); CGContextRelease(c);
    }
    struct { const char *n; CGImageRef im; CGRect r; } C[] = {{"mk.c.mask", mask, {{0, 0}, {8, 8}}}, {"mk.c.gray", gray, {{0, 0}, {8, 8}}},
        {"mk.c.sub", mask, {{2, 1}, {4, 4}}}, {"mk.c.big", gray, {{0, 0}, {16, 16}}}};
    for (int i = 0; i < 4; i++) {
        CGContextRef c = mk(16, 16, 0, info);
        CGContextClipToMask(c, C[i].r, C[i].im);
        char t[48]; sprintf(t, "%s.box", C[i].n); pr(t, CGContextGetClipBoundingBox(c));
        CGContextSetRGBFillColor(c, 1, 0.5, 0, 1); CGContextFillRect(c, CGRectMake(0, 0, 16, 16));
        dump(C[i].n, c); CGContextRelease(c);
    }
}

static void layers(void) {
    const unsigned info = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
    for (int v = 0; v < 5; v++) {
        CGContextRef c = mk(24, 24, 0, info);
        CGContextSetRGBFillColor(c, 0.1, 0.2, 0.9, 1); CGContextFillRect(c, CGRectMake(0, 0, 12, 24));
        if (v == 1 || v == 3) CGContextSetAlpha(c, 0.5);
        if (v == 4) { CGContextClipToRect(c, CGRectMake(3, 3, 15, 15)); CGContextTranslateCTM(c, 1, 2); }
        if (v == 2 || v == 3) CGContextBeginTransparencyLayerWithRect(c, CGRectMake(4, 4, 12, 12), NULL);
        else CGContextBeginTransparencyLayer(c, NULL);
        CGContextSetRGBFillColor(c, 1, 0.3, 0.1, 0.8); CGContextFillRect(c, CGRectMake(2, 2, 14, 14));
        CGContextSetRGBFillColor(c, 0.2, 0.9, 0.1, 0.7); CGContextFillEllipseInRect(c, CGRectMake(6, 6, 16, 16));
        CGContextEndTransparencyLayer(c);
        CGContextFillRect(c, CGRectMake(20, 0, 4, 4));
        char t[32]; sprintf(t, "tl.v%d", v); dump(t, c);
        CGContextRelease(c);
    }
    for (int v = 0; v < 4; v++) {
        CGContextRef c = mk(32, 32, 0, info);
        if (v == 3) CGContextScaleCTM(c, 2, 2);
        CGLayerRef l = CGLayerCreateWithContext(c, CGSizeMake(10, 8), NULL);
        char t[48]; sprintf(t, "ly.v%d.ok", v); pb(t, l != NULL);
        if (!l) { CGContextRelease(c); continue; }
        sprintf(t, "ly.v%d.size", v); ps(t, CGLayerGetSize(l));
        CGContextRef lc = CGLayerGetContext(l);
        sprintf(t, "ly.v%d.ctm", v); pt(t, CGContextGetCTM(lc));
        CGContextSetRGBFillColor(lc, 1, 0.5, 0, 1); CGContextFillRect(lc, CGRectMake(1, 1, 5, 3));
        CGContextSetRGBFillColor(lc, 0, 0.5, 1, 0.5); CGContextFillEllipseInRect(lc, CGRectMake(3, 2, 7, 6));
        if (v == 0 || v == 3) CGContextDrawLayerAtPoint(c, CGPointMake(2, 3), l);
        if (v == 1) CGContextDrawLayerInRect(c, CGRectMake(2, 3, 20, 16), l);
        if (v == 2) { CGContextSetAlpha(c, 0.5); CGContextDrawLayerAtPoint(c, CGPointMake(2, 3), l); }
        sprintf(t, "ly.v%d", v); dump(t, c);
        CGLayerRelease(l); CGContextRelease(c);
    }
}

static void applyblock(void) {
#if defined(__APPLE__) && defined(__BLOCKS__)
    CGMutablePathRef p = CGPathCreateMutable();
    CGPathMoveToPoint(p, NULL, 1, 2); CGPathAddLineToPoint(p, NULL, 3, 4); CGPathAddQuadCurveToPoint(p, NULL, 5, 6, 7, 8);
    CGPathAddCurveToPoint(p, NULL, 1, 1, 2, 2, 3, 3); CGPathCloseSubpath(p);
    __block int i = 0;
    CGPathApplyWithBlock(p, ^(const CGPathElement *e) {
        printf("ap.el%d %d", i++, (int)e->type);
        int n = e->type == kCGPathElementCloseSubpath ? 0 : e->type == kCGPathElementAddQuadCurveToPoint ? 2 : e->type == kCGPathElementAddCurveToPoint ? 3 : 1;
        for (int k = 0; k < n; k++) printf(" %a %a", (double)e->points[k].x, (double)e->points[k].y);
        printf("\n");
    });
    CGPathRelease(p);
#endif
}

/* shadows: offset, blur radius, colours, alphas, clip, layers, images, gradients */
static void shadows(void) {
    const unsigned info = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
    static const double blur[] = {0, 0.49, 0.5, 1, 1.49, 2, 2.2, 3, 4, 6, 10, 16};
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB(), gcs = CGColorSpaceCreateDeviceGray();
    char t[48];
    for (int i = 0; i < 12; i++) {
        CGContextRef c = mk(64, 40, 0, info);
        CGContextSetShadow(c, CGSizeMake(28, -3), blur[i]);
        CGContextSetRGBFillColor(c, 0.2, 0.6, 0.9, 1); CGContextFillRect(c, CGRectMake(6, 12, 13, 14));
        CGContextFillRect(c, CGRectMake(22, 30, 1, 1));
        sprintf(t, "sh.blur%d", i); dump(t, c); CGContextRelease(c);
    }
    for (int v = 0; v < 18; v++) {
        CGContextRef c = mk(48, 32, 0, info);
        CGFloat comps[4] = {0.8, 0.3, 0.1, 0.7};
        CGColorRef col = CGColorCreate(cs, comps);
        CGContextSetRGBFillColor(c, 0.9, 0.9, 0.9, 1);
        if (v & 1) CGContextFillRect(c, CGRectMake(0, 0, 48, 32));
        if (v == 6) CGContextClipToRect(c, CGRectMake(14, 4, 20, 20));
        if (v == 7) CGContextScaleCTM(c, 2, 2);
        CGContextSetShadowWithColor(c, v == 7 ? CGSizeMake(8, 5) : CGSizeMake(7, 5), 3, v == 8 ? NULL : col);
        if (v == 9) CGContextSetAlpha(c, 0.6);
        CGContextSetRGBFillColor(c, 0.1, 0.7, 0.2, v == 10 ? 0.4 : 1);
        CGContextSetRGBStrokeColor(c, 0.1, 0.2, 0.9, v == 14 ? 0.5 : 1); CGContextSetLineWidth(c, 3);
        if (v < 4 || (v > 5 && v < 11)) CGContextFillRect(c, CGRectMake(5.3, 6, 9.4, 8));
        if (v == 4 || v == 5) CGContextFillEllipseInRect(c, CGRectMake(5, 5, 16, 14));
        if (v == 11) { CGContextBeginTransparencyLayer(c, NULL); CGContextFillRect(c, CGRectMake(5, 6, 9, 8)); CGContextFillRect(c, CGRectMake(10, 10, 9, 8)); CGContextEndTransparencyLayer(c); }
        if (v == 12 || v == 13) { CGContextMoveToPoint(c, 5, 5); CGContextAddLineToPoint(c, 25, 9); CGContextAddLineToPoint(c, 9, 20); if (v == 13) CGContextStrokePath(c); else { CGContextClosePath(c); CGContextDrawPath(c, 3); } }
        if (v == 14) CGContextStrokeRect(c, CGRectMake(5, 6, 12, 10));
        if (v == 15) CGContextClearRect(c, CGRectMake(5, 6, 12, 10));
        if (v == 16) {
            static unsigned char px[16] = {255, 0, 0, 255, 100, 0, 0, 100, 0, 0, 0, 0, 0, 0, 255, 255};
            CGDataProviderRef pr = CGDataProviderCreateWithData(NULL, px, 16, NULL);
            CGImageRef im = CGImageCreate(4, 1, 8, 32, 16, cs, kCGImageAlphaPremultipliedLast, pr, NULL, 0, 0);
            CGContextSetInterpolationQuality(c, 1); CGContextDrawImage(c, CGRectMake(4, 5, 16, 9), im);
            CGImageRelease(im); CGDataProviderRelease(pr);
        }
        if (v == 17) {
            CGFloat gc[8] = {1, 0, 0, 1, 0, 0, 1, 0.3};
            CGGradientRef g = CGGradientCreateWithColorComponents(cs, gc, NULL, 2);
            CGContextClipToRect(c, CGRectMake(4, 4, 16, 12));
            CGContextDrawLinearGradient(c, g, CGPointMake(4, 4), CGPointMake(20, 4), 0);
            CGGradientRelease(g);
        }
        sprintf(t, "sh.v%d", v); dump(t, c);
        CGColorRelease(col); CGContextRelease(c);
    }
    { /* gray destination */
        CGContextRef c = CGBitmapContextCreate(NULL, 32, 24, 8, 32, gcs, 0);
        CGContextSetGrayFillColor(c, 1, 1); CGContextFillRect(c, CGRectMake(0, 0, 32, 24));
        CGContextSetShadow(c, CGSizeMake(6, -4), 4);
        CGContextSetGrayFillColor(c, 0.5, 1); CGContextFillRect(c, CGRectMake(5, 8, 12, 10));
        dump("sh.gray", c); CGContextRelease(c);
    }
    CGColorSpaceRelease(cs); CGColorSpaceRelease(gcs);
}

static void fn_eval4(void *info, const CGFloat *in, CGFloat *out) { (void)info; out[0] = in[0] / 4; out[1] = 2 - in[0] / 3; out[2] = 0.5; out[3] = in[0] / 8 + 0.25; }
static void shadings(void) {
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    CGFloat dom[2] = {2, 6}, rng[8] = {0, 1, 0.2, 0.9, 0, 1, 0, 1};
    CGFunctionCallbacks cb = {0, fn_eval4, NULL};
    for (int v = 0; v < 5; v++) {
        CGFunctionRef f = CGFunctionCreate(NULL, 1, dom, 4, v == 1 ? NULL : rng, &cb);
        CGShadingRef sh = v < 3 ? CGShadingCreateAxial(rgb, CGPointMake(4, 3), CGPointMake(30, 21), f, v == 2, v == 2)
                                : CGShadingCreateRadial(rgb, CGPointMake(14, 15), 2, CGPointMake(20, 17), 13, f, v == 4, v == 4);
        CGContextRef c = mk(36, 32, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        if (v == 2) { CGContextClipToRect(c, CGRectMake(3, 3, 28, 22)); CGContextScaleCTM(c, 0.8, 1.2); CGContextSetAlpha(c, 0.7); }
        char t[48]; sprintf(t, "shd.v%d.ok", v); pb(t, sh != NULL);
        CGContextDrawShading(c, sh); sprintf(t, "shd.v%d", v); dump(t, c);
        CGContextRelease(c); CGShadingRelease(sh); CGFunctionRelease(f);
    }
    CGColorSpaceRelease(rgb);
}

/* stroked outlines as paths */
static void pathel(const char *tag, CGPathRef p, int curves) {
    printf("%s %d", tag, p != NULL);
    if (p) { CGRect r = CGPathGetPathBoundingBox(p); if (curves) printf(" %.0f %.0f %.0f %.0f", r.origin.x, r.origin.y, r.size.width, r.size.height); }
    printf("\n");
}
static int so_i; static const char *so_tag;
static void so_apply(void *info, const CGPathElement *e) {
    (void)info; static const int n[] = {1, 1, 2, 3, 0};
    printf("%s.el%d %d", so_tag, so_i++, (int)e->type);
    for (int i = 0; i < n[e->type]; i++) printf(" %a %a", (double)(float)e->points[i].x, (double)(float)e->points[i].y);
    printf("\n");
}
static void strokepaths(void) {
    CGMutablePathRef P[9];
    for (int i = 0; i < 9; i++) P[i] = CGPathCreateMutable();
    CGPathMoveToPoint(P[0], NULL, 10, 10); CGPathAddLineToPoint(P[0], NULL, 30, 10);
    CGPathMoveToPoint(P[1], NULL, 10, 10); CGPathAddLineToPoint(P[1], NULL, 30, 10); CGPathAddLineToPoint(P[1], NULL, 30, 30); CGPathAddLineToPoint(P[1], NULL, 5, 22);
    CGPathAddRect(P[2], NULL, CGRectMake(10, 10, 20, 20));
    CGPathMoveToPoint(P[3], NULL, 10, 10); CGPathAddLineToPoint(P[3], NULL, 40, 15); CGPathAddLineToPoint(P[3], NULL, 20, 35); CGPathCloseSubpath(P[3]);
    CGPathMoveToPoint(P[4], NULL, 0, 0); CGPathAddQuadCurveToPoint(P[4], NULL, 10, 20, 20, 0);
    CGPathMoveToPoint(P[5], NULL, 5, 5); CGPathAddLineToPoint(P[5], NULL, 5, 5);
    CGPathMoveToPoint(P[6], NULL, 0, 0); CGPathAddLineToPoint(P[6], NULL, 10, 0); CGPathAddLineToPoint(P[6], NULL, 30, 0); CGPathMoveToPoint(P[6], NULL, 40, 0); CGPathAddLineToPoint(P[6], NULL, 40, 9);
    CGPathMoveToPoint(P[7], NULL, 0, 0); CGPathAddLineToPoint(P[7], NULL, 100, 0); CGPathAddLineToPoint(P[7], NULL, 0, 10);
    CGPathMoveToPoint(P[8], NULL, 0, 0); CGPathAddLineToPoint(P[8], NULL, 10, 0); CGPathAddLineToPoint(P[8], NULL, 0, 0);
    char t[48];
    for (int i = 0; i < 9; i++) for (int v = 0; v < 3; v++) {
        CGAffineTransform m = CGAffineTransformMake(2, 0.5, 0, 3, 1, -2);
        CGPathRef s = CGPathCreateCopyByStrokingPath(P[i], i == 3 && v == 2 ? &m : NULL, 4, v, v, i == 7 && v == 0 ? 100 : 10);
        sprintf(t, "so.p%d.v%d", i, v); so_tag = t; so_i = 0;
        if (s) CGPathApply(s, NULL, so_apply);
        CGPathRelease(s);
    }
    CGMutablePathRef cur = CGPathCreateMutable(); CGPathMoveToPoint(cur, NULL, 10, 10); CGPathAddCurveToPoint(cur, NULL, 20, 40, 40, -10, 50, 20);
    CGPathRef s = CGPathCreateCopyByStrokingPath(cur, NULL, 4, 1, 0, 10); pathel("so.cur.box", s, 1); CGPathRelease(s); CGPathRelease(cur);
    for (int i = 0; i < 9; i++) CGPathRelease(P[i]);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    for (int v = 0; v < 3; v++) {
        CGContextRef c = mk(48, 40, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        CGContextScaleCTM(c, v ? 1.5 : 1, 1);
        CGContextMoveToPoint(c, 4, 4); CGContextAddLineToPoint(c, 25, 9); CGContextAddLineToPoint(c, 8, 30);
        if (v == 2) CGContextClosePath(c);
        CGContextSetLineWidth(c, 5); CGContextSetLineJoin(c, v);
        CGContextReplacePathWithStrokedPath(c);
        CGContextSetRGBFillColor(c, 0.2, 0.4, 0.9, 1); CGContextFillPath(c);
        sprintf(t, "so.ctx%d", v); dump(t, c); CGContextRelease(c);
    }
    CGColorSpaceRelease(cs);
}

/* colour matching between the named spaces, to 4 decimals (Apple computes in single precision) */
static void matching(void) {
    if (!th_have_cf()) return; /* the spaces are asked for by CFString name */
    static const char *names[] = {"kCGColorSpaceSRGB", "kCGColorSpaceGenericRGB", "kCGColorSpaceDisplayP3", "kCGColorSpaceGenericRGBLinear", "kCGColorSpaceLinearSRGB",
        "kCGColorSpaceExtendedSRGB", "kCGColorSpaceExtendedLinearSRGB", "kCGColorSpaceAdobeRGB1998", "kCGColorSpaceGenericGray", "kCGColorSpaceGenericGrayGamma2_2",
        "kCGColorSpaceExtendedGray", "kCGColorSpaceLinearGray", "kCGColorSpaceGenericXYZ", "kCGColorSpaceGenericLab", "kCGColorSpaceITUR_2020"};
    static const double col[][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 1, 1}, {0.5, 0.5, 0.5}, {0.2, 0.4, 0.8}, {0.01, 0.02, 0.03}};
    for (int s = 0; s < 15; s++) {
        CGColorSpaceRef a = CGColorSpaceCreateWithName((CFStringRef)th_str(names[s]));
        if (!a) continue;
        int nc = (int)CGColorSpaceGetNumberOfComponents(a);
        for (int k = 0; k < 7; k++) {
            CGFloat v[5] = {0, 0, 0, 0, 0};
            for (int i = 0; i < nc && i < 3; i++) v[i] = col[k][i];
            v[nc] = 0.5;
            CGColorRef c = CGColorCreate(a, v);
            for (int d = 0; d < 15; d++) {
                CGColorSpaceRef b = CGColorSpaceCreateWithName((CFStringRef)th_str(names[d]));
                CGColorRef m = CGColorCreateCopyByMatchingToColorSpace(b, 0, c, NULL);
                printf("cm.s%dd%dk%d", s, d, k);
                if (m) { const CGFloat *o = CGColorGetComponents(m); for (size_t i = 0; i < CGColorGetNumberOfComponents(m); i++) printf(" %.3f", o[i] > -0.0005 && o[i] < 0.0005 ? 0.0 : (double)o[i]); }
                else printf(" null");
                printf("\n");
                CGColorRelease(m); CGColorSpaceRelease(b);
            }
            CGColorRelease(c);
        }
        CGColorSpaceRelease(a);
    }
    /* drawing with colours of other spaces */
    for (int v = 0; v < 6; v++) {
        CGContextRef c = mk(8, 4, 0, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        CGColorSpaceRef a = CGColorSpaceCreateWithName((CFStringRef)th_str(names[v == 0 ? 0 : v == 1 ? 1 : v == 2 ? 2 : v == 3 ? 8 : v == 4 ? 9 : 4]));
        CGFloat comps[4] = {0.2, 0.4, 0.8, 1};
        if (CGColorSpaceGetNumberOfComponents(a) == 1) comps[1] = 1;
        CGColorRef col = CGColorCreate(a, comps);
        CGContextSetFillColorWithColor(c, col); CGContextFillRect(c, CGRectMake(0, 0, 4, 4));
        CGContextSetStrokeColorWithColor(c, col); CGContextSetLineWidth(c, 4); CGContextStrokeRect(c, CGRectMake(6, 1, 2, 2));
        char t[48]; sprintf(t, "cm.fill%d", v); dump(t, c);
        CGColorRelease(col); CGColorSpaceRelease(a); CGContextRelease(c);
    }
}
