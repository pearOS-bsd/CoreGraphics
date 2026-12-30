/* CGFont and glyph drawing.  Included by slice_test.c.  BSD-2-Clause.  The shapes of test/fonts/pcgtest.ttf
 * (tools/make-test-font.py) show the rasteriser's rules; the Mac's own fonts, read at run time, show the whole. */
static CGFontRef tx_font(const char *path) {
    CGDataProviderRef p = CGDataProviderCreateWithFilename(path);
    if (!p) return NULL;
    CGFontRef f = CGFontCreateWithDataProvider(p);
    CGDataProviderRelease(p);
    return f;
}
static void tx_dump(const char *tag, const unsigned char *px, int w, int h) {
    for (int y = 0; y < h; y++) {
        printf("%s.%02d ", tag, y);
        for (int x = 0; x < w; x++) { const unsigned char *q = px + (y * w + x) * 4; printf("%02x%02x%02x%02x", q[0], q[1], q[2], q[3]); }
        printf("\n");
    }
}
static void tx_shape(const char *tag, CGFontRef f, uint16_t glyph, CGFloat size, CGFloat x, CGFloat y, int how) {
    unsigned char px[24 * 24 * 4];
    memset(px, 0, sizeof px);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef c = CGBitmapContextCreate(px, 24, 24, 8, 96, cs, kCGImageAlphaPremultipliedLast);
    if (how != 1) { CGContextSetRGBFillColor(c, 1, 1, 1, 1); CGContextFillRect(c, (CGRect){{0, 0}, {24, 24}}); }
    CGContextSetRGBFillColor(c, 0, 0, 0, 1);
    CGContextSetRGBStrokeColor(c, 0, 0, 1, 1);
    if (how == 2) { CGContextSetRGBFillColor(c, 0, 0, 0, 1); CGContextFillRect(c, (CGRect){{0, 0}, {24, 24}}); CGContextSetRGBFillColor(c, 1, 1, 1, 1); }
    if (how == 3) CGContextSetShouldSmoothFonts(c, false);
    if (how == 4) CGContextSetShouldAntialias(c, false);
    if (how == 5) CGContextSetRGBFillColor(c, 0.9, 0.1, 0.1, 0.5);
    if (how == 6) CGContextSetRGBFillColor(c, 0.1, 0.7, 0.2, 1);
    if (how == 7) { CGContextTranslateCTM(c, 2, 3); CGContextScaleCTM(c, 1.5, 2); x /= 2; y /= 2; size /= 2; }
    if (how == 8) CGContextSetTextMatrix(c, (CGAffineTransform){1, 0, 0.3, 1, 0, 0});
    if (how == 9) { CGContextTranslateCTM(c, 0, 24); CGContextScaleCTM(c, 1, -1); CGContextSetTextMatrix(c, (CGAffineTransform){1, 0, 0, -1, 0, 0}); y = 20 - y; }
    if (how == 10) CGContextSetTextDrawingMode(c, kCGTextStroke);
    if (how == 11) CGContextSetTextDrawingMode(c, kCGTextFillStroke);
    if (how == 12) CGContextSetTextDrawingMode(c, kCGTextClip);
    if (how == 13) CGContextSetTextDrawingMode(c, kCGTextInvisible);
    if (how == 14) { CGContextTranslateCTM(c, 12, 12); CGContextRotateCTM(c, 0.4); CGContextTranslateCTM(c, -12, -12); }
    if (how == 15) CGContextSetShouldSubpixelQuantizeFonts(c, false);
    if (how == 16) CGContextSetAllowsFontSmoothing(c, false);
    CGContextSetFont(c, f);
    CGContextSetFontSize(c, size);
    CGPoint p = {x, y};
    CGContextShowGlyphsAtPositions(c, &glyph, &p, 1);
    if (how == 12) CGContextFillRect(c, (CGRect){{0, 0}, {24, 12}});
    tx_dump(tag, px, 24, 24);
    CGContextRelease(c); CGColorSpaceRelease(cs);
}
/* two glyphs and more through the other calls, on a wide canvas */
static void tx_line(const char *tag, CGFontRef f, CGFloat size, int how) {
    static unsigned char px[96 * 24 * 4];
    memset(px, 0, sizeof px);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef c = CGBitmapContextCreate(px, 96, 24, 8, 384, cs, kCGImageAlphaPremultipliedLast);
    CGContextSetRGBFillColor(c, 1, 1, 1, 1); CGContextFillRect(c, (CGRect){{0, 0}, {96, 24}});
    CGContextSetRGBFillColor(c, 0, 0, 0, how == 2 ? 0.5 : 1);
    CGContextSetFont(c, f); CGContextSetFontSize(c, size);
    uint16_t g[8];
    static const char *const names[] = {"H", "a", "g", "y", "ampersand", "at", "eight", "period"};
    for (int i = 0; i < 8; i++) { const void *s = th_str(names[i]); g[i] = CGFontGetGlyphWithGlyphName(f, s); th_free(s); }
    CGPoint pos[8]; CGSize adv[8];
    for (int i = 0; i < 8; i++) { pos[i] = (CGPoint){2 + i * size * 0.63, 6.3}; adv[i] = (CGSize){size * 0.63, 0}; }
    if (how == 0 || how == 2) CGContextShowGlyphsAtPositions(c, g, pos, 8);
    if (how == 1) { CGContextSetCharacterSpacing(c, 1.5); CGContextShowGlyphsAtPoint(c, 2, 6, g, 8); }
    if (how == 3) { CGContextSetTextPosition(c, 2, 6); CGContextShowGlyphsWithAdvances(c, g, adv, 8); }
    CGPoint at = CGContextGetTextPosition(c);
    printf("%s.pos %.3f %.3f\n", tag, at.x, at.y);
    tx_dump(tag, px, 96, 24);
    CGContextRelease(c); CGColorSpaceRelease(cs);
}
static void tx_info(const char *tag, CGFontRef f) {
    if (!f) { printf("tx.%s.null 1\n", tag); return; }
    printf("tx.%s.n %zu %d\n", tag, CGFontGetNumberOfGlyphs(f), CGFontGetUnitsPerEm(f));
    printf("tx.%s.m %d %d %d %d %d\n", tag, CGFontGetAscent(f), CGFontGetDescent(f), CGFontGetLeading(f), CGFontGetCapHeight(f), CGFontGetXHeight(f));
    CGRect b = CGFontGetFontBBox(f);
    printf("tx.%s.bbox %g %g %g %g %g %g\n", tag, b.origin.x, b.origin.y, b.size.width, b.size.height, CGFontGetItalicAngle(f), CGFontGetStemV(f));
    uint16_t g[5] = {0, 1, 2, 3, 4}; int adv[5]; CGRect box[5];
    pb("tx.adv.ok", CGFontGetGlyphAdvances(f, g, 5, adv));
    pb("tx.box.ok", CGFontGetGlyphBBoxes(f, g, 5, box));
    for (int i = 0; i < 5; i++) printf("tx.%s.g%d %d %g %g %g %g\n", tag, i, adv[i], box[i].origin.x, box[i].origin.y, box[i].size.width, box[i].size.height);
    char buf[256];
    const void *s = CGFontCopyPostScriptName(f); printf("tx.%s.ps %s\n", tag, s ? th_cstr(s, buf, sizeof buf) : "null"); th_free(s);
    s = CGFontCopyFullName(f); printf("tx.%s.full %s\n", tag, s ? th_cstr(s, buf, sizeof buf) : "null"); th_free(s);
    for (int i = 1; i < 4; i++) { s = CGFontCopyGlyphNameForGlyph(f, (uint16_t)(i * 3)); printf("tx.%s.gn%d %s\n", tag, i, s ? th_cstr(s, buf, sizeof buf) : "null"); if (s) { printf("tx.%s.gi%d %d\n", tag, i, CGFontGetGlyphWithGlyphName(f, s)); th_free(s); } }
}
/* text written into a PDF stays text: the page is drawn again from the file */
static size_t tx_sink(void *info, const void *p, size_t n) { return fwrite(p, 1, n, info); }
static void tx_pdf(CGFontRef f) {
    static unsigned char file[1 << 16];
    FILE *tmp = tmpfile();
    if (!tmp) return;
    CGDataConsumerCallbacks cb = {tx_sink, NULL};
    CGDataConsumerRef to = CGDataConsumerCreate(tmp, &cb);
    CGRect box = {{0, 0}, {48, 24}};
    CGContextRef c = CGPDFContextCreate(to, &box, NULL);
    CGDataConsumerRelease(to);
    if (!c) { fclose(tmp); return; }
    CGPDFContextBeginPage(c, NULL);
    CGContextSetFont(c, f); CGContextSetFontSize(c, 14);
    uint16_t g[3] = {2, 5, 6};
    CGPoint at[3] = {{3, 6}, {19, 6}, {33, 6}};
    CGContextShowGlyphsAtPositions(c, g, at, 3);
    CGPDFContextEndPage(c);
    CGPDFContextClose(c);
    CGContextRelease(c);
    rewind(tmp);
    size_t n = fread(file, 1, sizeof file, tmp);
    fclose(tmp);
    CGDataProviderRef p = CGDataProviderCreateWithData(NULL, file, n, NULL);
    CGPDFDocumentRef d = CGPDFDocumentCreateWithProvider(p);
    CGDataProviderRelease(p);
    pb("tx.pdf.open", d != NULL);
    if (!d) return;
    static unsigned char px[48 * 24 * 4];
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef b = CGBitmapContextCreate(px, 48, 24, 8, 192, cs, kCGImageAlphaPremultipliedLast);
    CGContextSetRGBFillColor(b, 1, 1, 1, 1); CGContextFillRect(b, box);
    CGContextDrawPDFPage(b, CGPDFDocumentGetPage(d, 1));
    tx_dump("tx.pdf", px, 48, 24);
    CGContextRelease(b); CGColorSpaceRelease(cs);
    CGPDFDocumentRelease(d);
}
static void text(void) {
    CGFontRef f = tx_font("test/fonts/pcgtest.ttf");
    tx_info("test", f);
    if (!f) return;
    char tag[64];
    static const CGFloat sizes[] = {3, 7, 10, 14, 18};
    for (int g = 2; g <= 6; g++) for (int i = 0; i < 5; i++) { snprintf(tag, sizeof tag, "tx.size.g%d.s%d", g, i); tx_shape(tag, f, (uint16_t)g, sizes[i], 3.45, 3.55, 0); }
    for (int how = 1; how <= 16; how++) for (int g = 5; g <= 6; g++) { snprintf(tag, sizeof tag, "tx.how%d.g%d", how, g); tx_shape(tag, f, (uint16_t)g, 16, 3.45, 3.55, how); }
    tx_pdf(f);
    CGFontRelease(f);
    if (!th_have_cf()) return;
    static const char *mac[] = {"Helvetica", "Times-Roman", "LucidaGrande", ".SFNS-Regular", "Menlo-Regular"};
    for (int i = 0; i < 5; i++) {
        const void *n = th_str(mac[i]);
        CGFontRef m = CGFontCreateWithFontName(n);
        th_free(n);
        snprintf(tag, sizeof tag, "mac%d", i);
        tx_info(tag, m);
        if (!m) continue;
        static const CGFloat ms[] = {9, 11, 13, 16, 20};
        for (int s = 0; s < 5; s++) { snprintf(tag, sizeof tag, "tx.mac%d.s%d", i, s); tx_line(tag, m, ms[s], 0); }
        for (int how = 1; how < 4; how++) { snprintf(tag, sizeof tag, "tx.mac%d.h%d", i, how); tx_line(tag, m, 13, how); }
        CGFontRelease(m);
    }
}
