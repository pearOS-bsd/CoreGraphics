#ifndef PCG_CS_H
#define PCG_CS_H
#include "pcg_obj.h"
enum { PCG_CS_RGB = 1, PCG_CS_GRAY = 2, PCG_CS_CMYK = 3 };
struct pcg_colorspace { PCG_OBJ_HEAD int model; int ncomp; const char *name; bool device; pcg_cf namestr; };
struct pcg_color { PCG_OBJ_HEAD pcg_colorspace_ref cs; int ncomp; pcg_float comp[6]; /* components, alpha last */ };
pcg_colorspace_ref pcg_cs_named(const char *name);
#endif
