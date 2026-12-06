#ifndef BENCH_H
#define BENCH_H

typedef void (*bench_fn)(long batch);

void bench_init(void);
void bench_print_timer_cost(void);
void bench_run(const char *name, bench_fn fn, long batch, int samples);

void test_fn_call(long batch);
void test_syscall_getpid(long batch);

#endif
