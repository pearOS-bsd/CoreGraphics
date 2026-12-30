/* Text: glyphs drawn as their outlines, smoothed as macOS 26.7.2 does (measured, test/text.inc and
 * docs COREGRAPHICS-PARITY.md round 9): the outline is swept by a small rectangle whose size grows with the text size
 * and the brightness of the colour, and glyph origins are rounded down to 1/5 ... 1/1 of a pixel by size.
 * BSD-2-Clause. */
#include "pcg_ctx.h"
#include "pcg_font.h"

/* the sweep, in pixels: half width and height, for an em of `em` device pixels */
static void dilation(const struct gstate *g, double em, double *dx, double *dy) {
    double r = g->fill[0], gr = g->isgray ? g->fill[0] : g->fill[1], b = g->isgray ? g->fill[0] : g->fill[2];
    #define LIN(v) ((v) <= 0.04045 ? (v) / 12.92 : pow(((v) + 0.055) / 1.055, 2.4))
    double y = 0.2126 * LIN(r) + 0.7152 * LIN(gr) + 0.0722 * LIN(b);
    #undef LIN
    double l = 255 * (y <= 0.0031308 ? y * 12.92 : 1.055 * pow(y, 1 / 2.4) - 0.055);
    /* top edge in 1/255 px per px of em, by brightness */
    double k = l < 99.5 ? 2.97 : l < 164.5 ? 4.33 : l < 207.5 ? 5.45 : l < 240.5 ? 6.76 : 8.03;
    *dy = fmin(em * k / 255, 0.6);
    *dx = fmin(em * k / 510, 0.3);
}
static int steps_x(double em) { double n = ceil(100 / (3 * em) - 1e-9); return n > 5 ? 5 : n < 1 ? 1 : (int)n; }
static int steps_y(double em) { double n = ceil(25 / (3 * em) - 1e-9); return n > 5 ? 5 : n < 1 ? 1 : (int)n; }

static pcg_affine text_matrix(const struct pcg_context *c) { return c->tmset ? c->tm : (pcg_affine){1, 0, 0, 1, 0, 0}; }

/* positions are in text space; NULL positions: one glyph after another from the text position, by advance */
static void draw(struct pcg_context *c, const uint16_t *glyphs, const pcg_point *pos, size_t n) {
    struct gstate *g = c->gs;
    struct pcg_font *f = g->font;
    if (!f || !glyphs || !n || g->fsize == 0 || !f->upem) return;
    pcg_affine t = text_matrix(c);
    int mode = g->tmode;
    bool fill = mode == 0 || mode == 2 || mode == 4 || mode == 6, stroke = mode == 1 || mode == 2 || mode == 5 || mode == 6, clip = mode >= 4;
    double s = g->fsize / (double)f->upem;
    /* font units to device pixels, without the origin */
    pcg_affine lin = {s * t.a, s * t.b, s * t.c, s * t.d, 0, 0};
    pcg_affine m = PCG(CGAffineTransformConcat)(lin, (pcg_affine){g->ctm.a, g->ctm.b, g->ctm.c, g->ctm.d, 0, 0});
    double emx = hypot(m.a, m.b) * f->upem, emy = hypot(m.c, m.d) * f->upem;
    double em = sqrt(fabs(m.a * m.d - m.b * m.c)) * f->upem;
    bool smooth = fill && !c->pdf && !g->nosmooth && !g->smooth_denied && !g->noaa && !g->noaa_allowed;
    bool quant = !c->pdf && !g->noquant && !g->quant_denied;
    double dx = 0, dy = 0;
    if (smooth) dilation(g, em, &dx, &dy);
    pcg_path_ref clips = clip ? PCG(CGPathCreateMutable)() : NULL;
    double adv = 0; /* text space, along x */
    for (size_t i = 0; i < n; i++) {
        unsigned gid = glyphs[i] < f->nglyphs ? glyphs[i] : 0;
        pcg_point at = pos ? pos[i] : (pcg_point){adv, 0};
        pcg_point u = {t.a * at.x + t.c * at.y + t.tx, t.b * at.x + t.d * at.y + t.ty};
        adv += pcg_font_advance(f, gid) * s + g->cspace;
        pcg_point d = PCG(CGPointApplyAffineTransform)(u, g->ctm);
        if (quant && fill && em > 0) { /* measured: stroked and clipping text keeps the exact origin */
            /* device space has y down: the rounding is down in the text's upward direction */
            double nx = steps_x(emx), ny = steps_y(emy), up = (double)c->h - d.y;
            d.x = floor(d.x * nx + 1e-6) / nx;
            d.y = (double)c->h - floor(up * ny + 1e-6) / ny;
        }
        pcg_affine place = m;
        place.tx = d.x; place.ty = d.y;
        /* a PDF keeps text as text, with its font; patterns and clipping go through the outlines */
        if (c->pdf && mode < 4 && !g->fpat && !g->spat) {
            pcg_affine em1 = {m.a * f->upem, m.b * f->upem, m.c * f->upem, m.d * f->upem, place.tx, place.ty};
            if (pdfw_glyph(c, f, gid, em1, mode)) continue;
        }
        pcg_path_ref path = PCG(CGPathCreateMutable)();
        if (!path) break;
        if (fill) {
            if (smooth) pcg_font_outline_dilated(f, gid, place, dx, dy, path);
            else pcg_font_outline(f, gid, place, path);
            pcg_ctx_fill(c, path);
        }
        if (stroke || clip) {
            pcg_path_ref plain = PCG(CGPathCreateMutable)();
            pcg_font_outline(f, gid, place, plain);
            if (stroke) pcg_ctx_stroke(c, plain);
            if (clip) PCG(CGPathAddPath)(clips, NULL, plain);
            PCG(CGPathRelease)(plain);
        }
        PCG(CGPathRelease)(path);
    }
    if (clips) { pcg_ctx_clip(c, clips); PCG(CGPathRelease)(clips); }
    if (!pos) { /* the text position moves past what was drawn */
        if (!c->tmset) { c->tm = t; c->tmset = true; }
        c->tm.tx += t.a * adv; c->tm.ty += t.b * adv;
    }
}

PCG_EXPORT void PCG(CGContextSetFont)(pcg_context_ref c, pcg_font_ref f) {
    PCG_CALL();
    pcg_obj_retain(f);
    pcg_obj_release(c->gs->font);
    c->gs->font = f;
}
PCG_EXPORT void PCG(CGContextShowGlyphsAtPositions)(pcg_context_ref c, const uint16_t *glyphs, const pcg_point *positions, size_t n) {
    PCG_CALL(); if (positions) draw(c, glyphs, positions, n);
}
PCG_EXPORT void PCG(CGContextShowGlyphs)(pcg_context_ref c, const uint16_t *glyphs, size_t n) { PCG_CALL(); draw(c, glyphs, NULL, n); }
PCG_EXPORT void PCG(CGContextShowGlyphsAtPoint)(pcg_context_ref c, pcg_float x, pcg_float y, const uint16_t *glyphs, size_t n) {
    PCG_CALL(); PCG(CGContextSetTextPosition)(c, x, y); draw(c, glyphs, NULL, n);
}
PCG_EXPORT void PCG(CGContextShowGlyphsWithAdvances)(pcg_context_ref c, const uint16_t *glyphs, const pcg_size *advances, size_t n) {
    PCG_CALL();
    pcg_point *p = advances && n ? malloc(n * sizeof *p) : NULL, at = {0, 0};
    if (!p) return;
    for (size_t i = 0; i < n; i++) { p[i] = at; at.x += advances[i].width; at.y += advances[i].height; }
    draw(c, glyphs, p, n);
    pcg_affine t = text_matrix(c);
    c->tm = t; c->tmset = true;
    c->tm.tx += t.a * at.x + t.c * at.y; c->tm.ty += t.b * at.x + t.d * at.y;
    free(p);
}
/* the old byte-string calls: the bytes are MacRoman; beyond ASCII only what Latin-1 shares is mapped */
static void show_bytes(struct pcg_context *c, const char *text, size_t n) {
    struct pcg_font *f = c->gs->font;
    if (!f || !text || !n) return;
    uint16_t *g = malloc(n * sizeof *g);
    if (!g) return;
    for (size_t i = 0; i < n; i++) {
        hb_codepoint_t gid = 0;
        hb_font_get_nominal_glyph(f->font, (unsigned char)text[i], &gid);
        g[i] = (uint16_t)gid;
    }
    draw(c, g, NULL, n);
    free(g);
}
PCG_EXPORT void PCG(CGContextShowText)(pcg_context_ref c, const char *text, size_t n) { PCG_CALL(); show_bytes(c, text, n); }
PCG_EXPORT void PCG(CGContextShowTextAtPoint)(pcg_context_ref c, pcg_float x, pcg_float y, const char *text, size_t n) {
    PCG_CALL(); PCG(CGContextSetTextPosition)(c, x, y); show_bytes(c, text, n);
}
pcg_font_ref pcg_font_named(const char *name);
PCG_EXPORT void PCG(CGContextSelectFont)(pcg_context_ref c, const char *name, pcg_float size, int encoding) {
    PCG_CALL(); (void)encoding;
    if (!name) return;
    pcg_font_ref f = pcg_font_named(name);
    PCG(CGContextSetFont)(c, f);
    PCG(CGContextSetFontSize)(c, size);
    PCG(CGFontRelease)(f);
}
