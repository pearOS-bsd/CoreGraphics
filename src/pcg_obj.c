#include "pcg_obj.h"

static struct { const char *name; void (*fin)(void *); bool (*eq)(const void *, const void *); unsigned long id; } cls[PCG_CLS_COUNT];

void pcg_obj_class(int c, const char *name, void (*fin)(void *), bool (*eq)(const void *, const void *)) {
    cls[c].name = name; cls[c].fin = fin; cls[c].eq = eq;
}

#ifdef PCG_USE_CF
#define TRAMP(n) static void fin##n(CFTypeRef o) { if (cls[n].fin) cls[n].fin((void *)o); } \
                 static Boolean eq##n(CFTypeRef a, CFTypeRef b) { return cls[n].eq ? cls[n].eq(a, b) : a == b; } \
                 static CFHashCode hash##n(CFTypeRef a) { return (CFHashCode)(uintptr_t)a >> 4; }
TRAMP(0) TRAMP(1) TRAMP(2) TRAMP(3) TRAMP(4) TRAMP(5) TRAMP(6) TRAMP(7) TRAMP(8) TRAMP(9) TRAMP(10) TRAMP(11) TRAMP(12) TRAMP(13) TRAMP(14) TRAMP(15) TRAMP(16) TRAMP(17) TRAMP(18) TRAMP(19) TRAMP(20) TRAMP(21) TRAMP(22) TRAMP(23)
static void (*const fins[])(CFTypeRef) = {fin0, fin1, fin2, fin3, fin4, fin5, fin6, fin7, fin8, fin9, fin10, fin11, fin12, fin13, fin14, fin15, fin16, fin17, fin18, fin19, fin20, fin21, fin22, fin23};
static Boolean (*const eqs[])(CFTypeRef, CFTypeRef) = {eq0, eq1, eq2, eq3, eq4, eq5, eq6, eq7, eq8, eq9, eq10, eq11, eq12, eq13, eq14, eq15, eq16, eq17, eq18, eq19, eq20, eq21, eq22, eq23};
static CFHashCode (*const hashes[])(CFTypeRef) = {hash0, hash1, hash2, hash3, hash4, hash5, hash6, hash7, hash8, hash9, hash10, hash11, hash12, hash13, hash14, hash15, hash16, hash17, hash18, hash19, hash20, hash21, hash22, hash23};

/* one trampoline a class: a class without one read past the tables */
_Static_assert(PCG_CLS_COUNT <= sizeof fins / sizeof *fins, "add trampolines");

unsigned long pcg_obj_typeid(int c) {
    if (!cls[c].id) {
        /* CF keeps the pointer, it does not copy the structure: static storage */
        static pcg_cfclass rcs[PCG_CLS_COUNT];
        pcg_cfclass *rc = &rcs[c];
        rc->version = 0; rc->className = cls[c].name; rc->finalize = fins[c]; rc->equal = eqs[c]; rc->hash = hashes[c];
        cls[c].id = pcg_cf_register(rc);
    }
    return cls[c].id;
}
void *pcg_obj_new(int c, size_t size) {
    return (void *)pcg_cf_create(kCFAllocatorDefault, pcg_obj_typeid(c), (CFIndex)(size - sizeof(pcg_cfbase)), NULL);
}
void *pcg_obj_retain(void *o) { return o ? (void *)CFRetain(o) : NULL; }
void pcg_obj_release(void *o) { if (o) CFRelease(o); }
#else
unsigned long pcg_obj_typeid(int c) { return (unsigned long)c + 1; }
struct hdr { int rc; int cls; };
void *pcg_obj_new(int c, size_t size) {
    struct hdr *h = calloc(1, size);
    if (h) { h->rc = 1; h->cls = c; }
    return h;
}
void *pcg_obj_retain(void *o) { if (o) __atomic_add_fetch(&((struct hdr *)o)->rc, 1, __ATOMIC_RELAXED); return o; }
void pcg_obj_release(void *o) {
    struct hdr *h = o;
    if (!h) return;
    if (__atomic_sub_fetch(&h->rc, 1, __ATOMIC_ACQ_REL) == 0) { if (cls[h->cls].fin) cls[h->cls].fin(o); free(o); }
}
#endif
