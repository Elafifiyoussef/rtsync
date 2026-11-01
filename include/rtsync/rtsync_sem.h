#ifndef RTSYNC_SEM_H
#define RTSYNC_SEM_H

/** @file rtsync_sem.h @brief Counting semaphore (P/V) with bounded wait. */

#include <stdint.h>
#include <rtsync/rtsync_common.h>

/** Counting semaphore (opaque). */
typedef struct rtsync_sem rtsync_sem_t;

/**
* @brief Create a semaphore.
* @param[out] s Receives the new semaphore.
* @param[in] initial Initial counter value.
* @param[in] max Maximum counter value (must be >= 1 and >= @p initial).
* @retval 0 Success.
* @retval EINVAL @p s is NULL, @p max is 0, or @p initial > @p max.
* @retval ENOMEM Allocation failed.
*/
int rtsync_sem_create(rtsync_sem_t **s, unsigned initial, unsigned max);

/**
* @brief Destroy a semaphore.
* @retval 0 Success.
* @retval EINVAL @p s is NULL.
* @retval EBUSY Threads are still waiting on it.
*/
int rtsync_sem_destroy(rtsync_sem_t *s);

/**
* @brief P operation: decrement the counter, blocking while it is zero.
* @retval 0 Success.
* @retval EINVAL @p s is NULL.
*/
int rtsync_sem_wait(rtsync_sem_t *s);

/**
* @brief P operation without blocking.
* @retval 0 Success.
* @retval EINVAL @p s is NULL.
* @retval EAGAIN The counter is zero.
*/
int rtsync_sem_trywait(rtsync_sem_t *s);

/**
* @brief P operation with a time limit.
* @param[in] s Semaphore.
* @param[in] timeout_ms Maximum wait, RTSYNC_NO_WAIT or RTSYNC_WAIT_FOREVER.
* @retval 0 Success.
* @retval EINVAL @p s is NULL.
* @retval EAGAIN @p timeout_ms is RTSYNC_NO_WAIT and the counter is zero.
* @retval ETIMEDOUT The delay expired.
*/
int rtsync_sem_timedwait(rtsync_sem_t *s, uint32_t timeout_ms);

/**
* @brief V operation: increment the counter and wake one waiting thread.
* @retval 0 Success.
* @retval EINVAL @p s is NULL.
* @retval EOVERFLOW The counter is already at its maximum.
*/
int rtsync_sem_post(rtsync_sem_t *s);

/**
* @brief Read the current counter value (for tests and debugging).
* @param[in] s Semaphore.
* @param[out] v Receives the value.
* @retval 0 Success.
* @retval EINVAL @p s or @p v is NULL.
*/
int rtsync_sem_getvalue(rtsync_sem_t *s, unsigned *v);

#endif
