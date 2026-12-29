/* Colour spaces made from data: ICC profiles, calibrated, Lab, indexed, extended and linear copies.  Included by
 * slice_test.c.  The ICC profiles are read from the Mac at run time, none is stored here.  BSD-2-Clause. */
#ifndef __APPLE__
static void spaces(void) {} /* needs CoreFoundation and the Mac's profiles */
#else
/* CoreFoundation through cfhelp.c, so this file needs none of its headers */
const void *th_read(const char *path);
const void *th_bytes(const void *p, long n);
const void *th_string(const char *s);
const char *th_cstr(const void *s, char *buf, size_t n);
const char *th_kind(const void *plist);
void th_drop(const void *o);
static void sp_info(const char *tag, CGColorSpaceRef s) {
    char k[96];
    if (!s) { printf("cs.%s.null 1\n", tag); return; }
    printf("cs.%s.shape %d %zu %zu\n", tag, (int)CGColorSpaceGetModel(s), CGColorSpaceGetNumberOfComponents(s), CGColorSpaceGetColorTableCount(s));
    printf("cs.%s.flags %d%d%d%d\n", tag, CGColorSpaceSupportsOutput(s), CGColorSpaceIsWideGamutRGB(s), CGColorSpaceUsesExtendedRange(s), CGColorSpaceIsHDR(s));
    const void *n = CGColorSpaceCopyName(s);
    char name[96] = "null";
    if (n) { snprintf(name, sizeof name, "%s", th_cstr(n, (char[96]){0}, 96)); th_drop(n); }
    printf("cs.%s.name %s\n", tag, name);
    CGColorSpaceRef b = CGColorSpaceGetBaseColorSpace(s);
    printf("cs.%s.base %d\n", tag, b ? (int)CGColorSpaceGetModel(b) : -9);
    snprintf(k, sizeof k, "cs.%s.icc", tag);
    const void *d = CGColorSpaceCopyICCData(s);
    pb(k, d != NULL);
    if (d) th_drop(d);
}
/* the colour (given in s) as sRGB, to three decimals */
static void sp_conv(const char *tag, CGColorSpaceRef s, const CGFloat *c) {
    if (!s) return;
    CGColorSpaceRef srgb = CGColorSpaceCreateWithName(th_string("kCGColorSpaceSRGB"));
    CGColorRef a = CGColorCreate(s, c);
    CGColorRef r = a ? CGColorCreateCopyByMatchingToColorSpace(srgb, kCGRenderingIntentDefault, a, NULL) : NULL;
    if (r) { const CGFloat *v = CGColorGetComponents(r); printf("cs.%s %.3f %.3f %.3f %.3f\n", tag, v[0], v[1], v[2], v[3]); }
    else printf("cs.%s none\n", tag);
    CGColorRelease(a); CGColorRelease(r); CGColorSpaceRelease(srgb);
}
static void sp_convs(const char *tag, CGColorSpaceRef s) {
    static const CGFloat pts[][5] = {{1, 0, 0, 1, 1}, {0, 1, 0, 1, 1}, {0, 0, 1, 1, 1}, {0.25, 0.5, 0.75, 1, 1}, {0.9, 0.1, 0.5, 0.5, 1}, {0, 0, 0, 1, 1}, {1, 1, 1, 1, 1}};
    if (!s) return;
    size_t n = CGColorSpaceGetNumberOfComponents(s);
    for (int i = 0; i < 7; i++) {
        char k[96]; CGFloat c[6];
        for (size_t j = 0; j < n && j < 4; j++) c[j] = pts[i][j];
        c[n] = 1;
        snprintf(k, sizeof k, "%s.to%d", tag, i);
        sp_conv(k, s, c);
    }
}
static void spaces(void) {
    static const char *files[] = {"AdobeRGB1998.icc", "sRGB Profile.icc", "Display P3.icc", "Generic Gray Gamma 2.2 Profile.icc", "Generic RGB Profile.icc",
                                  "Generic Lab Profile.icc", "Generic CMYK Profile.icc", "ITU-2020.icc", "ROMM RGB.icc", "Generic XYZ Profile.icc"};
    for (int i = 0; i < 10; i++) {
        char path[256], tag[32];
        snprintf(path, sizeof path, "/System/Library/ColorSync/Profiles/%s", files[i]);
        const void *d = th_read(path);
        if (!d) continue;
        CGColorSpaceRef s = CGColorSpaceCreateWithICCData(d);
        snprintf(tag, sizeof tag, "icc%d", i);
        sp_info(tag, s); sp_convs(tag, s);
        if (s) {
            const void *back = CGColorSpaceCopyICCData(s); pb("cs.icc.same", back && th_equal(back, d)); if (back) th_drop(back);
            const void *pl = CGColorSpaceCopyPropertyList(s);
            printf("cs.%s.plist %s\n", tag, th_kind(pl));
            if (pl) { CGColorSpaceRef t = CGColorSpaceCreateWithPropertyList(pl); printf("cs.%s.plback %d\n", tag, t ? (int)CGColorSpaceGetModel(t) : -9); CGColorSpaceRelease(t); th_drop(pl); }
        }
        CGColorSpaceRef ib = i == 5 ? NULL : CGColorSpaceCreateICCBased(s ? CGColorSpaceGetNumberOfComponents(s) : 3, NULL, CGDataProviderCreateWithCFData(d), NULL);
        snprintf(tag, sizeof tag, "iccbased%d", i);
        if (i != 5) sp_info(tag, ib);
        CGColorSpaceRelease(ib); CGColorSpaceRelease(s); th_drop(d);
    }
    unsigned char junk[200] = {0};
    const void *j = th_bytes(junk, sizeof junk);
    sp_info("junk", CGColorSpaceCreateWithICCData(j));
    sp_info("iccnull", CGColorSpaceCreateWithICCData(NULL));
    static const char *names[] = {"kCGColorSpaceSRGB", "kCGColorSpaceDisplayP3", "kCGColorSpaceGenericGrayGamma2_2", "kCGColorSpaceGenericRGB", "kCGColorSpaceDeviceRGB", "kCGColorSpaceGenericLab", "kCGColorSpaceExtendedSRGB"};
    for (int i = 0; i < 7; i++) {
        char tag[32];
        const void *n = th_string(names[i]);
        CGColorSpaceRef s = CGColorSpaceCreateWithName(n);
        snprintf(tag, sizeof tag, "named%d", i);
        sp_info(tag, s);
        const void *pl = CGColorSpaceCopyPropertyList(s);
        printf("cs.%s.plist %s\n", tag, th_kind(pl));
        if (pl) { CGColorSpaceRef t = CGColorSpaceCreateWithPropertyList(pl); printf("cs.%s.plsame %d\n", tag, t && th_equal(t, s)); CGColorSpaceRelease(t); th_drop(pl); }
        const void *d = CGColorSpaceCopyICCData(s);
        if (d) { CGColorSpaceRef t = CGColorSpaceCreateWithICCData(d); snprintf(tag, sizeof tag, "round%d", i); sp_convs(tag, t); CGColorSpaceRelease(t); th_drop(d); }
        CGColorSpaceRef e = CGColorSpaceCreateExtended(s); snprintf(tag, sizeof tag, "ext%d", i); sp_info(tag, e); CGColorSpaceRelease(e);
        CGColorSpaceRef l = CGColorSpaceCreateLinearized(s); snprintf(tag, sizeof tag, "lin%d", i); sp_info(tag, l); sp_convs(tag, l); CGColorSpaceRelease(l);
        CGColorSpaceRef el = CGColorSpaceCreateExtendedLinearized(s); snprintf(tag, sizeof tag, "extlin%d", i); sp_info(tag, el); CGColorSpaceRelease(el);
        CGColorSpaceRelease(s); th_drop(n);
    }
    CGFloat white[3] = {0.9505, 1, 1.089}, black[3] = {0, 0, 0}, gamma[3] = {2.2, 2.2, 2.2}, g1 = 1.8, range[4] = {-100, 100, -100, 100};
    CGFloat mat[9] = {0.4497, 0.2446, 0.0252, 0.3163, 0.6720, 0.1412, 0.1845, 0.0833, 0.9227};
    CGColorSpaceRef cr = CGColorSpaceCreateCalibratedRGB(white, black, gamma, mat), cg = CGColorSpaceCreateCalibratedGray(white, black, g1);
    CGColorSpaceRef lab = CGColorSpaceCreateLab(white, black, range), lab0 = CGColorSpaceCreateLab(white, NULL, NULL);
    sp_info("calrgb", cr); sp_convs("calrgb", cr); sp_info("calgray", cg); sp_convs("calgray", cg);
    sp_info("lab", lab); sp_info("lab0", lab0);
    static const CGFloat labs[][4] = {{50, 0, 0, 1}, {75, 40, -60, 1}, {30, 120, 80, 1}, {100, 0, 0, 1}, {120, -200, 0, 1}};
    for (int i = 0; i < 5; i++) { char k[32]; snprintf(k, sizeof k, "lab.to%d", i); sp_conv(k, lab, labs[i]); }
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    unsigned char tab[12] = {255, 0, 0, 0, 255, 0, 0, 0, 255, 128, 64, 32};
    CGColorSpaceRef ix = CGColorSpaceCreateIndexed(rgb, 3, tab);
    sp_info("indexed", ix);
    if (ix) {
        unsigned char got[12] = {0}; CGColorSpaceGetColorTable(ix, got); pb("cs.indexed.table", !memcmp(got, tab, 12));
        for (int i = 0; i < 6; i++) { char k[32]; CGFloat c[2] = {i, 1}; snprintf(k, sizeof k, "indexed.to%d", i); sp_conv(k, ix, c); }
    }
    CGColorSpaceRef again = CGColorSpaceCreateDeviceRGB();
    pb("cs.indexed.indexed", CGColorSpaceCreateIndexed(ix, 1, tab) == NULL);
    pb("cs.indexed.big", CGColorSpaceCreateIndexed(rgb, 300, tab) == NULL);
    /* the context takes components of the space that was set */
    unsigned char px[8 * 4 * 4] = {0};
    CGContextRef c = CGBitmapContextCreate(px, 8, 4, 8, 32, again, kCGImageAlphaPremultipliedLast);
    CGColorSpaceRef sp[] = {lab, ix, cr, cg};
    static const CGFloat comps[][5] = {{60, 50, 40, 1}, {3, 1}, {0.2, 0.6, 0.8, 1}, {0.4, 1}};
    for (int i = 0; i < 4; i++) if (sp[i]) { CGContextSetFillColorSpace(c, sp[i]); CGContextSetFillColor(c, comps[i]); CGContextFillRect(c, (CGRect){{i * 2, 0}, {2, 4}}); }
    for (int i = 0; i < 4; i++) printf("cs.ctx%d %d %d %d %d\n", i, px[i * 8], px[i * 8 + 1], px[i * 8 + 2], px[i * 8 + 3]);
}
#endif
