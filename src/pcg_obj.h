/* Object base of the slice.  PCG_USE_CF: real CoreFoundation objects (CFRetain/CFRelease/CFGetTypeID work, as on a
 * Mac).  Without it (portable CI, no CF around): plain atomic reference counts. BSD-2-Clause. */
#ifndef PCG_OBJ_H
#define PCG_OBJ_H
#include "pcg.h"
#include <stdlib.h>
#include <string.h>

#ifdef PCG_USE_CF
#include <CoreFoundation/CoreFoundation.h>
/* CFRuntime.h is not in the public SDK: the SPI is declared here with its real layout (LP64) */
typedef struct { uintptr_t _cfisa; uint8_t _cfinfo[4]; uint32_t _rc; } pcg_cfbase;
typedef struct {
    CFIndex version; const char *className; void (*init)(CFTypeRef); CFTypeRef (*copy)(CFAllocatorRef, CFTypeRef);
    void (*finalize)(CFTypeRef); Boolean (*equal)(CFTypeRef, CFTypeRef); CFHashCode (*hash)(CFTypeRef);
    CFStringRef (*copyFormattingDesc)(CFTypeRef, CFDictionaryRef); CFStringRef (*copyDebugDesc)(CFTypeRef);
    void (*reclaim)(CFTypeRef); uint32_t (*refcount)(intptr_t op, CFTypeRef cf);
} pcg_cfclass;
#ifdef __APPLE__
#define PCG_SYM(n) __asm__("_" n)
#else
#define PCG_SYM(n) __asm__(n)
#endif
extern CFTypeID pcg_cf_register(const pcg_cfclass *) PCG_SYM("_CFRuntimeRegisterClass");
extern CFTypeRef pcg_cf_create(CFAllocatorRef, CFTypeID, CFIndex, unsigned char *) PCG_SYM("_CFRuntimeCreateInstance");
#define PCG_OBJ_HEAD pcg_cfbase base;
#else
#define PCG_OBJ_HEAD struct { int rc; int cls; } base;
#endif

enum { PCG_CLS_CONTEXT, PCG_CLS_COLORSPACE, PCG_CLS_COLOR, PCG_CLS_PATH, PCG_CLS_IMAGE, PCG_CLS_PROVIDER, PCG_CLS_GRADIENT, PCG_CLS_EVENT, PCG_CLS_EVENTSOURCE, PCG_CLS_FUNCTION, PCG_CLS_CONSUMER, PCG_CLS_LAYER, PCG_CLS_SHADING, PCG_CLS_PATTERN, PCG_CLS_PDFDOC, PCG_CLS_PDFPAGE, PCG_CLS_PDFCONTENT, PCG_CLS_PDFSCANNER, PCG_CLS_PDFTABLE, PCG_CLS_FONT, PCG_CLS_PSCONVERTER, PCG_CLS_COLORCONVERSION, PCG_CLS_REGION, PCG_CLS_COUNT };
/* allocate a zeroed object of `size` bytes (head included) of class `cls`, retain count 1 */
void *pcg_obj_new(int cls, size_t size);
void *pcg_obj_retain(void *o);
void pcg_obj_release(void *o);
/* class hooks, set by the file that owns the class before the first pcg_obj_new of it */
void pcg_obj_class(int cls, const char *name, void (*finalize)(void *), bool (*equal)(const void *, const void *));
unsigned long pcg_obj_typeid(int cls);
#endif
