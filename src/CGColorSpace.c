/* CGColorSpace: device spaces and a few named spaces (no ICC data yet: components and models only). BSD-2-Clause. */
#include "pcg_cs.h"

static void cs_init(void) { pcg_obj_class(PCG_CLS_COLORSPACE, "CGColorSpace", NULL, NULL); }

static struct { const char *name; int model, ncomp; bool device; pcg_colorspace_ref obj; } table[] = {
    {"kCGColorSpaceDeviceRGB", PCG_CS_RGB, 3, true, 0},
    {"kCGColorSpaceDeviceGray", PCG_CS_GRAY, 1, true, 0},
    {"kCGColorSpaceGenericRGB", PCG_CS_RGB, 3, false, 0},
    {"kCGColorSpaceSRGB", PCG_CS_RGB, 3, false, 0},
    {"kCGColorSpaceGenericGray", PCG_CS_GRAY, 1, false, 0},
    {"kCGColorSpaceGenericGrayGamma2_2", PCG_CS_GRAY, 1, false, 0},
    {"kCGColorSpaceDisplayP3", PCG_CS_RGB, 3, false, 0},
    {"kCGColorSpaceGenericRGBLinear", PCG_CS_RGB, 3, false, 0},
    {"kCGColorSpaceLinearSRGB", PCG_CS_RGB, 3, false, 0},
    {"kCGColorSpaceExtendedSRGB", PCG_CS_RGB, 3, false, 0},
    {"kCGColorSpaceGenericCMYK", PCG_CS_CMYK, 4, false, 0},
    {"kCGColorSpaceDeviceCMYK", PCG_CS_CMYK, 4, true, 0},
};
#define NCS ((int)(sizeof table / sizeof *table))

pcg_colorspace_ref pcg_cs_named(const char *name) {
    cs_init();
    for (int i = 0; i < NCS; i++)
        if (!strcmp(table[i].name, name)) {
            if (!table[i].obj) {
                struct pcg_colorspace *c = pcg_obj_new(PCG_CLS_COLORSPACE, sizeof *c);
                c->model = table[i].model; c->ncomp = table[i].ncomp; c->name = table[i].name; c->device = table[i].device;
                table[i].obj = c; /* kept for the life of the process */
            }
            return table[i].obj;
        }
    return NULL;
}
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateDeviceRGB)(void) { PCG_CALL(); return pcg_obj_retain(pcg_cs_named("kCGColorSpaceDeviceRGB")); }
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateDeviceGray)(void) { PCG_CALL(); return pcg_obj_retain(pcg_cs_named("kCGColorSpaceDeviceGray")); }
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateDeviceCMYK)(void) { PCG_CALL(); return pcg_obj_retain(pcg_cs_named("kCGColorSpaceDeviceCMYK")); }
PCG_EXPORT size_t PCG(CGColorSpaceGetNumberOfComponents)(pcg_colorspace_ref cs) { PCG_CALL(); return (size_t)cs->ncomp; }
PCG_EXPORT int PCG(CGColorSpaceGetModel)(pcg_colorspace_ref cs) { PCG_CALL(); return cs->model == PCG_CS_RGB ? 1 : cs->model == PCG_CS_GRAY ? 0 : 2; }
PCG_EXPORT void PCG(CGColorSpaceRelease)(pcg_colorspace_ref cs) { PCG_CALL(); pcg_obj_release(cs); }
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceRetain)(pcg_colorspace_ref cs) { PCG_CALL(); return pcg_obj_retain(cs); }
PCG_EXPORT unsigned long PCG(CGColorSpaceGetTypeID)(void) { PCG_CALL(); cs_init(); return pcg_obj_typeid(PCG_CLS_COLORSPACE); }
#ifdef PCG_USE_CF
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateWithName)(pcg_cf name) {
    PCG_CALL();
    char buf[96];
    if (!name || !CFStringGetCString((CFStringRef)name, buf, sizeof buf, kCFStringEncodingUTF8)) return NULL;
    pcg_colorspace_ref c = pcg_cs_named(buf);
    if (c && c->device) return NULL;
    return pcg_obj_retain(c);
}
PCG_EXPORT pcg_cf PCG(CGColorSpaceGetName)(pcg_colorspace_ref cs) {
    PCG_CALL();
    if (cs->device) return NULL;
    struct pcg_colorspace *m = (struct pcg_colorspace *)cs;
    if (!m->namestr) m->namestr = CFStringCreateWithCString(NULL, cs->name, kCFStringEncodingUTF8); /* borrowed by callers, as Apple's */
    return m->namestr;
}
#else /* no CoreFoundation: names are CFStrings, so these cannot work */
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateWithName)(pcg_cf name) { PCG_CALL(); (void)name; return NULL; }
PCG_EXPORT pcg_cf PCG(CGColorSpaceGetName)(pcg_colorspace_ref cs) { PCG_CALL(); (void)cs; return NULL; }
#endif
