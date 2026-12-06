#ifndef BENCH_H
#define BENCH_H

typedef void (*bench_fn)(long batch);

void bench_init(int full_run);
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

int test_mem_setup(void);
void test_mem_cleanup(void);
void test_memcpy_4kb(long batch);
void test_memcpy_16kb(long batch);
void test_memcpy_64kb(long batch);
void test_memcpy_256kb(long batch);
void test_memcpy_1mb(long batch);
void test_memcpy_4mb(long batch);
void test_memcpy_16mb(long batch);
void test_memcpy_64mb(long batch);

void test_mutex_uncontended(long batch);
void test_mutex_contended_2threads(long batch);
void test_mutex_contended_4threads(long batch);

#endif
