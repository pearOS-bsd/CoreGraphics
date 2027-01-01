/* CGPDFContext: a context whose drawing calls are written as a PDF (PDF 32000-1).  BSD-2-Clause.
 * The bytes are not those of macOS (its writer is private); the pages, boxes, info entries and what the pages look
 * like when drawn again are compared with it (test/pdf.inc, section "pdfwrite"). */
#include "pcg_path.h"
#include "pcg_ctx.h"
#include "pcg_image.h"
#include "pcg_consumer.h"
#include "pcg_font.h"
#include <hb-subset.h>
#include <stdarg.h>
#include <stdio.h>
#include <time.h>
#include <zlib.h>

struct str { char *d; size_t n, cap; };
static void s_add(struct str *s, const void *p, size_t n) {
    if (s->n + n + 1 > s->cap) {
        size_t c = s->cap ? s->cap : 1024;
        while (c < s->n + n + 1) c *= 2;
        char *m = realloc(s->d, c);
        if (!m) return;
        s->d = m; s->cap = c;
    }
    memcpy(s->d + s->n, p, n); s->n += n; s->d[s->n] = 0;
}
__attribute__((format(printf, 2, 3))) static void s_fmt(struct str *s, const char *f, ...) {
    char b[512];
    va_list a;
    va_start(a, f);
    int n = vsnprintf(b, sizeof b, f, a);
    va_end(a);
    if (n > 0) s_add(s, b, (size_t)n < sizeof b ? (size_t)n : sizeof b - 1);
}
/* a number: no exponent, six decimals at most, the decimal point whatever the locale */
static void s_num(struct str *s, double v) {
    if (!(v == v) || v > 1e9 || v < -1e9) v = 0;
    char b[40];
    long long i = llround(v * 1000000.0);
    unsigned long long u = (unsigned long long)(i < 0 ? -i : i);
    int n = snprintf(b, sizeof b, "%s%llu.%06llu", i < 0 ? "-" : "", u / 1000000, u % 1000000);
    while (n && b[n - 1] == '0') n--;
    if (n && b[n - 1] == '.') n--;
    s_add(s, b, (size_t)n);
    s_add(s, " ", 1);
}
static void s_nums(struct str *s, int n, const double *v) { for (int i = 0; i < n; i++) s_num(s, v[i]); }
#ifdef PCG_USE_CF
/* a literal string */
static void s_string(struct str *s, const unsigned char *p, size_t n) {
    s_add(s, "(", 1);
    for (size_t i = 0; i < n; i++) {
        if (p[i] == '(' || p[i] == ')' || p[i] == '\\') { char e[2] = {'\\', (char)p[i]}; s_add(s, e, 2); }
        else if (p[i] < 32 || p[i] > 126) s_fmt(s, "\\%03o", p[i]);
        else s_add(s, p + i, 1);
    }
    s_add(s, ")", 1);
}
#endif

struct res { int *v; size_t n, cap; }; /* object numbers, named by their position */
static int res_add(struct res *r, int obj) {
    if (r->n == r->cap) {
        size_t c = r->cap ? r->cap * 2 : 8;
        int *m = realloc(r->v, c * sizeof *m);
        if (!m) return 0;
        r->v = m; r->cap = c;
    }
    r->v[r->n++] = obj;
    return (int)r->n;
}
struct gs_entry { double ca, CA; int bm; int obj; };
/* a font in use: written at the end, with the glyphs that were shown */
struct pdf_font { struct pcg_font *font; int obj; uint8_t *used; };
/* a structure element of a tagged document */
struct tag { int type, parent, mcid, page, kids; char *attrs; };
struct pdfw {
    struct tag *tags; size_t ntags, captags; int cur_tag, mcid; /* cur_tag: index + 1 of the open element */
    struct pcg_data_consumer *out;
    size_t written;
    size_t *off; int nobj, capobj;
    int *pages; size_t npages, cappages;
    pcg_rect media;                 /* the default for new pages */
    pcg_rect page_box[5]; bool has_box[5];
    bool open, closed;
    struct str content, annots;
    struct res images, shadings, states, fontres;
    struct pdf_font *fonts; size_t nfonts;
    struct gs_entry *gs; size_t ngs;
    int depth;                      /* q without Q on the current page */
    int pageobj;                    /* reserved early when a destination names the page */
    struct str info;                /* entries of the information dictionary */
    char *names; size_t names_len;  /* named destinations */
    struct str dests;
    pcg_cf outline;                 /* as given to CGPDFContextSetOutline */
    uint8_t *meta; size_t meta_len; /* the XMP metadata stream */
};

static void out(struct pdfw *w, const void *p, size_t n) {
    if (w->out && w->out->cb.putBytes && n) w->out->cb.putBytes(w->out->info, p, n);
    w->written += n;
}
static int new_obj(struct pdfw *w) {
    if (w->nobj + 1 >= w->capobj) {
        int c = w->capobj ? w->capobj * 2 : 64;
        size_t *m = realloc(w->off, (size_t)c * sizeof *m);
        if (!m) return 0;
        memset(m + w->capobj, 0, (size_t)(c - w->capobj) * sizeof *m);
        w->off = m; w->capobj = c;
    }
    return ++w->nobj;
}
static void obj_begin(struct pdfw *w, int n) {
    char h[32];
    w->off[n] = w->written;
    out(w, h, (size_t)snprintf(h, sizeof h, "%d 0 obj\n", n));
}
static void obj_text(struct pdfw *w, int n, const char *body) { obj_begin(w, n); out(w, body, strlen(body)); out(w, "\nendobj\n", 8); }
/* a stream, compressed when that helps */
static void obj_stream(struct pdfw *w, int n, const char *dict, const void *data, size_t len) {
    uLongf zn = compressBound((uLong)len);
    uint8_t *z = malloc(zn ? zn : 1);
    bool flate = z && compress2(z, &zn, data, (uLong)len, 6) == Z_OK && zn < len;
    char h[96];
    obj_begin(w, n);
    out(w, "<< ", 3); out(w, dict, strlen(dict));
    out(w, h, (size_t)snprintf(h, sizeof h, "%s /Length %zu >>\nstream\n", flate ? " /Filter /FlateDecode" : "", flate ? (size_t)zn : len));
    out(w, flate ? z : data, flate ? (size_t)zn : len);
    out(w, "\nendstream\nendobj\n", 18);
    free(z);
}

/* ---- fonts: a subset with the same glyph numbers, as a CID font over Identity-H ---- */
static void write_font(struct pdfw *w, struct pdf_font *pf) {
    struct pcg_font *f = pf->font;
    hb_subset_input_t *in = hb_subset_input_create_or_fail();
    if (!in) return;
    hb_set_t *glyphs = hb_subset_input_glyph_set(in);
    for (unsigned g = 0; g < f->nglyphs; g++) if (pf->used[g >> 3] & 1 << (g & 7)) hb_set_add(glyphs, g);
    hb_subset_input_set_flags(in, HB_SUBSET_FLAGS_RETAIN_GIDS | HB_SUBSET_FLAGS_NOTDEF_OUTLINE);
    hb_ot_var_axis_info_t axes[64];
    unsigned naxes = 64, ncoords = 0;
    hb_ot_var_get_axis_infos(f->face, 0, &naxes, axes);
    const float *coords = hb_font_get_var_coords_design(f->font, &ncoords);
    for (unsigned i = 0; i < naxes; i++) hb_subset_input_pin_axis_location(in, f->face, axes[i].tag, i < ncoords ? coords[i] : axes[i].default_value);
    hb_face_t *part = hb_subset_or_fail(f->face, in);
    hb_subset_input_destroy(in);
    hb_blob_t *blob = hb_face_reference_blob(part ? part : f->face);
    unsigned len;
    const char *bytes = hb_blob_get_data(blob, &len);
    hb_blob_t *cff = hb_face_reference_table(part ? part : f->face, HB_TAG('C', 'F', 'F', ' '));
    bool postscript = hb_blob_get_length(cff) != 0;
    hb_blob_destroy(cff);

    char name[128] = "Font";
    unsigned nl = sizeof name - 8;
    hb_ot_name_get_utf8(f->face, HB_OT_NAME_ID_POSTSCRIPT_NAME, HB_LANGUAGE_INVALID, &nl, name + 7);
    for (int i = 0; i < 6; i++) name[i] = (char)('A' + (pf->obj * 7 + i * (i + 3)) % 26); /* the subset tag */
    name[6] = '+';
    if (!nl) strcpy(name + 7, "Font");
    for (char *p = name + 7; *p; p++) if (*p <= ' ' || strchr("()<>[]{}/%#", *p) || *p > 126) *p = '-';

    int file = new_obj(w), desc = new_obj(w), cid = new_obj(w), uni = new_obj(w);
    char dict[64];
    if (postscript) strcpy(dict, "/Subtype /OpenType");
    else snprintf(dict, sizeof dict, "/Length1 %u", len);
    obj_stream(w, file, dict, bytes, len);
    hb_blob_destroy(blob);
    if (part) hb_face_destroy(part);

    double k = 1000.0 / f->upem;
    pcg_rect bb = PCG(CGFontGetFontBBox)(f);
    struct str d = {0};
    s_fmt(&d, "<< /Type /FontDescriptor /FontName /%s /Flags 4 /FontBBox [%d %d %d %d] /ItalicAngle %d /Ascent %d /Descent %d /CapHeight %d /StemV 80 /%s %d 0 R >>",
          name, (int)(bb.origin.x * k), (int)(bb.origin.y * k), (int)((bb.origin.x + bb.size.width) * k), (int)((bb.origin.y + bb.size.height) * k),
          (int)PCG(CGFontGetItalicAngle)(f), (int)(PCG(CGFontGetAscent)(f) * k), (int)(PCG(CGFontGetDescent)(f) * k), (int)(PCG(CGFontGetCapHeight)(f) * k),
          postscript ? "FontFile3" : "FontFile2", file);
    obj_text(w, desc, d.d);
    d.n = 0;
    s_fmt(&d, "<< /Type /Font /Subtype /CIDFontType%d /BaseFont /%s /CIDSystemInfo << /Registry (Adobe) /Ordering (Identity) /Supplement 0 >>", postscript ? 0 : 2, name);
    s_fmt(&d, " /FontDescriptor %d 0 R%s /W [", desc, postscript ? "" : " /CIDToGIDMap /Identity");
    for (unsigned g = 0; g < f->nglyphs; g++) if (pf->used[g >> 3] & 1 << (g & 7)) { s_fmt(&d, " %u [", g); s_num(&d, pcg_font_advance(f, g) * k); s_add(&d, "]", 1); }
    s_add(&d, " ] >>", 5);
    obj_text(w, cid, d.d);

    /* what each glyph stands for, from the font's own character map */
    hb_map_t *map = hb_map_create();
    hb_set_t *unicodes = hb_set_create();
    hb_face_collect_nominal_glyph_mapping(f->face, map, unicodes);
    uint32_t *back = calloc(f->nglyphs, sizeof *back);
    for (hb_codepoint_t u = HB_SET_VALUE_INVALID; back && hb_set_next(unicodes, &u);) {
        hb_codepoint_t g = hb_map_get(map, u);
        if (g < f->nglyphs && !back[g]) back[g] = u;
    }
    struct str m = {0}, lines = {0};
    int count = 0;
    s_fmt(&m, "/CIDInit /ProcSet findresource begin\n12 dict begin\nbegincmap\n/CMapName /Adobe-Identity-UCS def\n/CMapType 2 def\n1 begincodespacerange\n<0000> <FFFF>\nendcodespacerange\n");
    for (unsigned g = 0; back && g < f->nglyphs; g++) {
        if (!(pf->used[g >> 3] & 1 << (g & 7)) || !back[g]) continue;
        uint32_t u = back[g];
        if (u < 0x10000) s_fmt(&lines, "<%04X> <%04X>\n", g, u);
        else s_fmt(&lines, "<%04X> <%04X%04X>\n", g, 0xd800 + ((u - 0x10000) >> 10), 0xdc00 + ((u - 0x10000) & 0x3ff));
        if (++count == 100) { s_fmt(&m, "%d beginbfchar\n", count); s_add(&m, lines.d, lines.n); s_fmt(&m, "endbfchar\n"); lines.n = 0; count = 0; }
    }
    if (count) { s_fmt(&m, "%d beginbfchar\n", count); s_add(&m, lines.d, lines.n); s_fmt(&m, "endbfchar\n"); }
    s_fmt(&m, "endcmap\nCMapName currentdict /CMap defineresource pop\nend\nend\n");
    obj_stream(w, uni, "", m.d, m.n);
    free(m.d); free(lines.d); free(back);
    hb_map_destroy(map); hb_set_destroy(unicodes);

    d.n = 0;
    s_fmt(&d, "<< /Type /Font /Subtype /Type0 /BaseFont /%s /Encoding /Identity-H /DescendantFonts [%d 0 R] /ToUnicode %d 0 R >>", name, cid, uni);
    obj_text(w, pf->obj, d.d);
    free(d.d);
}

/* ---- pages ---- */
static void begin_page(struct pcg_context *c, const pcg_rect *media) {
    struct pdfw *w = c->pdf;
    pcg_rect m = media ? *media : w->media;
    while (c->gs->next) { struct gstate *g = c->gs; c->gs = g->next; free(g); }
    struct gstate *g = c->gs;
    memset(g, 0, sizeof *g);
    g->ctm = (pcg_affine){1, 0, 0, 1, 0, 0}; g->fill[3] = 1; g->alpha = 1; g->stroke[3] = 1; g->lw = 1; g->miter = 10;
    g->clip = m; g->box = m;
    w->page_box[0] = m; w->has_box[0] = true;
    w->open = true; w->depth = 0; w->content.n = w->annots.n = 0;
    c->w = m.size.width > 0 ? (size_t)ceil(m.size.width) : 0; c->h = m.size.height > 0 ? (size_t)ceil(m.size.height) : 0;
    if (c->path) { pcg_obj_release(c->path); c->path = NULL; }
}
static void end_page(struct pcg_context *c) {
    struct pdfw *w = c->pdf;
    if (!w->open) return;
    while (w->depth > 0) { s_add(&w->content, "Q\n", 2); w->depth--; }
    for (int t = w->cur_tag; t; t = w->tags[t - 1].parent) s_add(&w->content, "EMC\n", 4); /* open tags end with the page */
    w->cur_tag = 0;
    if (!w->pageobj) w->pageobj = new_obj(w);
    int content = new_obj(w), page = w->pageobj;
    w->pageobj = 0;
    obj_stream(w, content, "", w->content.d ? w->content.d : "", w->content.n);
    struct str d = {0};
    static const char *const boxes[] = {"MediaBox", "CropBox", "BleedBox", "TrimBox", "ArtBox"};
    s_fmt(&d, "<< /Type /Page /Parent 2 0 R /Contents %d 0 R", content);
    for (int i = 0; i < 5; i++) if (w->has_box[i]) {
        pcg_rect r = w->page_box[i];
        double v[4] = {r.origin.x, r.origin.y, r.origin.x + r.size.width, r.origin.y + r.size.height};
        s_fmt(&d, " /%s [", boxes[i]); s_nums(&d, 4, v); s_add(&d, "]", 1);
    }
    s_fmt(&d, " /Resources << /ProcSet [/PDF /Text /ImageB /ImageC /ImageI]");
    static const struct { const char *kind, *prefix; } kinds[4] = {{"XObject", "Im"}, {"Shading", "Sh"}, {"ExtGState", "Gs"}, {"Font", "F"}};
    const struct res *r[4] = {&w->images, &w->shadings, &w->states, &w->fontres};
    for (int k = 0; k < 4; k++) if (r[k]->n) {
        s_fmt(&d, " /%s <<", kinds[k].kind);
        for (size_t i = 0; i < r[k]->n; i++) s_fmt(&d, " /%s%zu %d 0 R", kinds[k].prefix, i + 1, r[k]->v[i]);
        s_add(&d, " >>", 3);
    }
    s_add(&d, " >>", 3);
    if (w->annots.n) { s_add(&d, " /Annots [", 10); s_add(&d, w->annots.d, w->annots.n); s_add(&d, "]", 1); }
    s_add(&d, " >>", 3);
    obj_text(w, page, d.d ? d.d : "<< >>");
    free(d.d);
    if (w->npages == w->cappages) {
        size_t n = w->cappages ? w->cappages * 2 : 16;
        int *m = realloc(w->pages, n * sizeof *m);
        if (!m) return;
        w->pages = m; w->cappages = n;
    }
    w->pages[w->npages++] = page;
    w->open = false;
    for (int i = 0; i < 5; i++) w->has_box[i] = false;
}
/* ---- structure tree (tagged PDF), laid out as macOS writes it: StructTreeRoot, an implicit Document, the tags ---- */
static const struct { int type; const char *name; } tag_names[] = {
    {100, "Document"}, {101, "Part"}, {102, "Art"}, {103, "Sect"}, {104, "Div"}, {105, "BlockQuote"}, {106, "Caption"}, {107, "TOC"},
    {108, "TOCI"}, {109, "Index"}, {110, "NonStruct"}, {111, "Private"}, {200, "P"}, {201, "H"}, {202, "H1"}, {203, "H2"}, {204, "H3"},
    {205, "H4"}, {206, "H5"}, {207, "H6"}, {300, "L"}, {301, "LI"}, {302, "Lbl"}, {303, "LBody"}, {400, "Table"}, {401, "TR"},
    {402, "TH"}, {403, "TD"}, {404, "THead"}, {405, "TBody"}, {406, "TFoot"}, {500, "Span"}, {501, "Quote"}, {502, "Note"},
    {503, "Reference"}, {504, "BibEntry"}, {505, "Code"}, {506, "Link"}, {507, "Annot"}, {600, "Ruby"}, {601, "RB"}, {602, "RT"},
    {603, "RP"}, {604, "Warichu"}, {605, "WT"}, {606, "WP"}, {700, "Figure"}, {701, "Formula"}, {702, "Form"}, {800, "OBJR"}};
PCG_EXPORT const char *PCG(CGPDFTagTypeGetName)(int type) {
    PCG_CALL();
    static char slashed[8][16];
    static unsigned next;
    for (size_t i = 0; i < sizeof tag_names / sizeof *tag_names; i++)
        if (tag_names[i].type == type) { /* the answer carries the slash of a PDF name */
            char *b = slashed[next++ % 8];
            snprintf(b, sizeof slashed[0], "/%s", tag_names[i].name);
            return b;
        }
    return NULL;
}
static int write_tags(struct pdfw *w) {
    int root = new_obj(w), doc = new_obj(w);
    int *obj = malloc(w->ntags * sizeof *obj);
    if (!obj) return 0;
    for (size_t i = 0; i < w->ntags; i++) obj[i] = new_obj(w);
    struct str d = {0};
    s_fmt(&d, "<< /Type /StructTreeRoot /K %d 0 R >>", doc);
    obj_text(w, root, d.d);
    d.n = 0;
    s_fmt(&d, "<< /Type /StructElem /S /Document /P %d 0 R /K [", root);
    for (size_t i = 0; i < w->ntags; i++) if (!w->tags[i].parent) s_fmt(&d, " %d 0 R", obj[i]);
    s_add(&d, " ] >>", 5);
    obj_text(w, doc, d.d);
    for (size_t i = 0; i < w->ntags; i++) {
        struct tag *t = &w->tags[i];
        const char *name = "P";
        for (size_t k = 0; k < sizeof tag_names / sizeof *tag_names; k++) if (tag_names[k].type == t->type) name = tag_names[k].name;
        d.n = 0;
        s_fmt(&d, "<< /Type /StructElem /S /%s /P %d 0 R", name, t->parent ? obj[t->parent - 1] : doc);
        if (t->attrs) s_add(&d, t->attrs, strlen(t->attrs));
        if (t->kids) {
            s_add(&d, " /K [", 5);
            for (size_t j = i + 1; j < w->ntags; j++) if (w->tags[j].parent == (int)i + 1) s_fmt(&d, " %d 0 R", obj[j]);
            s_add(&d, " ]", 2);
        } else s_fmt(&d, " /Pg %d 0 R /K %d", t->page, t->mcid);
        s_add(&d, " >>", 3);
        obj_text(w, obj[i], d.d);
    }
    free(d.d); free(obj);
    return root;
}

#ifdef PCG_USE_CF
static void text(struct str *s, CFStringRef v);
/* The outline as macOS writes it.  An item without a title or a destination it can write is left out, with its
 * children.  Destinations are a page number (with an optional rectangle) or a URL. */
static bool outline_kept(CFDictionaryRef d) {
    if (!d || CFGetTypeID(d) != CFDictionaryGetTypeID()) return false;
    CFTypeRef t = CFDictionaryGetValue(d, CFSTR("Title")), to = CFDictionaryGetValue(d, CFSTR("Destination"));
    return t && CFGetTypeID(t) == CFStringGetTypeID() && to && (CFGetTypeID(to) == CFNumberGetTypeID() || CFGetTypeID(to) == CFURLGetTypeID());
}
static int write_outline_level(struct pdfw *w, CFDictionaryRef node, int self, int *first, int *last, int depth) {
    CFTypeRef kids = CFDictionaryGetValue(node, CFSTR("Children"));
    if (depth > 64 || !kids || CFGetTypeID(kids) != CFArrayGetTypeID()) return 0;
    CFIndex n = CFArrayGetCount(kids), kept = 0;
    CFDictionaryRef *items = malloc((size_t)(n ? n : 1) * sizeof *items);
    int *obj = malloc((size_t)(n ? n : 1) * sizeof *obj);
    if (!items || !obj) { free(items); free(obj); return 0; }
    for (CFIndex i = 0; i < n; i++) {
        CFDictionaryRef d = CFArrayGetValueAtIndex(kids, i);
        if (outline_kept(d)) { items[kept] = d; obj[kept++] = new_obj(w); }
    }
    for (CFIndex i = 0; i < kept; i++) {
        CFDictionaryRef d = items[i];
        CFTypeRef to = CFDictionaryGetValue(d, CFSTR("Destination"));
        int kf = 0, kl = 0, count = write_outline_level(w, d, obj[i], &kf, &kl, depth + 1);
        struct str s = {0};
        s_add(&s, "<< /Title ", 10);
        text(&s, CFDictionaryGetValue(d, CFSTR("Title")));
        if (CFGetTypeID(to) == CFNumberGetTypeID()) {
            long page = 0;
            CFNumberGetValue(to, kCFNumberLongType, &page);
            int ref = page >= 1 && (size_t)page <= w->npages ? w->pages[page - 1] : 0;
            if (!ref) { ref = new_obj(w); obj_text(w, ref, "null"); }
            CFTypeRef r = CFDictionaryGetValue(d, CFSTR("DestinationRect"));
            pcg_rect rect;
            if (r && CFGetTypeID(r) == CFDictionaryGetTypeID() && PCG(CGRectMakeWithDictionaryRepresentation)(r, &rect)) {
                double v[4] = {rect.origin.x, rect.origin.y, rect.origin.x + rect.size.width, rect.origin.y + rect.size.height};
                s_fmt(&s, " /Dest [%d 0 R /FitR ", ref); s_nums(&s, 4, v); s_add(&s, "]", 1);
            } else s_fmt(&s, " /Dest [%d 0 R /XYZ null null null]", ref);
        } else {
            char b[2048];
            if (!CFStringGetCString(CFURLGetString(to), b, sizeof b, kCFStringEncodingUTF8)) b[0] = 0;
            s_add(&s, " /A << /S /URI /URI ", 20);
            s_string(&s, (const unsigned char *)b, strlen(b));
            s_add(&s, " >>", 3);
        }
        s_fmt(&s, " /Parent %d 0 R", self);
        if (count) s_fmt(&s, " /First %d 0 R /Last %d 0 R /Count %d", kf, kl, count);
        if (i) s_fmt(&s, " /Prev %d 0 R", obj[i - 1]);
        if (i + 1 < kept) s_fmt(&s, " /Next %d 0 R", obj[i + 1]);
        s_add(&s, " >>", 3);
        obj_text(w, obj[i], s.d);
        free(s.d);
    }
    if (kept) { *first = obj[0]; *last = obj[kept - 1]; }
    free(items); free(obj);
    return (int)kept;
}
static int write_outline(struct pdfw *w) {
    if (!w->outline) return 0;
    int root = new_obj(w), first = 0, last = 0, count = write_outline_level(w, w->outline, root, &first, &last, 0);
    char b[128];
    if (count) snprintf(b, sizeof b, "<< /First %d 0 R /Last %d 0 R /Count -%d >>", first, last, count);
    else snprintf(b, sizeof b, "<< >>");
    obj_text(w, root, b);
    return root;
}
#endif

static void close_file(struct pcg_context *c) {
    struct pdfw *w = c->pdf;
    if (w->closed) return;
    end_page(c);
    if (!w->npages) { begin_page(c, NULL); end_page(c); } /* a document has at least one page */
    for (size_t i = 0; i < w->nfonts; i++) write_font(w, &w->fonts[i]);
    struct str d = {0};
    s_add(&d, "<< /Type /Pages /Kids [", 23);
    for (size_t i = 0; i < w->npages; i++) s_fmt(&d, "%d 0 R ", w->pages[i]);
    s_fmt(&d, "] /Count %zu >>", w->npages);
    obj_text(w, 2, d.d);
    int tree = w->ntags ? write_tags(w) : 0;
    int outline = 0, meta = 0;
#ifdef PCG_USE_CF
    outline = write_outline(w);
#endif
    if (w->meta) { meta = new_obj(w); obj_stream(w, meta, "/Type /Metadata /Subtype /XML", w->meta, w->meta_len); }
    d.n = 0;
    s_add(&d, "<< /Type /Catalog /Pages 2 0 R", 30);
    if (outline) s_fmt(&d, " /Outlines %d 0 R", outline);
    if (meta) s_fmt(&d, " /Metadata %d 0 R", meta);
    if (tree) s_fmt(&d, " /MarkInfo << /Marked true >> /StructTreeRoot %d 0 R", tree);
    if (w->dests.n) { s_add(&d, " /Dests <<", 10); s_add(&d, w->dests.d, w->dests.n); s_add(&d, " >>", 3); }
    s_add(&d, " >>", 3);
    obj_text(w, 1, d.d);
    d.n = 0;
    s_add(&d, "<< /Producer (pearOS CoreGraphics)", 34);
    time_t now = time(NULL);
    struct tm t;
    gmtime_r(&now, &t);
    s_fmt(&d, " /CreationDate (D:%04d%02d%02d%02d%02d%02dZ00'00')", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
    s_fmt(&d, " /ModDate (D:%04d%02d%02d%02d%02d%02dZ00'00')", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
    if (w->info.n) s_add(&d, w->info.d, w->info.n);
    s_add(&d, " >>", 3);
    int info = new_obj(w);
    obj_text(w, info, d.d);
    d.n = 0;
    size_t at = w->written;
    s_fmt(&d, "xref\n0 %d\n0000000000 65535 f \n", w->nobj + 1);
    for (int i = 1; i <= w->nobj; i++) s_fmt(&d, "%010zu 00000 n \n", w->off[i]);
    char id[33];
    snprintf(id, sizeof id, "%016llx%016llx", (unsigned long long)now, (unsigned long long)(uintptr_t)w ^ (unsigned long long)at);
    s_fmt(&d, "trailer\n<< /Size %d /Root 1 0 R /Info %d 0 R /ID [<%s> <%s>] >>\nstartxref\n%zu\n%%%%EOF\n", w->nobj + 1, info, id, id, at);
    out(w, d.d, d.n);
    free(d.d);
    w->closed = true;
    /* the consumer is done: a file is flushed and closed now */
    if (w->out) { PCG(CGDataConsumerRelease)(w->out); w->out = NULL; }
}
void pdfw_free(struct pcg_context *c) {
    struct pdfw *w = c->pdf;
    close_file(c);
    free(w->off); free(w->pages); free(w->content.d); free(w->annots.d); free(w->images.v); free(w->shadings.v); free(w->states.v);
    for (size_t i = 0; i < w->ntags; i++) free(w->tags[i].attrs);
    free(w->tags);
    for (size_t i = 0; i < w->nfonts; i++) { PCG(CGFontRelease)(w->fonts[i].font); free(w->fonts[i].used); }
    free(w->fonts); free(w->fontres.v);
    free(w->gs); free(w->info.d); free(w->dests.d); free(w->meta);
#ifdef PCG_USE_CF
    if (w->outline) CFRelease(w->outline);
#endif
    free(w);
    c->pdf = NULL;
}

/* ---- recording ---- */
static bool recording(struct pcg_context *c) { return c->pdf->open && !c->pdf->closed; }
void pdfw_save(struct pcg_context *c) { if (recording(c)) { s_add(&c->pdf->content, "q\n", 2); c->pdf->depth++; } }
void pdfw_restore(struct pcg_context *c) { if (recording(c) && c->pdf->depth) { s_add(&c->pdf->content, "Q\n", 2); c->pdf->depth--; } }
/* alpha and blend mode as an ExtGState of the current state */
static void state(struct pcg_context *c, double fill_alpha, double stroke_alpha) {
    struct pdfw *w = c->pdf;
    static const char *const modes[] = {"Normal", "Multiply", "Screen", "Overlay", "Darken", "Lighten", "ColorDodge", "ColorBurn",
                                        "SoftLight", "HardLight", "Difference", "Exclusion", "Hue", "Saturation", "Color", "Luminosity"};
    int bm = c->gs->blend >= 0 && c->gs->blend < 16 ? c->gs->blend : 0;
    double ca = fill_alpha * c->gs->alpha, CA = stroke_alpha * c->gs->alpha;
    size_t i = 0;
    while (i < w->ngs && !(w->gs[i].ca == ca && w->gs[i].CA == CA && w->gs[i].bm == bm)) i++;
    if (i == w->ngs) {
        struct gs_entry *m = realloc(w->gs, (i + 1) * sizeof *m);
        if (!m) return;
        w->gs = m;
        struct str d = {0};
        s_add(&d, "<< /Type /ExtGState /ca ", 24); s_num(&d, ca);
        s_add(&d, "/CA ", 4); s_num(&d, CA);
        s_fmt(&d, "/BM /%s >>", modes[bm]);
        int n = new_obj(w);
        obj_text(w, n, d.d);
        free(d.d);
        m[i] = (struct gs_entry){ca, CA, bm, n};
        w->ngs++;
        res_add(&w->states, n);
    }
    s_fmt(&w->content, "/Gs%zu gs\n", i + 1);
}
static void color(struct str *s, const pcg_float *f, bool gray, bool stroke) {
    if (gray) { s_num(s, f[0]); s_add(s, stroke ? "G\n" : "g\n", 2); }
    else { double v[3] = {f[0], f[1], f[2]}; s_nums(s, 3, v); s_add(s, stroke ? "RG\n" : "rg\n", 3); }
}
/* the path, its points taken through t */
static void path(struct str *s, pcg_path_ref p, pcg_affine t) {
    if (!p) return;
    pcg_point cur = {0, 0}, start = {0, 0};
    for (int i = 0, k = 0; i < p->n; i++) {
        pcg_point q[3];
        int np = p->type[i] == EL_QUAD ? 2 : p->type[i] == EL_CURVE ? 3 : p->type[i] == EL_CLOSE ? 0 : 1;
        for (int j = 0; j < np; j++) q[j] = PCG(CGPointApplyAffineTransform)(p->pt[k + j], t);
        k += np;
        if (p->type[i] == EL_MOVE) { s_num(s, q[0].x); s_num(s, q[0].y); s_add(s, "m\n", 2); cur = start = q[0]; }
        else if (p->type[i] == EL_LINE) { s_num(s, q[0].x); s_num(s, q[0].y); s_add(s, "l\n", 2); cur = q[0]; }
        else if (p->type[i] == EL_CLOSE) { s_add(s, "h\n", 2); cur = start; }
        else {
            pcg_point a = q[0], b = q[1], e = q[2];
            if (p->type[i] == EL_QUAD) {
                e = q[1];
                a = (pcg_point){cur.x + 2.0 / 3 * (q[0].x - cur.x), cur.y + 2.0 / 3 * (q[0].y - cur.y)};
                b = (pcg_point){e.x + 2.0 / 3 * (q[0].x - e.x), e.y + 2.0 / 3 * (q[0].y - e.y)};
            }
            double v[6] = {a.x, a.y, b.x, b.y, e.x, e.y};
            s_nums(s, 6, v); s_add(s, "c\n", 2);
            cur = e;
        }
    }
}
static void matrix(struct str *s, pcg_affine t) { double v[6] = {t.a, t.b, t.c, t.d, t.tx, t.ty}; s_nums(s, 6, v); s_add(s, "cm\n", 3); }
/* one glyph as text: tm takes the em square to the page; mode is the context's text drawing mode (0..3) */
bool pdfw_glyph(struct pcg_context *c, struct pcg_font *font, unsigned glyph, pcg_affine tm, int mode) {
    if (!recording(c) || glyph >= font->nglyphs || glyph > 0xffff) return false;
    struct pdfw *w = c->pdf;
    struct gstate *g = c->gs;
    size_t i = 0;
    while (i < w->nfonts && !pcg_font_same(w->fonts[i].font, font)) i++;
    if (i == w->nfonts) {
        struct pdf_font *m = realloc(w->fonts, (i + 1) * sizeof *m);
        if (!m) return false;
        w->fonts = m;
        m[i] = (struct pdf_font){PCG(CGFontRetain)(font), new_obj(w), calloc(font->nglyphs / 8 + 1, 1)};
        if (!m[i].used) return false;
        w->nfonts++;
        res_add(&w->fontres, m[i].obj);
    }
    w->fonts[i].used[glyph >> 3] |= (uint8_t)(1 << (glyph & 7));
    state(c, g->fill[3], g->stroke[3]);
    if (mode == 0 || mode == 2) color(&w->content, g->fill, g->isgray, false);
    if (mode == 1 || mode == 2) {
        color(&w->content, g->stroke, g->sisgray, true);
        s_num(&w->content, g->lw * sqrt(fabs(g->ctm.a * g->ctm.d - g->ctm.b * g->ctm.c)));
        s_add(&w->content, "w\n", 2);
    }
    s_fmt(&w->content, "BT /F%zu 1 Tf %d Tr ", i + 1, mode);
    double v[6] = {tm.a, tm.b, tm.c, tm.d, tm.tx, tm.ty};
    s_nums(&w->content, 6, v);
    s_fmt(&w->content, "Tm <%04X> Tj ET\n", glyph);
    return true;
}
void pdfw_paint(struct pcg_context *c, pcg_path_ref p, int fill, bool stroke) {
    if (!recording(c) || !p || !p->n) return;
    struct pdfw *w = c->pdf;
    struct gstate *g = c->gs;
    struct str *s = &w->content;
    pcg_affine identity = {1, 0, 0, 1, 0, 0};
    s_add(s, "q\n", 2);
    state(c, g->fill[3], g->stroke[3]);
    if (fill) {
        color(s, g->fill, g->isgray, false);
        path(s, p, identity);
        s_add(s, fill == 2 ? "f*\n" : "f\n", fill == 2 ? 3 : 2);
    }
    if (stroke && g->ctm.a * g->ctm.d - g->ctm.b * g->ctm.c != 0) {
        /* in user space, where width and dashes are measured */
        matrix(s, g->ctm);
        color(s, g->stroke, g->sisgray, true);
        s_num(s, g->lw); s_fmt(s, "w %d J %d j ", g->cap, g->join == 0 ? 0 : g->join);
        s_num(s, g->miter); s_add(s, "M\n", 2);
        if (g->ndash) {
            s_add(s, "[", 1);
            for (int i = 0; i < g->ndash; i++) s_num(s, g->dash[i]);
            s_add(s, "] ", 2); s_num(s, g->dphase); s_add(s, "d\n", 2);
        }
        path(s, p, PCG(CGAffineTransformInvert)(g->ctm));
        s_add(s, "S\n", 2);
    }
    s_add(s, "Q\n", 2);
}
void pdfw_clip(struct pcg_context *c, pcg_path_ref p, bool evenodd) {
    if (!recording(c)) return;
    path(&c->pdf->content, p, (pcg_affine){1, 0, 0, 1, 0, 0});
    s_add(&c->pdf->content, evenodd ? "W* n\n" : "W n\n", evenodd ? 5 : 4);
}
/* the picture as 8 bit RGB samples with a soft mask where it is not opaque */
void pdfw_image(struct pcg_context *c, pcg_rect r, pcg_image_ref im) {
    if (!recording(c) || !im) return;
    struct pdfw *w = c->pdf;
    struct gstate *g = c->gs;
    size_t iw = im->w, ih = im->h;
    if (!iw || !ih || iw > 32767 || ih > 32767) return;
    uint8_t *px = calloc(ih, iw * 4), *rgb = malloc(iw * ih * 3), *a = malloc(iw * ih);
    pcg_context_ref b = px ? PCG(CGBitmapContextCreate)(px, iw, ih, 8, iw * 4, pcg_cs_named("kCGColorSpaceDeviceRGB"), 1) : NULL;
    if (!b || !rgb || !a) { PCG(CGContextRelease)(b); free(px); free(rgb); free(a); return; }
    if (im->mask) PCG(CGContextSetRGBFillColor)(b, g->fill[0], g->fill[1], g->fill[2], g->fill[3]);
    PCG(CGContextSetInterpolationQuality)(b, 1);
    PCG(CGContextDrawImage)(b, (pcg_rect){{0, 0}, {(pcg_float)iw, (pcg_float)ih}}, im);
    PCG(CGContextRelease)(b);
    bool opaque = true;
    for (size_t i = 0; i < iw * ih; i++) {
        unsigned al = px[i * 4 + 3];
        a[i] = (uint8_t)al;
        if (al != 255) opaque = false;
        for (int k = 0; k < 3; k++) rgb[i * 3 + (size_t)k] = (uint8_t)(al ? (px[i * 4 + (size_t)k] * 255u + al / 2) / al : 0);
    }
    char dict[192];
    int smask = 0;
    if (!opaque) {
        smask = new_obj(w);
        snprintf(dict, sizeof dict, "/Type /XObject /Subtype /Image /Width %zu /Height %zu /ColorSpace /DeviceGray /BitsPerComponent 8", iw, ih);
        obj_stream(w, smask, dict, a, iw * ih);
    }
    int n = new_obj(w);
    int l = snprintf(dict, sizeof dict, "/Type /XObject /Subtype /Image /Width %zu /Height %zu /ColorSpace /DeviceRGB /BitsPerComponent 8%s", iw, ih, im->interpolate ? " /Interpolate true" : "");
    if (smask) snprintf(dict + l, sizeof dict - (size_t)l, " /SMask %d 0 R", smask);
    obj_stream(w, n, dict, rgb, iw * ih * 3);
    free(px); free(rgb); free(a);
    int name = res_add(&w->images, n);
    struct str *s = &w->content;
    r = PCG(CGRectStandardize)(r);
    s_add(s, "q\n", 2);
    state(c, 1, 1);
    matrix(s, g->ctm);
    matrix(s, (pcg_affine){r.size.width, 0, 0, r.size.height, r.origin.x, r.origin.y});
    s_fmt(s, "/Im%d Do\nQ\n", name);
}
static void stop_color(struct str *d, const struct pcg_gradient *g, size_t i, int nc) {
    pcg_float in[6] = {0}, o[6] = {0};
    for (int k = 0; k <= g->ncomp && k < 6; k++) in[k] = g->comp[i * (size_t)(g->ncomp + 1) + (size_t)k];
    pcg_convert(g->cs, in, pcg_cs_named(nc == 1 ? "kCGColorSpaceDeviceGray" : "kCGColorSpaceDeviceRGB"), o);
    s_add(d, "[", 1);
    for (int k = 0; k < nc; k++) s_num(d, o[k]);
    s_add(d, "]", 1);
}
void pdfw_gradient(struct pcg_context *c, pcg_gradient_ref gr, pcg_point p0, pcg_float r0, pcg_point p1, pcg_float r1, bool radial, unsigned options) {
    if (!recording(c) || !gr) return;
    struct pdfw *w = c->pdf;
    const struct pcg_gradient *g = (const struct pcg_gradient *)gr;
    if (!g->n) return;
    /* stops in order, with the first and last colour carried to the ends of the axis */
    size_t *order = malloc((g->n + 2) * sizeof *order);
    double *at = malloc((g->n + 2) * sizeof *at);
    if (!order || !at) { free(order); free(at); return; }
    size_t n = 0;
    for (size_t i = 0; i < g->n; i++) {
        double l = g->loc[i] < 0 ? 0 : g->loc[i] > 1 ? 1 : g->loc[i];
        size_t j = n++;
        while (j && at[j - 1] > l) { at[j] = at[j - 1]; order[j] = order[j - 1]; j--; }
        at[j] = l; order[j] = i;
    }
    if (at[0] > 0) { memmove(at + 1, at, n * sizeof *at); memmove(order + 1, order, n * sizeof *order); at[0] = 0; n++; }
    if (at[n - 1] < 1) { at[n] = 1; order[n] = order[n - 1]; n++; }
    int nc = g->cs->model == PCG_CS_GRAY ? 1 : 3;
    struct str d = {0};
    s_fmt(&d, "<< /ShadingType %d /ColorSpace /%s /Coords [", radial ? 3 : 2, nc == 1 ? "DeviceGray" : "DeviceRGB");
    if (radial) { double v[6] = {p0.x, p0.y, r0, p1.x, p1.y, r1}; s_nums(&d, 6, v); }
    else { double v[4] = {p0.x, p0.y, p1.x, p1.y}; s_nums(&d, 4, v); }
    s_fmt(&d, "] /Extend [%s %s] /Function << /FunctionType 3 /Domain [0 1] /Functions [", options & 1 ? "true" : "false", options & 2 ? "true" : "false");
    for (size_t i = 0; i + 1 < n; i++) {
        s_add(&d, "<< /FunctionType 2 /Domain [0 1] /N 1 /C0 ", 41); stop_color(&d, g, order[i], nc);
        s_add(&d, " /C1 ", 5); stop_color(&d, g, order[i + 1], nc);
        s_add(&d, " >> ", 4);
    }
    s_add(&d, "] /Bounds [", 11);
    for (size_t i = 1; i + 1 < n; i++) s_num(&d, at[i]);
    s_add(&d, "] /Encode [", 11);
    for (size_t i = 0; i + 1 < n; i++) s_add(&d, "0 1 ", 4);
    s_add(&d, "] >> >>", 7);
    int obj = new_obj(w);
    obj_text(w, obj, d.d);
    free(d.d); free(order); free(at);
    int name = res_add(&w->shadings, obj);
    struct str *s = &w->content;
    s_add(s, "q\n", 2);
    state(c, 1, 1);
    matrix(s, c->gs->ctm);
    s_fmt(s, "/Sh%d sh\nQ\n", name);
}

/* ---- the public calls ---- */
#ifdef PCG_USE_CF
#define KEY(n) PCG_EXPORT const CFStringRef PCG(n) = CFSTR(#n);
#define BOXKEY(n, v) PCG_EXPORT const CFStringRef PCG(n) = CFSTR(v);
#else
#define KEY(n) PCG_EXPORT const void *const PCG(n) = 0;
#define BOXKEY(n, v) KEY(n)
#endif
/* the box keys spell the PDF names (measured), the others their own */
BOXKEY(kCGPDFContextMediaBox, "MediaBox") BOXKEY(kCGPDFContextCropBox, "CropBox") BOXKEY(kCGPDFContextBleedBox, "BleedBox")
BOXKEY(kCGPDFContextTrimBox, "TrimBox") BOXKEY(kCGPDFContextArtBox, "ArtBox")
KEY(kCGPDFContextTitle) KEY(kCGPDFContextAuthor) KEY(kCGPDFContextSubject) KEY(kCGPDFContextKeywords) KEY(kCGPDFContextCreator)
BOXKEY(kCGPDFTagPropertyActualText, "CGPDFTagPropertyActualText")
BOXKEY(kCGPDFTagPropertyAlternativeText, "CGPDFTagPropertyAlternativeText")
BOXKEY(kCGPDFTagPropertyTitleText, "CGPDFTagPropertyTitleText")
BOXKEY(kCGPDFTagPropertyLanguageText, "CGPDFTagPropertyLanguageText")
BOXKEY(kCGPDFOutlineTitle, "Title") BOXKEY(kCGPDFOutlineChildren, "Children")
BOXKEY(kCGPDFOutlineDestination, "Destination") BOXKEY(kCGPDFOutlineDestinationRect, "DestinationRect")
KEY(kCGPDFContextOwnerPassword) KEY(kCGPDFContextUserPassword) KEY(kCGPDFContextAllowsPrinting) KEY(kCGPDFContextAllowsCopying)
#ifdef PCG_USE_CF
/* a text string: ASCII as it is, anything else as UTF-16 with its mark */
static void text(struct str *s, CFStringRef v) {
    CFIndex len = CFStringGetLength(v);
    size_t cap = (size_t)len * 2 + 2;
    unsigned char *b = malloc(cap);
    if (!b) return;
    bool ascii = true;
    for (CFIndex i = 0; i < len; i++) if (CFStringGetCharacterAtIndex(v, i) > 126) ascii = false;
    size_t n = 0;
    if (!ascii) { b[n++] = 0xfe; b[n++] = 0xff; }
    for (CFIndex i = 0; i < len; i++) {
        UniChar u = CFStringGetCharacterAtIndex(v, i);
        if (!ascii) b[n++] = (unsigned char)(u >> 8);
        b[n++] = (unsigned char)u;
    }
    s_string(s, b, n);
    free(b);
}
static void aux_info(struct pdfw *w, CFDictionaryRef aux) {
    static const struct { const CFStringRef *key; const char *name; } k[] = {{&PCG(kCGPDFContextTitle), "Title"}, {&PCG(kCGPDFContextAuthor), "Author"},
        {&PCG(kCGPDFContextSubject), "Subject"}, {&PCG(kCGPDFContextKeywords), "Keywords"}, {&PCG(kCGPDFContextCreator), "Creator"}};
    for (size_t i = 0; aux && i < sizeof k / sizeof *k; i++) {
        CFTypeRef v = CFDictionaryGetValue(aux, *k[i].key);
        if (v && CFGetTypeID(v) == CFArrayGetTypeID() && CFArrayGetCount(v)) v = CFArrayGetValueAtIndex(v, 0);
        if (!v || CFGetTypeID(v) != CFStringGetTypeID()) continue;
        s_fmt(&w->info, " /%s ", k[i].name);
        text(&w->info, v);
    }
}
/* boxes in a page or context dictionary are CGRects wrapped in CFData */
static bool dict_box(CFDictionaryRef d, CFStringRef key, pcg_rect *r) {
    CFTypeRef v = d ? CFDictionaryGetValue(d, key) : NULL;
    if (!v || CFGetTypeID(v) != CFDataGetTypeID() || CFDataGetLength(v) != (CFIndex)sizeof *r) return false;
    memcpy(r, CFDataGetBytePtr(v), sizeof *r);
    return true;
}
static const CFStringRef *const box_keys[5] = {&PCG(kCGPDFContextMediaBox), &PCG(kCGPDFContextCropBox), &PCG(kCGPDFContextBleedBox), &PCG(kCGPDFContextTrimBox), &PCG(kCGPDFContextArtBox)};
#endif

PCG_EXPORT pcg_context_ref PCG(CGPDFContextCreate)(pcg_data_consumer_ref consumer, const pcg_rect *media, pcg_cf aux) {
    PCG_CALL();
    if (!consumer) return NULL;
    pcg_ctx_class();
    struct pcg_context *c = pcg_obj_new(PCG_CLS_CONTEXT, sizeof *c);
    if (!c) return NULL;
    struct pdfw *w = calloc(1, sizeof *w);
    c->gs = calloc(1, sizeof *c->gs);
    if (!w || !c->gs) { free(w); pcg_obj_release(c); return NULL; }
    c->pdf = w; c->bsx = c->bsy = 1; c->off_a = c->off_r = c->off_g = c->off_b = -1; c->model = CS_RGB;
    w->out = (struct pcg_data_consumer *)PCG(CGDataConsumerRetain)(consumer);
    w->media = media ? PCG(CGRectStandardize)(*media) : (pcg_rect){{0, 0}, {612, 792}};
#ifdef PCG_USE_CF
    dict_box(aux, PCG(kCGPDFContextMediaBox), &w->media);
    aux_info(w, aux);
#else
    (void)aux;
#endif
    begin_page(c, NULL); w->open = false; /* the state is there before the first page */
    c->w = c->h = 0; c->gs->clip = c->gs->box = (pcg_rect){{0, 0}, {0, 0}};
    out(w, "%PDF-1.4\n%\xc4\xe5\xf2\xe5\xeb\xa7\xf3\xa0\xd0\xc4\xc6\n", 22);
    new_obj(w); new_obj(w); /* 1 the catalog, 2 the page tree */
    return c;
}
PCG_EXPORT pcg_context_ref PCG(CGPDFContextCreateWithURL)(pcg_cf url, const pcg_rect *media, pcg_cf aux) {
    PCG_CALL();
    pcg_data_consumer_ref d = PCG(CGDataConsumerCreateWithURL)(url);
    if (!d) return NULL;
    pcg_context_ref c = PCG(CGPDFContextCreate)(d, media, aux);
    PCG(CGDataConsumerRelease)(d);
    return c;
}
PCG_EXPORT void PCG(CGContextBeginPage)(pcg_context_ref c, const pcg_rect *media) {
    PCG_CALL();
    if (!c || !c->pdf || c->pdf->closed) return;
    end_page(c);
    begin_page(c, media);
}
PCG_EXPORT void PCG(CGContextEndPage)(pcg_context_ref c) { PCG_CALL(); if (c && c->pdf && !c->pdf->closed) end_page(c); }
PCG_EXPORT void PCG(CGPDFContextBeginPage)(pcg_context_ref c, pcg_cf page_info) {
    PCG_CALL();
    if (!c || !c->pdf || c->pdf->closed) return;
    end_page(c);
    struct pdfw *w = c->pdf;
    pcg_rect m = w->media;
#ifdef PCG_USE_CF
    dict_box(page_info, PCG(kCGPDFContextMediaBox), &m);
#endif
    begin_page(c, &m);
#ifdef PCG_USE_CF
    for (int i = 1; i < 5; i++) w->has_box[i] = dict_box(page_info, *box_keys[i], &w->page_box[i]);
#else
    (void)page_info;
#endif
}
PCG_EXPORT void PCG(CGPDFContextBeginTag)(pcg_context_ref c, int type, pcg_cf properties) {
    PCG_CALL();
    if (!c || !c->pdf || !recording(c)) return;
    struct pdfw *w = c->pdf;
    if (w->ntags == w->captags) {
        size_t n = w->captags ? w->captags * 2 : 16;
        struct tag *m = realloc(w->tags, n * sizeof *m);
        if (!m) return;
        w->tags = m; w->captags = n;
    }
    if (!w->pageobj) w->pageobj = new_obj(w);
    struct tag t = {type, w->cur_tag, ++w->mcid, w->pageobj, 0, NULL};
#ifdef PCG_USE_CF
    static const struct { const CFStringRef *key; const char *name; } k[] = {{&PCG(kCGPDFTagPropertyLanguageText), "Lang"},
        {&PCG(kCGPDFTagPropertyAlternativeText), "Alt"}, {&PCG(kCGPDFTagPropertyActualText), "ActualText"}, {&PCG(kCGPDFTagPropertyTitleText), "T"}};
    struct str a = {0};
    for (size_t i = 0; properties && i < sizeof k / sizeof *k; i++) {
        CFTypeRef v = CFDictionaryGetValue(properties, *k[i].key);
        if (!v || CFGetTypeID(v) != CFStringGetTypeID()) continue;
        s_fmt(&a, " /%s ", k[i].name);
        text(&a, v);
    }
    if (a.n) { s_add(&a, "", 1); t.attrs = a.d; } else free(a.d);
#else
    (void)properties;
#endif
    if (w->cur_tag) w->tags[w->cur_tag - 1].kids++;
    w->tags[w->ntags++] = t;
    w->cur_tag = (int)w->ntags;
    s_fmt(&w->content, "/P << /MCID %d >> BDC\n", t.mcid);
}
PCG_EXPORT void PCG(CGPDFContextEndTag)(pcg_context_ref c) {
    PCG_CALL();
    if (!c || !c->pdf || !recording(c) || !c->pdf->cur_tag) return;
    s_add(&c->pdf->content, "EMC\n", 4);
    c->pdf->cur_tag = c->pdf->tags[c->pdf->cur_tag - 1].parent;
}
PCG_EXPORT void PCG(CGPDFContextEndPage)(pcg_context_ref c) { PCG_CALL(); if (c && c->pdf && !c->pdf->closed) end_page(c); }
PCG_EXPORT void PCG(CGPDFContextClose)(pcg_context_ref c) { PCG_CALL(); if (c && c->pdf) close_file(c); }

#ifdef PCG_USE_CF
/* a link: the rectangle is given in default page space */
static void annot(struct pcg_context *c, pcg_rect r, const char *action) {
    struct pdfw *w = c->pdf;
    r = PCG(CGRectStandardize)(r);
    double v[4] = {r.origin.x, r.origin.y, r.origin.x + r.size.width, r.origin.y + r.size.height};
    struct str d = {0};
    s_add(&d, "<< /Type /Annot /Subtype /Link /Border [0 0 0] /Rect [", 54);
    s_nums(&d, 4, v);
    s_add(&d, "] ", 2); s_add(&d, action, strlen(action)); s_add(&d, " >>", 3);
    int n = new_obj(w);
    obj_text(w, n, d.d);
    free(d.d);
    s_fmt(&w->annots, "%d 0 R ", n);
}
static void name_of(struct str *s, CFStringRef name) {
    char b[256];
    if (!CFStringGetCString(name, b, sizeof b, kCFStringEncodingUTF8)) b[0] = 0;
    s_add(s, "/", 1);
    for (const unsigned char *p = (const unsigned char *)b; *p; p++) {
        if (*p <= 32 || *p > 126 || strchr("()<>[]{}/%#", *p)) s_fmt(s, "#%02X", *p);
        else s_add(s, p, 1);
    }
}
PCG_EXPORT void PCG(CGPDFContextSetURLForRect)(pcg_context_ref c, pcg_cf url, pcg_rect r) {
    PCG_CALL();
    if (!c || !c->pdf || !url || !recording(c)) return;
    char b[2048];
    if (!CFStringGetCString(CFURLGetString(url), b, sizeof b, kCFStringEncodingUTF8)) return;
    struct str a = {0};
    s_add(&a, "/A << /S /URI /URI ", 19);
    s_string(&a, (const unsigned char *)b, strlen(b));
    s_add(&a, " >>", 3);
    annot(c, r, a.d);
    free(a.d);
}
PCG_EXPORT void PCG(CGPDFContextSetOutline)(pcg_context_ref c, pcg_cf outline) {
    PCG_CALL();
    if (!c || !c->pdf || c->pdf->closed) return;
#ifdef PCG_USE_CF
    if (c->pdf->outline) CFRelease(c->pdf->outline);
    c->pdf->outline = outline ? CFRetain(outline) : NULL;
#else
    (void)outline;
#endif
}
PCG_EXPORT void PCG(CGPDFContextAddDocumentMetadata)(pcg_context_ref c, pcg_cf metadata) {
    PCG_CALL();
    if (!c || !c->pdf || c->pdf->closed || !metadata) return;
#ifdef PCG_USE_CF
    struct pdfw *w = c->pdf;
    free(w->meta);
    w->meta_len = (size_t)CFDataGetLength(metadata);
    w->meta = malloc(w->meta_len ? w->meta_len : 1);
    if (w->meta) memcpy(w->meta, CFDataGetBytePtr(metadata), w->meta_len);
#endif
}
PCG_EXPORT void PCG(CGPDFContextAddDestinationAtPoint)(pcg_context_ref c, pcg_cf name, pcg_point p) {
    PCG_CALL();
    if (!c || !c->pdf || !name || !recording(c)) return;
    struct pdfw *w = c->pdf;
    s_add(&w->dests, " ", 1);
    name_of(&w->dests, name);
    if (!w->pageobj) w->pageobj = new_obj(w);
    s_fmt(&w->dests, " [%d 0 R /XYZ ", w->pageobj);
    s_num(&w->dests, p.x); s_num(&w->dests, p.y);
    s_add(&w->dests, "0]", 2);
}
PCG_EXPORT void PCG(CGPDFContextSetDestinationForRect)(pcg_context_ref c, pcg_cf name, pcg_rect r) {
    PCG_CALL();
    if (!c || !c->pdf || !name || !recording(c)) return;
    struct str a = {0};
    s_add(&a, "/Dest ", 6);
    name_of(&a, name);
    annot(c, r, a.d);
    free(a.d);
}
#endif
