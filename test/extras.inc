/* Content headroom, tiled images, transform components, image queries, path tests, CMYK, ColorSync spaces, PostScript
 * converter, tagged PDF.  Included by slice_test.c.  BSD-2-Clause. */
static void hr(const char *t, int ok, double v) { printf("%s %d %a\n", t, ok, v); }
static void headroom(void) {
/* the content headroom calls came with macOS 26: an older SDK runs nothing here, in any of the three builds */
#if !defined(__APPLE__) || __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
    static const char *const sp[] = {"kCGColorSpaceSRGB", "kCGColorSpaceExtendedSRGB", "kCGColorSpaceExtendedLinearSRGB", "kCGColorSpaceITUR_2100_PQ",
        "kCGColorSpaceITUR_2100_HLG", "kCGColorSpaceDisplayP3_PQ", "kCGColorSpaceExtendedDisplayP3", "kCGColorSpaceLinearSRGB", "kCGColorSpaceExtendedGray"};
    static const float hs[] = {-1, 0, 0.5f, 1, 2, 4, 100};
    static unsigned char px[64];
    char t[128], b[96];
    for (int s = 0; s < 9; s++) {
        CGColorSpaceRef cs = CGColorSpaceCreateWithName((CFStringRef)th_str(sp[s]));
        if (!cs) continue;
        int gray = s == 8;
        CGDataProviderRef p = CGDataProviderCreateWithData(NULL, px, 16, NULL);
        CGImageRef im = CGImageCreate(2, 2, 8, gray ? 8 : 32, gray ? 2 : 8, cs, gray ? kCGImageAlphaNone : kCGImageAlphaPremultipliedLast, p, NULL, 0, 0);
        snprintf(t, sizeof t, "hr.%s.plain", sp[s]); hr(t, im != NULL, im ? CGImageGetContentHeadroom(im) : -1);
        for (int i = 0; i < 7 && im; i++) {
            CGImageRef a = CGImageCreateCopyWithContentHeadroom(hs[i], im);
            snprintf(t, sizeof t, "hr.%s.copy%g", sp[s], hs[i]); hr(t, a != NULL, a ? CGImageGetContentHeadroom(a) : -1);
            CGImageRef n = CGImageCreateWithContentHeadroom(hs[i], 2, 2, 8, gray ? 8 : 32, gray ? 2 : 8, cs, gray ? kCGImageAlphaNone : kCGImageAlphaPremultipliedLast, p, NULL, 0, 0);
            snprintf(t, sizeof t, "hr.%s.new%g", sp[s], hs[i]); hr(t, n != NULL, n ? CGImageGetContentHeadroom(n) : -1);
            if (!gray) {
                CGColorRef c = CGColorCreateWithContentHeadroom(hs[i], cs, 0.5, 0.25, 1, 1);
                snprintf(t, sizeof t, "hr.%s.color%g", sp[s], hs[i]); hr(t, c != NULL, c ? CGColorGetContentHeadroom(c) : -1);
                CGColorRelease(c);
            }
            CGImageRelease(a); CGImageRelease(n);
        }
        CGFloat k[4] = {0.5, 0.5, 0.5, 1};
        CGColorRef c = CGColorCreate(cs, k);
        snprintf(t, sizeof t, "hr.%s.plaincolor", sp[s]); pd(t, CGColorGetContentHeadroom(c));
        CGColorSpaceRef std = CGColorSpaceCreateCopyWithStandardRange(cs);
        CFStringRef nm = std ? CGColorSpaceCopyName(std) : NULL;
        printf("hr.%s.standard %s\n", sp[s], nm ? th_cstr(nm, b, sizeof b) : "none");
        CGColorRelease(c); CGImageRelease(im); CGDataProviderRelease(p);
    }
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    CGContextRef c = CGBitmapContextCreate(px, 4, 4, 8, 16, rgb, kCGImageAlphaPremultipliedLast);
    pd("hr.ctx.get", CGContextGetEDRTargetHeadroom(c));
    for (int i = 0; i < 7; i++) { snprintf(t, sizeof t, "hr.ctx.set%g", hs[i]); hr(t, CGContextSetEDRTargetHeadroom(c, hs[i]), CGContextGetEDRTargetHeadroom(c)); }
    CGContextRelease(c);
#endif
}
static void queries(void) {
    static unsigned char px[64];
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    static const uint32_t infos[] = {1, 2, 3, 4, 5, 6, 1 | kCGBitmapByteOrder32Little, 1 | kCGBitmapByteOrder32Big};
    for (int i = 0; i < 8; i++) {
        CGDataProviderRef p = CGDataProviderCreateWithData(NULL, px, 16, NULL);
        CGImageRef x = CGImageCreate(2, 2, 8, 32, 8, rgb, infos[i], p, NULL, 0, 0);
        if (x) printf("q.img%x %x %u %d\n", infos[i], (unsigned)CGImageGetByteOrderInfo(x), (unsigned)CGImageGetPixelFormatInfo(x), CGImageGetUTType(x) != NULL);
        CGImageRelease(x); CGDataProviderRelease(p);
    }
    int mine = 0;
    CGDataProviderDirectCallbacks dc = {0, NULL, NULL, NULL, NULL};
    CGDataProviderRef p = CGDataProviderCreateWithData(&mine, px, 16, NULL);
    pb("q.info.data", CGDataProviderGetInfo(p) == &mine);
    CGDataProviderRelease(p);
    p = CGDataProviderCreateDirect(&mine, 16, &dc);
    pb("q.info.direct", p && CGDataProviderGetInfo(p) == &mine);
}
static void transforms(void) {
    static const double m[][6] = {{1,0,0,1,0,0}, {2,0,0,3,5,6}, {0,1,-1,0,0,0}, {-1,0,0,1,0,0}, {1,0,0,-1,0,0}, {-1,0,0,-1,0,0}, {1,2,3,4,5,6},
        {1,0,0.5,1,0,0}, {1,0.5,0,1,0,0}, {0,0,0,0,1,1}, {1,1,1,1,0,0}, {0,0,1,1,0,0}, {0.3,0.4,-0.8,0.6,0,0}, {2,1,1,-2,0,0}};
    for (int i = 0; i < 14; i++) {
        CGAffineTransform t = {m[i][0], m[i][1], m[i][2], m[i][3], m[i][4], m[i][5]};
        CGAffineTransformComponents k = CGAffineTransformDecompose(t);
        printf("tr.%d %a %a %a %a %a %a\n", i, k.scale.width, k.scale.height, k.horizontalShear, k.rotation, k.translation.dx, k.translation.dy);
        char tag[32]; snprintf(tag, sizeof tag, "tr.%d.make", i); pt(tag, CGAffineTransformMakeWithComponents(k));
    }
}
static void dump_px(const char *t, const unsigned char *p, int w, int h) {
    for (int y = 0; y < h; y++) {
        printf("%s.%02d ", t, y);
        for (int x = 0; x < w * 4; x++) printf("%02x", p[y * w * 4 + x]);
        printf("\n");
    }
}
static void tiles(void) {
    static unsigned char sp[48], px[12 * 10 * 4];
    for (int y = 0; y < 3; y++) for (int x = 0; x < 4; x++) { unsigned char *q = sp + (y * 4 + x) * 4; q[0] = (unsigned char)(x * 80); q[1] = (unsigned char)(y * 100); q[2] = (x + y) & 1 ? 255 : 0; q[3] = 255; }
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    CGImageRef im = CGImageCreate(4, 3, 8, 32, 16, rgb, kCGImageAlphaPremultipliedLast, CGDataProviderCreateWithData(NULL, sp, 48, NULL), NULL, 0, 0);
    static const CGRect tr[] = {{{0,0},{4,3}}, {{1,2},{4,3}}, {{-7,-5},{4,3}}, {{0,0},{5,5}}, {{2.5,1.25},{4,3}}, {{0,0},{8,6}}, {{0,0},{-4,3}}, {{0,0},{0,3}}};
    char t[32];
    for (int i = 0; i < 8; i++) {
        memset(px, 0, sizeof px);
        CGContextRef c = CGBitmapContextCreate(px, 12, 10, 8, 48, rgb, kCGImageAlphaPremultipliedLast);
        CGContextDrawTiledImage(c, tr[i], im);
        snprintf(t, sizeof t, "tile%d", i); dump_px(t, px, 12, 10);
        CGContextRelease(c);
    }
    memset(px, 0, sizeof px);
    CGContextRef c = CGBitmapContextCreate(px, 12, 10, 8, 48, rgb, kCGImageAlphaPremultipliedLast);
    CGContextClipToRect(c, (CGRect){{2,2},{7,5}}); CGContextSetAlpha(c, 0.5); CGContextRotateCTM(c, 0.3); CGContextSetInterpolationQuality(c, kCGInterpolationNone);
    CGContextDrawTiledImage(c, (CGRect){{0,0},{4,3}}, im);
    dump_px("tilerot", px, 12, 10);
    /* masking colours */
    CGImageRef nim = CGImageCreate(4, 3, 8, 32, 16, rgb, kCGImageAlphaNoneSkipLast, CGDataProviderCreateWithData(NULL, sp, 48, NULL), NULL, 0, 0);
    CGFloat mk[6] = {0, 100, 0, 120, 0, 255};
    CGImageRef m = CGImageCreateWithMaskingColors(nim, mk);
    pb("mask.made", m != NULL); pb("mask.alpha", CGImageCreateWithMaskingColors(im, mk) != NULL); pb("mask.null", CGImageCreateWithMaskingColors(nim, NULL) != NULL);
    if (m) {
        unsigned char o[4 * 3 * 4] = {0};
        CGContextRef x = CGBitmapContextCreate(o, 4, 3, 8, 16, rgb, kCGImageAlphaPremultipliedLast);
        pb("mask.ismask", CGImageIsMask(m)); printf("mask.info %x\n", (unsigned)CGImageGetBitmapInfo(m));
        CGContextDrawImage(x, (CGRect){{0,0},{4,3}}, m);
        dump_px("mask", o, 4, 3);
    }
    /* CMYK colours */
    unsigned char k[16] = {0};
    CGContextRef x = CGBitmapContextCreate(k, 4, 1, 8, 16, rgb, kCGImageAlphaPremultipliedLast);
    CGContextSetCMYKFillColor(x, 0, 1, 1, 0, 1); CGContextFillRect(x, (CGRect){{0,0},{1,1}});
    CGContextSetCMYKFillColor(x, 0.5, 0.25, 0, 0.25, 0.5); CGContextFillRect(x, (CGRect){{1,0},{1,1}});
    CGContextSetCMYKStrokeColor(x, 1, 0, 0, 0, 1); CGContextSetLineWidth(x, 1); CGContextStrokeRect(x, (CGRect){{2.5,0},{0,1}});
    CGContextSetCMYKFillColor(x, 2, -1, 0, 0, 1); CGContextFillRect(x, (CGRect){{3,0},{1,1}});
    dump_px("cmyk", k, 4, 1);
}
static void contains(void) {
    static unsigned char px[20 * 20 * 4];
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    CGContextRef c = CGBitmapContextCreate(px, 20, 20, 8, 80, rgb, kCGImageAlphaPremultipliedLast);
    CGContextScaleCTM(c, 2, 2); CGContextAddRect(c, (CGRect){{1,1},{4,4}}); CGContextAddRect(c, (CGRect){{2,2},{2,2}}); CGContextSetLineWidth(c, 1);
    static const CGPoint q[] = {{3,3}, {6,6}, {9,9}, {11,11}, {0,0}, {2,2}, {5,5}, {1,1}, {1.6,1.6}, {10.5,5}, {0.7,3}, {0.4,3}};
    for (int m = 0; m < 5; m++) {
        printf("contains%d", m);
        for (int i = 0; i < 12; i++) printf(" %d", CGContextPathContainsPoint(c, q[i], (CGPathDrawingMode)m));
        printf("\n");
    }
    CGMutablePathRef p = CGPathCreateMutable();
    CGPathAddRect(p, NULL, (CGRect){{1,1},{4,4}}); CGPathAddRect(p, NULL, (CGRect){{2,2},{2,2}});
    for (int eo = 0; eo < 2; eo++) {
        printf("pathcontains%d", eo);
        for (int i = 0; i < 12; i++) printf(" %d", CGPathContainsPoint(p, NULL, q[i], eo));
        printf("\n");
    }
}
static void conic(void) {
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    CGFloat comps[] = {1,0,0,1, 0,0,1,1}, loc[] = {0, 1};
    CGGradientRef g = CGGradientCreateWithColorComponents(rgb, comps, loc, 2);
    static const double an[] = {0, 1, -2};
    for (int i = 0; i < 3; i++) {
        unsigned char px[9 * 9 * 4] = {0};
        CGContextRef c = CGBitmapContextCreate(px, 9, 9, 8, 36, rgb, kCGImageAlphaPremultipliedLast);
        CGContextDrawConicGradient(c, g, (CGPoint){4.5, 4.5}, an[i]);
        char t[16]; snprintf(t, sizeof t, "conic%d", i); dump_px(t, px, 9, 9);
    }
    /* larger pictures: off centre, three stops with alpha, over a colour, under a scaled matrix and a clip, gray */
    CGFloat comps3[] = {1,1,0,1, 0,0.5,1,0.5, 0.2,0,0.4,1}, loc3[] = {0, 0.3, 1};
    CGGradientRef g3 = CGGradientCreateWithColorComponents(rgb, comps3, loc3, 3);
    for (int v = 0; v < 4; v++) {
        static unsigned char px[64 * 48 * 4];
        memset(px, 0, sizeof px);
        CGContextRef c = CGBitmapContextCreate(px, 64, 48, 8, 256, rgb, kCGImageAlphaPremultipliedLast);
        if (v == 1) { CGContextSetRGBFillColor(c, 0, 1, 0, 1); CGContextFillRect(c, (CGRect){{0, 0}, {64, 48}}); }
        if (v == 2) { CGContextScaleCTM(c, 2, 1.5); CGContextClipToRect(c, (CGRect){{3, 4}, {22, 20}}); }
        CGContextDrawConicGradient(c, v ? g3 : g, (CGPoint){20.25, 18.5}, v == 3 ? 2.5 : 1.0);
        for (int y = 0; y < 48; y++) {
            printf("conicbig%d.row%02d ", v, y);
            for (int x = 0; x < 64 * 4; x++) printf("%02x", px[y * 256 + x]);
            printf("\n");
        }
        CGContextRelease(c);
    }
    CGColorSpaceRef gray = CGColorSpaceCreateDeviceGray();
    CGFloat gc[] = {0,1, 1,1};
    CGGradientRef gg = CGGradientCreateWithColorComponents(gray, gc, loc, 2);
    unsigned char gp[32 * 32] = {0};
    CGContextRef c = CGBitmapContextCreate(gp, 32, 32, 8, 32, gray, kCGImageAlphaNone);
    CGContextDrawConicGradient(c, gg, (CGPoint){16, 16}, 0);
    for (int y = 0; y < 32; y++) { printf("conicgray.row%02d ", y); for (int x = 0; x < 32; x++) printf("%02x", gp[y * 32 + x]); printf("\n"); }
}
static void sync_space(const char *tag, CGColorSpaceRef s) {
    char b[96];
    if (!s) { printf("%s none\n", tag); return; }
    CFStringRef n = CGColorSpaceCopyName(s);
    printf("%s %s %d %zu %d\n", tag, n ? th_cstr(n, b, sizeof b) : "-", (int)CGColorSpaceGetModel(s), CGColorSpaceGetNumberOfComponents(s), CGColorSpaceIsWideGamutRGB(s));
}
static void colorsync(void) {
#ifdef __APPLE__
    static const char *const names[] = {"kColorSyncSRGBProfile", "kColorSyncDisplayP3Profile", "kColorSyncGenericRGBProfile", "kColorSyncGenericGrayProfile",
        "kColorSyncGenericCMYKProfile", "kColorSyncAdobeRGB1998Profile", "kColorSyncGenericXYZProfile"};
    void *(*make)(CFStringRef);
    *(void **)&make = dlsym(RTLD_DEFAULT, "ColorSyncProfileCreateWithName");
    for (int i = 0; make && i < 7; i++) {
        CFStringRef *name = dlsym(RTLD_DEFAULT, names[i]);
        void *p = name ? make(*name) : NULL;
        char t[16]; snprintf(t, sizeof t, "csp%d", i);
        sync_space(t, p ? CGColorSpaceCreateWithColorSyncProfile((void *)p, NULL) : NULL);
    }
#endif
}
static int ps_log;
static void ps_begin(void *info) { printf("ps.begin %d\n", *(int *)info); }
static void ps_end(void *info, bool ok) { (void)info; printf("ps.end %d\n", ok); }
static void psconvert(void) {
    int info = 7;
    CGPSConverterCallbacks cb = {0, ps_begin, ps_end, NULL, NULL, NULL, NULL, NULL};
    CGPSConverterRef ps = CGPSConverterCreate(&info, &cb, NULL);
    pb("ps.made", ps != NULL);
    if (!ps) return;
    static const char src[] = "%!PS\n0 0 100 100 rectfill showpage\n";
    static struct sink sink;
    CGDataConsumerCallbacks out = {sink_put, sink_release};
    CGDataConsumerRef dc = CGDataConsumerCreate(&sink, &out);
    CGDataProviderRef in = CGDataProviderCreateWithData(NULL, src, sizeof src - 1, NULL);
    pb("ps.converting", CGPSConverterIsConverting(ps));
    pb("ps.convert", CGPSConverterConvert(ps, in, dc, NULL));
    printf("ps.written %zu\n", sink.n);
    pb("ps.abort", CGPSConverterAbort(ps));
    ps_log = 0;
}
/* the structure tree of a tagged document, as one line per element */
static void tag_walk(CGPDFDictionaryRef e, int depth) {
    const char *type = "?";
    CGPDFDictionaryGetName(e, "S", &type);
    printf("tag.%*s%s", depth, "", type);
    static const char *const keys[] = {"Alt", "ActualText", "Lang", "T"};
    for (int i = 0; i < 4; i++) {
        CGPDFStringRef s = NULL;
        if (CGPDFDictionaryGetString(e, keys[i], &s)) printf(" %s=%.*s", keys[i], (int)CGPDFStringGetLength(s), (const char *)CGPDFStringGetBytePtr(s));
    }
    CGPDFDictionaryRef pg;
    printf(" page=%d", CGPDFDictionaryGetDictionary(e, "Pg", &pg));
    CGPDFArrayRef kids;
    CGPDFInteger mcid;
    if (CGPDFDictionaryGetArray(e, "K", &kids)) {
        printf(" kids=%zu\n", CGPDFArrayGetCount(kids));
        for (size_t i = 0; i < CGPDFArrayGetCount(kids) && depth < 8; i++) { CGPDFDictionaryRef d; if (CGPDFArrayGetDictionary(kids, i, &d)) tag_walk(d, depth + 1); }
    } else printf(" leaf=%d\n", CGPDFDictionaryGetInteger(e, "K", &mcid));
}
static void pdftags(void) {
    static const int all[] = {100,101,102,103,104,105,106,107,108,109,110,111,200,201,202,203,204,205,206,207,300,301,302,303,400,401,402,403,404,405,406,500,501,502,503,504,505,506,507,600,601,602,603,604,605,606,700,701,702,800,0,99,112,900};
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) { const char *n = CGPDFTagTypeGetName((CGPDFTagType)all[i]); printf("tagname %d %s\n", all[i], n ? n : "none"); }
    static struct sink sink;
    CGDataConsumerCallbacks cb = {sink_put, sink_release};
    CGDataConsumerRef dc = CGDataConsumerCreate(&sink, &cb);
    CGRect media = {{0, 0}, {40, 40}};
    CGContextRef c = CGPDFContextCreate(dc, &media, NULL);
    CGDataConsumerRelease(dc);
    CGPDFContextBeginPage(c, NULL);
    CGPDFContextBeginTag(c, (CGPDFTagType)100, NULL);
    CGPDFContextBeginTag(c, (CGPDFTagType)202, NULL);
    CGContextFillRect(c, (CGRect){{1,1},{8,8}});
    CGPDFContextEndTag(c);
    CGPDFContextBeginTag(c, (CGPDFTagType)700, th_have_cf() ? (CFDictionaryRef)th_dict("CGPDFTagPropertyAlternativeText=alt CGPDFTagPropertyActualText=act CGPDFTagPropertyLanguageText=en CGPDFTagPropertyTitleText=ti") : NULL);
    CGContextFillRect(c, (CGRect){{15,15},{8,8}});
    CGPDFContextEndTag(c);
    CGContextFillRect(c, (CGRect){{30,30},{4,4}});
    CGPDFContextEndTag(c);
    CGPDFContextEndPage(c);
    CGPDFContextClose(c);
    CGContextRelease(c);
    PB *p = calloc(1, sizeof *p);
    if (sink.n <= sizeof p->b) { memcpy(p->b, sink.b, sink.n); p->n = sink.n; }
    CGPDFDocumentRef d = pb_open(p);
    free(p);
    pb("tags.open", d != NULL);
    if (!d) return;
    CGPDFDictionaryRef cat = CGPDFDocumentGetCatalog(d), root, mark;
    unsigned char marked = 0;
    pb("tags.marked", CGPDFDictionaryGetDictionary(cat, "MarkInfo", &mark) && CGPDFDictionaryGetBoolean(mark, "Marked", &marked) && marked);
    if (CGPDFDictionaryGetDictionary(cat, "StructTreeRoot", &root)) {
        CGPDFDictionaryRef top;
        if (CGPDFDictionaryGetDictionary(root, "K", &top)) tag_walk(top, 0);
    } else pb("tags.tree", 0);
    render("tags.draw", d, 1);
}
