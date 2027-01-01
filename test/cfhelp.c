/* CoreFoundation access for the test, kept out of the test's own translation unit (which defines the CG types
 * itself when it is not built against Apple's headers).  Without CF every function answers "n/a". */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(PCG_APPLE_TEST) || defined(PCG_HAVE_CF)
#include <CoreFoundation/CoreFoundation.h>
int th_have_cf(void) { return 1; }
const void *th_str(const char *s) { return CFStringCreateWithCString(NULL, s, kCFStringEncodingUTF8); }
void th_free(const void *o) { if (o) CFRelease(o); }
const char *th_cstr(const void *s, char *buf, size_t n) {
    if (!s) return "NULL";
    if (!CFStringGetCString((CFStringRef)s, buf, (CFIndex)n, kCFStringEncodingUTF8)) return "?";
    return buf;
}
unsigned long th_typeid(const void *o) { return (unsigned long)CFGetTypeID(o); }
long th_retaincount(const void *o) { return (long)CFGetRetainCount(o); }
void th_retain(const void *o) { CFRetain(o); }
int th_equal(const void *a, const void *b) { return CFEqual(a, b); }
long th_datalen(const void *d) { return d ? (long)CFDataGetLength(d) : -1; }
const unsigned char *th_databytes(const void *d) { return CFDataGetBytePtr(d); }
const void *th_cfdata(const unsigned char *b, long n) { return CFDataCreate(NULL, b, n); }
/* "key=value ..." with numbers as doubles; a value that is not a number stays a string */
const void *th_dict(const char *spec) {
    CFMutableDictionaryRef d = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    char buf[256], *save = NULL; snprintf(buf, sizeof buf, "%s", spec);
    for (char *t = strtok_r(buf, " ", &save); t; t = strtok_r(NULL, " ", &save)) {
        char *eq = strchr(t, '='); if (!eq) continue; *eq = 0;
        CFStringRef k = CFStringCreateWithCString(NULL, t, kCFStringEncodingUTF8);
        char *end; double x = strtod(eq + 1, &end);
        CFTypeRef v = *end ? (CFTypeRef)CFStringCreateWithCString(NULL, eq + 1, kCFStringEncodingUTF8) : (CFTypeRef)CFNumberCreate(NULL, kCFNumberDoubleType, &x);
        CFDictionarySetValue(d, k, v); CFRelease(k); CFRelease(v);
    }
    return d;
}
/* sorted "key:numbertype=value" */
const char *th_dictdesc(const void *d, char *out, size_t n) {
    if (!d) return "NULL";
    const char *keys[] = {"Height", "Width", "X", "Y"};
    size_t o = (size_t)snprintf(out, n, "n=%ld", (long)CFDictionaryGetCount(d));
    for (int i = 0; i < 4; i++) {
        CFStringRef k = CFStringCreateWithCString(NULL, keys[i], kCFStringEncodingUTF8);
        CFTypeRef v = CFDictionaryGetValue(d, k); CFRelease(k);
        if (!v) continue;
        double x = 0; CFNumberGetValue(v, kCFNumberDoubleType, &x);
        o += (size_t)snprintf(out + o, n - o, " %s:%d=%a", keys[i], (int)CFNumberGetType(v), x);
    }
    return out;
}
double th_datetime(const void *d) { return CFDateGetAbsoluteTime((CFDateRef)d); }
long th_count(const void *a) { return a ? (long)CFArrayGetCount((CFArrayRef)a) : -1; }
const void *th_at(const void *a, long i) { return CFArrayGetValueAtIndex((CFArrayRef)a, i); }
const void *th_array(const void **v, long n) { return CFArrayCreate(NULL, v, n, &kCFTypeArrayCallBacks); }
const void *th_fileurl(const char *path) { return CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, (CFIndex)strlen(path), false); }
const void *th_mutabledata(void) { return CFDataCreateMutable(NULL, 0); }
const void *th_read(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    CFMutableDataRef d = CFDataCreateMutable(NULL, 0);
    UInt8 buf[65536]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) CFDataAppendBytes(d, buf, (CFIndex)n);
    fclose(f);
    return d;
}
const void *th_bytes(const void *p, long n) { return CFDataCreate(NULL, p, n); }
const void *th_string(const char *s) { return CFStringCreateWithCString(NULL, s, kCFStringEncodingUTF8); }
const char *th_kind(const void *p) {
    if (!p) return "null";
    CFTypeID t = CFGetTypeID(p);
    return t == CFStringGetTypeID() ? "string" : t == CFDataGetTypeID() ? "data" : t == CFDictionaryGetTypeID() ? "dict" : t == CFNumberGetTypeID() ? "number" : "other";
}
void th_drop(const void *o) { if (o) CFRelease(o); }
#else
const void *th_dict(const char *s) { (void)s; return NULL; }
const char *th_dictdesc(const void *d, char *o, size_t n) { (void)d; (void)o; (void)n; return "n/a"; }
const void *th_array(const void **v, long n) { (void)v; (void)n; return NULL; }
const void *th_fileurl(const char *p) { (void)p; return NULL; }
const void *th_mutabledata(void) { return NULL; }
int th_have_cf(void) { return 0; }
double th_datetime(const void *d) { (void)d; return 0; }
long th_count(const void *a) { (void)a; return -1; }
const void *th_at(const void *a, long i) { (void)a; (void)i; return 0; }
const void *th_at(const void *a, long i) { return CFArrayGetValueAtIndex((CFArrayRef)a, i); }
const void *th_str(const char *s) { (void)s; return NULL; }
void th_free(const void *o) { (void)o; }
const char *th_cstr(const void *s, char *buf, size_t n) { (void)s; (void)buf; (void)n; return "n/a"; }
unsigned long th_typeid(const void *o) { (void)o; return 0; }
long th_retaincount(const void *o) { (void)o; return 0; }
void th_retain(const void *o) { (void)o; }
int th_equal(const void *a, const void *b) { (void)a; (void)b; return 0; }
long th_datalen(const void *d) { (void)d; return -2; }
const unsigned char *th_databytes(const void *d) { (void)d; return 0; }
const void *th_cfdata(const unsigned char *b, long n) { (void)b; (void)n; return 0; }
const void *th_read(const char *path) { (void)path; return NULL; }
const void *th_bytes(const void *p, long n) { (void)p; (void)n; return NULL; }
const void *th_string(const char *s) { (void)s; return NULL; }
const char *th_kind(const void *p) { (void)p; return "null"; }
void th_drop(const void *o) { (void)o; }
#endif
