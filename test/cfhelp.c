/* CoreFoundation access for the test, kept out of the test's own translation unit (which defines the CG types
 * itself when it is not built against Apple's headers).  Without CF every function answers "n/a". */
#include <stddef.h>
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
#else
int th_have_cf(void) { return 0; }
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
#endif
