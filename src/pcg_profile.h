/* The data of a colour space that is not one of the built-in ones: matrix and curves (CGColorProfile.c).  BSD-2-Clause. */
#ifndef PCG_PROFILE_H
#define PCG_PROFILE_H
#include <stddef.h>
#include <stdint.h>
struct pcg_curve {
    double g, a, b, c, d, e, f; /* y = x >= d ? (a x + b)^g + e : c x + f */
    uint16_t *tab; size_t n;    /* sampled curve, used instead when n > 0 */
};
struct pcg_profile {
    bool matrix;              /* m and trc are usable */
    double m[9];              /* rows X Y Z, adapted to D50 */
    struct pcg_curve trc[3];
    double range[4];          /* Lab: a min, a max, b min, b max */
    uint8_t *icc; size_t nicc;
};
void pcg_profile_free(struct pcg_profile *p);
double pcg_curve_decode(const struct pcg_curve *k, double x);
double pcg_curve_encode(const struct pcg_curve *k, double y);
#endif
