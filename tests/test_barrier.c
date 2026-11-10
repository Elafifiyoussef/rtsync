#include <rtsync/rtsync.h>
#include "test_util.h"
#include <pthread.h>
#include <errno.h>

#define N_THREADS 4
#define N_CYCLES  50

// Input validation
static void test_invalid_args(void) {
    rtsync_barrier_t *b = NULL;

    CHECK_EQ_INT(rtsync_barrier_create(NULL, 2), EINVAL);
    CHECK_EQ_INT(rtsync_barrier_create(&b, 0), EINVAL);
    CHECK_EQ_INT(rtsync_barrier_destroy(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_barrier_wait(NULL), EINVAL);
}

// Lifecycle
static void test_lifecycle(void) {
    rtsync_barrier_t *b = NULL;

    CHECK_EQ_INT(rtsync_barrier_create(&b, 3), 0);
    CHECK(b != NULL);
    CHECK_EQ_INT(rtsync_barrier_destroy(b), 0);
}

// count == 1: every wait returns SERIAL
static void test_single_thread(void) {
    rtsync_barrier_t *b = NULL;

    CHECK_EQ_INT(rtsync_barrier_create(&b, 1), 0);
    for (int i = 0; i < 3; i++)
        CHECK_EQ_INT(rtsync_barrier_wait(b), RTSYNC_BARRIER_SERIAL);
    CHECK_EQ_INT(rtsync_barrier_destroy(b), 0);
}

// A waiter stays blocked until the last thread arrives
struct block_arg {
    rtsync_barrier_t *b;
    atomic_int released;
    int rc;
};

static void *blocked_worker(void *p) {
    struct block_arg *a = p;
    a->rc = rtsync_barrier_wait(a->b);
    atomic_store(&a->released, 1);
    return NULL;
}

static void test_blocks_until_all_arrive(void) {
    struct block_arg a = {.released = 0, .rc = -100};
    pthread_t th;

    CHECK_EQ_INT(rtsync_barrier_create(&a.b, 2), 0);
    CHECK_EQ_INT(pthread_create(&th, NULL, blocked_worker, &a), 0);

    // Worker must still be blocked
    sleep_ms(50);
    CHECK_EQ_INT(atomic_load(&a.released), 0);

    // Destroy refuses while it waits
    CHECK_EQ_INT(rtsync_barrier_destroy(a.b), EBUSY);

    // Second arrival trips the barrier
    int rc = rtsync_barrier_wait(a.b);
    CHECK_EQ_INT(pthread_join(th, NULL), 0);
    CHECK_EQ_INT(atomic_load(&a.released), 1);

    // Exactly one gets SERIAL
    CHECK((rc == RTSYNC_BARRIER_SERIAL && a.rc == 0) ||
          (rc == 0 && a.rc == RTSYNC_BARRIER_SERIAL));

    CHECK_EQ_INT(rtsync_barrier_destroy(a.b), 0);
}

// Reuse: nobody passes early, one SERIAL per cycle
static rtsync_barrier_t *g_barrier;
static atomic_int g_arrivals;
static atomic_int g_serials;

static void *cycling_worker(void *p) {
    (void) p;
    for (int cycle = 0; cycle < N_CYCLES; cycle++) {
        atomic_fetch_add(&g_arrivals, 1);

        int rc = rtsync_barrier_wait(g_barrier);
        CHECK(rc == 0 || rc == RTSYNC_BARRIER_SERIAL);
        if (rc == RTSYNC_BARRIER_SERIAL)
            atomic_fetch_add(&g_serials, 1);

        // All threads arrived before anyone was released
        CHECK(atomic_load(&g_arrivals) >= (cycle + 1) * N_THREADS);
    }
    return NULL;
}

static void test_reuse_many_cycles(void) {
    pthread_t th[N_THREADS];

    atomic_store(&g_arrivals, 0);
    atomic_store(&g_serials, 0);
    CHECK_EQ_INT(rtsync_barrier_create(&g_barrier, N_THREADS), 0);

    for (int i = 0; i < N_THREADS; i++)
        CHECK_EQ_INT(pthread_create(&th[i], NULL, cycling_worker, NULL), 0);
    for (int i = 0; i < N_THREADS; i++)
        CHECK_EQ_INT(pthread_join(th[i], NULL), 0);

    CHECK_EQ_INT(atomic_load(&g_arrivals), N_THREADS * N_CYCLES);
    CHECK_EQ_INT(atomic_load(&g_serials), N_CYCLES);

    // Everyone left: destroy succeeds
    CHECK_EQ_INT(rtsync_barrier_destroy(g_barrier), 0);
}


int main(void) {
    printf("test_barrier:\n");
    RUN(test_invalid_args);
    RUN(test_lifecycle);
    RUN(test_single_thread);
    RUN(test_blocks_until_all_arrive);
    RUN(test_reuse_many_cycles);
    return test_report();
}
