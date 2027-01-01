/* C interface to ClipperLib for the CGPath boolean operations.  BSD-2-Clause. */
#ifndef PCG_CLIP_H
#define PCG_CLIP_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
/* the layout of ClipperLib::IntPoint as built here: grid position and up to two (subpath, position) pairs */
typedef struct pcg_ipt { long long x, y; long long id[2]; double t[2]; } pcg_ipt;
typedef struct pcg_ipath { pcg_ipt *pt; size_t n, cap; } pcg_ipath;
typedef struct pcg_ipaths { pcg_ipath *p; size_t n, cap; } pcg_ipaths;
void pcg_ipath_add(pcg_ipath *path, pcg_ipt pt);
void pcg_ipaths_add(pcg_ipaths *paths, pcg_ipath path); /* takes the points over */
void pcg_ipaths_free(pcg_ipaths *paths);
/* op: 0 intersection, 1 union, 2 difference, 3 xor.  Returns 0 on success; out is filled in ClipperLib's order. */
int pcg_clip(int op, const pcg_ipaths *subject, const pcg_ipaths *clip, int subject_evenodd, int clip_evenodd, pcg_ipaths *out);
#ifdef __cplusplus
}
#endif
#endif
