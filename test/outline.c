/* PDF outline and document metadata, written and read back by the library under test (Apple's, ours linked in, or ours
 * interposed).  A file of its own because it needs CoreFoundation's headers.  BSD-2-Clause. */
#if defined(PCG_APPLE_TEST) || defined(PCG_HAVE_CF)
#include <CoreGraphics/CoreGraphics.h>
#include <stdio.h>
#include <string.h>

/* ---- outline and document metadata: written and read back by the library under test ---- */
static const void *ol_node(const char *title, const void *dest, const void *kids, int rect) {
    const void *k[4], *v[4];
    long n = 0;
    if (title) { k[n] = kCGPDFOutlineTitle; v[n++] = CFStringCreateWithCString(NULL, title, kCFStringEncodingUTF8); }
    if (dest) { k[n] = kCGPDFOutlineDestination; v[n++] = dest; }
    if (kids) { k[n] = kCGPDFOutlineChildren; v[n++] = kids; }
    if (rect) { k[n] = kCGPDFOutlineDestinationRect; v[n++] = CGRectCreateDictionaryRepresentation(CGRectMake(1, 2, 3, 4)); }
    return CFDictionaryCreate(NULL, k, v, n, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
}
static const void *ol_page(int n) { return CFNumberCreate(NULL, kCFNumberIntType, &n); }
static void ol_print(const char *tag, CFDictionaryRef d, int depth) {
    char b[256] = "-";
    const void *t = CFDictionaryGetValue(d, kCGPDFOutlineTitle), *to = CFDictionaryGetValue(d, kCGPDFOutlineDestination);
    CFArrayRef kids = CFDictionaryGetValue(d, kCGPDFOutlineChildren);
    if (t) CFStringGetCString(t, b, sizeof b, kCFStringEncodingUTF8);
    printf("%s.%d keys %ld title %s", tag, depth, (long)CFDictionaryGetCount(d), b);
    if (to && CFGetTypeID(to) == CFNumberGetTypeID()) { long n = 0; CFNumberGetValue(to, kCFNumberLongType, &n); printf(" page %ld", n); }
    else if (to && CFGetTypeID(to) == CFStringGetTypeID()) { CFStringGetCString(to, b, sizeof b, kCFStringEncodingUTF8); printf(" url %s", b); }
    else if (to && CFGetTypeID(to) == CFURLGetTypeID()) { CFStringGetCString(CFURLGetString(to), b, sizeof b, kCFStringEncodingUTF8); printf(" link %s", b); }
    else if (to) printf(" other");
    printf(" kids %ld\n", kids ? (long)CFArrayGetCount(kids) : -1);
    for (long i = 0; kids && i < CFArrayGetCount(kids); i++) ol_print(tag, CFArrayGetValueAtIndex(kids, i), depth + 1);
}
void pdfoutline(void) {
    static const char *const names[] = { "none", "empty", "one", "tree" };
    for (int v = 0; v < 4; v++) {
        CFMutableDataRef md = CFDataCreateMutable(NULL, 0);
        CGRect media = CGRectMake(0, 0, 200, 300);
        CGDataConsumerRef dc = CGDataConsumerCreateWithCFData(md);
        CGContextRef c = CGPDFContextCreate(dc, &media, NULL);
        static const char xmp[] = "<x:xmpmeta xmlns:x=\"adobe:ns:meta/\"/>";
        if (v == 3) CGPDFContextAddDocumentMetadata(c, CFDataCreate(NULL, (const unsigned char *)xmp, sizeof xmp - 1));
        for (int i = 0; i < 3; i++) { CGPDFContextBeginPage(c, NULL); CGPDFContextEndPage(c); }
        const void *url = CFURLCreateWithString(NULL, CFSTR("http://example.com/a"), NULL);
        const void *deep[] = { ol_node("Deep", ol_page(3), NULL, 0) };
        const void *kids[] = { ol_node("Child \xc3\xa9 (1)", ol_page(2), CFArrayCreate(NULL, deep, 1, &kCFTypeArrayCallBacks), 1),
                               ol_node("Web", url, NULL, 0), ol_node("Text", CFSTR("there"), NULL, 0) };
        const void *top[] = { ol_node("First", ol_page(1), CFArrayCreate(NULL, kids, 3, &kCFTypeArrayCallBacks), 0),
                              ol_node("Nine", ol_page(9), NULL, 0),
                              ol_node("Last", ol_page(3), NULL, 0) };
        if (v) CGPDFContextSetOutline(c, ol_node(NULL, NULL, CFArrayCreate(NULL, top, v == 1 ? 0 : v == 2 ? 1 : 3, &kCFTypeArrayCallBacks), 0));
        CGPDFContextClose(c);
        CGContextRelease(c);
        CGDataConsumerRelease(dc);
        CGDataProviderRef dp = CGDataProviderCreateWithCFData(md);
        CGPDFDocumentRef d = CGPDFDocumentCreateWithProvider(dp);
        CFDictionaryRef o = CGPDFDocumentGetOutline(d);
        printf("outline.%s %d\n", names[v], o != NULL);
        if (o) ol_print(names[v], o, 0);
        CGPDFDictionaryRef cat = CGPDFDocumentGetCatalog(d), ol = NULL;
        CGPDFStreamRef s = NULL;
        long count = 0;
        int has = CGPDFDictionaryGetDictionary(cat, "Outlines", &ol);
        if (ol) CGPDFDictionaryGetInteger(ol, "Count", &count);
        printf("outline.%s.dict %d count %ld\n", names[v], has, count);
        printf("outline.%s.meta %d", names[v], CGPDFDictionaryGetStream(cat, "Metadata", &s));
        if (s) {
            CGPDFDataFormat format;
            CFDataRef data = CGPDFStreamCopyData(s, &format);
            printf(" %.*s", (int)CFDataGetLength(data), (const char *)CFDataGetBytePtr(data));
        }
        printf("\n");
    }
}
/* ---- CGColorConversionInfo ---- */
static void cc_conv(const char *tag, CGColorConversionInfoRef i, CGBitmapInfo si, size_t sbpc, size_t sbpp, CGBitmapInfo di, size_t dbpc, size_t dbpp, const void *in, int w) {
    unsigned char out[512];
    memset(out, 0xaa, sizeof out);
    CGColorBufferFormat s = {0, si, sbpc, sbpp, w * sbpp / 8}, d = {0, di, dbpc, dbpp, w * dbpp / 8};
    int ok = i && CGColorConversionInfoConvertData(i, w, 1, out, d, in, s, NULL);
    printf("%s %d", tag, ok);
    if (ok && dbpc == 8) for (size_t k = 0; k < w * dbpp / 8; k++) printf(" %u", out[k]);
    if (ok && dbpc == 16) for (size_t k = 0; k < w * dbpp / 16; k++) printf(" %.3f", ((unsigned short *)out)[k] / 65535.0);
    if (ok && dbpc == 32) for (size_t k = 0; k < w * dbpp / 32; k++) printf(" %.4f", ((float *)out)[k]);
    printf("\n");
}
void colorconversion(void) {
    CGColorSpaceRef s = CGColorSpaceCreateWithName(kCGColorSpaceSRGB), p3 = CGColorSpaceCreateWithName(kCGColorSpaceDisplayP3),
                    lin = CGColorSpaceCreateWithName(kCGColorSpaceLinearSRGB), g = CGColorSpaceCreateWithName(kCGColorSpaceGenericGrayGamma2_2),
                    c = CGColorSpaceCreateWithName(kCGColorSpaceGenericCMYK), dr = CGColorSpaceCreateDeviceRGB(), dg = CGColorSpaceCreateDeviceGray(),
                    pat = CGColorSpaceCreatePattern(NULL);
    char b[128] = "";
    CFStringGetCString(CFCopyTypeIDDescription(CGColorConversionInfoGetTypeID()), b, sizeof b, kCFStringEncodingUTF8);
    printf("cc.type %s\n", b);
    CFStringGetCString(kCGColorConversionBlackPointCompensation, b, sizeof b, kCFStringEncodingUTF8);
    printf("cc.key %s\n", b);
    CFStringGetCString(kCGColorConversionTRCSize, b, sizeof b, kCFStringEncodingUTF8);
    printf("cc.key %s\n", b);
    CGColorSpaceRef pairs[][2] = {{s, p3}, {NULL, p3}, {s, NULL}, {NULL, NULL}, {s, s}, {pat, s}, {s, g}, {g, s}, {dr, dg}, {s, c}, {dr, s}, {s, dr}};
    for (int k = 0; k < 12; k++) printf("cc.create.%d %d\n", k, CGColorConversionInfoCreate(pairs[k][0], pairs[k][1]) != NULL);
    printf("cc.opts %d\n", CGColorConversionInfoCreateWithOptions(s, p3, NULL) != NULL);
    printf("cc.list1 %d\n", CGColorConversionInfoCreateFromList(NULL, s, kCGColorConversionTransformFromSpace, kCGRenderingIntentDefault, NULL) != NULL);
    printf("cc.list0 %d\n", CGColorConversionInfoCreateFromList(NULL, NULL, kCGColorConversionTransformFromSpace, kCGRenderingIntentDefault, NULL) != NULL);
    CGColorConversionInfoRef via = CGColorConversionInfoCreateFromList(NULL, s, kCGColorConversionTransformFromSpace, kCGRenderingIntentDefault,
        g, kCGColorConversionTransformApplySpace, kCGRenderingIntentDefault, p3, kCGColorConversionTransformToSpace, kCGRenderingIntentDefault, NULL);
    printf("cc.via %d\n", via != NULL);
    unsigned char rgba[] = {255, 0, 0, 255, 0, 255, 0, 128, 12, 100, 200, 255, 128, 128, 128, 0}, grey[] = {0, 1, 64, 128, 200, 254, 255, 77};
    CGBitmapInfo last = kCGImageAlphaLast, pre = kCGImageAlphaPremultipliedLast, none = kCGImageAlphaNone;
    CGBitmapInfo f32 = kCGImageAlphaLast | kCGBitmapByteOrder32Little | kCGBitmapFloatComponents;
    CGColorConversionInfoRef sp = CGColorConversionInfoCreate(s, p3);
    cc_conv("cc.last", sp, last, 8, 32, last, 8, 32, rgba, 4);
    cc_conv("cc.pre", sp, pre, 8, 32, pre, 8, 32, rgba, 4);
    cc_conv("cc.pre2last", sp, pre, 8, 32, last, 8, 32, rgba, 4);
    cc_conv("cc.skip", sp, kCGImageAlphaNoneSkipLast, 8, 32, kCGImageAlphaNoneSkipFirst, 8, 32, rgba, 4);
    cc_conv("cc.first", sp, last, 8, 32, kCGImageAlphaPremultipliedFirst, 8, 32, rgba, 4);
    cc_conv("cc.le", sp, last, 8, 32, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little, 8, 32, rgba, 4);
    cc_conv("cc.16", sp, last, 8, 32, last | kCGBitmapByteOrder16Little, 16, 64, rgba, 4);
    cc_conv("cc.f", sp, last, 8, 32, f32, 32, 128, rgba, 4);
    cc_conv("cc.rgb24", sp, last, 8, 32, none, 8, 24, rgba, 4);
    float f[] = {1.5f, -0.25f, 0.5f, 1};
    cc_conv("cc.fin", sp, f32, 32, 128, f32, 32, 128, f, 1);
    cc_conv("cc.lin", CGColorConversionInfoCreate(s, lin), none, 8, 24, none | kCGBitmapByteOrder16Little, 16, 48, grey, 2);
    cc_conv("cc.lin.back", CGColorConversionInfoCreate(lin, s), none, 8, 24, none, 8, 24, grey, 2);
    cc_conv("cc.gray", CGColorConversionInfoCreate(s, g), last, 8, 32, none, 8, 8, rgba, 4);
    cc_conv("cc.fromgray", CGColorConversionInfoCreate(g, s), none, 8, 8, none, 8, 24, grey, 8);
    cc_conv("cc.cmyk", CGColorConversionInfoCreate(s, c), last, 8, 32, none, 8, 32, rgba, 4);
    cc_conv("cc.via", via, last, 8, 32, last, 8, 32, rgba, 4);
}
#else
void pdfoutline(void) {} /* needs CoreFoundation */
void colorconversion(void) {}
#endif
