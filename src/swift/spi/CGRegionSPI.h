/* The CGRegion calls the Swift value Region is made of.  No SDK header declares them; the names and signatures are those
 * of our src/CGRegion.c.  BSD-2-Clause. */
#include <CoreFoundation/CoreFoundation.h>
#include <stdbool.h>
typedef struct __attribute__((objc_bridge(id))) CGRegion *CGRegionRef;
typedef struct CGRegionIterator *CGRegionEnumeratorRef_pcg;

#pragma clang assume_nonnull begin
CGRegionRef CGRegionRetain(CGRegionRef region);
void CGRegionRelease(CGRegionRef region);
void * _Nullable CGRegionEnumeratorCreate(CGRegionRef region);
CGRect * _Nullable CGRegionEnumeratorGetNextRect(void *enumerator);
void CGRegionEnumeratorRelease(void *enumerator);
CGRegionRef CGRegionCreateEmptyRegion(void) CF_RETURNS_RETAINED;
CGRegionRef CGRegionCreateWithRect(CGRect rect) CF_RETURNS_RETAINED;
CGRegionRef CGRegionCreateUnionWithRegion(CGRegionRef a, CGRegionRef b) CF_RETURNS_RETAINED;
#pragma clang assume_nonnull end
