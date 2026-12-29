/* CGPDFContentStream, CGPDFOperatorTable and CGPDFScanner.  BSD-2-Clause.
 * Behaviour compared with macOS 26.7.2 (test/pdf.inc, section "pdfscan"). */
#include "pcg_pdfcs.h"

/* ---- reading operators ---- */
bool pdf_ops_open(struct pdfops *o, struct CGPDFDocument *d, struct CGPDFStream *const *streams, size_t count) {
    memset(o, 0, sizeof *o);
    uint8_t *all = NULL;
    size_t n = 0;
    for (size_t i = 0; i < count; i++) {
        size_t len;
        uint8_t *s = pdf_stream_data(streams[i], &len, NULL);
        if (!s) continue;
        uint8_t *m = realloc(all, n + len + 1);
        if (!m) { free(s); break; }
        all = m;
        memcpy(all + n, s, len); n += len; all[n++] = '\n'; /* streams are separate tokens */
        free(s);
    }
    o->data = all;
    o->lex = (struct pdflex){all, all + n, &o->arena, d, true, 0};
    return true;
}
void pdf_ops_close(struct pdfops *o) { free(o->data); pdf_arena_free(&o->arena); }

static bool space(int c) { return c == 0 || c == 9 || c == 10 || c == 12 || c == 13 || c == 32; }
/* "BI key value ... ID data EI" */
static pdfobj *inline_image(struct pdfops *o) {
    struct pdflex *l = &o->lex;
    pdfobj *s = pdf_alloc(&o->arena, sizeof *s);
    s->type = PDF_STREAM; s->u.stm.dict.doc = l->doc;
    char kw[8];
    for (;;) {
        pdfobj *k = pdf_parse(l, kw, sizeof kw);
        if (!k) { if (!strcmp(kw, "ID") || l->p >= l->end) break; continue; }
        pdfobj *v = pdf_parse(l, kw, sizeof kw);
        if (!v) break;
        if (k->type == PDF_NAME) pdf_dict_put(&o->arena, &s->u.stm.dict, k->u.name, v);
    }
    if (l->p < l->end) l->p++; /* the one white space after ID */
    const uint8_t *d = l->p, *e = NULL;
    double len = -1, w = 0, h = 0, bpc = 8;
    struct CGPDFDictionary *dict = &s->u.stm.dict;
    pdfobj *v;
    if ((v = pdf_dict_get(dict, "L")) || (v = pdf_dict_get(dict, "Length"))) pdf_number(v, &len);
    if (len < 0 && !pdf_dict_get(dict, "F") && !pdf_dict_get(dict, "Filter")) {
        pdfobj *cs = pdf_dict_get(dict, "CS");
        if (!cs) cs = pdf_dict_get(dict, "ColorSpace");
        pdfobj *m = pdf_dict_get(dict, "IM");
        if (!m) m = pdf_dict_get(dict, "ImageMask");
        int nc = 0;
        if (m && m->type == PDF_BOOL && m->u.b) { nc = 1; bpc = 1; }
        else if (cs && cs->type == PDF_NAME)
            nc = !strcmp(cs->u.name, "G") || !strcmp(cs->u.name, "DeviceGray") ? 1 : !strcmp(cs->u.name, "RGB") || !strcmp(cs->u.name, "DeviceRGB") ? 3 : !strcmp(cs->u.name, "CMYK") || !strcmp(cs->u.name, "DeviceCMYK") ? 4 : 0;
        else if (cs && cs->type == PDF_ARRAY) nc = 1; /* indexed */
        if ((v = pdf_dict_get(dict, "W")) || (v = pdf_dict_get(dict, "Width"))) pdf_number(v, &w);
        if ((v = pdf_dict_get(dict, "H")) || (v = pdf_dict_get(dict, "Height"))) pdf_number(v, &h);
        if (!(m && m->type == PDF_BOOL && m->u.b) && ((v = pdf_dict_get(dict, "BPC")) || (v = pdf_dict_get(dict, "BitsPerComponent")))) pdf_number(v, &bpc);
        if (nc && w > 0 && w < 1e5 && h > 0 && h < 1e5) len = floor((w * nc * bpc + 7) / 8) * h;
    }
    /* the data is all that stands before the "EI" that follows white space; a known length is only a place to start */
    const uint8_t *from = len >= 0 && len <= (double)(l->end - d) ? d + (size_t)len : d;
    for (const uint8_t *p = from; p + 2 <= l->end; p++)
        if (p[0] == 'E' && p[1] == 'I' && (p == d || space(p[-1])) && (p + 2 == l->end || space(p[2]))) { e = p; break; }
    if (!e) e = l->end;
    s->u.stm.raw = d; s->u.stm.rawlen = (size_t)(e - d);
    l->p = e + 2 <= l->end ? e + 2 : l->end;
    return s;
}
/* the operators of PDF 32000-1; anything else is passed over, its operands stay for the next operator */
/* the number of operands each takes; -1 as many as there are.  BX and EX are never handed out (measured). */
static const struct { char name[4]; signed char args; } operators[] = {
    {"b", 0}, {"B", 0}, {"b*", 0}, {"B*", 0}, {"BDC", 2}, {"BI", 0}, {"BMC", 1}, {"BT", 0}, {"c", 6}, {"cm", 6}, {"cs", 1}, {"CS", 1}, {"d", 2}, {"d0", 2},
    {"d1", 6}, {"Do", 1}, {"DP", 2}, {"EI", 1}, {"EMC", 0}, {"ET", 0}, {"f", 0}, {"F", 0}, {"f*", 0}, {"g", 1}, {"G", 1}, {"gs", 1}, {"h", 0},
    {"i", 1}, {"ID", 0}, {"j", 1}, {"J", 1}, {"k", 4}, {"K", 4}, {"l", 2}, {"m", 2}, {"M", 1}, {"MP", 1}, {"n", 0}, {"q", 0}, {"Q", 0}, {"re", 4}, {"rg", 3},
    {"RG", 3}, {"ri", 1}, {"s", 0}, {"S", 0}, {"sc", -1}, {"SC", -1}, {"scn", -1}, {"SCN", -1}, {"sh", 1}, {"T*", 0}, {"Tc", 1}, {"Td", 2}, {"TD", 2},
    {"Tf", 2}, {"Tj", 1}, {"TJ", 1}, {"TL", 1}, {"Tm", 6}, {"Tr", 1}, {"Ts", 1}, {"Tw", 1}, {"Tz", 1}, {"v", 4}, {"w", 1}, {"W", 0}, {"W*", 0}, {"y", 4},
    {"\'", 1}, {"\"", 3}};
static int arity(const char *op) {
    for (size_t i = 0; i < sizeof operators / sizeof *operators; i++) if (!strcmp(operators[i].name, op)) return operators[i].args;
    return -2;
}
static bool known(const char *op) { return arity(op) != -2; }
void pdf_ops_discard(struct pdfops *o, const char *op) {
    int n = arity(op);
    o->n = n < 0 || n > o->n ? 0 : o->n - n;
}
bool pdf_ops_next(struct pdfops *o, char *op, size_t opn) {
    if (!o->keep) o->n = 0;
    for (;;) {
        pdfobj *v = pdf_parse(&o->lex, op, opn);
        if (v) {
            if (o->n == 512) { memmove(o->stack, o->stack + 1, 511 * sizeof *o->stack); o->n--; }
            o->stack[o->n++] = v;
            continue;
        }
        if (!op[0]) { if (o->lex.p >= o->lex.end) return false; continue; }
        if (!strcmp(op, "BI")) { if (!o->keep || o->n == 512) o->n = 0; o->stack[o->n++] = inline_image(o); strcpy(op, "EI"); return true; }
        if (!known(op)) continue;
        return true;
    }
}

/* ---- content streams ---- */
struct CGPDFStream **pdf_page_contents(struct CGPDFPage *p, size_t *count) {
    pdfobj *c = pdf_dict_get(p->dict, "Contents");
    size_t n = !c ? 0 : c->type == PDF_ARRAY ? c->u.arr.n : 1;
    struct CGPDFStream **v = calloc(n ? n : 1, sizeof *v);
    *count = 0;
    for (size_t i = 0; v && i < n; i++) {
        pdfobj *s = c->type == PDF_ARRAY ? pdf_array_get(&c->u.arr, i) : c;
        if (s && s->type == PDF_STREAM) v[(*count)++] = &s->u.stm;
    }
    return v;
}
static void cs_fin(void *o) {
    struct CGPDFContentStream *c = o;
    free(c->streams); pcg_obj_release(c->doc); pcg_obj_release(c->parent);
}
static void cs_init(void) { pcg_obj_class(PCG_CLS_PDFCONTENT, "CGPDFContentStream", cs_fin, NULL); }
PCG_EXPORT struct CGPDFContentStream *PCG(CGPDFContentStreamCreateWithPage)(struct CGPDFPage *page) {
    PCG_CALL();
    if (!page) return NULL;
    cs_init();
    struct CGPDFContentStream *c = pcg_obj_new(PCG_CLS_PDFCONTENT, sizeof *c);
    if (!c) return NULL;
    c->doc = pcg_obj_retain(page->doc);
    c->streams = pdf_page_contents(page, &c->nstreams);
    pdfobj *r = pdf_page_attr(page, "Resources");
    c->resources = r && r->type == PDF_DICT ? &r->u.dict : NULL;
    return c;
}
PCG_EXPORT struct CGPDFContentStream *PCG(CGPDFContentStreamCreateWithStream)(struct CGPDFStream *stream, struct CGPDFDictionary *res, struct CGPDFContentStream *parent) {
    PCG_CALL();
    if (!stream) return NULL;
    cs_init();
    struct CGPDFContentStream *c = pcg_obj_new(PCG_CLS_PDFCONTENT, sizeof *c);
    if (!c) return NULL;
    c->doc = pcg_obj_retain(stream->dict.doc);
    c->streams = malloc(sizeof *c->streams);
    if (c->streams) { c->streams[0] = stream; c->nstreams = 1; }
    c->resources = res; c->parent = pcg_obj_retain(parent);
    return c;
}
PCG_EXPORT struct CGPDFContentStream *PCG(CGPDFContentStreamRetain)(struct CGPDFContentStream *c) { PCG_CALL(); return pcg_obj_retain(c); }
PCG_EXPORT void PCG(CGPDFContentStreamRelease)(struct CGPDFContentStream *c) { PCG_CALL(); pcg_obj_release(c); }
PCG_EXPORT pdfobj *PCG(CGPDFContentStreamGetResource)(struct CGPDFContentStream *c, const char *category, const char *name) {
    PCG_CALL();
    for (; c; c = c->parent) {
        pdfobj *o = pdf_dict_get(pdf_dict_dict(c->resources, category), name);
        if (o) return o;
    }
    return NULL;
}
#ifdef PCG_USE_CF
/* borrowed stream pointers in an array */
PCG_EXPORT pcg_cf PCG(CGPDFContentStreamGetStreams)(struct CGPDFContentStream *c) {
    PCG_CALL();
    return c ? CFArrayCreate(NULL, (const void **)c->streams, (CFIndex)c->nstreams, NULL) : NULL;
}
#else
PCG_EXPORT pcg_cf PCG(CGPDFContentStreamGetStreams)(struct CGPDFContentStream *c) { PCG_CALL(); (void)c; return NULL; }
#endif

/* ---- operator tables and the scanner ---- */
struct CGPDFOperatorTable { PCG_OBJ_HEAD struct { char name[8]; pcg_pdf_opfn fn; } *v; size_t n, cap; };
struct CGPDFScanner {
    PCG_OBJ_HEAD
    struct CGPDFContentStream *cs; struct CGPDFOperatorTable *table; void *info;
    struct pdfops ops; bool open, stopped;
};
static void table_fin(void *o) { free(((struct CGPDFOperatorTable *)o)->v); }
static void table_init(void) { pcg_obj_class(PCG_CLS_PDFTABLE, "CGPDFOperatorTable", table_fin, NULL); }
static void scan_fin(void *o) {
    struct CGPDFScanner *s = o;
    if (s->open) pdf_ops_close(&s->ops);
    pcg_obj_release(s->cs); pcg_obj_release(s->table);
}
static void scan_init(void) { pcg_obj_class(PCG_CLS_PDFSCANNER, "CGPDFScanner", scan_fin, NULL); }

PCG_EXPORT struct CGPDFOperatorTable *PCG(CGPDFOperatorTableCreate)(void) {
    PCG_CALL(); table_init();
    return pcg_obj_new(PCG_CLS_PDFTABLE, sizeof(struct CGPDFOperatorTable));
}
PCG_EXPORT struct CGPDFOperatorTable *PCG(CGPDFOperatorTableRetain)(struct CGPDFOperatorTable *t) { PCG_CALL(); return pcg_obj_retain(t); }
PCG_EXPORT void PCG(CGPDFOperatorTableRelease)(struct CGPDFOperatorTable *t) { PCG_CALL(); pcg_obj_release(t); }
PCG_EXPORT void PCG(CGPDFOperatorTableSetCallback)(struct CGPDFOperatorTable *t, const char *name, pcg_pdf_opfn fn) {
    PCG_CALL();
    if (!t || !name || strlen(name) > 7) return;
    for (size_t i = 0; i < t->n; i++) if (!strcmp(t->v[i].name, name)) { t->v[i].fn = fn; return; }
    if (t->n == t->cap) {
        size_t c = t->cap ? t->cap * 2 : 16;
        void *v = realloc(t->v, c * sizeof *t->v);
        if (!v) return;
        t->v = v; t->cap = c;
    }
    strcpy(t->v[t->n].name, name); t->v[t->n++].fn = fn;
}
PCG_EXPORT struct CGPDFScanner *PCG(CGPDFScannerCreate)(struct CGPDFContentStream *cs, struct CGPDFOperatorTable *table, void *info) {
    PCG_CALL();
    if (!cs) return NULL;
    scan_init();
    struct CGPDFScanner *s = pcg_obj_new(PCG_CLS_PDFSCANNER, sizeof *s);
    if (!s) return NULL;
    s->cs = pcg_obj_retain(cs); s->table = pcg_obj_retain(table); s->info = info;
    return s;
}
PCG_EXPORT struct CGPDFScanner *PCG(CGPDFScannerRetain)(struct CGPDFScanner *s) { PCG_CALL(); return pcg_obj_retain(s); }
PCG_EXPORT void PCG(CGPDFScannerRelease)(struct CGPDFScanner *s) { PCG_CALL(); pcg_obj_release(s); }
PCG_EXPORT struct CGPDFContentStream *PCG(CGPDFScannerGetContentStream)(struct CGPDFScanner *s) { PCG_CALL(); return s ? s->cs : NULL; }
PCG_EXPORT void PCG(CGPDFScannerStop)(struct CGPDFScanner *s) { PCG_CALL(); if (s) s->stopped = true; }
PCG_EXPORT bool PCG(CGPDFScannerScan)(struct CGPDFScanner *s) {
    PCG_CALL();
    if (!s) return false;
    if (s->open) pdf_ops_close(&s->ops);
    pdf_ops_open(&s->ops, s->cs->doc, s->cs->streams, s->cs->nstreams);
    s->open = true; s->stopped = false;
    s->ops.keep = true; /* what a callback does not take off stays on the stack */
    char op[16];
    while (!s->stopped && pdf_ops_next(&s->ops, op, sizeof op)) {
        pcg_pdf_opfn fn = NULL;
        for (size_t i = 0; s->table && i < s->table->n; i++)
            if (!strcmp(s->table->v[i].name, op)) { fn = s->table->v[i].fn; break; }
        if (fn) fn(s, s->info); else pdf_ops_discard(&s->ops, op);
    }
    return true;
}
static pdfobj *top(struct CGPDFScanner *s) { return s && s->ops.n ? pdf_resolve(s->cs->doc, s->ops.stack[s->ops.n - 1]) : NULL; }
PCG_EXPORT bool PCG(CGPDFScannerPopObject)(struct CGPDFScanner *s, pdfobj **value) {
    PCG_CALL();
    pdfobj *o = top(s);
    if (!o) return false;
    s->ops.n--;
    if (value) *value = o;
    return true;
}
/* the operand is taken off the stack whether or not its type fits */
static bool pop(struct CGPDFScanner *s, int type, void *out) {
    pdfobj *o = top(s);
    if (!o) return false;
    s->ops.n--;
    return PCG(CGPDFObjectGetValue)(o, type, out);
}
#define POP(name, type, T) PCG_EXPORT bool PCG(name)(struct CGPDFScanner *s, T *value) { PCG_CALL(); return pop(s, type, value); }
POP(CGPDFScannerPopBoolean, PDF_BOOL, unsigned char)
POP(CGPDFScannerPopInteger, PDF_INT, long)
POP(CGPDFScannerPopNumber, PDF_REAL, pcg_float)
POP(CGPDFScannerPopName, PDF_NAME, const char *)
POP(CGPDFScannerPopString, PDF_STRING, struct CGPDFString *)
POP(CGPDFScannerPopArray, PDF_ARRAY, struct CGPDFArray *)
POP(CGPDFScannerPopDictionary, PDF_DICT, struct CGPDFDictionary *)
POP(CGPDFScannerPopStream, PDF_STREAM, struct CGPDFStream *)
