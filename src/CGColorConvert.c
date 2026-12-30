/* Colour matching between the named colour spaces: matrix and curve per space, through D50 XYZ.  BSD-2-Clause.
 * Primaries are the XYZ values macOS 26.7.2 answers for each space's (1,0,0), (0,1,0), (0,0,1); curves are fitted on
 * the same measurements.  DeviceRGB behaves as sRGB and DeviceGray as the sRGB curve on luminance, as measured.
 * The generic CMYK space is table based on macOS: its profile is read from the system, and without it it is the plain
 * (1 - ink) (1 - black) model, so CMYK results differ. */
#include "pcg_cs.h"

enum curve { C_SRGB, C_LINEAR, C_G18, C_ADOBE, C_G24 };
struct model { const char *name; enum curve curve; double m[9]; /* rows X Y Z */ };

#define SRGB_M {0.4360299, 0.3851155, 0.1430547, 0.2224952, 0.7168950, 0.0606098, 0.0139128, 0.0970542, 0.7139329}
#define P3_M {0.5151199, 0.2919761, 0.1571040, 0.2411920, 0.6922349, 0.0665731, -0.0010528, 0.0418851, 0.7840677}
#define GEN_M {0.4542986, 0.3533010, 0.1566005, 0.2425033, 0.6741253, 0.0833715, 0.0148048, 0.0904159, 0.7196794}
static const struct model rgb_models[] = {
    {"kCGColorSpaceSRGB", C_SRGB, SRGB_M}, {"kCGColorSpaceDeviceRGB", C_SRGB, SRGB_M}, {"kCGColorSpaceExtendedSRGB", C_SRGB, SRGB_M},
    {"kCGColorSpaceLinearSRGB", C_LINEAR, SRGB_M}, {"kCGColorSpaceExtendedLinearSRGB", C_LINEAR, SRGB_M},
    {"kCGColorSpaceDisplayP3", C_SRGB, P3_M}, {"kCGColorSpaceLinearDisplayP3", C_LINEAR, P3_M}, {"kCGColorSpaceExtendedLinearDisplayP3", C_LINEAR, P3_M}, {"kCGColorSpaceExtendedDisplayP3", C_SRGB, P3_M},
    {"kCGColorSpaceGenericRGB", C_G18, {0.4542554, 0.3533132, 0.1566314, 0.2419128, 0.6736298, 0.0844574, 0.0148889, 0.0906148, 0.7193962}},
    {"kCGColorSpaceGenericRGBLinear", C_LINEAR, GEN_M},
    {"kCGColorSpaceAdobeRGB1998", C_ADOBE, {0.6097394, 0.2052759, 0.1491847, 0.3111115, 0.6256714, 0.0632172, 0.0194701, 0.0608669, 0.7445630}},
    {"kCGColorSpaceROMMRGB", C_G18, {0.7976749, 0.1351917, 0.0313534, 0.2880402, 0.7118741, 0.0000857, 0.0000000, 0.0000000, 0.8252100}},
    {"kCGColorSpaceITUR_2020", C_G24, {0.6734858, 0.1656668, 0.1250474, 0.2790417, 0.6753491, 0.0456092, -0.0019379, 0.0299839, 0.7968540}},
};
static const struct { const char *name; enum curve curve; } gray_models[] = {
    {"kCGColorSpaceDeviceGray", C_SRGB}, {"kCGColorSpaceGenericGrayGamma2_2", C_SRGB}, {"kCGColorSpaceExtendedGray", C_SRGB},
    {"kCGColorSpaceGenericGray", C_G18}, {"kCGColorSpaceLinearGray", C_LINEAR}, {"kCGColorSpaceExtendedLinearGray", C_LINEAR},
};
static const double D50[3] = {0.9642, 1.0, 0.8249};

static double gamma_of(enum curve c) { return c == C_G18 ? 461.0 / 256 : c == C_ADOBE ? 563.0 / 256 : c == C_G24 ? 2.4 : 1; }
/* encoded to linear and back; extended values keep their sign */
static double decode(enum curve c, double v) {
    double a = fabs(v), l = c == C_SRGB ? (a <= 0.04045 ? a / 12.92 : pow((a + 0.055) / 1.055, 2.4)) : c == C_LINEAR ? a : pow(a, gamma_of(c));
    return copysign(l, v);
}
static double encode(enum curve c, double v) {
    double a = fabs(v), e = c == C_SRGB ? (a <= 0.0031308 ? a * 12.92 : 1.055 * pow(a, 1 / 2.4) - 0.055) : c == C_LINEAR ? a : pow(a, 1 / gamma_of(c));
    return copysign(e, v);
}
static const struct model *rgb_model(const char *name) {
    for (size_t i = 0; i < sizeof rgb_models / sizeof *rgb_models; i++)
        if (!strcmp(rgb_models[i].name, name)) return &rgb_models[i];
    return &rgb_models[0];
}
static enum curve gray_curve(const char *name) {
    for (size_t i = 0; i < sizeof gray_models / sizeof *gray_models; i++)
        if (!strcmp(gray_models[i].name, name)) return gray_models[i].curve;
    return C_SRGB;
}
static double lab_f(double t) { return t > 216.0 / 24389 ? cbrt(t) : (24389.0 / 27 * t + 16) / 116; }
static double lab_inv(double f) { return f * f * f > 216.0 / 24389 ? f * f * f : (116 * f - 16) * 27 / 24389; }
static struct pcg_curve curve_of(enum curve c) {
    if (c == C_SRGB) return (struct pcg_curve){2.4, 1 / 1.055, 0.055 / 1.055, 1 / 12.92, 0.04045, 0, 0, NULL, 0};
    return (struct pcg_curve){gamma_of(c), 1, 0, 0, 0, 0, 0, NULL, 0};
}
bool pcg_cs_describe(pcg_colorspace_ref cs, struct pcg_profile *out) {
    memset(out, 0, sizeof *out);
    if (cs->prof && cs->prof->matrix) { *out = *cs->prof; return true; }
    if (cs->model == PCG_CS_GRAY) { out->matrix = true; out->trc[0] = curve_of(gray_curve(cs->name)); return true; }
    if (cs->model != PCG_CS_RGB) return false;
    const struct model *m = rgb_model(cs->name);
    out->matrix = true;
    memcpy(out->m, m->m, sizeof out->m);
    for (int i = 0; i < 3; i++) out->trc[i] = curve_of(m->curve);
    return true;
}
static void invert(const double *a, double *inv) {
    double t[9] = {a[4] * a[8] - a[5] * a[7], a[2] * a[7] - a[1] * a[8], a[1] * a[5] - a[2] * a[4],
                   a[5] * a[6] - a[3] * a[8], a[0] * a[8] - a[2] * a[6], a[2] * a[3] - a[0] * a[5],
                   a[3] * a[7] - a[4] * a[6], a[1] * a[6] - a[0] * a[7], a[0] * a[4] - a[1] * a[3]};
    double det = a[0] * t[0] + a[1] * t[3] + a[2] * t[6];
    for (int i = 0; i < 9; i++) inv[i] = det ? t[i] / det : 0;
}
static void to_xyz(pcg_colorspace_ref cs, const pcg_float *v, double xyz[3]) {
    const struct pcg_profile *p = cs->prof;
    if (cs->model == PCG_CS_INDEXED) {
        pcg_float u[6] = {0};
        double x = v[0] < 0 ? 0 : v[0] > 1 ? 1 : v[0]; /* measured: a colour's index component runs 0..1 over the table */
        size_t i = (size_t)(x * (double)(cs->ntable - 1) + 0.5);
        for (int k = 0; k < cs->under->ncomp; k++) u[k] = cs->table[i * (size_t)cs->under->ncomp + k] / 255.0;
        to_xyz(cs->under, u, xyz);
        return;
    }
    if (p && p->matrix && cs->model == PCG_CS_GRAY) { double y = pcg_curve_decode(&p->trc[0], v[0]); for (int i = 0; i < 3; i++) xyz[i] = D50[i] * y; return; }
    if (p && p->matrix && cs->model == PCG_CS_RGB) {
        double l[3]; for (int i = 0; i < 3; i++) l[i] = pcg_curve_decode(&p->trc[i], v[i]);
        for (int i = 0; i < 3; i++) xyz[i] = p->m[3 * i] * l[0] + p->m[3 * i + 1] * l[1] + p->m[3 * i + 2] * l[2];
        return;
    }
    if (cs->model == PCG_CS_CMYK || cs->model == PCG_CS_RGB) {
        const struct pcg_profile *t = p ? p : cs->model == PCG_CS_CMYK ? pcg_generic_cmyk() : NULL;
        if (t && t->to_pcs) {
            double d[4] = {0};
            for (int i = 0; i < cs->ncomp; i++) d[i] = v[i];
            pcg_lut_to_xyz(t->to_pcs, d, xyz);
            return;
        }
    }
    switch (cs->model) {
    case PCG_CS_GRAY: { double y = decode(gray_curve(cs->name), v[0]); for (int i = 0; i < 3; i++) xyz[i] = D50[i] * y; return; }
    case PCG_CS_XYZ: for (int i = 0; i < 3; i++) xyz[i] = v[i]; return;
    case PCG_CS_LAB: {
        double fy = (v[0] + 16) / 116, f[3] = {fy + v[1] / 500, fy, fy - v[2] / 200}, r[3];
        /* measured: components outside the range are not clamped; its white adapts to D50 by scaling */
        for (int i = 0; i < 3; i++) r[i] = lab_inv(f[i]);
        for (int i = 0; i < 3; i++) xyz[i] = D50[i] * r[i];
        return; }
    default: {
        double rgb[3] = {v[0], v[1], v[2]};
        if (cs->model == PCG_CS_CMYK) for (int i = 0; i < 3; i++) rgb[i] = (1 - v[i]) * (1 - v[3]);
        const struct model *m = rgb_model(cs->model == PCG_CS_CMYK ? "kCGColorSpaceSRGB" : cs->name);
        double l[3] = {decode(m->curve, rgb[0]), decode(m->curve, rgb[1]), decode(m->curve, rgb[2])};
        for (int i = 0; i < 3; i++) xyz[i] = m->m[3 * i] * l[0] + m->m[3 * i + 1] * l[1] + m->m[3 * i + 2] * l[2];
        return; }
    }
}
static void from_xyz(pcg_colorspace_ref cs, const double xyz[3], pcg_float *out) {
    bool extended = cs->flags & PCG_CSF_EXTENDED;
    #define BOUND(v) (extended ? (v) : (v) < 0 ? 0 : (v) > 1 ? 1 : (v))
    const struct pcg_profile *p = cs->prof;
    if (p && p->matrix && cs->model == PCG_CS_GRAY) { double v = pcg_curve_encode(&p->trc[0], xyz[1]); out[0] = BOUND(v); return; }
    if (p && p->matrix && cs->model == PCG_CS_RGB) {
        double inv[9]; invert(p->m, inv);
        for (int i = 0; i < 3; i++) { double v = pcg_curve_encode(&p->trc[i], inv[3 * i] * xyz[0] + inv[3 * i + 1] * xyz[1] + inv[3 * i + 2] * xyz[2]); out[i] = BOUND(v); }
        return;
    }
    if (cs->model == PCG_CS_INDEXED) { out[0] = 0; return; } /* not a destination */
    if (cs->model == PCG_CS_CMYK || cs->model == PCG_CS_RGB) {
        const struct pcg_profile *t = p ? p : cs->model == PCG_CS_CMYK ? pcg_generic_cmyk() : NULL;
        if (t && t->from_pcs) {
            double d[4] = {0};
            pcg_lut_from_xyz(t->from_pcs, xyz, d);
            for (int i = 0; i < cs->ncomp; i++) out[i] = d[i];
            return;
        }
    }
    switch (cs->model) {
    case PCG_CS_GRAY: { double v = encode(gray_curve(cs->name), xyz[1]); out[0] = BOUND(v); return; }
    case PCG_CS_XYZ: for (int i = 0; i < 3; i++) out[i] = xyz[i]; return;
    case PCG_CS_LAB: {
        double f[3] = {lab_f(xyz[0] / D50[0]), lab_f(xyz[1] / D50[1]), lab_f(xyz[2] / D50[2])};
        out[0] = 116 * f[1] - 16; out[1] = 500 * (f[0] - f[1]); out[2] = 200 * (f[1] - f[2]);
        return; }
    default: {
        const struct model *m = rgb_model(cs->model == PCG_CS_CMYK ? "kCGColorSpaceSRGB" : cs->name);
        const double *a = m->m;
        double det = a[0] * (a[4] * a[8] - a[5] * a[7]) - a[1] * (a[3] * a[8] - a[5] * a[6]) + a[2] * (a[3] * a[7] - a[4] * a[6]);
        double inv[9] = {a[4] * a[8] - a[5] * a[7], a[2] * a[7] - a[1] * a[8], a[1] * a[5] - a[2] * a[4],
                         a[5] * a[6] - a[3] * a[8], a[0] * a[8] - a[2] * a[6], a[2] * a[3] - a[0] * a[5],
                         a[3] * a[7] - a[4] * a[6], a[1] * a[6] - a[0] * a[7], a[0] * a[4] - a[1] * a[3]};
        double rgb[3];
        for (int i = 0; i < 3; i++) {
            double l = (inv[3 * i] * xyz[0] + inv[3 * i + 1] * xyz[1] + inv[3 * i + 2] * xyz[2]) / det, v = encode(m->curve, l);
            rgb[i] = BOUND(v);
        }
        if (cs->model != PCG_CS_CMYK) { for (int i = 0; i < 3; i++) out[i] = rgb[i]; return; }
        double k = 1 - fmax(rgb[0], fmax(rgb[1], rgb[2]));
        for (int i = 0; i < 3; i++) out[i] = k < 1 ? (1 - rgb[i] - k) / (1 - k) : 0;
        out[3] = k;
        return; }
    }
    #undef BOUND
}
/* components of src (alpha last) as components of dst (alpha last) */
void pcg_convert(pcg_colorspace_ref src, const pcg_float *in, pcg_colorspace_ref dst, pcg_float *out) {
    if (src == dst) { for (int i = 0; i <= src->ncomp; i++) out[i] = in[i]; return; }
    double xyz[3];
    to_xyz(src, in, xyz);
    from_xyz(dst, xyz, out);
    out[dst->ncomp] = in[src->ncomp];
}
PCG_EXPORT pcg_color_ref PCG(CGColorCreateCopyByMatchingToColorSpace)(pcg_colorspace_ref space, int intent, pcg_color_ref color, pcg_cf options) {
    PCG_CALL(); (void)intent; (void)options;
    const struct pcg_color *c = (const struct pcg_color *)color;
    if (!space || !c) return NULL;
    pcg_float out[6];
    pcg_convert(c->cs, c->comp, space, out);
    return PCG(CGColorCreate)(space, out);
}
