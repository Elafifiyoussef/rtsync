#include "rtsync_internal.h"

#include <errno.h>

#define NSEC_PER_SEC 1000000000L

int rtsync_pi_mutex_init(pthread_mutex_t *m) {
    if (m == NULL)
        return EINVAL;

    pthread_mutexattr_t attr;
    int rc = pthread_mutexattr_init(&attr);
    if (rc != 0)
        return rc;

    rc = pthread_mutexattr_setprotocol(&attr, PTHREAD_PRIO_INHERIT);

#if defined(_WIN32) || defined(__MINGW32__)
    /* Dev only: winpthreads has no priority inheritance, so keep going without it.
       On Linux this error is real and must be returned. */
    if (rc == ENOTSUP || rc == EINVAL)
        rc = 0;
#endif


    if (rc == 0)
        rc = pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK);
    if (rc == 0)
        rc = pthread_mutex_init(m, &attr);

    pthread_mutexattr_destroy(&attr);
    return rc;
}

int rtsync_cond_init(pthread_cond_t *c) {
    if (c == NULL)
        return EINVAL;

    pthread_condattr_t attr;
    int rc = pthread_condattr_init(&attr);
    if (rc != 0)
        return rc;

    rc = pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);

#if defined(_WIN32) || defined(__MINGW32__)
    /* Dev only: winpthreads cannot bind a condvar to CLOCK_MONOTONIC, so it keeps
       CLOCK_REALTIME (rtsync_deadline_from_ms uses the same clock there). */
    if (rc == ENOTSUP || rc == EINVAL)
        rc = 0;
#endif

    if (rc == 0)
        rc = pthread_cond_init(c, &attr);

    pthread_condattr_destroy(&attr);
    return rc;
}

int rtsync_timespec_add_ms(const struct timespec *base, uint32_t ms, struct timespec *out) {
    if (base == NULL || out == NULL)
        return EINVAL;

    struct timespec r = *base;
    r.tv_sec += (time_t) (ms / 1000u);
    r.tv_nsec += (long) (ms % 1000u) * 1000000L;
    if (r.tv_nsec >= NSEC_PER_SEC) {
        r.tv_sec += 1;
        r.tv_nsec -= NSEC_PER_SEC;
    }
    *out = r;
    return 0;
}

int rtsync_deadline_from_ms(uint32_t timeout_ms, struct timespec *out) {
    if (out == NULL)
        return EINVAL;

    struct timespec now;
#if defined(_WIN32) || defined(__MINGW32__)
    if (clock_gettime(CLOCK_REALTIME, &now) != 0)
        return errno;
#else
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0)
        return errno;
#endif
    return rtsync_timespec_add_ms(&now, timeout_ms, out);
}

int rtsync_timed_wait(pthread_cond_t *c, pthread_mutex_t *m, const struct timespec *deadline) {
    if (c == NULL || m == NULL)
        return EINVAL;
    if (deadline == NULL)
        return pthread_cond_wait(c, m);
    return pthread_cond_timedwait(c, m, deadline);
}
