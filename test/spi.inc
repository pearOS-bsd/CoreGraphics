/* Calls without a public header.  Included by slice_test.c.  BSD-2-Clause. */
#ifdef PCG_APPLE_TEST
void CGContextSetCompositeOperation(CGContextRef, int); int CGContextGetCompositeOperation(CGContextRef);
int CGContextGetType(CGContextRef); CGFloat CGContextGetAlpha(CGContextRef);
bool CGContextGetShouldSmoothFonts(CGContextRef), CGContextGetAllowsFontSmoothing(CGContextRef), CGContextGetAllowsAntialiasing(CGContextRef);
size_t CGContextGetLineDashCount(CGContextRef); void CGContextGetLineDashPattern(CGContextRef, CGFloat *phase, CGFloat *lengths, size_t max);
bool CGFloatIsValid(CGFloat); size_t CGBitmapGetAlignedBytesPerRow(size_t);
bool CGColorSpaceEqualToColorSpace(CGColorSpaceRef, CGColorSpaceRef);
#endif
const void *th_string(const char *);
static void spi(void) {
    static unsigned char px[8 * 8 * 4];
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB(), gray = CGColorSpaceCreateDeviceGray();
    CGContextRef c = CGBitmapContextCreate(px, 8, 8, 8, 32, rgb, kCGImageAlphaPremultipliedLast);
    printf("spi.type %d\n", CGContextGetType(c));
    printf("spi.start %d %a %d %d %d %zu\n", CGContextGetCompositeOperation(c), (double)CGContextGetAlpha(c), CGContextGetShouldSmoothFonts(c),
           CGContextGetAllowsFontSmoothing(c), CGContextGetAllowsAntialiasing(c), CGContextGetLineDashCount(c));
    for (int m = -1; m < 30; m++) {
        CGContextSetBlendMode(c, 0); CGContextSetBlendMode(c, m);
        printf("spi.blend%d %d\n", m, CGContextGetCompositeOperation(c));
    }
    for (int op = -1; op < 30; op++) {
        CGContextSetBlendMode(c, 0);
        if (op >= 0 && op < 28) CGContextSetCompositeOperation(c, op);
        memset(px, 0, sizeof px);
        CGContextSetRGBFillColor(c, 1, 0, 0, 0.5); CGContextFillRect(c, (CGRect){{0,0},{8,8}});
        CGContextSetCompositeOperation(c, 2);
        if (op >= 0 && op < 28) CGContextSetCompositeOperation(c, op);
        CGContextSetRGBFillColor(c, 0, 1, 0, 0.25); CGContextFillRect(c, (CGRect){{0,0},{8,8}});
        printf("spi.op%d %d %02x%02x%02x%02x\n", op, CGContextGetCompositeOperation(c), px[0], px[1], px[2], px[3]);
    }
    CGContextSetAlpha(c, 0.3); CGContextSetShouldSmoothFonts(c, false); CGContextSetAllowsFontSmoothing(c, false); CGContextSetAllowsAntialiasing(c, false);
    CGFloat d[] = {3, 1, 4}, got[8] = {0}, phase = -1;
    CGContextSetLineDash(c, 2, d, 3);
    CGContextGetLineDashPattern(c, &phase, got, 8);
    printf("spi.set %a %d %d %d %zu %a %a %a %a %a\n", (double)CGContextGetAlpha(c), CGContextGetShouldSmoothFonts(c), CGContextGetAllowsFontSmoothing(c),
           CGContextGetAllowsAntialiasing(c), CGContextGetLineDashCount(c), (double)phase, (double)got[0], (double)got[1], (double)got[2], (double)got[3]);
    CGContextSetLineDash(c, 5, NULL, 0); phase = -1; got[0] = -1;
    CGContextGetLineDashPattern(c, &phase, got, 8);
    printf("spi.nodash %zu %a %a\n", CGContextGetLineDashCount(c), (double)phase, (double)got[0]);
    printf("spi.valid %d %d %d %d\n", CGFloatIsValid(1), CGFloatIsValid(1.0 / 0.0), CGFloatIsValid(-1.0 / 0.0), CGFloatIsValid(0.0 / 0.0));
    printf("spi.row %zu %zu %zu %zu\n", CGBitmapGetAlignedBytesPerRow(0), CGBitmapGetAlignedBytesPerRow(1), CGBitmapGetAlignedBytesPerRow(32), CGBitmapGetAlignedBytesPerRow(33));
    CGColorSpaceRef s1 = CGColorSpaceCreateWithName(th_string("kCGColorSpaceSRGB")), s2 = CGColorSpaceCreateWithName(th_string("kCGColorSpaceSRGB")), p3 = CGColorSpaceCreateWithName(th_string("kCGColorSpaceDisplayP3"));
    printf("spi.same %d %d %d %d %d %d\n", CGColorSpaceEqualToColorSpace(s1, s2), CGColorSpaceEqualToColorSpace(s1, p3), CGColorSpaceEqualToColorSpace(s1, rgb),
           CGColorSpaceEqualToColorSpace(rgb, gray), CGColorSpaceEqualToColorSpace(NULL, NULL), CGColorSpaceEqualToColorSpace(s1, NULL));
    CGContextRelease(c);
}
