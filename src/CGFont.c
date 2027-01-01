/* CGFont: fonts read by HarfBuzz (upstream, MIT): TrueType, CFF, variations.  BSD-2-Clause. */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "pcg_font.h"
#include "pcg_image.h"

static void font_fin(void *o) { struct pcg_font *f = o; if (f->parser) f->parser_release(f->parser); hb_font_destroy(f->font); hb_face_destroy(f->face); }
static void font_init(void) { pcg_obj_class(PCG_CLS_FONT, "CGFont", font_fin, NULL); }

pcg_font_ref pcg_font_new(hb_face_t *face) {
    unsigned n = hb_face_get_glyph_count(face);
    if (!n) { hb_face_destroy(face); return NULL; }
    font_init();
    struct pcg_font *f = pcg_obj_new(PCG_CLS_FONT, sizeof *f);
    if (!f) { hb_face_destroy(face); return NULL; }
    f->face = face; f->nglyphs = n; f->upem = hb_face_get_upem(face);
    f->font = hb_font_create(face);
    hb_ot_font_set_funcs(f->font);
    return f;
}
static struct pcg_font *font_from_blob(hb_blob_t *b, unsigned index) {
    struct pcg_font *f = pcg_font_new(hb_face_create(b, index));
    if (f) f->index = index;
    hb_blob_destroy(b);
    return f;
}
PCG_EXPORT pcg_font_ref PCG(CGFontCreateWithDataProvider)(pcg_provider_ref provider) {
    PCG_CALL();
    if (!provider) return NULL;
    const uint8_t *d = pcg_provider_bytes(provider);
    if (!d || !provider->size || provider->size > 0x7fffffff) return NULL;
    return font_from_blob(hb_blob_create((const char *)d, (unsigned)provider->size, HB_MEMORY_MODE_DUPLICATE, NULL, NULL), 0);
}
PCG_EXPORT pcg_font_ref PCG(CGFontRetain)(pcg_font_ref f) { PCG_CALL(); return pcg_obj_retain(f); }
PCG_EXPORT void PCG(CGFontRelease)(pcg_font_ref f) { PCG_CALL(); pcg_obj_release(f); }
PCG_EXPORT unsigned long PCG(CGFontGetTypeID)(void) { PCG_CALL(); font_init(); return pcg_obj_typeid(PCG_CLS_FONT); }

/* ---- installed fonts by name ---- */
struct entry { char *name, *path; unsigned index; };
static struct entry *installed;
static size_t ninstalled, room;
static void add_name(const char *name, const char *path, unsigned index) {
    if (ninstalled == room) {
        size_t r = room ? room * 2 : 512;
        struct entry *p = realloc(installed, r * sizeof *p);
        if (!p) return;
        installed = p; room = r;
    }
    installed[ninstalled++] = (struct entry){strdup(name), strdup(path), index};
}
static void scan(const char *dir, int depth) {
    DIR *d = opendir(dir);
    if (!d) return;
    for (struct dirent *e; (e = readdir(d));) {
        if (e->d_name[0] == '.') continue;
        char path[1024];
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(path, &st)) continue;
        if (S_ISDIR(st.st_mode)) { if (depth < 4) scan(path, depth + 1); continue; }
        hb_blob_t *b = hb_blob_create_from_file(path);
        unsigned n = hb_face_count(b);
        for (unsigned i = 0; i < n; i++) {
            hb_face_t *face = hb_face_create(b, i);
            static const hb_ot_name_id_t ids[] = {HB_OT_NAME_ID_POSTSCRIPT_NAME, HB_OT_NAME_ID_FULL_NAME};
            for (int k = 0; k < 2; k++) {
                char name[256];
                unsigned len = sizeof name;
                if (hb_ot_name_get_utf8(face, ids[k], HB_LANGUAGE_INVALID, &len, name)) add_name(name, path, i);
            }
            hb_face_destroy(face);
        }
        hb_blob_destroy(b);
    }
    closedir(d);
}
static pcg_font_ref font_named(const char *name) {
    static int scanned;
    if (!__sync_lock_test_and_set(&scanned, 1)) {
        scan("/System/Library/Fonts", 0);
        scan("/Library/Fonts", 0);
        const char *home = getenv("HOME");
        char path[1024];
        if (home) { snprintf(path, sizeof path, "%s/Library/Fonts", home); scan(path, 0); }
    }
    for (size_t i = 0; i < ninstalled; i++)
        if (!strcmp(installed[i].name, name)) return font_from_blob(hb_blob_create_from_file(installed[i].path), installed[i].index);
    return NULL;
}
pcg_font_ref pcg_font_named(const char *name) { return font_named(name); }

/* ---- numbers from the tables ---- */
static int table16(struct pcg_font *f, hb_tag_t tag, unsigned off, bool sign) {
    hb_blob_t *b = hb_face_reference_table(f->face, tag);
    unsigned n;
    const unsigned char *p = (const unsigned char *)hb_blob_get_data(b, &n);
    int v = off + 2 <= n ? p[off] << 8 | p[off + 1] : 0;
    hb_blob_destroy(b);
    return sign ? (int16_t)v : v;
}
double pcg_font_advance(struct pcg_font *f, unsigned g) { return hb_font_get_glyph_h_advance(f->font, g); }
PCG_EXPORT size_t PCG(CGFontGetNumberOfGlyphs)(pcg_font_ref f) { PCG_CALL(); return f ? f->nglyphs : 0; }
PCG_EXPORT int PCG(CGFontGetUnitsPerEm)(pcg_font_ref f) { PCG_CALL(); return f ? (int)f->upem : 0; }
PCG_EXPORT int PCG(CGFontGetAscent)(pcg_font_ref f) { PCG_CALL(); return f ? table16(f, HB_TAG('h','h','e','a'), 4, true) : 0; }
PCG_EXPORT int PCG(CGFontGetDescent)(pcg_font_ref f) { PCG_CALL(); return f ? table16(f, HB_TAG('h','h','e','a'), 6, true) : 0; }
PCG_EXPORT int PCG(CGFontGetLeading)(pcg_font_ref f) { PCG_CALL(); return f ? table16(f, HB_TAG('h','h','e','a'), 8, true) : 0; }
PCG_EXPORT int PCG(CGFontGetCapHeight)(pcg_font_ref f) { PCG_CALL(); return f ? table16(f, HB_TAG('O','S','/','2'), 88, true) : 0; }
PCG_EXPORT int PCG(CGFontGetXHeight)(pcg_font_ref f) { PCG_CALL(); return f ? table16(f, HB_TAG('O','S','/','2'), 86, true) : 0; }
PCG_EXPORT pcg_rect PCG(CGFontGetFontBBox)(pcg_font_ref f) {
    PCG_CALL();
    if (!f) return (pcg_rect){{0, 0}, {0, 0}};
    hb_tag_t h = HB_TAG('h','e','a','d');
    int x0 = table16(f, h, 36, true), y0 = table16(f, h, 38, true), x1 = table16(f, h, 40, true), y1 = table16(f, h, 42, true);
    return (pcg_rect){{x0, y0}, {x1 - x0, y1 - y0}};
}
PCG_EXPORT pcg_float PCG(CGFontGetItalicAngle)(pcg_font_ref f) {
    PCG_CALL();
    if (!f) return 0;
    hb_tag_t p = HB_TAG('p','o','s','t');
    return table16(f, p, 4, true) + table16(f, p, 6, false) / 65536.0;
}
PCG_EXPORT pcg_float PCG(CGFontGetStemV)(pcg_font_ref f) { PCG_CALL(); (void)f; return 0; }
PCG_EXPORT bool PCG(CGFontGetGlyphAdvances)(pcg_font_ref f, const uint16_t *glyphs, size_t n, int *advances) {
    PCG_CALL();
    if (!f || !glyphs || !advances) return false;
    bool ok = true;
    for (size_t i = 0; i < n; i++) {
        advances[i] = glyphs[i] < f->nglyphs ? (int)pcg_font_advance(f, glyphs[i]) : 0;
        ok &= glyphs[i] < f->nglyphs;
    }
    return ok;
}
PCG_EXPORT bool PCG(CGFontGetGlyphBBoxes)(pcg_font_ref f, const uint16_t *glyphs, size_t n, pcg_rect *boxes) {
    PCG_CALL();
    if (!f || !glyphs || !boxes) return false;
    bool ok = true;
    for (size_t i = 0; i < n; i++) {
        hb_glyph_extents_t e = {0, 0, 0, 0};
        if (glyphs[i] >= f->nglyphs || !hb_font_get_glyph_extents(f->font, glyphs[i], &e)) ok = false;
        boxes[i] = (pcg_rect){{e.x_bearing, e.y_bearing + e.height}, {e.width, -e.height}};
    }
    return ok;
}

bool pcg_font_same(struct pcg_font *a, struct pcg_font *b) {
    if (a == b) return true;
    if (a->nglyphs != b->nglyphs || a->upem != b->upem || a->index != b->index) return false;
    hb_blob_t *x = hb_face_reference_blob(a->face), *y = hb_face_reference_blob(b->face);
    unsigned n, m, na = 0, nb = 0;
    const char *p = hb_blob_get_data(x, &n), *q = hb_blob_get_data(y, &m);
    bool same = n == m && (p == q || !memcmp(p, q, n));
    const int *u = hb_font_get_var_coords_normalized(a->font, &na), *v = hb_font_get_var_coords_normalized(b->font, &nb);
    same = same && na == nb && (!na || !memcmp(u, v, na * sizeof *u));
    hb_blob_destroy(x); hb_blob_destroy(y);
    return same;
}

/* ---- outlines ---- */
struct pen { pcg_affine m; pcg_path_ref path; double *pt; size_t n, cap; size_t *end; size_t ne, ecap; double sx, sy, cx, cy; };
static void put(struct pen *p, double x, double y) {
    if (p->n == p->cap) {
        size_t c = p->cap ? p->cap * 2 : 256;
        double *d = realloc(p->pt, c * 2 * sizeof *d);
        if (!d) return;
        p->pt = d; p->cap = c;
    }
    p->pt[2 * p->n] = x; p->pt[2 * p->n + 1] = y; p->n++;
}
#define TX(p, x, y) ((p)->m.a * (x) + (p)->m.c * (y) + (p)->m.tx)
#define TY(p, x, y) ((p)->m.b * (x) + (p)->m.d * (y) + (p)->m.ty)
static void end_contour(struct pen *p) {
    size_t from = p->ne ? p->end[p->ne - 1] : 0;
    if (p->n == from) return;
    if (p->ne == p->ecap) {
        size_t c = p->ecap ? p->ecap * 2 : 16;
        size_t *d = realloc(p->end, c * sizeof *d);
        if (!d) return;
        p->end = d; p->ecap = c;
    }
    p->end[p->ne++] = p->n;
}
/* flattening: points in device space */
static void f_move(hb_draw_funcs_t *u, void *d, hb_draw_state_t *s, float x, float y, void *a) {
    (void)u; (void)s; (void)a; struct pen *p = d; end_contour(p);
    p->cx = TX(p, x, y); p->cy = TY(p, x, y); put(p, p->cx, p->cy);
}
static void f_line(hb_draw_funcs_t *u, void *d, hb_draw_state_t *s, float x, float y, void *a) {
    (void)u; (void)s; (void)a; struct pen *p = d;
    p->cx = TX(p, x, y); p->cy = TY(p, x, y); put(p, p->cx, p->cy);
}
static void cubic(struct pen *p, double x1, double y1, double x2, double y2, double x3, double y3) {
    double x0 = p->cx, y0 = p->cy;
    double dev = fabs(x0 - 2 * x1 + x2) + fabs(y0 - 2 * y1 + y2) + fabs(x1 - 2 * x2 + x3) + fabs(y1 - 2 * y2 + y3);
    int n = 1 + (int)sqrt(dev * 8); if (n > 64) n = 64;
    for (int i = 1; i <= n; i++) {
        double t = (double)i / n, v = 1 - t;
        put(p, v * v * v * x0 + 3 * v * v * t * x1 + 3 * v * t * t * x2 + t * t * t * x3, v * v * v * y0 + 3 * v * v * t * y1 + 3 * v * t * t * y2 + t * t * t * y3);
    }
    p->cx = x3; p->cy = y3;
}
static void f_quad(hb_draw_funcs_t *u, void *d, hb_draw_state_t *s, float cx, float cy, float x, float y, void *a) {
    (void)u; (void)s; (void)a; struct pen *p = d;
    double qx = TX(p, cx, cy), qy = TY(p, cx, cy), ex = TX(p, x, y), ey = TY(p, x, y);
    cubic(p, p->cx + 2.0 / 3 * (qx - p->cx), p->cy + 2.0 / 3 * (qy - p->cy), ex + 2.0 / 3 * (qx - ex), ey + 2.0 / 3 * (qy - ey), ex, ey);
}
static void f_cubic(hb_draw_funcs_t *u, void *d, hb_draw_state_t *s, float x1, float y1, float x2, float y2, float x, float y, void *a) {
    (void)u; (void)s; (void)a; struct pen *p = d;
    cubic(p, TX(p, x1, y1), TY(p, x1, y1), TX(p, x2, y2), TY(p, x2, y2), TX(p, x, y), TY(p, x, y));
}
/* with curves: straight into a CGPath */
static void p_move(hb_draw_funcs_t *u, void *d, hb_draw_state_t *s, float x, float y, void *a) {
    (void)u; (void)s; (void)a; struct pen *p = d; PCG(CGPathMoveToPoint)(p->path, &p->m, x, y);
}
static void p_line(hb_draw_funcs_t *u, void *d, hb_draw_state_t *s, float x, float y, void *a) {
    (void)u; (void)s; (void)a; struct pen *p = d; PCG(CGPathAddLineToPoint)(p->path, &p->m, x, y);
}
static void p_quad(hb_draw_funcs_t *u, void *d, hb_draw_state_t *s, float cx, float cy, float x, float y, void *a) {
    (void)u; (void)s; (void)a; struct pen *p = d; PCG(CGPathAddQuadCurveToPoint)(p->path, &p->m, cx, cy, x, y);
}
static void p_cubic(hb_draw_funcs_t *u, void *d, hb_draw_state_t *s, float x1, float y1, float x2, float y2, float x, float y, void *a) {
    (void)u; (void)s; (void)a; struct pen *p = d; PCG(CGPathAddCurveToPoint)(p->path, &p->m, x1, y1, x2, y2, x, y);
}
static void p_close(hb_draw_funcs_t *u, void *d, hb_draw_state_t *s, void *a) {
    (void)u; (void)s; (void)a; struct pen *p = d; PCG(CGPathCloseSubpath)(p->path);
}
static hb_draw_funcs_t *funcs(bool flat) {
    static hb_draw_funcs_t *made[2];
    if (!made[flat]) {
        hb_draw_funcs_t *f = hb_draw_funcs_create();
        hb_draw_funcs_set_move_to_func(f, flat ? f_move : p_move, NULL, NULL);
        hb_draw_funcs_set_line_to_func(f, flat ? f_line : p_line, NULL, NULL);
        hb_draw_funcs_set_quadratic_to_func(f, flat ? f_quad : p_quad, NULL, NULL);
        hb_draw_funcs_set_cubic_to_func(f, flat ? f_cubic : p_cubic, NULL, NULL);
        if (!flat) hb_draw_funcs_set_close_path_func(f, p_close, NULL, NULL);
        hb_draw_funcs_make_immutable(f);
        made[flat] = f;
    }
    return made[flat];
}
void pcg_font_outline(struct pcg_font *f, unsigned glyph, pcg_affine m, pcg_path_ref path) {
    struct pen p = {.m = m, .path = path};
    hb_font_draw_glyph(f->font, glyph, funcs(false), &p);
}
/* Minkowski sum with the rectangle: every edge moves to the rectangle's corner furthest along its outward normal, and
 * a convex vertex walks round the rectangle from one corner to the next. */
void pcg_font_outline_dilated(struct pcg_font *f, unsigned glyph, pcg_affine m, double dx, double dy, pcg_path_ref path) {
    struct pen p = {.m = m};
    hb_font_draw_glyph(f->font, glyph, funcs(true), &p);
    end_contour(&p);
    double area = 0;
    for (size_t k = 0, from = 0; k < p.ne; from = p.end[k++])
        for (size_t i = from; i < p.end[k]; i++) {
            size_t j = i + 1 < p.end[k] ? i + 1 : from;
            area += p.pt[2 * i] * p.pt[2 * j + 1] - p.pt[2 * j] * p.pt[2 * i + 1];
        }
    double out = area >= 0 ? 1 : -1; /* the outward normal of an outer contour is (dy, -dx) * out */
    /* corners of the rectangle, in the order of rising angle in (x, y) */
    const double cx[4] = {dx, -dx, -dx, dx}, cy[4] = {0, 0, -dy, -dy};
    for (size_t k = 0, from = 0; k < p.ne; from = p.end[k++]) {
        size_t cnt = p.end[k] - from, n = 0;
        double *q = malloc(cnt * 2 * sizeof *q);
        if (!q) break;
        for (size_t i = from; i < p.end[k]; i++)
            if (!n || fabs(p.pt[2 * i] - q[2 * n - 2]) > 1e-9 || fabs(p.pt[2 * i + 1] - q[2 * n - 1]) > 1e-9) { q[2 * n] = p.pt[2 * i]; q[2 * n + 1] = p.pt[2 * i + 1]; n++; }
        if (n > 1 && fabs(q[0] - q[2 * n - 2]) < 1e-9 && fabs(q[1] - q[2 * n - 1]) < 1e-9) n--;
        if (n < 3) { free(q); continue; }
        /* the corner that supports edge i; a normal along an axis takes the corner next to the other edge's */
        #define EDGE(i, ex, ey) double ex = q[2 * (((i) + 1) % n)] - q[2 * (i)], ey = q[2 * (((i) + 1) % n) + 1] - q[2 * (i) + 1]
        #define CORNER(nx, ny) ((ny) > 0 ? (nx) > 0 ? 0 : 1 : (nx) > 0 ? 3 : 2)
        bool first = true;
        for (size_t i = 0; i < n; i++) {
            EDGE(i, ex, ey);
            EDGE((i + n - 1) % n, px, py);
            int now = CORNER(ey * out, -ex * out), before = CORNER(py * out, -px * out);
            double vx = q[2 * i], vy = q[2 * i + 1], turn = (px * ey - py * ex) * out;
            if (first) { PCG(CGPathMoveToPoint)(path, NULL, vx + cx[before], vy + cy[before]); first = false; }
            else PCG(CGPathAddLineToPoint)(path, NULL, vx + cx[before], vy + cy[before]);
            if (turn > 0) /* convex: round the rectangle the way the contour turns */
                for (int c = before; c != now;) {
                    c = (c + (out > 0 ? 1 : 3)) % 4;
                    PCG(CGPathAddLineToPoint)(path, NULL, vx + cx[c], vy + cy[c]);
                }
            else PCG(CGPathAddLineToPoint)(path, NULL, vx + cx[now], vy + cy[now]);
        }
        EDGE(n - 1, lx, ly);
        int last = CORNER(ly * out, -lx * out);
        PCG(CGPathAddLineToPoint)(path, NULL, q[0] + cx[last], q[1] + cy[last]);
        PCG(CGPathCloseSubpath)(path);
        free(q);
        #undef EDGE
        #undef CORNER
    }
    free(p.pt); free(p.end);
}

/* ---- what takes or gives CoreFoundation objects ---- */
#ifdef PCG_USE_CF
#ifndef PCG_PREFIX
#define VKEY(n) PCG_EXPORT const CFStringRef n = CFSTR(#n);
VKEY(kCGFontVariationAxisName) VKEY(kCGFontVariationAxisMinValue) VKEY(kCGFontVariationAxisMaxValue) VKEY(kCGFontVariationAxisDefaultValue)
#endif
static CFStringRef ot_name(struct pcg_font *f, hb_ot_name_id_t id) {
    char name[512];
    unsigned len = sizeof name;
    if (!f || !hb_ot_name_get_utf8(f->face, id, hb_language_from_string("en", -1), &len, name)) return NULL;
    return CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
}
PCG_EXPORT pcg_font_ref PCG(CGFontCreateWithFontName)(pcg_cf name) {
    PCG_CALL();
    char buf[256];
    return name && CFStringGetCString((CFStringRef)name, buf, sizeof buf, kCFStringEncodingUTF8) ? font_named(buf) : NULL;
}
PCG_EXPORT pcg_cf PCG(CGFontCopyPostScriptName)(pcg_font_ref f) { PCG_CALL(); return ot_name(f, HB_OT_NAME_ID_POSTSCRIPT_NAME); }
PCG_EXPORT pcg_cf PCG(CGFontCopyFullName)(pcg_font_ref f) { PCG_CALL(); return ot_name(f, HB_OT_NAME_ID_FULL_NAME); }
PCG_EXPORT pcg_cf PCG(CGFontCopyGlyphNameForGlyph)(pcg_font_ref f, uint16_t g) {
    PCG_CALL();
    char name[128];
    if (!f || !hb_font_get_glyph_name(f->font, g, name, sizeof name)) return NULL;
    return CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
}
PCG_EXPORT uint16_t PCG(CGFontGetGlyphWithGlyphName)(pcg_font_ref f, pcg_cf name) {
    PCG_CALL();
    char buf[128];
    hb_codepoint_t g = 0;
    if (!f || !name || !CFStringGetCString((CFStringRef)name, buf, sizeof buf, kCFStringEncodingUTF8)) return 0;
    return hb_font_get_glyph_from_name(f->font, buf, -1, &g) ? (uint16_t)g : 0;
}
/* an array of tag values, not objects */
PCG_EXPORT pcg_cf PCG(CGFontCopyTableTags)(pcg_font_ref f) {
    PCG_CALL();
    if (!f) return NULL;
    CFMutableArrayRef a = CFArrayCreateMutable(NULL, 0, NULL);
    hb_tag_t tags[128];
    unsigned n = 128;
    hb_face_get_table_tags(f->face, 0, &n, tags);
    for (unsigned i = 0; i < n; i++) CFArrayAppendValue(a, (const void *)(uintptr_t)tags[i]);
    return a;
}
PCG_EXPORT pcg_cf PCG(CGFontCopyTableForTag)(pcg_font_ref f, uint32_t tag) {
    PCG_CALL();
    if (!f) return NULL;
    hb_blob_t *b = hb_face_reference_table(f->face, tag);
    unsigned n;
    const char *p = hb_blob_get_data(b, &n);
    CFDataRef d = n ? CFDataCreate(NULL, (const UInt8 *)p, n) : NULL;
    hb_blob_destroy(b);
    return d;
}
static unsigned axes_of(struct pcg_font *f, hb_ot_var_axis_info_t *a, unsigned max) {
    if (!f) return 0;
    unsigned n = max;
    hb_ot_var_get_axis_infos(f->face, 0, &n, a);
    return n;
}
PCG_EXPORT pcg_cf PCG(CGFontCopyVariationAxes)(pcg_font_ref f) {
    PCG_CALL();
    hb_ot_var_axis_info_t a[64];
    unsigned n = axes_of(f, a, 64);
    if (!n) return NULL;
    CFMutableArrayRef out = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
    for (unsigned i = 0; i < n; i++) {
        CFStringRef name = ot_name(f, a[i].name_id);
        double v[3] = {a[i].min_value, a[i].max_value, a[i].default_value};
        const void *k[4] = {CFSTR("kCGFontVariationAxisName"), CFSTR("kCGFontVariationAxisMinValue"), CFSTR("kCGFontVariationAxisMaxValue"), CFSTR("kCGFontVariationAxisDefaultValue")};
        const void *val[4] = {name ? name : CFSTR("")};
        for (int j = 0; j < 3; j++) val[j + 1] = CFNumberCreate(NULL, kCFNumberDoubleType, &v[j]);
        CFDictionaryRef d = CFDictionaryCreate(NULL, k, val, 4, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFArrayAppendValue(out, d);
        CFRelease(d);
        for (int j = 1; j < 4; j++) CFRelease(val[j]);
        if (name) CFRelease(name);
    }
    return out;
}
PCG_EXPORT pcg_cf PCG(CGFontCopyVariations)(pcg_font_ref f) {
    PCG_CALL();
    hb_ot_var_axis_info_t a[64];
    unsigned n = axes_of(f, a, 64), nc = 0;
    if (!n) return NULL;
    const float *c = hb_font_get_var_coords_design(f->font, &nc);
    CFMutableDictionaryRef d = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    for (unsigned i = 0; i < n; i++) {
        CFStringRef name = ot_name(f, a[i].name_id);
        double v = i < nc ? c[i] : a[i].default_value;
        CFNumberRef num = CFNumberCreate(NULL, kCFNumberDoubleType, &v);
        if (name) { CFDictionarySetValue(d, name, num); CFRelease(name); }
        CFRelease(num);
    }
    return d;
}
PCG_EXPORT pcg_font_ref PCG(CGFontCreateCopyWithVariations)(pcg_font_ref f, pcg_cf variations) {
    PCG_CALL();
    if (!f) return NULL;
    hb_ot_var_axis_info_t a[64];
    unsigned n = axes_of(f, a, 64), nc = 0;
    float coords[64];
    const float *c = hb_font_get_var_coords_design(f->font, &nc);
    for (unsigned i = 0; i < n; i++) {
        coords[i] = i < nc ? c[i] : a[i].default_value;
        CFStringRef name = ot_name(f, a[i].name_id);
        CFNumberRef v = name && variations ? CFDictionaryGetValue((CFDictionaryRef)variations, name) : NULL;
        double x;
        if (v && CFNumberGetValue(v, kCFNumberDoubleType, &x)) coords[i] = (float)fmin(fmax(x, a[i].min_value), a[i].max_value);
        if (name) CFRelease(name);
    }
    struct pcg_font *copy = pcg_font_new(hb_face_reference(f->face));
    if (copy) { copy->index = f->index; if (n) hb_font_set_var_coords_design(copy->font, coords, n); }
    return copy;
}
#else /* no CoreFoundation: these take and give CF objects */
PCG_EXPORT pcg_font_ref PCG(CGFontCreateWithFontName)(pcg_cf name) { PCG_CALL(); (void)name; return NULL; }
PCG_EXPORT pcg_cf PCG(CGFontCopyPostScriptName)(pcg_font_ref f) { PCG_CALL(); (void)f; return NULL; }
PCG_EXPORT pcg_cf PCG(CGFontCopyFullName)(pcg_font_ref f) { PCG_CALL(); (void)f; return NULL; }
PCG_EXPORT pcg_cf PCG(CGFontCopyGlyphNameForGlyph)(pcg_font_ref f, uint16_t g) { PCG_CALL(); (void)f; (void)g; return NULL; }
PCG_EXPORT uint16_t PCG(CGFontGetGlyphWithGlyphName)(pcg_font_ref f, pcg_cf name) { PCG_CALL(); (void)f; (void)name; return 0; }
PCG_EXPORT pcg_cf PCG(CGFontCopyTableTags)(pcg_font_ref f) { PCG_CALL(); (void)f; return NULL; }
PCG_EXPORT pcg_cf PCG(CGFontCopyTableForTag)(pcg_font_ref f, uint32_t tag) { PCG_CALL(); (void)f; (void)tag; return NULL; }
PCG_EXPORT pcg_cf PCG(CGFontCopyVariationAxes)(pcg_font_ref f) { PCG_CALL(); (void)f; return NULL; }
PCG_EXPORT pcg_cf PCG(CGFontCopyVariations)(pcg_font_ref f) { PCG_CALL(); (void)f; return NULL; }
PCG_EXPORT pcg_font_ref PCG(CGFontCreateCopyWithVariations)(pcg_font_ref f, pcg_cf v) { PCG_CALL(); (void)f; (void)v; return NULL; }
#endif
