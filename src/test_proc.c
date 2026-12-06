#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
#include "bench.h"

/* Keep process memory small before fork tests because fork copies page tables. */
static void *empty_thread(void *arg) {
    (void)arg;
    return NULL;
}

void test_thread_create_join(long batch) {
    for (long i = 0; i < batch; i++) {
        pthread_t tid;
        int rc = pthread_create(&tid, NULL, empty_thread, NULL);
        if (rc != 0) {
            errno = rc;
            perror("pthread_create");
            exit(1);
        }
        rc = pthread_join(tid, NULL);
        if (rc != 0) {
            errno = rc;
            perror("pthread_join");
            exit(1);
        }
    }
}

void test_fork_wait(long batch) {
    for (long i = 0; i < batch; i++) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            exit(1);
        }
        if (pid == 0) {
            _exit(0);
        }
        int status;
        while (waitpid(pid, &status, 0) < 0) {
            if (errno != EINTR) {
                perror("waitpid");
                exit(1);
            }
        }
    }
}
