/* CGGeometry: points, sizes, rects.  BSD-2-Clause.  Behaviour from the public documentation and
 * measured against Apple's (test/slice_test.c, run on a macOS runner by .github/workflows/cg-diff.yml). */
#include "pcg.h"

volatile unsigned long pcg_calls;
PCG_EXPORT volatile unsigned long *const pcg_calls_ptr = &pcg_calls;

#define NULLR ((pcg_rect){{INFINITY, INFINITY}, {0, 0}})

PCG_EXPORT const pcg_point PCG(CGPointZero) = {0, 0};
PCG_EXPORT const pcg_size PCG(CGSizeZero) = {0, 0};
PCG_EXPORT const pcg_rect PCG(CGRectZero) = {{0, 0}, {0, 0}};
PCG_EXPORT const pcg_rect PCG(CGRectNull) = {{INFINITY, INFINITY}, {0, 0}};
PCG_EXPORT const pcg_rect PCG(CGRectInfinite) = {{-DBL_MAX / 2, -DBL_MAX / 2}, {DBL_MAX, DBL_MAX}};

PCG_EXPORT bool PCG(CGPointEqualToPoint)(pcg_point a, pcg_point b) { PCG_CALL(); return a.x == b.x && a.y == b.y; }
PCG_EXPORT bool PCG(CGSizeEqualToSize)(pcg_size a, pcg_size b) { PCG_CALL(); return a.width == b.width && a.height == b.height; }

PCG_EXPORT pcg_rect PCG(CGRectStandardize)(pcg_rect r) {
    PCG_CALL();
    if (r.size.width < 0) { r.origin.x += r.size.width; r.size.width = -r.size.width; }
    if (r.size.height < 0) { r.origin.y += r.size.height; r.size.height = -r.size.height; }
    return r;
}
PCG_EXPORT bool PCG(CGRectIsNull)(pcg_rect r) { PCG_CALL(); return r.origin.x == INFINITY || r.origin.y == INFINITY; }
PCG_EXPORT bool PCG(CGRectIsInfinite)(pcg_rect r) {
    PCG_CALL();
    return r.origin.x == -DBL_MAX / 2 && r.origin.y == -DBL_MAX / 2 && r.size.width == DBL_MAX && r.size.height == DBL_MAX;
}
PCG_EXPORT bool PCG(CGRectIsEmpty)(pcg_rect r) {
    PCG_CALL();
    if (r.origin.x == INFINITY || r.origin.y == INFINITY) return true;
    return r.size.width == 0 || r.size.height == 0;
}
PCG_EXPORT pcg_float PCG(CGRectGetMinX)(pcg_rect r) { PCG_CALL(); return r.size.width < 0 ? r.origin.x + r.size.width : r.origin.x; }
PCG_EXPORT pcg_float PCG(CGRectGetMinY)(pcg_rect r) { PCG_CALL(); return r.size.height < 0 ? r.origin.y + r.size.height : r.origin.y; }
PCG_EXPORT pcg_float PCG(CGRectGetMaxX)(pcg_rect r) { PCG_CALL(); return r.size.width < 0 ? r.origin.x : r.origin.x + r.size.width; }
PCG_EXPORT pcg_float PCG(CGRectGetMaxY)(pcg_rect r) { PCG_CALL(); return r.size.height < 0 ? r.origin.y : r.origin.y + r.size.height; }
PCG_EXPORT pcg_float PCG(CGRectGetMidX)(pcg_rect r) { PCG_CALL(); return r.origin.x + r.size.width * 0.5; }
PCG_EXPORT pcg_float PCG(CGRectGetMidY)(pcg_rect r) { PCG_CALL(); return r.origin.y + r.size.height * 0.5; }
PCG_EXPORT pcg_float PCG(CGRectGetWidth)(pcg_rect r) { PCG_CALL(); return fabs(r.size.width); }
PCG_EXPORT pcg_float PCG(CGRectGetHeight)(pcg_rect r) { PCG_CALL(); return fabs(r.size.height); }

PCG_EXPORT bool PCG(CGRectEqualToRect)(pcg_rect a, pcg_rect b) {
    PCG_CALL();
    a = PCG(CGRectStandardize)(a); b = PCG(CGRectStandardize)(b); /* measured: (10, -5) wide equals its standard form */
    return a.origin.x == b.origin.x && a.origin.y == b.origin.y && a.size.width == b.size.width && a.size.height == b.size.height;
}
PCG_EXPORT pcg_rect PCG(CGRectInset)(pcg_rect r, pcg_float dx, pcg_float dy) {
    PCG_CALL();
    if (PCG(CGRectIsNull)(r)) return r;
    r = PCG(CGRectStandardize)(r);
    r.origin.x += dx; r.origin.y += dy; r.size.width -= 2 * dx; r.size.height -= 2 * dy;
    if (r.size.width < 0 || r.size.height < 0) return NULLR; /* measured: Apple returns CGRectNull */
    return r;
}
PCG_EXPORT pcg_rect PCG(CGRectOffset)(pcg_rect r, pcg_float dx, pcg_float dy) {
    PCG_CALL();
    if (PCG(CGRectIsNull)(r)) return r;
    r = PCG(CGRectStandardize)(r);
    r.origin.x += dx; r.origin.y += dy;
    return r;
}
PCG_EXPORT pcg_rect PCG(CGRectIntegral)(pcg_rect r) {
    PCG_CALL();
    if (PCG(CGRectIsNull)(r)) return r;
    r = PCG(CGRectStandardize)(r);
    pcg_float x0 = floor(r.origin.x), y0 = floor(r.origin.y);
    pcg_float x1 = ceil(r.origin.x + r.size.width), y1 = ceil(r.origin.y + r.size.height);
    return (pcg_rect){{x0, y0}, {x1 - x0, y1 - y0}};
}
PCG_EXPORT pcg_rect PCG(CGRectUnion)(pcg_rect a, pcg_rect b) {
    PCG_CALL();
    if (PCG(CGRectIsNull)(a)) return b;
    if (PCG(CGRectIsNull)(b)) return a;
    pcg_float x0 = fmin(PCG(CGRectGetMinX)(a), PCG(CGRectGetMinX)(b));
    pcg_float y0 = fmin(PCG(CGRectGetMinY)(a), PCG(CGRectGetMinY)(b));
    pcg_float x1 = fmax(PCG(CGRectGetMaxX)(a), PCG(CGRectGetMaxX)(b));
    pcg_float y1 = fmax(PCG(CGRectGetMaxY)(a), PCG(CGRectGetMaxY)(b));
    return (pcg_rect){{x0, y0}, {x1 - x0, y1 - y0}};
}
PCG_EXPORT pcg_rect PCG(CGRectIntersection)(pcg_rect a, pcg_rect b) {
    PCG_CALL();
    if (PCG(CGRectIsNull)(a) || PCG(CGRectIsNull)(b)) return NULLR;
    pcg_float x0 = fmax(PCG(CGRectGetMinX)(a), PCG(CGRectGetMinX)(b));
    pcg_float y0 = fmax(PCG(CGRectGetMinY)(a), PCG(CGRectGetMinY)(b));
    pcg_float x1 = fmin(PCG(CGRectGetMaxX)(a), PCG(CGRectGetMaxX)(b));
    pcg_float y1 = fmin(PCG(CGRectGetMaxY)(a), PCG(CGRectGetMaxY)(b));
    if (x1 < x0 || y1 < y0) return NULLR;
    return (pcg_rect){{x0, y0}, {x1 - x0, y1 - y0}};
}
/* Measured: touching rects do not intersect; an empty rect (or one whose float edges coincide) inside the other does. */
PCG_EXPORT bool PCG(CGRectIntersectsRect)(pcg_rect a, pcg_rect b) {
    PCG_CALL();
    pcg_rect i = PCG(CGRectIntersection)(a, b);
    if (PCG(CGRectIsNull)(i)) return false;
    bool degx = PCG(CGRectGetMinX)(a) == PCG(CGRectGetMaxX)(a) || PCG(CGRectGetMinX)(b) == PCG(CGRectGetMaxX)(b);
    bool degy = PCG(CGRectGetMinY)(a) == PCG(CGRectGetMaxY)(a) || PCG(CGRectGetMinY)(b) == PCG(CGRectGetMaxY)(b);
    return (i.size.width > 0 || degx) && (i.size.height > 0 || degy);
}
PCG_EXPORT bool PCG(CGRectContainsRect)(pcg_rect a, pcg_rect b) {
    PCG_CALL();
    if (PCG(CGRectIsNull)(a)) return false;
    if (PCG(CGRectIsNull)(b)) return true;
    return PCG(CGRectGetMinX)(b) >= PCG(CGRectGetMinX)(a) && PCG(CGRectGetMaxX)(b) <= PCG(CGRectGetMaxX)(a) &&
           PCG(CGRectGetMinY)(b) >= PCG(CGRectGetMinY)(a) && PCG(CGRectGetMaxY)(b) <= PCG(CGRectGetMaxY)(a);
}
PCG_EXPORT bool PCG(CGRectContainsPoint)(pcg_rect r, pcg_point p) {
    PCG_CALL();
    if (PCG(CGRectIsNull)(r)) return false;
    return p.x >= PCG(CGRectGetMinX)(r) && p.x < PCG(CGRectGetMaxX)(r) && p.y >= PCG(CGRectGetMinY)(r) && p.y < PCG(CGRectGetMaxY)(r);
}
PCG_EXPORT void PCG(CGRectDivide)(pcg_rect rect, pcg_rect *slice, pcg_rect *remainder, pcg_float amount, pcg_rect_edge edge) {
    PCG_CALL();
    pcg_rect r = PCG(CGRectStandardize)(rect), s = r, rem = r;
    if (PCG(CGRectIsNull)(rect)) { *slice = NULLR; *remainder = NULLR; return; }
    if (amount < 0) amount = 0; /* measured: a negative amount gives an empty slice */
    switch (edge) {
    case PCG_MIN_X_EDGE:
        if (amount > r.size.width) amount = r.size.width;
        s.size.width = amount; rem.origin.x += amount; rem.size.width -= amount; break;
    case PCG_MIN_Y_EDGE:
        if (amount > r.size.height) amount = r.size.height;
        s.size.height = amount; rem.origin.y += amount; rem.size.height -= amount; break;
    case PCG_MAX_X_EDGE:
        if (amount > r.size.width) amount = r.size.width;
        s.origin.x += r.size.width - amount; s.size.width = amount; rem.size.width -= amount; break;
    default:
        if (amount > r.size.height) amount = r.size.height;
        s.origin.y += r.size.height - amount; s.size.height = amount; rem.size.height -= amount; break;
    }
    *slice = s; *remainder = rem;
}
PCG_EXPORT pcg_point PCG(CGPointMake)(pcg_float x, pcg_float y) { return (pcg_point){x, y}; }
PCG_EXPORT pcg_size PCG(CGSizeMake)(pcg_float w, pcg_float h) { return (pcg_size){w, h}; }
PCG_EXPORT pcg_rect PCG(CGRectMake)(pcg_float x, pcg_float y, pcg_float w, pcg_float h) { return (pcg_rect){{x, y}, {w, h}}; }
PCG_EXPORT pcg_vector PCG(CGVectorMake)(pcg_float dx, pcg_float dy) { return (pcg_vector){dx, dy}; }
