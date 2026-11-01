#ifndef RTSYNC_INTERNAL_H
#define RTSYNC_INTERNAL_H

/**
* @file rtsync_internal.h
* @brief Private helpers shared by all components (not installed, not public).
*
* Components must NOT create raw pthread mutexes or condition variables
* themselves: use these helpers so priority inheritance and the monotonic
* clock are applied everywhere.
*
* Typical timed wait:
* @code
* struct timespec dl;
* const struct timespec * deadline = NULL; // NULL = wait forever
* if (timeout_ms != RTSYNC_WAIT_FOREVER) {
    * rtsync_deadline_from_ms(timeout_ms, & dl); // computed ONCE
    * deadline = & dl;
    * }
    * while (! condition) {
        * int rc = rtsync_timed_wait(& cond, & mtx, deadline);
        * if (rc == ETIMEDOUT) return ETIMEDOUT;
        * }
        * @endcode
        */

#include <pthread.h>
#include <stdint.h>
#include <time.h>
#include <rtsync/rtsync_common.h>

/**
* @brief Initialize a raw mutex: priority inheritance + error checking.
* @retval 0 Success.
* @retval EINVAL @p m is NULL.
*/
int rtsync_pi_mutex_init(pthread_mutex_t *m);

/**
* @brief Initialize a condition variable bound to CLOCK_MONOTONIC.
* @retval 0 Success.
* @retval EINVAL @p c is NULL.
*/
int rtsync_cond_init(pthread_cond_t *c);

/**
* @brief out = base + ms, with tv_nsec normalized to [0, 1e9). No clock access.
* @retval 0 Success.
* @retval EINVAL @p base or @p out is NULL.
*/
int rtsync_timespec_add_ms(const struct timespec *base, uint32_t ms, struct timespec *out);

/**
* @brief Absolute CLOCK_MONOTONIC deadline = now + @p timeout_ms.
* Do not call with RTSYNC_WAIT_FOREVER (use a NULL deadline instead).
* @retval 0 Success.
* @retval EINVAL @p out is NULL.
*/
int rtsync_deadline_from_ms(uint32_t timeout_ms, struct timespec *out);

/**
* @brief Wait on @p c until signaled or until @p deadline.
* The caller must hold @p m and must call this inside a while loop.
* @param[in] deadline Absolute CLOCK_MONOTONIC time, or NULL to wait forever.
* @retval 0 Woken (re - check your condition).
* @retval ETIMEDOUT The deadline passed.
* @retval EINVAL @p c or @p m is NULL.
*/
int rtsync_timed_wait(pthread_cond_t *c, pthread_mutex_t *m, const struct timespec *deadline);

#endif
