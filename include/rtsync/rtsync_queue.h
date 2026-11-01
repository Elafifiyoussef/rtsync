#ifndef RTSYNC_QUEUE_H
#define RTSYNC_QUEUE_H

/** @file rtsync_queue.h @brief Fixed-size producer/consumer message queue. */

#include <stddef.h>
#include <stdint.h>
#include <rtsync/rtsync_common.h>

/** Message queue (opaque). */
typedef struct rtsync_queue rtsync_queue_t;

/**
 * @brief Create a queue. The ring buffer is allocated once, here.
 * @param[out] q          Receives the new queue.
 * @param[in]  capacity   Maximum number of messages (>= 1).
 * @param[in]  item_size  Size in bytes of one message (>= 1). Messages are copied.
 * @retval 0       Success.
 * @retval EINVAL  @p q is NULL, or @p capacity or @p item_size is 0.
 * @retval ENOMEM  Allocation failed.
 */
int rtsync_queue_create(rtsync_queue_t **q, size_t capacity, size_t item_size);

/**
 * @brief Destroy a queue.
 * @retval 0       Success.
 * @retval EINVAL  @p q is NULL.
 * @retval EBUSY   Threads are still blocked in push or pop.
 */
int rtsync_queue_destroy(rtsync_queue_t *q);

/**
 * @brief Append a message, waiting while the queue is full.
 * @param[in] q           Queue.
 * @param[in] item        Message to copy (item_size bytes).
 * @param[in] timeout_ms  Maximum wait, RTSYNC_NO_WAIT or RTSYNC_WAIT_FOREVER.
 * @retval 0          Success.
 * @retval EINVAL     @p q or @p item is NULL.
 * @retval EAGAIN     RTSYNC_NO_WAIT and the queue is full.
 * @retval ETIMEDOUT  The delay expired.
 * @retval ECANCELED  The queue is closed.
 */
int rtsync_queue_push(rtsync_queue_t *q, const void *item, uint32_t timeout_ms);

/**
 * @brief Remove the oldest message, waiting while the queue is empty.
 * @param[in]  q           Queue.
 * @param[out] out         Receives the message (item_size bytes).
 * @param[in]  timeout_ms  Maximum wait, RTSYNC_NO_WAIT or RTSYNC_WAIT_FOREVER.
 * @retval 0          Success.
 * @retval EINVAL     @p q or @p out is NULL.
 * @retval EAGAIN     RTSYNC_NO_WAIT and the queue is empty.
 * @retval ETIMEDOUT  The delay expired.
 * @retval ECANCELED  The queue is closed and empty.
 */
int rtsync_queue_pop(rtsync_queue_t *q, void *out, uint32_t timeout_ms);

/**
 * @brief Close the queue: wake all waiters; later pushes fail, pops drain what is left.
 * @retval 0       Success.
 * @retval EINVAL  @p q is NULL.
 */
int rtsync_queue_close(rtsync_queue_t *q);

/**
 * @brief Get the number of queued messages.
 * @param[in]  q  Queue.
 * @param[out] n  Receives the count.
 * @retval 0       Success.
 * @retval EINVAL  @p q or @p n is NULL.
 */
int rtsync_queue_count(rtsync_queue_t *q, size_t *n);

#endif
