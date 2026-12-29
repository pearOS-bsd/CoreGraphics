#ifndef PCG_CS_H
#define PCG_CS_H
#include "pcg_obj.h"
enum { PCG_CS_RGB = 1, PCG_CS_GRAY = 2, PCG_CS_CMYK = 3, PCG_CS_LAB = 4, PCG_CS_XYZ = 5, PCG_CS_INDEXED = 6, PCG_CS_PATTERN = 7 };
enum { PCG_CSF_WIDE = 1, PCG_CSF_EXTENDED = 2, PCG_CSF_PQ = 4, PCG_CSF_HLG = 8 };
struct pcg_colorspace { PCG_OBJ_HEAD int model; int ncomp; const char *name; bool device; int flags; pcg_cf namestr;
    pcg_colorspace_ref under; /* indexed: the table's space; pattern: the space a stencil is coloured in */
    uint8_t *table; size_t ntable; };
struct pcg_color { PCG_OBJ_HEAD pcg_colorspace_ref cs; int ncomp; pcg_float comp[6]; /* components, alpha last */ struct pcg_pattern *pattern; };
struct pcg_gradient { PCG_OBJ_HEAD pcg_colorspace_ref cs; int ncomp; size_t n; pcg_float *loc; pcg_float *comp; /* n stops of ncomp+1 components */ };
pcg_colorspace_ref pcg_cs_named(const char *name);
void pcg_cs_class(void);
/* components of src (alpha last) as components of dst (alpha last) */
void pcg_convert(pcg_colorspace_ref src, const pcg_float *in, pcg_colorspace_ref dst, pcg_float *out);
#endif
