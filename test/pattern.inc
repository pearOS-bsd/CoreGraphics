/* Patterns: coloured and stencil tiles, matrix, phase, steps.  Included by slice_test.c.  BSD-2-Clause. */
struct pinfo { int which, calls, released; };
static void pat_draw(void *info, CGContextRef c) {
    struct pinfo *p = info;
    p->calls++;
    if (p->which == 0) {
        CGContextSetRGBFillColor(c, 1, 0, 0, 1); CGContextFillRect(c, (CGRect){{0, 0}, {4, 4}});
        CGContextSetRGBFillColor(c, 0, 1, 0, 1); CGContextFillRect(c, (CGRect){{4, 4}, {4, 4}});
        CGContextSetRGBFillColor(c, 0, 0, 1, 1); CGContextFillRect(c, (CGRect){{-20, 3}, {60, 1}});
    } else {
        CGContextFillRect(c, (CGRect){{1, 1}, {3, 5}});
        CGContextFillEllipseInRect(c, (CGRect){{3, 3}, {5, 5}});
    }
}
static void pat_release(void *info) { ((struct pinfo *)info)->released++; }
static void patterns(void) {
    static const struct { CGRect bounds; CGAffineTransform m; CGFloat xs, ys; int colored, tiling; } v[] = {
        {{{0, 0}, {8, 8}}, {1, 0, 0, 1, 0, 0}, 10, 10, 1, 0},
        {{{0, 0}, {8, 8}}, {1, 0, 0, 1, 3, 2}, 8, 8, 1, 0},
        {{{0, 0}, {8, 8}}, {1.5, 0, 0, 1.5, 0, 0}, 9, 9, 1, 1},
        {{{0, 0}, {8, 8}}, {1, 0, 0, 1, 0, 0}, 5, 6, 1, 0},
        {{{-4, -4}, {8, 8}}, {1, 0, 0, 1, 0, 0}, 10, 10, 1, 0},
        {{{0, 0}, {8, 8}}, {0.866, 0.5, -0.5, 0.866, 0, 0}, 12, 12, 1, 1},
        {{{0, 0}, {8, 8}}, {1, 0, 0, 1, 0, 0}, 10, 10, 0, 0},
        {{{0, 0}, {8, 8}}, {1, 0, 0, -1, 0, 0}, 10, 10, 1, 0},
        {{{0, 0}, {8, 8}}, {1, 0, 0, 1, 0.5, 0.25}, 10.5, 10.5, 1, 2},
    };
    for (int i = 0; i < (int)(sizeof v / sizeof *v); i++) for (int mode = 0; mode < 5; mode++) {
        unsigned char px[40 * 40 * 4];
        memset(px, 0, sizeof px);
        struct pinfo info = {v[i].colored ? 0 : 1, 0, 0};
        CGPatternCallbacks cb = {0, pat_draw, pat_release};
        CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
        CGContextRef c = CGBitmapContextCreate(px, 40, 40, 8, 160, rgb, kCGImageAlphaPremultipliedLast);
        CGPatternRef p = CGPatternCreate(&info, v[i].bounds, v[i].m, v[i].xs, v[i].ys, v[i].tiling, v[i].colored, &cb);
        CGColorSpaceRef ps = CGColorSpaceCreatePattern(v[i].colored ? NULL : rgb);
        CGContextSetFillColorSpace(c, ps);
        CGContextSetStrokeColorSpace(c, ps);
        CGFloat col[4] = {1, 0.5, 0, 1}, a = 1;
        CGContextSetFillPattern(c, p, v[i].colored ? &a : col);
        CGContextSetStrokePattern(c, p, v[i].colored ? &a : col);
        if (mode == 1) { CGContextTranslateCTM(c, 3, 5); CGContextScaleCTM(c, 2, 2); }
        if (mode == 2) CGContextSetPatternPhase(c, (CGSize){3, 2});
        if (mode == 3) CGContextSetAlpha(c, 0.5);
        if (mode == 4) { CGContextSetLineWidth(c, 7); CGContextStrokeRect(c, (CGRect){{6, 6}, {28, 28}}); }
        else CGContextFillRect(c, mode == 1 ? (CGRect){{0, 0}, {16, 14}} : (CGRect){{2, 2}, {34, 33}});
        for (int y = 0; y < 40; y++) {
            printf("pat.v%d.m%d.%02d ", i, mode, y);
            for (int x = 0; x < 40; x++) { const unsigned char *q = px + y * 160 + x * 4; printf("%02x%02x%02x%02x", q[0], q[1], q[2], q[3]); }
            printf("\n");
        }
        printf("pat.v%d.m%d.called %d\n", i, mode, info.calls > 0);
        CGPatternRelease(p); CGColorSpaceRelease(ps); CGContextRelease(c); CGColorSpaceRelease(rgb);
        printf("pat.v%d.m%d.released %d\n", i, mode, info.released);
    }
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB(), ps = CGColorSpaceCreatePattern(NULL), pu = CGColorSpaceCreatePattern(rgb);
    printf("pat.cs.model %d %d\n", (int)CGColorSpaceGetModel(ps), (int)CGColorSpaceGetModel(pu));
    printf("pat.cs.ncomp %zu %zu\n", CGColorSpaceGetNumberOfComponents(ps), CGColorSpaceGetNumberOfComponents(pu));
    pb("pat.cs.base", CGColorSpaceGetBaseColorSpace(pu) == rgb);
    pb("pat.cs.nobase", CGColorSpaceGetBaseColorSpace(ps) == NULL);
    struct pinfo info = {0, 0, 0};
    CGPatternCallbacks cb = {0, pat_draw, pat_release};
    CGPatternRef p = CGPatternCreate(&info, (CGRect){{0, 0}, {8, 8}}, CGAffineTransformIdentity, 8, 8, 0, 1, &cb);
    CGFloat a[1] = {0.5};
    CGColorRef col = CGColorCreateWithPattern(ps, p, a);
    pb("pat.color", col != NULL);
    if (col) { printf("pat.color.n %zu %g\n", CGColorGetNumberOfComponents(col), CGColorGetAlpha(col)); pb("pat.color.pattern", CGColorGetPattern(col) == p); }
    CGPatternRelease(p);
    printf("pat.color.held %d\n", info.released);
    CGColorRelease(col);
    printf("pat.color.released %d\n", info.released);
    CGColorSpaceRelease(rgb); CGColorSpaceRelease(ps); CGColorSpaceRelease(pu);
}
