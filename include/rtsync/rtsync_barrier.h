#ifndef RTSYNC_BARRIER_H
#define RTSYNC_BARRIER_H

/** @file rtsync_barrier.h @brief Reusable cyclic barrier. */

#include <rtsync/rtsync_common.h>

/** Cyclic barrier (opaque). */
typedef struct rtsync_barrier rtsync_barrier_t;

/**
 * Returned by rtsync_barrier_wait() to exactly one thread per cycle.
 * Exception to the "0 or positive errno" rule, as with POSIX barriers.
 */
#define RTSYNC_BARRIER_SERIAL (-1)

/**
 * @brief Create a barrier for @p count threads.
 * @param[out] b      Receives the new barrier.
 * @param[in]  count  Number of threads that must arrive (>= 1).
 * @retval 0       Success.
 * @retval EINVAL  @p b is NULL or @p count is 0.
 * @retval ENOMEM  Allocation failed.
 */
int rtsync_barrier_create(rtsync_barrier_t **b, unsigned count);

/**
 * @brief Destroy a barrier.
 * @retval 0       Success.
 * @retval EINVAL  @p b is NULL.
 * @retval EBUSY   Threads are still waiting.
 */
int rtsync_barrier_destroy(rtsync_barrier_t *b);

/**
 * @brief Wait until @p count threads have arrived, then release them all.
 *        The barrier resets itself and can be reused immediately.
 * @retval 0                    Success (released).
 * @retval RTSYNC_BARRIER_SERIAL  Success; returned to exactly one thread per cycle.
 * @retval EINVAL               @p b is NULL.
 */
int rtsync_barrier_wait(rtsync_barrier_t *b);

#endif
