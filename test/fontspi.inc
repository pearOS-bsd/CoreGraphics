/* CGFont calls without a public header that CoreText and AppKit make.  Included by slice_test.c.  BSD-2-Clause. */
#ifdef PCG_APPLE_TEST
bool CGFontGetGlyphAdvancesForStyle(CGFontRef, const CGAffineTransform *, int, const uint16_t *, size_t, CGSize *);
const int *CGFontGetHMetrics(CGFontRef);
unsigned CGColorSpaceGetIdentifier(CGColorSpaceRef);
#endif
static void fontspi(void) {
    static const char *path[] = {"test/fonts/pcgtest.ttf", "/System/Library/Fonts/Helvetica.ttc", "/System/Library/Fonts/Menlo.ttc",
                                 "/System/Library/Fonts/Monaco.ttf", "/System/Library/Fonts/Times.ttc"};
    static const double m[][4] = {{1, 0, 0, 1}, {5, 0, 0, 5}, {9, 0, 0, 9}, {13, 0, 0, 13}, {16, 0, 0, 16}, {100, 0, 0, 100}, {10, 0, 3, -10}, {0, 12, -12, 0}};
    uint16_t g[3] = {1, 36, 37};
    for (int i = 0; i < (int)(sizeof path / sizeof *path); i++) {
        CGFontRef f = tx_font(path[i]);
        if (!f) continue;
        const int *h = CGFontGetHMetrics(f);
        if (h) printf("fontspi.hm%d %d %d %d %d\n", i, h[0], h[1], h[2], h[3]);
        CGSize a[3] = {{0, 0}, {0, 0}, {0, 0}};
        int ok = CGFontGetGlyphAdvancesForStyle(f, NULL, 0, g, 3, a);
        printf("fontspi.units%d %d %g %g %g\n", i, ok, a[0].width, a[1].width, a[2].width);
        for (int k = 0; k < (int)(sizeof m / sizeof *m); k++) {
            CGAffineTransform t = {m[k][0], m[k][1], m[k][2], m[k][3], 4, 5};
            ok = CGFontGetGlyphAdvancesForStyle(f, &t, 1, g, 3, a);
            printf("fontspi.adv%d.%d %d %.6g,%.6g %.6g,%.6g %.6g,%.6g\n", i, k, ok, a[0].width, a[0].height, a[1].width, a[1].height, a[2].width, a[2].height);
        }
        CGFontRelease(f);
    }
    const char *sp[] = {"kCGColorSpaceSRGB", "kCGColorSpaceGenericGrayGamma2_2", "kCGColorSpaceDisplayP3"};
    for (int i = 0; i < 3; i++) printf("fontspi.id%d %08x\n", i, CGColorSpaceGetIdentifier(CGColorSpaceCreateWithName(th_string(sp[i]))));
    printf("fontspi.iddev %08x %08x\n", CGColorSpaceGetIdentifier(CGColorSpaceCreateDeviceRGB()), CGColorSpaceGetIdentifier(CGColorSpaceCreateDeviceGray()));
}
