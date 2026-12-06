#define _GNU_SOURCE
#include <sys/syscall.h>
#include <unistd.h>
#include "bench.h"

/* Prevent inlining and pure optimization so every loop iteration calls this function. */
__attribute__((noinline))
static void noop_call(void) {
    asm volatile("" : : : "memory");
}

void test_fn_call(long batch) {
    for (long i = 0; i < batch; i++) {
        noop_call();
        /* Memory clobber keeps the loop body and call ordering intact. */
        asm volatile("" : : : "memory");
    }
}

void test_syscall_getpid(long batch) {
    for (long i = 0; i < batch; i++) {
        (void)syscall(SYS_getpid);
    }
}
