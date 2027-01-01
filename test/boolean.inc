/* CGPath boolean operations and normalizing: every element of every result.  Included by slice_test.c.  BSD-2-Clause. */
typedef struct { const char *name; int n; } booldump;
static void bool_element(void *info, const CGPathElement *e) {
    booldump *d = info;
    static const int np[] = {1, 1, 2, 3, 0};
    printf("%s.%d %c", d->name, d->n++, "MLQCZ"[e->type]);
    for (int i = 0; i < np[e->type]; i++) printf(" %a %a", (double)e->points[i].x, (double)e->points[i].y);
    printf("\n");
}
static void bool_show(const char *name, CGPathRef p) {
    booldump d = {name, 0};
    if (p) CGPathApply(p, &d, bool_element);
    printf("%s.count %d\n", name, p ? d.n : -1);
    CGPathRelease(p);
}
static void bool_pair(const char *name, CGPathRef a, CGPathRef b) {
    char t[96];
    for (int eo = 0; eo < 2; eo++) {
        snprintf(t, sizeof t, "bool.%s.%d.union", name, eo); bool_show(t, CGPathCreateCopyByUnioningPath(a, b, eo));
        snprintf(t, sizeof t, "bool.%s.%d.inter", name, eo); bool_show(t, CGPathCreateCopyByIntersectingPath(a, b, eo));
        snprintf(t, sizeof t, "bool.%s.%d.sub", name, eo); bool_show(t, CGPathCreateCopyBySubtractingPath(a, b, eo));
        snprintf(t, sizeof t, "bool.%s.%d.xor", name, eo); bool_show(t, CGPathCreateCopyBySymmetricDifferenceOfPath(a, b, eo));
        snprintf(t, sizeof t, "bool.%s.%d.norm", name, eo); bool_show(t, CGPathCreateCopyByNormalizing(a, eo));
        printf("bool.%s.%d.hit %d\n", name, eo, CGPathIntersectsPath(a, b, eo));
    }
}
static unsigned bool_seed = 7;
static double bool_rand(double range) {
    bool_seed = bool_seed * 1103515245u + 12345u;
    return (double)((bool_seed >> 8) % 100000u) / 100000.0 * range;
}
static CGMutablePathRef bool_poly(int n, const double *xy) {
    CGMutablePathRef p = CGPathCreateMutable();
    CGPathMoveToPoint(p, NULL, xy[0], xy[1]);
    for (int i = 1; i < n; i++) CGPathAddLineToPoint(p, NULL, xy[2 * i], xy[2 * i + 1]);
    CGPathCloseSubpath(p);
    return p;
}
static CGMutablePathRef bool_random(int kind, int n) {
    CGMutablePathRef p = CGPathCreateMutable();
    double x = bool_rand(100), y = bool_rand(100);
    CGPathMoveToPoint(p, NULL, x, y);
    for (int i = 0; i < n; i++) {
        int k = kind == 3 ? (int)bool_rand(3) : kind;
        double v[6];
        for (int j = 0; j < 6; j++) v[j] = bool_rand(100);
        if (k == 0) CGPathAddLineToPoint(p, NULL, v[0], v[1]);
        else if (k == 1) CGPathAddQuadCurveToPoint(p, NULL, v[0], v[1], v[2], v[3]);
        else CGPathAddCurveToPoint(p, NULL, v[0], v[1], v[2], v[3], v[4], v[5]);
    }
    CGPathCloseSubpath(p);
    return p;
}
static void boolean(void) {
    CGPathRef r = CGPathCreateWithRect(CGRectMake(0, 0, 10, 10), NULL);
    bool_pair("rects", r, CGPathCreateWithRect(CGRectMake(5, 5, 10, 10), NULL));
    bool_pair("inside", r, CGPathCreateWithRect(CGRectMake(2, 2, 5, 5), NULL));
    bool_pair("apart", r, CGPathCreateWithRect(CGRectMake(20, 0, 5, 5), NULL));
    bool_pair("edge", r, CGPathCreateWithRect(CGRectMake(10, 0, 5, 10), NULL));
    bool_pair("corner", r, CGPathCreateWithRect(CGRectMake(10, 10, 5, 5), NULL));
    bool_pair("same", r, CGPathCreateWithRect(CGRectMake(0, 0, 10, 10), NULL));
    bool_pair("empty", r, CGPathCreateMutable());
    bool_pair("cross", r, CGPathCreateWithRect(CGRectMake(-3, 3, 16, 4), NULL));
    static const double star[] = {50, 0, 79, 90, 2, 35, 98, 35, 21, 90}, tri[] = {0, 0, 100, 10, 30, 95}, col[] = {0, 0, 5, 0, 10, 0, 10, 10, 5, 10, 0, 10};
    static const double bow[] = {0, 0, 60, 60, 60, 0, 0, 60};
    bool_pair("star", bool_poly(5, star), bool_poly(3, tri));
    bool_pair("bow", bool_poly(4, bow), bool_poly(3, tri));
    bool_pair("collinear", bool_poly(6, col), r);
    CGPathRef e = CGPathCreateWithEllipseInRect(CGRectMake(0, 0, 10, 10), NULL);
    bool_pair("ellipses", e, CGPathCreateWithEllipseInRect(CGRectMake(5, 0, 10, 10), NULL));
    bool_pair("ellrect", e, CGPathCreateWithRect(CGRectMake(5, 5, 10, 10), NULL));
    bool_pair("ellinner", e, CGPathCreateWithEllipseInRect(CGRectMake(2, 2, 5, 5), NULL));
    bool_pair("round", CGPathCreateWithRoundedRect(CGRectMake(0, 0, 100, 60), 12, 12, NULL), CGPathCreateWithEllipseInRect(CGRectMake(60, 20, 80, 70), NULL));
    CGMutablePathRef two = CGPathCreateMutable();
    CGPathAddRect(two, NULL, CGRectMake(0, 0, 10, 10));
    CGPathAddRect(two, NULL, CGRectMake(5, 5, 10, 10));
    bool_pair("two", two, CGPathCreateWithRect(CGRectMake(3, -2, 4, 20), NULL));
    CGMutablePathRef open = CGPathCreateMutable();
    CGPathMoveToPoint(open, NULL, 0, 0); CGPathAddLineToPoint(open, NULL, 40, 0); CGPathAddCurveToPoint(open, NULL, 50, 30, 20, 50, 0, 40);
    bool_pair("open", open, CGPathCreateWithRect(CGRectMake(10, 10, 60, 10), NULL));
    for (int i = 0; i < 12; i++) {
        char name[32];
        int kind = i % 4, n = 3 + i / 4;
        CGPathRef a = bool_random(kind, n), b = bool_random(kind, n);
        snprintf(name, sizeof name, "random%d", i);
        bool_pair(name, a, b);
    }
}
