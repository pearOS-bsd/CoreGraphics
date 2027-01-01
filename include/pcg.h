/*
 * pcg.h - pearOS CoreGraphics slice: types and function declarations.
 * BSD-2-Clause.  Layout and names follow the public CoreGraphics API (LP64).
 *
 * PCG(name) is the exported name.  Normal build: the real Apple name.
 * Interposer build (-DPCG_PREFIX): pcg_<name>, so that a dylib can replace
 * Apple's functions through __DATA,__interpose without a name clash.
 */
#ifndef PCG_H
#define PCG_H
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include <float.h>
#include <math.h>

#ifdef PCG_PREFIX
#define PCG(n) pcg_##n
#else
#define PCG(n) n
#endif
#define PCG_EXPORT __attribute__((visibility("default")))

typedef double pcg_float;

typedef struct { pcg_float x, y; } pcg_point;
typedef struct { pcg_float width, height; } pcg_size;
typedef struct { pcg_point origin; pcg_size size; } pcg_rect;
typedef struct { pcg_float dx, dy; } pcg_vector;
typedef struct { pcg_float a, b, c, d, tx, ty; } pcg_affine;

typedef enum { PCG_MIN_X_EDGE = 0, PCG_MIN_Y_EDGE = 1, PCG_MAX_X_EDGE = 2, PCG_MAX_Y_EDGE = 3 } pcg_rect_edge;

/* number of calls into this library; exported as pcg_calls for the tests */
extern volatile unsigned long pcg_calls;
#define PCG_CALL() (__atomic_fetch_add(&pcg_calls, 1, __ATOMIC_RELAXED))


/* ---- colour spaces and bitmap contexts (slice) ---- */
typedef struct pcg_colorspace *pcg_colorspace_ref;
typedef struct pcg_context *pcg_context_ref;
typedef struct pcg_color *pcg_color_ref;
typedef struct pcg_path *pcg_path_ref;
typedef struct pcg_image *pcg_image_ref;
typedef struct pcg_provider *pcg_provider_ref;
typedef struct pcg_gradient *pcg_gradient_ref;
typedef struct pcg_function *pcg_function_ref;
typedef struct pcg_shading *pcg_shading_ref;
typedef struct pcg_data_consumer *pcg_data_consumer_ref;
typedef void (*pcg_function_evaluate)(void *info, const pcg_float *in, pcg_float *out);
typedef void (*pcg_function_release)(void *info);
typedef struct { unsigned version; pcg_function_evaluate evaluate; pcg_function_release releaseInfo; } pcg_function_callbacks;
typedef size_t (*pcg_consumer_put)(void *info, const void *buffer, size_t count);
typedef void (*pcg_consumer_release)(void *info);
typedef struct { pcg_consumer_put putBytes; pcg_consumer_release releaseConsumer; } pcg_data_consumer_callbacks;
typedef struct pcg_event *pcg_event_ref;
struct pcg_conversion; /* CGColorConversionInfo */
typedef struct { uint32_t version; uint32_t info; size_t bpc, bpp, row; } pcg_buffer_format; /* CGColorBufferFormat */
/* CGColorDataFormat */
typedef struct { uint32_t version; const void *space; uint32_t info; size_t bpc, row; int intent; pcg_float *decode; } pcg_data_format;
typedef struct pcg_event_source *pcg_event_source_ref;
typedef void (*pcg_release_data)(void *info, const void *data, size_t size);
typedef const void *pcg_cf;  /* CFStringRef and other CF types: same ABI, header-free */
typedef struct { int type; pcg_point *points; } pcg_path_element;
typedef void (*pcg_path_applier)(void *info, const pcg_path_element *element);
typedef uint32_t pcg_bitmap_info;
typedef struct pcg_layer *pcg_layer_ref;
typedef struct pcg_region *pcg_region_ref;
struct pcg_region_enum;
/* a walk over the records that the caller keeps on its stack (CGRegionForwardEnumerator) */
typedef struct { const int32_t *band, *next; int left; } pcg_region_fwd;
typedef struct { unsigned version; const void *(*getBytePointer)(void *info); void (*releaseBytePointer)(void *info, const void *pointer);
    size_t (*getBytesAtPosition)(void *info, void *buffer, off_t position, size_t count); void (*releaseInfo)(void *info); } pcg_direct_callbacks;
typedef struct { unsigned version; size_t (*getBytes)(void *info, void *buffer, size_t count); off_t (*skipForward)(void *info, off_t count);
    void (*rewind)(void *info); void (*releaseInfo)(void *info); } pcg_sequential_callbacks;
/* PDF objects, under Apple's struct names */
struct CGPDFDocument; struct CGPDFPage; struct CGPDFDictionary; struct CGPDFArray; struct CGPDFStream; struct CGPDFString;
struct CGPDFContentStream; struct CGPDFOperatorTable; struct CGPDFScanner;
typedef struct pdfobj pdfobj; /* CGPDFObject */
typedef void (*pcg_pdf_opfn)(struct CGPDFScanner *scanner, void *info);
typedef struct pcg_pattern *pcg_pattern_ref;
typedef struct { unsigned version; void (*drawPattern)(void *info, struct pcg_context *c); void (*releaseInfo)(void *info); } pcg_pattern_callbacks;
typedef struct pcg_font *pcg_font_ref;
/* CGAffineTransformComponents and CGPSConverterCallbacks */
typedef struct { pcg_size scale; pcg_float horizontalShear, rotation; pcg_vector translation; } pcg_components;
typedef struct {
    unsigned version;
    void (*beginDocument)(void *info);
    void (*endDocument)(void *info, bool success);
    void (*beginPage)(void *info, size_t page, pcg_cf dict);
    void (*endPage)(void *info, size_t page, pcg_cf dict);
    void (*noteProgress)(void *info);
    void (*noteMessage)(void *info, pcg_cf message);
    void (*releaseInfo)(void *info);
} pcg_ps_callbacks;
struct pcg_psconverter;
#include "pcg_decls.h"
#endif
