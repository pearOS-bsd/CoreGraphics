/* CGRegion and CGSRegion, calls without a public header.  Included by slice_test.c.  BSD-2-Clause. */
#ifdef PCG_APPLE_TEST
typedef void *th_region;
#else
typedef pcg_region_ref th_region;
#endif
#ifdef PCG_APPLE_TEST
th_region CGRegionCreateWithRect(CGRect), CGRegionCreateEmptyRegion(void), CGRegionCreateWithRects(const CGRect *, size_t);
th_region CGRegionCreateUnionWithRegion(th_region, th_region), CGRegionCreateIntersectionWithRegion(th_region, th_region);
th_region CGRegionCreateDifferenceWithRegion(th_region, th_region), CGRegionCreateXORWithRegion(th_region, th_region);
th_region CGRegionCreateWithOffset(th_region, CGFloat, CGFloat);
void CGRegionRelease(th_region);
CGRect CGRegionGetBoundingBox(th_region);
bool CGRegionIsEmpty(th_region), CGRegionIsRect(th_region, CGRect *), CGRegionEqualToRegion(th_region, th_region);
bool CGRegionContainsPoint(th_region, CGPoint), CGRegionContainsRect(th_region, CGRect), CGRegionContainsRegion(th_region, th_region);
bool CGRegionIntersectsRect(th_region, CGRect), CGRegionIntersectsRegion(th_region, th_region);
int CGSGetRegionData(th_region, const void **, int *), CGSNewRegionWithData(const void *, unsigned, th_region *);
int CGSNewRegionWithRect(const CGRect *, th_region *), CGSUnionRegion(th_region, th_region, th_region *), CGSDiffRegion(th_region, th_region, th_region *);
int CGSUnionRegionWithRect(th_region, const CGRect *, th_region *), CGSIntersectRegionWithRect(th_region, const CGRect *, th_region *);
int CGSOffsetRegion(th_region, float, float, th_region *), CGSGetRegionBounds(th_region, CGRect *);
bool CGSPointInRegion(th_region, const CGPoint *), CGSRectInRegion(th_region, const CGRect *);
void *CGSRegionEnumerator(th_region);
CGRect *CGSNextRect(void *);
void CGSReleaseRegionEnumerator(void *);
#endif
#ifdef PCG_APPLE_TEST
typedef struct { const int32_t *band, *next; int left; } pcg_region_fwd;
pcg_region_fwd CGRegionForwardEnumeratorMake(th_region);
bool CGRegionForwardEnumeratorGetNextBounds(pcg_region_fwd *, int *, int *, int *, int *);
#endif
static void region_walk(const char *tag, th_region r) {
    pcg_region_fwd e = CGRegionForwardEnumeratorMake(r);
    int v[4] = {7, 7, 7, 7};
    printf("region.walk%s", tag);
    for (int n = 0; n < 64 && CGRegionForwardEnumeratorGetNextBounds(&e, &v[0], &v[1], &v[2], &v[3]); n++) printf(" %d,%d,%d,%d", v[0], v[1], v[2], v[3]);
    printf(" | %d %d\n", CGRegionForwardEnumeratorGetNextBounds(&e, &v[0], &v[1], &v[2], &v[3]), v[0]);
}
static void region_dump(const char *tag, th_region r) {
    if (!r) { printf("region.%s NULL\n", tag); return; }
    const void *data = 0;
    int len = 0, err = CGSGetRegionData(r, &data, &len);
    CGRect b = CGRegionGetBoundingBox(r), one = {{7, 7}, {7, 7}};
    int rect = CGRegionIsRect(r, &one);
    printf("region.%s %g %g %g %g %d%d %d:", tag, b.origin.x, b.origin.y, b.size.width, b.size.height, CGRegionIsEmpty(r), rect, err);
    printf(" (%g %g %g %g)", one.origin.x, one.origin.y, one.size.width, one.size.height);
    for (int i = 0; i < len / 4; i++) printf(" %d", ((const int *)data)[i]);
    printf("\n");
}
static CGRect region_box(unsigned *seed) {
    double v[4];
    for (int i = 0; i < 4; i++) { *seed = *seed * 1103515245u + 12345u; v[i] = (int)((*seed >> 16) % 40) / (i == 0 ? 2.0 : 1.0) - (i > 1 ? 4 : 8); }
    return (CGRect){{v[0], v[1]}, {v[2], v[3]}};
}
static void region(void) {
    static const double v[][4] = {{1,2,3,4},{0,0,0,0},{0.5,0.5,1,1},{0.25,0.75,2.5,2.25},{-1.5,-2.5,3,4},{1.4,1.6,0.2,0.2},{10,10,-5,-6},{1,1,0,5},
        {1.0001,1,2,2},{0,0,1e9,1e9},{0,0,0.4,0.4},{0.6,0.6,0.4,0.4},{2.5,3.5,1,1},{-0.5,-0.5,1,1},{0,0,0.007,5},{0,0,0.008,5},{0.999,0,0.01,1},
        {1.004,1,0.996,1},{0,0,3e9,2},{2147483000,0,100,2}};
    char tag[64];
    for (int i = 0; i < (int)(sizeof v / sizeof *v); i++) {
        snprintf(tag, sizeof tag, "rect%d", i);
        th_region r = CGRegionCreateWithRect(CGRectMake(v[i][0], v[i][1], v[i][2], v[i][3]));
        region_dump(tag, r);
        CGRegionRelease(r);
    }
    region_dump("null", CGRegionCreateWithRect(CGRectNull));
    static const double away[][2] = {{3,5},{-1,-2},{0,0},{1.5,-0.5},{7,0},{0,7}};
    for (int i = 0; i < 6; i++) {
        snprintf(tag, sizeof tag, "emptyoff%d", i);
        region_dump(tag, CGRegionCreateWithOffset(CGRegionCreateEmptyRegion(), away[i][0], away[i][1]));
    }
    region_dump("empty", CGRegionCreateEmptyRegion());
    unsigned seed = 7;
    for (int i = 0; i < 300; i++) {
        CGRect p = region_box(&seed), q = region_box(&seed), s = region_box(&seed), t = region_box(&seed);
        th_region a = CGRegionCreateWithRect(p), b = CGRegionCreateWithRect(q), c = CGRegionCreateWithRect(s);
        th_region ab = i % 2 ? CGRegionCreateUnionWithRegion(a, b) : CGRegionCreateDifferenceWithRegion(a, b);
        th_region out[5] = { CGRegionCreateUnionWithRegion(ab, c), CGRegionCreateIntersectionWithRegion(ab, c),
            CGRegionCreateDifferenceWithRegion(ab, c), CGRegionCreateXORWithRegion(ab, c), CGRegionCreateWithOffset(ab, t.origin.x / 3, t.origin.y / 3) };
        for (int k = 0; k < 5; k++) { snprintf(tag, sizeof tag, "op%d.%d", i, k); region_dump(tag, out[k]); }
        CGPoint pt = t.origin;
        printf("region.has%d %d %d %d %d %d %d %d\n", i, CGRegionContainsPoint(out[0], pt), CGRegionContainsRect(out[0], t), CGRegionContainsRegion(out[0], a),
               CGRegionIntersectsRect(out[0], t), CGRegionIntersectsRegion(ab, c), CGRegionEqualToRegion(a, b), CGSRectInRegion(out[0], &t) + 2 * CGSPointInRegion(out[0], &pt));
        void *it = CGSRegionEnumerator(out[3]);
        CGRect *x;
        printf("region.enum%d", i);
        while ((x = CGSNextRect(it))) printf(" %g,%g,%g,%g", x->origin.x, x->origin.y, x->size.width, x->size.height);
        printf("\n");
        CGSReleaseRegionEnumerator(it);
        for (int k = 0; k < 5; k++) { snprintf(tag, sizeof tag, "%d.%d", i, k); region_walk(tag, out[k]); }
        for (int k = 0; k < 5; k++) CGRegionRelease(out[k]);
        CGRegionRelease(ab); CGRegionRelease(a); CGRegionRelease(b); CGRegionRelease(c);
    }
    th_region a = CGRegionCreateWithRect(CGRectMake(0, 0, 10, 10)), o;
    const void *data = 0;
    int len = 0, e;
    CGSGetRegionData(a, &data, &len);
    o = 0; e = CGSNewRegionWithData(data, (unsigned)len, &o); printf("region.data %d\n", e); region_dump("data", o);
    o = 0; e = CGSUnionRegion(a, 0, &o); printf("region.e1 %d\n", e); region_dump("u0", o);
    o = 0; e = CGSUnionRegion(0, a, &o); printf("region.e2 %d\n", e); region_dump("u1", o);
    o = 0; e = CGSDiffRegion(a, 0, &o); printf("region.e3 %d\n", e); region_dump("d0", o);
    CGRect half = CGRectMake(5, 5, 10, 10);
    o = 0; e = CGSUnionRegionWithRect(a, &half, &o); printf("region.e4 %d\n", e); region_dump("ur", o);
    o = 0; e = CGSIntersectRegionWithRect(a, &half, &o); printf("region.e5 %d\n", e); region_dump("ir", o);
    o = 0; e = CGSOffsetRegion(a, 2.5f, -2.5f, &o); printf("region.e6 %d\n", e); region_dump("or", o);
    o = 0; e = CGSNewRegionWithRect(&half, &o); printf("region.e7 %d\n", e); region_dump("nr", o);
    CGRect got = {{9, 9}, {9, 9}};
    e = CGSGetRegionBounds(a, &got); printf("region.e8 %d %g %g %g %g %d\n", e, got.origin.x, got.origin.y, got.size.width, got.size.height, CGSGetRegionBounds(0, &got));
    CGRect three[3] = {{{0,0},{4,4}},{{8,8},{4,4}},{{2,2},{4,4}}};
    region_dump("rects", CGRegionCreateWithRects(three, 3));
    region_dump("rects0", CGRegionCreateWithRects(three, 0));
    region_walk("null", 0);
    region_walk("empty", CGRegionCreateEmptyRegion());
    region_walk("rects", CGRegionCreateWithRects(three, 3));
    CGRect apart[4] = {{{0,0},{2,2}},{{4,0},{2,2}},{{0,6},{2,2}},{{3,6},{1,3}}};
    region_walk("apart", CGRegionCreateWithRects(apart, 4));
}
