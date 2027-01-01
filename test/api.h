/* Same test source, two backends: Apple's headers (macOS) or ours (pcg.h, real names). */
#ifdef PCG_APPLE_TEST
#include <CoreGraphics/CoreGraphics.h>
#else
#include "pcg.h"
typedef pcg_float CGFloat; typedef pcg_point CGPoint; typedef pcg_size CGSize; typedef pcg_rect CGRect;
typedef pcg_vector CGVector; typedef pcg_affine CGAffineTransform;
typedef pcg_colorspace_ref CGColorSpaceRef; typedef pcg_context_ref CGContextRef; typedef pcg_bitmap_info CGBitmapInfo;
typedef pcg_rect_edge CGRectEdge;
typedef pcg_image_ref CGImageRef; typedef pcg_provider_ref CGDataProviderRef; typedef pcg_release_data CGDataProviderReleaseDataCallback;
typedef pcg_color_ref CGColorRef; typedef pcg_path_ref CGPathRef; typedef pcg_path_ref CGMutablePathRef;
typedef pcg_path_element CGPathElement; typedef pcg_path_applier CGPathApplierFunction;
enum { kCGPathElementMoveToPoint = 0, kCGPathElementAddLineToPoint, kCGPathElementAddQuadCurveToPoint, kCGPathElementAddCurveToPoint, kCGPathElementCloseSubpath };
enum { CGRectMinXEdge = 0, CGRectMinYEdge, CGRectMaxXEdge, CGRectMaxYEdge };
enum { kCGImageAlphaNone = 0, kCGImageAlphaPremultipliedLast = 1, kCGImageAlphaPremultipliedFirst = 2,
       kCGImageAlphaNoneSkipLast = 5, kCGImageAlphaNoneSkipFirst = 6 };
enum { kCGBitmapByteOrderDefault = 0, kCGBitmapByteOrder32Little = 0x2000, kCGBitmapByteOrder32Big = 0x4000 };
typedef pcg_gradient_ref CGGradientRef;
typedef int CGInterpolationQuality;
typedef pcg_function_ref CGFunctionRef; typedef pcg_function_callbacks CGFunctionCallbacks; typedef pcg_data_consumer_ref CGDataConsumerRef; typedef pcg_data_consumer_callbacks CGDataConsumerCallbacks;
typedef pcg_event_ref CGEventRef; typedef pcg_event_source_ref CGEventSourceRef; typedef int32_t CGEventSourceStateID;
typedef uint32_t CGEventType; typedef uint32_t CGEventField; typedef uint32_t CGMouseButton; typedef uint16_t CGKeyCode; typedef uint64_t CGEventFlags;
typedef uint64_t CGEventTimestamp; typedef uint32_t CGScrollEventUnit; typedef uint16_t UniChar; typedef unsigned long UniCharCount; typedef uint32_t CGEventSuppressionState;
enum { kCGBlendModeNormal = 0, kCGBlendModeCopy = 17 };
typedef const void *CFDictionaryRef, *CFStringRef, *CFArrayRef, *CFURLRef; typedef void *CFMutableDataRef;
typedef struct CGPDFDocument *CGPDFDocumentRef; typedef struct CGPDFPage *CGPDFPageRef; typedef struct CGPDFDictionary *CGPDFDictionaryRef;
typedef struct CGPDFArray *CGPDFArrayRef; typedef struct CGPDFStream *CGPDFStreamRef; typedef struct CGPDFString *CGPDFStringRef; typedef pdfobj *CGPDFObjectRef;
typedef struct CGPDFContentStream *CGPDFContentStreamRef; typedef struct CGPDFScanner *CGPDFScannerRef; typedef struct CGPDFOperatorTable *CGPDFOperatorTableRef;
typedef int CGPDFObjectType, CGPDFBox, CGPDFDataFormat; typedef unsigned char CGPDFBoolean; typedef long CGPDFInteger; typedef pcg_float CGPDFReal;
typedef const void *CFDataRef, *CFDateRef;
void pdfoutline(void), colorconversion(void);     /* test/outline.c */
extern const void *const kCGPDFContextTitle, *const kCGPDFContextAuthor, *const kCGPDFContextSubject, *const kCGPDFContextCreator, *const kCGPDFContextMediaBox,
    *const kCGPDFContextCropBox, *const kCGPDFContextBleedBox, *const kCGPDFContextTrimBox, *const kCGPDFContextArtBox, *const kCGPDFContextKeywords,
    *const kCGPDFContextOwnerPassword, *const kCGPDFContextUserPassword, *const kCGPDFContextAllowsPrinting, *const kCGPDFContextAllowsCopying;
enum { kCGPDFObjectTypeNull = 1, kCGPDFObjectTypeBoolean, kCGPDFObjectTypeInteger, kCGPDFObjectTypeReal, kCGPDFObjectTypeName, kCGPDFObjectTypeString,
       kCGPDFObjectTypeArray, kCGPDFObjectTypeDictionary, kCGPDFObjectTypeStream };
enum { kCGPDFMediaBox = 0, kCGPDFCropBox, kCGPDFBleedBox, kCGPDFTrimBox, kCGPDFArtBox };
typedef pcg_pattern_ref CGPatternRef; typedef pcg_pattern_callbacks CGPatternCallbacks;
enum { kCGRenderingIntentDefault = 0 };
typedef pcg_font_ref CGFontRef;
enum { kCGTextFill, kCGTextStroke, kCGTextFillStroke, kCGTextInvisible, kCGTextFillClip, kCGTextStrokeClip, kCGTextFillStrokeClip, kCGTextClip };
typedef pcg_shading_ref CGShadingRef; typedef pcg_layer_ref CGLayerRef; typedef pcg_direct_callbacks CGDataProviderDirectCallbacks; typedef pcg_sequential_callbacks CGDataProviderSequentialCallbacks;
typedef pcg_components CGAffineTransformComponents; typedef int CGPDFTagType, CGPathDrawingMode; enum { kCGInterpolationNone = 1 };
typedef struct pcg_psconverter *CGPSConverterRef; typedef pcg_ps_callbacks CGPSConverterCallbacks;
#endif
