#include <string.h>
#include "bench.h"

struct test_case {
    const char *name;
    bench_fn fn;
    long batch;
    int samples;
};

static const struct test_case tests[] = {
    { "fn_call", test_fn_call, 1000000L, 30 },
    { "syscall_getpid", test_syscall_getpid, 1000000L, 30 }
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
            bench_run(tests[i].name, tests[i].fn, tests[i].batch, tests[i].samples);
        }
    }
    return 0;
}
