#ifndef PCG_IMAGE_H
#define PCG_IMAGE_H
#include "pcg_obj.h"
#include "pcg_cs.h"
enum { PCG_PROV_PLAIN = 0, PCG_PROV_DIRECT, PCG_PROV_SEQUENTIAL };
struct pcg_provider {
    PCG_OBJ_HEAD
    void *info; const void *data; size_t size; pcg_release_data release;
    pcg_cf cfdata; /* PCG_USE_CF: the CFData it keeps alive */
    int kind;      /* PCG_PROV_*: callback providers read their bytes when first asked */
    union { pcg_direct_callbacks direct; pcg_sequential_callbacks seq; } cb;
    void *cache;   /* bytes read through callbacks */
};
struct pcg_image {
    PCG_OBJ_HEAD
    size_t w, h, bpc, bpp, bpr;
    pcg_colorspace_ref cs; pcg_bitmap_info info; pcg_provider_ref prov;
    size_t off; /* byte offset of the first pixel in the provider's data (sub-images) */
    pcg_float *decode; bool interpolate; int intent; bool mask;
    pcg_cf props; /* CGImageSetProperty */
    pcg_image_ref clip; /* CGImageCreateWithMask: the mask applied when drawing */
    float headroom; bool has_headroom; /* set by the *ContentHeadroom calls; otherwise it follows the colour space */
    pcg_float *keys; /* CGImageCreateWithMaskingColors: min, max per component (raw samples) */
};
const uint8_t *pcg_provider_bytes(pcg_provider_ref p);
size_t pcg_provider_size(pcg_provider_ref p);
#endif
