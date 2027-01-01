/* getters of NULL.  Included by slice_test.c.  BSD-2-Clause. */
#include <sys/wait.h>
#include <unistd.h>
#ifdef __APPLE__
#define NUL_SYM(n) __asm__("_" n)
#else
#define NUL_SYM(n) __asm__(n)
#endif
#include "nulls.decl.inc"
static void nulls(void) {
#define NULS(name, fmt, value) { fflush(stdout); pid_t p = fork(); if (!p) { printf("null." #name " " fmt "\n", value); fflush(stdout); _exit(0); } \
    int st = 0; waitpid(p, &st, 0); if (st) printf("null." #name " crash\n"); }
#include "nulls.inc"
#undef NULS
}
