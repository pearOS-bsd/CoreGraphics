#ifndef PCG_PATH_H
#define PCG_PATH_H
#include "pcg_obj.h"
enum { EL_MOVE = 0, EL_LINE = 1, EL_QUAD = 2, EL_CURVE = 3, EL_CLOSE = 4 };
struct pcg_path {
    PCG_OBJ_HEAD
    int n, cap;
    unsigned char *type;
    pcg_point *pt;       /* points, in element order */
    int npt, ptcap;
    pcg_point cur, start;
    bool hascur;
    bool prim, building; pcg_rect primrect; /* a lone rect or ellipse: Apple reports the rect itself as bounding box */
};
#endif
