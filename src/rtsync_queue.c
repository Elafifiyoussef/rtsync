#include <rtsync/rtsync_queue.h>
#include "rtsync_internal.h"

#pragma GCC diagnostic ignored "-Wunused-parameter"   /* remove when implementing */

int rtsync_queue_create(rtsync_queue_t **q, size_t capacity, size_t item_size) { return ENOSYS; }
int rtsync_queue_destroy(rtsync_queue_t *q) { return ENOSYS; }
int rtsync_queue_push(rtsync_queue_t *q, const void *item, uint32_t timeout_ms) { return ENOSYS; }
int rtsync_queue_pop(rtsync_queue_t *q, void *out, uint32_t timeout_ms) { return ENOSYS; }
int rtsync_queue_close(rtsync_queue_t *q) { return ENOSYS; }
int rtsync_queue_count(rtsync_queue_t *q, size_t *n) { return ENOSYS; }
