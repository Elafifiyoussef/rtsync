#ifndef RTSYNC_POOL_H
#define RTSYNC_POOL_H

/** @file rtsync_pool.h @brief Thread pool with an internal task queue. */

#include <stddef.h>
#include <stdint.h>
#include <rtsync/rtsync_common.h>

/** Thread pool (opaque). */
typedef struct rtsync_pool rtsync_pool_t;

/** Task function run by a worker thread. */
typedef void (*rtsync_task_fn)(void *arg);

/**
 * @brief Create a pool. All worker threads are started here, once.
 * @param[out] p               Receives the new pool.
 * @param[in]  n_workers       Number of worker threads (>= 1).
 * @param[in]  queue_capacity  Maximum number of pending tasks (>= 1).
 * @retval 0       Success.
 * @retval EINVAL  @p p is NULL, or @p n_workers or @p queue_capacity is 0.
 * @retval ENOMEM  Allocation failed.
 * @retval EAGAIN  A thread could not be created.
 */
int rtsync_pool_create(rtsync_pool_t **p, unsigned n_workers, size_t queue_capacity);

/**
 * @brief Submit a task, waiting while the task queue is full.
 * @param[in] p           Pool.
 * @param[in] fn          Function to run.
 * @param[in] arg         Argument passed to @p fn.
 * @param[in] timeout_ms  Maximum wait, RTSYNC_NO_WAIT or RTSYNC_WAIT_FOREVER.
 * @retval 0          Success.
 * @retval EINVAL     @p p or @p fn is NULL.
 * @retval EAGAIN     RTSYNC_NO_WAIT and the task queue is full.
 * @retval ETIMEDOUT  The delay expired.
 * @retval ECANCELED  The pool is shutting down.
 */
int rtsync_pool_submit(rtsync_pool_t *p, rtsync_task_fn fn, void *arg, uint32_t timeout_ms);

/**
 * @brief Wait until every submitted task has finished.
 * @retval 0       Success.
 * @retval EINVAL  @p p is NULL.
 */
int rtsync_pool_wait_idle(rtsync_pool_t *p);

/**
 * @brief Shut the pool down: refuse new tasks, finish pending ones, join all workers.
 * @retval 0       Success.
 * @retval EINVAL  @p p is NULL.
 */
int rtsync_pool_destroy(rtsync_pool_t *p);

#endif
