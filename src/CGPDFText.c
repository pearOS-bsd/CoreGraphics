/* Text of PDF pages (PDF 32000-1, 9): embedded TrueType and OpenType fonts (simple, or Type0 with Identity
 * encoding); a font that is not embedded, or in a form HarfBuzz cannot read (Type 1, bare CFF), is replaced by an
 * installed one, set at the PDF's widths.  Text clipping modes paint without clipping.  BSD-2-Clause. */
#include "pcg_pdftext.h"
#include "pcg_font.h"
#include <hb-ot.h>
#include <stdlib.h>
#include <string.h>

struct pdffont {
    struct pdffont *next;
    const struct CGPDFDictionary *dict;
    pcg_font_ref font;
    bool two;                 /* Type0: two bytes a character, the code is the CID */
    double width[256];        /* simple fonts, thousandths; -1: the font's own */
    uint16_t gid[256];
    struct CGPDFArray *w;     /* CID widths */
    double dw;
    uint8_t *cidmap; size_t ncidmap;
};

/* the upper halves of the two encodings simple fonts use (0x80..0xff) */
static const uint16_t winansi[32] = {0x20ac, 0, 0x201a, 0x192, 0x201e, 0x2026, 0x2020, 0x2021, 0x2c6, 0x2030, 0x160, 0x2039, 0x152, 0, 0x17d, 0,
                                     0, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x2dc, 0x2122, 0x161, 0x203a, 0x153, 0, 0x17e, 0x178};
static const uint16_t macroman[128] = {
    0xc4, 0xc5, 0xc7, 0xc9, 0xd1, 0xd6, 0xdc, 0xe1, 0xe0, 0xe2, 0xe4, 0xe3, 0xe5, 0xe7, 0xe9, 0xe8, 0xea, 0xeb, 0xed, 0xec, 0xee, 0xef, 0xf1, 0xf3, 0xf2, 0xf4, 0xf6, 0xf5, 0xfa, 0xf9, 0xfb, 0xfc,
    0x2020, 0xb0, 0xa2, 0xa3, 0xa7, 0x2022, 0xb6, 0xdf, 0xae, 0xa9, 0x2122, 0xb4, 0xa8, 0x2260, 0xc6, 0xd8, 0x221e, 0xb1, 0x2264, 0x2265, 0xa5, 0xb5, 0x2202, 0x2211, 0x220f, 0x3c0, 0x222b, 0xaa, 0xba, 0x3a9, 0xe6, 0xf8,
    0xbf, 0xa1, 0xac, 0x221a, 0x192, 0x2248, 0x2206, 0xab, 0xbb, 0x2026, 0xa0, 0xc0, 0xc3, 0xd5, 0x152, 0x153, 0x2013, 0x2014, 0x201c, 0x201d, 0x2018, 0x2019, 0xf7, 0x25ca, 0xff, 0x178, 0x2044, 0x20ac, 0x2039, 0x203a, 0xfb01, 0xfb02,
    0x2021, 0xb7, 0x201a, 0x201e, 0x2030, 0xc2, 0xca, 0xc1, 0xcb, 0xc8, 0xcd, 0xce, 0xcf, 0xcc, 0xd3, 0xd4, 0xf8ff, 0xd2, 0xda, 0xdb, 0xd9, 0x131, 0x2c6, 0x2dc, 0xaf, 0x2d8, 0x2d9, 0x2da, 0xb8, 0x2dd, 0x2db, 0x2c7};

static void free_bytes(void *info, const void *data, size_t size) { (void)info; (void)size; free((void *)data); }
static pcg_font_ref embedded(struct CGPDFDictionary *descriptor) {
    static const char *const keys[3] = {"FontFile2", "FontFile3", "FontFile"};
    for (int i = 0; descriptor && i < 3; i++) {
        struct CGPDFStream *s = pdf_dict_stream(descriptor, keys[i]);
        if (!s) continue;
        size_t len;
        int format;
        uint8_t *d = pdf_stream_data(s, &len, &format);
        if (!d) continue;
        pcg_provider_ref p = PCG(CGDataProviderCreateWithData)(NULL, d, len, free_bytes);
        if (!p) { free(d); continue; }
        pcg_font_ref f = PCG(CGFontCreateWithDataProvider)(p); /* NULL for what is not an sfnt */
        PCG(CGDataProviderRelease)(p);
        if (f) return f;
    }
    return NULL;
}
/* an installed font for one the file does not carry */
static pcg_font_ref substitute(const char *base) {
#ifdef PCG_USE_CF
    if (base && strlen(base) > 7 && base[6] == '+') base += 7;
    bool bold = base && strstr(base, "Bold"), slant = base && (strstr(base, "Italic") || strstr(base, "Oblique"));
    int family = base && strstr(base, "Courier") ? 1 : base && strstr(base, "Times") ? 2 : 0;
    static const char *const names[3][4] = {
        {"Helvetica", "Helvetica-Bold", "Helvetica-Oblique", "Helvetica-BoldOblique"},
        {"Courier", "Courier-Bold", "Courier-Oblique", "Courier-BoldOblique"},
        {"Times-Roman", "Times-Bold", "Times-Italic", "Times-BoldItalic"}};
    const char *want[2] = {base, names[family][(bold ? 1 : 0) + (slant ? 2 : 0)]};
    for (int i = 0; i < 2; i++) {
        CFStringRef n = want[i] ? CFStringCreateWithCString(NULL, want[i], kCFStringEncodingUTF8) : NULL;
        pcg_font_ref f = n ? PCG(CGFontCreateWithFontName)(n) : NULL;
        if (n) CFRelease(n);
        if (f) return f;
    }
#else
    (void)base;
#endif
    return NULL;
}
static uint16_t glyph_for(struct pdffont *f, unsigned code, const char *encoding, const char *name) {
    hb_font_t *hb = f->font->font;
    hb_codepoint_t g = 0;
    if (name) {
        if (hb_font_get_glyph_from_name(hb, name, -1, &g)) return (uint16_t)g;
        if (name[0] == 'u' && name[1] == 'n' && name[2] == 'i' && hb_font_get_nominal_glyph(hb, (hb_codepoint_t)strtoul(name + 3, NULL, 16), &g)) return (uint16_t)g;
    }
    unsigned u = code;
    if (code >= 128) {
        if (encoding && !strcmp(encoding, "MacRomanEncoding")) u = macroman[code - 128];
        else if (code < 160) u = winansi[code - 128];
    }
    if (u && hb_font_get_nominal_glyph(hb, u, &g)) return (uint16_t)g;
    if (hb_font_get_nominal_glyph(hb, 0xf000 + code, &g) || hb_font_get_nominal_glyph(hb, code, &g)) return (uint16_t)g;
    return (uint16_t)(code < f->font->nglyphs ? code : 0);
}
struct pdffont *pdf_font_get(struct pdffont **cache, struct CGPDFDictionary *dict) {
    if (!dict) return NULL;
    for (struct pdffont *f = *cache; f; f = f->next) if (f->dict == dict) return f;
    struct pdffont *f = calloc(1, sizeof *f);
    if (!f) return NULL;
    f->dict = dict; f->next = *cache; *cache = f;
    const char *type = pdf_dict_name(dict, "Subtype"), *base = pdf_dict_name(dict, "BaseFont");
    struct CGPDFDictionary *desc = pdf_dict_dict(dict, "FontDescriptor");
    if (type && !strcmp(type, "Type0")) {
        struct CGPDFArray *kids = pdf_dict_array(dict, "DescendantFonts");
        pdfobj *kid = kids ? pdf_array_get(kids, 0) : NULL;
        struct CGPDFDictionary *d = kid && kid->type == PDF_DICT ? &kid->u.dict : NULL;
        f->two = true; f->dw = 1000;
        if (!d) return f;
        desc = pdf_dict_dict(d, "FontDescriptor");
        pdfobj *dw = pdf_dict_get(d, "DW");
        if (dw) pdf_number(dw, &f->dw);
        f->w = pdf_dict_array(d, "W");
        struct CGPDFStream *map = pdf_dict_stream(d, "CIDToGIDMap");
        int format;
        if (map) f->cidmap = pdf_stream_data(map, &f->ncidmap, &format);
        f->font = embedded(desc);
        return f; /* without the program the glyph numbers mean nothing */
    }
    if (type && !strcmp(type, "Type3")) return f;
    f->font = embedded(desc);
    bool own = f->font != NULL;
    if (!f->font) f->font = substitute(base);
    for (int i = 0; i < 256; i++) f->width[i] = -1;
    pdfobj *first = pdf_dict_get(dict, "FirstChar");
    struct CGPDFArray *widths = pdf_dict_array(dict, "Widths");
    double from = 0;
    if (first) pdf_number(first, &from);
    for (size_t i = 0; widths && i < widths->n; i++) if (from + (double)i >= 0 && from + (double)i < 256) f->width[(int)from + (int)i] = pdf_array_num(widths, i, 0);
    if (!f->font) return f;
    pdfobj *enc = pdf_dict_get(dict, "Encoding");
    const char *encoding = enc && enc->type == PDF_NAME ? enc->u.name : enc && enc->type == PDF_DICT ? pdf_dict_name(&enc->u.dict, "BaseEncoding") : NULL;
    const char *named[256] = {0};
    struct CGPDFArray *diff = enc && enc->type == PDF_DICT ? pdf_dict_array(&enc->u.dict, "Differences") : NULL;
    for (size_t i = 0, code = 0; diff && i < diff->n; i++) {
        pdfobj *o = pdf_array_get(diff, i);
        if (o && (o->type == PDF_INT || o->type == PDF_REAL)) code = (size_t)pdf_array_num(diff, i, 0);
        else if (o && o->type == PDF_NAME && code < 256) named[code++] = o->u.name;
    }
    if (!encoding && !own) encoding = "WinAnsiEncoding";
    for (unsigned c = 0; c < 256; c++) f->gid[c] = glyph_for(f, c, encoding, named[c]);
    return f;
}
void pdf_font_free(struct pdffont *f) {
    while (f) {
        struct pdffont *next = f->next;
        if (f->font) PCG(CGFontRelease)(f->font);
        free(f->cidmap); free(f);
        f = next;
    }
}
/* W: "first [w w ...]" and "first last w" */
static double cid_width(const struct pdffont *f, unsigned cid) {
    for (size_t i = 0; f->w && i + 1 < f->w->n;) {
        double first = pdf_array_num(f->w, i, 0);
        pdfobj *o = pdf_array_get(f->w, i + 1);
        if (o && o->type == PDF_ARRAY) {
            if (cid >= first && cid < first + (double)o->u.arr.n) return pdf_array_num(&o->u.arr, (size_t)(cid - first), f->dw);
            i += 2;
        } else {
            if (cid >= first && cid <= pdf_array_num(f->w, i + 1, 0)) return pdf_array_num(f->w, i + 2, f->dw);
            i += 3;
        }
    }
    return f->dw;
}
void pdf_text_show(pcg_context_ref c, const struct pdftext *t, pcg_affine *tm, const uint8_t *s, size_t n) {
    struct pdffont *f = t->font;
    if (!f) return;
    pcg_affine keep = PCG(CGContextGetTextMatrix)(c);
    int mode = t->mode & 3;
    PCG(CGContextSaveGState)(c);
    if (f->font) { PCG(CGContextSetFont)(c, f->font); PCG(CGContextSetFontSize)(c, 1); }
    PCG(CGContextSetCharacterSpacing)(c, 0);
    PCG(CGContextSetTextDrawingMode)(c, mode);
    for (size_t i = 0; i + (f->two ? 1 : 0) < n; i += f->two ? 2 : 1) {
        unsigned code = f->two ? (unsigned)(s[i] << 8 | s[i + 1]) : s[i];
        uint16_t gid = f->two ? (uint16_t)code : f->gid[code];
        if (f->two && f->cidmap) gid = 2 * (size_t)code + 1 < f->ncidmap ? (uint16_t)(f->cidmap[2 * code] << 8 | f->cidmap[2 * code + 1]) : 0;
        double w = f->two ? cid_width(f, code) : f->width[code];
        if (w < 0) w = f->font && gid < f->font->nglyphs ? pcg_font_advance(f->font, gid) * 1000 / f->font->upem : 0;
        if (f->font && mode != 3) {
            pcg_affine em = {t->size * t->th, 0, 0, t->size, 0, t->ts};
            PCG(CGContextSetTextMatrix)(c, PCG(CGAffineTransformConcat)(em, *tm));
            uint16_t g = gid;
            pcg_point at = {0, 0};
            PCG(CGContextShowGlyphsAtPositions)(c, &g, &at, 1);
        }
        double x = (w / 1000 * t->size + t->tc + (!f->two && code == 32 ? t->tw : 0)) * t->th;
        tm->tx += x * tm->a; tm->ty += x * tm->b;
    }
    PCG(CGContextRestoreGState)(c);
    PCG(CGContextSetTextMatrix)(c, keep);
}
