#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bench.h"

#define MEM_BUF_SIZE (64UL * 1024UL * 1024UL)

static char *src_buf = NULL;
static char *dst_buf = NULL;

int test_mem_setup(void) {
    src_buf = malloc(MEM_BUF_SIZE);
    dst_buf = malloc(MEM_BUF_SIZE);
    if (!src_buf || !dst_buf) {
        perror("malloc");
        free(src_buf);
        free(dst_buf);
        src_buf = NULL;
        dst_buf = NULL;
        exit(1);
    }

    /* Touch every page before timing so page faults are not measured. */
    memset(src_buf, 0xA5, MEM_BUF_SIZE);
    memset(dst_buf, 0x5A, MEM_BUF_SIZE);
    return 0;
}

void test_mem_cleanup(void) {
    free(src_buf);
    free(dst_buf);
    src_buf = NULL;
    dst_buf = NULL;
}

/* Small sizes fit in cache while big sizes go to main memory. */
static void run_memcpy(long batch, size_t size) {
    for (long i = 0; i < batch; i++) {
        memcpy(dst_buf, src_buf, size);
        /* Prevent the compiler from removing the copy when dst_buf is unread. */
        asm volatile("" : : : "memory");
    }
}

void test_memcpy_4kb(long batch) {
    run_memcpy(batch, 4UL * 1024UL);
}

void test_memcpy_16kb(long batch) {
    run_memcpy(batch, 16UL * 1024UL);
}

void test_memcpy_64kb(long batch) {
    run_memcpy(batch, 64UL * 1024UL);
}

void test_memcpy_256kb(long batch) {
    run_memcpy(batch, 256UL * 1024UL);
}

void test_memcpy_1mb(long batch) {
    run_memcpy(batch, 1024UL * 1024UL);
}

void test_memcpy_4mb(long batch) {
    run_memcpy(batch, 4UL * 1024UL * 1024UL);
}

void test_memcpy_16mb(long batch) {
    run_memcpy(batch, 16UL * 1024UL * 1024UL);
}

void test_memcpy_64mb(long batch) {
    run_memcpy(batch, 64UL * 1024UL * 1024UL);
}
