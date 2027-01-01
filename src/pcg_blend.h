/* BSD-2-Clause. */
#ifndef PCG_BLEND_H
#define PCG_BLEND_H
/* Composites the premultiplied pixel s onto d (n colour channels, then alpha).  s is the source at full coverage;
 * cov (0..255) is the coverage of the pixel. */
void pcg_composite(int mode, int n, unsigned *d, const unsigned *s, unsigned cov);
/* The same for a gray context, with or without alpha: d and full are {gray, alpha}.  Not for Normal or Copy into gray
 * without alpha at full coverage.  masked: drawn through a coverage mask (partial coverage, or a shadow is set). */
void pcg_composite_gray(int mode, int has_alpha, unsigned *d, const unsigned *full, unsigned cov,
                        int masked);
#endif
