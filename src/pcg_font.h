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
};
/* an outline, flattened or with its curves, through the affine m (font units to the target space) */
void pcg_font_outline(struct pcg_font *f, unsigned glyph, pcg_affine m, pcg_path_ref path);
/* the same with the smoothing dilation: swept by [-dx, dx] horizontally and [0, dy] against the y axis */
void pcg_font_outline_dilated(struct pcg_font *f, unsigned glyph, pcg_affine m, double dx, double dy, pcg_path_ref path);
double pcg_font_advance(struct pcg_font *f, unsigned glyph); /* font units */
#endif
