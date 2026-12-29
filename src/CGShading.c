/* CGShading: axial and radial shadings through a CGFunction.  BSD-2-Clause.
 * Measured on macOS 26.7.2: a shading is sampled like a gradient, from a table of K cells along the axis
 * (K = 16 * ceil((device length + 2) / 16) - 2, for a radial one length = centre distance + |r1 - r0|): the function is
 * asked for 0, the K cell centres (j + 0.5) / K and 1, mapped linearly from [0, 1] to its domain.  So the table is built
 * as the stops of a gradient, which gives the same pixels and dithering. */
#include "pcg_cs.h"
#include "pcg_fn.h"

struct pcg_shading {
    PCG_OBJ_HEAD
    pcg_colorspace_ref cs; pcg_function_ref fn;
    pcg_point p0, p1; pcg_float r0, r1; bool radial, es, ee;
};
static void sh_fin(void *o) { struct pcg_shading *s = o; pcg_obj_release(s->cs); pcg_obj_release(s->fn); }
static void sh_init(void) { pcg_obj_class(PCG_CLS_SHADING, "CGShading", sh_fin, NULL); }

static pcg_shading_ref make(pcg_colorspace_ref cs, pcg_point p0, pcg_float r0, pcg_point p1, pcg_float r1, pcg_function_ref f, bool radial, bool es, bool ee) {
    const struct pcg_function *fn = (const struct pcg_function *)f;
    if (!cs || !fn || fn->din != 1) return NULL;
    sh_init();
    struct pcg_shading *s = pcg_obj_new(PCG_CLS_SHADING, sizeof *s);
    if (!s) return NULL;
    s->cs = pcg_obj_retain(cs); s->fn = pcg_obj_retain(f);
    s->p0 = p0; s->p1 = p1; s->r0 = r0; s->r1 = r1; s->radial = radial; s->es = es; s->ee = ee;
    return s;
}
PCG_EXPORT pcg_shading_ref PCG(CGShadingCreateAxial)(pcg_colorspace_ref cs, pcg_point start, pcg_point end, pcg_function_ref f, bool es, bool ee) {
    PCG_CALL(); return make(cs, start, 0, end, 0, f, false, es, ee);
}
PCG_EXPORT pcg_shading_ref PCG(CGShadingCreateRadial)(pcg_colorspace_ref cs, pcg_point start, pcg_float r0, pcg_point end, pcg_float r1,
                                                      pcg_function_ref f, bool es, bool ee) {
    PCG_CALL(); return make(cs, start, r0, end, r1, f, true, es, ee);
}
PCG_EXPORT pcg_shading_ref PCG(CGShadingRetain)(pcg_shading_ref s) { PCG_CALL(); return pcg_obj_retain(s); }
PCG_EXPORT void PCG(CGShadingRelease)(pcg_shading_ref s) { PCG_CALL(); pcg_obj_release(s); }
PCG_EXPORT unsigned long PCG(CGShadingGetTypeID)(void) { PCG_CALL(); sh_init(); return pcg_obj_typeid(PCG_CLS_SHADING); }

PCG_EXPORT void PCG(CGContextDrawShading)(pcg_context_ref c, pcg_shading_ref shading) {
    PCG_CALL();
    const struct pcg_shading *s = (const struct pcg_shading *)shading;
    if (!c || !s) return;
    const struct pcg_function *fn = (const struct pcg_function *)s->fn;
    pcg_affine m = PCG(CGContextGetUserSpaceToDeviceSpaceTransform)(c);
    pcg_point ds = PCG(CGPointApplyAffineTransform)(s->p0, m), de = PCG(CGPointApplyAffineTransform)(s->p1, m);
    double len = sqrt((de.x - ds.x) * (de.x - ds.x) + (de.y - ds.y) * (de.y - ds.y));
    if (s->radial) len += fabs(s->r1 - s->r0) * sqrt(fabs(m.a * m.d - m.b * m.c));
    if (!(len >= 0) || len > 1e6) return;
    size_t K = (size_t)(16 * ceil((len + 2) / 16) - 2), n = K + 2;
    size_t nc = (size_t)s->cs->ncomp, out = fn->dout > nc + 1 ? fn->dout : nc + 1;
    pcg_float *loc = malloc(n * sizeof *loc), *comp = malloc(n * (nc + 1) * sizeof *comp), *o = malloc(out * sizeof *o);
    if (loc && comp && o) {
        for (size_t i = 0; i < n; i++) {
            double t = i == 0 ? 0 : i == n - 1 ? 1 : ((double)(i - 1) + 0.5) / (double)K;
            pcg_float in = (float)(fn->domain[0] + (float)t * (fn->domain[1] - fn->domain[0]));
            for (size_t q = 0; q < out; q++) o[q] = q == nc ? 1 : 0; /* a function without an alpha output is opaque */
            fn->cb.evaluate(fn->info, &in, o);
            loc[i] = t;
            for (size_t q = 0; q <= nc; q++) {
                pcg_float v = o[q];
                if (fn->range && q < fn->dout) v = fmin(fn->range[2 * q + 1], fmax(fn->range[2 * q], v));
                comp[i * (nc + 1) + q] = fmin(1.0, fmax(0.0, v));
            }
        }
        pcg_gradient_ref g = PCG(CGGradientCreateWithColorComponents)(s->cs, comp, loc, n);
        unsigned options = (s->es ? 1u : 0u) | (s->ee ? 2u : 0u);
        if (g && s->radial) PCG(CGContextDrawRadialGradient)(c, g, s->p0, s->r0, s->p1, s->r1, options);
        else if (g) PCG(CGContextDrawLinearGradient)(c, g, s->p0, s->p1, options);
        PCG(CGGradientRelease)(g);
    }
    free(loc); free(comp); free(o);
}
