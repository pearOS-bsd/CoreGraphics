/* CGPDFDocument, CGPDFPage and the PDF object accessors.  BSD-2-Clause.
 * Behaviour compared with macOS 26.7.2 (test/pdf.inc, section "pdfdoc"). */
#include "pcg_pdf.h"
#include <stdio.h>
#include <math.h>

static void doc_fin(void *o) {
    struct CGPDFDocument *d = o;
    for (size_t i = 0; i < d->npages; i++) pcg_obj_release(d->pages[i]);
    free(d->pages); free(d->xref); pdf_arena_free(&d->arena);
    pcg_obj_release(d->provider);
#ifdef PCG_USE_CF
    if (d->outline) CFRelease(d->outline);
#endif
}
void pdf_doc_init(void) {
    pcg_obj_class(PCG_CLS_PDFDOC, "CGPDFDocument", doc_fin, NULL);
    pcg_obj_class(PCG_CLS_PDFPAGE, "CGPDFPage", NULL, NULL);
}
struct CGPDFPage *pdf_page_new(void) { return pcg_obj_new(PCG_CLS_PDFPAGE, sizeof(struct CGPDFPage)); }

PCG_EXPORT struct CGPDFDocument *PCG(CGPDFDocumentCreateWithProvider)(pcg_provider_ref provider) {
    PCG_CALL();
    if (!provider) return NULL;
    pdf_doc_init();
    struct CGPDFDocument *d = pcg_obj_new(PCG_CLS_PDFDOC, sizeof *d);
    if (!d) return NULL;
    d->provider = PCG(CGDataProviderRetain)(provider);
    extern const uint8_t *pcg_provider_bytes(pcg_provider_ref);
    extern size_t pcg_provider_size(pcg_provider_ref);
    d->data = pcg_provider_bytes(provider); d->size = pcg_provider_size(provider);
    if (!d->data || !pdf_open(d)) { pcg_obj_release(d); return NULL; }
    return d;
}
PCG_EXPORT struct CGPDFDocument *PCG(CGPDFDocumentCreateWithURL)(pcg_cf url) {
    PCG_CALL();
    pcg_provider_ref p = PCG(CGDataProviderCreateWithURL)(url);
    if (!p) return NULL;
    struct CGPDFDocument *d = PCG(CGPDFDocumentCreateWithProvider)(p);
    PCG(CGDataProviderRelease)(p);
    return d;
}
PCG_EXPORT struct CGPDFDocument *PCG(CGPDFDocumentRetain)(struct CGPDFDocument *d) { PCG_CALL(); return pcg_obj_retain(d); }
PCG_EXPORT void PCG(CGPDFDocumentRelease)(struct CGPDFDocument *d) { PCG_CALL(); pcg_obj_release(d); }
PCG_EXPORT unsigned long PCG(CGPDFDocumentGetTypeID)(void) { PCG_CALL(); pdf_doc_init(); return pcg_obj_typeid(PCG_CLS_PDFDOC); }
PCG_EXPORT void PCG(CGPDFDocumentGetVersion)(struct CGPDFDocument *d, int *major, int *minor) {
    PCG_CALL();
    if (major) *major = d ? d->major : 0;
    if (minor) *minor = d ? d->minor : 0;
}
PCG_EXPORT bool PCG(CGPDFDocumentIsEncrypted)(struct CGPDFDocument *d) { PCG_CALL(); return d && d->encrypted; }
PCG_EXPORT bool PCG(CGPDFDocumentIsUnlocked)(struct CGPDFDocument *d) { PCG_CALL(); if (!d) return 1; return d && d->unlocked; }
/* decryption is not there yet: a password never opens an encrypted file */
PCG_EXPORT bool PCG(CGPDFDocumentUnlockWithPassword)(struct CGPDFDocument *d, const char *password) { PCG_CALL(); (void)password; return d && d->unlocked; }
PCG_EXPORT bool PCG(CGPDFDocumentAllowsPrinting)(struct CGPDFDocument *d) { PCG_CALL(); return d && d->unlocked; }
PCG_EXPORT bool PCG(CGPDFDocumentAllowsCopying)(struct CGPDFDocument *d) { PCG_CALL(); return d && d->unlocked; }
PCG_EXPORT uint32_t PCG(CGPDFDocumentGetAccessPermissions)(struct CGPDFDocument *d) { PCG_CALL(); return d && d->unlocked ? 0xffffffffu : 0; }
PCG_EXPORT size_t PCG(CGPDFDocumentGetNumberOfPages)(struct CGPDFDocument *d) { PCG_CALL(); return d ? d->npages : 0; }
static struct CGPDFPage *page_at(struct CGPDFDocument *d, size_t n) { return d && n >= 1 && n <= d->npages ? d->pages[n - 1] : NULL; }
PCG_EXPORT struct CGPDFPage *PCG(CGPDFDocumentGetPage)(struct CGPDFDocument *d, size_t n) { PCG_CALL(); return page_at(d, n); }
PCG_EXPORT struct CGPDFDictionary *PCG(CGPDFDocumentGetCatalog)(struct CGPDFDocument *d) { PCG_CALL(); return d ? d->catalog : NULL; }
PCG_EXPORT struct CGPDFDictionary *PCG(CGPDFDocumentGetInfo)(struct CGPDFDocument *d) { PCG_CALL(); return d ? d->info : NULL; }
PCG_EXPORT struct CGPDFArray *PCG(CGPDFDocumentGetID)(struct CGPDFDocument *d) { PCG_CALL(); return d && d->trailer ? pdf_dict_array(d->trailer, "ID") : NULL; }

#ifdef PCG_USE_CF
/* ---- outline ---- */
static CFMutableDictionaryRef new_dictionary(void) {
    return CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
}
/* the page number or URL an item leads to, NULL when it leads nowhere known */
static CFTypeRef outline_target(struct CGPDFDocument *d, struct CGPDFDictionary *item) {
    struct CGPDFArray *dest = pdf_dict_array(item, "Dest");
    struct CGPDFDictionary *action = pdf_dict_dict(item, "A");
    if (!dest && action) {
        const char *kind = pdf_dict_name(action, "S");
        pdfobj *uri = pdf_dict_get(action, "URI");
        if (kind && !strcmp(kind, "URI") && uri && uri->type == PDF_STRING) {
            CFStringRef s = PCG(CGPDFStringCopyTextString)(&uri->u.str);
            CFTypeRef r = s ? CFURLCreateWithString(NULL, s, NULL) : NULL;
            if (s) CFRelease(s);
            return r;
        }
        if (kind && !strcmp(kind, "GoTo")) dest = pdf_dict_array(action, "D");
    }
    pdfobj *page = dest ? pdf_array_get(dest, 0) : NULL;
    if (!page || page->type != PDF_DICT) return NULL;
    for (size_t i = 0; i < d->npages; i++) {
        if (d->pages[i]->dict != &page->u.dict) continue;
        long n = (long)i + 1;
        return CFNumberCreate(NULL, kCFNumberLongType, &n);
    }
    return NULL;
}
static CFArrayRef outline_children(struct CGPDFDocument *d, struct CGPDFDictionary *parent, int depth, int *budget) {
    struct CGPDFDictionary *item = depth < 64 ? pdf_dict_dict(parent, "First") : NULL;
    if (!item) return NULL;
    CFMutableArrayRef a = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
    for (; item && (*budget)-- > 0; item = pdf_dict_dict(item, "Next")) {
        pdfobj *title = pdf_dict_get(item, "Title");
        CFTypeRef to = outline_target(d, item);
        CFStringRef t = to && title && title->type == PDF_STRING ? PCG(CGPDFStringCopyTextString)(&title->u.str) : NULL;
        if (t) {
            CFMutableDictionaryRef e = new_dictionary();
            CFDictionarySetValue(e, CFSTR("Title"), t);
            CFDictionarySetValue(e, CFSTR("Destination"), to);
            CFArrayRef kids = outline_children(d, item, depth + 1, budget);
            if (kids) { CFDictionarySetValue(e, CFSTR("Children"), kids); CFRelease(kids); }
            CFArrayAppendValue(a, e);
            CFRelease(e);
            CFRelease(t);
        }
        if (to) CFRelease(to);
    }
    if (CFArrayGetCount(a)) return a;
    CFRelease(a);
    return NULL;
}
PCG_EXPORT pcg_cf PCG(CGPDFDocumentGetOutline)(struct CGPDFDocument *d) {
    PCG_CALL();
    if (!d || !d->catalog) return NULL;
    if (d->outline) return d->outline;
    struct CGPDFDictionary *root = pdf_dict_dict(d->catalog, "Outlines");
    int budget = 100000;
    if (!root) return NULL;
    CFArrayRef kids = outline_children(d, root, 0, &budget); /* an empty outline has an empty list */
    if (!kids) kids = CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
    CFMutableDictionaryRef top = new_dictionary();
    CFDictionarySetValue(top, CFSTR("Children"), kids);
    CFRelease(kids);
    d->outline = top;
    return top;
}
#endif

/* ---- pages ---- */
PCG_EXPORT struct CGPDFPage *PCG(CGPDFPageRetain)(struct CGPDFPage *p) { PCG_CALL(); if (p) { pcg_obj_retain(p->doc); pcg_obj_retain(p); } return p; }
PCG_EXPORT void PCG(CGPDFPageRelease)(struct CGPDFPage *p) { PCG_CALL(); if (p) { struct CGPDFDocument *d = p->doc; pcg_obj_release(p); pcg_obj_release(d); } }
PCG_EXPORT unsigned long PCG(CGPDFPageGetTypeID)(void) { PCG_CALL(); pdf_doc_init(); return pcg_obj_typeid(PCG_CLS_PDFPAGE); }
PCG_EXPORT struct CGPDFDocument *PCG(CGPDFPageGetDocument)(struct CGPDFPage *p) { PCG_CALL(); return p ? p->doc : NULL; }
PCG_EXPORT size_t PCG(CGPDFPageGetPageNumber)(struct CGPDFPage *p) { PCG_CALL(); return p ? p->number : 0; }
PCG_EXPORT struct CGPDFDictionary *PCG(CGPDFPageGetDictionary)(struct CGPDFPage *p) { PCG_CALL(); return p ? p->dict : NULL; }

/* an inheritable attribute of a page (MediaBox, CropBox, Rotate, Resources) */
pdfobj *pdf_page_attr(struct CGPDFPage *p, const char *key) {
    struct CGPDFDictionary *d = p->dict;
    for (int i = 0; d && i < 64; i++) {
        pdfobj *o = pdf_dict_get(d, key);
        if (o) return o;
        d = pdf_dict_dict(d, "Parent");
    }
    return NULL;
}
static bool box_of(pdfobj *o, pcg_rect *r) {
    if (!o || o->type != PDF_ARRAY || o->u.arr.n < 4) return false;
    double x0 = pdf_array_num(&o->u.arr, 0, 0), y0 = pdf_array_num(&o->u.arr, 1, 0), x1 = pdf_array_num(&o->u.arr, 2, 0), y1 = pdf_array_num(&o->u.arr, 3, 0);
    *r = (pcg_rect){{fmin(x0, x1), fmin(y0, y1)}, {fabs(x1 - x0), fabs(y1 - y0)}};
    return true;
}
/* the nearest usable array of the page or its parents */
static bool inherited_box(struct CGPDFPage *p, const char *key, pcg_rect *r) {
    struct CGPDFDictionary *d = p->dict;
    for (int i = 0; d && i < 64; i++) {
        if (box_of(pdf_dict_get(d, key), r)) return true;
        d = pdf_dict_dict(d, "Parent");
    }
    return false;
}
/* box: 0 media, 1 crop, 2 bleed, 3 trim, 4 art.  The rectangles are reported as written: macOS does not intersect
 * them with the media box */
static pcg_rect page_box(struct CGPDFPage *p, int box) {
    if (!p || box < 0 || box > 4) return PCG(CGRectNull);
    pcg_rect media = {{0, 0}, {612, 792}}, crop, r;
    inherited_box(p, "MediaBox", &media);
    if (box == 0) return media;
    if (!inherited_box(p, "CropBox", &crop)) crop = media;
    if (box == 1) return crop;
    static const char *const names[] = {"BleedBox", "TrimBox", "ArtBox"};
    return box_of(pdf_dict_get(p->dict, names[box - 2]), &r) ? r : crop;
}
PCG_EXPORT pcg_rect PCG(CGPDFPageGetBoxRect)(struct CGPDFPage *p, int box) { PCG_CALL(); return page_box(p, box); }
static int rotation(struct CGPDFPage *p) {
    double v = 0;
    if (p) pdf_number(pdf_page_attr(p, "Rotate"), &v);
    return (int)v; /* as written, not reduced */
}
PCG_EXPORT int PCG(CGPDFPageGetRotationAngle)(struct CGPDFPage *p) { PCG_CALL(); return rotation(p); }
/* the box is turned clockwise by the page's and the given angle, scaled down (never up) to fit, and centred */
PCG_EXPORT pcg_affine PCG(CGPDFPageGetDrawingTransform)(struct CGPDFPage *p, int box, pcg_rect rect, int rotate, bool preserve) {
    PCG_CALL();
    if (!p) return PCG(CGAffineTransformIdentity);
    pcg_rect b = PCG(CGRectIntersection)(page_box(p, box), page_box(p, 0));
    rect = PCG(CGRectStandardize)(rect);
    int angle = ((rotation(p) % 360 + rotate % 360) % 360 + 360) % 360;
    if (angle % 90) angle = 0;
    double c = angle == 0 ? 1 : angle == 180 ? -1 : 0, s = angle == 90 ? -1 : angle == 270 ? 1 : 0;
    if (PCG(CGRectIsNull)(b) || !(b.size.width > 0) || !(b.size.height > 0))
        return (pcg_affine){c + 0.0, s + 0.0, -s + 0.0, c + 0.0, (pcg_float)NAN, (pcg_float)NAN}; /* measured */
    double w = angle == 90 || angle == 270 ? b.size.height : b.size.width, h = angle == 90 || angle == 270 ? b.size.width : b.size.height;
    double sx = rect.size.width / w, sy = rect.size.height / h;
    if (preserve) sx = sy = fmin(sx, sy);
    sx = fmin(sx, 1); sy = fmin(sy, 1);
    pcg_affine t = {c * sx + 0.0, s * sy + 0.0, -s * sx + 0.0, c * sy + 0.0, 0, 0}; /* + 0.0: no negative zeros */
    double mx = b.origin.x + b.size.width / 2, my = b.origin.y + b.size.height / 2;
    t.tx = rect.origin.x + rect.size.width / 2 - (t.a * mx + t.c * my);
    t.ty = rect.origin.y + rect.size.height / 2 - (t.b * mx + t.d * my);
    return t;
}
/* the deprecated per-document forms */
PCG_EXPORT pcg_rect PCG(CGPDFDocumentGetMediaBox)(struct CGPDFDocument *d, int page) { PCG_CALL(); return page_box(page_at(d, (size_t)page), 0); }
PCG_EXPORT pcg_rect PCG(CGPDFDocumentGetCropBox)(struct CGPDFDocument *d, int page) { PCG_CALL(); return page_box(page_at(d, (size_t)page), 1); }
PCG_EXPORT pcg_rect PCG(CGPDFDocumentGetBleedBox)(struct CGPDFDocument *d, int page) { PCG_CALL(); return page_box(page_at(d, (size_t)page), 2); }
PCG_EXPORT pcg_rect PCG(CGPDFDocumentGetTrimBox)(struct CGPDFDocument *d, int page) { PCG_CALL(); return page_box(page_at(d, (size_t)page), 3); }
PCG_EXPORT pcg_rect PCG(CGPDFDocumentGetArtBox)(struct CGPDFDocument *d, int page) { PCG_CALL(); return page_box(page_at(d, (size_t)page), 4); }
PCG_EXPORT int PCG(CGPDFDocumentGetRotationAngle)(struct CGPDFDocument *d, int page) { PCG_CALL(); return rotation(page_at(d, (size_t)page)); }

/* ---- objects ---- */
/* macOS keeps entries whose value is null or a dangling reference: they are counted and read as the null object */
static pdfobj null_object = {PDF_NULL, {0}}, dangling_object = {PDF_NULL, {0}};
static bool get_value(pdfobj *o, int type, void *out) {
    if (!o || o == &dangling_object) return false;
    if (type == PDF_REAL && o->type == PDF_INT) { if (out) *(pcg_float *)out = (pcg_float)o->u.i; return true; }
    if (o->type != type) return false;
    if (!out) return true;
    switch (type) {
    case PDF_BOOL: *(unsigned char *)out = o->u.b; break;
    case PDF_INT: *(long *)out = o->u.i; break;
    case PDF_REAL: *(pcg_float *)out = o->u.r; break;
    case PDF_NAME: *(const char **)out = o->u.name; break;
    case PDF_STRING: *(struct CGPDFString **)out = &o->u.str; break;
    case PDF_ARRAY: *(struct CGPDFArray **)out = &o->u.arr; break;
    case PDF_DICT: *(struct CGPDFDictionary **)out = &o->u.dict; break;
    case PDF_STREAM: *(struct CGPDFStream **)out = &o->u.stm; break;
    }
    return true;
}
PCG_EXPORT int PCG(CGPDFObjectGetType)(pdfobj *o) { PCG_CALL(); return o ? o->type : PDF_NULL; }
PCG_EXPORT bool PCG(CGPDFObjectGetValue)(pdfobj *o, int type, void *value) { PCG_CALL(); return get_value(o, type, value); }

PCG_EXPORT size_t PCG(CGPDFArrayGetCount)(struct CGPDFArray *a) { PCG_CALL(); return a ? a->n : 0; }
PCG_EXPORT bool PCG(CGPDFArrayGetObject)(struct CGPDFArray *a, size_t i, pdfobj **value) {
    PCG_CALL();
    pdfobj *o = pdf_array_get(a, i);
    if (o && value) *value = o;
    return o != NULL;
}
PCG_EXPORT bool PCG(CGPDFArrayGetNull)(struct CGPDFArray *a, size_t i) { PCG_CALL(); pdfobj *o = pdf_array_get(a, i); return o && o->type == PDF_NULL; }
#define ARR(name, type, T) PCG_EXPORT bool PCG(name)(struct CGPDFArray *a, size_t i, T *value) { PCG_CALL(); return get_value(pdf_array_get(a, i), type, value); }
ARR(CGPDFArrayGetBoolean, PDF_BOOL, unsigned char)
ARR(CGPDFArrayGetInteger, PDF_INT, long)
ARR(CGPDFArrayGetNumber, PDF_REAL, pcg_float)
ARR(CGPDFArrayGetName, PDF_NAME, const char *)
ARR(CGPDFArrayGetString, PDF_STRING, struct CGPDFString *)
ARR(CGPDFArrayGetArray, PDF_ARRAY, struct CGPDFArray *)
ARR(CGPDFArrayGetDictionary, PDF_DICT, struct CGPDFDictionary *)
ARR(CGPDFArrayGetStream, PDF_STREAM, struct CGPDFStream *)

static pdfobj *entry(struct CGPDFDictionary *d, const char *k) {
    for (size_t i = 0; d && k && i < d->n; i++)
        if (!strcmp(d->key[i], k)) { pdfobj *o = pdf_resolve(d->doc, d->v[i]); return o ? o : &dangling_object; }
    return NULL;
}
PCG_EXPORT size_t PCG(CGPDFDictionaryGetCount)(struct CGPDFDictionary *d) { PCG_CALL(); return d ? d->n : 0; }
PCG_EXPORT bool PCG(CGPDFDictionaryGetObject)(struct CGPDFDictionary *d, const char *key, pdfobj **value) {
    PCG_CALL();
    pdfobj *o = entry(d, key);
    if (o && value) *value = o;
    return o != NULL;
}
#define DICT(name, type, T) PCG_EXPORT bool PCG(name)(struct CGPDFDictionary *d, const char *key, T *value) { PCG_CALL(); return get_value(entry(d, key), type, value); }
DICT(CGPDFDictionaryGetBoolean, PDF_BOOL, unsigned char)
DICT(CGPDFDictionaryGetInteger, PDF_INT, long)
DICT(CGPDFDictionaryGetNumber, PDF_REAL, pcg_float)
DICT(CGPDFDictionaryGetName, PDF_NAME, const char *)
DICT(CGPDFDictionaryGetString, PDF_STRING, struct CGPDFString *)
DICT(CGPDFDictionaryGetArray, PDF_ARRAY, struct CGPDFArray *)
DICT(CGPDFDictionaryGetDictionary, PDF_DICT, struct CGPDFDictionary *)
DICT(CGPDFDictionaryGetStream, PDF_STREAM, struct CGPDFStream *)
PCG_EXPORT void PCG(CGPDFDictionaryApplyFunction)(struct CGPDFDictionary *d, void (*fn)(const char *key, pdfobj *value, void *info), void *info) {
    PCG_CALL();
    for (size_t i = 0; d && fn && i < d->n; i++) {
        pdfobj *o = pdf_resolve(d->doc, d->v[i]);
        fn(d->key[i], o ? o : &dangling_object, info);
    }
}
/* a block's fourth word is its function: called without needing a blocks compiler */
struct dblock { void *isa; int flags, reserved; bool (*invoke)(void *block, const char *key, pdfobj *value, void *info); };
PCG_EXPORT void PCG(CGPDFDictionaryApplyBlock)(struct CGPDFDictionary *d, const void *block, void *info) {
    PCG_CALL();
    struct dblock *b = (struct dblock *)block;
    for (size_t i = 0; d && b && i < d->n; i++) {
        pdfobj *o = pdf_resolve(d->doc, d->v[i]);
        if (!b->invoke(b, d->key[i], o ? o : &dangling_object, info)) break;
    }
}
struct ablock { void *isa; int flags, reserved; bool (*invoke)(void *block, size_t index, pdfobj *value, void *info); };
PCG_EXPORT void PCG(CGPDFArrayApplyBlock)(struct CGPDFArray *a, const void *block, void *info) {
    PCG_CALL();
    struct ablock *b = (struct ablock *)block;
    for (size_t i = 0; a && b && i < a->n; i++) {
        pdfobj *o = pdf_array_get(a, i);
        if (o && !b->invoke(b, i, o, info)) break;
    }
}

PCG_EXPORT size_t PCG(CGPDFStringGetLength)(struct CGPDFString *s) { PCG_CALL(); return s ? s->len : 0; }
PCG_EXPORT const unsigned char *PCG(CGPDFStringGetBytePtr)(struct CGPDFString *s) { PCG_CALL(); return s ? s->bytes : NULL; }
#ifdef PCG_USE_CF
/* PDFDocEncoding (PDF 32000-1, D.2): where it differs from Latin-1 */
static UniChar docchar(unsigned c) {
    static const UniChar low[8] = {0x02d8, 0x02c7, 0x02c6, 0x02d9, 0x02dd, 0x02db, 0x02da, 0x02dc};
    static const UniChar high[33] = {0x2022, 0x2020, 0x2021, 0x2026, 0x2014, 0x2013, 0x0192, 0x2044, 0x2039, 0x203a, 0x2212, 0x2030, 0x201e, 0x201c, 0x201d, 0x2018,
        0x2019, 0x201a, 0x2122, 0xfb01, 0xfb02, 0x0141, 0x0152, 0x0160, 0x0178, 0x017d, 0x0131, 0x0142, 0x0153, 0x0161, 0x017e, 0xfffd, 0x20ac};
    if (c >= 0x18 && c <= 0x1f) return low[c - 0x18];
    if (c >= 0x80 && c <= 0xa0) return high[c - 0x80];
    return (UniChar)c;
}
PCG_EXPORT pcg_cf PCG(CGPDFStringCopyTextString)(struct CGPDFString *s) {
    PCG_CALL();
    if (!s) return NULL;
    if (s->len >= 2 && s->bytes[0] == 0xfe && s->bytes[1] == 0xff)
        return CFStringCreateWithBytes(NULL, s->bytes + 2, (CFIndex)(s->len - 2), kCFStringEncodingUTF16BE, false);
    if (s->len >= 3 && !memcmp(s->bytes, "\xef\xbb\xbf", 3))
        return CFStringCreateWithBytes(NULL, s->bytes + 3, (CFIndex)(s->len - 3), kCFStringEncodingUTF8, false);
    UniChar *u = malloc((s->len ? s->len : 1) * sizeof *u);
    if (!u) return NULL;
    for (size_t i = 0; i < s->len; i++) u[i] = docchar(s->bytes[i]);
    CFStringRef r = CFStringCreateWithCharacters(NULL, u, (CFIndex)s->len);
    free(u);
    return r;
}
/* "D:YYYYMMDDHHmmSSOHH'mm'", everything after the year optional */
PCG_EXPORT pcg_cf PCG(CGPDFStringCopyDate)(struct CGPDFString *s) {
    PCG_CALL();
    if (!s) return NULL;
    char t[40];
    size_t n = s->len < sizeof t - 1 ? s->len : sizeof t - 1;
    memcpy(t, s->bytes, n); t[n] = 0;
    const char *p = t[0] == 'D' && t[1] == ':' ? t + 2 : t;
    int v[6] = {0, 1, 1, 0, 0, 0};
    for (int i = 0; i < 6; i++) {
        int w = i ? 2 : 4, x = 0, k = 0;
        while (k < w && p[k] >= '0' && p[k] <= '9') x = x * 10 + p[k++] - '0';
        if (k < w) { if (i == 0) return NULL; break; }
        v[i] = x; p += w;
    }
    int off = 0;
    if (*p == '+' || *p == '-') {
        int h = 0, m = 0;
        sscanf(p + 1, "%2d'%2d", &h, &m);
        off = (*p == '-' ? -1 : 1) * (h * 3600 + m * 60);
    }
    if (v[1] < 1 || v[1] > 12 || v[2] < 1 || v[2] > 31) return NULL;
    long y = v[0] - (v[1] <= 2), era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400;
    long doy = (153 * (v[1] + (v[1] > 2 ? -3 : 9)) + 2) / 5 + v[2] - 1, days = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
    return CFDateCreate(NULL, (double)days * 86400 + v[3] * 3600 + v[4] * 60 + v[5] - off - 978307200.0);
}
#else
PCG_EXPORT pcg_cf PCG(CGPDFStringCopyTextString)(struct CGPDFString *s) { PCG_CALL(); (void)s; return NULL; }
PCG_EXPORT pcg_cf PCG(CGPDFStringCopyDate)(struct CGPDFString *s) { PCG_CALL(); (void)s; return NULL; }
#endif

PCG_EXPORT struct CGPDFDictionary *PCG(CGPDFStreamGetDictionary)(struct CGPDFStream *s) { PCG_CALL(); return s ? &s->dict : NULL; }
#ifdef PCG_USE_CF
PCG_EXPORT pcg_cf PCG(CGPDFStreamCopyData)(struct CGPDFStream *s, int *format) {
    PCG_CALL();
    size_t len;
    uint8_t *d = s ? pdf_stream_data(s, &len, format) : NULL;
    if (!d) return NULL;
    CFDataRef r = CFDataCreate(NULL, d, (CFIndex)len);
    free(d);
    return r;
}
#else
PCG_EXPORT pcg_cf PCG(CGPDFStreamCopyData)(struct CGPDFStream *s, int *format) { PCG_CALL(); (void)s; (void)format; return NULL; }
#endif
