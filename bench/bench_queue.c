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

typedef struct {
    rtsync_queue_t *q;
    int n_msgs;
} prod_arg_t;

typedef struct {
    rtsync_queue_t *q;
    atomic_int *consumed_total;
} cons_arg_t;

static void *producer_fn(void *arg) {
    prod_arg_t *p = (prod_arg_t *)arg;
    for (int i = 0; i < p->n_msgs; i++) {
        uint64_t val = (uint64_t)(i + 1);
        rtsync_queue_push(p->q, &val, RTSYNC_WAIT_FOREVER);
    }
    return NULL;
}

static void *consumer_fn(void *arg) {
    cons_arg_t *c = (cons_arg_t *)arg;
    uint64_t val = 0;
    while (rtsync_queue_pop(c->q, &val, RTSYNC_WAIT_FOREVER) == 0) {
        atomic_fetch_add(c->consumed_total, 1);
    }
    return NULL;
}

static void run_queue_scenario(int n_prod, int n_cons, size_t capacity, int total_msgs) {
    rtsync_queue_t *q = NULL;
    /* Correct parameter order: (q, capacity, item_size) */
    rtsync_queue_create(&q, capacity, sizeof(uint64_t));

    pthread_t prods[8];
    pthread_t cons[8];
    prod_arg_t p_args[8];
    cons_arg_t c_args[8];

    atomic_int consumed_counter = 0;
    int msgs_per_prod = total_msgs / n_prod;

    uint64_t t0 = now_ns();

    for (int i = 0; i < n_cons; i++) {
        c_args[i].q = q;
        c_args[i].consumed_total = &consumed_counter;
        pthread_create(&cons[i], NULL, consumer_fn, &c_args[i]);
    }

    for (int i = 0; i < n_prod; i++) {
        p_args[i].q = q;
        p_args[i].n_msgs = msgs_per_prod;
        pthread_create(&prods[i], NULL, producer_fn, &p_args[i]);
    }

    for (int i = 0; i < n_prod; i++) {
        pthread_join(prods[i], NULL);
    }

    /* Gracefully close and drain remaining items */
    rtsync_queue_close(q);

    for (int i = 0; i < n_cons; i++) {
        pthread_join(cons[i], NULL);
    }

    uint64_t elapsed_ns = now_ns() - t0;
    double elapsed_ms = (double)elapsed_ns / 1e6;
    double msgs_per_sec = ((double)total_msgs / (double)elapsed_ns) * 1e9;
    double ns_per_msg = (double)elapsed_ns / (double)total_msgs;

    printf("%2dP / %2dC  | Cap: %4zu | Total: %6d | Time: %7.2f ms | %9.0f msg/s | %6.1f ns/msg\n",
           n_prod, n_cons, capacity, total_msgs, elapsed_ms, msgs_per_sec, ns_per_msg);

    rtsync_queue_destroy(q);
}

int main(void) {
    printf("===================================================================\n");
    printf("       LIBRTSYNC REAL-TIME MPMC QUEUE THROUGHPUT BENCHMARK         \n");
    printf("===================================================================\n");

    const int total = 100000;

    printf("\n--- Small Buffer Capacity (16 slots - High Backpressure/Contention) ---\n");
    run_queue_scenario(1, 1, 16, total);
    run_queue_scenario(2, 2, 16, total);
    run_queue_scenario(4, 4, 16, total);

    printf("\n--- Large Buffer Capacity (256 slots - Decoupled Throughput) -----------\n");
    run_queue_scenario(1, 1, 256, total);
    run_queue_scenario(2, 2, 256, total);
    run_queue_scenario(4, 4, 256, total);

    printf("\n=== Queue Benchmark Complete ===\n");
    return 0;
}