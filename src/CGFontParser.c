/* The CGFont calls Apple's CoreText and AppKit make beside the public ones: fonts handed over as FontParser
 * objects, screen advances, metrics.  BSD-2-Clause.
 *
 * On a Mac, CoreText gives CoreGraphics an FPFontRef of libFontParser and expects one back.  Its tables are read
 * with FPFontCopyTable, looked up at run time; a system without FontParser (pearOS: our CoreText reads the files
 * itself) answers NULL.  Signatures read from CoreGraphics and libFontParser of macOS 26.7.2 (Zword). */
#include <dlfcn.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <hb.h>
#include "pcg_font.h"

#ifdef PCG_HAVE_CF
static struct {
    CFDataRef (*table)(void *, uint32_t);
    void *(*retain)(void *);
    void (*release)(void *);
    void *(*with_data)(CFDataRef);
    const struct { uint32_t tag; double value; } *(*variation)(void *, size_t *);
} fp;
static pthread_once_t fp_once = PTHREAD_ONCE_INIT;
static void fp_load(void) {
    fp.table = (CFDataRef (*)(void *, uint32_t))dlsym(RTLD_DEFAULT, "FPFontCopyTable");
    fp.retain = (void *(*)(void *))dlsym(RTLD_DEFAULT, "FPFontRetain");
    fp.release = (void (*)(void *))dlsym(RTLD_DEFAULT, "FPFontRelease");
    fp.with_data = (void *(*)(CFDataRef))dlsym(RTLD_DEFAULT, "FPFontCreateWithData");
    *(void **)&fp.variation = dlsym(RTLD_DEFAULT, "FPFontGetVariation");
}

static void data_done(void *d) { CFRelease(d); }
static hb_blob_t *fp_table(hb_face_t *face, hb_tag_t tag, void *parser) {
    (void)face;
    CFDataRef d = tag ? fp.table(parser, tag) : NULL;
    if (!d) return NULL;
    return hb_blob_create((const char *)CFDataGetBytePtr(d), (unsigned)CFDataGetLength(d), HB_MEMORY_MODE_READONLY, (void *)d, data_done);
}

PCG_EXPORT pcg_font_ref PCG(CGFontCreateWithParserFont)(void *parser) {
    PCG_CALL();
    pthread_once(&fp_once, fp_load);
    if (!parser || !fp.table || !fp.retain || !fp.release) return NULL;
    parser = fp.retain(parser);
    hb_face_t *face = hb_face_create_for_tables(fp_table, parser, NULL);
    /* the glyph count comes from maxp; hb does not ask for it by itself for a face made of tables */
    CFDataRef maxp = fp.table(parser, HB_TAG('m', 'a', 'x', 'p'));
    if (maxp) {
        if (CFDataGetLength(maxp) >= 6) hb_face_set_glyph_count(face, CFDataGetBytePtr(maxp)[4] << 8 | CFDataGetBytePtr(maxp)[5]);
        CFRelease(maxp);
    }
    pcg_font_ref f = pcg_font_new(face);
    if (!f) { fp.release(parser); return NULL; }
    f->parser = parser;
    f->parser_release = fp.release;
    size_t n = 0;
    if (fp.variation) {
        const __typeof__(*fp.variation(parser, &n)) *v = fp.variation(parser, &n);
        hb_variation_t set[64];
        unsigned k = 0;
        for (size_t i = 0; v && i < n && k < 64; i++, k++) set[k] = (hb_variation_t){ v[i].tag, (float)v[i].value };
        if (k) hb_font_set_variations(f->font, set, k);
    }
    return f;
}
PCG_EXPORT void *PCG(CGFontGetParserFont)(pcg_font_ref f) {
    PCG_CALL();
    if (!f) return NULL;
    pthread_once(&fp_once, fp_load);
    if (!f->parser && fp.with_data && fp.release) {
        /* a font we read ourselves: give FontParser the same bytes */
        hb_blob_t *b = hb_face_reference_blob(f->face);
        unsigned len;
        const char *p = hb_blob_get_data(b, &len);
        CFDataRef d = len ? CFDataCreate(NULL, (const UInt8 *)p, (CFIndex)len) : NULL;
        void *parser = d ? fp.with_data(d) : NULL;
        if (d) CFRelease(d);
        hb_blob_destroy(b);
        if (parser && __sync_bool_compare_and_swap(&f->parser, NULL, parser)) f->parser_release = fp.release;
        else if (parser) fp.release(parser);
    }
    return f->parser;
}
#else
PCG_EXPORT pcg_font_ref PCG(CGFontCreateWithParserFont)(void *parser) { PCG_CALL(); (void)parser; return NULL; }
PCG_EXPORT void *PCG(CGFontGetParserFont)(pcg_font_ref f) { PCG_CALL(); (void)f; return NULL; }
#endif

/* ---- metrics ---- */
static unsigned be16(const unsigned char *p) { return p[0] << 8 | p[1]; }
static unsigned read_table(struct pcg_font *f, hb_tag_t tag, hb_blob_t **blob, const unsigned char **p) {
    unsigned len = 0;
    *blob = hb_face_reference_table(f->face, tag);
    *p = (const unsigned char *)hb_blob_get_data(*blob, &len);
    return len;
}

/* ascender, descender, line gap and widest advance of hhea, kept with the font */
PCG_EXPORT const int *PCG(CGFontGetHMetrics)(pcg_font_ref f) {
    PCG_CALL();
    if (!f) return NULL;
    if (!f->hmetrics[4]) {
        hb_blob_t *b;
        const unsigned char *p;
        if (read_table(f, HB_TAG('h', 'h', 'e', 'a'), &b, &p) >= 12) {
            for (int i = 0; i < 3; i++) f->hmetrics[i] = (int16_t)be16(p + 4 + 2 * i);
            f->hmetrics[3] = (int)be16(p + 10);
            f->hmetrics[4] = 1;
        }
        hb_blob_destroy(b);
    }
    return f->hmetrics[4] ? f->hmetrics : NULL;
}

/* the width hdmx gives a glyph at a whole number of pixels per em, or -1; *smallest is the first size it has */
static int hdmx(struct pcg_font *f, double ppem, unsigned glyph, int *smallest) {
    hb_blob_t *b;
    const unsigned char *p;
    unsigned len = read_table(f, HB_TAG('h', 'd', 'm', 'x'), &b, &p);
    int w = -1;
    *smallest = 0;
    if (len >= 8) {
        unsigned n = be16(p + 2), size = be16(p + 4) << 16 | be16(p + 6);
        for (unsigned i = 0; i < n && size >= 2 && 8 + (size_t)(i + 1) * size <= len; i++) {
            const unsigned char *r = p + 8 + (size_t)i * size;
            if (!i) *smallest = r[0];
            if (r[0] == ppem && glyph + 2 < size) w = r[2 + glyph];
        }
    }
    hb_blob_destroy(b);
    return w;
}
static bool has_table(struct pcg_font *f, hb_tag_t tag) {
    hb_blob_t *b;
    const unsigned char *p;
    bool has = read_table(f, tag, &b, &p) > 0;
    hb_blob_destroy(b);
    return has;
}

/* Screen advances.  Without a matrix: font units.  With one: the advance in pixels, a whole number; style bit 0
 * clear takes the width of hdmx when the font has one for this size.  Measured on macOS 26.7.2; hinted widths
 * between pixels (fonts with TrueType instructions) need an interpreter and are rounded here. */
PCG_EXPORT bool PCG(CGFontGetGlyphAdvancesForStyle)(pcg_font_ref f, const pcg_affine *m, int style, const uint16_t *glyphs,
                                                    size_t count, pcg_size *advances) {
    PCG_CALL();
    if (!f || !glyphs || !advances) return false;
    double ppem = m ? hypot(m->a, m->b) : 0;
    bool hinted = m && !(style & 1) && has_table(f, HB_TAG('f', 'p', 'g', 'm'));
    for (size_t i = 0; i < count; i++) {
        double units = glyphs[i] < f->nglyphs ? pcg_font_advance(f, glyphs[i]) : 0;
        if (!m) { advances[i] = (pcg_size){ units, 0 }; continue; }
        double px = units * ppem / f->upem, sign = 1;
        int smallest = 0, w = hinted ? hdmx(f, ppem, glyphs[i], &smallest) : -1;
        if (w >= 0) px = w;
        else if (ppem > 1 ? !(hinted && ppem < smallest) : style & 1) px = floor(px + 0.5);
        /* macOS answers the even styles of a turned matrix with y the other way */
        if (!(style & 1)) sign = -1;
        advances[i] = ppem > 0 ? (pcg_size){ px * m->a / ppem, sign * px * m->b / ppem } : (pcg_size){ 0, 0 };
    }
    return true;
}

#ifdef PCG_HAVE_CF
/* a key for caches; the values of the named spaces are the ones of the Mac */
PCG_EXPORT uint32_t PCG(CGColorSpaceGetIdentifier)(pcg_colorspace_ref cs) {
    PCG_CALL();
    static const struct { const char *name; uint32_t id; } known[] = {
        {"kCGColorSpaceSRGB", 0xdf7d28d9}, {"kCGColorSpaceGenericGray", 0x7df85525}, {"kCGColorSpaceGenericRGB", 0xf5e4c822},
        {"kCGColorSpaceDisplayP3", 0x0bbc5f3f}, {"kCGColorSpaceGenericCMYK", 0x53acf2e5}, {"kCGColorSpaceLinearSRGB", 0x875324cc},
        {"kCGColorSpaceGenericGrayGamma2_2", 0xe7ca95f9}, {"kCGColorSpaceExtendedSRGB", 0xff4f2420},
        {"kCGColorSpaceGenericLab", 0x5b31cee4}, {"kCGColorSpaceDeviceRGB", 0xe1d5df13}, {"kCGColorSpaceDeviceGray", 0xbeddae8c}};
    if (!cs) return 0;
    const char *name = pcg_cs_name_of(cs);
    uint32_t h = 2166136261u;
    for (size_t i = 0; name && i < sizeof known / sizeof *known; i++)
        if (!strcmp(name, known[i].name)) return known[i].id;
    /* the others: a number of their own for as long as the program runs */
    for (const char *p = name; p && *p; p++) h = (h ^ (unsigned char)*p) * 16777619u;
    return name ? h : (uint32_t)((uintptr_t)cs >> 4);
}
#endif
