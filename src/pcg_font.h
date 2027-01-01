/* CGFont inside.  BSD-2-Clause. */
#ifndef PCG_FONT_H
#define PCG_FONT_H
#include <hb.h>
#include <hb-ot.h>
#include "pcg_obj.h"
struct pcg_font {
    PCG_OBJ_HEAD
    hb_face_t *face;
    hb_font_t *font;           /* scale = units per em */
    unsigned upem, nglyphs, index;
    void *parser;              /* FontParser's object for the same font (macOS only) */
    void (*parser_release)(void *);
    int hmetrics[5];           /* CGFontGetHMetrics; [4] set when read */
};
/* a font over a face, which it takes */
pcg_font_ref pcg_font_new(hb_face_t *face);
const char *pcg_cs_name_of(pcg_colorspace_ref cs);
/* an outline, flattened or with its curves, through the affine m (font units to the target space) */
void pcg_font_outline(struct pcg_font *f, unsigned glyph, pcg_affine m, pcg_path_ref path);
/* the same with the smoothing dilation: swept by [-dx, dx] horizontally and [0, dy] against the y axis */
void pcg_font_outline_dilated(struct pcg_font *f, unsigned glyph, pcg_affine m, double dx, double dy, pcg_path_ref path);
double pcg_font_advance(struct pcg_font *f, unsigned glyph); /* font units */
/* the same face at the same variation */
bool pcg_font_same(struct pcg_font *a, struct pcg_font *b);
struct pcg_context;
bool pdfw_glyph(struct pcg_context *c, struct pcg_font *font, unsigned glyph, pcg_affine tm, int mode);
#endif
