/* CGPath / CGMutablePath.  BSD-2-Clause.  Elements are stored as a flat list; the apply order is the Apple one
 * (measured by test/slice_test.c: the element dumps are compared with Apple's). */
#include "pcg_obj.h"
#pragma clang fp contract(off) /* measured: Apple's path code does not fuse multiply-add */

enum { EL_MOVE = 0, EL_LINE = 1, EL_QUAD = 2, EL_CURVE = 3, EL_CLOSE = 4 };
struct pcg_path {
    PCG_OBJ_HEAD
    int n, cap;
    unsigned char *type;
    pcg_point *pt;       /* points, in element order */
    int npt, ptcap;
    pcg_point cur, start;
    bool hascur;
    bool prim, building; pcg_rect primrect; /* a lone rect or ellipse: Apple reports the rect itself as bounding box */
};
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
    PCG_CALL();
    struct pcg_path *p = PCG(CGPathCreateMutable)();
    for (int i = 0, k = 0; i < s->n; i++) {
        int np = s->type[i] == EL_MOVE || s->type[i] == EL_LINE ? 1 : s->type[i] == EL_QUAD ? 2 : s->type[i] == EL_CURVE ? 3 : 0;
        put(p, s->type[i], s->pt + k, np); k += np;
    }
    p->cur = s->cur; p->start = s->start; p->hascur = s->hascur;
    return p;
}
PCG_EXPORT pcg_path_ref PCG(CGPathCreateCopy)(pcg_path_ref s) { PCG_CALL(); return PCG(CGPathCreateMutableCopy)(s); }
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
    int nseg = (int)ceil(fabs(sweep) / (M_PI / 2) - 1e-12);
    if (nseg < 1) nseg = 1;
    pcg_float d = sweep / nseg, k = 4.0 / 3.0 * tan(d / 4);
    bool quarter = fabs(fabs(d) - M_PI / 2) < 1e-12; /* quarter turns: rotate the unit vector exactly, no trig noise */
    if (quarter) k = 0.5522847498 * (d < 0 ? -1 : 1); /* Apple's constant for a quarter turn */
    pcg_float c0 = cos(a0), s0 = sin(a0);
    for (int i = 0; i < nseg; i++) {
        pcg_float c1, s1;
        if (quarter) { if (d > 0) { c1 = -s0; s1 = c0; } else { c1 = s0; s1 = -c0; } }
        else { pcg_float e = i == nseg - 1 ? a1 : a0 + (i + 1) * d; c1 = cos(e); s1 = sin(e); }
        PCG(CGPathAddCurveToPoint)(p, m, x + r * (c0 - k * s0), y + r * (s0 + k * c0), x + r * (c1 + k * s1), y + r * (s1 - k * c1), x + r * c1, y + r * s1);
        c0 = c1; s0 = s1;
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
PCG_EXPORT bool PCG(CGPathIsEmpty)(pcg_path_ref p) { PCG_CALL(); return p->n == 0; }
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
    /* cubic extrema: derivative a t^2 + b t + c */
    pcg_float a = -p0 + 3 * p1 - 3 * p2 + p3, b = 2 * (p0 - 2 * p1 + p2), c = p1 - p0;
    pcg_float ts[2]; int nt = 0;
    if (fabs(a) < 1e-12) { if (b != 0) ts[nt++] = -c / b; }
    else { pcg_float d = b * b - 4 * a * c; if (d >= 0) { pcg_float sq = sqrt(d); ts[nt++] = (-b + sq) / (2 * a); ts[nt++] = (-b - sq) / (2 * a); } }
    for (int i = 0; i < nt; i++) {
        pcg_float t = ts[i];
        if (t <= 0 || t >= 1) continue;
        pcg_float u = 1 - t, v = u * u * u * p0 + 3 * u * u * t * p1 + 3 * u * t * t * p2 + t * t * t * p3;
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
