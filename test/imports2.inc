/* CGConvertColorDataWithFormat, tone mapped drawing and conversions, platform fonts.  Included by slice_test.c.
 * Looked up at run time: newer than the SDK of the older CI runner.  BSD-2-Clause. */
typedef struct { uint32_t version; CGColorSpaceRef space; uint32_t info; size_t bpc, row; int intent; CGFloat *decode; } th_format;
static void imports2(void) {
    bool (*conv)(size_t, size_t, void *, th_format, void *, th_format, const void *) = (bool (*)(size_t, size_t, void *, th_format, void *, th_format, const void *))dlsym(RTLD_DEFAULT, "CGConvertColorDataWithFormat");
    bool (*tone)(CGContextRef, CGRect, CGImageRef, uint32_t, const void *) = (bool (*)(CGContextRef, CGRect, CGImageRef, uint32_t, const void *))dlsym(RTLD_DEFAULT, "CGContextDrawImageApplyingToneMapping");
    void *(*platform)(void *) = (void *(*)(void *))dlsym(RTLD_DEFAULT, "CGFontCreateWithPlatformFont");
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB(), gray = CGColorSpaceCreateDeviceGray();
    static unsigned char src[16] = {255,0,0,255, 100,50,25,128, 10,200,30,0, 255,255,255,64};
    static const struct { const char *tag; size_t w; int dgray; uint32_t di; size_t dbpc, drow; uint32_t si; } v[] = {
        {"same", 4, 0, 1, 8, 16, 1}, {"pl.last", 4, 0, 3, 8, 16, 1}, {"last.pl", 4, 0, 1, 8, 16, 3}, {"pl.skip", 4, 0, 5, 8, 16, 1},
        {"bgra", 4, 0, 2 | 0x2000, 8, 16, 1}, {"gray", 4, 1, 0, 8, 4, 1}, {"to16", 2, 0, 1 | 0x1000, 16, 16, 1},
        {"tofloat", 2, 0, 1 | 0x100 | 0x2000, 32, 32, 1}, {"nothing", 0, 0, 1, 8, 16, 1}, {"norow", 4, 0, 1, 8, 0, 1}};
    if (conv) for (int i = 0; i < (int)(sizeof v / sizeof *v); i++) {
        unsigned char out[32];
        memset(out, 0x5a, sizeof out);
        th_format d = {0, v[i].dgray ? gray : rgb, v[i].di, v[i].dbpc, v[i].drow, 0, NULL}, s = {0, rgb, v[i].si, 8, 16, 0, NULL};
        int ok = conv(v[i].w, 1, out, d, src, s, NULL);
        printf("imports2.%s %d ", v[i].tag, ok);
        for (int k = 0; k < 32; k++) printf("%02x", out[k]);
        printf("\n");
    }
    if (platform) printf("imports2.platform.null %d\n", platform(NULL) == NULL);
    if (tone) {
        static unsigned char ip[16] = {255,0,0,255, 128,128,128,255, 192,160,64,255, 255,255,255,255};
        CGImageRef im = CGImageCreate(2, 2, 8, 32, 8, rgb, kCGImageAlphaPremultipliedLast, CGDataProviderCreateWithData(NULL, ip, 16, NULL), NULL, 0, 0);
        for (uint32_t m = 0; m < 6; m++) {
            unsigned char px[16] = {0};
            CGContextRef c = CGBitmapContextCreate(px, 2, 2, 8, 8, rgb, kCGImageAlphaPremultipliedLast);
            int ok = tone(c, (CGRect){{0, 0}, {2, 2}}, im, m, NULL);
            printf("imports2.tone%u %d ", m, ok);
            for (int k = 0; k < 16; k++) printf("%02x", px[k]);
            printf("\n");
            CGContextRelease(c);
        }
        CGImageRelease(im);
    }
    CGColorSpaceRelease(rgb); CGColorSpaceRelease(gray);
}
