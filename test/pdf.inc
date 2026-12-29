/* PDF documents: the files are written here, byte by byte, and read back through the CGPDF calls.  Included by
 * slice_test.c.  BSD-2-Clause. */
#include <zlib.h>

double th_datetime(const void *d);
long th_count(const void *a);
typedef struct { unsigned char b[1 << 16]; size_t n; long off[64]; int max; } PB;
static void pb_add(PB *p, const void *d, size_t n) { if (p->n + n < sizeof p->b) { memcpy(p->b + p->n, d, n); p->n += n; } }
static void pb_str(PB *p, const char *s) { pb_add(p, s, strlen(s)); }
static void pb_obj(PB *p, int num, const char *body) {
    char h[64]; p->off[num] = (long)p->n; if (num > p->max) p->max = num;
    snprintf(h, sizeof h, "%d 0 obj\n", num); pb_str(p, h); pb_str(p, body); pb_str(p, "\nendobj\n");
}
static void pb_stream(PB *p, int num, const char *dict, const void *data, size_t n) {
    char h[512]; p->off[num] = (long)p->n; if (num > p->max) p->max = num;
    snprintf(h, sizeof h, "%d 0 obj\n<< %s /Length %zu >>\nstream\n", num, dict, n); pb_str(p, h); pb_add(p, data, n); pb_str(p, "\nendstream\nendobj\n");
}
static void pb_start(PB *p, const char *version) { p->n = 0; p->max = 0; memset(p->off, 0, sizeof p->off); pb_str(p, "%PDF-"); pb_str(p, version); pb_str(p, "\n%\xe2\xe3\xcf\xd3\n"); }
static void pb_end(PB *p, const char *extra) {
    long at = (long)p->n; char h[256];
    snprintf(h, sizeof h, "xref\n0 %d\n0000000000 65535 f \n", p->max + 1); pb_str(p, h);
    for (int i = 1; i <= p->max; i++) { snprintf(h, sizeof h, "%010ld 00000 %c \n", p->off[i], p->off[i] ? 'n' : 'f'); pb_str(p, h); }
    snprintf(h, sizeof h, "trailer\n<< /Size %d /Root 1 0 R %s >>\nstartxref\n%ld\n%%%%EOF\n", p->max + 1, extra, at); pb_str(p, h);
}
static CGPDFDocumentRef pb_open(const PB *p) {
    unsigned char *copy = malloc(p->n ? p->n : 1); memcpy(copy, p->b, p->n); /* kept until the program ends */
    CGDataProviderRef dp = CGDataProviderCreateWithData(NULL, copy, p->n, NULL);
    CGPDFDocumentRef d = CGPDFDocumentCreateWithProvider(dp);
    CGDataProviderRelease(dp);
    return d;
}
static void px4(const char *tag, CGRect r) { printf("%s %g %g %g %g\n", tag, r.origin.x, r.origin.y, r.size.width, r.size.height); }
static void px6(const char *tag, CGAffineTransform t) { printf("%s %.10g %.10g %.10g %.10g %.10g %.10g\n", tag, t.a, t.b, t.c, t.d, t.tx, t.ty); }

/* ---- structure, pages, boxes ---- */
static void pdf_pages_file(PB *p) {
    pb_start(p, "1.6");
    pb_obj(p, 1, "<< /Type /Catalog /Pages 2 0 R >>");
    pb_obj(p, 2, "<< /Type /Pages /Kids [3 0 R 4 0 R 5 0 R] /Count 8 /MediaBox [0 0 200 300] /Rotate 90 >>");
    pb_obj(p, 3, "<< /Type /Page /Parent 2 0 R >>");
    pb_obj(p, 4, "<< /Type /Page /Parent 2 0 R /MediaBox [300 400 10 20] /CropBox [50 50 500 350] /BleedBox [0 0 1000 1000] /TrimBox [60 60 100 100] /Rotate -90 >>");
    pb_obj(p, 5, "<< /Type /Pages /Parent 2 0 R /Kids [6 0 R 7 0 R 8 0 R 9 0 R 10 0 R 11 0 R] /Count 6 /CropBox [10 10 100 100] >>");
    pb_obj(p, 6, "<< /Type /Page /Parent 5 0 R /Rotate 450 >>");
    pb_obj(p, 7, "<< /Type /Page /Parent 5 0 R /Rotate 45 /MediaBox [0 0 0 0] >>");
    pb_obj(p, 8, "<< /Type /Page /Parent 5 0 R /Rotate 0 /ArtBox [20 30 40 50] /CropBox [500 500 600 600] >>");
    pb_obj(p, 9, "<< /Type /Page /Parent 5 0 R /Rotate 180 /MediaBox [-20.5 -10 120.25 90] /CropBox [-100 -100 1000 1000] >>");
    pb_obj(p, 10, "<< /Type /Page /Parent 5 0 R /Rotate 270 /MediaBox [0 0 100] >>");
    pb_obj(p, 11, "<< /Type /Page /Parent 5 0 R /Rotate 720 >>");
    pb_end(p, "");
}
static void pdfdoc(void) {
    static PB p;
    pdf_pages_file(&p);
    CGPDFDocumentRef d = pb_open(&p);
    pb("pdf.open", d != NULL);
    if (!d) return;
    int major = 0, minor = 0;
    CGPDFDocumentGetVersion(d, &major, &minor);
    printf("pdf.version %d.%d\n", major, minor);
    pb("pdf.encrypted", CGPDFDocumentIsEncrypted(d));
    pb("pdf.unlocked", CGPDFDocumentIsUnlocked(d));
    pb("pdf.printing", CGPDFDocumentAllowsPrinting(d));
    pb("pdf.copying", CGPDFDocumentAllowsCopying(d));
    size_t n = CGPDFDocumentGetNumberOfPages(d);
    printf("pdf.pages %zu\n", n);
    pb("pdf.page0", CGPDFDocumentGetPage(d, 0) == NULL);
    pb("pdf.pageover", CGPDFDocumentGetPage(d, n + 1) == NULL);
    for (size_t i = 1; i <= n; i++) {
        CGPDFPageRef pg = CGPDFDocumentGetPage(d, i);
        char t[64];
        snprintf(t, sizeof t, "pdf.p%zu.same", i); pb(t, pg == CGPDFDocumentGetPage(d, i) && CGPDFPageGetDocument(pg) == d);
        printf("pdf.p%zu.number %zu\n", i, CGPDFPageGetPageNumber(pg));
        printf("pdf.p%zu.rotate %d\n", i, CGPDFPageGetRotationAngle(pg));
        for (int b = 0; b < 5; b++) { snprintf(t, sizeof t, "pdf.p%zu.box%d", i, b); px4(t, CGPDFPageGetBoxRect(pg, (CGPDFBox)b)); }
        static const CGRect dst[] = {{{0, 0}, {100, 100}}, {{10, 20}, {50, 400}}, {{0, 0}, {1000, 1000}}, {{5, 5}, {30, 17}}, {{100, 100}, {-60, -40}}, {{0, 0}, {0, 10}}};
        static const int rot[] = {0, 90, 180, 270, -90, 45, 360};
        for (int r = 0; r < 6; r++) for (int a = 0; a < 7; a++) for (int keep = 0; keep < 2; keep++) {
            snprintf(t, sizeof t, "pdf.p%zu.t.r%d.a%d.k%d", i, r, a, keep);
            px6(t, CGPDFPageGetDrawingTransform(pg, kCGPDFCropBox, dst[r], rot[a], keep));
        }
    }
    CGPDFDocumentRelease(d);
    /* damaged files */
    pdf_pages_file(&p);
    { PB q = p; char *x = (char *)memmem(q.b, q.n, "startxref\n", 10); if (x) x[10] = '9';
      CGPDFDocumentRef e = pb_open(&q); printf("pdf.badxref %d %zu\n", e != NULL, CGPDFDocumentGetNumberOfPages(e)); CGPDFDocumentRelease(e); }
    { PB q = p; char *x = (char *)memmem(q.b, q.n, "xref\n", 5); if (x) q.n = (size_t)(x - (char *)q.b);
      CGPDFDocumentRef e = pb_open(&q); printf("pdf.noxref %d %zu\n", e != NULL, CGPDFDocumentGetNumberOfPages(e)); CGPDFDocumentRelease(e); }
    { PB q = p; memmove(q.b + 7, q.b, q.n); memcpy(q.b, "junk!!\n", 7); q.n += 7;
      CGPDFDocumentRef e = pb_open(&q); printf("pdf.junkfirst %d %zu\n", e != NULL, CGPDFDocumentGetNumberOfPages(e)); CGPDFDocumentRelease(e); }
    { PB q = p; memcpy(q.b, "%XYZ-", 5); CGPDFDocumentRef e = pb_open(&q); printf("pdf.noheader %d %zu\n", e != NULL, CGPDFDocumentGetNumberOfPages(e)); CGPDFDocumentRelease(e); }
    { static const char *const junk[] = {"", "%PDF-1.4\n", "hello", "%PDF-1.4\n1 0 obj\n<< /Type /Catalog >>\nendobj\ntrailer << /Root 1 0 R >>\n"};
      for (int i = 0; i < 4; i++) { PB q; q.n = strlen(junk[i]); memcpy(q.b, junk[i], q.n); CGPDFDocumentRef e = pb_open(&q); printf("pdf.junk%d %d\n", i, e != NULL); CGPDFDocumentRelease(e); } }
}

/* ---- objects ---- */
static void objline(const char *tag, CGPDFObjectRef o) {
    CGPDFObjectType ty = CGPDFObjectGetType(o);
    CGPDFBoolean bv = 7; CGPDFInteger iv = 7; CGPDFReal rv = 7; const char *nv = "-"; CGPDFStringRef sv = NULL;
    CGPDFArrayRef av = NULL; CGPDFDictionaryRef dv = NULL; CGPDFStreamRef mv = NULL;
    printf("%s type=%d", tag, (int)ty);
    if (CGPDFObjectGetValue(o, kCGPDFObjectTypeBoolean, &bv)) printf(" bool=%d", bv);
    if (CGPDFObjectGetValue(o, kCGPDFObjectTypeInteger, &iv)) printf(" int=%ld", iv);
    if (CGPDFObjectGetValue(o, kCGPDFObjectTypeReal, &rv)) printf(" real=%.10g", rv);
    if (CGPDFObjectGetValue(o, kCGPDFObjectTypeName, &nv)) printf(" name=%s", nv);
    if (CGPDFObjectGetValue(o, kCGPDFObjectTypeString, &sv)) { printf(" str=%zu:", CGPDFStringGetLength(sv)); for (size_t i = 0; i < CGPDFStringGetLength(sv); i++) printf("%02x", CGPDFStringGetBytePtr(sv)[i]); }
    if (CGPDFObjectGetValue(o, kCGPDFObjectTypeArray, &av)) printf(" arr=%zu", CGPDFArrayGetCount(av));
    if (CGPDFObjectGetValue(o, kCGPDFObjectTypeDictionary, &dv)) printf(" dict=%zu", CGPDFDictionaryGetCount(dv));
    if (CGPDFObjectGetValue(o, kCGPDFObjectTypeStream, &mv)) printf(" stream=%zu", CGPDFDictionaryGetCount(CGPDFStreamGetDictionary(mv)));
    printf(" null=%d\n", CGPDFObjectGetValue(o, kCGPDFObjectTypeNull, NULL));
}
struct keys { char *k[64]; int n; };
static void key_cb(const char *k, CGPDFObjectRef v, void *info) { struct keys *s = info; (void)v; if (s->n < 64) s->k[s->n++] = strdup(k); }
static int key_cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static void cfline(const char *tag, const void *s) { char b[512]; if (!th_have_cf()) return; printf("%s %s\n", tag, s ? th_cstr(s, b, sizeof b) : "NULL"); }
static void pdfobjects(void) {
    static PB p;
    pb_start(&p, "1.7");
    pb_obj(&p, 1, "<< /Type /Catalog /Pages 2 0 R /T 4 0 R >>");
    pb_obj(&p, 2, "<< /Type /Pages /Kids [3 0 R] /Count 1 >>");
    pb_obj(&p, 3, "<< /Type /Page /Parent 2 0 R >>");
    pb_obj(&p, 4, "<< /b true /f false /i 42 /neg -17 /r 3.25 /r2 -.5 /r3 4. /big 123456789012 /n /Hello#20World /e / /s (a\\(b\\)c\\n\\101\\7x (nest) \\\r\nz) /h <48656C6C6F7> /a [1 2.5 /x (y) [3] << /k 1 >> null 5 0 R 6 0 R 99 0 R] /d << /k /v /nil null >> /nil null /ref 5 0 R /dangling 99 0 R /st 6 0 R /dup 1 /dup 2 >>");
    pb_obj(&p, 5, "17");
    pb_stream(&p, 6, "/My 1", "stream data\n", 12);
    pb_obj(&p, 16, "<< /Title (Plain title) /Author <FEFF0041006E0063006100> /CreationDate (D:20260101123045+02'00') /ModDate (D:2026) /Bad (hello) /Doc (\\200\\223\\240\\351) >>");
    pb_end(&p, "/Info 16 0 R /ID [(abc) <646566>]");
    CGPDFDocumentRef d = pb_open(&p);
    pb("obj.open", d != NULL);
    if (!d) return;
    CGPDFDictionaryRef cat = CGPDFDocumentGetCatalog(d), t = NULL;
    if (!CGPDFDictionaryGetDictionary(cat, "T", &t)) { pb("obj.T", 0); return; }
    printf("obj.count %zu\n", CGPDFDictionaryGetCount(t));
    struct keys ks = {{0}, 0};
    CGPDFDictionaryApplyFunction(t, key_cb, &ks);
    qsort(ks.k, (size_t)ks.n, sizeof *ks.k, key_cmp);
    printf("obj.keys");
    for (int i = 0; i < ks.n; i++) printf(" %s", ks.k[i]);
    printf("\n");
    static const char *const names[] = {"b", "f", "i", "neg", "r", "r2", "r3", "big", "n", "e", "s", "h", "a", "d", "nil", "ref", "dangling", "st", "dup", "absent"};
    for (int i = 0; i < 20; i++) {
        char tag[64];
        CGPDFObjectRef o = NULL;
        bool got = CGPDFDictionaryGetObject(t, names[i], &o);
        snprintf(tag, sizeof tag, "obj.%s.got", names[i]); pb(tag, got);
        if (got) { snprintf(tag, sizeof tag, "obj.%s", names[i]); objline(tag, o); }
        CGPDFInteger iv = 7; CGPDFReal rv = 7;
        bool gi = CGPDFDictionaryGetInteger(t, names[i], &iv), gr = CGPDFDictionaryGetNumber(t, names[i], &rv);
        printf("obj.%s.num %d %ld %d %.10g\n", names[i], gi, iv, gr, rv);
    }
    CGPDFArrayRef a = NULL;
    if (CGPDFDictionaryGetArray(t, "a", &a)) for (size_t i = 0; i <= CGPDFArrayGetCount(a); i++) {
        char tag[64];
        CGPDFObjectRef o = NULL;
        bool got = CGPDFArrayGetObject(a, i, &o);
        CGPDFInteger iv = 7; CGPDFReal rv = 7;
        bool gi = CGPDFArrayGetInteger(a, i, &iv), gr = CGPDFArrayGetNumber(a, i, &rv);
        printf("obj.a%zu.got %d %d %d %ld %d %.10g\n", i, got, CGPDFArrayGetNull(a, i), gi, iv, gr, rv);
        if (got) { snprintf(tag, sizeof tag, "obj.a%zu", i); objline(tag, o); }
    }
    CGPDFArrayRef ss = NULL;
    CGPDFDocumentRef d2 = d;
    CGPDFDictionaryRef info = CGPDFDocumentGetInfo(d2);
    pb("info.got", info != NULL);
    static const char *const ik[] = {"Title", "Author", "CreationDate", "ModDate", "Bad", "Doc"};
    for (int i = 0; i < 6; i++) {
        CGPDFStringRef s = NULL;
        char tag[64];
        if (!CGPDFDictionaryGetString(info, ik[i], &s)) continue;
        CFStringRef cs = CGPDFStringCopyTextString(s);
        snprintf(tag, sizeof tag, "info.%s.text", ik[i]); cfline(tag, cs);
        CFDateRef date = CGPDFStringCopyDate(s);
        if (date) printf("info.%s.date %.3f\n", ik[i], th_datetime(date)); else printf("info.%s.date NULL\n", ik[i]);
    }
    ss = CGPDFDocumentGetID(d);
    printf("obj.id %zu\n", ss ? CGPDFArrayGetCount(ss) : 0);
    CGPDFDocumentRelease(d);
}
static void pdfstreams(void) {
    static PB p;
    pb_start(&p, "1.7");
    pb_obj(&p, 1, "<< /Type /Catalog /Pages 2 0 R /S [7 0 R 8 0 R 9 0 R 10 0 R 11 0 R 12 0 R 13 0 R 14 0 R 15 0 R 16 0 R] >>");
    pb_obj(&p, 2, "<< /Type /Pages /Kids [3 0 R] /Count 1 >>");
    pb_obj(&p, 3, "<< /Type /Page /Parent 2 0 R >>");
    { unsigned char z[256]; uLongf zn = sizeof z; const char *t = "compressed compressed compressed"; compress(z, &zn, (const Bytef *)t, (uLong)strlen(t));
      pb_stream(&p, 7, "/Filter /FlateDecode", z, zn); }
    pb_stream(&p, 8, "/Filter /ASCIIHexDecode", "414243 4>", 9);
    pb_stream(&p, 9, "/Filter /ASCII85Decode", "9jqo^BlbD-BleB1DJ+*+F(f,q~>", 27);
    pb_stream(&p, 10, "/Filter /RunLengthDecode", "\002ABC\376D\200", 7);
    pb_stream(&p, 11, "/Filter [/ASCIIHexDecode /RunLengthDecode]", "02 414243 FE 44 80>", 19);
    { unsigned char raw[] = {2, 1, 2, 3, 4, 2, 1, 1, 1, 1}, z[64]; uLongf zn = sizeof z; compress(z, &zn, raw, sizeof raw);
      pb_stream(&p, 12, "/Filter /FlateDecode /DecodeParms << /Predictor 12 /Columns 4 >>", z, zn); }
    pb_stream(&p, 13, "/Filter /LZWDecode", "\x80\x0b\x60\x50\x22\x0c\x0c\x85\x01", 9);
    pb_stream(&p, 14, "/Filter /DCTDecode", "\xff\xd8\xff\xd9", 4);
    pb_stream(&p, 15, "/Filter /FlateDecode", "not zlib", 8);
    { p.off[16] = (long)p.n; p.max = 16; pb_str(&p, "16 0 obj\n<< /Length 999999 >>\nstream\r\nwrong length\r\nendstream\nendobj\n"); }
    pb_end(&p, "");
    CGPDFDocumentRef d = pb_open(&p);
    pb("str.open", d != NULL);
    if (!d || !th_have_cf()) return;
    CGPDFArrayRef a = NULL;
    CGPDFDictionaryGetArray(CGPDFDocumentGetCatalog(d), "S", &a);
    for (size_t i = 0; i < CGPDFArrayGetCount(a); i++) {
        CGPDFStreamRef s = NULL;
        if (!CGPDFArrayGetStream(a, i, &s)) { printf("str.%zu NOSTREAM\n", i); continue; }
        CGPDFDataFormat f = (CGPDFDataFormat)9;
        CFDataRef data = CGPDFStreamCopyData(s, &f);
        printf("str.%zu %d ", i, (int)f);
        if (!data) { printf("NULL\n"); continue; }
        size_t n = (size_t)th_datalen(data);
        printf("%zu:", n);
        for (size_t k = 0; k < n && k < 64; k++) printf("%02x", th_databytes(data)[k]);
        printf("\n");
    }
    CGPDFDocumentRelease(d);
}
/* object streams and a cross reference stream, without filters */
static void pdfxrefstm(void) {
    static PB p;
    pb_start(&p, "1.5");
    const char *o1 = "<< /Type /Catalog /Pages 2 0 R >>", *o2 = "<< /Type /Pages /Kids [3 0 R] /Count 1 /MediaBox [0 0 40 50] >>", *o3 = "<< /Type /Page /Parent 2 0 R >>";
    char head[64], body[512];
    snprintf(head, sizeof head, "1 0 2 %zu 3 %zu ", strlen(o1) + 1, strlen(o1) + strlen(o2) + 2);
    snprintf(body, sizeof body, "%s%s %s %s", head, o1, o2, o3);
    char dict[128];
    snprintf(dict, sizeof dict, "/Type /ObjStm /N 3 /First %zu", strlen(head));
    pb_stream(&p, 4, dict, body, strlen(body));
    long at = (long)p.n;
    unsigned char x[6 * 4] = {0, 0, 0, 0,  2, 0, 4, 0,  2, 0, 4, 1,  2, 0, 4, 2,  1, 0, 0, 0,  1, 0, 0, 0};
    x[17] = (unsigned char)(p.off[4] >> 8); x[18] = (unsigned char)p.off[4];
    x[21] = (unsigned char)(at >> 8); x[22] = (unsigned char)at;
    pb_stream(&p, 5, "/Type /XRef /Size 6 /W [1 2 1] /Root 1 0 R", x, sizeof x);
    char tail[64];
    snprintf(tail, sizeof tail, "startxref\n%ld\n%%%%EOF\n", at);
    pb_str(&p, tail);
    CGPDFDocumentRef d = pb_open(&p);
    pb("xstm.open", d != NULL);
    printf("xstm.pages %zu\n", CGPDFDocumentGetNumberOfPages(d));
    if (d && CGPDFDocumentGetNumberOfPages(d)) px4("xstm.box", CGPDFPageGetBoxRect(CGPDFDocumentGetPage(d, 1), kCGPDFMediaBox));
    CGPDFDocumentRelease(d);
}

/* ---- content streams and the scanner ---- */
static void op_line(CGPDFScannerRef s, const char *op, void *info) {
    int *count = info;
    printf("scan.%03d %s", (*count)++, op);
    CGPDFObjectRef o;
    int k = 0;
    while (k < 12 && CGPDFScannerPopObject(s, &o)) {
        CGPDFObjectType t = CGPDFObjectGetType(o);
        CGPDFReal r; const char *n; CGPDFStreamRef st; CGPDFStringRef str; CGPDFBoolean b;
        if (CGPDFObjectGetValue(o, kCGPDFObjectTypeReal, &r)) printf(" %d:%g", (int)t, r);
        else if (CGPDFObjectGetValue(o, kCGPDFObjectTypeName, &n)) printf(" %d:/%s", (int)t, n);
        else if (CGPDFObjectGetValue(o, kCGPDFObjectTypeString, &str)) printf(" %d:(%zu)", (int)t, CGPDFStringGetLength(str));
        else if (CGPDFObjectGetValue(o, kCGPDFObjectTypeBoolean, &b)) printf(" %d:%d", (int)t, b);
        else if (CGPDFObjectGetValue(o, kCGPDFObjectTypeStream, &st)) {
            CGPDFDataFormat f;
            CFDataRef data = th_have_cf() ? CGPDFStreamCopyData(st, &f) : NULL;
            printf(" %d:stream keys=%zu len=%zu", (int)t, CGPDFDictionaryGetCount(CGPDFStreamGetDictionary(st)), data ? (size_t)th_datalen(data) : 0);
        } else printf(" %d:?", (int)t);
        k++;
    }
    printf("\n");
}
#define OP(fn, op) static void fn(CGPDFScannerRef s, void *info) { op_line(s, op, info); }
OP(op_q, "q") OP(op_Q, "Q") OP(op_cm, "cm") OP(op_re, "re") OP(op_f, "f") OP(op_Tj, "Tj") OP(op_TJ, "TJ") OP(op_EI, "EI") OP(op_BI, "BI") OP(op_ID, "ID")
OP(op_BT, "BT") OP(op_Do, "Do") OP(op_Tf, "Tf") OP(op_quote, "'") OP(op_dq, "\"") OP(op_BX, "BX") OP(op_xx, "xx") OP(op_BDC, "BDC")
static void op_mix(CGPDFScannerRef s, void *info) {
    (void)info;
    CGPDFReal r = 7; CGPDFInteger i = 7; const char *n = "-"; CGPDFStringRef str = NULL;
    int a = CGPDFScannerPopInteger(s, &i);
    int b = CGPDFScannerPopNumber(s, &r);
    int c = CGPDFScannerPopString(s, &str);
    int d = CGPDFScannerPopName(s, &n);
    CGPDFReal r2 = 7; int e = CGPDFScannerPopNumber(s, &r2);
    printf("scan.mix %d %ld %d %g %d %d %s %d %g\n", a, i, b, r, c, d, n, e, r2);
}
static void op_one(CGPDFScannerRef s, void *info) { (void)info; CGPDFReal r = 7; CGPDFScannerPopNumber(s, &r); printf("scan.one %g\n", r); }
static void op_type(CGPDFScannerRef s, void *info) { (void)info; CGPDFInteger i = 7; const char *n = "-"; int a = CGPDFScannerPopInteger(s, &i), b = CGPDFScannerPopName(s, &n); CGPDFReal r = 7; int c = CGPDFScannerPopNumber(s, &r); printf("scan.type %d %ld %d %s %d %g\n", a, i, b, n, c, r); }
static void op_stop(CGPDFScannerRef s, void *info) { (void)info; printf("scan.stop 1\n"); CGPDFScannerStop(s); }
static void pdfscan(void) {
    static PB p;
    pb_start(&p, "1.4");
    pb_obj(&p, 1, "<< /Type /Catalog /Pages 2 0 R >>");
    pb_obj(&p, 2, "<< /Type /Pages /Kids [3 0 R] /Count 1 /Resources << /Font << /F1 8 0 R >> /XObject << /X 6 0 R >> >> >>");
    pb_obj(&p, 3, "<< /Type /Page /Parent 2 0 R /Contents [4 0 R 5 0 R] >>");
    const char *a = "q 1 0 0 1 10.5 -2 cm % comment\n0 0 5 5 re f BT /F1 12 Tf (he\\)llo) Tj [(a) -20 <62>] TJ (x) ' 1 2 (y) \" ET /X Do true false null xx BX /Tag << /MCID 1 >> BDC";
    const char *b = "BI /W 2 /H 2 /CS /G /BPC 8 ID ABCD EI BI /W 1 /H 1 /IM true ID x EI 1 2 3 mix Q /N (s) 5 9 mix Q zz stop q q 1 2 3 w 4 J 5 Q 8 /N M 9 n 6 EX 7 Q BX 1 Q EX 2 Q";
    pb_stream(&p, 4, "", a, strlen(a));
    pb_stream(&p, 5, "", b, strlen(b));
    pb_stream(&p, 6, "/Type /XObject /Subtype /Form /BBox [0 0 1 1]", "q Q", 3);
    pb_obj(&p, 8, "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>");
    pb_end(&p, "");
    CGPDFDocumentRef d = pb_open(&p);
    pb("scan.open", d != NULL);
    if (!d) return;
    CGPDFPageRef pg = CGPDFDocumentGetPage(d, 1);
    CGPDFContentStreamRef cs = CGPDFContentStreamCreateWithPage(pg);
    pb("scan.cs", cs != NULL);
    CGPDFOperatorTableRef t = CGPDFOperatorTableCreate();
    CGPDFOperatorTableSetCallback(t, "q", op_q); CGPDFOperatorTableSetCallback(t, "Q", op_Q); CGPDFOperatorTableSetCallback(t, "cm", op_cm);
    CGPDFOperatorTableSetCallback(t, "re", op_re); CGPDFOperatorTableSetCallback(t, "f", op_f); CGPDFOperatorTableSetCallback(t, "Tj", op_Tj);
    CGPDFOperatorTableSetCallback(t, "TJ", op_TJ); CGPDFOperatorTableSetCallback(t, "EI", op_EI); CGPDFOperatorTableSetCallback(t, "BI", op_BI);
    CGPDFOperatorTableSetCallback(t, "ID", op_ID); CGPDFOperatorTableSetCallback(t, "BT", op_BT); CGPDFOperatorTableSetCallback(t, "Do", op_Do);
    CGPDFOperatorTableSetCallback(t, "Tf", op_Tf); CGPDFOperatorTableSetCallback(t, "'", op_quote); CGPDFOperatorTableSetCallback(t, "\"", op_dq);
    CGPDFOperatorTableSetCallback(t, "BX", op_BX); CGPDFOperatorTableSetCallback(t, "xx", op_xx); CGPDFOperatorTableSetCallback(t, "BDC", op_BDC);
    CGPDFOperatorTableSetCallback(t, "mix", op_mix); CGPDFOperatorTableSetCallback(t, "stop", op_stop); CGPDFOperatorTableSetCallback(t, "w", op_one); CGPDFOperatorTableSetCallback(t, "M", op_type); CGPDFOperatorTableSetCallback(t, "j", op_one); CGPDFOperatorTableSetCallback(t, "EX", op_BX);
    int count = 0;
    CGPDFScannerRef s = CGPDFScannerCreate(cs, t, &count);
    pb("scan.ran", CGPDFScannerScan(s));
    pb("scan.same", CGPDFScannerGetContentStream(s) == cs);
    CGPDFObjectRef r = CGPDFContentStreamGetResource(cs, "Font", "F1");
    if (r) objline("scan.res", r); else pb("scan.res", 0);
    pb("scan.res.absent", CGPDFContentStreamGetResource(cs, "Font", "F9") == NULL);
    if (th_have_cf()) { CFArrayRef ar = CGPDFContentStreamGetStreams(cs); printf("scan.streams %ld\n", (long)th_count(ar)); }
    CGPDFScannerRelease(s); CGPDFContentStreamRelease(cs); CGPDFOperatorTableRelease(t); CGPDFDocumentRelease(d);
}

/* ---- drawing pages ---- */
static void pdf_one_page(PB *p, const char *box, const char *res, const char *content) {
    char pg[2048];
    pb_start(p, "1.6");
    pb_obj(p, 1, "<< /Type /Catalog /Pages 2 0 R >>");
    pb_obj(p, 2, "<< /Type /Pages /Kids [3 0 R] /Count 1 >>");
    snprintf(pg, sizeof pg, "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 40 40] %s /Resources << %s >> /Contents 4 0 R >>", box, res);
    pb_obj(p, 3, pg);
    pb_stream(p, 4, "", content, strlen(content));
}
static void draw_page(const char *tag, PB *p) {
    CGPDFDocumentRef d = pb_open(p);
    if (!d) { printf("draw.%s.open 0\n", tag); return; }
    unsigned char px[40 * 40 * 4];
    memset(px, 0, sizeof px);
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    CGContextRef c = CGBitmapContextCreate(px, 40, 40, 8, 160, rgb, kCGImageAlphaPremultipliedLast);
    CGContextDrawPDFPage(c, CGPDFDocumentGetPage(d, 1));
    for (int y = 0; y < 40; y++) {
        printf("draw.%s.%02d ", tag, y);
        for (int x = 0; x < 40; x++) { const unsigned char *q = px + y * 160 + x * 4; printf("%02x%02x%02x%02x", q[0], q[1], q[2], q[3]); }
        printf("\n");
    }
    CGContextRelease(c); CGColorSpaceRelease(rgb); CGPDFDocumentRelease(d);
}
static void draw_simple(const char *tag, const char *res, const char *content) {
    static PB p;
    pdf_one_page(&p, "", res, content);
    pb_end(&p, "");
    draw_page(tag, &p);
}
static void pdfimg(void) {
    static unsigned char gray[4] = {0x00, 0x55, 0xaa, 0xff};
    for (int v = 0; v < 6; v++) {
        unsigned char px[40 * 40 * 4];
        memset(px, 0, sizeof px);
        CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB(), g = CGColorSpaceCreateDeviceGray();
        CGContextRef c = CGBitmapContextCreate(px, 40, 40, 8, 160, rgb, kCGImageAlphaPremultipliedLast);
        CGDataProviderRef dp = CGDataProviderCreateWithData(NULL, gray, 4, NULL);
        CGImageRef im = CGImageCreate(2, 2, 8, 8, 2, g, 0, dp, NULL, v & 1, 0);
        if (v >= 4) CGContextSetInterpolationQuality(c, v == 4 ? 1 : 3);
        CGContextDrawImage(c, v < 2 || v >= 4 ? (CGRect){{20, 20}, {16, 16}} : (CGRect){{0, 0}, {32, 32}}, im);
        for (int y = 0; y < 40; y++) {
            printf("img.%d.%02d ", v, y);
            for (int x = 0; x < 40; x++) printf("%02x", px[y * 160 + x * 4]);
            printf("\n");
        }
        CGImageRelease(im); CGDataProviderRelease(dp); CGContextRelease(c); CGColorSpaceRelease(rgb); CGColorSpaceRelease(g);
    }
}
static void pdfdraw(void) {
    draw_simple("default", "", "4 4 16 16 re f 20 20 m 36 20 l 36 36 l h f");
    draw_simple("colours", "", "1 0 0 rg 0 0 10 10 re f 0.5 g 10 0 10 10 re f 0 1 0 RG 4 w 0 20 m 40 20 l S 0 0 1 rg 20 0 10 10 re f");
    draw_simple("stroke", "", "2 w 4 4 32 32 re S [4 2] 0 d 1 J 10 20 m 30 20 l S [] 0 d 0 J 2 j 10 10 m 20 30 l 30 10 l s");
    draw_simple("eo", "", "4 4 32 32 re 12 12 16 16 re f*");
    draw_simple("curves", "", "4 4 m 4 36 36 36 36 4 c f 1 0 0 rg 4 36 m 20 10 36 36 v f 0 1 0 rg 4 20 m 20 4 36 20 y f");
    draw_simple("clip", "", "10 10 20 20 re W n 0 0 40 40 re f q 15 15 10 10 re W n 1 0 0 rg 0 0 40 40 re f Q 0 0 1 rg 0 0 40 15 re f");
    draw_simple("cm", "", "q 2 0 0 2 4 4 cm 0 0 8 8 re f Q 20 20 10 10 re f");
    draw_simple("cs", "/ColorSpace << /Ix [/Indexed /DeviceRGB 1 <FF0000 00FF00>] /G [/CalGray << /WhitePoint [0.95 1 1.09] >>] >>", "/Ix cs 1 sc 0 0 20 20 re f /DeviceRGB cs 1 0 1 sc 20 20 20 20 re f /DeviceGray CS 1 SC /DeviceCMYK cs 20 0 20 20 re f");
    draw_simple("alpha", "/ExtGState << /A << /ca 0.5 /CA 0.25 >> >>", "0 0 30 30 re f q /A gs 1 0 0 rg 10 10 30 30 re f 6 w 0 1 0 RG 0 35 m 40 35 l S Q 0 0 1 rg 32 0 8 8 re f");
    static PB p;
    pdf_one_page(&p, "/CropBox [5 5 35 35]", "", "0 0 40 40 re f");
    pb_end(&p, "");
    draw_page("crop", &p);
    { static PB q; pb_start(&q, "1.6"); pb_obj(&q, 1, "<< /Type /Catalog /Pages 2 0 R >>"); pb_obj(&q, 2, "<< /Type /Pages /Kids [3 0 R] /Count 1 >>");
      pb_obj(&q, 3, "<< /Type /Page /Parent 2 0 R /MediaBox [5 10 25 30] /CropBox [8 12 20 20] /Rotate 90 /Resources << >> /Contents 4 0 R >>");
      pb_stream(&q, 4, "", "0 0 40 40 re f", 14); pb_end(&q, ""); draw_page("media", &q); }
    pdf_one_page(&p, "", "/XObject << /F 5 0 R /Im 6 0 R /M 7 0 R /S 8 0 R >>", "q /F Do Q q 16 0 0 16 20 20 cm /Im Do Q 1 0 0 rg q 8 0 0 8 0 24 cm /M Do Q q 16 0 0 16 20 0 cm /S Do Q q 8 0 0 8 0 0 cm BI /W 2 /H 2 /CS /RGB /BPC 8 /F /AHx ID ff0000 00ff00 0000ff ffff00> EI Q");
    pb_stream(&p, 5, "/Type /XObject /Subtype /Form /BBox [0 0 10 10] /Matrix [1 0 0 1 4 12] /Resources << >>", "0 0 30 6 re f", 13);
    pb_stream(&p, 6, "/Type /XObject /Subtype /Image /Width 2 /Height 2 /ColorSpace /DeviceGray /BitsPerComponent 8", "\x00\x55\xaa\xff", 4);
    pb_stream(&p, 7, "/Type /XObject /Subtype /Image /Width 2 /Height 2 /ImageMask true", "\x80\x40", 2);
    pb_stream(&p, 8, "/Type /XObject /Subtype /Image /Width 2 /Height 2 /ColorSpace /DeviceRGB /BitsPerComponent 8 /SMask 9 0 R", "\xff\0\0\0\xff\0\0\0\xff\xff\xff\xff", 12);
    pb_stream(&p, 9, "/Type /XObject /Subtype /Image /Width 2 /Height 2 /ColorSpace /DeviceGray /BitsPerComponent 8", "\xff\x80\x40\x00", 4);
    pb_end(&p, "");
    draw_page("xobj", &p);
    draw_simple("shade", "/Shading << /A << /ShadingType 2 /ColorSpace /DeviceRGB /Coords [0 0 40 0] /Function << /FunctionType 2 /Domain [0 1] /C0 [1 0 0] /C1 [0 0 1] /N 1 >> /Extend [true true] >> >>", "/A sh");
    draw_simple("shade3", "/Shading << /A << /ShadingType 3 /ColorSpace /DeviceGray /Coords [20 20 2 20 20 18] /Function << /FunctionType 3 /Domain [0 1] /Bounds [0.5] /Encode [0 1 0 1] /Functions [<< /FunctionType 2 /Domain [0 1] /C0 [0] /C1 [1] /N 1 >> << /FunctionType 2 /Domain [0 1] /C0 [1] /C1 [0.2] /N 2 >>] >> >> >>", "/A sh");
    pdf_one_page(&p, "", "/Pattern << /P 5 0 R /U 6 0 R >> /ColorSpace << /CS [/Pattern /DeviceRGB] >>", "/Pattern cs /P scn 0 0 40 20 re f /CS cs 1 0 0 /U scn 4 24 32 12 re f");
    pb_stream(&p, 5, "/PatternType 1 /PaintType 1 /TilingType 1 /BBox [0 0 8 8] /XStep 10 /YStep 10 /Resources << >>", "0 0 1 rg 0 0 6 6 re f", 21);
    pb_stream(&p, 6, "/PatternType 1 /PaintType 2 /TilingType 1 /BBox [0 0 4 4] /XStep 6 /YStep 6 /Resources << >>", "1 1 3 3 re f", 12);
    pb_end(&p, "");
    draw_page("pattern", &p);
}

/* ---- writing ---- */
struct sink { unsigned char b[1 << 17]; size_t n; int released; };
static size_t sink_put(void *info, const void *d, size_t n) { struct sink *s = info; if (s->n + n <= sizeof s->b) { memcpy(s->b + s->n, d, n); s->n += n; } return n; }
static void sink_release(void *info) { ((struct sink *)info)->released++; }
static void scene(CGContextRef c, int which) {
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    switch (which) {
    case 0:
        CGContextSetRGBFillColor(c, 1, 0, 0, 1); CGContextFillRect(c, (CGRect){{2, 2}, {16, 12}});
        CGContextSetGrayFillColor(c, 0.5, 1); CGContextFillEllipseInRect(c, (CGRect){{20, 4}, {16, 16}});
        CGContextSetRGBStrokeColor(c, 0, 0, 1, 1); CGContextSetLineWidth(c, 3); CGContextStrokeRect(c, (CGRect){{4, 20}, {14, 14}});
        CGContextMoveToPoint(c, 22, 24); CGContextAddCurveToPoint(c, 26, 40, 34, 20, 38, 36); CGContextStrokePath(c);
        break;
    case 1:
        CGContextSaveGState(c); CGContextTranslateCTM(c, 20, 20); CGContextRotateCTM(c, 0.5); CGContextScaleCTM(c, 2, 1);
        CGContextSetRGBFillColor(c, 0, 0.5, 0, 1); CGContextFillRect(c, (CGRect){{-6, -6}, {12, 12}});
        CGContextSetRGBStrokeColor(c, 0, 0, 0, 1); CGContextSetLineWidth(c, 2); CGContextStrokeRect(c, (CGRect){{-8, -8}, {16, 16}});
        CGContextRestoreGState(c);
        CGContextSetAlpha(c, 0.5); CGContextSetRGBFillColor(c, 0, 0, 1, 1); CGContextFillRect(c, (CGRect){{0, 0}, {20, 20}});
        break;
    case 2:
        CGContextSaveGState(c); CGContextAddEllipseInRect(c, (CGRect){{4, 4}, {32, 32}}); CGContextClip(c);
        { CGFloat comp[12] = {1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 1}, loc[3] = {0.2, 0.5, 1};
          CGGradientRef g = CGGradientCreateWithColorComponents(rgb, comp, loc, 3);
          CGContextDrawLinearGradient(c, g, (CGPoint){4, 0}, (CGPoint){36, 0}, 3); CGGradientRelease(g); }
        CGContextRestoreGState(c);
        CGContextClipToRect(c, (CGRect){{0, 0}, {40, 8}}); CGContextFillRect(c, (CGRect){{0, 0}, {40, 40}});
        break;
    case 3:
        { static unsigned char img[16] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 128, 128, 0, 128};
          CGDataProviderRef dp = CGDataProviderCreateWithData(NULL, img, 16, NULL);
          CGImageRef im = CGImageCreate(2, 2, 8, 32, 8, rgb, kCGImageAlphaPremultipliedLast, dp, NULL, 0, 0);
          CGContextSetInterpolationQuality(c, 1);
          CGContextDrawImage(c, (CGRect){{4, 4}, {32, 32}}, im); CGImageRelease(im); CGDataProviderRelease(dp); }
        CGFloat d[2] = {4, 2}; CGContextSetLineDash(c, 0, d, 2); CGContextSetLineWidth(c, 2);
        CGContextMoveToPoint(c, 0, 2); CGContextAddLineToPoint(c, 40, 2); CGContextStrokePath(c);
        break;
    }
    CGColorSpaceRelease(rgb);
}
static void render(const char *tag, CGPDFDocumentRef d, size_t page) {
    unsigned char px[40 * 40 * 4];
    memset(px, 0, sizeof px);
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    CGContextRef c = CGBitmapContextCreate(px, 40, 40, 8, 160, rgb, kCGImageAlphaPremultipliedLast);
    CGContextDrawPDFPage(c, CGPDFDocumentGetPage(d, page));
    for (int y = 0; y < 40; y++) {
        printf("%s.%02d ", tag, y);
        for (int x = 0; x < 40; x++) { const unsigned char *q = px + y * 160 + x * 4; printf("%02x%02x%02x%02x", q[0], q[1], q[2], q[3]); }
        printf("\n");
    }
    CGContextRelease(c); CGColorSpaceRelease(rgb);
}
static void pdfwrite(void) {
    static struct sink sink;
    CGDataConsumerCallbacks cb = {sink_put, sink_release};
    CGDataConsumerRef dc = CGDataConsumerCreate(&sink, &cb);
    CGRect media = {{0, 0}, {40, 40}};
    CFDictionaryRef aux = th_have_cf() ? (CFDictionaryRef)th_dict("kCGPDFContextTitle=Title kCGPDFContextAuthor=Me") : NULL;
    CGContextRef c = CGPDFContextCreate(dc, &media, aux);
    pb("w.create", c != NULL);
    CGDataConsumerRelease(dc);
    if (!c) return;
    printf("w.type %d\n", CGContextGetTypeID() == 0 ? 0 : 1);
    printf("w.bitmap.width %zu\n", CGBitmapContextGetWidth(c));
    px6("w.ctm", CGContextGetCTM(c));
    px4("w.clip", CGContextGetClipBoundingBox(c));
    for (int i = 0; i < 4; i++) {
        CGPDFContextBeginPage(c, NULL);
        if (i == 1) { px6("w.ctm.page", CGContextGetCTM(c)); px4("w.clip.page", CGContextGetClipBoundingBox(c)); }
        scene(c, i);
        CGPDFContextEndPage(c);
    }
    CGRect other = {{10, 20}, {100, 50}};
    CGContextBeginPage(c, &other);
    px4("w.clip.other", CGContextGetClipBoundingBox(c));
    CGContextFillRect(c, other);
    CGContextEndPage(c);
    pb("w.notreleased", sink.released == 0);
    CGPDFContextClose(c);
    printf("w.released %d\n", sink.released);
    CGContextRelease(c);
    pb("w.header", sink.n > 8 && !memcmp(sink.b, "%PDF-1.", 7));
    PB *p = calloc(1, sizeof *p);
    if (sink.n > sizeof p->b) { pb("w.toobig", 1); free(p); return; }
    memcpy(p->b, sink.b, sink.n); p->n = sink.n;
    { const char *out = getenv("PDFOUT"); if (out) { FILE *f = fopen(out, "wb"); if (f) { fwrite(sink.b, 1, sink.n, f); fclose(f); } } }
    { const char *in = getenv("PDFIN"); if (in) { FILE *f = fopen(in, "rb"); if (f) { p->n = fread(p->b, 1, sizeof p->b, f); fclose(f); } } }
    CGPDFDocumentRef d = pb_open(p);
    free(p);
    pb("w.open", d != NULL);
    if (!d) return;
    printf("w.pages %zu\n", CGPDFDocumentGetNumberOfPages(d));
    for (size_t i = 1; i <= CGPDFDocumentGetNumberOfPages(d); i++) {
        char t[32];
        for (int b = 0; b < 5; b++) { snprintf(t, sizeof t, "w.p%zu.box%d", i, b); px4(t, CGPDFPageGetBoxRect(CGPDFDocumentGetPage(d, i), b)); }
    }
    static const char *const keys[] = {"Title", "Author", "Creator"};
    for (int i = 0; i < 3; i++) {
        CGPDFStringRef s = NULL;
        if (CGPDFDictionaryGetString(CGPDFDocumentGetInfo(d), keys[i], &s)) printf("w.info.%s %.*s\n", keys[i], (int)CGPDFStringGetLength(s), (const char *)CGPDFStringGetBytePtr(s));
        else printf("w.info.%s none\n", keys[i]);
    }
    for (int i = 0; i < 4; i++) { char t[16]; snprintf(t, sizeof t, "w.draw%d", i); render(t, d, (size_t)i + 1); }
    CGPDFDocumentRelease(d);
    if (th_have_cf()) {
        char b[64];
        printf("w.key %s\n", th_cstr(kCGPDFContextMediaBox, b, sizeof b));
        printf("w.key2 %s\n", th_cstr(kCGPDFContextTitle, b, sizeof b));
    }
}
