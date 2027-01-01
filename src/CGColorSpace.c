/* CGColorSpace: device spaces and a few named spaces (no ICC data yet: components and models only). BSD-2-Clause. */
#include "pcg_cs.h"

static void cs_fin(void *o) { struct pcg_colorspace *c = o; pcg_obj_release(c->under); free(c->table); pcg_profile_free(c->prof); }
static void cs_init(void) { pcg_obj_class(PCG_CLS_COLORSPACE, "CGColorSpace", cs_fin, NULL); }
void pcg_cs_class(void) { cs_init(); }
const char *pcg_cs_name_of(pcg_colorspace_ref cs) { return cs->name; }
pcg_colorspace_ref pcg_cs_new(int model, int ncomp, const char *name, int flags) {
    cs_init();
    struct pcg_colorspace *c = pcg_obj_new(PCG_CLS_COLORSPACE, sizeof *c);
    if (c) { c->model = model; c->ncomp = ncomp; c->name = name; c->flags = flags; }
    return c;
}

static struct { const char *name; int model, ncomp; bool device; int flags; pcg_colorspace_ref obj; } table[] = { /* flags as macOS 26.7.2 answers */
    {"kCGColorSpaceDeviceRGB", PCG_CS_RGB, 3, true, 0, 0},
    {"kCGColorSpaceDeviceGray", PCG_CS_GRAY, 1, true, 0, 0},
    {"kCGColorSpaceDeviceCMYK", PCG_CS_CMYK, 4, true, 0, 0},
    {"kCGColorSpaceGenericRGB", PCG_CS_RGB, 3, false, 0, 0},
    {"kCGColorSpaceSRGB", PCG_CS_RGB, 3, false, 0, 0},
    {"kCGColorSpaceGenericGray", PCG_CS_GRAY, 1, false, 0, 0},
    {"kCGColorSpaceGenericGrayGamma2_2", PCG_CS_GRAY, 1, false, 0, 0},
    {"kCGColorSpaceDisplayP3", PCG_CS_RGB, 3, false, PCG_CSF_WIDE, 0},
    {"kCGColorSpaceGenericRGBLinear", PCG_CS_RGB, 3, false, 0, 0},
    {"kCGColorSpaceLinearSRGB", PCG_CS_RGB, 3, false, 0, 0},
    {"kCGColorSpaceExtendedSRGB", PCG_CS_RGB, 3, false, PCG_CSF_WIDE | PCG_CSF_EXTENDED, 0},
    {"kCGColorSpaceExtendedLinearSRGB", PCG_CS_RGB, 3, false, PCG_CSF_WIDE | PCG_CSF_EXTENDED, 0},
    {"kCGColorSpaceExtendedDisplayP3", PCG_CS_RGB, 3, false, PCG_CSF_WIDE | PCG_CSF_EXTENDED, 0},
    {"kCGColorSpaceExtendedGray", PCG_CS_GRAY, 1, false, PCG_CSF_EXTENDED, 0},
    {"kCGColorSpaceExtendedLinearGray", PCG_CS_GRAY, 1, false, PCG_CSF_EXTENDED, 0},
    {"kCGColorSpaceLinearGray", PCG_CS_GRAY, 1, false, 0, 0},
    {"kCGColorSpaceGenericCMYK", PCG_CS_CMYK, 4, false, 0, 0},
    {"kCGColorSpaceITUR_2020", PCG_CS_RGB, 3, false, PCG_CSF_WIDE, 0},
    {"kCGColorSpaceITUR_2100_PQ", PCG_CS_RGB, 3, false, PCG_CSF_WIDE | PCG_CSF_PQ, 0},
    {"kCGColorSpaceITUR_2100_HLG", PCG_CS_RGB, 3, false, PCG_CSF_WIDE | PCG_CSF_HLG, 0},
    {"kCGColorSpaceDisplayP3_PQ", PCG_CS_RGB, 3, false, PCG_CSF_WIDE | PCG_CSF_PQ, 0},
    {"kCGColorSpaceDisplayP3_HLG", PCG_CS_RGB, 3, false, PCG_CSF_WIDE | PCG_CSF_HLG, 0},
    {"kCGColorSpaceAdobeRGB1998", PCG_CS_RGB, 3, false, PCG_CSF_WIDE, 0},
    {"kCGColorSpaceLinearDisplayP3", PCG_CS_RGB, 3, false, PCG_CSF_WIDE, 0},
    {"kCGColorSpaceExtendedLinearDisplayP3", PCG_CS_RGB, 3, false, PCG_CSF_WIDE | PCG_CSF_EXTENDED, 0},
    {"kCGColorSpaceGenericLab", PCG_CS_LAB, 3, false, 0, 0},
    {"kCGColorSpaceACESCGLinear", PCG_CS_RGB, 3, false, PCG_CSF_WIDE, 0},
    {"kCGColorSpaceGenericXYZ", PCG_CS_XYZ, 3, false, PCG_CSF_EXTENDED, 0},
    {"kCGColorSpaceDCIP3", PCG_CS_RGB, 3, false, PCG_CSF_WIDE, 0},
    {"kCGColorSpaceROMMRGB", PCG_CS_RGB, 3, false, PCG_CSF_WIDE, 0},
};
#define NCS ((int)(sizeof table / sizeof *table))

pcg_colorspace_ref pcg_cs_named(const char *name) {
    cs_init();
    for (int i = 0; i < NCS; i++)
        if (!strcmp(table[i].name, name)) {
            if (!table[i].obj) {
                struct pcg_colorspace *c = pcg_obj_new(PCG_CLS_COLORSPACE, sizeof *c);
                c->model = table[i].model; c->ncomp = table[i].ncomp; c->name = table[i].name; c->device = table[i].device; c->flags = table[i].flags;
                table[i].obj = c; /* kept for the life of the process */
            }
            return table[i].obj;
        }
    return NULL;
}
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateDeviceRGB)(void) { PCG_CALL(); return pcg_obj_retain(pcg_cs_named("kCGColorSpaceDeviceRGB")); }
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateDeviceGray)(void) { PCG_CALL(); return pcg_obj_retain(pcg_cs_named("kCGColorSpaceDeviceGray")); }
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateDeviceCMYK)(void) { PCG_CALL(); return pcg_obj_retain(pcg_cs_named("kCGColorSpaceDeviceCMYK")); }
PCG_EXPORT size_t PCG(CGColorSpaceGetNumberOfComponents)(pcg_colorspace_ref cs) { PCG_CALL(); if (!cs) return 0; return (size_t)cs->ncomp; }
PCG_EXPORT int PCG(CGColorSpaceGetModel)(pcg_colorspace_ref cs) { PCG_CALL(); if (!cs) return -1; static const int m[] = {-1, 1, 0, 2, 3, 7, 5, 6}; /* CGColorSpaceModel of RGB, gray, CMYK, Lab, XYZ, indexed, pattern */
    return m[cs->model]; }
PCG_EXPORT void PCG(CGColorSpaceRelease)(pcg_colorspace_ref cs) { PCG_CALL(); pcg_obj_release(cs); }
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceRetain)(pcg_colorspace_ref cs) { PCG_CALL(); return pcg_obj_retain(cs); }
PCG_EXPORT unsigned long PCG(CGColorSpaceGetTypeID)(void) { PCG_CALL(); cs_init(); return pcg_obj_typeid(PCG_CLS_COLORSPACE); }
#ifdef PCG_USE_CF
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateWithName)(pcg_cf name) {
    PCG_CALL();
    char buf[96];
    if (!name || !CFStringGetCString((CFStringRef)name, buf, sizeof buf, kCFStringEncodingUTF8)) return NULL;
    pcg_colorspace_ref c = pcg_cs_named(buf);
    return pcg_obj_retain(c);
}
PCG_EXPORT pcg_cf PCG(CGColorSpaceGetName)(pcg_colorspace_ref cs) {
    PCG_CALL();
    struct pcg_colorspace *m = (struct pcg_colorspace *)cs;
    if (!cs || !cs->name[0]) return NULL;
    if (!m->namestr) m->namestr = CFStringCreateWithCString(NULL, cs->name, kCFStringEncodingUTF8); /* borrowed by callers, as Apple's */
    return m->namestr;
}
#else /* no CoreFoundation: names are CFStrings, so these cannot work */
PCG_EXPORT pcg_colorspace_ref PCG(CGColorSpaceCreateWithName)(pcg_cf name) { PCG_CALL(); (void)name; return NULL; }
PCG_EXPORT pcg_cf PCG(CGColorSpaceGetName)(pcg_colorspace_ref cs) { PCG_CALL(); (void)cs; return NULL; }
#endif

/* the exported name constants programs link to */
#if defined(PCG_USE_CF) && !defined(PCG_PREFIX)
PCG_EXPORT const CFStringRef kCGColorSpaceGenericRGB = CFSTR("kCGColorSpaceGenericRGB");
PCG_EXPORT const CFStringRef kCGColorSpaceSRGB = CFSTR("kCGColorSpaceSRGB");
PCG_EXPORT const CFStringRef kCGColorSpaceGenericGray = CFSTR("kCGColorSpaceGenericGray");
PCG_EXPORT const CFStringRef kCGColorSpaceGenericGrayGamma2_2 = CFSTR("kCGColorSpaceGenericGrayGamma2_2");
PCG_EXPORT const CFStringRef kCGColorSpaceDisplayP3 = CFSTR("kCGColorSpaceDisplayP3");
PCG_EXPORT const CFStringRef kCGColorSpaceGenericRGBLinear = CFSTR("kCGColorSpaceGenericRGBLinear");
PCG_EXPORT const CFStringRef kCGColorSpaceLinearSRGB = CFSTR("kCGColorSpaceLinearSRGB");
PCG_EXPORT const CFStringRef kCGColorSpaceExtendedSRGB = CFSTR("kCGColorSpaceExtendedSRGB");
PCG_EXPORT const CFStringRef kCGColorSpaceExtendedLinearSRGB = CFSTR("kCGColorSpaceExtendedLinearSRGB");
PCG_EXPORT const CFStringRef kCGColorSpaceExtendedDisplayP3 = CFSTR("kCGColorSpaceExtendedDisplayP3");
PCG_EXPORT const CFStringRef kCGColorSpaceExtendedGray = CFSTR("kCGColorSpaceExtendedGray");
PCG_EXPORT const CFStringRef kCGColorSpaceExtendedLinearGray = CFSTR("kCGColorSpaceExtendedLinearGray");
PCG_EXPORT const CFStringRef kCGColorSpaceLinearGray = CFSTR("kCGColorSpaceLinearGray");
PCG_EXPORT const CFStringRef kCGColorSpaceGenericCMYK = CFSTR("kCGColorSpaceGenericCMYK");
PCG_EXPORT const CFStringRef kCGColorSpaceITUR_2020 = CFSTR("kCGColorSpaceITUR_2020");
PCG_EXPORT const CFStringRef kCGColorSpaceITUR_2100_PQ = CFSTR("kCGColorSpaceITUR_2100_PQ");
PCG_EXPORT const CFStringRef kCGColorSpaceITUR_2100_HLG = CFSTR("kCGColorSpaceITUR_2100_HLG");
PCG_EXPORT const CFStringRef kCGColorSpaceDisplayP3_PQ = CFSTR("kCGColorSpaceDisplayP3_PQ");
PCG_EXPORT const CFStringRef kCGColorSpaceDisplayP3_HLG = CFSTR("kCGColorSpaceDisplayP3_HLG");
PCG_EXPORT const CFStringRef kCGColorSpaceAdobeRGB1998 = CFSTR("kCGColorSpaceAdobeRGB1998");
PCG_EXPORT const CFStringRef kCGColorSpaceGenericLab = CFSTR("kCGColorSpaceGenericLab");
PCG_EXPORT const CFStringRef kCGColorSpaceACESCGLinear = CFSTR("kCGColorSpaceACESCGLinear");
PCG_EXPORT const CFStringRef kCGColorSpaceGenericXYZ = CFSTR("kCGColorSpaceGenericXYZ");
PCG_EXPORT const CFStringRef kCGColorSpaceDCIP3 = CFSTR("kCGColorSpaceDCIP3");
PCG_EXPORT const CFStringRef kCGColorSpaceROMMRGB = CFSTR("kCGColorSpaceROMMRGB");
#endif
