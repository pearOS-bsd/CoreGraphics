/* Object base of the slice.  PCG_USE_CF: real CoreFoundation objects (CFRetain/CFRelease/CFGetTypeID work, as on a
 * Mac).  Without it (portable CI, no CF around): plain atomic reference counts. BSD-2-Clause. */
#ifndef PCG_OBJ_H
#define PCG_OBJ_H
#include "pcg.h"
#include <stdlib.h>
#include <string.h>

#ifdef PCG_USE_CF
#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFRuntime.h>
#define PCG_OBJ_HEAD CFRuntimeBase base;
#else
#define PCG_OBJ_HEAD struct { int rc; int cls; } base;
#endif

enum { PCG_CLS_CONTEXT, PCG_CLS_COLORSPACE, PCG_CLS_COLOR, PCG_CLS_PATH, PCG_CLS_COUNT };
/* allocate a zeroed object of `size` bytes (head included) of class `cls`, retain count 1 */
void *pcg_obj_new(int cls, size_t size);
void *pcg_obj_retain(void *o);
void pcg_obj_release(void *o);
/* class hooks, set by the file that owns the class before the first pcg_obj_new of it */
void pcg_obj_class(int cls, const char *name, void (*finalize)(void *), bool (*equal)(const void *, const void *));
unsigned long pcg_obj_typeid(int cls);
#endif
