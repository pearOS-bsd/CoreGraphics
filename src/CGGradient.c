/* CGGradient.  BSD-2-Clause. */
#include "pcg_cs.h"

static void grad_fin(void *o) { struct pcg_gradient *g = o; pcg_obj_release(g->cs); free(g->loc); free(g->comp); }
static void grad_init(void) { pcg_obj_class(PCG_CLS_GRADIENT, "CGGradient", grad_fin, NULL); }

PCG_EXPORT pcg_gradient_ref PCG(CGGradientCreateWithColorComponents)(pcg_colorspace_ref cs, const pcg_float *comps, const pcg_float *locs, size_t count) {
    PCG_CALL();
    if (!cs || !comps || count < 1 || cs->model == 0) return NULL;
    grad_init();
    struct pcg_gradient *g = pcg_obj_new(PCG_CLS_GRADIENT, sizeof *g);
    if (!g) return NULL;
    g->cs = pcg_obj_retain(cs); g->ncomp = cs->ncomp; g->n = count;
    g->loc = malloc(count * sizeof(pcg_float)); g->comp = malloc(count * (size_t)(g->ncomp + 1) * sizeof(pcg_float));
    for (size_t i = 0; i < count; i++) {
        g->loc[i] = locs ? locs[i] : (count == 1 ? 0 : (pcg_float)i / (pcg_float)(count - 1));
        for (int k = 0; k <= g->ncomp; k++) g->comp[i * (size_t)(g->ncomp + 1) + (size_t)k] = comps[i * (size_t)(g->ncomp + 1) + (size_t)k];
    }
    return g;
}
PCG_EXPORT pcg_gradient_ref PCG(CGGradientRetain)(pcg_gradient_ref g) { PCG_CALL(); return pcg_obj_retain(g); }
PCG_EXPORT void PCG(CGGradientRelease)(pcg_gradient_ref g) { PCG_CALL(); pcg_obj_release(g); }
PCG_EXPORT unsigned long PCG(CGGradientGetTypeID)(void) { PCG_CALL(); grad_init(); return pcg_obj_typeid(PCG_CLS_GRADIENT); }
