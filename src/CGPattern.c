/* CGPattern: a cell drawn by a callback, repeated in the context's base space (the CTM at the time of painting does not
 * move it).  BSD-2-Clause.  Measured on macOS 26.7.2 (test/pattern.inc): the phase shifts the cells, a cell is not cut
 * to its bounds, the same context calls record the cells of a PDF. */
#include "pcg_ctx.h"

struct pcg_pattern {
    PCG_OBJ_HEAD
    void *info; pcg_rect bounds; pcg_affine matrix; pcg_float xstep, ystep; int tiling; bool colored;
    pcg_pattern_callbacks cb;
};
static void pat_fin(void *o) { struct pcg_pattern *p = o; if (p->cb.releaseInfo) p->cb.releaseInfo(p->info); }
static void pat_init(void) { pcg_obj_class(PCG_CLS_PATTERN, "CGPattern", pat_fin, NULL); }

PCG_EXPORT pcg_pattern_ref PCG(CGPatternCreate)(void *info, pcg_rect bounds, pcg_affine matrix, pcg_float xstep, pcg_float ystep, int tiling, bool colored,
                                                const pcg_pattern_callbacks *cb) {
    PCG_CALL();
    if (!cb || cb->version != 0 || !cb->drawPattern) return NULL;
    pat_init();
    struct pcg_pattern *p = pcg_obj_new(PCG_CLS_PATTERN, sizeof *p);
    if (!p) return NULL;
    p->info = info; p->bounds = PCG(CGRectStandardize)(bounds); p->matrix = matrix; p->xstep = fabs(xstep); p->ystep = fabs(ystep);
    p->tiling = tiling; p->colored = colored; p->cb = *cb;
    return p;
}
PCG_EXPORT pcg_pattern_ref PCG(CGPatternRetain)(pcg_pattern_ref p) { PCG_CALL(); return pcg_obj_retain(p); }
PCG_EXPORT void PCG(CGPatternRelease)(pcg_pattern_ref p) { PCG_CALL(); pcg_obj_release(p); }
PCG_EXPORT unsigned long PCG(CGPatternGetTypeID)(void) { PCG_CALL(); pat_init(); return pcg_obj_typeid(PCG_CLS_PATTERN); }
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreatePattern)(pcg_colorspace_ref base) {
    PCG_CALL();
    if (base && base->model == PCG_CS_PATTERN) return NULL;
    pcg_cs_class();
    struct pcg_colorspace *c = pcg_obj_new(PCG_CLS_COLORSPACE, sizeof *c);
    if (!c) return NULL;
    c->model = PCG_CS_PATTERN; c->ncomp = base ? base->ncomp : 0; c->under = pcg_obj_retain(base); c->name = "";
    return c;
}

/* fill the current clip of the context with the cells; comp is the colour of a stencil (r g b a) */
void pcg_pattern_tile(struct pcg_context *c, const struct pcg_pattern *p, const pcg_float *comp, bool gray) {
    if (!(p->xstep > 0) || !(p->ystep > 0) || c->tiling > 3) return;
    /* pattern space to device: the pattern's matrix, the phase, then the base transform */
    pcg_affine base = c->pdf ? (pcg_affine){1, 0, 0, 1, 0, 0} : (pcg_affine){c->bsx, 0, 0, -c->bsy, 0, (pcg_float)c->h};
    pcg_affine m = p->matrix;
    m.tx += c->gs->phase.width; m.ty += c->gs->phase.height;
    m = PCG(CGAffineTransformConcat)(m, base);
    if (m.a * m.d - m.b * m.c == 0) return;
    /* measured: with constant-spacing tiling, or when the step is whole already, macOS repeats one cell on the pixel
     * grid: the step and the origin are whole pixels and the cell is scaled to the step.  Otherwise (no-distortion
     * tiling with a fractional step, or a rotated pattern) every cell is drawn where it falls. */
    if (!c->pdf && m.b == 0 && m.c == 0) {
        double sx = m.a * p->xstep, sy = m.d * p->ystep;
        if (p->tiling != 0 || (fabs(sx - floor(sx + 0.5)) < 1e-6 && fabs(sy - floor(sy + 0.5)) < 1e-6)) {
            m.a = copysign(fmax(floor(fabs(sx) + 0.5), 1), sx) / p->xstep;
            m.d = copysign(fmax(floor(fabs(sy) + 0.5), 1), sy) / p->ystep;
            m.tx = floor(m.tx + 0.5);
            m.ty = (double)c->h - floor((double)c->h - m.ty + 0.5);
        }
    }
    pcg_rect clip = PCG(CGRectIntersection)(c->gs->box, (pcg_rect){{0, 0}, {(pcg_float)c->w, (pcg_float)c->h}});
    if (PCG(CGRectIsEmpty)(clip)) return;
    pcg_rect r = PCG(CGRectApplyAffineTransform)(clip, PCG(CGAffineTransformInvert)(m));
    double i0 = floor((r.origin.x - p->bounds.origin.x - p->bounds.size.width) / p->xstep), i1 = ceil((r.origin.x + r.size.width - p->bounds.origin.x) / p->xstep);
    double j0 = floor((r.origin.y - p->bounds.origin.y - p->bounds.size.height) / p->ystep), j1 = ceil((r.origin.y + r.size.height - p->bounds.origin.y) / p->ystep);
    if (!((i1 - i0 + 1) * (j1 - j0 + 1) <= 40000)) return;
    pcg_path_ref path = c->path;
    c->path = NULL; c->tiling++;
    for (double j = j0; j <= j1; j++)
        for (double i = i0; i <= i1; i++) {
            PCG(CGContextSaveGState)(c);
            struct gstate *g = c->gs;
            g->ctm = PCG(CGAffineTransformTranslate)(m, i * p->xstep, j * p->ystep);
            pcg_pattern_release_state(g);
            g->shadow = false; g->lw = 1; g->cap = 0; g->join = 0; g->miter = 10; g->ndash = 0;
            pcg_float black[4] = {0, 0, 0, 1};
            const pcg_float *col = p->colored ? black : comp;
            memcpy(g->fill, col, sizeof g->fill); memcpy(g->stroke, col, sizeof g->stroke);
            g->isgray = g->sisgray = p->colored || gray; g->gray = g->sgray = col[0];
            g->stencil = !p->colored; /* the callback cannot change the colour of a stencil */
            p->cb.drawPattern(p->info, c);
            PCG(CGContextRestoreGState)(c);
        }
    c->tiling--;
    if (c->path) pcg_obj_release(c->path);
    c->path = path;
}
