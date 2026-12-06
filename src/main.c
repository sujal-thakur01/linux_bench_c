#include <string.h>
#include "bench.h"

typedef int (*setup_fn)(void);
typedef void (*cleanup_fn)(void);

struct test_case {
    const char *name;
    setup_fn setup;
    bench_fn fn;
    cleanup_fn cleanup;
    long batch;
    int samples;
};

static const struct test_case tests[] = {
    { "fn_call", NULL, test_fn_call, NULL, 1000000L, 30 },
    { "syscall_getpid", NULL, test_syscall_getpid, NULL, 1000000L, 30 },
    { "thread_create_join", NULL, test_thread_create_join, NULL, 1L, 1000 },
    { "fork_wait", NULL, test_fork_wait, NULL, 1L, 500 },
    { "pipe_roundtrip_1cpu", test_pipe_setup_1cpu, test_pipe_roundtrip, test_pipe_cleanup, 10000L, 20 },
    { "pipe_roundtrip_2cpu", test_pipe_setup_2cpu, test_pipe_roundtrip, test_pipe_cleanup, 10000L, 20 },
    { "memcpy_4KB", test_mem_setup, test_memcpy_4kb, test_mem_cleanup, 16384L, 20 },
    { "memcpy_16KB", test_mem_setup, test_memcpy_16kb, test_mem_cleanup, 4096L, 20 },
    { "memcpy_64KB", test_mem_setup, test_memcpy_64kb, test_mem_cleanup, 1024L, 20 },
    { "memcpy_256KB", test_mem_setup, test_memcpy_256kb, test_mem_cleanup, 256L, 20 },
    { "memcpy_1MB", test_mem_setup, test_memcpy_1mb, test_mem_cleanup, 64L, 20 },
    { "memcpy_4MB", test_mem_setup, test_memcpy_4mb, test_mem_cleanup, 16L, 20 },
    { "memcpy_16MB", test_mem_setup, test_memcpy_16mb, test_mem_cleanup, 4L, 20 },
    { "memcpy_64MB", test_mem_setup, test_memcpy_64mb, test_mem_cleanup, 1L, 20 },
    { "mutex_uncontended", NULL, test_mutex_uncontended, NULL, 1000000L, 30 },
    { "mutex_contended_2threads", NULL, test_mutex_contended_2threads, NULL, 400000L, 10 },
    { "mutex_contended_4threads", NULL, test_mutex_contended_4threads, NULL, 800000L, 10 }
};

static int should_run(const char *name, int argc, char **argv) {
    if (argc <= 1) {
        return 1;
    }
    for (int i = 1; i < argc; i++) {
        if (strcmp(name, argv[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    int count = (int)(sizeof(tests) / sizeof(tests[0]));

    bench_init(argc <= 1);
    bench_print_timer_cost();

    for (int i = 0; i < count; i++) {
        if (should_run(tests[i].name, argc, argv)) {
            if (tests[i].setup && tests[i].setup() != 0) {
                continue;
            }
            bench_run(tests[i].name, tests[i].fn, tests[i].batch, tests[i].samples);
            if (tests[i].cleanup) {
                tests[i].cleanup();
            }
        }
    }
    return 0;
}
