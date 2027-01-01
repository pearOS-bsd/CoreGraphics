/* CGPath / CGMutablePath.  BSD-2-Clause.  Elements are stored as a flat list; the apply order is the Apple one
 * (measured by test/slice_test.c: the element dumps are compared with Apple's). */
#include "pcg_obj.h"
#pragma clang fp contract(off) /* measured: Apple's path code does not fuse multiply-add */

#include "pcg_path.h"
static void path_fin(void *o) { struct pcg_path *p = o; free(p->type); free(p->pt); }
static bool path_eq(const void *a, const void *b);
static void path_init(void) { pcg_obj_class(PCG_CLS_PATH, "CGPath", path_fin, path_eq); }

static void put(struct pcg_path *p, int type, const pcg_point *pts, int np) {
    if (p->n == p->cap) { p->cap = p->cap ? p->cap * 2 : 8; p->type = realloc(p->type, (size_t)p->cap); }
    if (p->npt + np > p->ptcap) { p->ptcap = (p->npt + np) * 2; p->pt = realloc(p->pt, sizeof(pcg_point) * (size_t)p->ptcap); }
    p->type[p->n++] = (unsigned char)type;
    for (int i = 0; i < np; i++) p->pt[p->npt++] = pts[i];
}
static pcg_point tx(const pcg_affine *m, pcg_float x, pcg_float y) {
    pcg_point q = {x, y};
    return m ? PCG(CGPointApplyAffineTransform)(q, *m) : q;
}
PCG_EXPORT pcg_path_ref PCG(CGPathCreateMutable)(void) {
    PCG_CALL(); path_init(); return pcg_obj_new(PCG_CLS_PATH, sizeof(struct pcg_path));
}
PCG_EXPORT pcg_path_ref PCG(CGPathCreateMutableCopy)(pcg_path_ref s) {
    PCG_CALL(); if (!s) return 0;
    struct pcg_path *p = PCG(CGPathCreateMutable)();
    for (int i = 0, k = 0; i < s->n; i++) {
        int np = s->type[i] == EL_MOVE || s->type[i] == EL_LINE ? 1 : s->type[i] == EL_QUAD ? 2 : s->type[i] == EL_CURVE ? 3 : 0;
        put(p, s->type[i], s->pt + k, np); k += np;
    }
    p->cur = s->cur; p->start = s->start; p->hascur = s->hascur;
    return p;
}
PCG_EXPORT pcg_path_ref PCG(CGPathCreateCopy)(pcg_path_ref s) { PCG_CALL(); if (!s) return 0; return PCG(CGPathCreateMutableCopy)(s); }
PCG_EXPORT pcg_path_ref PCG(CGPathRetain)(pcg_path_ref p) { PCG_CALL(); return pcg_obj_retain(p); }
PCG_EXPORT void PCG(CGPathRelease)(pcg_path_ref p) { PCG_CALL(); pcg_obj_release(p); }
PCG_EXPORT unsigned long PCG(CGPathGetTypeID)(void) { PCG_CALL(); path_init(); return pcg_obj_typeid(PCG_CLS_PATH); }

PCG_EXPORT void PCG(CGPathMoveToPoint)(pcg_path_ref p, const pcg_affine *m, pcg_float x, pcg_float y) {
    PCG_CALL();
    if (!p->building) p->prim = false;
    pcg_point q = tx(m, x, y);
    if (p->n && p->type[p->n - 1] == EL_MOVE) { p->pt[p->npt - 1] = q; } /* a move after a move replaces it */
    else put(p, EL_MOVE, &q, 1);
    p->cur = p->start = q; p->hascur = true;
}
PCG_EXPORT void PCG(CGPathAddLineToPoint)(pcg_path_ref p, const pcg_affine *m, pcg_float x, pcg_float y) {
    PCG_CALL();
    if (!p->building) p->prim = false;
    pcg_point q = tx(m, x, y);
    if (!p->hascur) return; /* measured: no current point, the call is ignored */
    put(p, EL_LINE, &q, 1); p->cur = q; p->hascur = true;
}
PCG_EXPORT void PCG(CGPathAddQuadCurveToPoint)(pcg_path_ref p, const pcg_affine *m, pcg_float cx, pcg_float cy, pcg_float x, pcg_float y) {
    PCG_CALL();
    if (!p->building) p->prim = false;
    pcg_point q[2] = {tx(m, cx, cy), tx(m, x, y)};
    if (!p->hascur) return;
    put(p, EL_QUAD, q, 2); p->cur = q[1]; p->hascur = true;
}
PCG_EXPORT void PCG(CGPathAddCurveToPoint)(pcg_path_ref p, const pcg_affine *m, pcg_float c1x, pcg_float c1y, pcg_float c2x, pcg_float c2y, pcg_float x, pcg_float y) {
    PCG_CALL();
    if (!p->building) p->prim = false;
    pcg_point q[3] = {tx(m, c1x, c1y), tx(m, c2x, c2y), tx(m, x, y)};
    if (!p->hascur) return;
    put(p, EL_CURVE, q, 3); p->cur = q[2]; p->hascur = true;
}
PCG_EXPORT void PCG(CGPathCloseSubpath)(pcg_path_ref p) {
    PCG_CALL();
    if (!p->building) p->prim = false;
    if (!p->n || p->type[p->n - 1] == EL_CLOSE) return;
    put(p, EL_CLOSE, NULL, 0); p->cur = p->start;
}
static void prim_begin(pcg_path_ref p, const pcg_affine *m, pcg_rect r, bool *lone) {
    *lone = p->n == 0 && (!m || PCG(CGAffineTransformIsIdentity)(*m));
    p->building = true; p->primrect = PCG(CGRectStandardize)(r);
}
static void prim_end(pcg_path_ref p, bool lone) { p->building = false; p->prim = lone; }
PCG_EXPORT void PCG(CGPathAddRect)(pcg_path_ref p, const pcg_affine *m, pcg_rect r) {
    PCG_CALL();
    bool lone; prim_begin(p, m, r, &lone);
    pcg_float x0 = PCG(CGRectGetMinX)(r), y0 = PCG(CGRectGetMinY)(r), x1 = PCG(CGRectGetMaxX)(r), y1 = PCG(CGRectGetMaxY)(r);
    PCG(CGPathMoveToPoint)(p, m, x0, y0);
    PCG(CGPathAddLineToPoint)(p, m, x1, y0);
    PCG(CGPathAddLineToPoint)(p, m, x1, y1);
    PCG(CGPathAddLineToPoint)(p, m, x0, y1);
    PCG(CGPathCloseSubpath)(p);
    prim_end(p, lone);
}
PCG_EXPORT void PCG(CGPathAddLines)(pcg_path_ref p, const pcg_affine *m, const pcg_point *pts, size_t n) {
    PCG_CALL();
    if (!n) return;
    PCG(CGPathMoveToPoint)(p, m, pts[0].x, pts[0].y);
    for (size_t i = 1; i < n; i++) PCG(CGPathAddLineToPoint)(p, m, pts[i].x, pts[i].y);
}
#define KAPPA 0.5522847498 /* Apple's constant, from the measured control points */
PCG_EXPORT void PCG(CGPathAddEllipseInRect)(pcg_path_ref p, const pcg_affine *m, pcg_rect r) {
    PCG_CALL();
    bool lone; prim_begin(p, m, r, &lone);
    r = PCG(CGRectStandardize)(r);
    /* Apple: centre = origin + size/2, edges = centre -/+ radius (measured: the last bits differ otherwise) */
    pcg_float rx = r.size.width * 0.5, ry = r.size.height * 0.5, mx = r.origin.x + rx, my = r.origin.y + ry;
    pcg_float x0 = mx - rx, x1 = mx + rx, y0 = my - ry, y1 = my + ry;
    PCG(CGPathMoveToPoint)(p, m, x1, my);
    PCG(CGPathAddCurveToPoint)(p, m, x1, my + ry * KAPPA, mx + rx * KAPPA, y1, mx, y1);
    PCG(CGPathAddCurveToPoint)(p, m, mx - rx * KAPPA, y1, x0, my + ry * KAPPA, x0, my);
    PCG(CGPathAddCurveToPoint)(p, m, x0, my - ry * KAPPA, mx - rx * KAPPA, y0, mx, y0);
    PCG(CGPathAddCurveToPoint)(p, m, mx + rx * KAPPA, y0, x1, my - ry * KAPPA, x1, my);
    PCG(CGPathCloseSubpath)(p);
    prim_end(p, lone);
}
/* Apple starts at (maxX, midY), goes up the right side and round anticlockwise (measured).  Its corner points carry
 * rounding noise of about 1e-16 (they come from a different construction); ours are exact, so rounded rects agree
 * with Apple's only to that noise. */
PCG_EXPORT void PCG(CGPathAddRoundedRect)(pcg_path_ref p, const pcg_affine *m, pcg_rect r, pcg_float cw, pcg_float ch) {
    PCG_CALL();
    pcg_float x0 = r.origin.x, y0 = r.origin.y, x1 = r.origin.x + r.size.width, y1 = r.origin.y + r.size.height;
    if (r.size.width < 0 || r.size.height < 0) { r = PCG(CGRectStandardize)(r); x0 = r.origin.x; y0 = r.origin.y; x1 = x0 + r.size.width; y1 = y0 + r.size.height; }
    if (cw > r.size.width * 0.5) cw = r.size.width * 0.5;
    if (ch > r.size.height * 0.5) ch = r.size.height * 0.5;
    if (cw <= 0 || ch <= 0) { PCG(CGPathAddRect)(p, m, r); return; }
    pcg_float my = y0 + r.size.height * 0.5, kx = cw * KAPPA, ky = ch * KAPPA;
    PCG(CGPathMoveToPoint)(p, m, x1, my);
    PCG(CGPathAddLineToPoint)(p, m, x1, y1 - ch);
    PCG(CGPathAddCurveToPoint)(p, m, x1, y1 - ch + ky, x1 - cw + kx, y1, x1 - cw, y1);
    PCG(CGPathAddLineToPoint)(p, m, x0 + cw, y1);
    PCG(CGPathAddCurveToPoint)(p, m, x0 + cw - kx, y1, x0, y1 - ch + ky, x0, y1 - ch);
    PCG(CGPathAddLineToPoint)(p, m, x0, y0 + ch);
    PCG(CGPathAddCurveToPoint)(p, m, x0, y0 + ch - ky, x0 + cw - kx, y0, x0 + cw, y0);
    PCG(CGPathAddLineToPoint)(p, m, x1 - cw, y0);
    PCG(CGPathAddCurveToPoint)(p, m, x1 - cw + kx, y0, x1, y0 + ch - ky, x1, y0 + ch);
    PCG(CGPathCloseSubpath)(p);
}
/* Arc: split into pieces of at most 90 degrees, a cubic each with k = 4/3 tan(d/4).  Sweep rules measured:
 * counter-clockwise adds 2 pi when negative, clockwise subtracts 2 pi when positive, a sweep of a full turn or more
 * is kept (two turns give eight curves), a zero sweep adds only the start point.  The last point uses the given end angle. */
PCG_EXPORT void PCG(CGPathAddArc)(pcg_path_ref p, const pcg_affine *m, pcg_float x, pcg_float y, pcg_float r, pcg_float a0, pcg_float a1, bool cw) {
    PCG_CALL();
    pcg_float sweep = a1 - a0, tau = 2 * M_PI;
    /* a clockwise full turn is a circle on an empty path and nothing after an existing point (measured) */
    if (cw) { if (sweep > 0) sweep = (sweep >= tau && !p->hascur) ? -sweep : sweep - tau; }
    else { while (sweep < 0) sweep += tau; }
    pcg_point st = {x + r * cos(a0), y + r * sin(a0)};
    if (p->hascur) PCG(CGPathAddLineToPoint)(p, m, st.x, st.y); else PCG(CGPathMoveToPoint)(p, m, st.x, st.y);
    if (sweep == 0) return;
    /* Pieces of exactly a quarter turn from the start, the remainder last (measured: arcs of 4.28 and 2 radians end their
     * first pieces at start + 90 degrees); a quarter piece uses Apple's constant and an exactly rotated unit vector. */
    int nseg = (int)ceil(fabs(sweep) / (M_PI / 2) - 1e-12);
    if (nseg < 1) nseg = 1;
    pcg_float sgn = sweep < 0 ? -1 : 1, left = fabs(sweep), done = 0;
    pcg_float c0 = cos(a0), s0 = sin(a0);
    for (int i = 0; i < nseg; i++) {
        pcg_float dd = left > M_PI / 2 + 1e-12 ? M_PI / 2 : left, c1, s1, k;
        bool quarter = fabs(dd - M_PI / 2) < 1e-12;
        if (quarter) { k = 0.5522847498 * sgn; if (sgn > 0) { c1 = -s0; s1 = c0; } else { c1 = s0; s1 = -c0; } }
        else { k = 4.0 / 3.0 * tan(sgn * dd / 4); /* exact for untransformed arcs; transformed small arcs differ by about 1e-12 (open) */ pcg_float e = i == nseg - 1 ? a1 : a0 + sgn * (done + dd); c1 = cos(e); s1 = sin(e); }
        PCG(CGPathAddCurveToPoint)(p, m, x + r * (c0 - k * s0), y + r * (s0 + k * c0), x + r * (c1 + k * s1), y + r * (s1 - k * c1), x + r * c1, y + r * s1);
        c0 = c1; s0 = s1; left -= dd; done += dd;
    }
}
PCG_EXPORT void PCG(CGPathAddPath)(pcg_path_ref p, const pcg_affine *m, pcg_path_ref s) {
    PCG_CALL();
    for (int i = 0, k = 0; i < s->n; i++) {
        pcg_point *q = s->pt + k;
        switch (s->type[i]) {
        case EL_MOVE: PCG(CGPathMoveToPoint)(p, m, q[0].x, q[0].y); k += 1; break;
        case EL_LINE: PCG(CGPathAddLineToPoint)(p, m, q[0].x, q[0].y); k += 1; break;
        case EL_QUAD: PCG(CGPathAddQuadCurveToPoint)(p, m, q[0].x, q[0].y, q[1].x, q[1].y); k += 2; break;
        case EL_CURVE: PCG(CGPathAddCurveToPoint)(p, m, q[0].x, q[0].y, q[1].x, q[1].y, q[2].x, q[2].y); k += 3; break;
        default: PCG(CGPathCloseSubpath)(p); break;
        }
    }
}
PCG_EXPORT pcg_path_ref PCG(CGPathCreateWithRect)(pcg_rect r, const pcg_affine *m) {
    PCG_CALL(); pcg_path_ref p = PCG(CGPathCreateMutable)(); PCG(CGPathAddRect)(p, m, r); return p;
}
PCG_EXPORT pcg_path_ref PCG(CGPathCreateWithEllipseInRect)(pcg_rect r, const pcg_affine *m) {
    PCG_CALL(); pcg_path_ref p = PCG(CGPathCreateMutable)(); PCG(CGPathAddEllipseInRect)(p, m, r); return p;
}
PCG_EXPORT pcg_path_ref PCG(CGPathCreateWithRoundedRect)(pcg_rect r, pcg_float cw, pcg_float ch, const pcg_affine *m) {
    PCG_CALL(); pcg_path_ref p = PCG(CGPathCreateMutable)(); PCG(CGPathAddRoundedRect)(p, m, r, cw, ch); return p;
}
PCG_EXPORT bool PCG(CGPathIsEmpty)(pcg_path_ref p) { PCG_CALL(); if (!p) return 1; return p->n == 0; }
PCG_EXPORT pcg_point PCG(CGPathGetCurrentPoint)(pcg_path_ref p) { PCG_CALL(); return p->hascur ? p->cur : (pcg_point){0, 0}; }
PCG_EXPORT pcg_rect PCG(CGPathGetBoundingBox)(pcg_path_ref p) {
    PCG_CALL();
    if (p->prim) return p->primrect;
    if (!p->npt) return PCG(CGRectNull);
    pcg_float x0 = INFINITY, y0 = INFINITY, x1 = -INFINITY, y1 = -INFINITY;
    for (int i = 0; i < p->npt; i++) {
        if (p->pt[i].x < x0) x0 = p->pt[i].x;
        if (p->pt[i].x > x1) x1 = p->pt[i].x;
        if (p->pt[i].y < y0) y0 = p->pt[i].y;
        if (p->pt[i].y > y1) y1 = p->pt[i].y;
    }
    return (pcg_rect){{x0, y0}, {x1 - x0, y1 - y0}};
}
static void extent(pcg_float p0, pcg_float p1, pcg_float p2, pcg_float p3, pcg_float *lo, pcg_float *hi) {
    /* cubic extrema: derivative A t^2 + B t + C in the power basis.  Measured against Apple (low bits of the bounding boxes,
     * 6 curves): roots by the numerically stable quadratic formula (q / A and C / q), value by Horner's rule. */
    pcg_float a = -p0 + 3 * p1 - 3 * p2 + p3, b = 3 * (p0 - 2 * p1 + p2), c = 3 * (p1 - p0);
    pcg_float A = 3 * a, B = 2 * b, C = c;
    pcg_float ts[2]; int nt = 0;
    if (fabs(A) < 1e-12) { if (B != 0) ts[nt++] = -C / B; }
    else {
        pcg_float d = B * B - 4 * A * C;
        if (d >= 0) {
            pcg_float sq = sqrt(d), q = -0.5 * (B + (B < 0 ? -sq : sq));
            ts[nt++] = q / A;
            if (q != 0) ts[nt++] = C / q;
        }
    }
    for (int i = 0; i < nt; i++) {
        pcg_float t = ts[i];
        if (t <= 0 || t >= 1) continue;
        pcg_float v = ((a * t + b) * t + c) * t + p0;
        if (v < *lo) *lo = v;
        if (v > *hi) *hi = v;
    }
}
PCG_EXPORT pcg_rect PCG(CGPathGetPathBoundingBox)(pcg_path_ref p) {
    PCG_CALL();
    if (p->prim) return p->primrect;
    if (!p->npt) return PCG(CGRectNull);
    pcg_float x0 = INFINITY, y0 = INFINITY, x1 = -INFINITY, y1 = -INFINITY;
    pcg_point cur = {0, 0};
    #define ADD(q) do { if ((q).x < x0) x0 = (q).x; if ((q).x > x1) x1 = (q).x; if ((q).y < y0) y0 = (q).y; if ((q).y > y1) y1 = (q).y; } while (0)
    for (int i = 0, k = 0; i < p->n; i++) {
        pcg_point *q = p->pt + k;
        switch (p->type[i]) {
        case EL_MOVE: ADD(q[0]); cur = q[0]; k += 1; break;
        case EL_LINE: ADD(q[0]); cur = q[0]; k += 1; break;
        case EL_QUAD: {
            pcg_point c1 = {cur.x + 2.0 / 3 * (q[0].x - cur.x), cur.y + 2.0 / 3 * (q[0].y - cur.y)};
            pcg_point c2 = {q[1].x + 2.0 / 3 * (q[0].x - q[1].x), q[1].y + 2.0 / 3 * (q[0].y - q[1].y)};
            ADD(q[1]); extent(cur.x, c1.x, c2.x, q[1].x, &x0, &x1); extent(cur.y, c1.y, c2.y, q[1].y, &y0, &y1);
            cur = q[1]; k += 2; break; }
        case EL_CURVE:
            ADD(q[2]); extent(cur.x, q[0].x, q[1].x, q[2].x, &x0, &x1); extent(cur.y, q[0].y, q[1].y, q[2].y, &y0, &y1);
            cur = q[2]; k += 3; break;
        default: break;
        }
    }
    return (pcg_rect){{x0, y0}, {x1 - x0, y1 - y0}};
}
PCG_EXPORT void PCG(CGPathApply)(pcg_path_ref p, void *info, pcg_path_applier fn) {
    PCG_CALL();
    for (int i = 0, k = 0; i < p->n; i++) {
        pcg_path_element e = {p->type[i], p->pt + k};
        int np = p->type[i] == EL_MOVE || p->type[i] == EL_LINE ? 1 : p->type[i] == EL_QUAD ? 2 : p->type[i] == EL_CURVE ? 3 : 0;
        fn(info, &e); k += np;
    }
}
static bool path_eq(const void *a, const void *b) {
    const struct pcg_path *x = a, *y = b;
    if (x->n != y->n || x->npt != y->npt) return false;
    if (memcmp(x->type, y->type, (size_t)x->n)) return false;
    for (int i = 0; i < x->npt; i++) if (x->pt[i].x != y->pt[i].x || x->pt[i].y != y->pt[i].y) return false;
    return true;
}
PCG_EXPORT bool PCG(CGPathEqualToPath)(pcg_path_ref a, pcg_path_ref b) { PCG_CALL(); return path_eq(a, b); }

/* ---- round 5: arcs to a point, relative arcs, many rects, transforming copies, rect test, point containment ---- */
PCG_EXPORT void PCG(CGPathAddRects)(pcg_path_ref p, const pcg_affine *m, const pcg_rect *rs, size_t n) {
    PCG_CALL();
    for (size_t i = 0; i < n; i++) PCG(CGPathAddRect)(p, m, rs[i]);
}
PCG_EXPORT void PCG(CGPathAddRelativeArc)(pcg_path_ref p, const pcg_affine *m, pcg_float x, pcg_float y, pcg_float r, pcg_float start, pcg_float delta) {
    PCG_CALL();
    /* Apple: a clockwise-negative delta; the arc from start to start + delta, counter-clockwise for a positive delta */
    PCG(CGPathAddArc)(p, m, x, y, r, start, start + delta, delta < 0);
}
PCG_EXPORT void PCG(CGPathAddArcToPoint)(pcg_path_ref p, const pcg_affine *m, pcg_float x1, pcg_float y1, pcg_float x2, pcg_float y2, pcg_float radius) {
    PCG_CALL();
    if (!p->hascur) { PCG(CGPathMoveToPoint)(p, m, x1, y1); return; }
    /* the current point is kept in device space; the corner is given in user space under m */
    pcg_point c0 = p->cur;
    if (m) c0 = PCG(CGPointApplyAffineTransform)(c0, PCG(CGAffineTransformInvert)(*m));
    pcg_float ax = c0.x - x1, ay = c0.y - y1, bx = x2 - x1, by = y2 - y1;
    pcg_float la = hypot(ax, ay), lb = hypot(bx, by);
    pcg_float cross = ax * by - ay * bx, dot = ax * bx + ay * by;
    if (radius == 0 && la != 0 && lb != 0 && cross != 0) { /* Apple: a zero radius still adds the degenerate curve */
        PCG(CGPathAddLineToPoint)(p, m, x1, y1); PCG(CGPathAddCurveToPoint)(p, m, x1, y1, x1, y1, x1, y1); return; }
    if (la == 0 || lb == 0 || cross == 0) { PCG(CGPathAddLineToPoint)(p, m, x1, y1); return; }
    pcg_float ang = atan2(fabs(cross), dot);          /* angle at the corner between the two edges */
    pcg_float cs_ = dot / (la * lb), d = radius * sqrt((1 + cs_) / (1 - cs_)); /* = r / tan(ang/2), exact for right angles */
           /* corner to the tangent points */
    pcg_point t1 = {x1 + ax / la * d, y1 + ay / la * d}, t2 = {x1 + bx / lb * d, y1 + by / lb * d};
    /* bisector direction -> centre */
    pcg_float ux = ax / la + bx / lb, uy = ay / la + by / lb, lu = hypot(ux, uy);
    pcg_float h = radius / sin(ang / 2);   /* a negative radius mirrors the arc (Apple, a2p5) */
    pcg_point cc = {x1 + ux / lu * h, y1 + uy / lu * h};
    pcg_float a0 = atan2(t1.y - cc.y, t1.x - cc.x), a1 = atan2(t2.y - cc.y, t2.x - cc.x);
    PCG(CGPathAddLineToPoint)(p, m, t1.x, t1.y);
    /* turn left (cross > 0 in user space): the arc is counter-clockwise (positive sweep) */
    pcg_float sweep = a1 - a0;
    while (sweep > M_PI) sweep -= 2 * M_PI;
    while (sweep < -M_PI) sweep += 2 * M_PI;
    int nseg = (int)ceil(fabs(sweep) / (M_PI / 2) - 1e-12); if (nseg < 1) nseg = 1;
    pcg_float dd = sweep / nseg, k = 4.0 / 3.0 * tan(dd / 4), r = fabs(radius);
    for (int i = 0; i < nseg; i++) {
        pcg_float s0 = a0 + i * dd, s1 = a0 + (i + 1) * dd;
        pcg_point e = i == nseg - 1 ? t2 : (pcg_point){cc.x + r * cos(s1), cc.y + r * sin(s1)};
        PCG(CGPathAddCurveToPoint)(p, m, cc.x + r * (cos(s0) - k * sin(s0)), cc.y + r * (sin(s0) + k * cos(s0)),
                                   cc.x + r * (cos(s1) + k * sin(s1)), cc.y + r * (sin(s1) - k * cos(s1)), e.x, e.y);
    }
}
PCG_EXPORT pcg_path_ref PCG(CGPathCreateCopyByTransformingPath)(pcg_path_ref s, const pcg_affine *m) {
    PCG_CALL();
    struct pcg_path *p = PCG(CGPathCreateMutable)();
    for (int i = 0, k = 0; i < s->n; i++) {
        int np = s->type[i] == EL_MOVE || s->type[i] == EL_LINE ? 1 : s->type[i] == EL_QUAD ? 2 : s->type[i] == EL_CURVE ? 3 : 0;
        pcg_point q[3];
        for (int j = 0; j < np; j++) q[j] = m ? PCG(CGPointApplyAffineTransform)(s->pt[k + j], *m) : s->pt[k + j];
        put(p, s->type[i], q, np); k += np;
    }
    p->hascur = s->hascur; p->start = m ? PCG(CGPointApplyAffineTransform)(s->start, *m) : s->start;
    p->cur = m ? PCG(CGPointApplyAffineTransform)(s->cur, *m) : s->cur;
    return p;
}
PCG_EXPORT pcg_path_ref PCG(CGPathCreateMutableCopyByTransformingPath)(pcg_path_ref s, const pcg_affine *m) { PCG_CALL(); return PCG(CGPathCreateCopyByTransformingPath)(s, m); }

/* flatten to polygons (curves in 32 steps) and count crossings of the ray to +x */
static int wind_seg(pcg_point a, pcg_point b, pcg_point q) {
    if (a.y <= q.y) { if (b.y > q.y && (b.x - a.x) * (q.y - a.y) - (q.x - a.x) * (b.y - a.y) > 0) return 1; }
    else if (b.y <= q.y && (b.x - a.x) * (q.y - a.y) - (q.x - a.x) * (b.y - a.y) < 0) return -1;
    return 0;
}
/* measured: a point on the outline is inside, whatever the fill rule */
static bool on_seg(pcg_point a, pcg_point b, pcg_point q) {
    double dx = b.x - a.x, dy = b.y - a.y, len = dx * dx + dy * dy;
    double t = len > 0 ? ((q.x - a.x) * dx + (q.y - a.y) * dy) / len : 0;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    double ex = a.x + t * dx - q.x, ey = a.y + t * dy - q.y;
    return ex * ex + ey * ey < 1e-18;
}
PCG_EXPORT bool PCG(CGPathContainsPoint)(pcg_path_ref p, const pcg_affine *m, pcg_point pt, bool eo) {
    PCG_CALL();
    if (m) pt = PCG(CGPointApplyAffineTransform)(pt, PCG(CGAffineTransformInvert)(*m));
    int w = 0, crossings = 0; pcg_point cur = {0, 0}, st = {0, 0}; bool open = false, on = false;
#define SEG(A, B) do { int s_ = wind_seg((A), (B), pt); w += s_; crossings += s_ != 0; on |= on_seg((A), (B), pt); } while (0)
    for (int i = 0, k = 0; i < p->n; i++) {
        switch (p->type[i]) {
        case EL_MOVE: if (open) SEG(cur, st); cur = st = p->pt[k++]; open = true; break;
        case EL_LINE: SEG(cur, p->pt[k]); cur = p->pt[k++]; break;
        case EL_QUAD: { pcg_point c = p->pt[k], e = p->pt[k + 1], a = cur;
            for (int j = 1; j <= 32; j++) { double t = j / 32.0, u = 1 - t; pcg_point q = {u * u * cur.x + 2 * u * t * c.x + t * t * e.x, u * u * cur.y + 2 * u * t * c.y + t * t * e.y}; SEG(a, q); a = q; }
            cur = e; k += 2; break; }
        case EL_CURVE: { pcg_point c1 = p->pt[k], c2 = p->pt[k + 1], e = p->pt[k + 2], a = cur;
            for (int j = 1; j <= 32; j++) { double t = j / 32.0, u = 1 - t;
                pcg_point q = {u * u * u * cur.x + 3 * u * u * t * c1.x + 3 * u * t * t * c2.x + t * t * t * e.x, u * u * u * cur.y + 3 * u * u * t * c1.y + 3 * u * t * t * c2.y + t * t * t * e.y}; SEG(a, q); a = q; }
            cur = e; k += 3; break; }
        default: SEG(cur, st); cur = st; break;
        }
    }
    if (open && !(p->n && p->type[p->n - 1] == EL_CLOSE)) SEG(cur, st);
#undef SEG
    return on || (eo ? (crossings & 1) != 0 : w != 0);
}
PCG_EXPORT bool PCG(CGPathIsRect)(pcg_path_ref p, pcg_rect *rect) {
    PCG_CALL();
    /* a move, three or four lines (the last may return to the start) and optionally a close, axis aligned */
    int n = p->n; if (!n || p->type[n - 1] != EL_CLOSE) return false; /* Apple: an open outline is never a rect (compared, run 49885357780) */
    n--;
    if (n < 4 || n > 5 || p->type[0] != EL_MOVE) return false;
    for (int i = 1; i < n; i++) if (p->type[i] != EL_LINE) return false;
    pcg_point *q = p->pt;
    if (n == 5 && !(q[4].x == q[0].x && q[4].y == q[0].y)) return false;
    bool a = q[0].y == q[1].y && q[1].x == q[2].x && q[2].y == q[3].y && q[3].x == q[0].x;
    bool b = q[0].x == q[1].x && q[1].y == q[2].y && q[2].x == q[3].x && q[3].y == q[0].y;
    if (!a && !b) return false;
    if (rect) {
        pcg_float x0 = fmin(fmin(q[0].x, q[1].x), fmin(q[2].x, q[3].x)), x1 = fmax(fmax(q[0].x, q[1].x), fmax(q[2].x, q[3].x));
        pcg_float y0 = fmin(fmin(q[0].y, q[1].y), fmin(q[2].y, q[3].y)), y1 = fmax(fmax(q[0].y, q[1].y), fmax(q[2].y, q[3].y));
        *rect = (pcg_rect){{x0, y0}, {x1 - x0, y1 - y0}};
    }
    return true;
}
