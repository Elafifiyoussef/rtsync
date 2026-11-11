#include <rtsync/rtsync.h>
#include "test_util.h"
#include <pthread.h>
#include <errno.h>

static atomic_int counter;
static atomic_int gate;

static void inc_task(void *arg)
{
    (void)arg;
    atomic_fetch_add(&counter, 1);
}

static void slow_task(void *arg)
{
    int ms = *(int *)arg;
    sleep_ms(ms);
    atomic_fetch_add(&counter, 1);
}

// waits until the gate is opened by the test
static void gate_task(void *arg)
{
    (void)arg;
    while (atomic_load(&gate) == 0)
        sleep_ms(1);
    atomic_fetch_add(&counter, 1);
}

static void double_task(void *arg)
{
    int *v = arg;
    *v = *v * 2;
}

// Input validation
static void test_invalid_args(void)
{
    rtsync_pool_t *p = NULL;

    CHECK_EQ_INT(rtsync_pool_create(NULL, 2, 4), EINVAL);
    CHECK_EQ_INT(rtsync_pool_create(&p, 0, 4), EINVAL);
    CHECK_EQ_INT(rtsync_pool_create(&p, 2, 0), EINVAL);

    CHECK_EQ_INT(rtsync_pool_submit(NULL, inc_task, NULL, 10), EINVAL);
    CHECK_EQ_INT(rtsync_pool_wait_idle(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_pool_destroy(NULL), EINVAL);

    CHECK_EQ_INT(rtsync_pool_create(&p, 2, 4), 0);
    CHECK_EQ_INT(rtsync_pool_submit(p, NULL, NULL, 10), EINVAL);
    CHECK_EQ_INT(rtsync_pool_destroy(p), 0);
}

// Empty pool: wait_idle must not block
static void test_idle_when_empty(void)
{
    rtsync_pool_t *p = NULL;
    double t0, elapsed;

    CHECK_EQ_INT(rtsync_pool_create(&p, 2, 4), 0);
    t0 = now_ms();
    CHECK_EQ_INT(rtsync_pool_wait_idle(p), 0);
    elapsed = now_ms() - t0;
    CHECK(elapsed < 100.0);
    CHECK_EQ_INT(rtsync_pool_destroy(p), 0);
}

// Every submitted task runs exactly once (more tasks than queue slots)
static void test_all_tasks_run(void)
{
    rtsync_pool_t *p = NULL;

    atomic_store(&counter, 0);
    CHECK_EQ_INT(rtsync_pool_create(&p, 4, 8), 0);

    for (int i = 0; i < 200; i++)
        CHECK_EQ_INT(rtsync_pool_submit(p, inc_task, NULL, RTSYNC_WAIT_FOREVER), 0);

    CHECK_EQ_INT(rtsync_pool_wait_idle(p), 0);
    CHECK_EQ_INT(atomic_load(&counter), 200);
    CHECK_EQ_INT(rtsync_pool_destroy(p), 0);
}

// Each task gets its own argument
static void test_arguments(void)
{
    rtsync_pool_t *p = NULL;
    int values[50];

    CHECK_EQ_INT(rtsync_pool_create(&p, 3, 4), 0);
    for (int i = 0; i < 50; i++)
    {
        values[i] = i;
        CHECK_EQ_INT(rtsync_pool_submit(p, double_task, &values[i], RTSYNC_WAIT_FOREVER), 0);
    }
    CHECK_EQ_INT(rtsync_pool_wait_idle(p), 0);
    for (int i = 0; i < 50; i++)
        CHECK_EQ_INT(values[i], i * 2);
    CHECK_EQ_INT(rtsync_pool_destroy(p), 0);
}

// Workers really run in parallel
static void test_parallelism(void)
{
    rtsync_pool_t *p = NULL;
    int ms = 100;
    double t0, elapsed;

    // 4 workers, 4 tasks of 100 ms: about 100 ms, not 400
    atomic_store(&counter, 0);
    CHECK_EQ_INT(rtsync_pool_create(&p, 4, 8), 0);
    t0 = now_ms();
    for (int i = 0; i < 4; i++)
        CHECK_EQ_INT(rtsync_pool_submit(p, slow_task, &ms, RTSYNC_WAIT_FOREVER), 0);
    CHECK_EQ_INT(rtsync_pool_wait_idle(p), 0);
    elapsed = now_ms() - t0;
    CHECK(elapsed < 300.0);
    CHECK_EQ_INT(atomic_load(&counter), 4);
    CHECK_EQ_INT(rtsync_pool_destroy(p), 0);

    // 1 worker: the same 4 tasks run one after the other
    atomic_store(&counter, 0);
    CHECK_EQ_INT(rtsync_pool_create(&p, 1, 8), 0);
    t0 = now_ms();
    for (int i = 0; i < 4; i++)
        CHECK_EQ_INT(rtsync_pool_submit(p, slow_task, &ms, RTSYNC_WAIT_FOREVER), 0);
    CHECK_EQ_INT(rtsync_pool_wait_idle(p), 0);
    elapsed = now_ms() - t0;
    CHECK(elapsed >= 380.0);
    CHECK_EQ_INT(atomic_load(&counter), 4);
    CHECK_EQ_INT(rtsync_pool_destroy(p), 0);
}

// Full task queue: EAGAIN / ETIMEDOUT, and pending stays consistent
static void test_full_queue(void)
{
    rtsync_pool_t *p = NULL;

    atomic_store(&counter, 0);
    atomic_store(&gate, 0);
    CHECK_EQ_INT(rtsync_pool_create(&p, 1, 1), 0);

    // t1: the only worker takes it and waits on the gate
    CHECK_EQ_INT(rtsync_pool_submit(p, gate_task, NULL, RTSYNC_NO_WAIT), 0);
    sleep_ms(50);
    // t2: sits in the queue (capacity 1 -> full)
    CHECK_EQ_INT(rtsync_pool_submit(p, gate_task, NULL, RTSYNC_NO_WAIT), 0);

    CHECK_EQ_INT(rtsync_pool_submit(p, gate_task, NULL, RTSYNC_NO_WAIT), EAGAIN);
    double t0 = now_ms();
    CHECK_EQ_INT(rtsync_pool_submit(p, gate_task, NULL, 50), ETIMEDOUT);
    CHECK_NEAR(now_ms() - t0, 50.0, 30.0);

    atomic_store(&gate, 1);

    // if the two refused submits had left pending too high, this would hang
    CHECK_EQ_INT(rtsync_pool_wait_idle(p), 0);
    CHECK_EQ_INT(atomic_load(&counter), 2);
    CHECK_EQ_INT(rtsync_pool_destroy(p), 0);
}

// wait_idle can be used several times
static void test_wait_idle_reusable(void)
{
    rtsync_pool_t *p = NULL;

    atomic_store(&counter, 0);
    CHECK_EQ_INT(rtsync_pool_create(&p, 2, 4), 0);

    for (int round = 1; round <= 3; round++)
    {
        for (int i = 0; i < 20; i++)
            CHECK_EQ_INT(rtsync_pool_submit(p, inc_task, NULL, RTSYNC_WAIT_FOREVER), 0);
        CHECK_EQ_INT(rtsync_pool_wait_idle(p), 0);
        CHECK_EQ_INT(atomic_load(&counter), round * 20);
    }
    CHECK_EQ_INT(rtsync_pool_destroy(p), 0);
}

// destroy finishes the tasks that are still pending
static void test_destroy_drains(void)
{
    rtsync_pool_t *p = NULL;
    int ms = 5;

    atomic_store(&counter, 0);
    CHECK_EQ_INT(rtsync_pool_create(&p, 1, 16), 0);
    for (int i = 0; i < 10; i++)
        CHECK_EQ_INT(rtsync_pool_submit(p, slow_task, &ms, RTSYNC_WAIT_FOREVER), 0);

    // no wait_idle: destroy must run everything before returning
    CHECK_EQ_INT(rtsync_pool_destroy(p), 0);
    CHECK_EQ_INT(atomic_load(&counter), 10);
}

// Several threads submitting at the same time
#define N_SUBMITTERS 3
#define PER_SUBMITTER 100

static void *submitter(void *p)
{
    for (int i = 0; i < PER_SUBMITTER; i++)
        CHECK_EQ_INT(rtsync_pool_submit(p, inc_task, NULL, RTSYNC_WAIT_FOREVER), 0);
    return NULL;
}

static void test_concurrent_submitters(void)
{
    rtsync_pool_t *p = NULL;
    pthread_t th[N_SUBMITTERS];

    atomic_store(&counter, 0);
    CHECK_EQ_INT(rtsync_pool_create(&p, 3, 4), 0);

    for (int i = 0; i < N_SUBMITTERS; i++)
        CHECK_EQ_INT(pthread_create(&th[i], NULL, submitter, p), 0);
    for (int i = 0; i < N_SUBMITTERS; i++)
        pthread_join(th[i], NULL);

    CHECK_EQ_INT(rtsync_pool_wait_idle(p), 0);
    CHECK_EQ_INT(atomic_load(&counter), N_SUBMITTERS * PER_SUBMITTER);
    CHECK_EQ_INT(rtsync_pool_destroy(p), 0);
}

int main(void)
{
    printf("test_pool:\n");
    RUN(test_invalid_args);
    RUN(test_idle_when_empty);
    RUN(test_all_tasks_run);
    RUN(test_arguments);
    RUN(test_parallelism);
    RUN(test_full_queue);
    RUN(test_wait_idle_reusable);
    RUN(test_destroy_drains);
    RUN(test_concurrent_submitters);
    return test_report();
}