/* macOS: what each name read from stdin is in Apple's CoreGraphics.  Output: name, then
 * "func", "str <value of the CFString variable>" or "data <first 16 bytes>". */
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <mach-o/getsect.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <stdio.h>
#include <string.h>

/* is the address in the __TEXT segment of its image (code) */
static int code(const void *p)
{
    Dl_info info;
    unsigned long size = 0;
    if (!dladdr(p, &info)) return 0;
    const uint8_t *text = getsegmentdata((const struct mach_header_64 *)info.dli_fbase, "__TEXT", &size);
    return (const uint8_t *)p >= text && (const uint8_t *)p < text + size;
}

/* read 8 bytes if the address is mapped */
static int peek(const void *p, uint64_t *v)
{
    mach_vm_size_t n = 0;
    return !mach_vm_read_overwrite(mach_task_self(), (mach_vm_address_t)p, 8, (mach_vm_address_t)v, &n) && n == 8;
}

int main(void)
{
    void *cg = dlopen("/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics", RTLD_NOW);
    char name[512];
    while (fgets(name, sizeof name, stdin)) {
        name[strcspn(name, "\n")] = 0;
        void **p = dlsym(cg, name);
        if (!p) { printf("%s\tmissing\n", name); continue; }
        if (code(p)) { printf("%s\tfunc\n", name); continue; }
        char value[512];
        uint64_t isa = 0, want = 0;
        peek(CFSTR("x"), &want);
        if (name[0] == 'k' && *p && peek(*p, &isa) && isa == want
            && CFStringGetCString((CFStringRef)*p, value, sizeof value, kCFStringEncodingUTF8)) {
            printf("%s\tstr\t%s\n", name, value);
            continue;
        }
        const unsigned char *b = (const unsigned char *)p;
        printf("%s\tdata\t", name);
        for (int i = 0; i < 16; i++) printf("%02x", b[i]);
        printf("\n");
    }
    return 0;
}
