/* BSD-2-Clause. */
#ifndef PCG_BLEND_H
#define PCG_BLEND_H
/* Composites the premultiplied pixel s onto d (n colour channels, then alpha).  s is already scaled by cov (0..255);
 * full_alpha is its alpha before that. */
void pcg_composite(int mode, int n, unsigned *d, const unsigned *s, unsigned full_alpha, unsigned cov);
#endif
