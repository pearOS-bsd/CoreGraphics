#ifndef PCG_FN_H
#define PCG_FN_H
#include "pcg_obj.h"
struct pcg_function { PCG_OBJ_HEAD void *info; size_t din, dout; pcg_float *domain, *range; pcg_function_callbacks cb; };
#endif
