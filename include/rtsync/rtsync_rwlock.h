#ifndef RTSYNC_RWLOCK_H
#define RTSYNC_RWLOCK_H

/** @file rtsync_rwlock.h @brief Reader-writer lock with writer preference. */

#include <stdint.h>
#include <rtsync/rtsync_common.h>

/** Reader-writer lock (opaque). */
typedef struct rtsync_rwlock rtsync_rwlock_t;

/**
 * @brief Create a lock. Waiting writers block new readers (no writer starvation).
 * @param[out] l  Receives the new lock.
 * @retval 0       Success.
 * @retval EINVAL  @p l is NULL.
 * @retval ENOMEM  Allocation failed.
 */
int rtsync_rwlock_create(rtsync_rwlock_t **l);

/**
 * @brief Destroy a lock.
 * @retval 0       Success.
 * @retval EINVAL  @p l is NULL.
 * @retval EBUSY   The lock is held or has waiters.
 */
int rtsync_rwlock_destroy(rtsync_rwlock_t *l);

/**
 * @brief Acquire for reading (shared).
 * @retval 0       Success.
 * @retval EINVAL  @p l is NULL.
 */
int rtsync_rwlock_rdlock(rtsync_rwlock_t *l);

/**
 * @brief Acquire for writing (exclusive).
 * @retval 0       Success.
 * @retval EINVAL  @p l is NULL.
 */
int rtsync_rwlock_wrlock(rtsync_rwlock_t *l);

/**
 * @brief Try to acquire for reading without blocking.
 * @retval 0       Success.
 * @retval EINVAL  @p l is NULL.
 * @retval EBUSY   A writer holds or is waiting for the lock.
 */
int rtsync_rwlock_tryrdlock(rtsync_rwlock_t *l);

/**
 * @brief Try to acquire for writing without blocking.
 * @retval 0       Success.
 * @retval EINVAL  @p l is NULL.
 * @retval EBUSY   The lock is held.
 */
int rtsync_rwlock_trywrlock(rtsync_rwlock_t *l);

/**
 * @brief Acquire for reading, waiting at most @p timeout_ms milliseconds.
 * @retval 0          Success.
 * @retval EINVAL     @p l is NULL.
 * @retval ETIMEDOUT  The delay expired.
 */
int rtsync_rwlock_timedrdlock(rtsync_rwlock_t *l, uint32_t timeout_ms);

/**
 * @brief Acquire for writing, waiting at most @p timeout_ms milliseconds.
 * @retval 0          Success.
 * @retval EINVAL     @p l is NULL.
 * @retval ETIMEDOUT  The delay expired.
 */
int rtsync_rwlock_timedwrlock(rtsync_rwlock_t *l, uint32_t timeout_ms);

/**
 * @brief Release the lock (read or write).
 * @retval 0       Success.
 * @retval EINVAL  @p l is NULL.
 * @retval EPERM   The lock is not held.
 */
int rtsync_rwlock_unlock(rtsync_rwlock_t *l);

#endif