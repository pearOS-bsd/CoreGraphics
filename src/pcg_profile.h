/* The data of a colour space that is not one of the built-in ones: matrix and curves (CGColorProfile.c).  BSD-2-Clause. */
#ifndef PCG_PROFILE_H
#define PCG_PROFILE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
struct pcg_curve {
    double g, a, b, c, d, e, f; /* y = x >= d ? (a x + b)^g + e : c x + f */
    uint16_t *tab; size_t n;    /* sampled curve, used instead when n > 0 */
};
/* a table of an ICC profile (lut8Type, lut16Type): input curves, a grid, output curves */
struct pcg_lut { int in, out, grid, nin, nout; bool lab, wide; uint16_t *itab, *clut, *otab; };
struct pcg_profile {
    bool matrix;              /* m and trc are usable */
    double m[9];              /* rows X Y Z, adapted to D50 */
    struct pcg_curve trc[3];
    double range[4];          /* Lab: a min, a max, b min, b max */
    uint8_t *icc; size_t nicc;
    struct pcg_lut *to_pcs, *from_pcs; /* relative colorimetric tables */
};
void pcg_profile_free(struct pcg_profile *p);
double pcg_curve_decode(const struct pcg_curve *k, double x);
double pcg_curve_encode(const struct pcg_curve *k, double y);
/* through a profile's tables, between device components and D50 XYZ */
void pcg_lut_to_xyz(const struct pcg_lut *t, const double *dev, double xyz[3]);
void pcg_lut_from_xyz(const struct pcg_lut *t, const double xyz[3], double *dev);
/* the Mac's Generic CMYK profile, read from the system when it is there; NULL elsewhere */
const struct pcg_profile *pcg_generic_cmyk(void);
#endif
