/* PDF objects and parsing, shared by the CGPDF* files.  BSD-2-Clause. */
#ifndef PCG_PDF_H
#define PCG_PDF_H
#include "pcg_obj.h"

/* values of CGPDFObjectType; PDF_REF is internal (an indirect reference, never handed out) */
enum { PDF_NULL = 1, PDF_BOOL, PDF_INT, PDF_REAL, PDF_NAME, PDF_STRING, PDF_ARRAY, PDF_DICT, PDF_STREAM, PDF_REF };

typedef struct pdfobj pdfobj;
struct CGPDFString { size_t len; uint8_t *bytes; }; /* bytes are followed by a 0 */
struct CGPDFArray { struct CGPDFDocument *doc; size_t n, cap; pdfobj **v; };
struct CGPDFDictionary { struct CGPDFDocument *doc; size_t n, cap; char **key; pdfobj **v; };
struct CGPDFStream { struct CGPDFDictionary dict; const uint8_t *raw; size_t rawlen; int num, gen; };
struct pdfobj {
    uint8_t type;
    union {
        bool b; long i; double r; char *name;
        struct CGPDFString str; struct CGPDFArray arr; struct CGPDFDictionary dict; struct CGPDFStream stm;
        struct { int num, gen; } ref;
    } u;
};

/* everything parsed lives in the arena of its document (or content stream) and dies with it */
struct pdfblock { struct pdfblock *next; size_t used, cap; max_align_t data[]; };
struct pdfarena { struct pdfblock *head; };
void *pdf_alloc(struct pdfarena *a, size_t n);
void pdf_arena_free(struct pdfarena *a);

struct pdflex {
    const uint8_t *p, *end;
    struct pdfarena *arena;
    struct CGPDFDocument *doc; /* NULL in a content stream without a document */
    bool content;              /* a content stream: no indirect references */
    int depth;
};
void pdf_skip_space(struct pdflex *l);
/* the next object; NULL at the end.  A bare keyword (operator, obj, stream ...) is returned in kw with NULL. */
pdfobj *pdf_parse(struct pdflex *l, char *kw, size_t kwn);

struct pdfxref { uint8_t type; /* 0 free, 1 at offset, 2 in an object stream */ int gen; size_t off; int stm, idx; pdfobj *obj; bool loading; };
struct CGPDFPage { PCG_OBJ_HEAD struct CGPDFDocument *doc; struct CGPDFDictionary *dict; size_t number; };
void pdf_doc_init(void);
struct CGPDFPage *pdf_page_new(void);

struct CGPDFDocument {
    PCG_OBJ_HEAD
    void *provider; const uint8_t *data; size_t size;
    struct pdfarena arena;
    struct pdfxref *xref; size_t nxref;
    struct CGPDFDictionary *trailer, *catalog, *info;
    struct CGPDFPage **pages; size_t npages;
    int major, minor;
    bool encrypted, unlocked;
    const void *outline;                  /* the CFDictionary CGPDFDocumentGetOutline made */
};

pdfobj *pdf_load(struct CGPDFDocument *d, int num);          /* indirect object by number; never a PDF_REF */
pdfobj *pdf_resolve(struct CGPDFDocument *d, pdfobj *o);     /* follows references; NULL for a dangling one */
bool pdf_open(struct CGPDFDocument *d);                      /* xref, trailer, catalog, pages */
pdfobj *pdf_dict_get(struct CGPDFDictionary *d, const char *key);                 /* resolved */
struct CGPDFDictionary *pdf_dict_dict(struct CGPDFDictionary *d, const char *key);
struct CGPDFArray *pdf_dict_array(struct CGPDFDictionary *d, const char *key);
const char *pdf_dict_name(struct CGPDFDictionary *d, const char *key);
struct CGPDFStream *pdf_dict_stream(struct CGPDFDictionary *d, const char *key);
pdfobj *pdf_array_get(struct CGPDFArray *a, size_t i);       /* resolved */
bool pdf_number(pdfobj *o, double *v);
double pdf_array_num(struct CGPDFArray *a, size_t i, double dflt);
void pdf_array_push(struct pdfarena *ar, struct CGPDFArray *a, pdfobj *o);
void pdf_dict_put(struct pdfarena *ar, struct CGPDFDictionary *d, char *key, pdfobj *o);

/* the decoded bytes of a stream (malloc'ed).  format: 0 raw, 1 JPEG, 2 JPEG 2000 (the image filter is left on) */
uint8_t *pdf_stream_data(struct CGPDFStream *s, size_t *len, int *format);
#endif
