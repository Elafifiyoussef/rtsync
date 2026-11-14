#include <rtsync/rtsync.h>
#include "../src/rtsync_internal.h"   /* helpers are private: tested on purpose */
#include "test_util.h"

#if defined(_WIN32) || defined(__MINGW32__)
/* MinGW build: realtime deadlines, EINVAL for a non-owner unlock, coarse (~15 ms) timer ticks */
#define DEADLINE_CLOCK CLOCK_REALTIME
#define NOT_OWNER_ERR EINVAL
#define WAIT_TOL_MS 30.0
#else
#define DEADLINE_CLOCK CLOCK_MONOTONIC
#define NOT_OWNER_ERR EPERM
#define WAIT_TOL_MS 15.0
#endif

static void test_add_ms_normalizes_nsec(void) {
    struct timespec base = {.tv_sec = 10, .tv_nsec = 900000000L}, out;
    CHECK_EQ_INT(rtsync_timespec_add_ms(&base, 250, &out), 0);
    CHECK_EQ_INT(out.tv_sec, 11);
    CHECK_EQ_INT(out.tv_nsec, 150000000L);
}

static void test_add_ms_whole_seconds(void) {
    struct timespec base = {.tv_sec = 5, .tv_nsec = 0}, out;
    CHECK_EQ_INT(rtsync_timespec_add_ms(&base, 3500, &out), 0);
    CHECK_EQ_INT(out.tv_sec, 8);
    CHECK_EQ_INT(out.tv_nsec, 500000000L);
}

static void test_add_ms_zero(void) {
    struct timespec base = {.tv_sec = 7, .tv_nsec = 123}, out;
    CHECK_EQ_INT(rtsync_timespec_add_ms(&base, 0, &out), 0);
    CHECK_EQ_INT(out.tv_sec, 7);
    CHECK_EQ_INT(out.tv_nsec, 123);
}

static void test_add_ms_large(void) {
    struct timespec base = {.tv_sec = 0, .tv_nsec = 800000000L}, out;
    CHECK_EQ_INT(rtsync_timespec_add_ms(&base, 4294967295u, &out), 0);
    CHECK_EQ_INT(out.tv_sec, 4294968);
    CHECK_EQ_INT(out.tv_nsec, 95000000L);
}

static void test_null_arguments(void) {
    struct timespec t = {0, 0};
    CHECK_EQ_INT(rtsync_pi_mutex_init(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_cond_init(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_deadline_from_ms(10, NULL), EINVAL);
    CHECK_EQ_INT(rtsync_timespec_add_ms(NULL, 10, &t), EINVAL);
    CHECK_EQ_INT(rtsync_timed_wait(NULL, NULL, NULL), EINVAL);
}

static void test_deadline_is_in_the_future(void) {
    struct timespec before, dl;
    clock_gettime(DEADLINE_CLOCK, &before);
    CHECK_EQ_INT(rtsync_deadline_from_ms(100, &dl), 0);
    double diff = (double) (dl.tv_sec - before.tv_sec) * 1000.0
                  + (double) (dl.tv_nsec - before.tv_nsec) / 1e6;
    CHECK_NEAR(diff, 100.0, 5.0);
}

static void test_pi_mutex_is_errorcheck(void) {
    pthread_mutex_t m;
    CHECK_EQ_INT(rtsync_pi_mutex_init(&m), 0);
    CHECK_EQ_INT(pthread_mutex_lock(&m), 0);
    CHECK_EQ_INT(pthread_mutex_lock(&m), EDEADLK); /* no silent deadlock */
    CHECK_EQ_INT(pthread_mutex_unlock(&m), 0);
    CHECK_EQ_INT(pthread_mutex_unlock(&m), NOT_OWNER_ERR); /* not owner any more */
    CHECK_EQ_INT(pthread_mutex_destroy(&m), 0);
}

static void test_timed_wait_times_out(void) {
    pthread_mutex_t m;
    pthread_cond_t c;
    struct timespec dl;

    CHECK_EQ_INT(rtsync_pi_mutex_init(&m), 0);
    CHECK_EQ_INT(rtsync_cond_init(&c), 0);
    pthread_mutex_lock(&m);

    double t0 = now_ms();
    CHECK_EQ_INT(rtsync_deadline_from_ms(50, &dl), 0);
    CHECK_EQ_INT(rtsync_timed_wait(&c, &m, &dl), ETIMEDOUT);
    CHECK_NEAR(now_ms() - t0, 50.0, WAIT_TOL_MS);

    pthread_mutex_unlock(&m);
    pthread_cond_destroy(&c);
    pthread_mutex_destroy(&m);
}

int main(void) {
    printf("test_common\n");
    RUN(test_add_ms_normalizes_nsec);
    RUN(test_add_ms_whole_seconds);
    RUN(test_add_ms_zero);
    RUN(test_add_ms_large);
    RUN(test_null_arguments);
    RUN(test_deadline_is_in_the_future);
    RUN(test_pi_mutex_is_errorcheck);
    RUN(test_timed_wait_times_out);
    return test_report();
}
