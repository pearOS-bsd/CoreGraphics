/* CGRegion and the CGSRegion calls over it: areas made of whole-pixel rectangles, what windows and damage are
 * described with.  BSD-2-Clause.
 *
 * The shape is the one of macOS 26.7.2 (read with CGSGetRegionData, the bytes that go to the window server): 32 bit
 * words, records { y, n, x0, x1, ... } where n counts the record's words, each valid from its y down to the next
 * record's y; the first record is { INT32_MIN, 2 } (nothing), a last { y, 2 } closes the area, then INT32_MAX.
 * A rectangle becomes floor(x + 1/256) to ceil(x + width - 1/256); with a side under 1/128 it is floor(x) to
 * ceil(x + width) (_rect_to_bounds of CoreGraphics). */
#include "pcg_obj.h"
#include <limits.h>

struct pcg_region { PCG_OBJ_HEAD int32_t *s; size_t n, cap; };
typedef pcg_region_ref region;

static void reg_fin(void *o) { free(((region)o)->s); }
static bool reg_eq(const void *a, const void *b) {
    const struct pcg_region *x = a, *y = b;
    return x->n == y->n && !memcmp(x->s, y->s, x->n * 4);
}
static void reg_init(void) { pcg_obj_class(PCG_CLS_REGION, "CGRegion", reg_fin, reg_eq); }

static region reg_new(void) {
    reg_init();
    region r = pcg_obj_new(PCG_CLS_REGION, sizeof *r);
    return r;
}
static bool put(region r, int32_t v) {
    if (r->n == r->cap) {
        size_t cap = r->cap ? r->cap * 2 : 16;
        int32_t *s = realloc(r->s, cap * 4);
        if (!s) return false;
        r->s = s; r->cap = cap;
    }
    r->s[r->n++] = v;
    return true;
}

/* one band sweep does every set operation: op is the truth table, bit (2*inA + inB) */
enum { OP_UNION = 0xe, OP_INTERSECT = 0x8, OP_DIFF = 0x4, OP_XOR = 0x6 };

static const int32_t nothing[] = { INT32_MIN, 2, INT32_MAX };

static region combine_shapes(const int32_t *a, const int32_t *b, int op) {
    region out = reg_new();
    if (!out) return NULL;
    size_t last = 0; /* the previous record in out */
    put(out, INT32_MIN); put(out, 2);
    const int32_t *ra = a, *rb = b; /* the records in force */
    for (;;) {
        int32_t ya = ra[ra[1]], yb = rb[rb[1]], y = ya < yb ? ya : yb;
        if (y == INT32_MAX) break;
        if (ya == y) ra += ra[1];
        if (yb == y) rb += rb[1];
        size_t start = out->n;
        put(out, y); put(out, 0);
        int ia = 2, ib = 2, ina = 0, inb = 0, in = 0;
        while (ia < ra[1] || ib < rb[1]) {
            int32_t xa = ia < ra[1] ? ra[ia] : INT32_MAX, xb = ib < rb[1] ? rb[ib] : INT32_MAX, x = xa < xb ? xa : xb;
            if (ia < ra[1] && xa == x) { ina ^= 1; ia++; }
            if (ib < rb[1] && xb == x) { inb ^= 1; ib++; }
            int now = op >> (2 * ina + inb) & 1;
            if (now != in) { put(out, x); in = now; }
        }
        out->s[start + 1] = (int32_t)(out->n - start);
        /* a record that repeats the spans above it is left out */
        if (out->s[start + 1] == out->s[last + 1] && !memcmp(out->s + start + 2, out->s + last + 2, (size_t)(out->s[last + 1] - 2) * 4))
            out->n = start;
        else
            last = start;
    }
    put(out, INT32_MAX);
    return out;
}
/* macOS quirk: an offset empty region is { INT32_MIN, 4, dx, dy, INT32_MAX }, whose bounding box is at (dx, dy) */
static bool moved_empty(const struct pcg_region *r) { return r->n == 5 && r->s[1] == 4; }
static const int32_t *shape(region r) { return r && !moved_empty(r) ? r->s : nothing; }
static region combine(region a, region b, int op) { return combine_shapes(shape(a), shape(b), op); }

/* the words of the shape of one rectangle; false: the rectangle is empty; -1: it does not fit 32 bits */
static int rect_words(pcg_rect r, int32_t w[4]) {
    double v[2][2] = {{r.origin.x, r.size.width}, {r.origin.y, r.size.height}};
    if (isinf(r.origin.x) || isinf(r.origin.y)) return 0;
    for (int i = 0; i < 2; i++)
        if (v[i][1] < 0) { v[i][0] += v[i][1]; v[i][1] = -v[i][1]; }
    /* a side thinner than 1/128 turns the tolerance off, for both sides */
    bool thin = !(v[0][1] >= 1.0 / 128 && v[1][1] >= 1.0 / 128);
    for (int i = 0; i < 2; i++) {
        double o = v[i][0], s = v[i][1];
        double lo = floor(thin ? o : o + 1.0 / 256), hi = ceil(thin ? o + s : o + 1.0 / 256 + (s - 1.0 / 128));
        if (!(lo > INT32_MIN && hi < INT32_MAX)) return -1;
        if (hi <= lo) return 0;
        w[i * 2] = (int32_t)lo; w[i * 2 + 1] = (int32_t)hi;
    }
    return 1;
}
static region rect_region(pcg_rect r) {
    int32_t w[4];
    int k = rect_words(r, w);
    if (k < 0) return NULL;
    if (!k) return combine(NULL, NULL, OP_UNION);
    int32_t s[] = { INT32_MIN, 2, w[2], 4, w[0], w[1], w[3], 2, INT32_MAX };
    return combine_shapes(s, nothing, OP_UNION);
}

/* is the shape a well formed one of at most len words */
static bool valid(const int32_t *s, size_t len) {
    if (len < 3 || s[0] != INT32_MIN || s[1] != 2) return false;
    size_t i = 0;
    int32_t y = INT32_MIN;
    while (i < len && s[i] != INT32_MAX) {
        if ((i && s[i] <= y) || i + 1 >= len || s[i + 1] < 2 || s[i + 1] & 1 || (size_t)s[i + 1] > len - i) return false;
        for (int k = 3; k < s[i + 1]; k++) if (s[i + k] <= s[i + k - 1]) return false;
        y = s[i];
        i += (size_t)s[i + 1];
    }
    return i + 1 == len;
}
static region from_bytes(const void *bytes, size_t len) {
    if (!bytes || len % 4) return NULL;
    int32_t *s = malloc(len ? len : 4);
    if (!s) return NULL;
    memcpy(s, bytes, len);
    region r = valid(s, len / 4) ? reg_new() : NULL;
    if (r) { r->s = s; r->n = r->cap = len / 4; } else free(s);
    return r;
}

/* rectangles, top to bottom, left to right; *i starts at 0 */
struct walk { size_t i; int x; };
static bool next_rect(const int32_t *s, struct walk *w, pcg_rect *out) {
    while (s[w->i] != INT32_MAX) {
        const int32_t *rec = s + w->i;
        if (w->x + 3 < rec[1]) {
            *out = (pcg_rect){{ rec[2 + w->x], rec[0] }, { (double)rec[3 + w->x] - rec[2 + w->x], (double)rec[rec[1]] - rec[0] }};
            w->x += 2;
            return true;
        }
        w->i += (size_t)rec[1];
        w->x = 0;
    }
    return false;
}
static pcg_rect bounds(region r) {
    struct walk w = { 0, 0 };
    pcg_rect q;
    double x0 = INFINITY, y0 = INFINITY, x1 = -INFINITY, y1 = -INFINITY;
    if (r && moved_empty(r)) return (pcg_rect){{ r->s[2], r->s[3] }, { 0, 0 }};
    while (r && next_rect(r->s, &w, &q)) {
        x0 = fmin(x0, q.origin.x); y0 = fmin(y0, q.origin.y);
        x1 = fmax(x1, q.origin.x + q.size.width); y1 = fmax(y1, q.origin.y + q.size.height);
    }
    return x1 > x0 ? (pcg_rect){{ x0, y0 }, { x1 - x0, y1 - y0 }} : (pcg_rect){{ 0, 0 }, { 0, 0 }};
}
static bool empty(region r) { return !r || r->n == 3 || moved_empty(r); }
static bool is_rect(region r) { return empty(r) || (r->n == 9 && r->s[3] == 4 && r->s[7] == 2); }
static region offset(region r, double dx, double dy) {
    if (!r) return NULL;
    region o = from_bytes(r->s, r->n * 4);
    if (!o) return NULL;
    int32_t x = (int32_t)floor(dx), y = (int32_t)floor(dy);
    if (empty(r) && (x || y)) {
        int32_t moved[] = { INT32_MIN, 4, x, y, INT32_MAX };
        o->n = 0;
        for (int i = 0; i < 5; i++) put(o, moved[i]);
        return o;
    }
    for (size_t i = 2; i + 1 < o->n;) {
        o->s[i] += y;
        int32_t n = o->s[i + 1];
        for (int k = 2; k < n; k++) o->s[i + k] += x;
        i += (size_t)n;
    }
    return o;
}
static bool contains_point(region r, pcg_point p) {
    struct walk w = { 0, 0 };
    pcg_rect q;
    while (r && next_rect(r->s, &w, &q))
        if (p.x >= q.origin.x && p.x < q.origin.x + q.size.width && p.y >= q.origin.y && p.y < q.origin.y + q.size.height) return true;
    return false;
}
/* is every pixel of b in a (op = diff), does a pixel belong to both (op = intersect) */
static bool any(region a, region b, int op) {
    region c = combine(a, b, op);
    bool some = c && !empty(c);
    pcg_obj_release(c);
    return some;
}
static bool any_rect(region a, pcg_rect r, int op, bool swap) {
    region b = rect_region(r);
    bool some = swap ? any(b, a, op) : any(a, b, op);
    pcg_obj_release(b);
    return some;
}

/* nothing is not inside anything */
static bool contains_rect(region r, pcg_rect q) {
    region b = rect_region(q);
    bool in = b && !empty(b) && !any(b, r, OP_DIFF);
    pcg_obj_release(b);
    return in;
}

/* ---- CGRegion ---- */
PCG_EXPORT pcg_region_ref PCG(CGRegionCreateEmptyRegion)(void) { PCG_CALL(); return combine(NULL, NULL, OP_UNION); }
PCG_EXPORT pcg_region_ref PCG(CGRegionCreateWithRect)(pcg_rect r) { PCG_CALL(); return rect_region(r); }
PCG_EXPORT pcg_region_ref PCG(CGRegionCreateWithRects)(const pcg_rect *rects, size_t count) {
    PCG_CALL();
    region sum = combine(NULL, NULL, OP_UNION);
    for (size_t i = 0; rects && i < count && sum; i++) {
        region one = rect_region(rects[i]), next = combine(sum, one, OP_UNION);
        pcg_obj_release(one); pcg_obj_release(sum);
        sum = next;
    }
    return sum;
}
PCG_EXPORT pcg_region_ref PCG(CGRegionRetain)(pcg_region_ref r) { PCG_CALL(); return pcg_obj_retain(r); }
PCG_EXPORT void PCG(CGRegionRelease)(pcg_region_ref r) { PCG_CALL(); pcg_obj_release(r); }
PCG_EXPORT unsigned long PCG(CGRegionGetTypeID)(void) { PCG_CALL(); reg_init(); return pcg_obj_typeid(PCG_CLS_REGION); }
PCG_EXPORT pcg_region_ref PCG(CGRegionCreateCopy)(pcg_region_ref r) { PCG_CALL(); return r ? from_bytes(r->s, r->n * 4) : NULL; }
PCG_EXPORT bool PCG(CGRegionIsValid)(pcg_region_ref r) { PCG_CALL(); return !r || valid(r->s, r->n); }
PCG_EXPORT bool PCG(CGRegionIsEmpty)(pcg_region_ref r) { PCG_CALL(); return empty(r); }
/* also answers the rectangle itself when asked for (an empty region: zero) */
PCG_EXPORT bool PCG(CGRegionIsRect)(pcg_region_ref r, pcg_rect *rect) {
    PCG_CALL();
    if (!is_rect(r)) return false;
    if (rect) *rect = bounds(r);
    return true;
}
PCG_EXPORT bool PCG(CGRegionEqualToRegion)(pcg_region_ref a, pcg_region_ref b) { PCG_CALL(); return a && b ? reg_eq(a, b) : a == b; }
PCG_EXPORT pcg_rect PCG(CGRegionGetBoundingBox)(pcg_region_ref r) { PCG_CALL(); return bounds(r); }
PCG_EXPORT pcg_region_ref PCG(CGRegionCreateUnionWithRegion)(pcg_region_ref a, pcg_region_ref b) { PCG_CALL(); return combine(a, b, OP_UNION); }
PCG_EXPORT pcg_region_ref PCG(CGRegionCreateIntersectionWithRegion)(pcg_region_ref a, pcg_region_ref b) { PCG_CALL(); return combine(a, b, OP_INTERSECT); }
PCG_EXPORT pcg_region_ref PCG(CGRegionCreateDifferenceWithRegion)(pcg_region_ref a, pcg_region_ref b) { PCG_CALL(); return combine(a, b, OP_DIFF); }
PCG_EXPORT pcg_region_ref PCG(CGRegionCreateXORWithRegion)(pcg_region_ref a, pcg_region_ref b) { PCG_CALL(); return combine(a, b, OP_XOR); }
PCG_EXPORT pcg_region_ref PCG(CGRegionCreateUnionWithRect)(pcg_region_ref a, pcg_rect r) {
    PCG_CALL();
    region b = rect_region(r), c = combine(a, b, OP_UNION);
    pcg_obj_release(b);
    return c;
}
PCG_EXPORT pcg_region_ref PCG(CGRegionCreateIntersectionWithRect)(pcg_region_ref a, pcg_rect r) {
    PCG_CALL();
    region b = rect_region(r), c = combine(a, b, OP_INTERSECT);
    pcg_obj_release(b);
    return c;
}
PCG_EXPORT pcg_region_ref PCG(CGRegionCreateWithOffset)(pcg_region_ref r, double dx, double dy) { PCG_CALL(); return offset(r, dx, dy); }
PCG_EXPORT bool PCG(CGRegionContainsPoint)(pcg_region_ref r, pcg_point p) { PCG_CALL(); return contains_point(r, p); }
PCG_EXPORT bool PCG(CGRegionContainsRect)(pcg_region_ref r, pcg_rect q) { PCG_CALL(); return r && contains_rect(r, q); }
PCG_EXPORT bool PCG(CGRegionContainsRegion)(pcg_region_ref a, pcg_region_ref b) { PCG_CALL(); return a && b && !empty(b) && !any(b, a, OP_DIFF); }
PCG_EXPORT bool PCG(CGRegionIntersectsRect)(pcg_region_ref r, pcg_rect q) { PCG_CALL(); return r && any_rect(r, q, OP_INTERSECT, false); }
PCG_EXPORT bool PCG(CGRegionIntersectsRegion)(pcg_region_ref a, pcg_region_ref b) { PCG_CALL(); return a && b && any(a, b, OP_INTERSECT); }
PCG_EXPORT const void * PCG(CGRegionGetDataBytePtr)(pcg_region_ref r) { PCG_CALL(); return r ? r->s : NULL; }
PCG_EXPORT size_t PCG(CGRegionGetDataLength)(pcg_region_ref r) { PCG_CALL(); return r ? r->n * 4 : 0; }
#ifdef PCG_HAVE_CF
PCG_EXPORT pcg_cf PCG(CGRegionCopyData)(pcg_region_ref r) { PCG_CALL(); return r ? CFDataCreate(NULL, (const UInt8 *)r->s, (CFIndex)(r->n * 4)) : NULL; }
PCG_EXPORT pcg_region_ref PCG(CGRegionCreateWithData)(pcg_cf d) { PCG_CALL(); return d ? from_bytes(CFDataGetBytePtr(d), (size_t)CFDataGetLength(d)) : NULL; }
#endif

struct pcg_region_enum { region r; struct walk w; pcg_rect rect; };
static struct pcg_region_enum *enum_new(region r) {
    if (!r) return NULL;
    struct pcg_region_enum *e = calloc(1, sizeof *e);
    if (e) e->r = pcg_obj_retain(r);
    return e;
}
static pcg_rect *enum_next(struct pcg_region_enum *e) { return e && next_rect(shape(e->r), &e->w, &e->rect) ? &e->rect : NULL; }
static void enum_free(struct pcg_region_enum *e) { if (e) { pcg_obj_release(e->r); free(e); } }

PCG_EXPORT struct pcg_region_enum * PCG(CGRegionEnumeratorCreate)(pcg_region_ref r) { PCG_CALL(); return enum_new(r); }
PCG_EXPORT pcg_rect * PCG(CGRegionEnumeratorGetNextRect)(struct pcg_region_enum *e) { PCG_CALL(); return enum_next(e); }
PCG_EXPORT void PCG(CGRegionEnumeratorRelease)(struct pcg_region_enum *e) { PCG_CALL(); enum_free(e); }

/* the walk AppKit uses: a value, rectangle by rectangle as x0, y0, x1, y1, no allocation */
PCG_EXPORT pcg_region_fwd PCG(CGRegionForwardEnumeratorMake)(pcg_region_ref r) {
    PCG_CALL();
    pcg_region_fwd e = {0};
    const int32_t *s = r ? shape(r) : NULL;
    if (s && s[s[1]] != INT32_MAX) { e.band = s; e.next = s + s[1]; }
    return e;
}
PCG_EXPORT bool PCG(CGRegionForwardEnumeratorGetNextBounds)(pcg_region_fwd *e, int *x0, int *y0, int *x1, int *y1) {
    PCG_CALL();
    if (!e || !e->band) return false;
    while (!e->left) {
        const int32_t *after = e->next + e->next[1];
        if (*after == INT32_MAX) { e->next = after; e->band = NULL; return false; }
        int n = e->next[1] - 2;
        if (n) { e->band = e->next; e->left = n; }
        e->next = after;
    }
    *x0 = e->next[-e->left]; *x1 = e->next[1 - e->left];
    *y0 = e->band[0]; *y1 = e->next[0];
    e->left -= 2;
    return true;
}

/* ---- CGSRegion: the same objects, answers as CGError (0, 1000 failure, 1001 bad argument) ---- */
static int give(region r, region *out) { *out = r; return r ? 0 : 1000; }
#define OUT_OR_BAD if (!out) return 1001

PCG_EXPORT int PCG(CGSNewEmptyRegion)(pcg_region_ref *out) { PCG_CALL(); OUT_OR_BAD; return give(combine(NULL, NULL, OP_UNION), out); }
PCG_EXPORT int PCG(CGSNewRegionWithRect)(const pcg_rect *r, pcg_region_ref *out) {
    PCG_CALL(); OUT_OR_BAD;
    return give(r ? rect_region(*r) : combine(NULL, NULL, OP_UNION), out);
}
PCG_EXPORT int PCG(CGSNewRegionWithRectList)(const pcg_rect *rects, int count, pcg_region_ref *out) {
    PCG_CALL(); OUT_OR_BAD;
    return give(PCG(CGRegionCreateWithRects)(rects, count > 0 ? (size_t)count : 0), out);
}
PCG_EXPORT int PCG(CGSNewRegionWithData)(const void *bytes, uint32_t len, pcg_region_ref *out) {
    PCG_CALL(); OUT_OR_BAD;
    *out = NULL;
    if (!bytes || !len) return 1001;
    return give(from_bytes(bytes, len), out);
}
PCG_EXPORT int PCG(CGSGetRegionData)(pcg_region_ref r, const void **bytes, int *len) {
    PCG_CALL();
    if (bytes) *bytes = NULL;
    if (len) *len = 0;
    if (!bytes || !len || !r) return 1001;
    *bytes = r->s; *len = (int)(r->n * 4);
    return 0;
}
PCG_EXPORT int PCG(CGSReleaseRegion)(pcg_region_ref r) { PCG_CALL(); pcg_obj_release(r); return 0; }
PCG_EXPORT void PCG(CGSRegionRelease)(pcg_region_ref r) { PCG_CALL(); pcg_obj_release(r); }
PCG_EXPORT pcg_region_ref PCG(CGSRegionRetain)(pcg_region_ref r) { PCG_CALL(); return pcg_obj_retain(r); }
PCG_EXPORT int PCG(CGSCopyRegion)(pcg_region_ref r, pcg_region_ref *out) { PCG_CALL(); OUT_OR_BAD; *out = NULL; return r ? give(from_bytes(r->s, r->n * 4), out) : 1001; }
PCG_EXPORT int PCG(CGSUnionRegion)(pcg_region_ref a, pcg_region_ref b, pcg_region_ref *out) { PCG_CALL(); OUT_OR_BAD; return give(combine(a, b, OP_UNION), out); }
PCG_EXPORT int PCG(CGSDiffRegion)(pcg_region_ref a, pcg_region_ref b, pcg_region_ref *out) { PCG_CALL(); OUT_OR_BAD; return give(combine(a, b, OP_DIFF), out); }
PCG_EXPORT int PCG(CGSUnionRegionWithRect)(pcg_region_ref a, const pcg_rect *r, pcg_region_ref *out) {
    PCG_CALL(); OUT_OR_BAD;
    if (!r) return 1001;
    return give(PCG(CGRegionCreateUnionWithRect)(a, *r), out);
}
PCG_EXPORT int PCG(CGSIntersectRegionWithRect)(pcg_region_ref a, const pcg_rect *r, pcg_region_ref *out) {
    PCG_CALL(); OUT_OR_BAD;
    if (!r) return 1001;
    return give(PCG(CGRegionCreateIntersectionWithRect)(a, *r), out);
}
PCG_EXPORT int PCG(CGSOffsetRegion)(pcg_region_ref r, float dx, float dy, pcg_region_ref *out) {
    PCG_CALL(); OUT_OR_BAD;
    if (!r) { *out = NULL; return 1001; }
    return give(offset(r, dx, dy), out);
}
PCG_EXPORT int PCG(CGSGetRegionBounds)(pcg_region_ref r, pcg_rect *out) { PCG_CALL(); OUT_OR_BAD; *out = bounds(r); return 0; }
PCG_EXPORT bool PCG(CGSRegionIsEmpty)(pcg_region_ref r) { PCG_CALL(); return empty(r); }
PCG_EXPORT bool PCG(CGSRegionsEqual)(pcg_region_ref a, pcg_region_ref b) { PCG_CALL(); return a && b ? reg_eq(a, b) : a == b; }
PCG_EXPORT bool PCG(CGSPointInRegion)(pcg_region_ref r, const pcg_point *p) { PCG_CALL(); return p && contains_point(r, *p); }
PCG_EXPORT bool PCG(CGSRectInRegion)(pcg_region_ref r, const pcg_rect *q) { PCG_CALL(); return r && q && contains_rect(r, *q); }
PCG_EXPORT bool PCG(CGSRegionIntersectsRect)(pcg_region_ref r, const pcg_rect *q) { PCG_CALL(); return r && q && any_rect(r, *q, OP_INTERSECT, false); }
PCG_EXPORT bool PCG(CGSRegionIntersectsRegion)(pcg_region_ref a, pcg_region_ref b) { PCG_CALL(); return a && b && any(a, b, OP_INTERSECT); }
PCG_EXPORT struct pcg_region_enum * PCG(CGSRegionEnumerator)(pcg_region_ref r) { PCG_CALL(); return enum_new(r); }
PCG_EXPORT pcg_rect * PCG(CGSNextRect)(struct pcg_region_enum *e) { PCG_CALL(); return enum_next(e); }
PCG_EXPORT void PCG(CGSReleaseRegionEnumerator)(struct pcg_region_enum *e) { PCG_CALL(); enum_free(e); }
