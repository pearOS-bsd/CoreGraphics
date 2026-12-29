/* Dictionary representations of points, sizes and rects, window levels, path applying with a block.  BSD-2-Clause.
 * Behaviour measured on macOS 26.7.2 (test/more.inc, sections "dicts", "levels", "applyblock"). */
#include "pcg_path.h"

#ifdef PCG_USE_CF
static CFDictionaryRef dict_of(int n, const char *const *keys, const pcg_float *v) {
    CFStringRef k[4]; CFNumberRef x[4];
    for (int i = 0; i < n; i++) { k[i] = CFStringCreateWithCString(NULL, keys[i], kCFStringEncodingUTF8); x[i] = CFNumberCreate(NULL, kCFNumberDoubleType, &v[i]); }
    CFDictionaryRef d = CFDictionaryCreate(NULL, (const void **)k, (const void **)x, n, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    for (int i = 0; i < n; i++) { CFRelease(k[i]); CFRelease(x[i]); }
    return d;
}
/* Apple reads the keys one by one and stops at the first that is missing: what was read before stays in the result.
 * (A value that is not a number raises an exception inside Apple's library; here it counts as missing.) */
static bool dict_read(CFDictionaryRef d, int n, const char *const *keys, pcg_float *const *out) {
    if (!d) return false;
    for (int i = 0; i < n; i++) {
        CFStringRef k = CFStringCreateWithCString(NULL, keys[i], kCFStringEncodingUTF8);
        CFTypeRef v = CFDictionaryGetValue(d, k);
        CFRelease(k);
        if (!v || CFGetTypeID(v) != CFNumberGetTypeID()) return false;
        CFNumberGetValue(v, kCFNumberDoubleType, out[i]);
    }
    return true;
}
static const char *const point_keys[] = {"X", "Y"}, *const size_keys[] = {"Width", "Height"}, *const rect_keys[] = {"X", "Y", "Width", "Height"};

PCG_EXPORT pcg_cf PCG(CGPointCreateDictionaryRepresentation)(pcg_point p) { PCG_CALL(); pcg_float v[2] = {p.x, p.y}; return dict_of(2, point_keys, v); }
PCG_EXPORT pcg_cf PCG(CGSizeCreateDictionaryRepresentation)(pcg_size s) { PCG_CALL(); pcg_float v[2] = {s.width, s.height}; return dict_of(2, size_keys, v); }
PCG_EXPORT pcg_cf PCG(CGRectCreateDictionaryRepresentation)(pcg_rect r) {
    PCG_CALL(); pcg_float v[4] = {r.origin.x, r.origin.y, r.size.width, r.size.height}; return dict_of(4, rect_keys, v);
}
PCG_EXPORT bool PCG(CGPointMakeWithDictionaryRepresentation)(pcg_cf d, pcg_point *p) {
    PCG_CALL(); if (!p) return false;
    pcg_float *o[2] = {&p->x, &p->y}; return dict_read(d, 2, point_keys, o);
}
PCG_EXPORT bool PCG(CGSizeMakeWithDictionaryRepresentation)(pcg_cf d, pcg_size *s) {
    PCG_CALL(); if (!s) return false;
    pcg_float *o[2] = {&s->width, &s->height}; return dict_read(d, 2, size_keys, o);
}
PCG_EXPORT bool PCG(CGRectMakeWithDictionaryRepresentation)(pcg_cf d, pcg_rect *r) {
    PCG_CALL(); if (!r) return false;
    pcg_float *o[4] = {&r->origin.x, &r->origin.y, &r->size.width, &r->size.height}; return dict_read(d, 4, rect_keys, o);
}
#else /* the representations are CF dictionaries */
PCG_EXPORT pcg_cf PCG(CGPointCreateDictionaryRepresentation)(pcg_point p) { PCG_CALL(); (void)p; return NULL; }
PCG_EXPORT pcg_cf PCG(CGSizeCreateDictionaryRepresentation)(pcg_size s) { PCG_CALL(); (void)s; return NULL; }
PCG_EXPORT pcg_cf PCG(CGRectCreateDictionaryRepresentation)(pcg_rect r) { PCG_CALL(); (void)r; return NULL; }
PCG_EXPORT bool PCG(CGPointMakeWithDictionaryRepresentation)(pcg_cf d, pcg_point *p) { PCG_CALL(); (void)d; (void)p; return false; }
PCG_EXPORT bool PCG(CGSizeMakeWithDictionaryRepresentation)(pcg_cf d, pcg_size *s) { PCG_CALL(); (void)d; (void)s; return false; }
PCG_EXPORT bool PCG(CGRectMakeWithDictionaryRepresentation)(pcg_cf d, pcg_rect *r) { PCG_CALL(); (void)d; (void)r; return false; }
#endif

/* window levels: CGWindowLevelForKey of every key, read from macOS 26.7.2 */
PCG_EXPORT int32_t PCG(CGWindowLevelForKey)(int32_t key) {
    PCG_CALL();
    static const int32_t level[] = {INT32_MIN, INT32_MIN + 5, INT32_MIN + 25, -20, 0, 3, 3, 20, 24, 25, 8, 101, 500, 1000,
                                    2147483631, 102, 200, 19, INT32_MIN + 45, 2147483630, 1500, 999};
    return key >= 0 && key < (int32_t)(sizeof level / sizeof *level) ? level[key] : 0;
}
PCG_EXPORT int32_t PCG(CGShieldingWindowLevel)(void) { PCG_CALL(); return 2147483628; }

/* a block is a structure whose fourth word is its function: called without needing a blocks compiler */
struct pcg_block { void *isa; int flags, reserved; void (*invoke)(void *block, const pcg_path_element *element); };
static void apply_block(void *info, const pcg_path_element *e) { ((struct pcg_block *)info)->invoke(info, e); }
PCG_EXPORT void PCG(CGPathApplyWithBlock)(pcg_path_ref p, const void *block) { PCG_CALL(); if (p && block) PCG(CGPathApply)(p, (void *)block, apply_block); }
