# linux_bench_c

A small C tool that measures what basic Linux operations really cost (syscalls, processes, context switches, caches, locks).
I wanted real numbers instead of textbook claims.
It runs in Docker on my Apple M4 Pro Mac, inside a LinuxKit `aarch64` VM.

![Linux benchmark overview from fastest to slowest](docs/images/overview.png)

## Results at one glance

All numbers come from one real run saved in [`docs/sample_run.txt`](docs/sample_run.txt).

| What I measured | Result |
|---|---|
| Function call (`fn_call`) | **0.77 ns** |
| `getpid` syscall (`syscall_getpid`) | **129.67 ns** |
| Thread create plus join (`thread_create_join`) | **36.83 µs** |
| Fork plus wait (`fork_wait`) | **83.10 µs** |
| Pipe round trip on 1 CPU (`pipe_roundtrip_1cpu`) | **1.38 µs** |
| Pipe round trip on 2 CPUs (`pipe_roundtrip_2cpu`) | **22.08 µs** |
| `memcpy` small (4 KB to 64 KB) vs large (256 KB to 64 MB) | **84.8 to 89.6 GB/s** vs **49.0 to 50.8 GB/s** |
| Mutex uncontended (`mutex_uncontended`) | **4.41 ns** |
| Mutex contended, 2 threads (`mutex_contended_2threads`) | **37.18 ns** |

## How one test is measured

```mermaid
flowchart LR
    A["3 warmup calls"] --> B["Read clock<br/>run batch<br/>read clock"]
    B --> C["Divide by<br/>batch size"]
    C --> D["Sort samples:<br/>min, median, mean"]
    D --> E["Print table and<br/>write results/results.csv"]
```

* **Why batches:** reading `clock_gettime` itself costs **14.88 ns**, which is slower than a 0.77 ns call. Running a large batch spreads the timer cost across many calls.
* **Why median:** VM pauses or background work can spike a few samples and raise the mean, so the median shows the typical run.
* **Why an empty asm memory clobber:** `asm volatile("" : : : "memory")` stops GCC from deleting the call loop or `memcpy` when nothing reads the output.

## The five tests

| Test | What it times | File |
|---|---|---|
| Calls (`fn_call`, `syscall_getpid`) | Empty `noinline` function call vs `syscall(SYS_getpid)` | [`src/test_call.c`](src/test_call.c) |
| Threads and processes (`thread_create_join`, `fork_wait`) | `pthread_create` plus `pthread_join` vs `fork` plus `waitpid` | [`src/test_proc.c`](src/test_proc.c) |
| Pipe round trip (`pipe_roundtrip_1cpu`, `pipe_roundtrip_2cpu`) | 1 byte ping pong between parent and child on 1 or 2 CPUs | [`src/test_pipe.c`](src/test_pipe.c) |
| Memory copy (`memcpy_4KB` to `memcpy_64MB`) | `memcpy` across buffer sizes from 4 KB to 64 MB | [`src/test_mem.c`](src/test_mem.c) |
| Mutex (`mutex_uncontended`, `mutex_contended_2threads`, `mutex_contended_4threads`) | `pthread_mutex_lock` plus unlock alone and with 2 or 4 threads | [`src/test_mutex.c`](src/test_mutex.c) |

## Context switch test, explained simply

```mermaid
sequenceDiagram
    participant P as Parent
    participant C as Child
    P->>C: write 1 byte to pipe A
    Note over P,C: Parent sleeps on read, Child wakes
    C->>P: read pipe A, write 1 byte to pipe B
    Note over P,C: Child sleeps on read, Parent wakes
    P->>P: read 1 byte from pipe B
```

* One round trip is **2 context switches** plus 4 syscalls (parent writes, child reads and writes back, parent reads).
* Both `pipe_roundtrip_1cpu` and `pipe_roundtrip_2cpu` pin parent and child with `sched_setaffinity`, either on the same CPU or on two different CPUs.

## Why each number looks this way

### `fn_call` (**0.77 ns**)
*Stepping through an open doorway inside the same room.*
* Median is **0.77 ns** over a batch of 1,000,000 calls.
* It includes the loop's own add, compare, and branch, so this is call plus loop cost.

### `syscall_getpid` (**129.67 ns**)
*Walking to the bank counter costs the same even for a tiny question.*
* Median is **129.67 ns**, about 168 times `fn_call` (0.77 ns).
* Uses `syscall(SYS_getpid)` so libc cannot cache the PID; the cost is the trip into the kernel and back.

### `fork_wait` vs `thread_create_join` (**83.10 µs** vs **36.83 µs**)
*A thread is a new worker in the same office; `fork` builds a copy of the office.*
* `fork_wait` takes **83.10 µs**, about 2.3 times `thread_create_join` (36.83 µs).
* `fork` copies page tables and process state; that cost grows with process memory, and this process is still small when the test runs.

### `pipe_roundtrip_1cpu` (**1.38 µs**)
*Handing a note across a desk while sharing one chair.*
* Median is **1.38 µs** for one full round trip on one pinned CPU.
* A `getpid` syscall alone is **129.67 ns** and one round trip has 4 syscalls, so a good part of 1.38 µs is syscall cost. This is an upper bound for the switch, not a number per single switch.

### `pipe_roundtrip_2cpu` (**22.08 µs**)
*Waking a coworker in another room instead of across the desk.*
* Median is **22.08 µs**, about 16 times the 1 CPU case (1.38 µs).
* Waking a blocked process on another CPU needs an interrupt to wake an idle core, and inside a VM that costs extra.

### `memcpy` (4 KB to 64 MB)
*L1 is your desk, L2 is the shelf, and RAM is the store room.*

![memcpy throughput across buffer sizes from 4 KB to 64 MB](docs/images/memcpy_cache.png)

Computed as `bytes / median_ns` (KB and MB are 1024 based; GB/s means `10^9` bytes per second):

| Size | GB/s |
|---|---|
| 4 KB | **89.1** |
| 16 KB | **89.6** |
| 64 KB | **84.8** |
| 256 KB | **49.5** |
| 1 MB | **50.1** |
| 4 MB | **50.8** |
| 16 MB | **50.6** |
| 64 MB | **49.0** |

How to read it:
* 4 KB to 64 KB runs at **84.8 to 89.6 GB/s**; 256 KB and up drops to 49.0 to 50.8 GB/s.
* A 64 KB copy touches 128 KB (source plus destination), matching the **128 KB** L1 data cache per performance core in third party M4 specs (Apple does not publish cache sizes and the VM hides them, see [`docs/sample_system_info.txt`](docs/sample_system_info.txt)).
* A 256 KB copy touches 512 KB and spills out of L1. From 256 KB to 64 MB it stays flat near **50 GB/s**, even past the 16 MB L2, with no clear L2 to RAM step. My best guess is that one core pulling data from outside L1 is the limit, not RAM itself.

### `mutex_uncontended` (**4.41 ns**)
*A free key on a hook: you just take it.*
* Median is **4.41 ns**, about 29 times cheaper than `syscall_getpid` (129.67 ns).
* The fast path is one atomic instruction in user space with no syscall.

### `mutex_contended_2threads` and `mutex_contended_4threads` (**37.18 ns** and **21.27 ns**)
*Several people reaching for the same key, so someone often has to wait.*
* Contended numbers are total wall time divided by total lock operations across all threads, so they show throughput, not the wait of one lock.
* 2 threads takes **37.18 ns** per lock, about 8.4 times uncontended (4.41 ns): the cache line holding the lock bounces between cores, and a blocked thread sleeps with a `futex` syscall.
* 4 threads (**21.27 ns**) is lower than 2 threads. That is not a bug: glibc mutexes are not fair, so one running thread can grab the lock again many times while others sleep, leaving more stretches with one thread running alone. Numbers are noisy between runs; thread creation sits inside each sample, roughly 0.5% (2 threads) and 0.9% (4 threads) of the sample time, estimated from the `thread_create_join` median.

## Run it

**1. Install Docker Desktop**
Install and start Docker Desktop on your Mac (or Docker Engine on Linux).

**2. Clone the repo**
```bash
git clone https://github.com/sujal-thakur01/linux_bench_c.git
cd linux_bench_c
```

**3. Build and run in Docker**
```bash
make docker
```
Results land in `results/results.csv` and `results/system_info.txt`. A full run starts a fresh CSV, while a filtered run appends.

**4. Run only some tests**
```bash
docker run --rm -v "$PWD/results:/app/results" linux_bench_c ./build/bench memcpy_4KB mutex_uncontended
```
Without the `-v` mount the table still prints, but the CSV stays inside the container.

**5. On a real Linux machine**
```bash
make        # builds build/bench
make run    # runs all tests
make clean  # removes build/
```

**6. Redraw charts (optional)**
```bash
pip3 install matplotlib
python3 tools/make_charts.py
```

## Sample output

Full copy of [`docs/sample_run.txt`](docs/sample_run.txt):

```text
System: Linux 7.0.14-linuxkit, arch aarch64, 12 CPUs
timer cost: 14.88 ns

test                        samples      batch    min(ns) median(ns)   mean(ns)
fn_call                          30    1000000       0.67       0.77       0.76
syscall_getpid                   30    1000000     124.18     129.67     128.73
thread_create_join             1000          1   25000.00   36833.00   38517.58
fork_wait                       500          1   59583.00   83104.50   86063.22
pipe_roundtrip_1cpu              20      10000    1294.45    1382.31    1371.39
pipe_roundtrip_2cpu              20      10000   21033.87   22082.92   21961.28
memcpy_4KB                       20      16384      45.20      45.97      46.64
memcpy_16KB                      20       4096     163.25     182.77     184.91
memcpy_64KB                      20       1024     754.76     772.79     780.52
memcpy_256KB                     20        256    5231.93    5296.06    5336.36
memcpy_1MB                       20         64   20448.56   20913.09   21050.29
memcpy_4MB                       20         16   75528.62   82527.34   82700.77
memcpy_16MB                      20          4  317812.50  331536.50  336366.15
memcpy_64MB                      20          1 1320250.00 1368541.50 1408485.40
mutex_uncontended                30    1000000       4.20       4.41       4.55
mutex_contended_2threads         10     400000      19.44      37.18      37.08
mutex_contended_4threads         10     800000      16.67      21.27      20.72
```

## Project layout

```text
linux_bench_c/
├── Makefile                 build, run, clean and docker targets
├── Dockerfile               Ubuntu 24.04 image with gcc and make
├── README.md                project guide and benchmark notes
├── LICENSE                  MIT license
├── src/
│   ├── main.c               test list, CLI filter and run loop
│   ├── bench.h              shared declarations
│   ├── bench.c              timer, warmup, batching, stats and CSV output
│   ├── test_call.c          function call vs getpid syscall
│   ├── test_proc.c          thread create plus join vs fork plus wait
│   ├── test_pipe.c          pipe round trip on 1 CPU and 2 CPUs
│   ├── test_mem.c           memcpy from 4 KB to 64 MB
│   └── test_mutex.c         uncontended and contended mutex tests
├── tools/make_charts.py     draws charts from docs/sample_results.csv
├── docs/                    saved run, CSV, system info and chart PNGs
└── results/                 created by a run, gitignored, not in the repo
```

## What I learned

* **The syscall boundary is expensive:** `syscall(SYS_getpid)` (**129.67 ns**) costs about 168 times more than a function call (0.77 ns).
* **Threads beat processes on setup cost:** creating and joining a thread (**36.83 µs**) takes under half the time of `fork` plus `wait` (83.10 µs).
* **Cross CPU wakeups dominate pipe switches:** pinning parent and child to two CPUs raises a pipe round trip from 1.38 µs to **22.08 µs**.
* **Cache tiers show up in `memcpy`:** throughput stays at **84.8 to 89.6 GB/s** up to 64 KB, then drops to 49.0 to 50.8 GB/s from 256 KB to 64 MB.
* **Lock contention changes everything:** an uncontended mutex stays in user space (**4.41 ns**), while contention adds cache bouncing and `futex` sleeps.
* **Measuring is tricky:** accurate numbers need warmup, batches to hide the **14.88 ns** timer, and `asm volatile("" : : : "memory")` so the compiler cannot delete the work.

## Honest limits

* **Linux VM on Apple Silicon.** Runs inside Docker Desktop's `7.0.14-linuxkit` `aarch64` VM, so numbers are indicative, not bare metal.
* **VM CPUs are not tied to core types.** macOS decides which real core each VM CPU runs on, so a test can land on a performance or an efficiency core, and efficiency cores have smaller caches (64 KB L1 data, 4 MB L2 per third party specs).
* **Cache sizes come from third party specs.** Apple does not publish cache sizes and the VM hides them.
* **One saved run.** Numbers move by a few percent between runs.
* **`fn_call` includes loop cost.** The **0.77 ns** result covers the loop add, compare, and branch too.
* **Contended mutex is throughput, not latency.** It averages total wall time over all lock operations, not how long one thread waits.

## License

MIT, see [`LICENSE`](LICENSE).
