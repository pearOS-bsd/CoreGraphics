/* The decode filters of PDF streams (PDF 32000-1, 7.4): Flate (zlib), LZW, ASCII85, ASCIIHex, RunLength and the
 * TIFF / PNG predictors.  DCT and JPX data are images and are handed out as they are.  BSD-2-Clause. */
#include "pcg_pdf.h"
#include <zlib.h>

struct buf { uint8_t *d; size_t n, cap; bool bad; };
static void put(struct buf *b, const void *p, size_t n) {
    if (b->bad) return;
    if (b->n + n > b->cap) {
        size_t c = b->cap ? b->cap : 4096;
        while (c < b->n + n) c *= 2;
        if (c > (size_t)1 << 29) { b->bad = true; return; } /* a decompression bomb: stop at 512 MB */
        uint8_t *m = realloc(b->d, c);
        if (!m) { b->bad = true; return; }
        b->d = m; b->cap = c;
    }
    memcpy(b->d + b->n, p, n); b->n += n;
}
static void putc1(struct buf *b, unsigned c) { uint8_t u = (uint8_t)c; put(b, &u, 1); }

static void inflate_data(const uint8_t *in, size_t n, struct buf *out) {
    z_stream z;
    memset(&z, 0, sizeof z);
    if (inflateInit(&z) != Z_OK) return;
    z.next_in = (Bytef *)in; z.avail_in = (uInt)n;
    uint8_t chunk[1 << 14];
    int r;
    do {
        z.next_out = chunk; z.avail_out = sizeof chunk;
        r = inflate(&z, Z_NO_FLUSH);
        if (r != Z_OK && r != Z_STREAM_END) break; /* keep what a damaged stream gave */
        put(out, chunk, sizeof chunk - z.avail_out);
    } while (r != Z_STREAM_END && !out->bad && (z.avail_in || !z.avail_out));
    inflateEnd(&z);
}
static void lzw(const uint8_t *in, size_t n, int early, struct buf *out) {
    struct { uint16_t prefix, len; uint8_t last, first; } t[4096];
    for (int i = 0; i < 256; i++) { t[i].prefix = 0xffff; t[i].len = 1; t[i].last = t[i].first = (uint8_t)i; }
    int next = 258, width = 9, prev = -1;
    uint32_t acc = 0; int bits = 0;
    uint8_t s[4096];
    for (size_t i = 0; i < n && !out->bad;) {
        while (bits < width && i < n) { acc = (acc << 8) | in[i++]; bits += 8; }
        if (bits < width) break;
        int code = (int)((acc >> (bits - width)) & ((1u << width) - 1)); bits -= width;
        if (code == 257) break;
        if (code == 256) { next = 258; width = 9; prev = -1; continue; }
        if (code > next || (code == next && prev < 0) || code >= 4096) break;
        if (prev >= 0 && next < 4096) {
            t[next].prefix = (uint16_t)prev; t[next].len = (uint16_t)(t[prev].len + 1); t[next].first = t[prev].first;
            t[next].last = code == next ? t[prev].first : t[code].first; next++;
        }
        int len = t[code].len;
        for (int c = code, k = len - 1; k >= 0; k--) { s[k] = t[c].last; c = t[c].prefix; }
        put(out, s, (size_t)len);
        prev = code;
        if (next >= (1 << width) - early && width < 12) width++;
    }
}
static void ascii85(const uint8_t *in, size_t n, struct buf *out) {
    uint32_t v = 0; int k = 0;
    for (size_t i = 0; i < n; i++) {
        unsigned c = in[i];
        if (c == '~') break;
        if (c == 'z' && !k) { put(out, "\0\0\0\0", 4); continue; }
        if (c < '!' || c > 'u') continue;
        v = v * 85 + (c - '!');
        if (++k == 5) { uint8_t b[4] = {v >> 24, v >> 16, v >> 8, v}; put(out, b, 4); v = 0; k = 0; }
    }
    if (k > 1) {
        for (int i = k; i < 5; i++) v = v * 85 + 84;
        uint8_t b[4] = {v >> 24, v >> 16, v >> 8, v};
        put(out, b, (size_t)k - 1);
    }
}
static int hexv(unsigned c) { return c >= '0' && c <= '9' ? (int)c - '0' : c >= 'a' && c <= 'f' ? (int)c - 'a' + 10 : c >= 'A' && c <= 'F' ? (int)c - 'A' + 10 : -1; }
static void asciihex(const uint8_t *in, size_t n, struct buf *out) {
    int hi = -1;
    for (size_t i = 0; i < n && in[i] != '>'; i++) {
        int v = hexv(in[i]);
        if (v < 0) continue;
        if (hi < 0) hi = v; else { putc1(out, (unsigned)(hi << 4 | v)); hi = -1; }
    }
    if (hi >= 0) putc1(out, (unsigned)hi << 4);
}
static void runlength(const uint8_t *in, size_t n, struct buf *out) {
    for (size_t i = 0; i < n && !out->bad;) {
        unsigned c = in[i++];
        if (c == 128) break;
        if (c < 128) { size_t m = c + 1 < n - i ? c + 1 : n - i; put(out, in + i, m); i += m; }
        else if (i < n) { for (unsigned q = 0; q < 257 - c; q++) putc1(out, in[i]); i++; }
    }
}
static void predictor(struct buf *b, int pred, int colors, int bpc, int columns) {
    if (pred < 2 || colors < 1 || colors > 32 || (bpc != 1 && bpc != 2 && bpc != 4 && bpc != 8 && bpc != 16) || columns < 1 || columns > 1 << 24) return;
    size_t bpp = (size_t)(colors * bpc + 7) / 8, row = ((size_t)colors * (size_t)bpc * (size_t)columns + 7) / 8;
    if (pred == 2) { /* TIFF: each component adds the one of the pixel to its left */
        if (bpc != 8 && bpc != 16) return;
        for (size_t y = 0; y + row <= b->n; y += row) {
            uint8_t *r = b->d + y;
            if (bpc == 8) for (size_t i = (size_t)colors; i < row; i++) r[i] = (uint8_t)(r[i] + r[i - colors]);
            else for (size_t i = (size_t)colors * 2; i + 1 < row; i += 2) {
                unsigned v = (unsigned)(r[i] << 8 | r[i + 1]) + (unsigned)(r[i - colors * 2] << 8 | r[i - colors * 2 + 1]);
                r[i] = (uint8_t)(v >> 8); r[i + 1] = (uint8_t)v;
            }
        }
        return;
    }
    size_t rows = (b->n + row) / (row + 1), out = 0, in = 0;
    uint8_t *prev = calloc(1, row), *cur = calloc(1, row);
    for (size_t y = 0; y < rows && prev && cur && in < b->n; y++) {
        int f = b->d[in++];
        size_t m = b->n - in < row ? b->n - in : row;
        memcpy(cur, b->d + in, m); in += m;
        for (size_t i = 0; i < m; i++) {
            int a = i >= bpp ? cur[i - bpp] : 0, u = prev[i], c = i >= bpp ? prev[i - bpp] : 0, v = 0;
            if (f == 1) v = a;
            else if (f == 2) v = u;
            else if (f == 3) v = (a + u) / 2;
            else if (f == 4) { int p = a + u - c, pa = abs(p - a), pb = abs(p - u), pc = abs(p - c); v = pa <= pb && pa <= pc ? a : pb <= pc ? u : c; }
            cur[i] = (uint8_t)(cur[i] + v);
        }
        memcpy(b->d + out, cur, m); out += m; /* the output never passes the input: each row lost its tag byte */
        memcpy(prev, cur, row);
    }
    free(prev); free(cur);
    b->n = out;
}

static int parm(struct CGPDFDictionary *p, const char *k, int dflt) {
    double v;
    return p && pdf_number(pdf_dict_get(p, k), &v) ? (int)v : dflt;
}
uint8_t *pdf_stream_data(struct CGPDFStream *s, size_t *len, int *format) {
    int fmt = 0;
    struct buf cur = {0};
    put(&cur, s->raw, s->rawlen);
    pdfobj *f = pdf_dict_get(&s->dict, "Filter"), *p = pdf_dict_get(&s->dict, "DecodeParms");
    size_t nf = !f ? 0 : f->type == PDF_ARRAY ? f->u.arr.n : 1;
    for (size_t i = 0; i < nf && !cur.bad && !fmt; i++) {
        pdfobj *one = f->type == PDF_ARRAY ? pdf_array_get(&f->u.arr, i) : f;
        pdfobj *po = !p ? NULL : p->type == PDF_ARRAY ? pdf_array_get(&p->u.arr, i) : p;
        struct CGPDFDictionary *pd = po && po->type == PDF_DICT ? &po->u.dict : NULL;
        const char *n = one && one->type == PDF_NAME ? one->u.name : "";
        struct buf out = {0};
        if (!strcmp(n, "FlateDecode") || !strcmp(n, "Fl")) inflate_data(cur.d, cur.n, &out);
        else if (!strcmp(n, "LZWDecode") || !strcmp(n, "LZW")) lzw(cur.d, cur.n, parm(pd, "EarlyChange", 1), &out);
        else if (!strcmp(n, "ASCII85Decode") || !strcmp(n, "A85")) ascii85(cur.d, cur.n, &out);
        else if (!strcmp(n, "ASCIIHexDecode") || !strcmp(n, "AHx")) asciihex(cur.d, cur.n, &out);
        else if (!strcmp(n, "RunLengthDecode") || !strcmp(n, "RL")) runlength(cur.d, cur.n, &out);
        else if (!strcmp(n, "DCTDecode") || !strcmp(n, "DCT")) { fmt = 1; break; }
        else if (!strcmp(n, "JPXDecode")) { fmt = 2; break; }
        else if (!strcmp(n, "Crypt")) continue;
        else { free(cur.d); return NULL; } /* CCITTFax and JBIG2 are not decoded yet */
        if (!strncmp(n, "Fl", 2) || !strncmp(n, "LZW", 3))
            predictor(&out, parm(pd, "Predictor", 1), parm(pd, "Colors", 1), parm(pd, "BitsPerComponent", 8), parm(pd, "Columns", 1));
        free(cur.d); cur = out;
    }
    if (cur.bad) { free(cur.d); return NULL; }
    if (!cur.d) cur.d = calloc(1, 1);
    *len = cur.n;
    if (format) *format = fmt;
    return cur.d;
}
