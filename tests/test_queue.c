#include <rtsync/rtsync.h>
#include "test_util.h"
#include <pthread.h>
#include <errno.h>
#include <string.h>

#define N_PRODUCERS 3
#define N_CONSUMERS 3
#define N_ITEMS 1000

struct msg
{
    int id;
    char tag[12];
};

// Input validation
static void test_invalid_args(void)
{
    rtsync_queue_t *q = NULL;
    int x = 0;
    size_t n = 0;

    CHECK_EQ_INT(rtsync_queue_create(NULL, 4, sizeof(int)), EINVAL);
    CHECK_EQ_INT(rtsync_queue_create(&q, 0, sizeof(int)), EINVAL);
    CHECK_EQ_INT(rtsync_queue_create(&q, 4, 0), EINVAL);

    CHECK_EQ_INT(rtsync_queue_destroy(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_queue_push(NULL, &x, 10), EINVAL);
    CHECK_EQ_INT(rtsync_queue_pop(NULL, &x, 10), EINVAL);
    CHECK_EQ_INT(rtsync_queue_close(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_queue_count(NULL, &n), EINVAL);

    CHECK_EQ_INT(rtsync_queue_create(&q, 4, sizeof(int)), 0);
    CHECK_EQ_INT(rtsync_queue_push(q, NULL, 10), EINVAL);
    CHECK_EQ_INT(rtsync_queue_pop(q, NULL, 10), EINVAL);
    CHECK_EQ_INT(rtsync_queue_count(q, NULL), EINVAL);
    CHECK_EQ_INT(rtsync_queue_destroy(q), 0);
}

// Lifecycle + FIFO order + count
static void test_fifo_and_count(void)
{
    rtsync_queue_t *q = NULL;
    size_t n = 99;
    int out = 0;

    CHECK_EQ_INT(rtsync_queue_create(&q, 4, sizeof(int)), 0);
    CHECK(q != NULL);

    CHECK_EQ_INT(rtsync_queue_count(q, &n), 0);
    CHECK_EQ_INT(n, 0);

    for (int i = 1; i <= 3; i++)
        CHECK_EQ_INT(rtsync_queue_push(q, &i, RTSYNC_NO_WAIT), 0);

    CHECK_EQ_INT(rtsync_queue_count(q, &n), 0);
    CHECK_EQ_INT(n, 3);

    for (int i = 1; i <= 3; i++)
    {
        CHECK_EQ_INT(rtsync_queue_pop(q, &out, RTSYNC_NO_WAIT), 0);
        CHECK_EQ_INT(out, i);
    }

    CHECK_EQ_INT(rtsync_queue_count(q, &n), 0);
    CHECK_EQ_INT(n, 0);
    CHECK_EQ_INT(rtsync_queue_destroy(q), 0);
}

// Full / empty with RTSYNC_NO_WAIT
static void test_no_wait(void)
{
    rtsync_queue_t *q = NULL;
    int x = 7, out = 0;

    CHECK_EQ_INT(rtsync_queue_create(&q, 2, sizeof(int)), 0);

    CHECK_EQ_INT(rtsync_queue_pop(q, &out, RTSYNC_NO_WAIT), EAGAIN);

    CHECK_EQ_INT(rtsync_queue_push(q, &x, RTSYNC_NO_WAIT), 0);
    CHECK_EQ_INT(rtsync_queue_push(q, &x, RTSYNC_NO_WAIT), 0);
    CHECK_EQ_INT(rtsync_queue_push(q, &x, RTSYNC_NO_WAIT), EAGAIN);

    CHECK_EQ_INT(rtsync_queue_destroy(q), 0);
}

// Bounded waits expire
static void test_timeouts(void)
{
    rtsync_queue_t *q = NULL;
    int x = 1, out = 0;
    double t0, elapsed;

    CHECK_EQ_INT(rtsync_queue_create(&q, 1, sizeof(int)), 0);

    // empty: pop times out
    t0 = now_ms();
    CHECK_EQ_INT(rtsync_queue_pop(q, &out, 50), ETIMEDOUT);
    elapsed = now_ms() - t0;
    CHECK_NEAR(elapsed, 50.0, 30.0);

    // full: push times out
    CHECK_EQ_INT(rtsync_queue_push(q, &x, RTSYNC_NO_WAIT), 0);
    t0 = now_ms();
    CHECK_EQ_INT(rtsync_queue_push(q, &x, 50), ETIMEDOUT);
    elapsed = now_ms() - t0;
    CHECK_NEAR(elapsed, 50.0, 30.0);

    CHECK_EQ_INT(rtsync_queue_destroy(q), 0);
}

// Wrap-around of the ring buffer with a multi-byte message
static void test_wraparound_struct(void)
{
    rtsync_queue_t *q = NULL;
    struct msg in, out;
    int next_in = 0, next_out = 0;
    size_t n = 0;

    CHECK_EQ_INT(rtsync_queue_create(&q, 3, sizeof(struct msg)), 0);

    // 10 rounds of 2 push + 2 pop: indices go around the 3 slots many times
    for (int round = 0; round < 10; round++)
    {
        for (int k = 0; k < 2; k++)
        {
            in.id = next_in;
            snprintf(in.tag, sizeof(in.tag), "msg-%d", next_in);
            next_in++;
            CHECK_EQ_INT(rtsync_queue_push(q, &in, RTSYNC_NO_WAIT), 0);
        }
        for (int k = 0; k < 2; k++)
        {
            memset(&out, 0, sizeof(out));
            CHECK_EQ_INT(rtsync_queue_pop(q, &out, RTSYNC_NO_WAIT), 0);
            CHECK_EQ_INT(out.id, next_out);
            char expected[12];
            snprintf(expected, sizeof(expected), "msg-%d", next_out);
            CHECK(strcmp(out.tag, expected) == 0);
            next_out++;
        }
    }

    // fill it up completely
    for (int k = 0; k < 3; k++)
        CHECK_EQ_INT(rtsync_queue_push(q, &in, RTSYNC_NO_WAIT), 0);
    CHECK_EQ_INT(rtsync_queue_count(q, &n), 0);
    CHECK_EQ_INT(n, 3);

    CHECK_EQ_INT(rtsync_queue_destroy(q), 0);
}

// A blocked pop gets the message that arrives later; destroy is refused meanwhile
struct pop_arg
{
    rtsync_queue_t *q;
    int value;
    int rc;
};

static void *pop_worker(void *p)
{
    struct pop_arg *a = p;
    a->rc = rtsync_queue_pop(a->q, &a->value, RTSYNC_WAIT_FOREVER);
    return NULL;
}

static void test_blocking_pop_and_busy_destroy(void)
{
    struct pop_arg a = {.value = 0, .rc = -100};
    pthread_t th;
    int x = 42;

    CHECK_EQ_INT(rtsync_queue_create(&a.q, 2, sizeof(int)), 0);
    CHECK_EQ_INT(pthread_create(&th, NULL, pop_worker, &a), 0);

    // let the worker block inside pop
    sleep_ms(50);
    CHECK_EQ_INT(rtsync_queue_destroy(a.q), EBUSY);

    CHECK_EQ_INT(rtsync_queue_push(a.q, &x, RTSYNC_NO_WAIT), 0);
    CHECK_EQ_INT(pthread_join(th, NULL), 0);
    CHECK_EQ_INT(a.rc, 0);
    CHECK_EQ_INT(a.value, 42);

    CHECK_EQ_INT(rtsync_queue_destroy(a.q), 0);
}

// A blocked push goes through when a slot is freed
struct push_arg
{
    rtsync_queue_t *q;
    int value;
    int rc;
};

static void *push_worker(void *p)
{
    struct push_arg *a = p;
    a->rc = rtsync_queue_push(a->q, &a->value, RTSYNC_WAIT_FOREVER);
    return NULL;
}

static void test_blocking_push(void)
{
    struct push_arg a = {.value = 2, .rc = -100};
    pthread_t th;
    int first = 1, out = 0;

    CHECK_EQ_INT(rtsync_queue_create(&a.q, 1, sizeof(int)), 0);
    CHECK_EQ_INT(rtsync_queue_push(a.q, &first, RTSYNC_NO_WAIT), 0);
    CHECK_EQ_INT(pthread_create(&th, NULL, push_worker, &a), 0);

    // worker is blocked: the queue is full
    sleep_ms(50);
    CHECK_EQ_INT(a.rc, -100);

    CHECK_EQ_INT(rtsync_queue_pop(a.q, &out, RTSYNC_NO_WAIT), 0);
    CHECK_EQ_INT(out, 1);

    CHECK_EQ_INT(pthread_join(th, NULL), 0);
    CHECK_EQ_INT(a.rc, 0);

    CHECK_EQ_INT(rtsync_queue_pop(a.q, &out, RTSYNC_NO_WAIT), 0);
    CHECK_EQ_INT(out, 2);

    CHECK_EQ_INT(rtsync_queue_destroy(a.q), 0);
}

// close() wakes a blocked pop with ECANCELED
static void test_close_wakes_pop(void)
{
    struct pop_arg a = {.value = 0, .rc = -100};
    pthread_t th;
    int x = 5;

    CHECK_EQ_INT(rtsync_queue_create(&a.q, 2, sizeof(int)), 0);
    CHECK_EQ_INT(pthread_create(&th, NULL, pop_worker, &a), 0);

    sleep_ms(50);
    CHECK_EQ_INT(rtsync_queue_close(a.q), 0);
    CHECK_EQ_INT(pthread_join(th, NULL), 0);
    CHECK_EQ_INT(a.rc, ECANCELED);

    // pushes are refused once closed
    CHECK_EQ_INT(rtsync_queue_push(a.q, &x, RTSYNC_NO_WAIT), ECANCELED);
    CHECK_EQ_INT(rtsync_queue_destroy(a.q), 0);
}

// close() wakes a blocked push with ECANCELED
static void test_close_wakes_push(void)
{
    struct push_arg a = {.value = 2, .rc = -100};
    pthread_t th;
    int first = 1;

    CHECK_EQ_INT(rtsync_queue_create(&a.q, 1, sizeof(int)), 0);
    CHECK_EQ_INT(rtsync_queue_push(a.q, &first, RTSYNC_NO_WAIT), 0);
    CHECK_EQ_INT(pthread_create(&th, NULL, push_worker, &a), 0);

    sleep_ms(50);
    CHECK_EQ_INT(rtsync_queue_close(a.q), 0);
    CHECK_EQ_INT(pthread_join(th, NULL), 0);
    CHECK_EQ_INT(a.rc, ECANCELED);

    CHECK_EQ_INT(rtsync_queue_destroy(a.q), 0);
}

// After close(), pop still drains what is left, then reports ECANCELED
static void test_close_drains(void)
{
    rtsync_queue_t *q = NULL;
    int out = 0;

    CHECK_EQ_INT(rtsync_queue_create(&q, 4, sizeof(int)), 0);
    for (int i = 1; i <= 2; i++)
        CHECK_EQ_INT(rtsync_queue_push(q, &i, RTSYNC_NO_WAIT), 0);

    CHECK_EQ_INT(rtsync_queue_close(q), 0);

    CHECK_EQ_INT(rtsync_queue_pop(q, &out, RTSYNC_WAIT_FOREVER), 0);
    CHECK_EQ_INT(out, 1);
    CHECK_EQ_INT(rtsync_queue_pop(q, &out, RTSYNC_NO_WAIT), 0);
    CHECK_EQ_INT(out, 2);

    // empty + closed: never blocks
    CHECK_EQ_INT(rtsync_queue_pop(q, &out, RTSYNC_WAIT_FOREVER), ECANCELED);
    CHECK_EQ_INT(rtsync_queue_pop(q, &out, RTSYNC_NO_WAIT), ECANCELED);

    CHECK_EQ_INT(rtsync_queue_destroy(q), 0);
}

// Several producers and consumers: nothing lost, nothing duplicated
struct stress
{
    rtsync_queue_t *q;
    atomic_long sum;
    atomic_long received;
};

static void *producer(void *p)
{
    struct stress *s = p;
    for (int i = 1; i <= N_ITEMS; i++)
        CHECK_EQ_INT(rtsync_queue_push(s->q, &i, RTSYNC_WAIT_FOREVER), 0);
    return NULL;
}

static void *consumer(void *p)
{
    struct stress *s = p;
    int v;
    while (rtsync_queue_pop(s->q, &v, RTSYNC_WAIT_FOREVER) == 0)
    {
        atomic_fetch_add(&s->sum, v);
        atomic_fetch_add(&s->received, 1);
    }
    return NULL;
}

static void test_producers_consumers(void)
{
    struct stress s;
    pthread_t prod[N_PRODUCERS], cons[N_CONSUMERS];

    atomic_init(&s.sum, 0);
    atomic_init(&s.received, 0);
    CHECK_EQ_INT(rtsync_queue_create(&s.q, 4, sizeof(int)), 0);

    for (int i = 0; i < N_CONSUMERS; i++)
        CHECK_EQ_INT(pthread_create(&cons[i], NULL, consumer, &s), 0);
    for (int i = 0; i < N_PRODUCERS; i++)
        CHECK_EQ_INT(pthread_create(&prod[i], NULL, producer, &s), 0);

    for (int i = 0; i < N_PRODUCERS; i++)
        pthread_join(prod[i], NULL);

    // all produced: close, consumers drain the rest and stop on ECANCELED
    CHECK_EQ_INT(rtsync_queue_close(s.q), 0);
    for (int i = 0; i < N_CONSUMERS; i++)
        pthread_join(cons[i], NULL);

    CHECK_EQ_INT(atomic_load(&s.received), N_PRODUCERS * N_ITEMS);
    // each producer sends 1..N_ITEMS: sum = N_ITEMS * (N_ITEMS + 1) / 2
    CHECK_EQ_INT(atomic_load(&s.sum), (long)N_PRODUCERS * N_ITEMS * (N_ITEMS + 1) / 2);

    CHECK_EQ_INT(rtsync_queue_destroy(s.q), 0);
}

int main(void)
{
    printf("test_queue:\n");
    RUN(test_invalid_args);
    RUN(test_fifo_and_count);
    RUN(test_no_wait);
    RUN(test_timeouts);
    RUN(test_wraparound_struct);
    RUN(test_blocking_pop_and_busy_destroy);
    RUN(test_blocking_push);
    RUN(test_close_wakes_pop);
    RUN(test_close_wakes_push);
    RUN(test_close_drains);
    RUN(test_producers_consumers);
    return test_report();
}