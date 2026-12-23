/* CGAffineTransform.  BSD-2-Clause.  Row-vector convention: x' = a*x + c*y + tx, y' = b*x + d*y + ty. */
#include "pcg.h"

PCG_EXPORT const pcg_affine PCG(CGAffineTransformIdentity) = {1, 0, 0, 1, 0, 0};

PCG_EXPORT pcg_affine PCG(CGAffineTransformMake)(pcg_float a, pcg_float b, pcg_float c, pcg_float d, pcg_float tx, pcg_float ty) {
    PCG_CALL(); return (pcg_affine){a, b, c, d, tx, ty};
}
PCG_EXPORT pcg_affine PCG(CGAffineTransformMakeTranslation)(pcg_float tx, pcg_float ty) { PCG_CALL(); return (pcg_affine){1, 0, 0, 1, tx, ty}; }
PCG_EXPORT pcg_affine PCG(CGAffineTransformMakeScale)(pcg_float sx, pcg_float sy) { PCG_CALL(); return (pcg_affine){sx, 0, 0, sy, 0, 0}; }
PCG_EXPORT pcg_affine PCG(CGAffineTransformMakeRotation)(pcg_float angle) {
    PCG_CALL();
    pcg_float s = sin(angle), c = cos(angle);
    return (pcg_affine){c, s, -s, c, 0, 0};
}
PCG_EXPORT bool PCG(CGAffineTransformIsIdentity)(pcg_affine t) {
    PCG_CALL(); return t.a == 1 && t.b == 0 && t.c == 0 && t.d == 1 && t.tx == 0 && t.ty == 0;
}
PCG_EXPORT bool PCG(CGAffineTransformEqualToTransform)(pcg_affine s, pcg_affine t) {
    PCG_CALL(); return s.a == t.a && s.b == t.b && s.c == t.c && s.d == t.d && s.tx == t.tx && s.ty == t.ty;
}
PCG_EXPORT pcg_affine PCG(CGAffineTransformConcat)(pcg_affine t1, pcg_affine t2) {
    PCG_CALL();
    return (pcg_affine){
        t1.a * t2.a + t1.b * t2.c,
        t1.a * t2.b + t1.b * t2.d,
        t1.c * t2.a + t1.d * t2.c,
        t1.c * t2.b + t1.d * t2.d,
        t1.tx * t2.a + t1.ty * t2.c + t2.tx,
        t1.tx * t2.b + t1.ty * t2.d + t2.ty};
}
/* Apple evaluates these as t.tx + tx*a + ty*c left to right with fused multiply-add on arm64; the same source
 * expression compiled by clang with default contraction gives the same bits. */
PCG_EXPORT pcg_affine PCG(CGAffineTransformTranslate)(pcg_affine t, pcg_float tx, pcg_float ty) {
    PCG_CALL();
    pcg_affine r = t;
    r.tx = t.tx + tx * t.a + ty * t.c;
    r.ty = t.ty + tx * t.b + ty * t.d;
    return r;
}
PCG_EXPORT pcg_affine PCG(CGAffineTransformScale)(pcg_affine t, pcg_float sx, pcg_float sy) {
    PCG_CALL(); return PCG(CGAffineTransformConcat)((pcg_affine){sx, 0, 0, sy, 0, 0}, t);
}
PCG_EXPORT pcg_affine PCG(CGAffineTransformRotate)(pcg_affine t, pcg_float angle) {
    PCG_CALL(); return PCG(CGAffineTransformConcat)(PCG(CGAffineTransformMakeRotation)(angle), t);
}
PCG_EXPORT pcg_affine PCG(CGAffineTransformInvert)(pcg_affine t) {
    PCG_CALL();
    pcg_float det = t.a * t.d - t.b * t.c;
    if (det == 0) return t;
    pcg_float inv = 1 / det; /* measured: multiply by the reciprocal, not divide (1e-10 scale, 1e-160 scale cases) */
    pcg_affine r = {t.d * inv, -t.b * inv, -t.c * inv, t.a * inv, 0, 0};
    r.tx = -(t.tx * r.a + t.ty * r.c);
    r.ty = -(t.tx * r.b + t.ty * r.d);
    return r;
}
PCG_EXPORT pcg_point PCG(CGPointApplyAffineTransform)(pcg_point p, pcg_affine t) {
    PCG_CALL(); return (pcg_point){t.a * p.x + t.c * p.y + t.tx, t.b * p.x + t.d * p.y + t.ty};
}
PCG_EXPORT pcg_size PCG(CGSizeApplyAffineTransform)(pcg_size s, pcg_affine t) {
    PCG_CALL(); return (pcg_size){t.a * s.width + t.c * s.height, t.b * s.width + t.d * s.height};
}
PCG_EXPORT pcg_rect PCG(CGRectApplyAffineTransform)(pcg_rect r, pcg_affine t) {
    PCG_CALL();
    if (PCG(CGRectIsNull)(r) || PCG(CGRectIsInfinite)(r)) return r; /* measured: infinite stays infinite */
    pcg_rect s = PCG(CGRectStandardize)(r);
    pcg_float x0 = s.origin.x, y0 = s.origin.y, x1 = x0 + s.size.width, y1 = y0 + s.size.height;
    pcg_point p[4] = {{x0, y0}, {x1, y0}, {x0, y1}, {x1, y1}};
    pcg_float minx = INFINITY, miny = INFINITY, maxx = -INFINITY, maxy = -INFINITY;
    for (int i = 0; i < 4; i++) {
        pcg_point q = PCG(CGPointApplyAffineTransform)(p[i], t);
        if (q.x < minx) minx = q.x;
        if (q.x > maxx) maxx = q.x;
        if (q.y < miny) miny = q.y;
        if (q.y > maxy) maxy = q.y;
    }
    return (pcg_rect){{minx, miny}, {maxx - minx, maxy - miny}};
}
