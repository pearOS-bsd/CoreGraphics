/* Same test source, two backends: Apple's headers (macOS) or ours (pcg.h, real names). */
#ifdef PCG_APPLE_TEST
#include <CoreGraphics/CoreGraphics.h>
#else
#include "pcg.h"
typedef pcg_float CGFloat; typedef pcg_point CGPoint; typedef pcg_size CGSize; typedef pcg_rect CGRect;
typedef pcg_vector CGVector; typedef pcg_affine CGAffineTransform; typedef pcg_components CGAffineTransformComponents;
typedef pcg_colorspace_ref CGColorSpaceRef; typedef pcg_context_ref CGContextRef; typedef pcg_bitmap_info CGBitmapInfo;
typedef pcg_rect_edge CGRectEdge;
enum { CGRectMinXEdge = 0, CGRectMinYEdge, CGRectMaxXEdge, CGRectMaxYEdge };
enum { kCGImageAlphaNone = 0, kCGImageAlphaPremultipliedLast = 1, kCGImageAlphaPremultipliedFirst = 2,
       kCGImageAlphaNoneSkipLast = 5, kCGImageAlphaNoneSkipFirst = 6 };
enum { kCGBitmapByteOrderDefault = 0, kCGBitmapByteOrder32Little = 0x2000, kCGBitmapByteOrder32Big = 0x4000 };
enum { kCGBlendModeNormal = 0, kCGBlendModeCopy = 17 };
#endif
