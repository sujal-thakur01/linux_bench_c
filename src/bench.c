#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>
#include "bench.h"

static int header_printed = 0;

/* Use integer nanoseconds before dividing so uptime magnitude never loses precision. */
static long long now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000000000LL + (long long)ts.tv_nsec;
}

static int cmp_double(const void *a, const void *b) {
    double da = *(const double *)a;
    double db = *(const double *)b;
    if (da < db) {
        return -1;
    }
    if (da > db) {
        return 1;
    }
    return 0;
}

static void ensure_results_dir(void) {
    if (mkdir("results", 0755) != 0 && errno != EEXIST) {
        perror("mkdir results");
        exit(1);
    }
}

static void write_cache_size(FILE *f, const char *label, int name) {
    long size = sysconf(name);
    if (size <= 0) {
        fprintf(f, "%s: unavailable\n", label);
    } else {
        fprintf(f, "%s: %ld\n", label, size);
    }
}

static void write_system_info(const struct utsname *uts, long cpus) {
    FILE *f = fopen("results/system_info.txt", "w");
    FILE *gcc_pipe;
    char gcc_ver[256] = "unavailable";
    char date_buf[64] = "unknown";
    time_t now = time(NULL);
    struct tm tm_now;

    if (!f) {
        perror("fopen results/system_info.txt");
        exit(1);
    }

    if (localtime_r(&now, &tm_now) != NULL) {
        strftime(date_buf, sizeof(date_buf), "%Y-%m-%d %H:%M:%S %Z", &tm_now);
    }

    gcc_pipe = popen("gcc --version 2>/dev/null", "r");
    if (gcc_pipe) {
        if (fgets(gcc_ver, sizeof(gcc_ver), gcc_pipe) != NULL) {
            size_t len = strlen(gcc_ver);
            if (len > 0 && gcc_ver[len - 1] == '\n') {
                gcc_ver[len - 1] = '\0';
            }
        }
        pclose(gcc_pipe);
    }

    fprintf(f, "date: %s\n", date_buf);
    fprintf(f, "uname: %s %s %s %s %s\n",
            uts->sysname, uts->nodename, uts->release, uts->version, uts->machine);
    fprintf(f, "cpus: %ld\n", cpus);
    fprintf(f, "gcc: %s\n", gcc_ver);
    write_cache_size(f, "l1_dcache_bytes", _SC_LEVEL1_DCACHE_SIZE);
    write_cache_size(f, "l2_cache_bytes", _SC_LEVEL2_CACHE_SIZE);
    write_cache_size(f, "l3_cache_bytes", _SC_LEVEL3_CACHE_SIZE);
    fclose(f);
}

static void reset_csv(void) {
    /* Full runs replace old data cleanly while filtered runs append new rows. */
    FILE *f = fopen("results/results.csv", "w");
    if (!f) {
        perror("fopen results/results.csv");
        exit(1);
    }
    fclose(f);
}

static void append_csv(const char *name, int samples, long batch,
                       double min_ns, double median_ns, double mean_ns) {
    struct stat st;
    int need_header = (stat("results/results.csv", &st) != 0 || st.st_size == 0);
    FILE *f = fopen("results/results.csv", "a");

    if (!f) {
        perror("fopen results/results.csv");
        exit(1);
    }
    if (need_header) {
        fprintf(f, "test,samples,batch,min_ns,median_ns,mean_ns\n");
    }
    fprintf(f, "%s,%d,%ld,%.2f,%.2f,%.2f\n",
            name, samples, batch, min_ns, median_ns, mean_ns);
    fclose(f);
}

void bench_init(int full_run) {
    struct utsname uts;
    long cpus = sysconf(_SC_NPROCESSORS_ONLN);

    if (uname(&uts) != 0) {
        perror("uname");
        exit(1);
    }
    ensure_results_dir();
    if (full_run) {
        reset_csv();
    }
    write_system_info(&uts, cpus);

    printf("System: %s %s, arch %s, %ld CPUs\n",
           uts.sysname, uts.release, uts.machine, cpus);
}

void bench_print_timer_cost(void) {
    const long iters = 1000000L;
    struct timespec tmp;
    long long t0;
    long long t1;

    /* Warm up the timer path before measuring. */
    clock_gettime(CLOCK_MONOTONIC, &tmp);

    t0 = now_ns();
    for (long i = 0; i < iters; i++) {
        clock_gettime(CLOCK_MONOTONIC, &tmp);
        /* Prevent the compiler from sinking or folding the read into tmp. */
        asm volatile("" : : "m"(tmp) : "memory");
    }
    t1 = now_ns();

    printf("timer cost: %.2f ns\n\n", (double)(t1 - t0) / (double)iters);
}

void bench_run(const char *name, bench_fn fn, long batch, int samples) {
    double *vals;
    double sum = 0.0;
    double min_ns;
    double median_ns;
    double mean_ns;

    if (batch <= 0 || samples <= 0) {
        return;
    }

    vals = malloc((size_t)samples * sizeof(double));
    if (!vals) {
        perror("malloc");
        exit(1);
    }

    /* Warm up caches and branch predictors before recording samples. */
    for (int i = 0; i < 3; i++) {
        fn(batch);
    }

    for (int i = 0; i < samples; i++) {
        long long t0 = now_ns();
        fn(batch);
        long long t1 = now_ns();
        vals[i] = (double)(t1 - t0) / (double)batch;
        sum += vals[i];
    }

    qsort(vals, (size_t)samples, sizeof(double), cmp_double);
    min_ns = vals[0];
    if (samples % 2 == 0) {
        median_ns = (vals[samples / 2 - 1] + vals[samples / 2]) / 2.0;
    } else {
        median_ns = vals[samples / 2];
    }
    mean_ns = sum / (double)samples;

    if (!header_printed) {
        printf("%-26s %8s %10s %10s %10s %10s\n",
               "test", "samples", "batch", "min(ns)", "median(ns)", "mean(ns)");
        header_printed = 1;
    }
    printf("%-26s %8d %10ld %10.2f %10.2f %10.2f\n",
           name, samples, batch, min_ns, median_ns, mean_ns);

    append_csv(name, samples, batch, min_ns, median_ns, mean_ns);
    free(vals);
}
