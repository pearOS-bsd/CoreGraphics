/* Calls Apple's apps and frameworks make that no public header has (or only a newer one).  BSD-2-Clause.
 * Read from CoreGraphics of macOS 26.7.2 with Zword. */
#include <stdlib.h>
#include <string.h>
#include "pcg_image.h"

PCG_EXPORT bool PCG(CGAffineTransformIsRectilinear)(pcg_affine t) {
    PCG_CALL(); return (t.b == 0 && t.c == 0) || (t.a == 0 && t.d == 0);
}
PCG_EXPORT bool PCG(CGAffineTransformIsSingular)(pcg_affine t) { PCG_CALL(); return t.a * t.d - t.b * t.c == 0; }
PCG_EXPORT pcg_rect PCG(CGRectApplyInverseAffineTransform)(pcg_rect r, pcg_affine t) {
    PCG_CALL(); return PCG(CGRectApplyAffineTransform)(r, PCG(CGAffineTransformInvert)(t));
}

/* The shape of a window for the window server: a count of regions and two arrays, in one block of 0x200 bytes. */
struct pcg_bounding_shape { long capacity; int count; char pad[4]; void *first, *second; char room[0x200 - 32]; };
PCG_EXPORT struct pcg_bounding_shape *PCG(CGSBoundingShapeCreate)(void) {
    PCG_CALL();
    struct pcg_bounding_shape *s = calloc(1, sizeof *s);
    if (s) { s->capacity = 8; s->first = (char *)s + 0x20; s->second = (char *)s + 0xa0; }
    return s;
}
PCG_EXPORT void PCG(CGSBoundingShapeRelease)(struct pcg_bounding_shape *s) { PCG_CALL(); free(s); }

#ifdef PCG_HAVE_CF
/* values a program hangs on an image */
PCG_EXPORT void PCG(CGImageSetProperty)(pcg_image_ref im, pcg_cf key, pcg_cf value) {
    PCG_CALL();
    if (!im || !key || !value) return;
    if (!im->props) im->props = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue((CFMutableDictionaryRef)im->props, key, value);
}
PCG_EXPORT pcg_cf PCG(CGImageGetProperty)(pcg_image_ref im, pcg_cf key) {
    PCG_CALL(); return im && key && im->props ? CFDictionaryGetValue((CFDictionaryRef)im->props, key) : NULL;
}
#endif
