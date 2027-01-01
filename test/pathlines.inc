/* CGPath flattening, line operations and separate components.  Included by slice_test.c.  BSD-2-Clause. */
static void line_pair(const char *name, CGPathRef line, CGPathRef mask) {
    char t[96];
    for (int eo = 0; eo < 2; eo++) {
        snprintf(t, sizeof t, "line.%s.%d.inter", name, eo); bool_show(t, CGPathCreateCopyOfLineByIntersectingPath(line, mask, eo));
        snprintf(t, sizeof t, "line.%s.%d.sub", name, eo); bool_show(t, CGPathCreateCopyOfLineBySubtractingPath(line, mask, eo));
    }
}
const void *th_at(const void *a, long i);
static void parts_show(const char *name, CGPathRef p) {
    for (int eo = 0; eo < 2; eo++) {
        CFArrayRef a = CGPathCreateSeparateComponents(p, eo);
        long n = th_count(a);
        printf("parts.%s.%d.parts %ld\n", name, eo, n);
        for (long i = 0; i < n; i++) {
            char t[96];
            snprintf(t, sizeof t, "parts.%s.%d.%ld", name, eo, i);
            bool_show(t, CGPathRetain((CGPathRef)th_at(a, i)));
        }
        th_free(a);
    }
}
static CGMutablePathRef line_open(int n, const double *xy) {
    CGMutablePathRef p = CGPathCreateMutable();
    CGPathMoveToPoint(p, NULL, xy[0], xy[1]);
    for (int i = 1; i < n; i++) CGPathAddLineToPoint(p, NULL, xy[2 * i], xy[2 * i + 1]);
    return p;
}
static void flat_element(void *info, const CGPathElement *e) {
    booldump *d = info;
    if (d->n < 6 || d->n % 97 == 0) bool_element(info, e);
    else d->n++;
}
static void flat_show(const char *name, CGPathRef p) {
    static const double tol[] = {0, 0.01, 0.1, 0.5, 1, 4, 100};
    for (int i = 0; i < 7; i++) {
        char t[96];
        snprintf(t, sizeof t, "flat.%s.%d", name, i);
        CGPathRef q = CGPathCreateCopyByFlattening(p, tol[i]);
        /* long outputs: the count, the first elements and every 97th */
        booldump d = {t, 0};
        if (q) CGPathApply(q, &d, flat_element);
        printf("%s.count %d\n", t, q ? d.n : -1);
        CGPathRelease(q);
    }
}
static void pathlines(void) {
    CGPathRef r = CGPathCreateWithRect(CGRectMake(0, 0, 10, 10), NULL);
    static const double across[] = {-5, 5, 15, 5}, in[] = {2, 2, 8, 8}, out[] = {20, 0, 30, 5}, zig[] = {-5, 2, 5, 2, 15, 8, 5, 8, -5, 8};
    static const double back[] = {15, 3, -5, 7}, edge[] = {-5, 0, 15, 0}, ends[] = {0, 5, 10, 5}, two[] = {5, -5, 5, 5, 15, 5};
    line_pair("across", line_open(2, across), r);
    line_pair("in", line_open(2, in), r);
    line_pair("out", line_open(2, out), r);
    line_pair("zig", line_open(5, zig), r);
    line_pair("back", line_open(2, back), r);
    line_pair("edge", line_open(2, edge), r);
    line_pair("ends", line_open(2, ends), r);
    line_pair("two", line_open(3, two), r);
    CGMutablePathRef closed = CGPathCreateMutable();
    CGPathAddRect(closed, NULL, CGRectMake(5, 5, 10, 10));
    line_pair("closed", closed, r);
    CGMutablePathRef cin = CGPathCreateMutable();
    CGPathAddRect(cin, NULL, CGRectMake(2, 2, 5, 5));
    line_pair("closedin", cin, r);
    CGMutablePathRef curve = CGPathCreateMutable();
    CGPathMoveToPoint(curve, NULL, -5, 5);
    CGPathAddCurveToPoint(curve, NULL, 2, 20, 8, -10, 15, 5);
    line_pair("curve", curve, r);
    CGMutablePathRef quad = CGPathCreateMutable();
    CGPathMoveToPoint(quad, NULL, -5, -5);
    CGPathAddQuadCurveToPoint(quad, NULL, 5, 25, 15, -5);
    CGPathAddLineToPoint(quad, NULL, -5, -5);
    line_pair("quad", quad, r);
    CGPathRef e = CGPathCreateWithEllipseInRect(CGRectMake(0, 0, 10, 10), NULL);
    line_pair("ellipse", e, CGPathCreateWithRect(CGRectMake(5, -2, 10, 14), NULL));
    line_pair("ellipseline", line_open(2, across), e);
    CGMutablePathRef sub = CGPathCreateMutable();
    CGPathMoveToPoint(sub, NULL, -5, 3); CGPathAddLineToPoint(sub, NULL, 15, 3);
    CGPathMoveToPoint(sub, NULL, 15, 7); CGPathAddLineToPoint(sub, NULL, -5, 7);
    line_pair("subpaths", sub, r);
    line_pair("empty", line_open(2, across), CGPathCreateMutable());
    line_pair("noline", CGPathCreateMutable(), r);
    for (int i = 0; i < 6; i++) {
        char name[32];
        snprintf(name, sizeof name, "random%d", i);
        CGPathRef a = bool_random(i % 4, 3), b = bool_random(0, 5);
        line_pair(name, a, b);
    }

    parts_show("rect", r);
    parts_show("empty", CGPathCreateMutable());
    CGMutablePathRef p = CGPathCreateMutable();
    CGPathAddRect(p, NULL, CGRectMake(0, 0, 10, 10));
    CGPathAddRect(p, NULL, CGRectMake(20, 0, 10, 10));
    parts_show("apart", p);
    p = CGPathCreateMutable();
    CGPathAddRect(p, NULL, CGRectMake(0, 0, 30, 30));
    CGPathAddRect(p, NULL, CGRectMake(5, 5, 20, 20));
    CGPathAddRect(p, NULL, CGRectMake(10, 10, 10, 10));
    CGPathAddRect(p, NULL, CGRectMake(40, 0, 10, 10));
    parts_show("nested", p);
    p = CGPathCreateMutable();
    CGPathAddRect(p, NULL, CGRectMake(0, 0, 10, 10));
    CGPathAddRect(p, NULL, CGRectMake(5, 5, 10, 10));
    parts_show("overlap", p);
    p = CGPathCreateMutable();
    CGPathAddEllipseInRect(p, NULL, CGRectMake(0, 0, 40, 40));
    CGPathAddEllipseInRect(p, NULL, CGRectMake(10, 10, 20, 20));
    CGPathAddEllipseInRect(p, NULL, CGRectMake(50, 5, 20, 20));
    parts_show("rings", p);
    parts_show("line", line_open(3, two));
    for (int i = 0; i < 4; i++) {
        char name[32];
        snprintf(name, sizeof name, "random%d", i);
        parts_show(name, bool_random(i % 4, 5));
    }

    CGMutablePathRef c = CGPathCreateMutable();
    CGPathMoveToPoint(c, NULL, 0, 0);
    CGPathAddCurveToPoint(c, NULL, 30, 90, 70, -40, 100, 50);
    bool_show("flat.cubic.all", CGPathCreateCopyByFlattening(c, 1));
    flat_show("cubic", c);
    CGMutablePathRef q = CGPathCreateMutable();
    CGPathMoveToPoint(q, NULL, 0, 0);
    CGPathAddQuadCurveToPoint(q, NULL, 50, 100, 100, 0);
    CGPathCloseSubpath(q);
    bool_show("flat.quad.all", CGPathCreateCopyByFlattening(q, 1));
    flat_show("quad", q);
    bool_show("flat.ell.all", CGPathCreateCopyByFlattening(e, 0.5));
    flat_show("ell", CGPathCreateWithEllipseInRect(CGRectMake(3, 4, 1000, 700), NULL));
    flat_show("lines", line_open(5, zig));
    bool_show("flat.lines.all", CGPathCreateCopyByFlattening(line_open(5, zig), 1));
    flat_show("empty", CGPathCreateMutable());
    CGMutablePathRef m = CGPathCreateMutable();
    CGPathMoveToPoint(m, NULL, 1, 2);
    CGPathMoveToPoint(m, NULL, 3, 4);
    CGPathAddCurveToPoint(m, NULL, 3, 4, 3, 4, 3, 4);
    CGPathAddCurveToPoint(m, NULL, 13, 4, 23, 4, 33, 4);
    CGPathCloseSubpath(m);
    CGPathAddLineToPoint(m, NULL, 7, 7);
    bool_show("flat.odd.all", CGPathCreateCopyByFlattening(m, 0.5));
}
