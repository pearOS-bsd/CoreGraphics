/* CGPathCreateCopyByStrokingPath, CGContextReplacePathWithStrokedPath.  BSD-2-Clause.
 * The shape of the outline (element order, joins, caps) is Apple's, measured on macOS 26.7.2:
 *   an open subpath is one closed contour: the left side forward, the end cap, the other side backward, the start cap;
 *   a closed subpath is two contours; the inner side of a corner goes straight from one offset edge to the next;
 *   a miter is [end of edge, tip, start of next edge], a round join one cubic, a round cap two quarter cubics;
 *   a subpath of zero length is a circle or a square turned by 45 degrees (nothing for butt caps).
 * A curve is offset by a cubic with the same end directions that passes through the offset of its middle (Apple's
 * result for a simple curve, to the last digit shown); where that is not close enough the curve is halved (Apple
 * chooses its cuts differently, so curved outlines match in shape, not element by element). */
#include "pcg_path.h"

#define ARC_K 0.5522847498307936 /* 4/3 tan(pi/8) */
#define OFFSET_TOL 0.1

typedef struct { pcg_point p0, c1, c2, p3; bool line; } seg;
typedef struct { seg *s; int n, cap; bool closed, any; pcg_point start; } sub;
struct stroker { pcg_path_ref out; double hw, miter; int cap, join; sub cur; };

static pcg_point pt(double x, double y) { return (pcg_point){x, y}; }
static pcg_point add(pcg_point a, pcg_point b, double k) { return pt(a.x + k * b.x, a.y + k * b.y); }
static bool same(pcg_point a, pcg_point b) { return a.x == b.x && a.y == b.y; }
static pcg_point unit(double x, double y) { double l = hypot(x, y); return l > 0 ? pt(x / l, y / l) : pt(0, 0); }
static pcg_point perp(pcg_point d) { return pt(-d.y, d.x); }
static pcg_point dir0(const seg *s) {
    if (!same(s->c1, s->p0)) return unit(s->c1.x - s->p0.x, s->c1.y - s->p0.y);
    if (!same(s->c2, s->p0)) return unit(s->c2.x - s->p0.x, s->c2.y - s->p0.y);
    return unit(s->p3.x - s->p0.x, s->p3.y - s->p0.y);
}
static pcg_point dir1(const seg *s) {
    if (!same(s->c2, s->p3)) return unit(s->p3.x - s->c2.x, s->p3.y - s->c2.y);
    if (!same(s->c1, s->p3)) return unit(s->p3.x - s->c1.x, s->p3.y - s->c1.y);
    return unit(s->p3.x - s->p0.x, s->p3.y - s->p0.y);
}
static void line_to(struct stroker *k, pcg_point p) { PCG(CGPathAddLineToPoint)(k->out, NULL, p.x, p.y); }
static void curve_to(struct stroker *k, pcg_point a, pcg_point b, pcg_point p) { PCG(CGPathAddCurveToPoint)(k->out, NULL, a.x, a.y, b.x, b.y, p.x, p.y); }

static pcg_point bez(const seg *s, double t) {
    double u = 1 - t;
    return pt(u * u * u * s->p0.x + 3 * u * u * t * s->c1.x + 3 * u * t * t * s->c2.x + t * t * t * s->p3.x,
              u * u * u * s->p0.y + 3 * u * u * t * s->c1.y + 3 * u * t * t * s->c2.y + t * t * t * s->p3.y);
}
static pcg_point bez_dir(const seg *s, double t) {
    double u = 1 - t;
    pcg_point d = unit(u * u * (s->c1.x - s->p0.x) + 2 * u * t * (s->c2.x - s->c1.x) + t * t * (s->p3.x - s->c2.x),
                       u * u * (s->c1.y - s->p0.y) + 2 * u * t * (s->c2.y - s->c1.y) + t * t * (s->p3.y - s->c2.y));
    if (d.x == 0 && d.y == 0) d = unit(s->p3.x - s->p0.x, s->p3.y - s->p0.y);
    return d;
}
/* the left offset of one cubic, from the current point */
static void offset_curve(struct stroker *k, const seg *s, int depth) {
    pcg_point t0 = dir0(s), t1 = dir1(s);
    pcg_point q0 = add(s->p0, perp(t0), k->hw), q3 = add(s->p3, perp(t1), k->hw);
    pcg_point m = add(bez(s, 0.5), perp(bez_dir(s, 0.5)), k->hw);
    double rx = 8.0 / 3 * (m.x - (q0.x + q3.x) / 2), ry = 8.0 / 3 * (m.y - (q0.y + q3.y) / 2); /* a t0 - b t1 = r */
    double det = -t0.x * t1.y + t1.x * t0.y, a, b;
    if (fabs(det) > 1e-6) { a = (-rx * t1.y + ry * t1.x) / det; b = (t0.x * ry - t0.y * rx) / det; }
    else a = b = hypot(s->c1.x - s->p0.x, s->c1.y - s->p0.y); /* parallel end directions */
    seg o = {q0, add(q0, t0, a), add(q3, t1, -b), q3, false};
    bool good = a >= 0 && b >= 0;
    for (int i = 1; good && i < 8; i++) { /* distance of the fit from the curve must be the half width */
        double t = i / 8.0;
        pcg_point w = add(bez(s, t), perp(bez_dir(s, t)), k->hw), g = bez(&o, t), gd = bez_dir(&o, t);
        if (fabs((w.x - g.x) * -gd.y + (w.y - g.y) * gd.x) > OFFSET_TOL) good = false;
    }
    if (!good && depth < 8) {
        pcg_point m01 = pt((s->p0.x + s->c1.x) / 2, (s->p0.y + s->c1.y) / 2), m12 = pt((s->c1.x + s->c2.x) / 2, (s->c1.y + s->c2.y) / 2),
                  m23 = pt((s->c2.x + s->p3.x) / 2, (s->c2.y + s->p3.y) / 2);
        pcg_point m012 = pt((m01.x + m12.x) / 2, (m01.y + m12.y) / 2), m123 = pt((m12.x + m23.x) / 2, (m12.y + m23.y) / 2);
        pcg_point mid = pt((m012.x + m123.x) / 2, (m012.y + m123.y) / 2);
        seg l = {s->p0, m01, m012, mid, false}, r = {mid, m123, m23, s->p3, false};
        offset_curve(k, &l, depth + 1); offset_curve(k, &r, depth + 1);
        return;
    }
    curve_to(k, o.c1, o.c2, o.p3);
}
static void edge(struct stroker *k, const seg *s) {
    if (s->line) line_to(k, add(s->p3, perp(dir1(s)), k->hw));
    else offset_curve(k, s, 0);
}
/* from the end of one offset edge to the start of the next one; uturn_outer: how a turn of 180 degrees is taken */
static void join(struct stroker *k, const seg *a, const seg *b, bool uturn_outer) {
    pcg_point v = a->p3, da = dir1(a), db = dir0(b), na = perp(da), nb = perp(db);
    double cross = da.x * db.y - da.y * db.x, dot = da.x * db.x + da.y * db.y;
    pcg_point next = add(v, nb, k->hw);
    if (fabs(cross) < 1e-12 && dot > 0) return; /* straight on */
    bool outer = fabs(cross) < 1e-12 ? uturn_outer : cross < 0;
    if (!outer) { line_to(k, next); return; }
    if (k->join == 1) {
        double ang = fabs(atan2(cross, dot)), h = 4.0 / 3 * tan(ang / 4) * k->hw;
        curve_to(k, add(add(v, na, k->hw), da, h), add(next, db, -h), next);
        return;
    }
    if (k->join == 0 && 1 + dot > 1e-12 && sqrt(2 / (1 + dot)) <= k->miter) {
        double f = k->hw / (1 + dot);
        line_to(k, pt(v.x + (na.x + nb.x) * f, v.y + (na.y + nb.y) * f));
    }
    line_to(k, next);
}
/* from the left side of the end of a subpath to its right side; d points outwards */
static void cap(struct stroker *k, pcg_point p, pcg_point d) {
    pcg_point n = perp(d), l = add(p, n, k->hw), r = add(p, n, -k->hw), tip = add(p, d, k->hw);
    if (k->cap == 1) {
        double h = ARC_K * k->hw;
        curve_to(k, add(l, d, h), add(tip, n, h), tip);
        curve_to(k, add(tip, n, -h), add(r, d, h), r);
        return;
    }
    if (k->cap == 2) { line_to(k, add(l, d, k->hw)); line_to(k, add(r, d, k->hw)); }
    line_to(k, r);
}
static seg reversed(const seg *s) { return (seg){s->p3, s->c2, s->c1, s->p0, s->line}; }

static void point_shape(struct stroker *k, pcg_point p) {
    pcg_point d = unit(1, 1), n = perp(d), back = pt(-d.x, -d.y);
    if (k->cap == 1) {
        pcg_point s = add(p, n, k->hw);
        PCG(CGPathMoveToPoint)(k->out, NULL, s.x, s.y);
        cap(k, p, d); cap(k, p, back);
    } else if (k->cap == 2) {
        pcg_point a = add(add(p, back, k->hw), n, k->hw), b = add(add(p, d, k->hw), n, k->hw),
                  c = add(add(p, d, k->hw), n, -k->hw), e = add(add(p, back, k->hw), n, -k->hw);
        PCG(CGPathMoveToPoint)(k->out, NULL, a.x, a.y);
        line_to(k, b); line_to(k, c); line_to(k, e);
    } else return;
    PCG(CGPathCloseSubpath)(k->out);
}
static void flush(struct stroker *k) {
    sub *u = &k->cur;
    int n = u->n;
    if (!n) {
        if (u->any) point_shape(k, u->start);
    } else if (!u->closed) {
        pcg_point s = add(u->s[0].p0, perp(dir0(&u->s[0])), k->hw);
        PCG(CGPathMoveToPoint)(k->out, NULL, s.x, s.y);
        for (int i = 0; i < n; i++) { edge(k, &u->s[i]); if (i + 1 < n) join(k, &u->s[i], &u->s[i + 1], false); }
        cap(k, u->s[n - 1].p3, dir1(&u->s[n - 1]));
        for (int i = n - 1; i >= 0; i--) {
            seg a = reversed(&u->s[i]);
            edge(k, &a);
            if (i) { seg b = reversed(&u->s[i - 1]); join(k, &a, &b, true); }
        }
        pcg_point back = dir0(&u->s[0]);
        cap(k, u->s[0].p0, pt(-back.x, -back.y));
        PCG(CGPathCloseSubpath)(k->out);
    } else {
        pcg_point s = add(u->s[0].p0, perp(dir0(&u->s[0])), k->hw);
        PCG(CGPathMoveToPoint)(k->out, NULL, s.x, s.y);
        for (int i = 0; i < n; i++) { edge(k, &u->s[i]); join(k, &u->s[i], &u->s[(i + 1) % n], false); }
        PCG(CGPathCloseSubpath)(k->out);
        seg first = reversed(&u->s[0]);
        s = add(first.p3, perp(dir1(&first)), k->hw);
        PCG(CGPathMoveToPoint)(k->out, NULL, s.x, s.y);
        for (int j = 0; j < n; j++) { /* the corner after reversed edge i leads to reversed edge i - 1 */
            int i = (n - j) % n, prev = (i + n - 1) % n;
            seg a = reversed(&u->s[i]), b = reversed(&u->s[prev]);
            join(k, &a, &b, true);
            edge(k, &b);
        }
        PCG(CGPathCloseSubpath)(k->out);
    }
    u->n = 0; u->any = false; u->closed = false;
}
static void push(struct stroker *k, seg s) {
    sub *u = &k->cur;
    u->any = true;
    if (same(s.p0, s.p3) && (s.line || (same(s.c1, s.p0) && same(s.c2, s.p0)))) return;
    if (u->n == u->cap) {
        int c = u->cap ? u->cap * 2 : 16;
        seg *m = realloc(u->s, (size_t)c * sizeof *m);
        if (!m) return;
        u->s = m; u->cap = c;
    }
    u->s[u->n++] = s;
}
static void walk(struct stroker *k, const struct pcg_path *p) {
    pcg_point cur = {0, 0};
    for (int i = 0, j = 0; i < p->n; i++) {
        const pcg_point *q = p->pt + j;
        switch (p->type[i]) {
        case EL_MOVE: flush(k); cur = k->cur.start = q[0]; j += 1; break;
        case EL_LINE: push(k, (seg){cur, cur, q[0], q[0], true}); cur = q[0]; j += 1; break;
        case EL_QUAD: {
            seg s = {cur, {cur.x + 2.0 / 3 * (q[0].x - cur.x), cur.y + 2.0 / 3 * (q[0].y - cur.y)},
                     {q[1].x + 2.0 / 3 * (q[0].x - q[1].x), q[1].y + 2.0 / 3 * (q[0].y - q[1].y)}, q[1], false};
            push(k, s); cur = q[1]; j += 2; break; }
        case EL_CURVE: push(k, (seg){cur, q[0], q[1], q[2], false}); cur = q[2]; j += 3; break;
        default:
            if (!same(cur, k->cur.start)) push(k, (seg){cur, cur, k->cur.start, k->cur.start, true});
            k->cur.closed = true; k->cur.any = true;
            flush(k);
            cur = k->cur.start;
            break;
        }
    }
    flush(k);
}
PCG_EXPORT pcg_path_ref PCG(CGPathCreateCopyByStrokingPath)(pcg_path_ref path, const pcg_affine *transform, pcg_float width, int cap_, int join_, pcg_float miter) {
    PCG_CALL();
    if (!path) return NULL;
    struct stroker k = {PCG(CGPathCreateMutable)(), fabs(width) / 2, miter, cap_, join_, {0}};
    if (!k.out) return NULL;
    walk(&k, (const struct pcg_path *)path);
    free(k.cur.s);
    if (!transform) return k.out;
    pcg_path_ref t = PCG(CGPathCreateMutable)();
    PCG(CGPathAddPath)(t, transform, k.out);
    PCG(CGPathRelease)(k.out);
    return t;
}

/* ---- CGPathCreateCopyByDashingPath ----
 * macOS 26.7.2: the dashes are measured in the path's own space (the transform is applied to the result), in single
 * precision; each subpath starts the pattern again; a closed subpath gives open pieces; curves stay curves; negative
 * lengths count by their size and a dash of length zero is 2^-16 long; a pattern of zeros only gives an empty path.
 * Apple's way of measuring the length of a curve is not reproduced: the cuts on curves differ in the last digits. */
struct dasher { pcg_path_ref out; const pcg_affine *m; const pcg_float *len; size_t count, idx; float remain; bool on, pen; };
typedef struct { pcg_point p[4]; int deg; } piece; /* a line, quadratic or cubic */

static pcg_point bz_at(const piece *s, int from, int deg, double t) { /* de Casteljau */
    pcg_point q[4];
    for (int i = 0; i <= deg; i++) q[i] = s->p[from + i];
    for (int r = deg; r > 0; r--)
        for (int i = 0; i < r; i++) q[i] = pt(q[i].x + (q[i + 1].x - q[i].x) * t, q[i].y + (q[i + 1].y - q[i].y) * t);
    return q[0];
}
/* the part [a, b] of a curve: control point i is the blossom with i arguments b and the others a */
static piece bz_part(const piece *s, double a, double b) {
    piece o = {.deg = s->deg};
    for (int i = 0; i <= s->deg; i++) {
        pcg_point q[4];
        for (int j = 0; j <= s->deg; j++) q[j] = s->p[j];
        for (int r = 0; r < s->deg; r++) {
            double t = r < s->deg - i ? a : b;
            for (int j = 0; j < s->deg - r; j++) q[j] = pt(q[j].x + (q[j + 1].x - q[j].x) * t, q[j].y + (q[j + 1].y - q[j].y) * t);
        }
        o.p[i] = q[0];
    }
    return o;
}
static double bz_length(const piece *s, double t) { /* chords of 64 equal steps, with one Richardson step */
    double fine = 0, coarse = 0;
    pcg_point last = s->p[0], even = s->p[0];
    for (int i = 1; i <= 64; i++) {
        pcg_point q = bz_at(s, 0, s->deg, t * i / 64);
        fine += hypot(q.x - last.x, q.y - last.y); last = q;
        if (i % 2 == 0) { coarse += hypot(q.x - even.x, q.y - even.y); even = q; }
    }
    return fine + (fine - coarse) / 3;
}
static float dash_len(const struct dasher *d) {
    float v = fabsf((float)d->len[d->idx % d->count]);
    return v == 0 && d->on ? 0x1p-16f : v;
}
static void dash_emit(struct dasher *d, const piece *s, float from, float to, float whole) {
    piece o = *s;
    if (s->deg == 1) {
        float ax = (float)s->p[0].x, ay = (float)s->p[0].y, dx = (float)s->p[1].x - ax, dy = (float)s->p[1].y - ay;
        o.p[0] = pt(ax + dx * (from / whole), ay + dy * (from / whole));
        o.p[1] = to >= whole ? s->p[1] : pt((float)(ax + dx * (to / whole)), (float)(ay + dy * (to / whole)));
    } else if (from > 0 || to < whole) {
        double t[2] = {0, 1}, at[2] = {from, to};
        for (int e = 0; e < 2; e++) {
            if (at[e] <= 0) { t[e] = 0; continue; }
            if (at[e] >= whole) { t[e] = 1; continue; }
            double lo = 0, hi = 1;
            for (int i = 0; i < 40; i++) { double mid = (lo + hi) / 2; if (bz_length(s, mid) < at[e]) lo = mid; else hi = mid; }
            t[e] = lo;
        }
        o = bz_part(s, t[0], t[1]);
    }
    if (!d->pen) { PCG(CGPathMoveToPoint)(d->out, d->m, o.p[0].x, o.p[0].y); d->pen = true; }
    if (o.deg == 1) PCG(CGPathAddLineToPoint)(d->out, d->m, o.p[1].x, o.p[1].y);
    else if (o.deg == 2) PCG(CGPathAddQuadCurveToPoint)(d->out, d->m, o.p[1].x, o.p[1].y, o.p[2].x, o.p[2].y);
    else PCG(CGPathAddCurveToPoint)(d->out, d->m, o.p[1].x, o.p[1].y, o.p[2].x, o.p[2].y, o.p[3].x, o.p[3].y);
}
static void dash_next(struct dasher *d) { d->idx++; d->on = !d->on; d->pen = false; d->remain = dash_len(d); }
static void dash_segment(struct dasher *d, const piece *s) {
    float whole = s->deg == 1 ? hypotf((float)s->p[1].x - (float)s->p[0].x, (float)s->p[1].y - (float)s->p[0].y) : (float)bz_length(s, 1);
    if (!(whole > 0) || !isfinite(whole)) return;
    float pos = 0;
    for (int guard = 0; guard < 1000000 && whole - pos > d->remain; guard++) {
        float end = pos + d->remain;
        if (d->on && d->remain > 0) dash_emit(d, s, pos, end, whole);
        else if (d->on && d->pen) dash_emit(d, s, pos, pos + 0x1p-16f, whole); /* a dash that ended on a corner goes on by this */
        if (!(d->on && d->remain == 0x1p-16f)) pos = end; /* a dash of length zero takes no room */
        dash_next(d);
    }
    if (d->on && d->remain > 0) dash_emit(d, s, pos, whole, whole);
    d->remain -= whole - pos;
}
PCG_EXPORT pcg_path_ref PCG(CGPathCreateCopyByDashingPath)(pcg_path_ref path, const pcg_affine *transform, pcg_float phase,
                                                            const pcg_float *lengths, size_t count) {
    PCG_CALL();
    if (!path) return NULL;
    pcg_path_ref out = PCG(CGPathCreateMutable)();
    if (!out) return NULL;
    if (!lengths || !count) { PCG(CGPathAddPath)(out, transform, path); return out; }
    double total = 0;
    for (size_t i = 0; i < count; i++) total += fabs(lengths[i]);
    if (!(total > 0) || !isfinite(total)) return out;
    if (count % 2) total *= 2;
    double ph = fmod(phase, total);
    if (ph < 0) ph += total;
    if (!isfinite(ph)) ph = 0;
    struct dasher d = {out, transform, lengths, count, 0, 0, true, false}, begin;
    d.remain = dash_len(&d);
    for (int guard = 0; ph > 0 && guard < 1000000; guard++) {
        if (ph >= d.remain) { ph -= d.remain; dash_next(&d); }
        else { d.remain -= (float)ph; ph = 0; }
    }
    begin = d;
    const struct pcg_path *p = (const struct pcg_path *)path;
    pcg_point cur = {0, 0}, start = {0, 0};
    for (int i = 0, k = 0; i < p->n; i++) {
        const pcg_point *q = p->pt + k;
        piece s = {{cur}, 0};
        switch (p->type[i]) {
        case EL_MOVE: cur = start = q[0]; k += 1; d = begin; continue;
        case EL_LINE: s.deg = 1; s.p[1] = q[0]; k += 1; break;
        case EL_QUAD: s.deg = 2; s.p[1] = q[0]; s.p[2] = q[1]; k += 2; break;
        case EL_CURVE: s.deg = 3; s.p[1] = q[0]; s.p[2] = q[1]; s.p[3] = q[2]; k += 3; break;
        default: s.deg = 1; s.p[1] = start; break; /* close: an edge back to the start */
        }
        dash_segment(&d, &s);
        cur = s.p[s.deg];
        if (p->type[i] == EL_CLOSE) d = begin;
    }
    return out;
}
