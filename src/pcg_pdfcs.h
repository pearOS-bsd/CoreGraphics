/* Content streams: operands and operators, shared by the scanner and the page drawing.  BSD-2-Clause. */
#ifndef PCG_PDFCS_H
#define PCG_PDFCS_H
#include "pcg_pdf.h"

struct pdfops {
    struct pdflex lex;
    uint8_t *data; /* the decoded streams, one after the other */
    struct pdfarena arena;
    pdfobj *stack[512]; int n; bool keep;
};
bool pdf_ops_open(struct pdfops *o, struct CGPDFDocument *d, struct CGPDFStream *const *streams, size_t count);
/* the next operator with its operands on the stack; false at the end.  An inline image is the operator "EI" with a
 * stream on the stack.  The stack is emptied on the next call unless keep is set. */
bool pdf_ops_next(struct pdfops *o, char *op, size_t opn);
void pdf_ops_discard(struct pdfops *o, const char *op);
void pdf_ops_close(struct pdfops *o);

struct CGPDFContentStream {
    PCG_OBJ_HEAD
    struct CGPDFDocument *doc;
    struct CGPDFStream **streams; size_t nstreams;
    struct CGPDFDictionary *resources;
    struct CGPDFContentStream *parent;
};
pdfobj *pdf_page_attr(struct CGPDFPage *p, const char *key);
/* the page's content streams (malloc'ed list) */
struct CGPDFStream **pdf_page_contents(struct CGPDFPage *p, size_t *count);
#endif
