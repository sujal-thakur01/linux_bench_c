#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "bench.h"

struct worker_args {
    long rounds;
};

static pthread_mutex_t shared_mutex = PTHREAD_MUTEX_INITIALIZER;
static long long shared_counter = 0;

static void check_pthread(int rc, const char *msg) {
    if (rc != 0) {
        errno = rc;
        perror(msg);
        exit(1);
    }
}

void test_mutex_uncontended(long batch) {
    for (long i = 0; i < batch; i++) {
        check_pthread(pthread_mutex_lock(&shared_mutex), "pthread_mutex_lock");
        check_pthread(pthread_mutex_unlock(&shared_mutex), "pthread_mutex_unlock");
    }
}

static void *contended_worker(void *arg) {
    struct worker_args *w = (struct worker_args *)arg;

    for (long i = 0; i < w->rounds; i++) {
        check_pthread(pthread_mutex_lock(&shared_mutex), "pthread_mutex_lock");
        shared_counter++;
        check_pthread(pthread_mutex_unlock(&shared_mutex), "pthread_mutex_unlock");
    }
    return NULL;
}

static void run_mutex_contended(int num_threads, long total_rounds) {
    pthread_t threads[4];
    struct worker_args args;
    long rounds_per_thread = total_rounds / num_threads;

    shared_counter = 0;
    args.rounds = rounds_per_thread;

    /* Amortize thread creation across many rounds so contention dominates. */
    for (int i = 0; i < num_threads; i++) {
        check_pthread(pthread_create(&threads[i], NULL, contended_worker, &args), "pthread_create");
    }
    for (int i = 0; i < num_threads; i++) {
        check_pthread(pthread_join(threads[i], NULL), "pthread_join");
    }

    if (shared_counter != (long long)num_threads * rounds_per_thread) {
        fprintf(stderr, "mutex counter mismatch: got %lld expected %lld\n",
                shared_counter, (long long)num_threads * rounds_per_thread);
        exit(1);
    }
}

void test_mutex_contended_2threads(long batch) {
    run_mutex_contended(2, batch);
}

void test_mutex_contended_4threads(long batch) {
    run_mutex_contended(4, batch);
}
