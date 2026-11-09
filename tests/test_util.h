#ifndef TEST_UTIL_H
#define TEST_UTIL_H

#include <stdatomic.h>
#include <stdio.h>
#include <time.h>

/* Counters are atomic: CHECK may be called from several threads. */
static atomic_int g_checks;
static atomic_int g_failures;

#define CHECK(cond) \
do { \
atomic_fetch_add(& g_checks, 1); \
if (! (cond)) { \
atomic_fetch_add(& g_failures, 1); \
fprintf(stderr, " FAIL % s: % d: % s\n", __FILE__, __LINE__, #cond); \
} \
} while (0)

#define CHECK_EQ_INT(actual, expected) \
do { \
long long a_ = (long long)(actual), e_ = (long long)(expected); \
atomic_fetch_add(& g_checks, 1); \
if (a_ != e_) { \
atomic_fetch_add(& g_failures, 1); \
fprintf(stderr, " FAIL % s: % d: % s = % lld, expected % lld\n", \
__FILE__, __LINE__, #actual, a_, e_); \
} \
} while (0)

#define CHECK_NEAR(actual, expected, tol) \
do { \
double a_ = (actual), e_ = (expected), t_ = (tol); \
double d_ = (a_ > e_) ? (a_ - e_) : (e_ - a_); \
atomic_fetch_add(& g_checks, 1); \
if (d_ > t_) { \
atomic_fetch_add(& g_failures, 1); \
fprintf(stderr, " FAIL % s: % d: % s = % .3f, expected % .3f +/- % .3f\n", \
__FILE__, __LINE__, #actual, a_, e_, t_); \
} \
} while (0)

/** Run one test function and print its name. */
#define RUN(fn) do { printf(" % s\n", #fn); fn(); } while (0)

/** Milliseconds on CLOCK_MONOTONIC. */
static inline double now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double) t.tv_sec * 1000.0 + (double) t.tv_nsec / 1e6;
}

/** Sleep for the given number of milliseconds. */
static inline void sleep_ms(unsigned int ms) {
    struct timespec ts = {
        .tv_sec = (time_t)(ms / 1000u),
        .tv_nsec = (long)(ms % 1000u) * 1000000L
    };
    nanosleep(&ts, NULL);
}

/** Print the summary; return it from main(). */
static inline int test_report(void) {
    const int f = atomic_load(&g_failures);
    printf(" % d checks, % d failed\n", atomic_load(&g_checks), f);
    return f ? 1 : 0;
}

#endif
