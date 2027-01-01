/* CGColorConversionInfo: a chain of colour spaces, and conversion of pixel buffers through it.  BSD-2-Clause.
 * Behaviour measured on macOS 26.7.2: device and pattern spaces give no object, nor does a conversion from a space to
 * itself; ConvertData converts between RGB ends only, takes colour out of premultiplied alpha and clamps it first. */
#include "pcg_cs.h"
#include <stdarg.h>
#include <string.h>

#define CHAIN 32
struct pcg_conversion { PCG_OBJ_HEAD int n; pcg_colorspace_ref space[CHAIN]; }; /* a NULL space: a missing destination */

static void cc_fin(void *o) {
    struct pcg_conversion *c = o;
    for (int i = 0; i < c->n; i++) if (c->space[i]) pcg_obj_release(c->space[i]);
}
static void cc_init(void) { pcg_obj_class(PCG_CLS_COLORCONVERSION, "CGColorConversionInfo", cc_fin, NULL); }
static struct pcg_conversion *cc_new(void) { cc_init(); return pcg_obj_new(PCG_CLS_COLORCONVERSION, sizeof(struct pcg_conversion)); }
static void cc_add(struct pcg_conversion *c, pcg_colorspace_ref s) { c->space[c->n++] = s ? pcg_obj_retain(s) : NULL; }
static bool usable(pcg_colorspace_ref s) { return !s->device && PCG(CGColorSpaceGetModel)(s) != 6; /* pattern */ }

#ifdef PCG_USE_CF
const CFStringRef PCG(kCGColorConversionBlackPointCompensation) = CFSTR("kCGColorConversionBlackPointCompensation");
const CFStringRef PCG(kCGColorConversionTRCSize) = CFSTR("kCGColorConversionTRCSize");
#endif

PCG_EXPORT unsigned long PCG(CGColorConversionInfoGetTypeID)(void) { PCG_CALL(); cc_init(); return pcg_obj_typeid(PCG_CLS_COLORCONVERSION); }

static struct pcg_conversion *create(pcg_colorspace_ref src, pcg_colorspace_ref dst) {
    if (!src || src == dst || !usable(src) || (dst && !usable(dst))) return NULL;
    struct pcg_conversion *c = cc_new();
    if (c) { cc_add(c, src); cc_add(c, dst); }
    return c;
}
PCG_EXPORT struct pcg_conversion *PCG(CGColorConversionInfoCreate)(pcg_colorspace_ref src, pcg_colorspace_ref dst) {
    PCG_CALL();
    return create(src, dst);
}
PCG_EXPORT struct pcg_conversion *PCG(CGColorConversionInfoCreateWithOptions)(pcg_colorspace_ref src, pcg_colorspace_ref dst, pcg_cf options) {
    PCG_CALL();
    (void)options;
    return create(src, dst);
}
/* (space, transform type, intent) triples, ended by a NULL space */
static struct pcg_conversion *create_list(pcg_colorspace_ref first, va_list ap) {
    if (!first) return NULL;
    struct pcg_conversion *c = cc_new();
    for (pcg_colorspace_ref s = first; c && s && c->n < CHAIN; ) {
        cc_add(c, s);
        s = va_arg(ap, pcg_colorspace_ref);
        if (s) { (void)va_arg(ap, unsigned); (void)va_arg(ap, int); }
    }
    return c;
}
PCG_EXPORT struct pcg_conversion *PCG(CGColorConversionInfoCreateFromList)(pcg_cf options, pcg_colorspace_ref space, unsigned type, int intent, ...) {
    PCG_CALL();
    (void)options; (void)type;
    va_list ap;
    va_start(ap, intent);
    struct pcg_conversion *c = create_list(space, ap);
    va_end(ap);
    return c;
}
PCG_EXPORT struct pcg_conversion *PCG(CGColorConversionInfoCreateFromListWithArguments)(pcg_cf options, pcg_colorspace_ref space, unsigned type, int intent, va_list ap) {
    PCG_CALL();
    (void)options; (void)type; (void)intent;
    va_list copy;
    va_copy(copy, ap);
    struct pcg_conversion *c = create_list(space, copy);
    va_end(copy);
    return c;
}

/* ---- pixel buffers ---- */
struct layout { int samples, alpha_at, color_at, bytes; bool premul, is_float, little, swap32; };

static bool layout_of(const pcg_buffer_format *f, struct layout *l) {
    unsigned alpha = f->info & 0x1f, order = f->info & 0x7000;
    if (f->bpc != 8 && f->bpc != 16 && f->bpc != 32) return false;
    l->samples = (int)(f->bpp / f->bpc);
    l->bytes = (int)f->bpc / 8;
    l->is_float = f->info & 0x100;
    if (f->bpc == 32 && !l->is_float) return false;
    if (l->samples != (alpha == 0 ? 3 : 4) || alpha > 6) return false;
    bool first = alpha == 2 || alpha == 4 || alpha == 6;
    l->color_at = first ? 1 : 0;
    l->alpha_at = alpha == 0 || alpha >= 5 ? -1 : first ? 0 : 3;
    l->premul = alpha == 1 || alpha == 2;
    l->swap32 = f->bpc == 8 && order == 0x2000 && l->samples == 4;
    l->little = order == 0x1000 || order == 0x2000;
    return true;
}
static uint8_t *sample(const struct layout *l, const uint8_t *px, int i) {
    return (uint8_t *)px + (l->swap32 ? 3 - i : i * l->bytes);
}
static double load(const struct layout *l, const uint8_t *px, int i) {
    const uint8_t *p = sample(l, px, i);
    if (l->bytes == 1) return *p / 255.0;
    uint32_t u = 0;
    for (int k = 0; k < l->bytes; k++) u |= (uint32_t)p[k] << 8 * (l->little ? k : l->bytes - 1 - k);
    if (!l->is_float) return u / 65535.0;
    if (l->bytes == 4) { float f; memcpy(&f, &u, 4); return f; }
    int e = (u >> 10) & 31, m = u & 1023;
    double v = e == 0 ? ldexp(m, -24) : e == 31 ? (m ? NAN : INFINITY) : ldexp(m + 1024, e - 25);
    return u & 0x8000 ? -v : v;
}
static void store(const struct layout *l, uint8_t *px, int i, double v) {
    uint8_t *p = sample(l, px, i);
    if (l->bytes == 1) { *p = (uint8_t)(v * 255 + 0.5); return; }
    uint32_t u = 0;
    if (!l->is_float) u = (uint32_t)(v * 65535 + 0.5);
    else if (l->bytes == 4) { float f = (float)v; memcpy(&u, &f, 4); }
    else if (v > 0) {
        int e;
        double m = frexp(v, &e); /* v = m * 2^e, m in [0.5, 1) */
        if (e < -13) u = (uint32_t)lrint(ldexp(v, 24));
        else u = (uint32_t)(((e + 14) << 10) + (lrint(ldexp(m, 11)) - 1024));
    }
    for (int k = 0; k < l->bytes; k++) p[k] = (uint8_t)(u >> 8 * (l->little ? k : l->bytes - 1 - k));
}
/* the layout of CGColorDataFormat: any number of colour components */
static bool plain_layout(const pcg_data_format *f, int n, struct layout *l, size_t *bytes_per_pixel) {
    unsigned alpha = f->info & 0x1f, order = f->info & 0x7000;
    if (f->bpc != 8 && f->bpc != 16 && f->bpc != 32) return false;
    l->is_float = f->info & 0x100;
    if ((f->bpc == 32 && !l->is_float) || alpha > 6 || n < 1 || n > 4) return false;
    l->bytes = (int)f->bpc / 8;
    l->samples = n + (alpha != 0);
    bool first = alpha == 2 || alpha == 4 || alpha == 6;
    l->color_at = first ? 1 : 0;
    l->alpha_at = alpha == 0 || alpha >= 5 ? -1 : first ? 0 : n;
    l->premul = alpha == 1 || alpha == 2;
    l->swap32 = f->bpc == 8 && order == 0x2000 && l->samples == 4;
    l->little = order == 0x1000 || order == 0x2000;
    *bytes_per_pixel = (size_t)l->samples * (size_t)l->bytes;
    return true;
}
static double clamp01(double v) { return v > 0 ? v < 1 ? v : 1 : 0; }

PCG_EXPORT bool PCG(CGColorConversionInfoConvertData)(struct pcg_conversion *c, size_t width, size_t height, void *dst, pcg_buffer_format df,
                                                      const void *src, pcg_buffer_format sf, pcg_cf options) {
    PCG_CALL();
    (void)options;
    struct layout s, d;
    if (!c || !dst || !src || c->n < 2) return false;
    for (int i = 0; i < c->n; i++) if (!c->space[i]) return false;
    if (PCG(CGColorSpaceGetModel)(c->space[0]) != 1 || PCG(CGColorSpaceGetModel)(c->space[c->n - 1]) != 1) return false;
    if (!layout_of(&sf, &s) || !layout_of(&df, &d)) return false;
    for (size_t y = 0; y < height; y++) {
        const uint8_t *in = (const uint8_t *)src + y * sf.row;
        uint8_t *out = (uint8_t *)dst + y * df.row;
        for (size_t x = 0; x < width; x++, in += sf.bpp / 8, out += df.bpp / 8) {
            double a = s.alpha_at < 0 ? 1 : clamp01(load(&s, in, s.alpha_at));
            pcg_float v[8] = {0}, w[8] = {0};
            for (int i = 0; i < 3; i++) {
                double u = load(&s, in, s.color_at + i);
                if (s.premul) u = a > 0 ? u / a : 0;
                v[i] = clamp01(u);
            }
            v[3] = a;
            for (int k = 1; k < c->n; k++) {
                pcg_convert(c->space[k - 1], v, c->space[k], w);
                for (int i = 0; i <= c->space[k]->ncomp; i++) v[i] = i < c->space[k]->ncomp ? clamp01(w[i]) : w[i];
            }
            if (d.alpha_at >= 0) store(&d, out, d.alpha_at, a);
            else if (d.samples == 4) store(&d, out, d.color_at ? 0 : 3, 0);
            for (int i = 0; i < 3; i++) store(&d, out, d.color_at + i, d.premul ? v[i] * a : v[i]);
        }
    }
    return true;
}

/* A conversion as CGContextDrawImageApplyingToneMapping makes it.  Measured: one comes out only for the reference
 * white based method (2), from an HDR space with headroom above 1 to a standard one with headroom 1; all else fails
 * with an error of code -1 in the domain of the function's name. */
PCG_EXPORT struct pcg_conversion *PCG(CGColorConversionInfoCreateForToneMapping)(pcg_colorspace_ref from, float source_headroom,
        pcg_colorspace_ref to, float target_headroom, uint32_t method, pcg_cf options, void **error) {
    PCG_CALL();
    (void)options;
    if (error) *error = NULL;
    if (from && to && method == 2 && pcg_cs_headroom_class(from) && !pcg_cs_headroom_class(to) && source_headroom > 1 && target_headroom == 1) {
        struct pcg_conversion *c = create(from, to);
        if (c) return c;
    }
#ifdef PCG_USE_CF
    if (error) *error = (void *)CFErrorCreate(NULL, CFSTR("CGColorConversionInfoCreateForToneMapping"), -1, NULL);
#endif
    return NULL;
}

/* One row buffer to another, each with its colour space and CGBitmapInfo.  Measured: colour is taken out of
 * premultiplied alpha only when the destination keeps straight alpha or the space changes; without alpha in the
 * destination the stored (premultiplied) values stay and a skipped byte is set to 1.  bytes_per_row 0 fails. */
PCG_EXPORT bool PCG(CGConvertColorDataWithFormat)(size_t width, size_t height, void *dst, pcg_data_format df, void *src,
                                                  pcg_data_format sf, pcg_cf options) {
    PCG_CALL();
    (void)options;
    pcg_colorspace_ref sc = (pcg_colorspace_ref)sf.space, dc = (pcg_colorspace_ref)df.space;
    if (!width || !height || !dst || !src || !sc || !dc || !df.row || !sf.row) return false;
    struct layout s, d;
    int sn = (int)sc->ncomp, dn = (int)dc->ncomp;
    size_t sbpp, dbpp;
    if (!plain_layout(&sf, sn, &s, &sbpp) || !plain_layout(&df, dn, &d, &dbpp)) return false;
    bool same = PCG(CGColorSpaceGetModel)(sc) == PCG(CGColorSpaceGetModel)(dc) && (sc == dc || (sc->device && dc->device));
    for (size_t y = 0; y < height; y++) {
        const uint8_t *in = (const uint8_t *)src + y * sf.row;
        uint8_t *out = (uint8_t *)dst + y * df.row;
        for (size_t x = 0; x < width; x++, in += sbpp, out += dbpp) {
            double a = s.alpha_at < 0 ? 1 : clamp01(load(&s, in, s.alpha_at));
            pcg_float v[8] = {0}, w[8] = {0};
            for (int i = 0; i < sn; i++) v[i] = load(&s, in, s.color_at + i);
            /* Apple scales bytes by the float 1/255 (seen in float destinations) */
            if (s.bytes == 1) for (int i = 0; i < sn; i++) v[i] = (float)*sample(&s, in, s.color_at + i) * (1.0f / 255.0f);
            bool premul = s.premul;
            if (!same) {
                for (int i = 0; i < sn; i++) v[i] = clamp01(premul ? (a > 0 ? v[i] / a : 0) : v[i]);
                v[sn] = a;
                pcg_convert(sc, v, dc, w);
                for (int i = 0; i < dn; i++) v[i] = clamp01(w[i]);
                /* into a destination without alpha a premultiplied source stays premultiplied */
                if (premul && d.alpha_at < 0) for (int i = 0; i < dn; i++) v[i] *= a;
                premul = premul && d.alpha_at < 0;
            }
            if (d.alpha_at >= 0) {
                store(&d, out, d.alpha_at, a);
                if (d.premul && !premul) for (int i = 0; i < dn; i++) v[i] *= a;
                else if (!d.premul && premul) for (int i = 0; i < dn; i++) v[i] = a > 0 ? clamp01(v[i] / a) : 0;
            } else {
                if (d.samples > dn) store(&d, out, d.color_at ? 0 : dn, 1);
            }
            for (int i = 0; i < dn; i++) store(&d, out, d.color_at + i, v[i]);
        }
    }
    return true;
}
