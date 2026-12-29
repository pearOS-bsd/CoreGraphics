/* PDF file structure (PDF 32000-1, 7): tokens, objects, cross-reference tables and streams, object streams, and the
 * recovery of a damaged file by looking for its objects.  BSD-2-Clause.
 * Considered before writing: Cocotron's O2PDF (MIT, Objective-C, upstream/ravynos-Onyx2D) and pdfio (Apache-2.0, reads
 * files only, its own object model).  CGPDF hands out borrowed pointers into the object graph, so the graph is ours. */
#include "pcg_pdf.h"
#include <stdio.h>
#include <math.h>

void *pdf_alloc(struct pdfarena *a, size_t n) {
    n = (n + sizeof(max_align_t) - 1) / sizeof(max_align_t) * sizeof(max_align_t);
    if (!a->head || a->head->cap - a->head->used < n) {
        size_t cap = n > 1 << 15 ? n : 1 << 15;
        struct pdfblock *b = calloc(1, sizeof *b + cap);
        if (!b) abort();
        b->cap = cap; b->next = a->head; a->head = b;
    }
    void *p = (char *)a->head->data + a->head->used;
    a->head->used += n;
    return p;
}
void pdf_arena_free(struct pdfarena *a) {
    while (a->head) { struct pdfblock *b = a->head; a->head = b->next; free(b); }
}
static pdfobj *obj(struct pdfarena *a, int type) { pdfobj *o = pdf_alloc(a, sizeof *o); o->type = (uint8_t)type; return o; }

void pdf_array_push(struct pdfarena *ar, struct CGPDFArray *a, pdfobj *o) {
    if (a->n == a->cap) {
        size_t c = a->cap ? a->cap * 2 : 8;
        pdfobj **v = pdf_alloc(ar, c * sizeof *v);
        if (a->n) memcpy(v, a->v, a->n * sizeof *v);
        a->v = v; a->cap = c;
    }
    a->v[a->n++] = o;
}
void pdf_dict_put(struct pdfarena *ar, struct CGPDFDictionary *d, char *key, pdfobj *o) {
    for (size_t i = 0; i < d->n; i++) if (!strcmp(d->key[i], key)) { d->v[i] = o; return; }
    if (d->n == d->cap) {
        size_t c = d->cap ? d->cap * 2 : 8;
        char **k = pdf_alloc(ar, c * sizeof *k);
        pdfobj **v = pdf_alloc(ar, c * sizeof *v);
        if (d->n) { memcpy(k, d->key, d->n * sizeof *k); memcpy(v, d->v, d->n * sizeof *v); }
        d->key = k; d->v = v; d->cap = c;
    }
    d->key[d->n] = key; d->v[d->n++] = o;
}

static bool is_space(int c) { return c == 0 || c == 9 || c == 10 || c == 12 || c == 13 || c == 32; }
static bool is_delim(int c) { return c == '(' || c == ')' || c == '<' || c == '>' || c == '[' || c == ']' || c == '{' || c == '}' || c == '/' || c == '%'; }
static bool is_regular(int c) { return !is_space(c) && !is_delim(c); }
void pdf_skip_space(struct pdflex *l) {
    while (l->p < l->end) {
        if (is_space(*l->p)) l->p++;
        else if (*l->p == '%') { while (l->p < l->end && *l->p != '\n' && *l->p != '\r') l->p++; }
        else break;
    }
}
static int hexv(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

static char *read_name(struct pdflex *l) {
    const uint8_t *s = l->p;
    while (l->p < l->end && is_regular(*l->p)) l->p++;
    char *n = pdf_alloc(l->arena, (size_t)(l->p - s) + 1), *o = n;
    for (const uint8_t *q = s; q < l->p; q++) {
        if (*q == '#' && q + 2 < l->p && hexv(q[1]) >= 0 && hexv(q[2]) >= 0) { *o++ = (char)(hexv(q[1]) << 4 | hexv(q[2])); q += 2; }
        else *o++ = (char)*q;
    }
    return n;
}
static pdfobj *literal_string(struct pdflex *l) {
    const uint8_t *s = l->p;
    int depth = 1;
    while (l->p < l->end) {
        if (*l->p == '\\' && l->p + 1 < l->end) l->p += 2;
        else { if (*l->p == '(') depth++; else if (*l->p == ')' && !--depth) break; l->p++; }
    }
    const uint8_t *e = l->p;
    if (l->p < l->end) l->p++;
    pdfobj *o = obj(l->arena, PDF_STRING);
    uint8_t *d = pdf_alloc(l->arena, (size_t)(e - s) + 1), *w = d;
    for (const uint8_t *q = s; q < e; q++) {
        if (*q == '\r') { *w++ = '\n'; if (q + 1 < e && q[1] == '\n') q++; continue; }
        if (*q != '\\') { *w++ = *q; continue; }
        if (++q >= e) break;
        switch (*q) {
        case 'n': *w++ = '\n'; break;
        case 'r': *w++ = '\r'; break;
        case 't': *w++ = '\t'; break;
        case 'b': *w++ = '\b'; break;
        case 'f': *w++ = '\f'; break;
        case '\r': if (q + 1 < e && q[1] == '\n') q++; break;
        case '\n': break;
        default:
            if (*q >= '0' && *q <= '7') {
                int v = *q - '0';
                for (int k = 0; k < 2 && q + 1 < e && q[1] >= '0' && q[1] <= '7'; k++) v = v * 8 + *++q - '0';
                *w++ = (uint8_t)v;
            } else *w++ = *q;
        }
    }
    o->u.str.bytes = d; o->u.str.len = (size_t)(w - d);
    return o;
}
static pdfobj *hex_string(struct pdflex *l) {
    const uint8_t *s = l->p;
    while (l->p < l->end && *l->p != '>') l->p++;
    pdfobj *o = obj(l->arena, PDF_STRING);
    uint8_t *d = pdf_alloc(l->arena, (size_t)(l->p - s) / 2 + 2), *w = d;
    int hi = -1;
    for (const uint8_t *q = s; q < l->p; q++) {
        int v = hexv(*q);
        if (v < 0) continue;
        if (hi < 0) hi = v; else { *w++ = (uint8_t)(hi << 4 | v); hi = -1; }
    }
    if (hi >= 0) *w++ = (uint8_t)(hi << 4);
    if (l->p < l->end) l->p++;
    o->u.str.bytes = d; o->u.str.len = (size_t)(w - d);
    return o;
}
/* a regular token as a number; false if it is something else */
static bool number(const uint8_t *s, size_t n, long *iv, double *rv, bool *real) {
    size_t i = 0;
    bool neg = false, any = false;
    while (i < n && (s[i] == '+' || s[i] == '-')) neg ^= s[i++] == '-';
    double v = 0, scale = 1;
    *real = false;
    for (; i < n; i++) {
        if (s[i] == '.' && !*real) *real = true;
        else if (s[i] >= '0' && s[i] <= '9') { any = true; if (*real) v += (s[i] - '0') * (scale /= 10); else v = v * 10 + (s[i] - '0'); }
        else return false;
    }
    if (!any && !*real) return false;
    if (neg) v = -v;
    *rv = v;
    if (fabs(v) > 9.2e18) *real = true;
    *iv = *real ? 0 : (long)v;
    return true;
}

pdfobj *pdf_parse(struct pdflex *l, char *kw, size_t kwn) {
    if (kwn) kw[0] = 0;
    pdf_skip_space(l);
    if (l->p >= l->end) return NULL;
    int c = *l->p;
    if (c == '/') { l->p++; pdfobj *o = obj(l->arena, PDF_NAME); o->u.name = read_name(l); return o; }
    if (c == '(') { l->p++; return literal_string(l); }
    if (c == '<') {
        if (l->p + 1 < l->end && l->p[1] == '<') {
            l->p += 2;
            pdfobj *o = obj(l->arena, PDF_DICT);
            o->u.dict.doc = l->doc;
            while (++l->depth < 100) {
                char k[32];
                pdfobj *key = pdf_parse(l, k, sizeof k);
                l->depth--;
                if (!key) { if (!strcmp(k, ">>") || l->p >= l->end) return o; continue; }
                if (key->type != PDF_NAME) continue;
                l->depth++;
                pdfobj *v = pdf_parse(l, k, sizeof k);
                l->depth--;
                if (!v) { if (!strcmp(k, ">>") || l->p >= l->end) return o; continue; }
                pdf_dict_put(l->arena, &o->u.dict, key->u.name, v);
            }
            l->depth--;
            return o;
        }
        l->p++;
        return hex_string(l);
    }
    if (c == '[') {
        l->p++;
        pdfobj *o = obj(l->arena, PDF_ARRAY);
        o->u.arr.doc = l->doc;
        while (++l->depth < 100) {
            char k[32];
            pdfobj *v = pdf_parse(l, k, sizeof k);
            l->depth--;
            if (v) { pdf_array_push(l->arena, &o->u.arr, v); continue; }
            if (!strcmp(k, "]") || l->p >= l->end) return o;
        }
        l->depth--;
        return o;
    }
    if (c == '>' && l->p + 1 < l->end && l->p[1] == '>') { l->p += 2; snprintf(kw, kwn, ">>"); return NULL; }
    if (is_delim(c)) { l->p++; if (kwn > 1) { kw[0] = (char)c; kw[1] = 0; } return NULL; }
    const uint8_t *s = l->p;
    while (l->p < l->end && is_regular(*l->p)) l->p++;
    size_t n = (size_t)(l->p - s);
    long iv; double rv; bool real;
    if (number(s, n, &iv, &rv, &real)) {
        if (real) { pdfobj *o = obj(l->arena, PDF_REAL); o->u.r = rv; return o; }
        /* "num gen R" */
        if (!l->content && iv >= 0 && iv < 1 << 24) {
            struct pdflex m = *l;
            pdf_skip_space(&m);
            long gen = 0;
            const uint8_t *g = m.p;
            while (m.p < m.end && *m.p >= '0' && *m.p <= '9' && gen < 1000000) gen = gen * 10 + *m.p++ - '0';
            if (m.p > g) {
                pdf_skip_space(&m);
                if (m.p < m.end && *m.p == 'R' && (m.p + 1 == m.end || !is_regular(m.p[1]))) {
                    l->p = m.p + 1;
                    pdfobj *o = obj(l->arena, PDF_REF);
                    o->u.ref.num = (int)iv; o->u.ref.gen = (int)gen;
                    return o;
                }
            }
        }
        pdfobj *o = obj(l->arena, PDF_INT); o->u.i = iv; return o;
    }
    if (n == 4 && !memcmp(s, "true", 4)) { pdfobj *o = obj(l->arena, PDF_BOOL); o->u.b = true; return o; }
    if (n == 5 && !memcmp(s, "false", 5)) { pdfobj *o = obj(l->arena, PDF_BOOL); return o; }
    if (n == 4 && !memcmp(s, "null", 4)) return obj(l->arena, PDF_NULL);
    if (kwn) { size_t m = n < kwn - 1 ? n : kwn - 1; memcpy(kw, s, m); kw[m] = 0; }
    return NULL;
}

/* ---- objects by number ---- */
static const uint8_t *find(const uint8_t *p, const uint8_t *end, const char *s) {
    size_t n = strlen(s);
    while (p + n <= end) {
        const uint8_t *q = memchr(p, s[0], (size_t)(end - p) - n + 1);
        if (!q) return NULL;
        if (!memcmp(q, s, n)) return q;
        p = q + 1;
    }
    return NULL;
}
/* "num gen obj ... endobj" at off; a dictionary followed by "stream" becomes a stream */
static pdfobj *indirect(struct CGPDFDocument *d, size_t off, int num) {
    if (off >= d->size) return NULL;
    struct pdflex l = {d->data + off, d->data + d->size, &d->arena, d, false, 0};
    char kw[16];
    pdfobj *a = pdf_parse(&l, kw, sizeof kw), *b = pdf_parse(&l, kw, sizeof kw);
    if (!a || !b || a->type != PDF_INT || b->type != PDF_INT || a->u.i != num) return NULL;
    pdfobj *k = pdf_parse(&l, kw, sizeof kw);
    if (k || strcmp(kw, "obj")) return NULL;
    pdfobj *o = pdf_parse(&l, kw, sizeof kw);
    if (!o) return obj(&d->arena, PDF_NULL);
    if (o->type != PDF_DICT) return o;
    struct pdflex m = l;
    if (pdf_parse(&m, kw, sizeof kw) || strcmp(kw, "stream")) return o;
    const uint8_t *s = m.p;
    if (s < m.end && *s == '\r') s++;
    if (s < m.end && *s == '\n') s++;
    pdfobj *st = obj(&d->arena, PDF_STREAM);
    st->u.stm.dict = o->u.dict; st->u.stm.raw = s; st->u.stm.num = num; st->u.stm.gen = (int)b->u.i;
    double len = -1;
    pdf_number(pdf_dict_get(&st->u.stm.dict, "Length"), &len);
    bool ok = len >= 0 && len <= (double)(m.end - s);
    if (ok) { /* believe Length only if "endstream" follows it */
        const uint8_t *e = s + (size_t)len;
        while (e < m.end && is_space(*e)) e++;
        ok = e + 9 <= m.end && !memcmp(e, "endstream", 9);
    }
    if (!ok) {
        const uint8_t *e = find(s, m.end, "endstream");
        if (!e) e = m.end;
        len = (double)(e - s);
    }
    st->u.stm.rawlen = (size_t)len;
    return st;
}
static void from_objstm(struct CGPDFDocument *d, int stm) {
    pdfobj *s = pdf_load(d, stm);
    if (!s || s->type != PDF_STREAM) return;
    double n = 0, first = 0;
    pdf_number(pdf_dict_get(&s->u.stm.dict, "N"), &n);
    pdf_number(pdf_dict_get(&s->u.stm.dict, "First"), &first);
    size_t len;
    uint8_t *raw = pdf_stream_data(&s->u.stm, &len, NULL);
    if (!raw || n < 0 || n > 1e6 || first < 0 || first > (double)len) { free(raw); return; }
    uint8_t *data = pdf_alloc(&d->arena, len + 1); /* lives as long as the objects parsed from it */
    memcpy(data, raw, len);
    free(raw);
    struct pdflex head = {data, data + (size_t)first, &d->arena, d, true, 0};
    for (long i = 0; i < (long)n; i++) {
        char kw[8];
        pdfobj *num = pdf_parse(&head, kw, sizeof kw), *off = pdf_parse(&head, kw, sizeof kw);
        if (!num || !off || num->type != PDF_INT || off->type != PDF_INT) break;
        long k = num->u.i;
        if (k <= 0 || (size_t)k >= d->nxref || d->xref[k].type != 2 || d->xref[k].stm != stm || d->xref[k].obj) continue;
        if (off->u.i < 0 || (double)off->u.i + first >= (double)len) continue;
        struct pdflex l = {data + (size_t)first + off->u.i, data + len, &d->arena, d, false, 0};
        d->xref[k].obj = pdf_parse(&l, kw, sizeof kw);
    }
}
pdfobj *pdf_load(struct CGPDFDocument *d, int num) {
    if (num <= 0 || (size_t)num >= d->nxref) return NULL;
    struct pdfxref *x = &d->xref[num];
    if (x->obj || x->loading) return x->obj;
    x->loading = true;
    if (x->type == 1) x->obj = indirect(d, x->off, num);
    else if (x->type == 2) from_objstm(d, x->stm);
    x->loading = false;
    return x->obj;
}
pdfobj *pdf_resolve(struct CGPDFDocument *d, pdfobj *o) {
    for (int i = 0; o && o->type == PDF_REF && i < 32; i++) o = d ? pdf_load(d, o->u.ref.num) : NULL;
    return o && o->type != PDF_REF ? o : NULL;
}

pdfobj *pdf_dict_get(struct CGPDFDictionary *d, const char *key) {
    if (!d || !key) return NULL;
    for (size_t i = 0; i < d->n; i++) if (!strcmp(d->key[i], key)) return pdf_resolve(d->doc, d->v[i]);
    return NULL;
}
struct CGPDFDictionary *pdf_dict_dict(struct CGPDFDictionary *d, const char *key) {
    pdfobj *o = pdf_dict_get(d, key);
    return !o ? NULL : o->type == PDF_DICT ? &o->u.dict : o->type == PDF_STREAM ? &o->u.stm.dict : NULL;
}
struct CGPDFArray *pdf_dict_array(struct CGPDFDictionary *d, const char *key) {
    pdfobj *o = pdf_dict_get(d, key);
    return o && o->type == PDF_ARRAY ? &o->u.arr : NULL;
}
const char *pdf_dict_name(struct CGPDFDictionary *d, const char *key) {
    pdfobj *o = pdf_dict_get(d, key);
    return o && o->type == PDF_NAME ? o->u.name : NULL;
}
struct CGPDFStream *pdf_dict_stream(struct CGPDFDictionary *d, const char *key) {
    pdfobj *o = pdf_dict_get(d, key);
    return o && o->type == PDF_STREAM ? &o->u.stm : NULL;
}
pdfobj *pdf_array_get(struct CGPDFArray *a, size_t i) { return a && i < a->n ? pdf_resolve(a->doc, a->v[i]) : NULL; }
bool pdf_number(pdfobj *o, double *v) {
    if (o && o->type == PDF_INT) { *v = (double)o->u.i; return true; }
    if (o && o->type == PDF_REAL) { *v = o->u.r; return true; }
    return false;
}
double pdf_array_num(struct CGPDFArray *a, size_t i, double dflt) { double v = dflt; pdf_number(pdf_array_get(a, i), &v); return v; }

/* ---- cross references ---- */
static bool grow(struct CGPDFDocument *d, size_t n) {
    if (n <= d->nxref) return true;
    if (n > 1 << 23) return false;
    struct pdfxref *x = realloc(d->xref, n * sizeof *x);
    if (!x) return false;
    memset(x + d->nxref, 0, (n - d->nxref) * sizeof *x);
    d->xref = x; d->nxref = n;
    return true;
}
static void take_trailer(struct CGPDFDocument *d, struct CGPDFDictionary *t) {
    if (!d->trailer) { d->trailer = pdf_alloc(&d->arena, sizeof *d->trailer); d->trailer->doc = d; }
    for (size_t i = 0; i < t->n; i++) { /* the newest section wins */
        size_t k = 0;
        while (k < d->trailer->n && strcmp(d->trailer->key[k], t->key[i])) k++;
        if (k == d->trailer->n) pdf_dict_put(&d->arena, d->trailer, t->key[i], t->v[i]);
    }
}
/* entries already set come from a newer section and stay */
static void set(struct CGPDFDocument *d, long num, int type, int gen, size_t off, int stm) {
    if (num < 0 || !grow(d, (size_t)num + 1) || d->xref[num].type) return;
    d->xref[num].type = (uint8_t)type; d->xref[num].gen = gen; d->xref[num].off = off; d->xref[num].stm = stm;
}
static long be(const uint8_t **p, int w) { long v = 0; while (w--) v = v << 8 | *(*p)++; return v; }
static struct CGPDFDictionary *xref_stream(struct CGPDFDocument *d, size_t off) {
    struct pdflex l = {d->data + off, d->data + d->size, &d->arena, d, false, 0};
    char kw[8];
    pdfobj *num = pdf_parse(&l, kw, sizeof kw);
    if (!num || num->type != PDF_INT) return NULL;
    pdfobj *s = indirect(d, off, (int)num->u.i);
    if (!s || s->type != PDF_STREAM) return NULL;
    struct CGPDFDictionary *t = &s->u.stm.dict;
    struct CGPDFArray *w = pdf_dict_array(t, "W"), *ix = pdf_dict_array(t, "Index");
    if (!w) return NULL;
    int w0 = (int)pdf_array_num(w, 0, 0), w1 = (int)pdf_array_num(w, 1, 0), w2 = (int)pdf_array_num(w, 2, 0);
    if (w0 < 0 || w0 > 8 || w1 < 0 || w1 > 8 || w2 < 0 || w2 > 8 || !(w0 + w1 + w2)) return NULL;
    size_t len;
    uint8_t *data = pdf_stream_data(&s->u.stm, &len, NULL);
    if (!data) return NULL;
    const uint8_t *p = data;
    double size = 0;
    pdf_number(pdf_dict_get(t, "Size"), &size);
    size_t pairs = ix ? ix->n / 2 : 1;
    for (size_t k = 0; k < pairs; k++) {
        long first = ix ? (long)pdf_array_num(ix, 2 * k, 0) : 0, count = ix ? (long)pdf_array_num(ix, 2 * k + 1, 0) : (long)size;
        for (long i = 0; i < count && p + w0 + w1 + w2 <= data + len; i++) {
            long type = w0 ? be(&p, w0) : 1, a = be(&p, w1), b = be(&p, w2);
            if (type == 1) set(d, first + i, 1, (int)b, (size_t)a, 0);
            else if (type == 2) set(d, first + i, 2, 0, 0, (int)a);
            else set(d, first + i, 3, 0, 0, 0);
        }
    }
    free(data);
    return t;
}
static long read_long(struct pdflex *l) {
    pdf_skip_space(l);
    long v = 0;
    const uint8_t *s = l->p;
    while (l->p < l->end && *l->p >= '0' && *l->p <= '9' && v < 1000000000000L) v = v * 10 + *l->p++ - '0';
    return l->p > s ? v : -1;
}
/* one section, classic table or stream; returns the offset of the older one, -1 at the end, -2 when broken */
static long section(struct CGPDFDocument *d, size_t off, long base) {
    if (off >= d->size) return -2;
    struct pdflex l = {d->data + off, d->data + d->size, &d->arena, d, false, 0};
    pdf_skip_space(&l);
    struct CGPDFDictionary *t;
    if (l.end - l.p >= 4 && !memcmp(l.p, "xref", 4)) {
        l.p += 4;
        for (;;) {
            struct pdflex m = l;
            long first = read_long(&m), count = read_long(&m);
            if (first < 0 || count < 0 || count > 1 << 23) break;
            l = m;
            for (long i = 0; i < count; i++) {
                long o = read_long(&l), g = read_long(&l);
                pdf_skip_space(&l);
                if (o < 0 || g < 0 || l.p >= l.end) return -2;
                int c = *l.p++;
                if (c == 'n' && o) set(d, first + i, 1, (int)g, (size_t)(o + base), 0);
                else set(d, first + i, 3, 0, 0, 0);
            }
        }
        char kw[16];
        if (pdf_parse(&l, kw, sizeof kw) || strcmp(kw, "trailer")) return -2;
        pdfobj *o = pdf_parse(&l, kw, sizeof kw);
        if (!o || o->type != PDF_DICT) return -2;
        t = &o->u.dict;
        double x;
        if (pdf_number(pdf_dict_get(t, "XRefStm"), &x)) xref_stream(d, (size_t)((long)x + base));
    } else if (!(t = xref_stream(d, off))) return -2;
    take_trailer(d, t);
    double prev;
    return pdf_number(pdf_dict_get(t, "Prev"), &prev) && prev >= 0 ? (long)prev + base : -1;
}
/* a damaged file: every "n g obj" found is an object, the last one of a number wins */
static void rebuild(struct CGPDFDocument *d) {
    free(d->xref); d->xref = NULL; d->nxref = 0; d->trailer = NULL;
    const uint8_t *end = d->data + d->size;
    for (const uint8_t *p = d->data; (p = find(p, end, "obj")); p += 3) {
        const uint8_t *q = p;
        while (q > d->data && is_space(q[-1])) q--;
        const uint8_t *g = q;
        while (q > d->data && q[-1] >= '0' && q[-1] <= '9') q--;
        if (q == g) continue;
        const uint8_t *sp = q;
        while (q > d->data && is_space(q[-1])) q--;
        const uint8_t *ne = q;
        while (q > d->data && q[-1] >= '0' && q[-1] <= '9') q--;
        if (q == ne || ne == sp || ne - q > 8) continue;
        long num = 0;
        for (const uint8_t *k = q; k < ne; k++) num = num * 10 + *k - '0';
        if (!grow(d, (size_t)num + 1)) continue;
        d->xref[num].type = 1; d->xref[num].off = (size_t)(q - d->data);
    }
    for (const uint8_t *p = d->data; (p = find(p, end, "trailer")); p += 7) {
        struct pdflex l = {p + 7, end, &d->arena, d, false, 0};
        char kw[8];
        pdfobj *o = pdf_parse(&l, kw, sizeof kw);
        if (o && o->type == PDF_DICT) { d->trailer = NULL; take_trailer(d, &o->u.dict); }
    }
    size_t n = d->nxref;
    for (size_t i = 1; i < n; i++) { /* object streams and cross reference stream trailers; without a trailer a file does not open (as on macOS) */
        pdfobj *o = d->xref[i].type == 1 ? pdf_load(d, (int)i) : NULL;
        if (!o) continue;
        struct CGPDFDictionary *t = o->type == PDF_DICT ? &o->u.dict : o->type == PDF_STREAM ? &o->u.stm.dict : NULL;
        const char *ty = t ? pdf_dict_name(t, "Type") : NULL;
        if (!ty) continue;
        if (!strcmp(ty, "XRef")) take_trailer(d, t);
        else if (!strcmp(ty, "ObjStm")) {
            size_t len;
            uint8_t *s = o->type == PDF_STREAM ? pdf_stream_data(&o->u.stm, &len, NULL) : NULL;
            double cnt = 0;
            pdf_number(pdf_dict_get(t, "N"), &cnt);
            struct pdflex l = {s, s ? s + len : s, &d->arena, d, true, 0};
            for (long k = 0; s && k < (long)cnt; k++) {
                char kw[8];
                pdfobj *num = pdf_parse(&l, kw, sizeof kw), *at = pdf_parse(&l, kw, sizeof kw);
                if (!num || !at || num->type != PDF_INT) break;
                set(d, num->u.i, 2, 0, 0, (int)i);
            }
            free(s);
        }
    }
}

/* ---- the page tree ---- */
static bool add_pages(struct CGPDFDocument *d, struct CGPDFDictionary *node, int depth, size_t *cap) {
    if (!node || depth > 64) return false;
    struct CGPDFArray *kids = pdf_dict_array(node, "Kids");
    const char *type = pdf_dict_name(node, "Type");
    if (kids && !(type && !strcmp(type, "Page"))) {
        for (size_t i = 0; i < kids->n && d->npages < 1 << 20; i++) {
            pdfobj *k = pdf_array_get(kids, i);
            if (k && k->type == PDF_DICT) add_pages(d, &k->u.dict, depth + 1, cap);
        }
        return true;
    }
    if (type && strcmp(type, "Page")) return false;
    if (d->npages == *cap) {
        size_t c = *cap ? *cap * 2 : 16;
        struct CGPDFPage **p = realloc(d->pages, c * sizeof *p);
        if (!p) return false;
        d->pages = p; *cap = c;
    }
    struct CGPDFPage *pg = pdf_page_new();
    if (!pg) return false;
    pg->doc = d; pg->dict = node; pg->number = d->npages + 1;
    d->pages[d->npages++] = pg;
    return true;
}
static bool catalog(struct CGPDFDocument *d) {
    d->catalog = d->trailer ? pdf_dict_dict(d->trailer, "Root") : NULL;
    return d->catalog && pdf_dict_dict(d->catalog, "Pages");
}
bool pdf_open(struct CGPDFDocument *d) {
    const uint8_t *end = d->data + d->size;
    const uint8_t *h = find(d->data, d->data + (d->size < 1024 ? d->size : 1024), "%PDF-");
    if (!h) return false;
    long base = (long)(h - d->data);
    d->major = 1; d->minor = 0;
    if (h + 8 <= end) { d->major = h[5] - '0'; d->minor = h[7] - '0'; }
    /* the last "startxref" */
    const uint8_t *tail = d->size > 4096 ? end - 4096 : d->data, *sx = NULL;
    for (const uint8_t *p = tail; (p = find(p, end, "startxref")); p += 9) sx = p;
    long off = -1;
    if (sx) { struct pdflex l = {sx + 9, end, &d->arena, d, false, 0}; off = read_long(&l); }
    bool ok = off >= 0;
    if (ok) off += base;
    for (int i = 0; ok && off >= 0 && i < 1000; i++) {
        long prev = section(d, (size_t)off, base);
        if (prev == -2) ok = false;
        off = prev;
    }
    if (ok) ok = catalog(d);
    if (!ok) { rebuild(d); if (!catalog(d)) return false; }
    d->info = pdf_dict_dict(d->trailer, "Info");
    d->encrypted = pdf_dict_dict(d->trailer, "Encrypt") != NULL;
    d->unlocked = !d->encrypted;
    size_t cap = 0;
    if (d->unlocked) add_pages(d, pdf_dict_dict(d->catalog, "Pages"), 0, &cap);
    const char *v = pdf_dict_name(d->catalog, "Version");
    if (v && strlen(v) == 3 && (v[0] - '0') * 10 + v[2] - '0' > d->major * 10 + d->minor) { d->major = v[0] - '0'; d->minor = v[2] - '0'; }
    return true;
}
