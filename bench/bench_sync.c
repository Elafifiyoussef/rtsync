#include <rtsync/rtsync.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static inline uint64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

/* =====================================================================
 * 1. Mutex Benchmark: Uncontended vs Contended Latency
 * ===================================================================== */
typedef struct {
    rtsync_mutex_t *mutex;
    int iterations;
    atomic_long counter;
} mutex_bench_arg_t;

static void *mutex_worker(void *arg) {
    mutex_bench_arg_t *b = (mutex_bench_arg_t *)arg;
    for (int i = 0; i < b->iterations; i++) {
        rtsync_mutex_lock(b->mutex);
        b->counter++;
        rtsync_mutex_unlock(b->mutex);
    }
    return NULL;
}

static void bench_mutex(void) {
    printf("\n--- 1. RTSYNC_MUTEX LATENCY & CONTENTION ---\n");
    printf("%-15s %-15s %-15s %-15s\n", "Threads", "Total Ops", "Elapsed (ms)", "Latency (ns/op)");

    const int thread_counts[] = {1, 2, 4, 8};
    const int total_ops = 200000;

    for (size_t t = 0; t < sizeof(thread_counts)/sizeof(thread_counts[0]); t++) {
        int nth = thread_counts[t];
        int ops_per_th = total_ops / nth;

        rtsync_mutex_t *m = NULL;
        rtsync_mutex_create(&m);

        mutex_bench_arg_t arg = {.mutex = m, .iterations = ops_per_th, .counter = 0};
        pthread_t threads[8];

        uint64_t t0 = now_ns();
        for (int i = 0; i < nth; i++) {
            pthread_create(&threads[i], NULL, mutex_worker, &arg);
        }
        for (int i = 0; i < nth; i++) {
            pthread_join(threads[i], NULL);
        }
        uint64_t elapsed_ns = now_ns() - t0;
        double elapsed_ms = (double)elapsed_ns / 1e6;
        double ns_per_op = (double)elapsed_ns / (double)total_ops;

        printf("%-15d %-15d %-15.2f %-15.1f\n", nth, total_ops, elapsed_ms, ns_per_op);
        rtsync_mutex_destroy(m);
    }
}

/* =====================================================================
 * 2. Semaphore Benchmark: Post/Wait Roundtrip
 * ===================================================================== */
static void bench_sem(void) {
    printf("\n--- 2. RTSYNC_SEM P/V ROUNDTRIP LATENCY ---\n");
    rtsync_sem_t *sem = NULL;
    rtsync_sem_create(&sem, 1, 10);

    const int iters = 500000;
    uint64_t t0 = now_ns();
    for (int i = 0; i < iters; i++) {
        rtsync_sem_wait(sem);
        rtsync_sem_post(sem);
    }
    uint64_t elapsed_ns = now_ns() - t0;
    double ns_per_op = (double)elapsed_ns / (double)(iters * 2);

    printf("Iterations: %d | Total P/V ops: %d | Time: %.2f ms | Avg latency: %.1f ns/op\n",
           iters, iters * 2, (double)elapsed_ns / 1e6, ns_per_op);
    rtsync_sem_destroy(sem);
}

/* =====================================================================
 * 3. RWLock Benchmark: Read-Heavy vs Mixed Contention
 * ===================================================================== */
typedef struct {
    rtsync_rwlock_t *rwlock;
    int iters;
    int write_pct; /* e.g. 0% vs 20% */
    volatile long data;
} rwlock_arg_t;

static void *rwlock_worker(void *arg) {
    rwlock_arg_t *b = (rwlock_arg_t *)arg;
    for (int i = 0; i < b->iters; i++) {
        if ((i % 100) < b->write_pct) {
            rtsync_rwlock_wrlock(b->rwlock);
            b->data++;
            rtsync_rwlock_unlock(b->rwlock);
        } else {
            rtsync_rwlock_rdlock(b->rwlock);
            volatile long x = b->data;
            (void)x;
            rtsync_rwlock_unlock(b->rwlock);
        }
    }
    return NULL;
}

static void bench_rwlock(void) {
    printf("\n--- 3. RTSYNC_RWLOCK CONTENTION (4 Threads) ---\n");
    printf("%-20s %-15s %-15s %-15s\n", "Workload", "Total Ops", "Elapsed (ms)", "Throughput (Mop/s)");

    const int write_ratios[] = {0, 10, 50};
    const char *labels[] = {"100% Read / 0% Write", "90% Read / 10% Write", "50% Read / 50% Write"};
    const int ops_per_th = 100000;
    const int nth = 4;
    const int total_ops = ops_per_th * nth;

    for (int w = 0; w < 3; w++) {
        rtsync_rwlock_t *rw = NULL;
        rtsync_rwlock_create(&rw);
        rwlock_arg_t arg = {.rwlock = rw, .iters = ops_per_th, .write_pct = write_ratios[w], .data = 0};
        pthread_t th[4];

        uint64_t t0 = now_ns();
        for (int i = 0; i < nth; i++) pthread_create(&th[i], NULL, rwlock_worker, &arg);
        for (int i = 0; i < nth; i++) pthread_join(th[i], NULL);
        uint64_t elapsed_ns = now_ns() - t0;

        double elapsed_ms = (double)elapsed_ns / 1e6;
        double mops = ((double)total_ops / (double)elapsed_ns) * 1000.0;
        printf("%-20s %-15d %-15.2f %-15.2f\n", labels[w], total_ops, elapsed_ms, mops);

        rtsync_rwlock_destroy(rw);
    }
}

/* =====================================================================
 * 4. Barrier Benchmark: Cyclic Lockstep Rounds
 * ===================================================================== */
typedef struct {
    rtsync_barrier_t *bar;
    int rounds;
} barrier_arg_t;

static void *barrier_worker(void *arg) {
    barrier_arg_t *b = (barrier_arg_t *)arg;
    for (int i = 0; i < b->rounds; i++) {
        rtsync_barrier_wait(b->bar);
    }
    return NULL;
}

static void bench_barrier(void) {
    printf("\n--- 4. RTSYNC_BARRIER SYNCHRONIZATION OVERHEAD ---\n");
    printf("%-15s %-15s %-15s %-15s\n", "Threads", "Rounds", "Elapsed (ms)", "Latency (us/round)");

    const int thread_counts[] = {2, 4, 8};
    const int rounds = 20000;

    for (size_t t = 0; t < sizeof(thread_counts)/sizeof(thread_counts[0]); t++) {
        int nth = thread_counts[t];
        rtsync_barrier_t *bar = NULL;
        rtsync_barrier_create(&bar, (unsigned)nth);

        barrier_arg_t arg = {.bar = bar, .rounds = rounds};
        pthread_t th[8];

        uint64_t t0 = now_ns();
        for (int i = 0; i < nth; i++) pthread_create(&th[i], NULL, barrier_worker, &arg);
        for (int i = 0; i < nth; i++) pthread_join(th[i], NULL);
        uint64_t elapsed_ns = now_ns() - t0;

        double elapsed_ms = (double)elapsed_ns / 1e6;
        double us_per_round = ((double)elapsed_ns / 1e3) / (double)rounds;
        printf("%-15d %-15d %-15.2f %-15.2f\n", nth, rounds, elapsed_ms, us_per_round);

        rtsync_barrier_destroy(bar);
    }
}

/* =====================================================================
 * 5. Pool Benchmark: Task Dispatch Throughput
 * ===================================================================== */
static atomic_long g_pool_task_count = 0;

static void dummy_task(void *arg) {
    (void)arg;
    atomic_fetch_add(&g_pool_task_count, 1);
}

static void bench_pool(void) {
    printf("\n--- 5. RTSYNC_POOL TASK THROUGHPUT ---\n");
    printf("%-15s %-15s %-15s %-15s\n", "Workers", "Tasks", "Elapsed (ms)", "Tasks/sec");

    const unsigned workers_arr[] = {1, 2, 4};
    const int total_tasks = 100000;

    for (size_t w = 0; w < sizeof(workers_arr)/sizeof(workers_arr[0]); w++) {
        unsigned nw = workers_arr[w];
        atomic_store(&g_pool_task_count, 0);

        rtsync_pool_t *p = NULL;
        rtsync_pool_create(&p, nw, 1024);

        uint64_t t0 = now_ns();
        for (int i = 0; i < total_tasks; i++) {
            rtsync_pool_submit(p, dummy_task, NULL, RTSYNC_WAIT_FOREVER);
        }
        rtsync_pool_wait_idle(p);
        uint64_t elapsed_ns = now_ns() - t0;

        double elapsed_ms = (double)elapsed_ns / 1e6;
        double tasks_per_sec = ((double)total_tasks / (double)elapsed_ns) * 1e9;
        printf("%-15u %-15d %-15.2f %-15.0f\n", nw, total_tasks, elapsed_ms, tasks_per_sec);

        rtsync_pool_destroy(p);
    }
}

int main(void) {
    printf("===================================================================\n");
    printf("       LIBRTSYNC QUANTITATIVE SYNCHRONIZATION BENCHMARK SUITE       \n");
    printf("===================================================================\n");

    bench_mutex();
    bench_sem();
    bench_rwlock();
    bench_barrier();
    bench_pool();

    printf("\n=== Benchmark Suite Complete ===\n");
    return 0;
}