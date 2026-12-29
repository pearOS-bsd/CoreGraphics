/* Named and constant colours, colour space queries, gradients from CGColor arrays.  BSD-2-Clause.
 * Values measured on macOS 26.7.2 (test/more.inc, sections "colors2", "gradcolors"). */
#include "pcg_cs.h"

static pcg_float unit(pcg_float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static pcg_color_ref named(const char *space, const pcg_float *comps) { return PCG(CGColorCreate)(pcg_cs_named(space), comps); }

PCG_EXPORT pcg_color_ref PCG(CGColorCreateSRGB)(pcg_float r, pcg_float g, pcg_float b, pcg_float a) {
    PCG_CALL(); pcg_float v[4] = {unit(r), unit(g), unit(b), unit(a)}; return named("kCGColorSpaceSRGB", v);
}
PCG_EXPORT pcg_color_ref PCG(CGColorCreateGenericGrayGamma2_2)(pcg_float gray, pcg_float a) {
    PCG_CALL(); pcg_float v[2] = {unit(gray), unit(a)}; return named("kCGColorSpaceGenericGrayGamma2_2", v);
}
PCG_EXPORT pcg_color_ref PCG(CGColorCreateGenericCMYK)(pcg_float c, pcg_float m, pcg_float y, pcg_float k, pcg_float a) {
    PCG_CALL(); pcg_float v[5] = {unit(c), unit(m), unit(y), unit(k), unit(a)}; return named("kCGColorSpaceGenericCMYK", v);
}

#ifdef PCG_USE_CF
PCG_EXPORT pcg_color_ref PCG(CGColorGetConstantColor)(pcg_cf name) {
    PCG_CALL();
    static const struct { const char *name; pcg_float gray, alpha; } k[3] = {{"kCGColorWhite", 1, 1}, {"kCGColorBlack", 0, 1}, {"kCGColorClear", 0, 0}};
    static pcg_color_ref made[3];
    char buf[32];
    if (!name || !CFStringGetCString((CFStringRef)name, buf, sizeof buf, kCFStringEncodingUTF8)) return NULL;
    for (int i = 0; i < 3; i++)
        if (!strcmp(buf, k[i].name)) {
            if (!made[i]) { pcg_float v[2] = {k[i].gray, k[i].alpha}; made[i] = named("kCGColorSpaceGenericGrayGamma2_2", v); }
            return made[i]; /* owned by the library, as Apple's */
        }
    return NULL;
}
PCG_EXPORT pcg_cf PCG(CGColorSpaceCopyName)(pcg_colorspace_ref cs) {
    PCG_CALL(); return cs && cs->name[0] ? CFStringCreateWithCString(NULL, cs->name, kCFStringEncodingUTF8) : NULL;
}
PCG_EXPORT pcg_gradient_ref PCG(CGGradientCreateWithColors)(pcg_colorspace_ref cs, pcg_cf array, const pcg_float *locs) {
    PCG_CALL();
    CFArrayRef a = (CFArrayRef)array;
    CFIndex n = a ? CFArrayGetCount(a) : 0;
    if (n < 1) return NULL;
    if (!cs) cs = ((const struct pcg_color *)CFArrayGetValueAtIndex(a, 0))->cs;
    int nc = cs->ncomp;
    pcg_float *v = malloc((size_t)n * (size_t)(nc + 1) * sizeof *v);
    if (!v) return NULL;
    for (CFIndex i = 0; i < n; i++) {
        /* components are taken as they are (gray is spread over RGB); there is no colour management yet */
        const struct pcg_color *c = CFArrayGetValueAtIndex(a, i);
        bool gray = c->cs->model == PCG_CS_GRAY && nc == 3;
        for (int k = 0; k < nc; k++) v[i * (nc + 1) + k] = gray ? c->comp[0] : k < c->ncomp - 1 ? c->comp[k] : 0;
        v[i * (nc + 1) + nc] = c->comp[c->ncomp - 1];
    }
    pcg_gradient_ref g = PCG(CGGradientCreateWithColorComponents)(cs, v, locs, (size_t)n);
    free(v);
    return g;
}
#else
PCG_EXPORT pcg_color_ref PCG(CGColorGetConstantColor)(pcg_cf name) { PCG_CALL(); (void)name; return NULL; }
PCG_EXPORT pcg_cf PCG(CGColorSpaceCopyName)(pcg_colorspace_ref cs) { PCG_CALL(); (void)cs; return NULL; }
PCG_EXPORT pcg_gradient_ref PCG(CGGradientCreateWithColors)(pcg_colorspace_ref cs, pcg_cf a, const pcg_float *locs) { PCG_CALL(); (void)cs; (void)a; (void)locs; return NULL; }
#endif

PCG_EXPORT bool PCG(CGColorSpaceIsWideGamutRGB)(pcg_colorspace_ref cs) { PCG_CALL(); return cs && (cs->flags & PCG_CSF_WIDE); }
PCG_EXPORT bool PCG(CGColorSpaceUsesExtendedRange)(pcg_colorspace_ref cs) { PCG_CALL(); return cs && (cs->flags & PCG_CSF_EXTENDED); }
PCG_EXPORT bool PCG(CGColorSpaceIsPQBased)(pcg_colorspace_ref cs) { PCG_CALL(); return cs && (cs->flags & PCG_CSF_PQ); }
PCG_EXPORT bool PCG(CGColorSpaceIsHLGBased)(pcg_colorspace_ref cs) { PCG_CALL(); return cs && (cs->flags & PCG_CSF_HLG); }
PCG_EXPORT bool PCG(CGColorSpaceUsesITUR_2100TF)(pcg_colorspace_ref cs) { PCG_CALL(); return cs && (cs->flags & (PCG_CSF_PQ | PCG_CSF_HLG)); }
PCG_EXPORT bool PCG(CGColorSpaceSupportsOutput)(pcg_colorspace_ref cs) { PCG_CALL(); return cs != NULL && cs->model != PCG_CS_INDEXED; }
/* indexed and pattern spaces are not made yet: no space here has a base or a colour table */
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceGetBaseColorSpace)(pcg_colorspace_ref cs) { PCG_CALL(); return cs ? cs->under : NULL; }
PCG_EXPORT size_t PCG(CGColorSpaceGetColorTableCount)(pcg_colorspace_ref cs) { PCG_CALL(); return cs && cs->model == PCG_CS_INDEXED ? cs->ntable : 0; }
