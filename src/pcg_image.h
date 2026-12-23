#ifndef PCG_IMAGE_H
#define PCG_IMAGE_H
#include "pcg_obj.h"
#include "pcg_cs.h"
struct pcg_provider {
    PCG_OBJ_HEAD
    void *info; const void *data; size_t size; pcg_release_data release;
    pcg_cf cfdata; /* PCG_USE_CF: the CFData it keeps alive */
};
struct pcg_image {
    PCG_OBJ_HEAD
    size_t w, h, bpc, bpp, bpr;
    pcg_colorspace_ref cs; pcg_bitmap_info info; pcg_provider_ref prov;
    size_t off; /* byte offset of the first pixel in the provider's data (sub-images) */
    pcg_float *decode; bool interpolate; int intent; bool mask;
};
const uint8_t *pcg_provider_bytes(pcg_provider_ref p);
size_t pcg_provider_size(pcg_provider_ref p);
#endif
