/* Data providers over callbacks, files and URLs; data consumers over CFData and URLs; image copies and masks.
 * BSD-2-Clause.  Checked on macOS 26.7.2 (test/more.inc, sections "providers", "masks"). */
#include "pcg_image.h"
#include <stdio.h>

static pcg_provider_ref provider_of(void *info, const void *data, size_t size, pcg_release_data release) {
    return PCG(CGDataProviderCreateWithData)(info, data, size, release);
}
PCG_EXPORT pcg_provider_ref PCG(CGDataProviderCreateDirect)(void *info, off_t size, const pcg_direct_callbacks *cb) {
    PCG_CALL();
    if (!cb || cb->version != 0 || size < 0 || (!cb->getBytePointer && !cb->getBytesAtPosition)) return NULL;
    pcg_provider_ref p = provider_of(info, NULL, (size_t)size, NULL);
    if (p) { p->kind = PCG_PROV_DIRECT; p->cb.direct = *cb; }
    return p;
}
PCG_EXPORT pcg_provider_ref PCG(CGDataProviderCreateSequential)(void *info, const pcg_sequential_callbacks *cb) {
    PCG_CALL();
    if (!cb || cb->version != 0 || !cb->getBytes) return NULL;
    pcg_provider_ref p = provider_of(info, NULL, 0, NULL);
    if (p) { p->kind = PCG_PROV_SEQUENTIAL; p->cb.seq = *cb; }
    return p;
}
static void free_data(void *info, const void *data, size_t size) { (void)info; (void)size; free((void *)data); }
static pcg_provider_ref file_provider(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    size_t cap = 1 << 16, n = 0, got;
    unsigned char *d = malloc(cap);
    while (d && (got = fread(d + n, 1, cap - n, f)) > 0) {
        n += got;
        if (n == cap) { unsigned char *m = realloc(d, cap *= 2); if (!m) free(d); d = m; }
    }
    fclose(f);
    if (!d) return NULL;
    pcg_provider_ref p = provider_of(NULL, d, n, free_data);
    if (!p) free(d);
    return p;
}
PCG_EXPORT pcg_provider_ref PCG(CGDataProviderCreateWithFilename)(const char *path) { PCG_CALL(); return path ? file_provider(path) : NULL; }

#ifdef PCG_USE_CF
static bool url_path(pcg_cf url, char *buf, size_t n) { return url && CFURLGetFileSystemRepresentation((CFURLRef)url, true, (UInt8 *)buf, (CFIndex)n); }
PCG_EXPORT pcg_provider_ref PCG(CGDataProviderCreateWithURL)(pcg_cf url) {
    PCG_CALL(); char path[4096]; return url_path(url, path, sizeof path) ? file_provider(path) : NULL;
}
/* consumers of our own: the callbacks write into the CFData or the file (used by PDF and image writers) */
static size_t put_data(void *info, const void *b, size_t n) { CFDataAppendBytes(info, b, (CFIndex)n); return n; }
static void rel_data(void *info) { CFRelease(info); }
static size_t put_file(void *info, const void *b, size_t n) { return fwrite(b, 1, n, info); }
static void rel_file(void *info) { fclose(info); }
PCG_EXPORT pcg_data_consumer_ref PCG(CGDataConsumerCreateWithCFData)(pcg_cf data) {
    PCG_CALL();
    if (!data) return NULL;
    pcg_data_consumer_callbacks cb = {put_data, rel_data};
    return PCG(CGDataConsumerCreate)((void *)CFRetain((CFTypeRef)data), &cb);
}
PCG_EXPORT pcg_data_consumer_ref PCG(CGDataConsumerCreateWithURL)(pcg_cf url) {
    PCG_CALL();
    char path[4096];
    FILE *f = url_path(url, path, sizeof path) ? fopen(path, "wb") : NULL;
    if (!f) return NULL;
    pcg_data_consumer_callbacks cb = {put_file, rel_file};
    return PCG(CGDataConsumerCreate)(f, &cb);
}
#else
PCG_EXPORT pcg_provider_ref PCG(CGDataProviderCreateWithURL)(pcg_cf url) { PCG_CALL(); (void)url; return NULL; }
PCG_EXPORT pcg_data_consumer_ref PCG(CGDataConsumerCreateWithCFData)(pcg_cf data) { PCG_CALL(); (void)data; return NULL; }
PCG_EXPORT pcg_data_consumer_ref PCG(CGDataConsumerCreateWithURL)(pcg_cf url) { PCG_CALL(); (void)url; return NULL; }
#endif

/* ---- image copies and masks ---- */
static struct pcg_image *image_dup(const struct pcg_image *src) {
    struct pcg_image *i = pcg_obj_new(PCG_CLS_IMAGE, sizeof *i);
    if (!i) return NULL;
    i->w = src->w; i->h = src->h; i->bpc = src->bpc; i->bpp = src->bpp; i->bpr = src->bpr; i->info = src->info;
    i->off = src->off; i->interpolate = src->interpolate; i->intent = src->intent; i->mask = src->mask;
    i->cs = pcg_obj_retain(src->cs); i->prov = pcg_obj_retain(src->prov); i->clip = pcg_obj_retain(src->clip);
    if (src->decode) {
        size_t n = src->mask ? 2 : (size_t)src->cs->ncomp * 2;
        i->decode = malloc(n * sizeof(pcg_float));
        memcpy(i->decode, src->decode, n * sizeof(pcg_float));
    }
    return i;
}
PCG_EXPORT pcg_image_ref PCG(CGImageCreateCopy)(pcg_image_ref src) { PCG_CALL(); return src ? image_dup(src) : NULL; }
PCG_EXPORT pcg_image_ref PCG(CGImageCreateCopyWithColorSpace)(pcg_image_ref src, pcg_colorspace_ref cs) {
    PCG_CALL();
    if (!src || !cs || src->mask || cs->ncomp != src->cs->ncomp) return NULL;
    struct pcg_image *i = image_dup(src);
    if (i) { pcg_obj_release(i->cs); i->cs = pcg_obj_retain(cs); }
    return i;
}
PCG_EXPORT pcg_image_ref PCG(CGImageMaskCreate)(size_t w, size_t h, size_t bpc, size_t bpp, size_t bpr, pcg_provider_ref prov,
                                                const pcg_float *decode, bool interpolate) {
    PCG_CALL();
    if (!w || !h || !prov || (bpc != 1 && bpc != 2 && bpc != 4 && bpc != 8) || bpp < bpc || bpr < (w * bpp + 7) / 8) return NULL;
    PCG(CGImageGetTypeID)(); /* registers the class */
    struct pcg_image *i = pcg_obj_new(PCG_CLS_IMAGE, sizeof *i);
    if (!i) return NULL;
    i->w = w; i->h = h; i->bpc = bpc; i->bpp = bpp; i->bpr = bpr; i->prov = pcg_obj_retain(prov); i->interpolate = interpolate; i->mask = true;
    if (decode) { i->decode = malloc(2 * sizeof(pcg_float)); memcpy(i->decode, decode, 2 * sizeof(pcg_float)); }
    return i;
}
/* the mask (an image mask or a DeviceGray image) stays beside the picture and is applied when the picture is drawn */
PCG_EXPORT pcg_image_ref PCG(CGImageCreateWithMask)(pcg_image_ref src, pcg_image_ref mask) {
    PCG_CALL();
    if (!src || !mask || src->mask || (!mask->mask && (mask->cs->ncomp != 1 || (mask->info & 0x1F) != 0))) return NULL;
    struct pcg_image *i = image_dup(src);
    if (i) { pcg_obj_release(i->clip); i->clip = pcg_obj_retain(mask); }
    return i;
}
