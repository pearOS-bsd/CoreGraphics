/* CGPath boolean operations: union, intersection, difference, symmetric difference, normalizing.  BSD-2-Clause.
 * macOS 26.7.2 does these with ClipperLib on a grid of integers and rebuilds the curves afterwards from metadata
 * carried by the points.  The steps here are the ones read from its CoreGraphics (CGPathRandomAccess,
 * CGPathRandomAccessSubpath, CGPathOutputFiltering, clipper_transform_for_bounds), floating point order included. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "pcg_obj.h"
#include "pcg_path.h"
#include "clipper/pcg_clip.h"
#ifdef __aarch64__
#pragma clang fp contract(on) /* Apple's arm64 build fuses multiply-add within an expression */
#else
#pragma clang fp contract(off)
#endif

typedef struct { size_t idx; bool curve; } elem;        /* idx: the element's first point */
typedef struct { elem *el; size_t n, cap; pcg_point *pt; size_t npt, ptcap; bool closed; } subpath;
typedef struct { subpath *s; size_t n, cap; } shape;
typedef struct { pcg_affine m; shape *sh; bool begun, open; } builder; /* open: a line, its subpaths stay as they are */

#define PUSH(vec, count, cap, value) do { if ((count) == (cap)) { (cap) = (cap) ? (cap) * 2 : 8; (vec) = realloc((vec), (cap) * sizeof *(vec)); } (vec)[(count)++] = (value); } while (0)

/* a point on the integer grid, truncated towards zero */
static void grid(const pcg_affine *m, pcg_point p, long long *x, long long *y) {
    *x = (long long)(m->a * p.x + m->c * p.y + m->tx);
    *y = (long long)(m->b * p.x + m->d * p.y + m->ty);
}
static bool collinear(const pcg_affine *m, pcg_point a, pcg_point b, pcg_point c) {
    long long ax, ay, bx, by, cx, cy;
    grid(m, a, &ax, &ay); grid(m, b, &bx, &by); grid(m, c, &cx, &cy);
    return (by - cy) * (ax - bx) == (ay - by) * (bx - cx);
}
/* an open subpath is closed by a line from its last point to its first */
static void close_if_needed(subpath *s) {
    if (s->n < 2 || s->el[s->n - 1].idx == s->npt - 1) return;
    pcg_point a = s->pt[0], b = s->pt[s->npt - 1];
    if (a.x == b.x && a.y == b.y) return;
    elem e = {s->npt - 1, false};
    PUSH(s->el, s->n, s->cap, e);
}
static void add_element(void *info, const pcg_path_element *pe) {
    builder *b = info;
    shape *sh = b->sh;
    if (pe->type == EL_MOVE) {
        if (b->begun && sh->n && !b->open) close_if_needed(&sh->s[sh->n - 1]);
        subpath s = {0};
        PUSH(s.pt, s.npt, s.ptcap, pe->points[0]);
        PUSH(sh->s, sh->n, sh->cap, s);
        b->begun = true;
        return;
    }
    if (!sh->n || !b->begun) return;
    subpath *s = &sh->s[sh->n - 1];
    if (pe->type == EL_CLOSE) { close_if_needed(s); s->closed = true; return; }
    pcg_point last = s->pt[s->npt - 1];
    if (pe->type == EL_LINE) {
        /* two straight lines in a row that stay on one line of the grid become one */
        if (s->n >= 2 && !s->el[s->n - 1].curve && s->npt > 1 && collinear(&b->m, s->pt[s->npt - 2], last, pe->points[0])) {
            s->pt[s->npt - 1] = pe->points[0];
            return;
        }
        elem e = {s->npt - 1, false};
        PUSH(s->el, s->n, s->cap, e);
        PUSH(s->pt, s->npt, s->ptcap, pe->points[0]);
        return;
    }
    elem e = {s->npt - 1, true};
    PUSH(s->el, s->n, s->cap, e);
    if (pe->type == EL_QUAD) {
        pcg_point c = pe->points[0], end = pe->points[1];
        pcg_point c1 = {(c.x - last.x) * (2.0 / 3) + last.x, (c.y - last.y) * (2.0 / 3) + last.y};
        pcg_point c2 = {(c.x - end.x) * (2.0 / 3) + end.x, (c.y - end.y) * (2.0 / 3) + end.y};
        PUSH(s->pt, s->npt, s->ptcap, c1);
        PUSH(s->pt, s->npt, s->ptcap, c2);
        PUSH(s->pt, s->npt, s->ptcap, end);
    } else {
        for (int i = 0; i < 3; i++) PUSH(s->pt, s->npt, s->ptcap, pe->points[i]);
    }
}
static void add_path(shape *sh, struct pcg_path *path, pcg_affine m, bool open) {
    builder b = {m, sh, false, open};
    size_t before = sh->n;
    PCG(CGPathApply)(path, &b, add_element);
    if (sh->n > before && !open) close_if_needed(&sh->s[sh->n - 1]);
}

/* ---- flattening ---- */
typedef void (*flat_fn)(void *info, pcg_point p, double t); /* t: 0..1 along the curve */
/* forward differences, the step count doubled until the second differences are within the tolerance */
static void flatten_cubic(const pcg_point *p, double tol, flat_fn fn, void *info) {
    double d1x = p[1].x - p[0].x, d1y = p[1].y - p[0].y;
    double ax = (p[2].x - p[1].x) - d1x, ay = (p[2].y - p[1].y) - d1y;
    double bx = (p[3].x - p[2].x) - (p[2].x - p[1].x) - ax, by = (p[3].y - p[2].y) - (p[2].y - p[1].y) - ay;
    double ex = (p[3].x - p[2].x) - (p[2].x - p[1].x), ey = (p[3].y - p[2].y) - (p[2].y - p[1].y); /* second difference at the end */
    double err = fmax(ax * ax + ay * ay, ex * ex + ey * ey) * 9.0, tol2 = tol * tol;
    err *= 0.0625;
    if (err > tol2) {
        double dx = (d1x + ax) * 3.0 + bx, dy = (d1y + ay) * 3.0 + by;      /* first difference */
        double ddx = (ax + bx) * 6.0, ddy = (ay + by) * 6.0;                 /* second */
        double dddx = bx * 6.0, dddy = by * 6.0;                             /* third */
        size_t n = 1, done;
        for (;;) {
            dddx *= 0.125; dddy *= 0.125;
            ddx = ddx * 0.25 - dddx; ddy = ddy * 0.25 - dddy;
            dx = dx * 0.5 - ddx * 0.5; dy = dy * 0.5 - ddy * 0.5;
            done = n * 2;
            err *= 0.0625;
            if (!(err > tol2) || n >= 0x8001) break;
            n = done;
        }
        double step = 1.0 / (double)done;
        pcg_point q = p[0];
        for (size_t i = 1; i < done; i++) {
            q.x += dx; q.y += dy;
            fn(info, q, (double)i * step);
            dx += ddx; dy += ddy;
            ddx += dddx; ddy += dddy;
        }
    }
    fn(info, p[3], 1.0);
}
typedef struct { pcg_ipath *out; const pcg_affine *m; long long sub; size_t elem; } flat;
static void emit(void *info, pcg_point p, double t) {
    flat *f = info;
    pcg_ipt q = {0, 0, {f->sub, -1}, {(double)f->elem + t, -1.0}};
    grid(f->m, p, &q.x, &q.y);
    pcg_ipath_add(f->out, q);
}
/* the tolerance used for clipping: 0.2% of the size of the curve, at most 0.6 */
static double clip_tolerance(const pcg_point *p) {
    double minx = fmin(fmin(p[0].x, p[1].x), fmin(p[2].x, p[3].x)), maxx = fmax(fmax(p[0].x, p[1].x), fmax(p[2].x, p[3].x));
    double miny = fmin(fmin(p[0].y, p[1].y), fmin(p[2].y, p[3].y)), maxy = fmax(fmax(p[0].y, p[1].y), fmax(p[2].y, p[3].y));
    double tol = fmax(maxx - minx, maxy - miny) * 0.002;
    return tol != tol ? 0.6 : fmin(tol, 0.6);
}
static void flatten(const shape *sh, size_t from, size_t to, const pcg_affine *m, bool open, pcg_ipaths *out) {
    for (size_t k = from; k < to; k++) {
        const subpath *s = &sh->s[k];
        pcg_ipath path = {0, 0, 0};
        flat f = {&path, m, (long long)k, 0};
        for (size_t i = 0; i < s->n; i++) {
            f.elem = i;
            if (i == 0) emit(&f, s->pt[0], 0);
            if (s->el[i].curve) flatten_cubic(s->pt + s->el[i].idx, clip_tolerance(s->pt + s->el[i].idx), emit, &f);
            else emit(&f, s->pt[(s->el[i].idx + 1) % s->npt], 1.0);
        }
        if (!open && path.n >= 2 && path.pt[0].x == path.pt[path.n - 1].x && path.pt[0].y == path.pt[path.n - 1].y) path.n--;
        pcg_ipaths_add(out, path);
    }
}

/* ---- output: straight lines that stay on one grid line are joined ---- */
typedef struct { pcg_path_ref path; bool pending; pcg_point p; } filter;
static void flush(filter *f) {
    if (f->pending) { PCG(CGPathAddLineToPoint)(f->path, NULL, f->p.x, f->p.y); f->pending = false; }
}
static void line_to(filter *f, pcg_point p, const pcg_affine *m) {
    if (f->pending && !collinear(m, PCG(CGPathGetCurrentPoint)(f->path), f->p, p)) flush(f);
    f->p = p; f->pending = true;
}
static void curve_to(filter *f, pcg_point c1, pcg_point c2, pcg_point end) {
    flush(f);
    PCG(CGPathAddCurveToPoint)(f->path, NULL, c1.x, c1.y, c2.x, c2.y, end.x, end.y);
}

/* ---- rebuilding elements from ranges of positions ---- */
/* where a range goes: straight to the output, or into a list that is written backwards afterwards */
typedef struct { bool curve; pcg_point p[4]; } piece;
typedef struct { filter *f; const pcg_affine *m; bool reverse; piece *v; size_t n, cap; } sink;
static void sink_line(sink *k, pcg_point p) {
    if (!k->reverse) { line_to(k->f, p, k->m); return; }
    piece c = {false, {p, p, p, p}};
    PUSH(k->v, k->n, k->cap, c);
}
static void sink_curve(sink *k, const pcg_point q[4]) {
    if (!k->reverse) { curve_to(k->f, q[1], q[2], q[3]); return; }
    piece c = {true, {q[0], q[1], q[2], q[3]}};
    PUSH(k->v, k->n, k->cap, c);
}
static void sink_finish(sink *k) {
    for (size_t i = k->n; i-- > 0;) {
        if (k->v[i].curve) curve_to(k->f, k->v[i].p[2], k->v[i].p[1], k->v[i].p[0]);
        else line_to(k->f, k->v[i].p[0], k->m);
    }
    free(k->v);
}
static pcg_point mix(pcg_point a, pcg_point b, double t) {
    return (pcg_point){a.x * (1 - t) + b.x * t, a.y * (1 - t) + b.y * t};
}
/* the part of a cubic between s and t, by the blossom */
static void cubic_between(const pcg_point *p, double s, double t, pcg_point q[4]) {
    const double u[4][3] = {{s, s, s}, {t, s, s}, {t, t, s}, {t, t, t}};
    for (int i = 0; i < 4; i++) {
        pcg_point a = mix(p[0], p[1], u[i][0]), b = mix(p[1], p[2], u[i][0]), c = mix(p[2], p[3], u[i][0]);
        pcg_point d = mix(a, b, u[i][1]), e = mix(b, c, u[i][1]);
        q[i] = mix(d, e, u[i][2]);
    }
}
static pcg_point elem_start(const subpath *s, size_t i) { return s->pt[s->el[i].idx]; }
static pcg_point elem_end(const subpath *s, size_t i) { return s->pt[(s->el[i].idx + 1) % s->npt]; }
/* whole elements from i up to (not including) end, at least one */
static void sections(const subpath *s, long long i, long long end, bool closing, sink *k, pcg_point endpoint) {
    (void)endpoint;
    long long n = (long long)s->n, first = i, r = i % n;
    do {
        if (s->el[r].curve) sink_curve(k, s->pt + s->el[r].idx);
        else if (k->reverse) { if (!(closing && r == first)) sink_line(k, elem_start(s, (size_t)r)); }
        else if (!(closing && (r + 1) % n == end)) sink_line(k, s->pt[s->el[(r + 1) % n].idx]);
        r = (r + 1) % n;
    } while (r != end);
}
static void append_range(const subpath *s, double t0, double t1, bool closing, sink *k, pcg_point endpoint) {
    double count = (double)s->n;
    if (!(t0 < count)) t0 -= count;
    if (!(t1 < count)) t1 -= count;
    long long i = (long long)t0, last = (long long)t1, n = (long long)s->n;
    pcg_point q[4];
    if (i < 0 || i >= n || last < 0 || last >= n) return;
    if (t0 == t1 && t0 == (double)i) { sections(s, i, last, closing, k, endpoint); return; }
    if (i == last && t1 > t0) { /* inside one element */
        if (s->el[i].curve) {
            cubic_between(s->pt + s->el[i].idx, t0 - (double)i, t1 - (double)i, q);
            q[k->reverse ? 0 : 3] = endpoint;
            sink_curve(k, q);
        } else if (!closing) sink_line(k, endpoint);
        return;
    }
    if (s->el[i].curve) {
        cubic_between(s->pt + s->el[i].idx, t0 - (double)i, 1.0, q);
        if (k->reverse) q[0] = endpoint;
        sink_curve(k, q);
    } else if (!k->reverse) sink_line(k, elem_end(s, (size_t)i));
    else if (!closing) sink_line(k, endpoint);
    long long r = (i + 1) % n;
    if (r != last) sections(s, r, last, closing && !k->reverse && t1 == (double)last, k, endpoint);
    if (t1 == (double)last) return;
    if (s->el[last].curve) {
        cubic_between(s->pt + s->el[last].idx, 0.0, t1 - (double)last, q);
        if (!k->reverse) q[3] = endpoint;
        sink_curve(k, q);
    } else if (k->reverse) sink_line(k, elem_start(s, (size_t)last));
    else if (!closing) sink_line(k, endpoint);
}

/* ---- the edges of a result path ---- */
typedef struct { bool forward; long long id; double t0, t1; } state; /* the source range of the edge from point i */
static state state_at(const shape *sh, const pcg_ipath *path, size_t i) {
    const pcg_ipt *p = &path->pt[i % path->n], *q = &path->pt[(i + 1) % path->n];
    state best = {false, -1, 0, 0};
    for (int a = 0; a < 2; a++) {
        long long id = p->id[a];
        if (id == -1 || (size_t)id >= sh->n) continue;
        double tp = p->t[a];
        for (int b = 0; b < 2; b++) {
            if (q->id[b] != id) continue;
            double tq = q->t[b], count = (double)sh->s[id].n;
            if (tp == tq) break;
            state c = {false, id, 0, 0};
            if (fabs(tp - tq) <= 1.0) { c.forward = tq > tp; c.t0 = tp; c.t1 = tq; }
            else if (1.0 >= count - tq && 1.0 > tp) { c.forward = false; c.t0 = tp + count; c.t1 = tq; }
            else if (1.0 >= count - tp && 1.0 > tq) { c.forward = true; c.t0 = tp; c.t1 = tq + count; }
            else continue;
            if (best.id == -1 || fabs(best.t0 - best.t1) > fabs(c.t0 - c.t1)) best = c;
        }
    }
    return best;
}
static pcg_point back(const pcg_affine *inv, const pcg_ipt *p) {
    double x = (double)p->x, y = (double)p->y;
    return (pcg_point){inv->a * x + inv->c * y + inv->tx, inv->b * x + inv->d * y + inv->ty};
}
static void recreate(const shape *sh, const pcg_ipath *path, const pcg_affine *m, const pcg_affine *inv, filter *f, bool open) {
    size_t n = path->n;
    if (!n) return;
    /* start at a vertex of a source path or at a crossing */
    size_t k = 0;
    for (size_t i = 0; !open && i < n; i++) {
        bool seen = false, found = false;
        for (int a = 0; a < 2; a++) {
            if (path->pt[i].id[a] == -1) continue;
            if (seen || path->pt[i].t[a] == (double)(long long)path->pt[i].t[a]) { found = true; break; }
            seen = true;
        }
        if (found) { k = i; break; }
    }
    state prev = state_at(sh, path, k), last = open ? prev : state_at(sh, path, (k ? k : n) - 1);
    size_t top = k + n - (open ? 1 : 0);
    size_t run = k;
    pcg_point start = back(inv, &path->pt[k]);
    if (prev.id != -1 && (path->pt[k].id[0] == -1 || path->pt[k].id[1] == -1)) {
        /* a vertex of one source: take the point from its element, not from the grid (a crossing stays on the grid) */
        const subpath *s = &sh->s[prev.id];
        double t = prev.t0, count = (double)s->n;
        if (!(t < count)) t -= count;
        long long i = (long long)t;
        double u = t - (double)i;
        if (i >= 0 && (size_t)i < s->n) {
            const pcg_point *c = s->pt + s->el[i].idx;
            if (u == 0) start = c[0];
            else if (s->el[i].curve) {
                double v = 1 - u;
                start.x = c[0].x * v * v * v + c[1].x * 3 * u * v * v + c[2].x * 3 * u * u * v + c[3].x * u * u * u;
                start.y = c[0].y * v * v * v + c[1].y * 3 * u * v * v + c[2].y * 3 * u * u * v + c[3].y * u * u * u;
            } else {
                pcg_point e = elem_end(s, (size_t)i);
                start = (pcg_point){(e.x - c[0].x) * u + c[0].x, (e.y - c[0].y) * u + c[0].y};
            }
        }
    }
    flush(f);
    PCG(CGPathMoveToPoint)(f->path, NULL, start.x, start.y);
    for (size_t r = k + 1; r <= top; r++) {
        state s = state_at(sh, path, r);
        const pcg_ipt *p = &path->pt[r % n];
        bool end = r == top;
        if (s.forward == prev.forward && s.id != -1 && s.id == prev.id && !end &&
            (p->id[1] == -1 || (p->id[0] == p->id[1] && p->t[0] == p->t[1]))) { last = s; continue; }
        if (run + 1 == r || prev.id == -1) { /* a run of one edge stays a straight line */
            if (!end || open) line_to(f, back(inv, p), m);
        } else {
            pcg_point endpoint = end && !open ? start : back(inv, p);
            sink out = {f, m, !prev.forward, NULL, 0, 0};
            if (prev.forward) append_range(&sh->s[prev.id], prev.t0, last.t1, end && !open, &out, endpoint);
            else append_range(&sh->s[prev.id], last.t1, prev.t0, end && !open, &out, endpoint);
            sink_finish(&out);
        }
        run = r; prev = s; last = s;
    }
    flush(f);
    if (!open) PCG(CGPathCloseSubpath)(f->path);
}

/* ---- the operations ---- */
static void shape_free(shape *sh) {
    for (size_t i = 0; i < sh->n; i++) { free(sh->s[i].el); free(sh->s[i].pt); }
    free(sh->s);
}
/* the integer grid covers the control boxes of both paths: 1063256064 steps across the longer side */
static bool grid_for(struct pcg_path *a, struct pcg_path *b, pcg_affine *m) {
    pcg_rect r = PCG(CGPathGetBoundingBox)(a);
    if (b) r = PCG(CGRectUnion)(r, PCG(CGPathGetBoundingBox)(b));
    if (isinf(r.origin.x) || isinf(r.origin.y)) return false;
    double x0 = r.origin.x + fmin(r.size.width, 0), y0 = r.origin.y + fmin(r.size.height, 0);
    double x1 = fabs(r.size.width) + x0, y1 = fabs(r.size.height) + y0;
    x0 = floor(x0); y0 = floor(y0);
    double w = ceil(x1) - x0, h = ceil(y1) - y0;
    double s = 1063256064.0 / fmax(fabs(w), fabs(h));
    if (!isfinite(s)) return false;
    *m = (pcg_affine){s, 0, 0, s, -s * (fabs(w) * 0.5 + x0), -s * (fabs(h) * 0.5 + y0)};
    return true;
}
static pcg_affine invert(pcg_affine m) {
    double inv = 1.0 / (m.a * m.d - m.b * m.c);
    double ai = m.d * inv, di = m.a * inv, bi = -(m.b * inv), ci = -(m.c * inv);
    return (pcg_affine){ai, bi, ci, di, (m.c * inv) * m.ty - ai * m.tx, (m.b * inv) * m.tx - di * m.ty};
}
static pcg_path_ref clip(int op, struct pcg_path *a, bool eoa, struct pcg_path *b, bool eob) {
    pcg_path_ref result = PCG(CGPathCreateMutable)();
    pcg_affine m;
    if (!grid_for(a, b, &m)) return result;
    shape sh = {0};
    pcg_ipaths subject = {0}, other = {0}, solution = {0};
    add_path(&sh, a, m, false);
    size_t na = sh.n;
    flatten(&sh, 0, na, &m, false, &subject);
    if (b) { add_path(&sh, b, m, false); flatten(&sh, na, sh.n, &m, false, &other); }
    if (pcg_clip(op, &subject, &other, eoa, eob, &solution) == 0) {
        pcg_affine back_m = invert(m);
        filter f = {result, false, {0, 0}};
        for (size_t i = 0; i < solution.n; i++) recreate(&sh, &solution.p[i], &m, &back_m, &f, false);
        flush(&f);
    }
    pcg_ipaths_free(&subject); pcg_ipaths_free(&other); pcg_ipaths_free(&solution);
    shape_free(&sh);
    return result;
}

/* ---- clipping a line: the parts of its outline inside or outside a mask (pathCreateCopyByClippingLineWithPath) ---- */
/* the (subpath, position) a piece is ordered by */
static void first_place(const pcg_ipath *p, long long *id, double *t) {
    const pcg_ipt *q = &p->pt[0];
    int a = q->id[1] == -1 || (q->id[0] != -1 && q->id[0] < q->id[1]) ? 0 : 1;
    *id = q->id[a]; *t = q->t[a];
}
static int by_place(const void *a, const void *b) {
    long long ia, ib; double ta, tb;
    first_place(a, &ia, &ta); first_place(b, &ib, &tb);
    if (ia != ib) return ia < ib ? -1 : 1;
    return ta < tb ? -1 : ta > tb;
}
typedef struct { size_t head, tail; } ends;
/* a piece that ends where a closed subpath ends goes on with the piece that starts where it starts */
static void join_ends(const shape *sh, size_t nline, pcg_ipaths *pieces, bool *whole) {
    ends *e = malloc((nline ? nline : 1) * sizeof *e);
    for (size_t k = 0; k < nline; k++) e[k] = (ends){SIZE_MAX, SIZE_MAX};
    for (size_t i = 0; i < pieces->n; i++) {
        const pcg_ipath *p = &pieces->p[i];
        if (!p->n) continue;
        long long a = p->pt[0].id[0], z = p->pt[p->n - 1].id[0];
        if (a >= 0 && (size_t)a < nline && sh->s[a].closed && p->pt[0].t[0] == 0) e[a].head = i;
        if (z >= 0 && (size_t)z < nline && sh->s[z].closed && p->pt[p->n - 1].t[0] == (double)sh->s[z].n) e[z].tail = i;
    }
    for (size_t k = 0; k < nline; k++) {
        if (e[k].head == SIZE_MAX || e[k].tail == SIZE_MAX) continue;
        if (e[k].head == e[k].tail) { whole[e[k].head] = true; continue; }
        pcg_ipath *head = &pieces->p[e[k].head], *tail = &pieces->p[e[k].tail];
        for (size_t i = 0; i < head->n; i++) pcg_ipath_add(tail, head->pt[i]);
        head->n = 0; /* used up */
    }
    free(e);
}
static pcg_path_ref clip_line(int op, struct pcg_path *line, struct pcg_path *mask, bool eo) {
    pcg_path_ref result = PCG(CGPathCreateMutable)();
    pcg_affine m;
    if (PCG(CGPathIsEmpty)(mask) || !grid_for(line, mask, &m)) return result;
    shape sh = {0};
    pcg_ipaths subject = {0}, other = {0}, pieces = {0};
    add_path(&sh, line, m, true);
    size_t nline = sh.n;
    flatten(&sh, 0, nline, &m, true, &subject);
    add_path(&sh, mask, m, false);
    flatten(&sh, nline, sh.n, &m, false, &other);
    if (pcg_clip_open(op, &subject, &other, eo, &pieces) == 0) {
        for (size_t i = 0; i < pieces.n; i++) { /* every piece runs the way its source runs */
            pcg_ipath *p = &pieces.p[i];
            if (p->n < 2) continue;
            state s = state_at(&sh, p, 0);
            if (s.t0 > s.t1)
                for (size_t a = 0, z = p->n - 1; a < z; a++, z--) { pcg_ipt t = p->pt[a]; p->pt[a] = p->pt[z]; p->pt[z] = t; }
        }
        bool *whole = calloc(pieces.n ? pieces.n : 1, 1); /* a closed subpath that survived in one piece */
        join_ends(&sh, nline, &pieces, whole);
        size_t n = 0;
        for (size_t i = 0; i < pieces.n; i++) { /* drop the used up ones, remembering which are whole */
            if (!pieces.p[i].n) { free(pieces.p[i].pt); continue; }
            if (whole[i]) pieces.p[i].cap = 0; /* marks it across the sort */
            pieces.p[n++] = pieces.p[i];
        }
        pieces.n = n;
        free(whole);
        if (n) qsort(pieces.p, n, sizeof *pieces.p, by_place);
        pcg_affine back_m = invert(m);
        filter f = {result, false, {0, 0}};
        for (size_t i = 0; i < n; i++) recreate(&sh, &pieces.p[i], &m, &back_m, &f, pieces.p[i].cap != 0);
        flush(&f);
    }
    pcg_ipaths_free(&subject); pcg_ipaths_free(&other); pcg_ipaths_free(&pieces);
    shape_free(&sh);
    return result;
}

enum { OP_INTERSECT, OP_UNION, OP_DIFFERENCE, OP_XOR };
PCG_EXPORT pcg_path_ref PCG(CGPathCreateCopyByUnioningPath)(pcg_path_ref a, pcg_path_ref b, bool eo) {
    PCG_CALL(); return a && b ? clip(OP_UNION, a, eo, b, eo) : NULL;
}
PCG_EXPORT pcg_path_ref PCG(CGPathCreateCopyByIntersectingPath)(pcg_path_ref a, pcg_path_ref b, bool eo) {
    PCG_CALL(); return a && b ? clip(OP_INTERSECT, a, eo, b, eo) : NULL;
}
PCG_EXPORT pcg_path_ref PCG(CGPathCreateCopyBySubtractingPath)(pcg_path_ref a, pcg_path_ref b, bool eo) {
    PCG_CALL(); return a && b ? clip(OP_DIFFERENCE, a, eo, b, eo) : NULL;
}
PCG_EXPORT pcg_path_ref PCG(CGPathCreateCopyBySymmetricDifferenceOfPath)(pcg_path_ref a, pcg_path_ref b, bool eo) {
    PCG_CALL(); return a && b ? clip(OP_XOR, a, eo, b, eo) : NULL;
}

PCG_EXPORT pcg_path_ref PCG(CGPathCreateCopyByNormalizing)(pcg_path_ref a, bool eo) {
    PCG_CALL(); return a ? clip(OP_UNION, a, eo, NULL, eo) : NULL;
}
static bool intersects(struct pcg_path *a, struct pcg_path *b, bool eo) {
    struct pcg_path *r = clip(OP_INTERSECT, a, eo, b, eo);
    bool any = !PCG(CGPathIsEmpty)(r);
    PCG(CGPathRelease)(r);
    return any;
}
PCG_EXPORT pcg_path_ref PCG(CGPathCreateCopyOfLineByIntersectingPath)(pcg_path_ref line, pcg_path_ref mask, bool eo) {
    PCG_CALL(); return line && mask ? clip_line(OP_INTERSECT, line, mask, eo) : NULL;
}
PCG_EXPORT pcg_path_ref PCG(CGPathCreateCopyOfLineBySubtractingPath)(pcg_path_ref line, pcg_path_ref mask, bool eo) {
    PCG_CALL(); return line && mask ? clip_line(OP_DIFFERENCE, line, mask, eo) : NULL;
}

/* ---- flattening as a public call: the path with its curves as lines ---- */
typedef struct { pcg_path_ref out; double tol; pcg_point cur, start; } flattener;
static void flat_line(void *info, pcg_point p, double t) {
    (void)t;
    PCG(CGPathAddLineToPoint)(((flattener *)info)->out, NULL, p.x, p.y);
}
static void flat_copy(void *info, const pcg_path_element *pe) {
    flattener *f = info;
    pcg_point q[4] = {f->cur, pe->type == EL_CLOSE ? f->start : pe->points[0], {0, 0}, {0, 0}};
    switch (pe->type) {
    case EL_MOVE: PCG(CGPathMoveToPoint)(f->out, NULL, q[1].x, q[1].y); f->cur = f->start = q[1]; return;
    case EL_LINE: PCG(CGPathAddLineToPoint)(f->out, NULL, q[1].x, q[1].y); f->cur = q[1]; return;
    case EL_CLOSE: PCG(CGPathCloseSubpath)(f->out); f->cur = f->start; return;
    case EL_QUAD: {
        pcg_point c = pe->points[0], end = pe->points[1];
        q[1] = (pcg_point){(c.x - f->cur.x) * (2.0 / 3) + f->cur.x, (c.y - f->cur.y) * (2.0 / 3) + f->cur.y};
        q[2] = (pcg_point){(c.x - end.x) * (2.0 / 3) + end.x, (c.y - end.y) * (2.0 / 3) + end.y};
        q[3] = end;
        break;
    }
    default: q[2] = pe->points[1]; q[3] = pe->points[2]; break;
    }
    flatten_cubic(q, f->tol, flat_line, f);
    f->cur = q[3];
}
PCG_EXPORT pcg_path_ref PCG(CGPathCreateCopyByFlattening)(pcg_path_ref path, pcg_float threshold) {
    PCG_CALL();
    if (!path) return NULL;
    flattener f = {PCG(CGPathCreateMutable)(), threshold, {0, 0}, {0, 0}};
    PCG(CGPathApply)(path, &f, flat_copy);
    return f.out;
}

/* ---- separate components: every filled outline with its holes, what lies inside a hole on its own ---- */
#ifdef PCG_USE_CF
typedef struct { const shape *sh; const pcg_affine *m, *back; const pcg_ipaths *solution; const int *parent; CFMutableArrayRef out; } parts;
static void component(parts *c, size_t i) {
    pcg_path_ref path = PCG(CGPathCreateMutable)();
    filter f = {path, false, {0, 0}};
    recreate(c->sh, &c->solution->p[i], c->m, c->back, &f, false);
    for (size_t h = i + 1; h < c->solution->n; h++) {
        if (c->parent[h] != (int)i) continue;
        flush(&f);
        recreate(c->sh, &c->solution->p[h], c->m, c->back, &f, false);
        for (size_t k = h + 1; k < c->solution->n; k++)
            if (c->parent[k] == (int)h) component(c, k);
    }
    flush(&f);
    CFArrayAppendValue(c->out, path);
    PCG(CGPathRelease)(path);
}
PCG_EXPORT pcg_cf PCG(CGPathCreateSeparateComponents)(pcg_path_ref a, bool eo) {
    PCG_CALL();
    if (!a) return NULL;
    CFMutableArrayRef out = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
    pcg_affine m;
    if (!grid_for(a, NULL, &m)) return out;
    shape sh = {0};
    pcg_ipaths subject = {0}, solution = {0};
    int *parent = NULL;
    add_path(&sh, a, m, false);
    flatten(&sh, 0, sh.n, &m, false, &subject);
    if (pcg_clip_tree(&subject, eo, &solution, &parent) == 0) {
        pcg_affine back_m = invert(m);
        parts c = {&sh, &m, &back_m, &solution, parent, out};
        for (size_t i = 0; i < solution.n; i++)
            if (parent[i] < 0) component(&c, i);
    }
    free(parent);
    pcg_ipaths_free(&subject); pcg_ipaths_free(&solution);
    shape_free(&sh);
    return out;
}
#else
PCG_EXPORT pcg_cf PCG(CGPathCreateSeparateComponents)(pcg_path_ref a, bool eo) { PCG_CALL(); (void)a; (void)eo; return NULL; } /* the result is a CFArray */
#endif
PCG_EXPORT bool PCG(CGPathIntersectsPath)(pcg_path_ref a, pcg_path_ref b, bool eo) {
    PCG_CALL(); return a && b && intersects(a, b, eo);
}
