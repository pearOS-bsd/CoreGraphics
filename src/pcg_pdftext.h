/* Text in the content of a PDF page: its fonts and the showing of its strings.  BSD-2-Clause. */
#ifndef PCG_PDFTEXT_H
#define PCG_PDFTEXT_H
#include "pcg_pdf.h"

struct pdffont;
/* the text part of the graphics state */
struct pdftext {
    struct pdffont *font;
    double size, tc, tw, th, tl, ts; /* th is Tz / 100 */
    int mode;                        /* Tr */
};
/* the font a font dictionary describes; kept in *cache */
struct pdffont *pdf_font_get(struct pdffont **cache, struct CGPDFDictionary *dict);
void pdf_font_free(struct pdffont *cache);
/* show a string at *tm (the text matrix), which moves past it; the context has the colours and line state */
void pdf_text_show(pcg_context_ref c, const struct pdftext *t, pcg_affine *tm, const uint8_t *s, size_t n);
#endif
