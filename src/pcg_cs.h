#ifndef PCG_CS_H
#define PCG_CS_H
#include "pcg_obj.h"
#include "pcg_profile.h"
enum { PCG_CS_RGB = 1, PCG_CS_GRAY = 2, PCG_CS_CMYK = 3, PCG_CS_LAB = 4, PCG_CS_XYZ = 5, PCG_CS_INDEXED = 6, PCG_CS_PATTERN = 7 };
enum { PCG_CSF_WIDE = 1, PCG_CSF_EXTENDED = 2, PCG_CSF_PQ = 4, PCG_CSF_HLG = 8 };
struct pcg_colorspace { PCG_OBJ_HEAD int model; int ncomp; const char *name; bool device; int flags; pcg_cf namestr;
    pcg_colorspace_ref under; /* indexed: the table's space; pattern: the space a stencil is coloured in */
    uint8_t *table; size_t ntable; /* indexed: ntable entries of under->ncomp bytes */
    struct pcg_profile *prof; /* NULL for the named spaces */ };
struct pcg_color { PCG_OBJ_HEAD pcg_colorspace_ref cs; int ncomp; pcg_float comp[6]; /* components, alpha last */ struct pcg_pattern *pattern; float headroom; bool has_headroom; };
struct pcg_gradient { PCG_OBJ_HEAD pcg_colorspace_ref cs; int ncomp; size_t n; pcg_float *loc; pcg_float *comp; /* n stops of ncomp+1 components */ int conic_count; /* size of the conic table drawn last */ };
pcg_colorspace_ref pcg_cs_named(const char *name);
void pcg_cs_class(void);
/* content headroom (HDR) of a space: 0 standard range (1.0), 1 extended range (0 = unknown), 2 PQ or HLG (1000/203) */
int pcg_cs_headroom_class(pcg_colorspace_ref cs);
float pcg_cs_default_headroom(pcg_colorspace_ref cs);
pcg_colorspace_ref pcg_cs_new(int model, int ncomp, const char *name, int flags);
/* the matrix and curves of a space, built in or from data; false when it has none */
bool pcg_cs_describe(pcg_colorspace_ref cs, struct pcg_profile *out);
/* components of src (alpha last) as components of dst (alpha last) */
void pcg_convert(pcg_colorspace_ref src, const pcg_float *in, pcg_colorspace_ref dst, pcg_float *out);
#endif
