/* CGDataProvider (direct data) and CGImage (8 and 16 bit components in memory).  BSD-2-Clause.
 * Apple's behaviour was measured by the test program (section "images") on a macOS runner. */
#include "pcg_image.h"

static void prov_fin(void *o) {
    struct pcg_provider *p = o;
#ifdef PCG_USE_CF
    if (p->cfdata) { CFRelease(p->cfdata); return; }
#endif
    if (p->kind == PCG_PROV_DIRECT) { if (p->cb.direct.releaseInfo) p->cb.direct.releaseInfo(p->info); }
    else if (p->kind == PCG_PROV_SEQUENTIAL) { if (p->cb.seq.releaseInfo) p->cb.seq.releaseInfo(p->info); }
    else if (p->release) p->release(p->info, p->data, p->size);
    free(p->cache);
}
static void prov_init(void) { pcg_obj_class(PCG_CLS_PROVIDER, "CGDataProvider", prov_fin, NULL); }

PCG_EXPORT pcg_provider_ref PCG(CGDataProviderCreateWithData)(void *info, const void *data, size_t size, pcg_release_data release) {
    PCG_CALL(); prov_init();
    struct pcg_provider *p = pcg_obj_new(PCG_CLS_PROVIDER, sizeof *p);
    if (!p) return NULL;
    p->info = info; p->data = data; p->size = size; p->release = release;
    return p;
}
PCG_EXPORT pcg_provider_ref PCG(CGDataProviderRetain)(pcg_provider_ref p) { PCG_CALL(); return pcg_obj_retain(p); }
PCG_EXPORT void PCG(CGDataProviderRelease)(pcg_provider_ref p) { PCG_CALL(); pcg_obj_release(p); }
PCG_EXPORT unsigned long PCG(CGDataProviderGetTypeID)(void) { PCG_CALL(); prov_init(); return pcg_obj_typeid(PCG_CLS_PROVIDER); }
#ifdef PCG_USE_CF
PCG_EXPORT pcg_provider_ref PCG(CGDataProviderCreateWithCFData)(pcg_cf d0) {
    PCG_CALL(); prov_init();
    CFDataRef d = d0;
    if (!d) return NULL;
    struct pcg_provider *p = pcg_obj_new(PCG_CLS_PROVIDER, sizeof *p);
    if (!p) return NULL;
    p->cfdata = CFRetain(d); p->data = CFDataGetBytePtr(d); p->size = (size_t)CFDataGetLength(d);
    return p;
}
PCG_EXPORT pcg_cf PCG(CGDataProviderCopyData)(pcg_provider_ref p) {
    PCG_CALL(); if (!p) return 0;
    const uint8_t *d = pcg_provider_bytes(p);
    return CFDataCreate(NULL, d, (CFIndex)p->size);
}
#else
PCG_EXPORT pcg_cf PCG(CGDataProviderCopyData)(pcg_provider_ref p) { PCG_CALL(); (void)p; return NULL; }
#endif
/* all the bytes: a callback provider is read once, on first use */
static void provider_read(struct pcg_provider *p) {
    if (p->kind == PCG_PROV_DIRECT) {
        p->cache = malloc(p->size ? p->size : 1);
        if (!p->cache) return;
        if (p->cb.direct.getBytePointer) {
            const void *d = p->cb.direct.getBytePointer(p->info);
            if (d) memcpy(p->cache, d, p->size); else p->size = 0;
            if (p->cb.direct.releaseBytePointer) p->cb.direct.releaseBytePointer(p->info, d);
        } else p->size = p->cb.direct.getBytesAtPosition(p->info, p->cache, 0, p->size);
    } else {
        size_t cap = 4096, n = 0, got;
        unsigned char *d = malloc(cap);
        if (p->cb.seq.rewind) p->cb.seq.rewind(p->info);
        while (d && (got = p->cb.seq.getBytes(p->info, d + n, cap - n)) > 0) {
            n += got;
            if (n == cap) { unsigned char *m = realloc(d, cap *= 2); if (!m) free(d); d = m; }
        }
        p->cache = d; p->size = d ? n : 0;
    }
    p->data = p->cache;
}
const uint8_t *pcg_provider_bytes(pcg_provider_ref p) {
    if (p->kind != PCG_PROV_PLAIN && !p->cache) provider_read(p);
    return p->data;
}

size_t pcg_provider_size(pcg_provider_ref p) { pcg_provider_bytes(p); return p->size; }

static void img_fin(void *o) {
#ifdef PCG_HAVE_CF
    if (((struct pcg_image *)o)->props) CFRelease(((struct pcg_image *)o)->props);
#endif

    struct pcg_image *i = o;
    pcg_obj_release(i->cs); pcg_obj_release(i->prov); pcg_obj_release(i->clip); free(i->decode); free(i->keys);
}
static void img_init(void) { pcg_obj_class(PCG_CLS_IMAGE, "CGImage", img_fin, NULL); }

PCG_EXPORT pcg_image_ref PCG(CGImageCreate)(size_t w, size_t h, size_t bpc, size_t bpp, size_t bpr, pcg_colorspace_ref cs,
                                            pcg_bitmap_info info, pcg_provider_ref prov, const pcg_float *decode, bool interp, int intent) {
    PCG_CALL(); img_init();
    if (!w || !h || !cs || !prov) return NULL;
    /* creation rules measured on a macOS runner (test imgbad*): the pixel size must be exactly bpc * (components + one
     * alpha or skip component); alpha infos 8+ and "alpha only" are refused; 16 bits only for one component;
     * 5 bits per component is RGB555 (skip first), reported with the pixel-format bit 0x10000 */
    unsigned ai = info & 0x1F;
    if (ai > 6) return NULL;
    size_t extra = ai == 0 ? 0 : 1;
    if (cs->ncomp != 1 && cs->ncomp != 3) return NULL;
    if (bpc == 5) {
        if (cs->ncomp != 3 || bpp != 16 || ai != 6) return NULL;
        info |= 0x10000;
    } else {
        if (bpc != 1 && bpc != 2 && bpc != 4 && bpc != 8 && bpc != 16) return NULL;
        if (bpc == 16 && cs->ncomp != 1) return NULL;
        if (bpc < 8 && (cs->ncomp != 1 || extra)) return NULL;
        if (bpp != bpc * ((size_t)cs->ncomp + extra)) return NULL;
    }
    if (bpr < (w * bpp + 7) / 8) return NULL;
    struct pcg_image *i = pcg_obj_new(PCG_CLS_IMAGE, sizeof *i);
    if (!i) return NULL;
    i->w = w; i->h = h; i->bpc = bpc; i->bpp = bpp; i->bpr = bpr; i->info = info;
    i->cs = pcg_obj_retain(cs); i->prov = pcg_obj_retain(prov); i->interpolate = interp; i->intent = intent;
    if (decode) { size_t n = (size_t)cs->ncomp * 2; i->decode = malloc(n * sizeof *decode); memcpy(i->decode, decode, n * sizeof *decode); }
    return i;
}
PCG_EXPORT pcg_image_ref PCG(CGImageRetain)(pcg_image_ref i) { PCG_CALL(); return pcg_obj_retain(i); }
PCG_EXPORT void PCG(CGImageRelease)(pcg_image_ref i) { PCG_CALL(); pcg_obj_release(i); }
PCG_EXPORT unsigned long PCG(CGImageGetTypeID)(void) { PCG_CALL(); img_init(); return pcg_obj_typeid(PCG_CLS_IMAGE); }
PCG_EXPORT size_t PCG(CGImageGetWidth)(pcg_image_ref i) { PCG_CALL(); if (!i) return 0; return i->w; }
PCG_EXPORT size_t PCG(CGImageGetHeight)(pcg_image_ref i) { PCG_CALL(); if (!i) return 0; return i->h; }
PCG_EXPORT size_t PCG(CGImageGetBitsPerComponent)(pcg_image_ref i) { PCG_CALL(); if (!i) return 0; return i->bpc; }
PCG_EXPORT size_t PCG(CGImageGetBitsPerPixel)(pcg_image_ref i) { PCG_CALL(); if (!i) return 0; return i->bpp; }
PCG_EXPORT size_t PCG(CGImageGetBytesPerRow)(pcg_image_ref i) { PCG_CALL(); if (!i) return 0; return i->bpr; }
PCG_EXPORT pcg_colorspace_ref PCG(CGImageGetColorSpace)(pcg_image_ref i) { PCG_CALL(); if (!i) return 0; return i->cs; }
PCG_EXPORT pcg_bitmap_info PCG(CGImageGetBitmapInfo)(pcg_image_ref i) { PCG_CALL(); if (!i) return 0; return i->info; }
PCG_EXPORT unsigned PCG(CGImageGetAlphaInfo)(pcg_image_ref i) { PCG_CALL(); if (!i) return 0; return i->info & 0x1F; }
PCG_EXPORT pcg_provider_ref PCG(CGImageGetDataProvider)(pcg_image_ref i) { PCG_CALL(); if (!i) return 0; return i->prov; }
PCG_EXPORT const pcg_float *PCG(CGImageGetDecode)(pcg_image_ref i) { PCG_CALL(); if (!i) return 0; return i->decode; }
PCG_EXPORT bool PCG(CGImageGetShouldInterpolate)(pcg_image_ref i) { PCG_CALL(); if (!i) return 0; return i->interpolate; }
PCG_EXPORT int PCG(CGImageGetRenderingIntent)(pcg_image_ref i) { PCG_CALL(); if (!i) return 0; return i->intent; }
PCG_EXPORT bool PCG(CGImageIsMask)(pcg_image_ref i) { PCG_CALL(); if (!i) return 0; return i->mask; }

PCG_EXPORT pcg_image_ref PCG(CGImageCreateWithImageInRect)(pcg_image_ref src, pcg_rect r) {
    PCG_CALL(); img_init();
    pcg_rect b = PCG(CGRectIntegral)(r);
    pcg_rect all = {{0, 0}, {(pcg_float)src->w, (pcg_float)src->h}};
    pcg_rect x = PCG(CGRectIntersection)(b, all);
    if (PCG(CGRectIsNull)(x) || x.size.width <= 0 || x.size.height <= 0) return NULL;
    struct pcg_image *i = pcg_obj_new(PCG_CLS_IMAGE, sizeof *i);
    if (!i) return NULL;
    i->w = (size_t)x.size.width; i->h = (size_t)x.size.height; i->bpc = src->bpc; i->bpp = src->bpp; i->bpr = src->bpr;
    i->info = src->info; i->interpolate = src->interpolate; i->intent = src->intent; i->mask = src->mask;
    i->cs = pcg_obj_retain(src->cs); i->prov = pcg_obj_retain(src->prov); i->clip = pcg_obj_retain(src->clip);
    i->headroom = src->headroom; i->has_headroom = src->has_headroom;
    if (src->keys) { size_t n = (size_t)src->cs->ncomp * 2; i->keys = malloc(n * sizeof(pcg_float)); memcpy(i->keys, src->keys, n * sizeof(pcg_float)); }
    i->off = src->off + (size_t)x.origin.y * src->bpr + (size_t)x.origin.x * (src->bpp / 8);
    if (src->decode) { size_t n = (size_t)src->cs->ncomp * 2; i->decode = malloc(n * sizeof(pcg_float)); memcpy(i->decode, src->decode, n * sizeof(pcg_float)); }
    return i;
}
