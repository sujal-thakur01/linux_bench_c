#ifndef BENCH_H
#define BENCH_H

typedef void (*bench_fn)(long batch);

void bench_init(void);
void bench_print_timer_cost(void);
void bench_run(const char *name, bench_fn fn, long batch, int samples);

void test_fn_call(long batch);
void test_syscall_getpid(long batch);

void test_thread_create_join(long batch);
void test_fork_wait(long batch);

int test_pipe_setup_1cpu(void);
int test_pipe_setup_2cpu(void);
void test_pipe_roundtrip(long batch);
void test_pipe_cleanup(void);

#endif
