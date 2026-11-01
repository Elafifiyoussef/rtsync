#ifndef RTSYNC_MUTEX_H
#define RTSYNC_MUTEX_H

/** @file rtsync_mutex.h @brief Mutex with priority inheritance. */

#include <stdint.h>
#include <rtsync/rtsync_common.h>

/** Mutex with priority inheritance (opaque). */
typedef struct rtsync_mutex rtsync_mutex_t;

/**
* @brief Create a mutex. Priority inheritance and error checking are always on.
* @param[out] m Receives the new mutex.
* @retval 0 Success.
* @retval EINVAL @p m is NULL.
* @retval ENOMEM Allocation failed.
*/
int rtsync_mutex_create(rtsync_mutex_t **m);

/**
* @brief Destroy a mutex and free its memory.
* @param[in] m Mutex to destroy.
* @retval 0 Success.
* @retval EINVAL @p m is NULL.
* @retval EBUSY The mutex is still locked (nothing is freed).
*/
int rtsync_mutex_destroy(rtsync_mutex_t *m);

/**
* @brief Lock the mutex, blocking until it is available.
* @param[in] m Mutex.
* @retval 0 Success.
* @retval EINVAL @p m is NULL.
* @retval EDEADLK The calling thread already holds the mutex.
*/
int rtsync_mutex_lock(rtsync_mutex_t *m);

/**
* @brief Try to lock the mutex without blocking.
* @param[in] m Mutex.
* @retval 0 Success.
* @retval EINVAL @p m is NULL.
* @retval EBUSY The mutex is held by another thread.
*/
int rtsync_mutex_trylock(rtsync_mutex_t *m);

/**
* @brief Lock the mutex, waiting at most @p timeout_ms milliseconds.
* @param[in] m Mutex.
* @param[in] timeout_ms Maximum wait, or RTSYNC_WAIT_FOREVER.
* @retval 0 Success.
* @retval EINVAL @p m is NULL.
* @retval EDEADLK The calling thread already holds the mutex.
* @retval ETIMEDOUT The delay expired.
*/
int rtsync_mutex_timedlock(rtsync_mutex_t *m, uint32_t timeout_ms);

/**
* @brief Unlock the mutex.
* @param[in] m Mutex.
* @retval 0 Success.
* @retval EINVAL @p m is NULL.
* @retval EPERM The calling thread does not own the mutex.
*/
int rtsync_mutex_unlock(rtsync_mutex_t *m);

#endif
