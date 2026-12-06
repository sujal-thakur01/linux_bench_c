#define _GNU_SOURCE
#include <errno.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
#include "bench.h"

static int pipe_a[2] = { -1, -1 };
static int pipe_b[2] = { -1, -1 };
static pid_t child_pid = -1;
static cpu_set_t saved_mask;
static int has_saved_mask = 0;

static int set_cpu(int cpu) {
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    return sched_setaffinity(0, sizeof(set), &set);
}

static void pick_cpus(int *parent_cpu, int *other_cpu) {
    cpu_set_t allowed;
    int cur;
    int first = -1;
    int second = -1;

    if (sched_getaffinity(0, sizeof(allowed), &allowed) != 0) {
        perror("sched_getaffinity");
        exit(1);
    }
    saved_mask = allowed;
    has_saved_mask = 1;

    cur = sched_getcpu();
    if (cur < 0 || cur >= CPU_SETSIZE || !CPU_ISSET(cur, &allowed)) {
        cur = -1;
    }

    for (int cpu = 0; cpu < CPU_SETSIZE; cpu++) {
        if (!CPU_ISSET(cpu, &allowed)) {
            continue;
        }
        if (first < 0) {
            first = cpu;
        }
        if (cur >= 0 && cpu != cur && second < 0) {
            second = cpu;
        } else if (cur < 0 && cpu != first && second < 0) {
            second = cpu;
        }
    }

    if (first < 0) {
        fprintf(stderr, "no allowed CPU found\n");
        exit(1);
    }
    *parent_cpu = (cur >= 0) ? cur : first;
    *other_cpu = second;
}

static void write_byte(int fd, char b) {
    for (;;) {
        ssize_t n = write(fd, &b, 1);
        if (n == 1) {
            return;
        }
        if (n < 0 && errno == EINTR) {
            continue;
        }
        perror("write");
        exit(1);
    }
}

static int child_write_byte(int fd, char b) {
    for (;;) {
        ssize_t n = write(fd, &b, 1);
        if (n == 1) {
            return 0;
        }
        if (n < 0 && errno == EINTR) {
            continue;
        }
        return -1;
    }
}

static ssize_t read_byte(int fd, char *b) {
    for (;;) {
        ssize_t n = read(fd, b, 1);
        if (n >= 0) {
            return n;
        }
        if (errno == EINTR) {
            continue;
        }
        return -1;
    }
}

static void child_loop(int child_cpu) {
    char b = 0;

    close(pipe_a[1]);
    close(pipe_b[0]);

    if (set_cpu(child_cpu) != 0) {
        _exit(1);
    }
    /* Signal the parent that affinity is set before timing begins. */
    if (child_write_byte(pipe_b[1], b) != 0) {
        _exit(1);
    }

    for (;;) {
        ssize_t n = read_byte(pipe_a[0], &b);
        if (n == 0) {
            break;
        }
        if (n < 0 || child_write_byte(pipe_b[1], b) != 0) {
            _exit(1);
        }
    }
    close(pipe_a[0]);
    close(pipe_b[1]);
    _exit(0);
}

static void start_pipe_pair(int parent_cpu, int child_cpu) {
    char ready;

    if (pipe(pipe_a) != 0 || pipe(pipe_b) != 0) {
        perror("pipe");
        exit(1);
    }

    child_pid = fork();
    if (child_pid < 0) {
        perror("fork");
        exit(1);
    }
    if (child_pid == 0) {
        child_loop(child_cpu);
    }

    close(pipe_a[0]);
    close(pipe_b[1]);
    pipe_a[0] = -1;
    pipe_b[1] = -1;

    if (set_cpu(parent_cpu) != 0) {
        perror("sched_setaffinity");
        exit(1);
    }
    if (read_byte(pipe_b[0], &ready) != 1) {
        fprintf(stderr, "child failed during pipe setup\n");
        exit(1);
    }
}

int test_pipe_setup_1cpu(void) {
    int parent_cpu;
    int other_cpu;

    pick_cpus(&parent_cpu, &other_cpu);
    start_pipe_pair(parent_cpu, parent_cpu);
    return 0;
}

/* Measure cross CPU wakeup cost in addition to pipe transfer and context switch. */
int test_pipe_setup_2cpu(void) {
    int parent_cpu;
    int other_cpu;

    pick_cpus(&parent_cpu, &other_cpu);
    if (other_cpu < 0) {
        printf("Skipping pipe_roundtrip_2cpu: only one CPU allowed by sched_getaffinity\n");
        has_saved_mask = 0;
        return -1;
    }
    start_pipe_pair(parent_cpu, other_cpu);
    return 0;
}

void test_pipe_roundtrip(long batch) {
    char b = 1;

    for (long i = 0; i < batch; i++) {
        write_byte(pipe_a[1], b);
        if (read_byte(pipe_b[0], &b) != 1) {
            fprintf(stderr, "unexpected EOF or read error from pipe\n");
            exit(1);
        }
    }
}

void test_pipe_cleanup(void) {
    int status;

    if (pipe_a[1] >= 0) {
        close(pipe_a[1]);
        pipe_a[1] = -1;
    }
    if (pipe_b[0] >= 0) {
        close(pipe_b[0]);
        pipe_b[0] = -1;
    }
    if (child_pid > 0) {
        while (waitpid(child_pid, &status, 0) < 0) {
            if (errno != EINTR) {
                perror("waitpid");
                exit(1);
            }
        }
        child_pid = -1;
    }
    if (has_saved_mask) {
        /* Restore original affinity so later tests see all allowed CPUs. */
        if (sched_setaffinity(0, sizeof(saved_mask), &saved_mask) != 0) {
            perror("sched_setaffinity restore");
            exit(1);
        }
        has_saved_mask = 0;
    }
}
