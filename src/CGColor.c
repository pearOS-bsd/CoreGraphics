/* CGColor.  BSD-2-Clause. */
#include "pcg_cs.h"

static bool color_eq(const void *a, const void *b) {
    const struct pcg_color *x = a, *y = b;
    if (x->cs != y->cs || x->ncomp != y->ncomp || x->pattern != y->pattern) return false;
    for (int i = 0; i < x->ncomp; i++) if (x->comp[i] != y->comp[i]) return false;
    return true;
}
static void color_fin(void *o) { struct pcg_color *c = o; pcg_obj_release(c->cs); pcg_obj_release(c->pattern); }
static void color_init(void) { pcg_obj_class(PCG_CLS_COLOR, "CGColor", color_fin, color_eq); }

PCG_EXPORT pcg_color_ref PCG(CGColorCreate)(pcg_colorspace_ref cs, const pcg_float *comps) {
    PCG_CALL();
    if (!cs || !comps) return NULL;
    color_init();
    struct pcg_color *c = pcg_obj_new(PCG_CLS_COLOR, sizeof *c);
    c->cs = pcg_obj_retain(cs); c->ncomp = cs->ncomp + 1;
    for (int i = 0; i < c->ncomp; i++) c->comp[i] = comps[i];
    return c;
}
PCG_EXPORT pcg_color_ref PCG(CGColorCreateWithPattern)(pcg_colorspace_ref cs, struct pcg_pattern *pattern, const pcg_float *comps) {
    PCG_CALL();
    if (!cs || cs->model != PCG_CS_PATTERN || !pattern || !comps) return NULL;
    color_init();
    struct pcg_color *c = pcg_obj_new(PCG_CLS_COLOR, sizeof *c);
    c->cs = pcg_obj_retain(cs); c->pattern = pcg_obj_retain(pattern); c->ncomp = cs->ncomp + 1;
    for (int i = 0; i < c->ncomp && i < 6; i++) c->comp[i] = comps[i];
    return c;
}
PCG_EXPORT struct pcg_pattern *PCG(CGColorGetPattern)(pcg_color_ref c) { PCG_CALL(); return c ? c->pattern : NULL; }
PCG_EXPORT pcg_color_ref PCG(CGColorCreateGenericRGB)(pcg_float r, pcg_float g, pcg_float b, pcg_float a) {
    PCG_CALL(); pcg_float v[4] = {r, g, b, a}; return PCG(CGColorCreate)(pcg_cs_named("kCGColorSpaceGenericRGB"), v);
}
PCG_EXPORT pcg_color_ref PCG(CGColorCreateGenericGray)(pcg_float g, pcg_float a) {
    PCG_CALL(); pcg_float v[2] = {g, a}; return PCG(CGColorCreate)(pcg_cs_named("kCGColorSpaceGenericGray"), v);
}
PCG_EXPORT pcg_color_ref PCG(CGColorCreateCopy)(pcg_color_ref c) { PCG_CALL(); if (!c) return 0; return c->pattern ? PCG(CGColorCreateWithPattern)(c->cs, c->pattern, c->comp) : PCG(CGColorCreate)(c->cs, c->comp); }
PCG_EXPORT pcg_color_ref PCG(CGColorCreateCopyWithAlpha)(pcg_color_ref c, pcg_float a) {
    PCG_CALL();
    pcg_float v[6]; for (int i = 0; i < c->ncomp; i++) v[i] = c->comp[i];
    v[c->ncomp - 1] = a;
    return c->pattern ? PCG(CGColorCreateWithPattern)(c->cs, c->pattern, v) : PCG(CGColorCreate)(c->cs, v);
}
PCG_EXPORT pcg_color_ref PCG(CGColorRetain)(pcg_color_ref c) { PCG_CALL(); return pcg_obj_retain(c); }
PCG_EXPORT void PCG(CGColorRelease)(pcg_color_ref c) { PCG_CALL(); pcg_obj_release(c); }
PCG_EXPORT pcg_float PCG(CGColorGetAlpha)(pcg_color_ref c) { PCG_CALL(); if (!c) return 0; return c->comp[c->ncomp - 1]; }
PCG_EXPORT pcg_colorspace_ref PCG(CGColorGetColorSpace)(pcg_color_ref c) { PCG_CALL(); if (!c) return 0; return c->cs; }
PCG_EXPORT size_t PCG(CGColorGetNumberOfComponents)(pcg_color_ref c) { PCG_CALL(); if (!c) return 0; return (size_t)c->ncomp; }
PCG_EXPORT const pcg_float *PCG(CGColorGetComponents)(pcg_color_ref c) { PCG_CALL(); if (!c) return 0; return c->comp; }
PCG_EXPORT bool PCG(CGColorEqualToColor)(pcg_color_ref a, pcg_color_ref b) { PCG_CALL(); return a && b && color_eq(a, b); }
PCG_EXPORT unsigned long PCG(CGColorGetTypeID)(void) { PCG_CALL(); color_init(); return pcg_obj_typeid(PCG_CLS_COLOR); }
