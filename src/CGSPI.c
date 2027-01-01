/* Calls of CoreGraphics without a public header that programs of the Mac import: state of a context, small helpers.
 * Signatures and values read from macOS 26.7.2.  BSD-2-Clause. */
#include <math.h>
#include <string.h>
#include "pcg_ctx.h"
#include "pcg_image.h"
#include "pcg_profile.h"

/* a blend mode is stored as a composite operation (the numbering of NSCompositingOperation); the table of both */
static const signed char composite_of_blend[28] = {2, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27,
                                                    0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
PCG_EXPORT void PCG(CGContextSetCompositeOperation)(pcg_context_ref c, int op) {
    PCG_CALL();
    if (!c || op < 0 || op > 27) return;
    for (int m = 0; m < 28; m++)
        if (composite_of_blend[m] == op) c->gs->blend = m;
}
PCG_EXPORT int PCG(CGContextGetCompositeOperation)(pcg_context_ref c) {
    PCG_CALL(); return c && c->gs->blend >= 0 && c->gs->blend < 28 ? composite_of_blend[c->gs->blend] : 0;
}
PCG_EXPORT int PCG(CGContextGetType)(pcg_context_ref c) { PCG_CALL(); return !c ? 0 : c->pdf ? 1 : 4; }
PCG_EXPORT pcg_float PCG(CGContextGetAlpha)(pcg_context_ref c) { PCG_CALL(); return c ? c->gs->alpha : 0; }
PCG_EXPORT bool PCG(CGContextGetShouldSmoothFonts)(pcg_context_ref c) { PCG_CALL(); if (!c) return 1; return c && !c->gs->nosmooth; }
PCG_EXPORT bool PCG(CGContextGetAllowsFontSmoothing)(pcg_context_ref c) { PCG_CALL(); if (!c) return 1; return c && !c->gs->smooth_denied; }
PCG_EXPORT bool PCG(CGContextGetAllowsAntialiasing)(pcg_context_ref c) { PCG_CALL(); if (!c) return 1; return c && !c->gs->noaa_allowed; }
PCG_EXPORT size_t PCG(CGContextGetLineDashCount)(pcg_context_ref c) { PCG_CALL(); return c ? (size_t)c->gs->ndash : 0; }
PCG_EXPORT void PCG(CGContextGetLineDashPattern)(pcg_context_ref c, pcg_float *phase, pcg_float *lengths, size_t max) {
    PCG_CALL();
    if (!c) return;
    if (phase) *phase = c->gs->ndash ? c->gs->dphase : 0;
    for (size_t i = 0; i < max && i < (size_t)c->gs->ndash; i++) lengths[i] = c->gs->dash[i];
}
PCG_EXPORT bool PCG(CGFloatIsValid)(pcg_float v) { PCG_CALL(); return isfinite(v); }
PCG_EXPORT size_t PCG(CGBitmapGetAlignedBytesPerRow)(size_t n) { PCG_CALL(); return (n + 31) & ~(size_t)31; }
PCG_EXPORT bool PCG(CGColorSpaceEqualToColorSpace)(pcg_colorspace_ref a, pcg_colorspace_ref b) {
    PCG_CALL();
    if (a == b) return true;
    if (!a || !b || a->model != b->model || a->ncomp != b->ncomp || !a->name != !b->name) return false;
    if (a->name && strcmp(a->name, b->name)) return false;
    if (a->ntable != b->ntable || (a->ntable && memcmp(a->table, b->table, a->ntable * (size_t)a->under->ncomp))) return false;
    if (a->under && !PCG(CGColorSpaceEqualToColorSpace)(a->under, b->under)) return false;
    if (!a->prof != !b->prof) return false;
    return !a->prof || (a->prof->nicc == b->prof->nicc && (!a->prof->nicc || !memcmp(a->prof->icc, b->prof->icc, a->prof->nicc)));
}
