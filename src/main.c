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
    { "pipe_roundtrip_2cpu", test_pipe_setup_2cpu, test_pipe_roundtrip, test_pipe_cleanup, 10000L, 20 }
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

    bench_init();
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
